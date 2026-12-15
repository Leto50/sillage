#include "musicassistant.h"
#include <QDateTime>

MusicAssistant::MusicAssistant() {
    queueRefresh.setSingleShot(true);
    connect(&queueRefresh, &QTimer::timeout, this, &MusicAssistant::sync);
    refresh.setSingleShot(true);
    library.setSingleShot(true);
    connect(&library, &QTimer::timeout, this, &Provider::libraryChanged);
    connect(&refresh, &QTimer::timeout, this, &MusicAssistant::devices);
    connect(&session, &Session::ready, this, &MusicAssistant::devices);
    connect(&session, &Session::lost, this, [this] {
        refresh.stop();
        library.stop();
        select("");
        emit outputs({});
    });
    connect(&session, &Session::event, this, &MusicAssistant::handle);
    connect(&session, &Session::error, this, &Provider::failure);
}
Media MusicAssistant::media(QJsonObject item) const {
    auto obj = item["media_item"].isObject() ? item["media_item"].toObject() : item;
    QStringList names;
    for (QJsonValue a : obj["artists"].toArray())
        names << a["name"].toString();
    if (names.empty() && obj["media_type"] == "playlist")
        names << obj["owner"].toString();
    auto image = item["image"].toObject();
    auto findImage = [&image](QJsonValue source) {
        if (!image.isEmpty())
            return;
        for (QJsonValue img : source["metadata"]["images"].toArray()) {
            if (img["type"] == "thumb") {
                image = img.toObject();
                break;
            }
        }
        if (image.isEmpty())
            image = source["image"].toObject();
    };
    findImage(obj);
    findImage(obj["album"]);
    QString art;
    if (auto id = image["proxy_id"].toString(); !id.isEmpty()) {
        QUrl url = session.base;
        url.setPath(url.path() + "/imageproxy/" + id);
        url.setQuery("size=512");
        art = url.toString();
    } else if (image["remotely_accessible"].toBool() &&
               image["path"].toString().startsWith("https://"))
        art = image["path"].toString();
    return {obj["uri"].toString(),
            obj["name"].toString(item["name"].toString()),
            names.join(", "),
            art,
            obj["media_type"].toString("track"),
            obj["duration"].toInt(item["duration"].toInt()),
            obj["year"].toInt()};
}
void MusicAssistant::browse(int ticket, QString category, QString query, QString parent,
                            int offset) {
    constexpr int page = 60;
    QString command;
    QJsonObject args;
    if (category == "search") {
        command = "music/search";
        args = {{"search_query", query},
                {"media_types", QJsonArray{"album", "track", "artist", "playlist"}},
                {"limit", 25}};
    } else if (!parent.isEmpty()) {
        // MA URI: provider://media_type/item_id (item_id may contain slashes).
        auto sep = parent.indexOf("://");
        auto path = parent.mid(sep + 3);
        auto kind = path.section('/', 0, 0);
        if (sep < 1 || !QStringList{"album", "artist", "playlist"}.contains(kind)) {
            emit failure("Référence musicale invalide");
            return;
        }
        command = "music/" + kind + "s/" + kind + "_tracks";
        args = {{"item_id", path.section('/', 1)},
                {"provider_instance_id_or_domain", parent.left(sep)}};
    } else {
        command = "music/" + category + "/library_items";
        args = {{"limit", page}, {"offset", offset}};
    }
    session.request(command, args, [=, this](QJsonValue data) {
        QVariantList rows;
        auto append = [&](QJsonArray items) {
            for (auto i : items)
                rows << media(i.toObject()).view();
        };
        if (category == "search") {
            for (auto key : {"albums", "artists", "playlists", "tracks"})
                append(data[key].toArray());
        } else
            append(data.toArray());
        emit results(ticket, rows, parent.isEmpty() && category != "search" && rows.size() == page);
    });
}
void MusicAssistant::devices() {
    session.request("players/all", {{"return_unavailable", false}}, [this](QJsonValue data) {
        QList<Output> list;
        for (QJsonValue p : data.toArray()) {
            Output output{
                p["player_id"].toString(), p["name"].toString(), p["volume_level"].toInt(-1), {}};
            for (QJsonValue protocol : p["output_protocols"].toArray()) {
                if (protocol["protocol_domain"] == "sendspin" &&
                    protocol["available"].toBool(true) && !protocol["is_native"].toBool())
                    output.endpoints << protocol["output_protocol_id"].toString();
            }
            list << output;
        }
        emit outputs(list);
    });
}
void MusicAssistant::select(QString id) {
    queueRefresh.stop();
    player = id;
    queue = id;
    ++revision;
    emit timeline({});
    emit upcoming({});
    if (!id.isEmpty())
        sync();
}
void MusicAssistant::sync() {
    auto rev = ++revision;
    session.request(
        "player_queues/get_active_queue", {{"player_id", player}}, [this, rev](QJsonValue q) {
            if (rev != revision)
                return;
            queue = q["queue_id"].toString(player);
            int index = q["current_index"].toInt(-1);
            auto state = q["state"].toString();
            double elapsed = q["elapsed_time"].toDouble();
            auto stamp = q["elapsed_time_last_updated"].toDouble();
            if (state == "playing" && stamp > 0) {
                auto delta = QDateTime::currentMSecsSinceEpoch() / 1000. - stamp;
                if (delta > 0 && delta < 86400)
                    elapsed += delta * q["playback_speed"].toDouble(1);
            }
            emit timeline({queue, state, q["repeat_mode"].toString(), q["shuffle_enabled"].toBool(),
                           index, int(elapsed), media(q["current_item"].toObject())});
            session.request("player_queues/items",
                            {{"queue_id", queue}, {"offset", index + 1}, {"limit", 100}},
                            [this, rev, index](QJsonValue items) {
                                if (rev != revision)
                                    return;
                                QVariantList rows;
                                for (auto i : items.toArray()) {
                                    auto row = media(i.toObject()).view();
                                    row["index"] = index + 1 + rows.size();
                                    rows << row;
                                }
                                emit upcoming(rows);
                            });
        });
}
void MusicAssistant::handle(QString name, QString id, QJsonValue data) {
    if (name == "queue_time_updated") {
        if (id == queue)
            emit elapsed(int(data.toDouble()));
        return;
    }
    if (name.startsWith("player_") && !refresh.isActive())
        refresh.start(150);
    if (name.startsWith("media_item_") && !library.isActive())
        library.start(1200);
    if (!player.isEmpty() && (id == player || id == queue) &&
        (name.startsWith("queue_") || name == "player_updated") && !queueRefresh.isActive())
        queueRefresh.start(80);
}
void MusicAssistant::play(QString key, QString start, bool shuffle) {
    QJsonObject args{
        {"queue_id", queue}, {"media", key}, {"option", "replace"}, {"shuffle", shuffle}};
    if (!start.isEmpty())
        args["start_item"] = start;
    session.request("player_queues/play_media", args);
}
void MusicAssistant::control(QString action, int value) {
    QJsonObject args{{"player_id", player}};
    if (action == "volume_set")
        args["volume_level"] = qBound(0, value, 100);
    else if (action == "seek")
        args["position"] = qMax(0, value);
    else if (action == "shuffle" || action == "repeat" || action == "play_index") {
        args = {{"queue_id", queue}};
        if (action == "shuffle")
            args["shuffle_enabled"] = bool(value);
        if (action == "repeat")
            args["repeat_mode"] = QStringList{"off", "all", "one"}.at(qBound(0, value, 2));
        if (action == "play_index")
            args["index"] = value;
        session.request("player_queues/" + action, args);
        return;
    } else if (!QStringList{"play", "pause", "next", "previous", "play_pause", "stop"}.contains(
                   action))
        return;
    session.request("players/cmd/" + action, args);
}
void MusicAssistant::enqueue(QString key, bool next) {
    session.request("player_queues/play_media",
                    {{"queue_id", queue}, {"media", key}, {"option", next ? "next" : "add"}});
}
