#include "malisting.h"
#include "mauri.h"
#include <QTimer>
#include <algorithm>
#include <memory>
#include <optional>

namespace {
// Long enough for the usual answer of a service, short enough to not look stuck.
constexpr int patience = 1500;

template <typename List> bool overlap(const List &one, const List &other) {
    return std::ranges::any_of(
        one, [&](const auto &value) { return !value.isEmpty() && other.contains(value); });
}
bool sameAddress(const Listed &one, const Listed &other) {
    return overlap(one.addresses, other.addresses);
}
bool sameRecording(const Listed &one, const Listed &other) {
    return overlap(one.media.isrcs, other.media.isrcs);
}
// Some services repeat the kind of a release in its name.
QString plainTitle(const Media &media) {
    static const QRegularExpression kind(R"(\s+-\s+(?:single|ep)$)");
    return media.title.toCaseFolded().simplified().remove(kind);
}
bool sameTitle(const Media &one, const Media &other) {
    return plainTitle(one) == plainTitle(other) &&
           one.version.compare(other.version, Qt::CaseInsensitive) == 0;
}
// An unknown year or kind contradicts nothing.
bool sameRelease(const Media &one, const Media &other) {
    const auto apart = [](const Media &single, const Media &album) {
        return single.albumType == "single" && album.albumType == "album";
    };
    return sameTitle(one, other) && (!one.year || !other.year || one.year == other.year) &&
           !apart(one, other) && !apart(other, one);
}
// The library's own version of an item leaves the list, so that nothing else can claim it.
template <typename... Same>
std::optional<Listed> take(QList<Listed> &library, const Listed &item, Same... same) {
    std::optional<Listed> own;
    const auto search = [&](auto matches) {
        const auto at = std::ranges::find_if(
            library, [&](const Listed &candidate) { return matches(candidate, item); });
        if (at == library.end())
            return false;
        own = *at;
        library.erase(at);
        return true;
    };
    // From the surest match to the least sure one.
    (search(same) || ...);
    return own;
}
QString songAlbum(const QJsonValue &song) {
    static const QRegularExpression address(
        R"(^https://music\.apple\.com/[a-z]{2}/album/(?:[^/?]+/)?(\d+)\?i=(\d+))");
    for (const QJsonValue copy : song["provider_mappings"].toArray()) {
        const auto found = address.match(copy["url"].toString());
        if (found.hasMatch() && found.captured(2) == copy["item_id"].toString())
            return mediaUri(copy["provider_instance"].toString(), "album", found.captured(1));
    }
    return {};
}
} // namespace

bool meet(const QList<Listed> &one, const QList<Listed> &other) {
    return std::ranges::any_of(one, [&](const Listed &item) {
        return std::ranges::any_of(
            other, [&](const Listed &candidate) { return sameAddress(item, candidate); });
    });
}

void complete(Media &own, const Media &other) {
    const auto fill = [](QString &known, const QString &found) {
        if (known.isEmpty())
            known = found;
    };
    fill(own.title, other.title);
    fill(own.art, other.art);
    fill(own.publicArt, other.publicArt);
    fill(own.publicLink, other.publicLink);
    fill(own.albumType, other.albumType);
    if (own.artists.isEmpty()) {
        own.artist = other.artist;
        own.artists = other.artists;
    }
    if (!own.year)
        own.year = other.year;
    // The library may date a work, and the service one of its later editions.
    if (own.year == other.year)
        fill(own.releaseDate, other.releaseDate);
}

QList<Media> joinReleases(QList<Listed> library, const QList<Listed> &services) {
    auto all = std::move(library);
    const auto held = all.size();
    QList<Listed> others;
    for (const auto &release : services) {
        const auto own = std::ranges::find_if(
            all, [&](const Listed &candidate) { return sameAddress(candidate, release); });
        if (own == all.end())
            others << release;
        else
            complete(own->media, release.media);
    }
    for (const auto &release : std::as_const(others)) {
        const auto same = std::ranges::find_if(all, [&](const Listed &candidate) {
            return sameRelease(candidate.media, release.media);
        });
        if (same == all.end())
            all << release;
        else if (same - all.begin() < held)
            complete(same->media, release.media);
        else if (release.isExplicit && !same->isExplicit)
            *same = release;
    }
    QList<Media> releases;
    for (const auto &release : std::as_const(all))
        releases << release.media;
    return releases;
}

QList<Media> joinSongs(const QList<Listed> &ranked, QList<Listed> library) {
    QList<Media> songs;
    for (const auto &song : ranked) {
        const auto own = take(library, song, sameAddress, sameRecording);
        songs << (own ? own->media : song.media);
        songs.last().popular = true;
    }
    for (const auto &song : std::as_const(library))
        songs << song.media;
    return songs;
}

QList<Media> joinAlbum(const QList<Listed> &whole, QList<Listed> library,
                       QHash<QString, QString> &places) {
    QList<Media> songs;
    for (const auto &song : whole) {
        const auto own = take(library, song, sameAddress, sameRecording,
                              [](const Listed &one, const Listed &other) {
                                  return sameTitle(one.media, other.media);
                              });
        songs << (own ? own->media : song.media);
        places.insert(songs.last().key, song.media.key);
    }
    for (const auto &song : std::as_const(library))
        songs << song.media;
    return songs;
}

bool heldByName(const QJsonValue &item) {
    const auto copies = item["provider_mappings"].toArray();
    return !copies.isEmpty() && std::all_of(copies.begin(), copies.end(), [](QJsonValue copy) {
        return standsForName(copy["provider_domain"].toString(), copy["item_id"].toString());
    });
}

QString albumPlace(const QJsonArray &songs, const QString &album) {
    QHash<QString, int> votes;
    QString best;
    for (const QJsonValue song : songs) {
        if (!album.isEmpty() && itemUri(song["album"], "album") != album)
            continue;
        const auto place = songAlbum(song);
        if (!place.isEmpty() && ++votes[place] > votes.value(best))
            best = place;
    }
    return best;
}

std::function<void()> afterAll(int parts, std::function<void()> done) {
    if (parts <= 0) {
        done();
        return [] {};
    }
    return [left = std::make_shared<int>(parts), done = std::move(done)] {
        if (--*left == 0)
            done();
    };
}

std::function<void()> assemble(QObject *owner, int parts, std::function<void(bool)> publish) {
    const auto ready = std::make_shared<bool>(false);
    QTimer::singleShot(patience, owner, [ready, publish] {
        if (!*ready)
            publish(false);
    });
    return afterAll(parts, [ready, publish] {
        *ready = true;
        publish(true);
    });
}
