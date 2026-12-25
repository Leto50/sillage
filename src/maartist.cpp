#include "malisting.h"
#include "mauri.h"
#include "musicassistant.h"
#include <QJsonArray>
#include <QRegularExpression>
#include <memory>

namespace {
constexpr int similarLimit = 24;
// The page of an artist asks this many services for their catalog.
constexpr int servicesAtOnce = 4;
// The page shows a biography as it is, but some services write simple HTML in it.
QString plainText(QString text) {
    static const QRegularExpression breaks(R"(<\s*(?:br|/p|/li|/div)\b[^<>]*>)",
                                           QRegularExpression::CaseInsensitiveOption),
        tags(R"(</?[a-zA-Z][^<>]*>)"), gaps(R"(\n\s*\n\s*)");
    text.replace(breaks, "\n").remove(tags);
    static const QList<std::pair<QString, QString>> signs{
        {"&nbsp;", " "}, {"&quot;", "\""}, {"&#39;", "'"}, {"&apos;", "'"},
        {"&lt;", "<"},   {"&gt;", ">"},    {"&amp;", "&"}};
    for (const auto &[code, sign] : signs)
        text.replace(code, sign);
    return text.replace(gaps, "\n\n").trimmed();
}
} // namespace

// Everything about an item. Lists use media(), so that their rows do not carry a biography each.
Media MusicAssistant::profile(const QJsonObject &item) const {
    auto artist = media(item);
    if (artist.kind != "artist")
        return artist;
    const QJsonValue metadata = item["metadata"];
    // Fan art is a plain picture. The other wide one may carry the name of the artist.
    for (const auto *type : {"fanart", "landscape"})
        for (const QJsonValue image : metadata["images"].toArray())
            if (artist.wideArt.isEmpty() && image["type"] == type)
                artist.wideArt = imageAddress(image);
    artist.biography = plainText(metadata["description"].toString());
    for (const QJsonValue genre : metadata["genres"].toArray())
        artist.genres << genre.toString();
    // The server keeps them in a set, so their order means nothing.
    artist.genres.sort(Qt::CaseInsensitive);
    // A date may stop at its year.
    const int year = metadata["life_span"]["begin"].toString().left(4).toInt();
    const auto entity = metadata["artist_entity_type"].toString();
    if (entity == "person")
        artist.born = year;
    else if (QStringList{"group", "orchestra", "choir"}.contains(entity))
        artist.formed = year;
    return artist;
}

// One address per music service. Local files are in the library already.
QStringList MusicAssistant::serviceCopies(const QJsonValue &item) {
    QStringList found, services;
    for (const QJsonValue copy : item["provider_mappings"].toArray()) {
        const auto service = copy["provider_domain"].toString(), id = copy["item_id"].toString();
        if (service.startsWith("filesystem_") || services.contains(service) ||
            standsForName(service, id) || !copy["available"].toBool(true))
            continue;
        services << service;
        found << mediaUri(copy["provider_instance"].toString(), item["media_type"].toString(), id);
    }
    return found.mid(0, servicesAtOnce);
}

void MusicAssistant::findArtist(const QString &name, std::function<void(QString)> done) {
    session.request(
        "music/search",
        {{"search_query", name}, {"media_types", QJsonArray{"artist"}}, {"limit", 10}},
        [this, name, done](QJsonValue data) {
            for (const QJsonValue artist : data["artists"].toArray()) {
                if (artist["name"].toString().compare(name, Qt::CaseInsensitive) != 0)
                    continue;
                if (const auto copies = serviceCopies(artist); !copies.isEmpty())
                    return done(copies.first());
            }
            done({});
        },
        [done] { done({}); }, true);
}

void MusicAssistant::browseArtist(int ticket, const QString &key) {
    const auto ref = parseMediaUri(key);
    if (standsForName(ref.provider, ref.id)) {
        findArtist(ref.id, [this, ticket, key](const QString &address) {
            if (address.isEmpty())
                emit browseFailed(ticket);
            else
                describeArtist(ticket, key, address);
        });
        return;
    }
    describeArtist(ticket, key, key);
}

void MusicAssistant::describeArtist(int ticket, const QString &key, const QString &address) {
    session.request(
        "music/item_by_uri", {{"uri", address}},
        [this, ticket, key, address](QJsonValue data) {
            const auto record = data.toObject();
            auto artist = profile(record);
            const auto ref = parseMediaUri(artist.key);
            learnName(artist.key, key);
            ArtistRead read{key, ref.valid() && ref.kind == "artist" ? artist.key : address,
                            artist.title};
            if (!artist.key.isEmpty()) {
                artist.key = key;
                emit mediaResolved(artist);
            }
            // The library lists its own part only, so ask each service for its catalog.
            if (parseMediaUri(read.address).provider == "library")
                read.services = serviceCopies(record);
            if (!read.services.isEmpty() || !heldByName(record))
                return listArtist(ticket, read);
            findArtist(read.name, [this, ticket, read](const QString &found) mutable {
                read.guessed = !found.isEmpty();
                if (read.guessed)
                    read.services << found;
                listArtist(ticket, read);
            });
        },
        [this, ticket, key, address] { listArtist(ticket, {key, address, {}}); });
}

void MusicAssistant::listArtist(int ticket, const ArtistRead &artist) {
    const auto lists = std::make_shared<ArtistLists>();
    const int parts = 3 + int(artist.services.size());
    const auto arrived = assemble(this, parts, [this, ticket, artist, lists, parts](bool whole) {
        if (lists->failures == parts) {
            emit browseFailed(ticket);
            return;
        }
        const auto rows = artistRows(artist, *lists);
        if (whole || !rows.isEmpty())
            emit results(ticket, rows, !whole);
    });
    const auto ask = [this, lists, arrived](const char *list, const QString &address,
                                            QJsonArray ArtistLists::*part) {
        const auto ref = parseMediaUri(address);
        session.request(
            QString("music/artists/") + list,
            {{"item_id", ref.id}, {"provider_instance_id_or_domain", ref.provider}, everything},
            [lists, part, arrived](QJsonValue data) {
                for (const auto &item : data.toArray())
                    ((*lists).*part).append(item);
                arrived();
            },
            [lists, arrived] {
                ++lists->failures;
                arrived();
            },
            true);
    };
    ask("top_tracks", artist.address, &ArtistLists::ranking);
    ask("artist_tracks", artist.address, &ArtistLists::songs);
    ask("artist_albums", artist.address, &ArtistLists::albums);
    for (const auto &service : artist.services)
        ask("artist_albums", service, &ArtistLists::releases);
}

QList<Media> MusicAssistant::artistRows(const ArtistRead &artist, const ArtistLists &lists) const {
    auto albums = listed(lists.albums), songs = listed(lists.songs);
    auto releases = listed(lists.releases);
    // The songs of an album tell where it is when the library has only its name.
    for (qsizetype at = 0; at < albums.size(); ++at)
        if (heldByName(lists.albums[at]))
            albums[at].addresses << albumPlace(lists.songs, albums[at].media.key);
    // Two artists may share a name. The one that was found is this one when it made its albums.
    if (artist.guessed && !meet(releases, albums))
        releases.clear();
    auto discography = joinReleases(albums, releases);
    for (auto &album : discography)
        for (const auto &song : std::as_const(songs))
            if (album.art.isEmpty() && song.media.album.key == album.key)
                album.art = song.media.art;
    auto rows = joinSongs(listed(lists.ranking), songs);
    for (auto &song : rows)
        for (auto &credit : song.artists)
            if (const auto ref = parseMediaUri(credit.key);
                standsForName(ref.provider, ref.id) && credit.title == artist.name)
                credit.key = artist.key;
    return rows + discography;
}

void MusicAssistant::requestSimilar(int ticket, QString key) {
    const auto ref = parseMediaUri(key);
    if (!ref.valid() || ref.kind != "artist")
        return;
    if (standsForName(ref.provider, ref.id)) {
        findArtist(ref.id,
                   [this, ticket](const QString &address) { requestSimilar(ticket, address); });
        return;
    }
    // The server asks its music services on a first visit, so the answer may take a while.
    session.request(
        "music/artists/similar_artists",
        {{"item_id", ref.id},
         {"provider_instance_id_or_domain", ref.provider},
         {"limit", similarLimit}},
        [this, ticket](QJsonValue data) {
            QList<Media> artists;
            for (const auto &item : data.toArray())
                artists << media(item.toObject());
            emit similarFound(ticket, artists);
        },
        {}, true);
}
