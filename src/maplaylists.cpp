#include "maplaylists.h"
#include "mauri.h"
#include <algorithm>
#include <utility>

namespace {
QJsonObject address(const QString &id) {
    return {{"item_id", id}, {"provider_instance_id_or_domain", "library"}};
}
// Some tracks have no position. They are in the order of the playlist.
int positionAt(const QJsonArray &rows, qsizetype at) {
    return rows.at(at)["position"].toInt(int(at) + 1);
}
} // namespace

void MaPlaylists::reset() {
    writer = manager = editorsKnown = false;
    facts.clear();
    tasks.clear();
    editors.clear();
    // The server still has the former rows of an edited playlist, so `stale` stays.
}
void MaPlaylists::setProviders(const QJsonArray &providers) {
    editors.clear();
    for (const QJsonValue provider : providers)
        if (provider["supported_features"].toArray().contains("playlist_tracks_edit"))
            editors << provider["instance_id"].toString();
    editorsKnown = true;
    emit learned();
}
MaPlaylists::Facts MaPlaylists::describe(const QJsonObject &item) {
    Facts found;
    if (item["provider"] == "library")
        found.id = item["item_id"].toString();
    found.editable = item["is_editable"].toBool() && !item["is_dynamic"].toBool();
    const auto mappings = item["provider_mappings"].toArray();
    for (const QJsonValue mapping : mappings) {
        found.providers << mapping["provider_instance"].toString();
        if (found.origin.isEmpty())
            found.origin = mapping["item_id"].toString();
    }
    found.own = mappings.size() == 1 && mappings.first()["provider_domain"] == "builtin";
    found.providers.sort();
    const auto access = item["access"];
    found.owners = item.contains("access");
    found.restricted = access.isObject();
    found.owner = access["owner"].toString();
    found.collaborative = access["collaborative"].toBool();
    return found;
}
bool MaPlaylists::learn(const QJsonObject &item, const QString &alias) {
    // Short references do not say whether the playlist can be edited.
    if (item["media_type"] != "playlist" || !item["is_editable"].isBool())
        return false;
    const auto found = describe(item);
    bool news = false;
    for (const auto &key : {item["uri"].toString(), alias}) {
        if (key.isEmpty() || (facts.contains(key) && facts.value(key) == found))
            continue;
        facts.insert(key, found);
        news = true;
    }
    return news;
}
std::optional<PlaylistRights> MaPlaylists::rights(const QString &key) const {
    const auto known = facts.constFind(key);
    if (known == facts.cend())
        return {};
    const auto &playlist = *known;
    PlaylistRights rights;
    if (!writer || !playlist.editable || playlist.id.isEmpty())
        return rights;
    const bool managed = manager || !playlist.restricted ||
                         (!playlist.owner.isEmpty() && playlist.owner == session.user);
    const bool service =
        !editorsKnown || std::ranges::any_of(playlist.providers, [this](const QString &provider) {
            return editors.contains(provider);
        });
    rights.tracks = service && (managed || playlist.collaborative);
    // The server never passes a new name on to a music service, and removing such a playlist from
    // the library does not delete it there.
    rights.rename = playlist.own && managed && (manager || playlist.owners);
    rights.erase = playlist.own && managed;
    return rights;
}
MaPlaylists::Failure MaPlaylists::refusal(int ticket) {
    return [this, ticket] {
        // The session reports the server's own words right after this, when there are any.
        emit problem(tr("The source did not confirm this change."));
        emit failed(ticket);
    };
}
void MaPlaylists::tracks(const QString &id, bool fresh, std::function<void(QJsonArray)> done,
                         Failure failed) {
    auto args = address(id);
    args["limit"] = 0;
    if (fresh)
        args["force_refresh"] = true;
    session.request(
        "music/playlists/playlist_tracks", args,
        [done = std::move(done)](QJsonValue rows) { done(rows.toArray()); }, std::move(failed),
        true);
}
void MaPlaylists::confirm(const QString &key, std::function<void(QJsonObject)> done,
                          Failure failed) {
    // The server may give the ID of a deleted playlist to the next one.
    const auto seen = facts.value(key);
    session.request(
        "music/playlists/get", address(seen.id),
        [this, seen, done = std::move(done), failed](QJsonValue data) {
            const auto item = data.toObject();
            if (const auto now = describe(item); now.id == seen.id && now.origin == seen.origin)
                done(item);
            else
                failed();
        },
        failed, true);
}
void MaPlaylists::create(int ticket, const QString &name) {
    session.request(
        "music/playlists/create_playlist", {{"name", name}},
        [this, ticket](QJsonValue data) {
            const auto item = data.toObject();
            learn(item);
            emit edited(ticket, item, 0);
        },
        refusal(ticket), true);
}
void MaPlaylists::rename(int ticket, const QString &key, const QString &name) {
    confirm(
        key,
        [this, ticket, name](QJsonObject item) {
            const auto id = item["item_id"];
            item["name"] = name;
            // The server derives it from the name.
            item.remove("sort_name");
            session.request(
                "music/playlists/update", {{"item_id", id}, {"update", item}, {"overwrite", true}},
                [this, ticket](QJsonValue data) { emit edited(ticket, data.toObject(), 0); },
                refusal(ticket), true);
        },
        refusal(ticket));
}
void MaPlaylists::add(int ticket, const QString &key, const QStringList &media) {
    const auto id = facts.value(key).id;
    // The server skips tracks that the playlist holds, and may still say that it added them. Only
    // the size tells.
    tracks(
        id, false,
        [this, ticket, key, id, media](QJsonArray before) {
            const auto count = before.size();
            const auto finish = [this, ticket, id, count] {
                tracks(
                    id, true,
                    [this, ticket, count](QJsonArray after) {
                        emit edited(ticket, {}, qMax(0, int(after.size() - count)));
                    },
                    refusal(ticket));
            };
            session.request(
                "music/playlists/add_playlist_tracks",
                {{"db_playlist_id", id}, {"uris", QJsonArray::fromStringList(media)}},
                [this, ticket, finish](QJsonValue task) {
                    follow(task, finish, [this, ticket] { emit failed(ticket); });
                },
                refusal(ticket), true);
        },
        refusal(ticket));
}
void MaPlaylists::remove(int ticket, const QList<PlaylistOccurrence> &rows) {
    if (rows.isEmpty()) {
        emit failed(ticket);
        return;
    }
    const auto playlist = rows.first().playlist;
    const auto id = facts.value(playlist).id;
    // Positions are the only identity that the server offers. 2.11 compares the addresses itself,
    // and 2.10 ignores them and removes whatever is there, so look right before removing.
    tracks(
        id, true,
        [this, ticket, id, playlist, rows](QJsonArray songs) {
            QHash<int, QString> held;
            for (qsizetype at = 0; at < songs.size(); ++at)
                held.insert(positionAt(songs, at), songs.at(at)["uri"].toString());
            const bool same = std::ranges::all_of(rows, [&](const PlaylistOccurrence &row) {
                return held.value(row.entry.toInt()) == row.key;
            });
            stale.insert(playlist);
            if (!same) {
                emit problem(tr("This playlist changed in the meantime. Nothing was removed."));
                emit failed(ticket);
                return;
            }
            QJsonArray positions, addresses;
            for (const auto &row : rows) {
                positions << row.entry.toInt();
                addresses << row.key;
            }
            session.request(
                "music/playlists/remove_playlist_tracks",
                {{"db_playlist_id", id}, {"positions_to_remove", positions}, {"uris", addresses}},
                [this, ticket](QJsonValue task) {
                    follow(
                        task, [this, ticket] { emit edited(ticket, {}, 0); },
                        [this, ticket] { emit failed(ticket); });
                },
                refusal(ticket), true);
        },
        refusal(ticket));
}
void MaPlaylists::erase(int ticket, const QString &key) {
    confirm(
        key,
        [this, ticket, key](QJsonObject item) {
            session.request(
                "music/library/remove_item",
                {{"media_type", "playlist"}, {"library_item_id", item["item_id"]}},
                [this, ticket, key](QJsonValue) {
                    facts.remove(key);
                    emit edited(ticket, {}, 0);
                },
                refusal(ticket), true);
        },
        refusal(ticket));
}
void MaPlaylists::follow(const QJsonValue &task, std::function<void()> done, Failure failed) {
    const auto id = task["id"].toString();
    tasks.insert(id, {std::move(done), std::move(failed)});
    settle(task);
    // It may have ended before this answer.
    if (tasks.contains(id))
        ask(id);
}
void MaPlaylists::ask(const QString &task) {
    session.request(
        "tasks/get", {{"task_id", task}}, [this](QJsonValue data) { settle(data); }, {}, true);
    // Events report the end. Ask again only when none came for a long time.
    QTimer::singleShot(60000, this, [this, task] {
        if (tasks.contains(task))
            ask(task);
    });
}
void MaPlaylists::settle(const QJsonValue &task) {
    const auto id = task["id"].toString(), status = task["status"].toString();
    if (!tasks.contains(id) || QStringList{"idle", "pending", "running"}.contains(status))
        return;
    const auto watch = tasks.take(id);
    // A partial success skipped some tracks. What was added is counted.
    if (status == "success" || status == "partial_success") {
        watch.done();
        return;
    }
    const auto reason = task["last_error"].toString();
    emit problem(reason.isEmpty() ? tr("The playlist could not be changed.") : reason);
    watch.failed();
}
void MaPlaylists::handle(const QString &name, const QString &id, const QJsonValue &data) {
    if (name == "tasks_updated") {
        if (!tasks.isEmpty())
            for (const QJsonValue task : data.toArray())
                settle(task);
        return;
    }
    if (parseMediaUri(id).kind != "playlist")
        return;
    if (name == "media_item_added" || name == "media_item_updated") {
        if (learn(data.toObject()))
            emit learned();
    } else if (name == "media_item_deleted") {
        facts.remove(id);
        emit removed(id);
    }
}
