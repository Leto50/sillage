#include "malisting.h"
#include "mauri.h"
#include "musicassistant.h"
#include <memory>
#include <utility>

// The library may hold an album only by its name (see standsForName). The server then lists the
// songs that the library has and nothing else: no picture, no year and no other song. The web
// addresses of these songs tell where the whole album is.

void MusicAssistant::readAlbum(const QString &key, std::shared_ptr<AlbumRead> album,
                               std::function<void()> described, std::function<void()> done) {
    const auto ref = parseMediaUri(key);
    const auto arrived = afterAll(2, std::move(done));
    session.request(
        "music/item_by_uri", {{"uri", key}},
        [album, described = std::move(described), arrived](QJsonValue data) {
            album->record = data.toObject();
            described();
            arrived();
        },
        arrived, true);
    session.request(
        "music/albums/album_tracks",
        {{"item_id", ref.id}, {"provider_instance_id_or_domain", ref.provider}, everything},
        [album, arrived](QJsonValue data) {
            album->songs = data.toArray();
            album->answered = true;
            arrived();
        },
        arrived, true);
}

void MusicAssistant::browseAlbum(int ticket, const QString &key) {
    const auto own = std::make_shared<AlbumRead>(), whole = std::make_shared<AlbumRead>();
    const auto describe = [this, key, own, whole] {
        auto album = media(own->record);
        complete(album, media(whole->record));
        if (album.art.isEmpty())
            album.art = media(own->songs.first().toObject()).art;
        album.kind = "album";
        album.key = key;
        emit mediaResolved(album);
    };
    const auto arrived = assemble(this, 1, [=, this](bool finished) {
        if (!own->answered && !whole->answered) {
            if (finished)
                emit browseFailed(ticket);
            return;
        }
        WholeAlbum album{whole->answered ? whole->key : QString(), {}};
        auto songs = joinAlbum(listed(whole->songs), listed(own->songs), album.places);
        if (const auto title = media(own->record).title; !title.isEmpty()) {
            describe();
            // A song of the service leads back to this page, and not to a second one of the album.
            for (auto &song : songs)
                song.album = {key, title, "album"};
        }
        if (finished && whole->key == album.key)
            wholeAlbums.insert(key, album);
        emit results(ticket, songs, !finished);
    });
    readAlbum(key, own, describe, [=, this] {
        if (heldByName(own->record))
            whole->key = albumPlace(own->songs);
        if (whole->key.isEmpty())
            arrived();
        else
            readAlbum(whole->key, whole, describe, arrived);
    });
}

void MusicAssistant::coverAlbums(const QList<Media> &rows, std::function<void(QList<Media>)> done) {
    const auto bare = [](const Media &row) {
        return row.kind == "album" && row.art.isEmpty() &&
               parseMediaUri(row.key).provider == "library";
    };
    const auto covered = [this, rows, bare] {
        auto complete = rows;
        for (auto &row : complete)
            if (bare(row))
                row.art = songCovers.value(row.key);
        return complete;
    };
    QStringList missing;
    for (const auto &row : rows)
        if (bare(row) && !songCovers.contains(row.key))
            missing << row.key;
    // The list appears once. A picture that comes too late waits for its next visit.
    const auto shown = std::make_shared<bool>(false);
    const auto arrived = assemble(this, int(missing.size()), [=](bool) {
        if (!std::exchange(*shown, true))
            done(covered());
    });
    for (const auto &key : std::as_const(missing))
        session.request(
            "music/albums/album_tracks",
            {{"item_id", parseMediaUri(key).id},
             {"provider_instance_id_or_domain", "library"},
             {"in_library_only", true},
             {"limit", 1}},
            [this, key, arrived](QJsonValue songs) {
                songCovers.insert(key, media(songs.toArray().first().toObject()).art);
                arrived();
            },
            arrived, true);
}

void MusicAssistant::findWhole(const QString &key, std::function<void(WholeAlbum)> done) {
    const auto ref = parseMediaUri(key);
    if (ref.provider != "library" || ref.kind != "album" || wholeAlbums.contains(key)) {
        done(wholeAlbums.value(key));
        return;
    }
    const auto unknown = [done] { done({}); };
    session.request(
        "music/item_by_uri", {{"uri", key}},
        [this, key, ref, done, unknown](QJsonValue record) {
            if (!heldByName(record)) {
                wholeAlbums.insert(key, {});
                done({});
                return;
            }
            session.request(
                "music/albums/album_tracks",
                {{"item_id", ref.id},
                 {"provider_instance_id_or_domain", ref.provider},
                 {"in_library_only", true},
                 everything},
                [this, key, done](QJsonValue songs) {
                    const WholeAlbum album{albumPlace(songs.toArray()), {}};
                    wholeAlbums.insert(key, album);
                    done(album);
                },
                unknown, true);
        },
        unknown, true);
}

void MusicAssistant::play(QString key, QString start, bool shuffle) {
    // Only the latest choice plays, even if the look up of an earlier one ends after it.
    findWhole(key, [this, key, start, shuffle, choice = ++choices](const WholeAlbum &album) {
        if (choice != choices)
            return;
        // The server plays nothing when the album does not have the song to start from.
        const bool whole =
            !album.key.isEmpty() && (start.isEmpty() || album.places.contains(start));
        QJsonObject args{{"queue_id", queue},
                         {"media", whole ? album.key : key},
                         {"option", "replace"},
                         {"shuffle", shuffle}};
        if (!start.isEmpty())
            args["start_item"] = whole ? album.places.value(start) : start;
        session.request("player_queues/play_media", args);
    });
}

void MusicAssistant::enqueue(QString key, bool next) {
    findWhole(key, [this, key, next](const WholeAlbum &album) {
        session.request("player_queues/play_media",
                        {{"queue_id", queue},
                         {"media", album.key.isEmpty() ? key : album.key},
                         {"option", next ? "next" : "add"}});
    });
}

void MusicAssistant::addToPlaylist(int ticket, QString key, QStringList media) {
    const auto whole = std::make_shared<QStringList>(media);
    const auto arrived =
        afterAll(media.size(), [this, ticket, key, whole] { playlists.add(ticket, key, *whole); });
    for (qsizetype at = 0; at < media.size(); ++at)
        findWhole(media[at], [whole, at, arrived](const WholeAlbum &album) {
            if (!album.key.isEmpty())
                (*whole)[at] = album.key;
            arrived();
        });
}
