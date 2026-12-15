#include "musicassistant.h"
#include "tls.h"
#include <QDateTime>
QNetworkAccessManager *MusicAssistant::artworkNetwork(QObject *parent) const {
    return new ArtworkNetwork(parent);
}

MusicAssistant::MusicAssistant() {
    queueRefresh.setSingleShot(true);
    connect(&queueRefresh, &QTimer::timeout, this, &MusicAssistant::sync);
    refresh.setSingleShot(true);
    library.setSingleShot(true);
    connect(&library, &QTimer::timeout, this, &Provider::libraryChanged);
    connect(&refresh, &QTimer::timeout, this, &MusicAssistant::devices);
    connect(&session, &Session::ready, this, &MusicAssistant::devices);
    connect(&session, &Session::lost, this, [this] {
        ++deviceRevision;
        refresh.stop();
        library.stop();
        select("");
        emit outputs({});
    });
    connect(&session, &Session::event, this, &MusicAssistant::handle);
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
void MusicAssistant::browse(int ticket, Section category, QString query, QString parent,
                            int offset) {
    constexpr int page = 60;
    QString command;
    QJsonObject args;
    if (category == Section::Search) {
        command = "music/search";
        args = {{"search_query", query},
                {"media_types", QJsonArray{"album", "track", "artist", "playlist"}},
                {"limit", 25}};
    } else if (category == Section::Detail) {
        // MA URI: provider://media_type/item_id (item_id may contain slashes).
        auto sep = parent.indexOf("://");
        auto path = parent.mid(sep + 3);
        auto kind = path.section('/', 0, 0);
        if (sep < 1 || !QStringList{"album", "artist", "playlist"}.contains(kind)) {
            emit browseFailed(ticket);
            emit settings.failure({ErrorKind::Catalog, "Référence musicale invalide"});
            return;
        }
        command = "music/" + kind + "s/" + kind + "_tracks";
        args = {{"item_id", path.section('/', 1)},
                {"provider_instance_id_or_domain", parent.left(sep)}};
    } else {
        QString name;
        switch (category) {
        case Section::Albums:
            name = "albums";
            break;
        case Section::Artists:
            name = "artists";
            break;
        case Section::Tracks:
            name = "tracks";
            break;
        case Section::Playlists:
            name = "playlists";
            break;
        default:
            return;
        }
        command = "music/" + name + "/library_items";
        args = {{"limit", page}, {"offset", offset}};
    }
    session.request(
        command, args,
        [=, this](QJsonValue data) {
            QList<Media> rows;
            auto append = [&](QJsonArray items) {
                for (auto i : items)
                    rows << media(i.toObject());
            };
            if (category == Section::Search) {
                for (auto key : {"albums", "artists", "playlists", "tracks"})
                    append(data[key].toArray());
            } else
                append(data.toArray());
            emit results(ticket, rows,
                         parent.isEmpty() && category != Section::Search && rows.size() == page);
        },
        [this, ticket] { emit browseFailed(ticket); });
}
void MusicAssistant::devices() {
    const int rev = ++deviceRevision;
    session.request("players/all", {{"return_unavailable", false}}, [this, rev](QJsonValue data) {
        if (rev != deviceRevision)
            return;
        QList<Output> list;
        QHash<QString, QString> routes;
        for (QJsonValue p : data.toArray()) {
            if (!p["available"].toBool(true))
                continue;
            const auto features = p["supported_features"].toArray();
            const bool volume =
                features.contains("volume_set") && p["volume_control"].toString() != "none";
            Output output{p["player_id"].toString(), p["name"].toString(),
                          volume ? p["volume_level"].toInt(-1) : -1, features.contains("pause")};
            // A grouped or merged player may route the first track to another speaker.
            const auto protocols = p["output_protocols"].toArray();
            const auto members = p["group_members"].toArray();
            const bool standalone =
                p["synced_to"].toString().isEmpty() &&
                (members.isEmpty() || (members.size() == 1 && members.first() == output.id));
            if (standalone && protocols.size() == 1) {
                const auto protocol = protocols.first();
                if (protocol["protocol_domain"] == "sendspin" && protocol["available"].toBool(true))
                    routes.insert(protocol["output_protocol_id"].toString(), output.id);
            } else if (standalone && protocols.isEmpty() && p["provider"] == "sendspin") {
                routes.insert(output.id, output.id);
            }
            list << output;
        }
        settings.updateRoutes(routes);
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
            auto repeat = q["repeat_mode"].toString();
            emit timeline({state == "playing"  ? Transport::Playing
                           : state == "paused" ? Transport::Paused
                                               : Transport::Stopped,
                           repeat == "one"   ? Repeat::One
                           : repeat == "all" ? Repeat::All
                                             : Repeat::Off,
                           q["shuffle_enabled"].toBool(), index, int(elapsed),
                           media(q["current_item"].toObject())});
            session.request("player_queues/items",
                            {{"queue_id", queue}, {"offset", index + 1}, {"limit", 100}},
                            [this, rev, index](QJsonValue items) {
                                if (rev != revision)
                                    return;
                                QList<QueueItem> rows;
                                for (auto i : items.toArray())
                                    rows.append({media(i.toObject()), index + 1 + int(rows.size()),
                                                 i.toObject()["queue_item_id"].toString()});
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
void MusicAssistant::control(Action action, int value) {
    QJsonObject args{{"player_id", player}};
    QString command;
    switch (action) {
    case Action::Play:
        command = "play";
        break;
    case Action::Pause:
        command = "pause";
        break;
    case Action::Toggle:
        command = "play_pause";
        break;
    case Action::Stop:
        command = "stop";
        break;
    case Action::Next:
        command = "next";
        break;
    case Action::Previous:
        command = "previous";
        break;
    case Action::Volume:
        command = "volume_set";
        args["volume_level"] = qBound(0, value, 100);
        break;
    case Action::Seek:
        command = "seek";
        args["position"] = qMax(0, value);
        break;
    case Action::Shuffle:
        session.request("player_queues/shuffle",
                        {{"queue_id", queue}, {"shuffle_enabled", bool(value)}});
        return;
    case Action::RepeatMode:
        session.request(
            "player_queues/repeat",
            {{"queue_id", queue},
             {"repeat_mode", QStringList{"off", "all", "one"}.at(qBound(0, value, 2))}});
        return;
    case Action::Jump:
        session.request("player_queues/play_index", {{"queue_id", queue}, {"index", value}});
        return;
    default:
        return;
    }
    session.request("players/cmd/" + command, args);
}
void MusicAssistant::enqueue(QString key, bool next) {
    session.request("player_queues/play_media",
                    {{"queue_id", queue}, {"media", key}, {"option", next ? "next" : "add"}});
}
