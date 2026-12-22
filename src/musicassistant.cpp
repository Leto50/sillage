#include "musicassistant.h"
#include "mauri.h"
#include "tls.h"
#include <QCoreApplication>
#include <QDateTime>
#include <algorithm>
#include <memory>
#include <numeric>
#include <tuple>
#include <utility>
namespace {
QString itemUri(QJsonValue item, const QString &kind) {
    const auto uri = item["uri"].toString();
    if (const auto ref = parseMediaUri(uri); ref.valid() && ref.kind == kind)
        return uri;
    return mediaUri(item["provider"].toString(), kind, item["item_id"].toString());
}
bool favoriteKind(const QString &kind) {
    return kind == "album" || kind == "track" || kind == "artist" || kind == "playlist";
}
// Entries up to this position belong to the player and cannot change anymore.
int committedIndex(QJsonValue queue) {
    // The current entry always counts, even while the rest of this report is late.
    const int current = queue["current_index"].toInt(-1);
    // Since 2.11, the server says so itself. Some players give the next entry back.
    if (const auto locked = queue["last_locked_index"]; locked.isDouble())
        return qMax(current, locked.toInt());
    return qMax(current, queue["index_in_buffer"].toInt(-1));
}
// Every address of a track: its own one and the ones of its copies at the music services. An entry
// changes its own address when the server completes it.
QStringList addresses(QJsonValue track) {
    QStringList found{track["uri"].toString()};
    for (const QJsonValue copy : track["provider_mappings"].toArray())
        found << mediaUri(copy["provider_instance"].toString(), "track",
                          copy["item_id"].toString());
    return found;
}
constexpr int searchLimit = 25;
// Since 2.11, the server cuts the content of a playlist, an album or an artist after 500 entries.
// Earlier versions ignore this argument and return everything.
const std::pair<QString, QJsonValue> everything{"limit", 0};
// Entries per request when the whole queue is needed, and removals sent before waiting for answers.
constexpr int entriesPage = 500, removalsAtOnce = 8;
// Whole seconds that an item or a queue entry lasts, or zero when it is unknown. Since 2.11, the
// server sends fractions, which QJsonValue::toInt() turns into zero.
int playingTime(QJsonValue item) {
    return qRound(item["media_item"]["duration"].toDouble(item["duration"].toDouble()));
}
// The player that a grouped player follows, which holds the state of the playback.
QString playbackOwner(const QJsonObject &player, const QHash<QString, QJsonObject> &players) {
    auto owner = player;
    if (const auto leader = players.constFind(player["synced_to"].toString());
        leader != players.cend())
        owner = *leader;
    auto group = owner["active_group"].toString();
    if (group.isEmpty())
        group = player["active_group"].toString();
    return players.contains(group) ? group : owner["player_id"].toString();
}
// Sizes the image proxy accepts for the longest side. Lists share the first one, and 0 asks for
// the original.
constexpr int listArtwork = 512, largeArtwork = 1024, originalArtwork = 0;
// Only public catalogs and their image hosts: a self-hosted library must never show its own
// address to other people, even when it has a public one.
QString catalogLink(const QJsonValue &mappings) {
    static const QStringList catalogs{"open.spotify.com", "tidal.com",      "listen.tidal.com",
                                      "music.apple.com",  "www.deezer.com", "open.qobuz.com",
                                      "music.youtube.com"};
    for (const auto &mapping : mappings.toArray()) {
        const QUrl url(mapping.toObject()["url"].toString());
        if (url.scheme() == "https" && catalogs.contains(url.host()))
            return url.toString();
    }
    return {};
}
QString catalogImage(const QJsonValue &image) {
    static const QStringList hosts{"coverartarchive.org",
                                   "theaudiodb.com",
                                   "fanart.tv",
                                   "scdn.co",
                                   "spotifycdn.com",
                                   "mzstatic.com",
                                   "resources.tidal.com",
                                   "dzcdn.net",
                                   "static.qobuz.com",
                                   "ytimg.com",
                                   "yt3.ggpht.com",
                                   "lh3.googleusercontent.com",
                                   "yt3.googleusercontent.com",
                                   "sndcdn.com"};
    if (!image["remotely_accessible"].toBool())
        return {};
    const QUrl url(image["path"].toString());
    const bool known = std::ranges::any_of(hosts, [host = url.host()](const QString &domain) {
        return host == domain || host.endsWith('.' + domain);
    });
    return url.scheme() == "https" && known ? url.toString() : QString();
}
// The displayed image may be a local file while another cover of the same release is public.
QString publicCover(const QJsonValue &displayed, const QJsonValue &item) {
    if (const auto url = catalogImage(displayed); !url.isEmpty())
        return url;
    for (const auto &source : {item, item["album"]}) {
        for (const auto &image : source["metadata"]["images"].toArray())
            if (image.toObject()["type"] == "thumb")
                if (const auto url = catalogImage(image); !url.isEmpty())
                    return url;
        if (const auto url = catalogImage(source["image"]); !url.isEmpty())
            return url;
    }
    return {};
}
// Names of the music providers that Music Assistant ships, for editions of a track.
QString providerName(const QString &domain) {
    static const QHash<QString, QString> names{
        {"filesystem_local", QCoreApplication::translate("MusicAssistant", "Local files")},
        {"filesystem_smb", QCoreApplication::translate("MusicAssistant", "Network share")},
        {"filesystem_nfs", QCoreApplication::translate("MusicAssistant", "Network share")},
        {"spotify", "Spotify"},
        {"apple_music", "Apple Music"},
        {"tidal", "Tidal"},
        {"qobuz", "Qobuz"},
        {"deezer", "Deezer"},
        {"ytmusic", "YouTube Music"},
        {"soundcloud", "SoundCloud"},
        {"opensubsonic", "Subsonic"},
        {"jellyfin", "Jellyfin"},
        {"plex", "Plex"},
        {"bandcamp", "Bandcamp"},
        {"tunein", "TuneIn"},
        {"radiobrowser", "Radio Browser"}};
    if (const auto name = names.value(domain); !name.isEmpty())
        return name;
    // An unknown domain still reads as words: "my_provider" becomes "My provider".
    auto words = QString(domain).replace('_', ' ').trimmed();
    if (!words.isEmpty())
        words[0] = words[0].toUpper();
    return words;
}
QString librarySection(Section section) {
    switch (section) {
    case Section::Albums:
        return "albums";
    case Section::Artists:
        return "artists";
    case Section::Tracks:
        return "tracks";
    case Section::Playlists:
        return "playlists";
    default:
        return {};
    }
}
bool losslessFormat(const QString &format) {
    static const QStringList lossless{"flac", "alac",    "wav", "aiff",
                                      "ape",  "wavpack", "dsf", "dff"};
    static const QStringList pcm{"pcm", "s16", "s24", "s32", "f32", "f64"};
    return lossless.contains(format) || std::ranges::any_of(pcm, [&](const QString &prefix) {
               return format.startsWith(prefix);
           });
}
// Playable editions behind an item, available first, then by quality.
QList<MediaSource> editions(const QJsonValue &mappings) {
    QList<MediaSource> result;
    for (const auto &value : mappings.toArray()) {
        const auto mapping = value.toObject();
        const auto domain = mapping["provider_domain"].toString();
        if (domain.isEmpty() || domain == "library")
            continue;
        const auto format = mapping["audio_format"].toObject();
        MediaSource edition;
        edition.provider = providerName(domain);
        edition.local = domain.startsWith("filesystem_");
        const auto type = format["content_type"].toString().toLower();
        if (type != "?" && type != "unknown")
            edition.format = type;
        edition.lossless = losslessFormat(edition.format);
        // Music Assistant fills sample rate and bit depth with defaults for lossy formats.
        if (edition.lossless) {
            edition.sampleRate = qMax(0, format["sample_rate"].toInt());
            edition.bitDepth = qMax(0, format["bit_depth"].toInt());
        }
        edition.bitRate = qMax(0, format["bit_rate"].toInt());
        edition.available = mapping["available"].toBool(true);
        result.append(edition);
    }
    const auto score = [](const MediaSource &edition) {
        return std::tuple(edition.available, edition.lossless,
                          qint64(edition.sampleRate) * edition.bitDepth, edition.bitRate);
    };
    std::ranges::stable_sort(result, std::greater{}, score);
    return result;
}
} // namespace

QNetworkAccessManager *MusicAssistant::artworkNetwork(QObject *parent) const {
    return new ArtworkNetwork(parent);
}

SearchScope MusicAssistant::searchScope() const {
    return {{"track", "artist", "album", "playlist"}, searchLimit};
}

MusicAssistant::MusicAssistant() {
    queueRefresh.setSingleShot(true);
    connect(&queueRefresh, &QTimer::timeout, this, &MusicAssistant::sync);
    refresh.setSingleShot(true);
    library.setSingleShot(true);
    connect(&library, &QTimer::timeout, this, &Provider::libraryChanged);
    connect(&refresh, &QTimer::timeout, this, &MusicAssistant::devices);
    connect(&playlists, &MaPlaylists::learned, this, &Provider::mediaActionsChanged);
    connect(&playlists, &MaPlaylists::removed, this, &Provider::playlistRemoved);
    connect(&playlists, &MaPlaylists::problem, this,
            [this](QString message) { emit settings.failure({ErrorKind::Catalog, message}); });
    connect(&playlists, &MaPlaylists::failed, this, [this](int ticket) {
        emit playlistEditFailed(ticket);
        // The rows that led to this edit may be out of date.
        emit libraryChanged();
    });
    connect(&playlists, &MaPlaylists::edited, this,
            [this](int ticket, QJsonObject item, int added) {
                const auto playlist = item.isEmpty() ? Media{} : media(item);
                if (!playlist.key.isEmpty())
                    emit mediaResolved(playlist);
                emit playlistEdited(ticket, playlist, added);
                // The event of this edit would only repeat it.
                library.stop();
                emit libraryChanged();
            });
    connect(&session, &Session::ready, this, [this] {
        devices();
        session.request(
            "providers", {}, [this](QJsonValue data) { playlists.setProviders(data.toArray()); },
            {}, true);
        if (!session.role.isEmpty())
            session.request("auth/scopes", {}, [this](QJsonValue data) {
                const auto scopes = data[session.role].toArray();
                libraryWrite = scopes.contains("*") || scopes.contains("library.write");
                queueControl = scopes.contains("*") || scopes.contains("queues.control");
                playlists.writer = libraryWrite;
                playlists.manager = scopes.contains("*") || scopes.contains("library.manage");
                emit mediaActionsChanged();
                if (!player.isEmpty())
                    sync();
            });
    });
    connect(&session, &Session::lost, this, [this] {
        libraryWrite = queueControl = preferencePending = providersRead = false;
        playlists.reset();
        providerNames.clear();
        listedItems.clear();
        favoriteEvents.clear();
        resolutions.clear();
        currentLookup.clear();
        // The session drops interrupted commands without answering them.
        // Callbacks may request again, so they run on a detached copy.
        const auto interrupted = std::exchange(trackReads, {});
        for (const auto &reads : interrupted)
            for (const auto &read : reads)
                if (read.failed)
                    read.failed();
        ++deviceRevision;
        refresh.stop();
        library.stop();
        select("");
        emit outputs({});
    });
    connect(&session, &Session::event, this, &MusicAssistant::handle);
}
QString MusicAssistant::artwork(const QString &art, int edge) const {
    QUrl url(art);
    // Stretching by a tenth is not visible, and saves the original of a large scan.
    const auto enough = [edge](int size) { return edge <= size * 1.1; };
    if (enough(listArtwork) || session.base.isEmpty() ||
        url.authority() != session.base.authority() ||
        !url.path().startsWith(session.base.path() + "/imageproxy/"))
        return art;
    url.setQuery(QString("size=%1").arg(enough(largeArtwork) ? largeArtwork : originalArtwork));
    return url.toString();
}
Media MusicAssistant::media(QJsonObject item) const {
    auto obj = item["media_item"].isObject() ? item["media_item"].toObject() : item;
    QStringList names;
    QList<MediaLink> artists;
    for (QJsonValue a : obj["artists"].toArray()) {
        const auto name = a["name"].toString();
        if (!name.isEmpty()) {
            names << name;
            artists.append({itemUri(a, "artist"), name, "artist"});
        }
    }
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
        url.setQuery(QString("size=%1").arg(listArtwork));
        art = url.toString();
    } else if (image["remotely_accessible"].toBool() &&
               image["path"].toString().startsWith("https://"))
        art = image["path"].toString();
    Media result{obj["uri"].toString(),
                 obj["name"].toString(item["name"].toString()),
                 names.join(", "),
                 art,
                 obj["media_type"].toString("track"),
                 playingTime(item),
                 obj["year"].toInt()};
    result.artists = artists;
    result.publicArt = publicCover(image, obj);
    result.publicLink = catalogLink(obj["provider_mappings"]);
    if (result.kind == "track")
        result.sources = editions(obj["provider_mappings"]);
    result.version = obj["version"].toString();
    const auto released = QDate::fromString(
        obj["metadata"].toObject()["release_date"].toString().left(10), Qt::ISODate);
    if (released.isValid())
        result.releaseDate = released.toString(Qt::ISODate);
    // Music Assistant sends pairs of identifier type and value.
    for (const auto &value : obj["external_ids"].toArray()) {
        const auto type = value.toArray().at(0).toString(), id = value.toArray().at(1).toString();
        if (type == "musicbrainz_recordingid")
            result.recordingId = id;
        else if (type == "isrc")
            result.isrcs << id;
    }
    result.isrcs.sort();
    const QJsonValue album = obj["album"];
    result.album = {itemUri(album, "album"), album["name"].toString(), "album"};
    if (!item["queue_item_id"].isString() && obj["provider"] == "library" &&
        obj["favorite"].isBool())
        result.favorite = obj["favorite"].toBool();
    return result;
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
                {"limit", searchLimit}};
    } else if (category == Section::Detail) {
        const auto ref = parseMediaUri(parent);
        if (!ref.valid() || !favoriteKind(ref.kind)) {
            emit browseFailed(ticket);
            emit settings.failure({ErrorKind::Catalog, "Référence musicale invalide"});
            return;
        }
        if (ref.kind == "artist") {
            browseArtist(ticket, parent);
            return;
        }
        // A track leads to the albums it appears on, the others to their tracks.
        command = ref.kind == "track" ? "music/tracks/track_albums"
                                      : "music/" + ref.kind + "s/" + ref.kind + "_tracks";
        args = {{"item_id", ref.id}, {"provider_instance_id_or_domain", ref.provider}, everything};
        if (playlists.takeStale(parent))
            args["force_refresh"] = true;
    } else {
        const auto name = librarySection(category);
        if (name.isEmpty())
            return;
        command = "music/" + name + "/library_items";
        args = {{"limit", page}, {"offset", offset}};
    }
    session.request(
        command, args,
        [=, this](QJsonValue data) {
            QList<Media> rows;
            bool news = false;
            const bool listed =
                category == Section::Detail && parseMediaUri(parent).kind == "playlist";
            auto append = [&](QJsonArray items) {
                for (auto i : items) {
                    const auto item = i.toObject();
                    news |= playlists.learn(item);
                    auto row = media(item);
                    if (listed) {
                        row.playlist = parent;
                        row.entry = QString::number(item["position"].toInt(int(rows.size()) + 1));
                    }
                    rows << row;
                }
            };
            if (category == Section::Search) {
                for (auto key : {"albums", "artists", "playlists", "tracks"})
                    append(data[key].toArray());
            } else
                append(data.toArray());
            if (news)
                emit mediaActionsChanged();
            emit results(ticket, rows,
                         parent.isEmpty() && category != Section::Search && rows.size() == page);
        },
        [this, ticket] { emit browseFailed(ticket); },
        // The server searches every music service for a track's albums.
        command == "music/tracks/track_albums");
}
void MusicAssistant::requestCount(int ticket, Section section) {
    const auto name = librarySection(section);
    if (name.isEmpty())
        return;
    session.request(
        "music/" + name + "/count", {},
        [this, ticket](QJsonValue total) {
            if (total.isDouble())
                emit counted(ticket, total.toInt());
        },
        {}, true);
}
void MusicAssistant::browseArtist(int ticket, const QString &key) {
    const auto requestCredits = [this, ticket, key](const QString &resolvedKey) {
        const auto argsFor = [](const QString &uri) {
            const auto ref = parseMediaUri(uri);
            return QJsonObject{
                {"item_id", ref.id}, {"provider_instance_id_or_domain", ref.provider}, everything};
        };
        struct ArtistResults {
            QList<Media> items;
            int remaining = 2;
            int failures = 0;
        };
        const auto page = std::make_shared<ArtistResults>();
        const auto complete = [this, ticket, page](QJsonArray items, bool failed) {
            for (const auto &item : items)
                page->items.append(media(item.toObject()));
            page->failures += failed;
            if (--page->remaining != 0)
                return;
            if (page->failures == 2)
                emit browseFailed(ticket);
            else
                emit results(ticket, page->items, false);
        };
        const auto fallbackTracks = [this, key, argsFor, complete] {
            session.request(
                "music/artists/top_tracks", argsFor(key),
                [complete](QJsonValue data) { complete(data.toArray(), false); },
                [complete] { complete({}, true); });
        };
        const auto args = argsFor(resolvedKey);
        session.request(
            "music/artists/artist_tracks", args,
            [complete, fallbackTracks](QJsonValue data) {
                const auto tracks = data.toArray();
                if (tracks.isEmpty())
                    fallbackTracks();
                else
                    complete(tracks, false);
            },
            fallbackTracks);
        session.request(
            "music/artists/artist_albums", args,
            [complete](QJsonValue data) { complete(data.toArray(), false); },
            [complete] { complete({}, true); });
    };
    session.request(
        "music/item_by_uri", {{"uri", key}},
        [this, key, requestCredits](QJsonValue data) {
            auto profile = media(data.toObject());
            const auto ref = parseMediaUri(profile.key);
            const auto resolvedKey = ref.valid() && ref.kind == "artist" ? profile.key : key;
            if (!profile.key.isEmpty()) {
                profile.key = key;
                emit mediaResolved(profile);
            }
            requestCredits(resolvedKey);
        },
        [key, requestCredits] { requestCredits(key); });
}

QString MusicAssistant::sendspinPeer(const QJsonObject &p) {
    const auto id = p.value("player_id").toString();
    // A grouped or merged player may route the first track to another speaker.
    const auto protocols = p.value("output_protocols").toArray();
    const auto members = p.value("group_members").toArray();
    const bool standalone = p.value("synced_to").toString().isEmpty() &&
                            (members.isEmpty() || (members.size() == 1 && members.first() == id));
    if (!standalone)
        return {};
    if (protocols.isEmpty())
        return p.value("provider") == "sendspin" ? id : QString();
    const auto output = protocols.first();
    if (protocols.size() != 1 || output["protocol_domain"] != "sendspin" ||
        !output["available"].toBool(true))
        return {};
    const auto outputId = output["output_protocol_id"].toString();
    if (outputId != "native")
        return outputId;
    // Since 2.11, a native output is named "native" and its client id moved to `protocols`.
    for (const QJsonValue protocol : p.value("protocols").toArray())
        if (protocol["role"] == "native" && protocol["domain"] == "sendspin" &&
            protocol["available"].toBool(true))
            return protocol["protocol_id"].toString();
    return {};
}

void MusicAssistant::devices() {
    const int rev = ++deviceRevision;
    session.request("players/all", {{"return_unavailable", false}}, [this, rev](QJsonValue data) {
        if (rev != deviceRevision)
            return;
        QList<Output> list;
        QHash<QString, QString> routes;
        QHash<QString, QJsonObject> players;
        const auto entries = data.toArray();
        for (QJsonValue p : entries)
            players.insert(p["player_id"].toString(), p.toObject());
        for (QJsonValue p : entries) {
            if (!p["available"].toBool(true))
                continue;
            const auto features = p["supported_features"].toArray();
            const bool volume =
                features.contains("volume_set") && p["volume_control"].toString() != "none";
            Output output{p["player_id"].toString(), p["name"].toString(),
                          volume ? p["volume_level"].toInt(-1) : -1, features.contains("pause")};
            // Since 2.11, the server can end the playback with the current item.
            const auto owner = players.value(playbackOwner(p.toObject(), players));
            if (const auto timer = owner.constFind("sleep_timer_mode"); timer != owner.constEnd())
                output.stopsAfterCurrent = timer->toString() == "end_of_item";
            if (const auto peer = sendspinPeer(p.toObject()); !peer.isEmpty())
                routes.insert(peer, output.id);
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
    currentLookup.clear();
    ++revision;
    leaveQueue();
    emit timeline({});
    if (!id.isEmpty())
        sync();
}
void MusicAssistant::sync() {
    auto rev = ++revision;
    session.request(
        "player_queues/get_active_queue", {{"player_id", player}}, [this, rev](QJsonValue q) {
            if (rev != revision)
                return;
            const auto observedQueue = q["queue_id"].toString();
            const auto route = observedQueue.isEmpty() ? player : observedQueue;
            if (queue != route)
                leaveQueue();
            queue = route;
            if (observedQueue.isEmpty()) {
                currentLookup.clear();
                leaveQueue();
                emit timeline({});
                return;
            }
            const bool playable = canEditQueue(queue);
            const bool editable = playable && !q["is_dynamic"].toBool();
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
            const auto current = media(q["current_item"].toObject());
            if (currentLookup != current.key) {
                currentLookup = current.key;
                if (!current.key.isEmpty() && current.kind == "track") {
                    const bool incomplete =
                        current.album.key.isEmpty() || current.artists.isEmpty() ||
                        std::ranges::any_of(current.artists, [](const MediaLink &artist) {
                            return artist.key.isEmpty();
                        });
                    if (!incomplete)
                        emit mediaResolved(current);
                    queueResolution(current.key, incomplete);
                }
            }
            // Servers before 2.11 do not tell where an entry comes from.
            const auto origin = media(q["current_item"]["origin"]["container"].toObject());
            if (numbersWanted && origin.kind == "playlist")
                readNumbers(origin.key);
            const int place = numberOf(q["current_item"]);
            emit timeline({state == "playing"  ? Transport::Playing
                           : state == "paused" ? Transport::Paused
                                               : Transport::Stopped,
                           repeat == "one"   ? Repeat::One
                           : repeat == "all" ? Repeat::All
                                             : Repeat::Off,
                           q["shuffle_enabled"].toBool(), index, elapsed, current, origin, place,
                           place ? numbering.size : 0});
            const int size = q["items"].toInt();
            if (size != standing.size)
                forgetEntries();
            standing = {index, committedIndex(q), size, editable, playable};
            // The server completes entries when they are about to play, so read those again. Others
            // change only with the queue itself.
            const int first = qMax(0, index - earlierLimit), last = index + 1 + upcomingLimit;
            if (listing.edition != edition || first > listing.end() || last < listing.from) {
                readListing(qMax(0, index - earlierNeeded), index + 1 + upcomingNeeded, true);
                return;
            }
            readListing(first, last, false);
            if (earlierNeeded > earlierLimit || upcomingNeeded > upcomingLimit)
                completeListing();
        });
}
void MusicAssistant::readListing(int from, int to, bool whole) {
    session.request(
        "player_queues/items", {{"queue_id", queue}, {"offset", from}, {"limit", to - from}},
        [this, from, to, whole, asked = edition, route = routeRevision](QJsonValue data) {
            if (route != routeRevision || !whole && (asked != edition || listing.edition != asked))
                return;
            QList<QueueItem> rows;
            for (QJsonValue item : data.toArray())
                rows.append({media(item.toObject()), from + int(rows.size()),
                             item["queue_item_id"].toString(), player, queue, false, true,
                             numberOf(item)});
            const int end = from + int(rows.size());
            if (whole) {
                listing = {from, asked, std::move(rows)};
            } else if (from <= listing.end() && end >= listing.from) {
                // A short answer is the end of the queue.
                if (end < listing.end() && end == to)
                    rows += listing.rows.sliced(end - listing.from);
                if (from > listing.from)
                    rows = listing.rows.first(from - listing.from) + rows;
                listing.from = qMin(listing.from, from);
                listing.rows = std::move(rows);
            }
            trimListing();
            reportListing();
        });
}
// Read what the display needs and the listing lacks.
void MusicAssistant::completeListing() {
    const int first = qMax(0, standing.index - earlierNeeded);
    const int last = qMin(standing.size, standing.index + 1 + upcomingNeeded);
    if (first < listing.from)
        readListing(first, listing.from, false);
    if (last > listing.end())
        readListing(listing.end(), last, false);
}
void MusicAssistant::trimListing() {
    const int before = standing.index - earlierNeeded - listing.from;
    if (before > 0) {
        listing.rows.remove(0, qMin(before, int(listing.rows.size())));
        listing.from += before;
    }
    const int after = listing.end() - (standing.index + 1 + upcomingNeeded);
    if (after > 0)
        listing.rows.remove(qMax(0, int(listing.rows.size()) - after),
                            qMin(after, int(listing.rows.size())));
}
void MusicAssistant::reportListing() {
    for (qsizetype at = 0; at < listing.rows.size(); ++at) {
        const auto &row = listing.rows.at(at);
        const bool editable = standing.editable && row.index > standing.boundary;
        if (row.removable == editable && row.movable == editable &&
            row.playable == standing.playable)
            continue;
        auto &changed = listing.rows[at];
        changed.removable = changed.movable = editable;
        changed.playable = standing.playable;
    }
    emit queued(listing.rows);
    reportUnlisted();
}
void MusicAssistant::listQueue(int earlier, int upcoming) {
    earlierNeeded = qMax(earlier, earlierLimit);
    upcomingNeeded = qMax(upcoming, upcomingLimit);
    if (listing.rows.isEmpty() || listing.edition != edition)
        return; // The next refresh reads it all.
    const auto size = listing.rows.size();
    trimListing();
    if (listing.rows.size() != size)
        reportListing();
    completeListing();
}
void MusicAssistant::numberQueue(bool wanted) {
    numbersWanted = wanted;
    if (wanted && !queue.isEmpty())
        sync();
    if (wanted)
        return;
    numbering = {};
    numberingAsked.clear();
}
void MusicAssistant::readNumbers(const QString &playlist) {
    const auto ref = parseMediaUri(playlist);
    if (!ref.valid() || numberingAsked == playlist)
        return;
    numberingAsked = playlist;
    session.request(
        "music/playlists/playlist_tracks",
        {{"item_id", ref.id}, {"provider_instance_id_or_domain", ref.provider}, everything},
        [this, playlist](QJsonValue data) {
            if (numberingAsked != playlist)
                return;
            const auto tracks = data.toArray();
            numbering = {playlist, {}, int(tracks.size())};
            for (int at = 0; at < tracks.size(); ++at)
                for (const auto &address : addresses(tracks[at]))
                    // A repeated track keeps its first place.
                    if (!address.isEmpty() && !numbering.places.contains(address))
                        numbering.places.insert(address, at + 1);
            // Read the listed entries again to number them.
            ++edition;
            if (!player.isEmpty())
                sync();
        },
        {}, true);
}
int MusicAssistant::numberOf(QJsonValue entry) const {
    if (numbering.places.isEmpty() ||
        itemUri(entry["origin"]["container"], "playlist") != numbering.playlist)
        return 0;
    for (const auto &address : addresses(entry["media_item"]))
        if (const int place = numbering.places.value(address))
            return place;
    return 0;
}
void MusicAssistant::handle(QString name, QString id, QJsonValue data) {
    if (name == "queue_time_updated") {
        if (id == queue)
            emit elapsed(data.toDouble());
        return;
    }
    if (name == "queue_items_updated" && id == queue)
        forgetEntries();
    playlists.handle(name, id, data);
    if (name.startsWith("player_") && !refresh.isActive())
        refresh.start(150);
    if (name == "media_item_updated")
        emit lyricsChanged(id);
    if (name == "media_item_updated" && !id.isEmpty() && id == numberingAsked) {
        numberingAsked.clear();
        readNumbers(id);
    }
    if (name == "media_item_added" || name == "media_item_updated" ||
        name == "media_item_deleted") {
        if (!library.isActive())
            library.start(1200);
        auto item = data.toObject();
        if (name == "media_item_deleted")
            item["favorite"] = false;
        if (item["favorite"].isBool() && (name != "media_item_added" || item["favorite"].toBool()))
            publishFavorite(item, id, ++eventSerial);
    }
    // Every removal reports a change. Clearing a queue ends with a single refresh instead.
    const auto clearing = ongoingRemoval();
    if (!player.isEmpty() && (id == player || id == queue) && !(clearing && clearing->waiting) &&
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
bool MusicAssistant::canEnqueue() const {
    return !player.isEmpty() && !queue.isEmpty() && canEditQueue(queue);
}
void MusicAssistant::enqueue(QString key, bool next) {
    session.request("player_queues/play_media",
                    {{"queue_id", queue}, {"media", key}, {"option", next ? "next" : "add"}});
}

bool MusicAssistant::canSetPreference(Preference kind, const QString &key) const {
    const auto ref = parseMediaUri(key);
    return kind == Preference::Favorite && libraryWrite && !preferencePending && ref.valid() &&
           favoriteKind(ref.kind);
}
void MusicAssistant::readFavorite(QString key, std::function<void(QJsonValue)> done,
                                  std::function<void()> failed) {
    const auto ref = parseMediaUri(key);
    session.request("music/get_library_item",
                    {{"media_type", ref.kind},
                     {"item_id", ref.id},
                     {"provider_instance_id_or_domain", ref.provider}},
                    std::move(done), std::move(failed));
}
void MusicAssistant::publishFavorite(QJsonObject item, QString key, quint64 since) {
    QStringList keys;
    auto append = [&](const QString &uri) {
        if (!uri.isEmpty() && favoriteEvents.value(uri) <= since && !keys.contains(uri)) {
            keys.append(uri);
            favoriteEvents.insert(uri, since);
        }
    };
    append(key);
    append(item["uri"].toString());
    const auto kind = item["media_type"].toString(parseMediaUri(key).kind);
    for (QJsonValue mapping : item["provider_mappings"].toArray()) {
        const auto id = mapping["item_id"].toString();
        append(mediaUri(mapping["provider_instance"].toString(), kind, id));
        if (!mapping["is_unique"].toBool(true))
            append(mediaUri(mapping["provider_domain"].toString(), kind, id));
    }
    if (!keys.isEmpty())
        emit preferenceChanged(Preference::Favorite, keys, item["favorite"].toBool());
}
void MusicAssistant::setPreference(Preference kind, QString key, bool value) {
    if (!canSetPreference(kind, key))
        return;
    preferencePending = true;
    emit mediaActionsChanged();
    const auto finish = [this] {
        preferencePending = false;
        emit mediaActionsChanged();
    };
    const auto recheck = [this, key, finish] {
        const auto since = ++eventSerial;
        readFavorite(
            key,
            [this, key, since, finish](QJsonValue item) {
                publishFavorite(item.toObject(), key, since);
                finish();
            },
            finish);
    };
    if (value) {
        session.request(
            "music/favorites/add_item", {{"item", key}}, [recheck](QJsonValue) { recheck(); },
            recheck);
    } else {
        const auto since = ++eventSerial;
        readFavorite(
            key,
            [this, key, since, finish, recheck](QJsonValue item) {
                const auto id = item["item_id"].toString();
                if (item["provider"] != "library" || id.isEmpty() || !item["favorite"].toBool()) {
                    publishFavorite(item.toObject(), key, since);
                    finish();
                    return;
                }
                session.request(
                    "music/favorites/remove_item",
                    {{"media_type", item["media_type"]}, {"library_item_id", id}},
                    [recheck](QJsonValue) { recheck(); }, recheck);
            },
            finish);
    }
}
void MusicAssistant::resolveMedia(QString key, bool relationships) {
    const auto ref = parseMediaUri(key);
    if (ref.valid() && favoriteKind(ref.kind))
        queueResolution(std::move(key), relationships && ref.kind != "album");
}

void MusicAssistant::queueResolution(QString key, bool details) {
    if (!session.online)
        return;
    if (std::ranges::any_of(resolutions, [&](const Resolution &request) {
            return request.key == key && (request.details || !details);
        }))
        return;

    resolutions.enqueue({std::move(key), details});
    if (resolutions.size() == 1)
        resolveNext();
}

void MusicAssistant::resolveNext() {
    if (resolutions.isEmpty())
        return;

    const auto [key, details] = resolutions.head();
    const auto finish = [this] {
        if (resolutions.isEmpty())
            return;
        resolutions.dequeue();
        resolveNext();
    };
    const auto refreshFavorite = [this, key, finish] {
        const auto since = ++eventSerial;
        readFavorite(
            key,
            [this, key, since, finish](QJsonValue item) {
                publishFavorite(item.toObject(), key, since);
                finish();
            },
            finish);
    };
    if (!details) {
        refreshFavorite();
        return;
    }
    session.request(
        "music/item_by_uri", {{"uri", key}},
        [this, key, refreshFavorite](QJsonValue data) {
            if (playlists.learn(data.toObject(), key))
                emit mediaActionsChanged();
            auto result = media(data.toObject());
            if (!result.key.isEmpty() && result.kind == parseMediaUri(key).kind) {
                result.key = key;
                emit mediaResolved(result);
            }
            refreshFavorite();
        },
        refreshFavorite);
}
void MusicAssistant::requestLyrics(int ticket, QString key) {
    if (parseMediaUri(key).kind != "track") {
        emit lyricsFound(ticket, {});
        return;
    }
    readTrack(
        key,
        [this, ticket](QJsonObject track) {
            const auto duration = qRound64(track["duration"].toDouble() * 1000);
            const auto publish = [this, ticket, duration](QString plain, QString synced) {
                auto lyrics = LyricsFormat::choose(synced, plain, duration);
                lyrics.source = "Music Assistant";
                emit lyricsFound(ticket, lyrics);
            };
            const auto metadata = track["metadata"].toObject();
            const auto plain = metadata["lyrics"].toString();
            const auto synced = metadata["lrc_lyrics"].toString();
            if (!plain.isEmpty() || !synced.isEmpty()) {
                publish(plain, synced);
                return;
            }
            // The server asks the track's provider and its enabled lyrics providers. It can wait
            // for their rate limits. Rejection means that this server offers no lookup.
            session.request(
                "metadata/get_track_lyrics", {{"track", track}},
                [publish](QJsonValue found) {
                    const auto pair = found.toArray();
                    publish(pair.at(0).toString(), pair.at(1).toString());
                },
                [publish] { publish({}, {}); }, true);
        },
        [this, ticket] { emit lyricsFailed(ticket); });
}
void MusicAssistant::readTrack(const QString &key, std::function<void(QJsonObject)> done,
                               std::function<void()> failed) {
    if (!session.online) {
        if (failed)
            failed();
        return;
    }
    auto &waiting = trackReads[key];
    waiting.append({std::move(done), std::move(failed)});
    if (waiting.size() > 1)
        return;
    session.request(
        "music/item_by_uri", {{"uri", key}},
        [this, key](QJsonValue data) {
            const auto track = data.toObject();
            for (const auto &read : trackReads.take(key))
                read.done(track);
        },
        [this, key] {
            for (const auto &read : trackReads.take(key))
                if (read.failed)
                    read.failed();
        });
}
void MusicAssistant::requestAnalysis(int ticket, QString key) {
    if (parseMediaUri(key).kind != "track") {
        emit analysisFound(ticket, {});
        return;
    }
    readTrack(
        key,
        [this, ticket](QJsonObject track) {
            // Music Assistant 2.10.16 fills audio_metadata from stored analysis, or sends null.
            TrackAnalysis analysis;
            const auto metadata = track["audio_metadata"].toObject();
            for (auto field = metadata.begin(); field != metadata.end(); ++field) {
                if (field.key() == "bpm" && (analysis.bpm = AnalysisFormat::bpm(*field)))
                    continue;
                if (field.key() == "musical_key" &&
                    (analysis.key = MusicalKey::parse(field->toString())))
                    continue;
                if (!field->isNull())
                    analysis.extra.insert(field.key(), field->toVariant());
            }
            if (!analysis.empty())
                analysis.source = "Music Assistant";
            emit analysisFound(ticket, analysis);
        },
        [this, ticket] { emit analysisFailed(ticket); });
}
void MusicAssistant::requestWaveform(int ticket, QString key) {
    if (parseMediaUri(key).kind != "track") {
        emit waveformFound(ticket, {});
        return;
    }
    readTrack(
        key,
        [this, ticket](QJsonObject track) {
            // The server stores analysis per provider item, never under the library ID.
            QList<QJsonObject> mappings;
            for (const auto &mapping : track["provider_mappings"].toArray()) {
                const auto object = mapping.toObject();
                if (!object["item_id"].toString().isEmpty() &&
                    !object["provider_instance"].toString().isEmpty())
                    mappings.append(object);
            }
            // Like the server's own order: available files first, which are analyzed on play.
            const auto rank = [](const QJsonObject &mapping) {
                return int(mapping["available"].toBool(true)) * 2 +
                       int(mapping["provider_domain"].toString().startsWith("filesystem_"));
            };
            std::ranges::stable_sort(mappings, [&](const QJsonObject &a, const QJsonObject &b) {
                return rank(a) > rank(b);
            });
            constexpr int attempts = 3;
            if (mappings.size() > attempts)
                mappings.resize(attempts);
            requestEnvelope(ticket, mappings, qRound64(track["duration"].toDouble() * 1000),
                            mappings.isEmpty());
        },
        [this, ticket] { emit waveformFailed(ticket); });
}
void MusicAssistant::requestEnvelope(int ticket, QList<QJsonObject> mappings, qint64 duration,
                                     bool answered) {
    // A null answer means "not analyzed". Only rejections from every mapping are a failure.
    if (mappings.isEmpty()) {
        if (answered)
            emit waveformFound(ticket, {});
        else
            emit waveformFailed(ticket);
        return;
    }
    const auto mapping = mappings.takeFirst();
    const auto instance = mapping["provider_instance"].toString();
    const auto id = mapping["item_id"].toString();
    // Patient: a slow database read must not be mistaken for a lost connection.
    session.request(
        "audio_analysis/wave_form", {{"item_id", id}, {"provider_instance_id_or_domain", instance}},
        [this, ticket, mappings, duration, instance, id](QJsonValue data) {
            const auto energy = AnalysisFormat::envelope(data);
            if (!energy)
                return requestEnvelope(ticket, mappings, duration, true);
            Waveform waveform;
            waveform.energy = *energy;
            waveform.duration = duration;
            waveform.edition = mediaUri(instance, "track", id);
            waveform.source = "Music Assistant";
            emit waveformFound(ticket, waveform);
        },
        [this, ticket, mappings, duration, answered] {
            // A mapping whose provider is gone is rejected; the next one may still answer.
            requestEnvelope(ticket, mappings, duration, answered);
        },
        true);
}
bool MusicAssistant::canEditQueue(const QString &id) const {
    return queueControl && (session.playerFilter.isEmpty() || session.playerFilter.contains(id));
}
void MusicAssistant::confirmQueue(std::function<void(QJsonValue)> done,
                                  std::function<void()> failed) {
    session.request(
        "player_queues/get_active_queue", {{"player_id", player}},
        [this, done = std::move(done), failed, expected = queue,
         revision = routeRevision](QJsonValue active) {
            if (revision == routeRevision && active["queue_id"] == expected) {
                done(active);
                return;
            }
            emit settings.failure({ErrorKind::Playback, tr("The playback queue has changed.")});
            if (failed)
                failed();
        },
        failed);
}
void MusicAssistant::actOnOccurrence(QueueOccurrence occurrence, bool remove) {
    if (!canEditQueue(occurrence.queue) || !occurrence.valid() || occurrence.output != player ||
        occurrence.queue != queue)
        return;
    // The server resolves the ID and checks its committed playback buffer in the delete handler.
    confirmQueue([this, occurrence, remove, revision = routeRevision](QJsonValue active) {
        if (!remove) {
            session.request("player_queues/play_index",
                            {{"queue_id", occurrence.queue}, {"index", occurrence.id}});
            return;
        }
        if (active["is_dynamic"].toBool()) {
            emit settings.failure(
                {ErrorKind::Playback, tr("This queue manages upcoming tracks automatically.")});
            return;
        }
        // It may have moved a little since the listing.
        const auto listed = std::ranges::find(listing.rows, occurrence.id, &QueueItem::id);
        const int around = listed == listing.rows.cend() ? 0 : listed->index - upcomingLimit / 2;
        session.request("player_queues/items",
                        {{"queue_id", occurrence.queue},
                         {"offset", qMax(committedIndex(active) + 1, around)},
                         {"limit", upcomingLimit}},
                        [this, occurrence, revision](QJsonValue data) {
                            if (revision != routeRevision)
                                return;
                            for (QJsonValue item : data.toArray()) {
                                if (item["queue_item_id"] != occurrence.id)
                                    continue;
                                session.request("player_queues/delete_item",
                                                {{"queue_id", occurrence.queue},
                                                 {"item_id_or_index", occurrence.id}},
                                                [this, revision](QJsonValue) {
                                                    if (revision != routeRevision)
                                                        return;
                                                    forgetEntries();
                                                    sync();
                                                });
                                return;
                            }
                            emit settings.failure(
                                {ErrorKind::Playback, tr("This entry is no longer removable.")});
                            sync();
                        });
    });
}
void MusicAssistant::removeUpcoming(QueueOccurrence occurrence) {
    actOnOccurrence(occurrence, true);
}
void MusicAssistant::moveUpcoming(int ticket, QueueMove move) {
    if (!canEditQueue(move.entry.queue) || !move.valid() || move.entry.output != player ||
        move.entry.queue != queue) {
        endMove(ticket, tr("The playback queue has changed."));
        return;
    }
    confirmQueue(
        [this, ticket, move](QJsonValue active) {
            if (active["is_dynamic"].toBool())
                endMove(ticket, tr("This queue manages upcoming tracks automatically."));
            else
                placeEntry({ticket, move, committedIndex(active)});
        },
        [this, ticket] { emit queueMoveFailed(ticket); });
}
void MusicAssistant::placeEntry(Moving moving) {
    // Entries may have moved a little since the listing.
    constexpr int margin = 50;
    int first = moving.boundary + 1, last = first;
    for (bool found = false; const auto &row : std::as_const(listing.rows)) {
        if (row.id != moving.move.entry.id && row.id != moving.move.after &&
            row.id != moving.move.before)
            continue;
        first = found ? first : row.index;
        last = row.index;
        found = true;
    }
    const int from = qMax(0, first - margin), limit = last + margin + 1 - from;
    session.request(
        "player_queues/items", {{"queue_id", queue}, {"offset", from}, {"limit", limit}},
        [this, moving, from, limit, revision = routeRevision](QJsonValue data) mutable {
            const auto &[ticket, move, boundary, sent] = moving;
            if (revision != routeRevision) {
                emit queueMoveFailed(ticket);
                return;
            }
            QStringList ids;
            for (QJsonValue item : data.toArray())
                ids << item["queue_item_id"].toString();
            const bool whole = ids.size() < limit;
            const auto at = ids.indexOf(move.entry.id);
            if (at >= 0)
                ids.removeAt(at);
            if (sent) {
                // The server ignores some moves without an error. One neighbour is enough here,
                // since another client may have changed the other side in between.
                const bool there = at >= 0 && ((at > 0 && ids[at - 1] == move.after) ||
                                               (at < ids.size() && ids[at] == move.before));
                endMove(ticket, there ? QString()
                                      : tr("The queue changed during this move. Check its order."));
                return;
            }
            const auto previous = ids.indexOf(move.after);
            const auto to = move.after.isEmpty() ? ids.indexOf(move.before) : previous + 1;
            const bool kept =
                to >= 0 && (move.after.isEmpty() || previous >= 0) &&
                (to < ids.size() ? ids[to] == move.before : move.before.isEmpty() && whole);
            if (at < 0 || !kept) {
                endMove(ticket, tr("The queue changed in the meantime. Nothing was moved."));
                return;
            }
            if (from + qMin(at, to) <= boundary) {
                endMove(ticket, tr("The next track is already loaded. Nothing was moved."));
                return;
            }
            // A shift of zero means the first place for the server.
            if (to == at) {
                endMove(ticket);
                return;
            }
            moving.sent = true;
            session.request(
                "player_queues/move_item",
                {{"queue_id", move.entry.queue},
                 {"queue_item_id", move.entry.id},
                 {"pos_shift", int(to - at)}},
                [this, moving](QJsonValue) { placeEntry(moving); },
                [this, ticket = ticket] {
                    // The session reports the reason of the server.
                    forgetEntries();
                    sync();
                    emit queueMoveFailed(ticket);
                });
        },
        [this, ticket = moving.ticket] { emit queueMoveFailed(ticket); });
}
void MusicAssistant::endMove(int ticket, const QString &problem) {
    forgetEntries();
    sync();
    if (problem.isEmpty()) {
        emit queueMoved(ticket);
        return;
    }
    emit settings.failure({ErrorKind::Playback, problem});
    emit queueMoveFailed(ticket);
}
void MusicAssistant::readEntries(int from, QList<Entry> found,
                                 std::function<void(QList<Entry>)> done) {
    session.request("player_queues/items",
                    {{"queue_id", queue}, {"offset", from}, {"limit", entriesPage}},
                    [this, from, found = std::move(found), done = std::move(done),
                     revision = routeRevision](QJsonValue data) mutable {
                        if (revision != routeRevision)
                            return;
                        const auto page = data.toArray();
                        for (QJsonValue item : page)
                            found.append({item["queue_item_id"].toString(), playingTime(item)});
                        if (page.size() < entriesPage)
                            done(std::move(found));
                        else
                            readEntries(from + int(page.size()), std::move(found), std::move(done));
                    });
}
std::shared_ptr<MusicAssistant::Removal> MusicAssistant::ongoingRemoval() const {
    const auto entries = removal.lock();
    return entries && entries->queue == queue ? entries : nullptr;
}
void MusicAssistant::clearUpcoming() {
    if (!canEditQueue(queue) || ongoingRemoval())
        return;
    // The server can only empty the whole queue, which stops the playback. Removing what follows
    // keeps the current entry playing.
    auto entries = std::make_shared<Removal>();
    entries->queue = queue;
    removal = entries;
    confirmQueue([this, entries](QJsonValue active) {
        if (active["is_dynamic"].toBool()) {
            emit settings.failure(
                {ErrorKind::Playback, tr("This queue manages upcoming tracks automatically.")});
            return;
        }
        readEntries(committedIndex(active) + 1, {}, [this, entries](QList<Entry> found) {
            for (const auto &entry : found)
                entries->ids << entry.id;
            removeEntries(entries);
        });
    });
}
void MusicAssistant::removeEntries(std::shared_ptr<Removal> entries) {
    while (!entries->ids.isEmpty() && entries->waiting < removalsAtOnce) {
        const auto next = [this, entries] {
            --entries->waiting;
            removeEntries(entries);
        };
        ++entries->waiting;
        // The last entry goes first, so the rest stays in order if the connection drops.
        session.request(
            "player_queues/delete_item",
            {{"queue_id", entries->queue}, {"item_id_or_index", entries->ids.takeLast()}},
            [next](QJsonValue) { next(); },
            [next, entries] {
                // The queue is not what it was. Leave the rest, and read it again.
                entries->ids.clear();
                next();
            });
    }
    if (!entries->waiting && entries->queue == queue)
        sync();
}
void MusicAssistant::stopAfterCurrent(bool stop) {
    QJsonObject args{{"player_id", player}};
    if (stop)
        args["mode"] = "end_of_item";
    session.request(stop ? "players/sleep_timer/set" : "players/sleep_timer/clear", args,
                    [this](QJsonValue) { devices(); });
}
void MusicAssistant::measureQueue(bool wanted) {
    measuring = wanted;
    reportUnlisted();
}
void MusicAssistant::forgetEntries() {
    ++edition;
    measured.clear();
    if (const auto running = measurement.lock())
        *running = -1;
}
void MusicAssistant::leaveQueue() {
    ++routeRevision;
    ++edition;
    standing = {};
    listing = {};
    earlierNeeded = earlierLimit;
    upcomingNeeded = upcomingLimit;
    measured.clear();
    measurement.reset();
    emit queued({});
    reportUnlisted();
}
void MusicAssistant::reportUnlisted() {
    const int first = listing.end(), count = qMax(0, standing.size - first);
    if (!count) {
        emit unlisted(0, 0);
        return;
    }
    // The window moves forward with the playback, so a measure stays useful for the next entries.
    if (measuredFrom <= first && measuredFrom + measured.size() == standing.size) {
        const auto rest = measured.sliced(first - measuredFrom);
        emit unlisted(count, std::accumulate(rest.begin(), rest.end(), 0), rest.contains(0));
        return;
    }
    emit unlisted(count, -1);
    if (!measuring || !measurement.expired() || ongoingRemoval())
        return;
    auto start = std::make_shared<int>(first);
    measurement = start;
    readEntries(first, {}, [this, start](QList<Entry> found) {
        measurement.reset();
        // The queue did not change meanwhile.
        if (*start >= 0) {
            measuredFrom = *start;
            for (const auto &entry : found)
                measured << entry.seconds;
            standing.size = measuredFrom + int(measured.size());
        }
        reportUnlisted();
    });
}
void MusicAssistant::playQueued(QueueOccurrence occurrence, int) {
    actOnOccurrence(occurrence, false);
}

std::optional<Media> MusicAssistant::shelfMedia(const QJsonObject &item) const {
    const auto kind = item["media_type"].toString();
    auto result = media(item);
    if (result.key.isEmpty() || result.kind != kind)
        return {};
    if ((kind == "playlist" || kind == "radio") && item["is_dynamic"].toBool()) {
        // Streaming services expose stations as dynamic playlists, or as dynamic radios since
        // 2.11. Their track list is generated while playing, so Sillage plays them and does not
        // open them as a fixed track list.
        result.kind = "station";
        result.browsable = false;
    } else if (kind == "track" || kind == "radio") {
        result.browsable = false;
    } else if (kind == "album" || kind == "artist" || kind == "playlist") {
        result.browsable = true;
    } else {
        // Podcasts, audiobooks, genres, folders and unknown types have no supported action yet.
        return {};
    }
    // ItemMapping entries report availability. Null means unknown, as for most service items.
    result.playable = item["is_playable"].toBool(true) && item["available"].toBool(true);
    if (!*result.playable && !*result.browsable)
        return {};
    return result;
}

void MusicAssistant::requestShelves(int ticket) {
    const auto list = [this, ticket] {
        session.request(
            "music/recommendations", {},
            [this, ticket](QJsonValue data) {
                // Rows that the listener turned on by hand come before the suggested ones.
                QList<Shelf> chosen, rows;
                listedItems.clear();
                for (const auto &value : data.toArray()) {
                    const auto row = value.toObject();
                    const auto provider = row["provider"].toString();
                    const auto id = row["item_id"].toString();
                    if (provider.isEmpty() || id.isEmpty())
                        continue;
                    // The server hides noisier rows, such as random picks, until users opt in.
                    const auto uri = row["uri"].toString(provider + "://folder/" + id);
                    const bool shown = session.shownRows.contains(uri);
                    if (session.hiddenRows.contains(uri) ||
                        (!shown && !row["enabled_by_default"].toBool(true)))
                        continue;
                    Shelf shelf{provider + '/' + id, row["name"].toString(),
                                row["subtitle"].toString(), providerNames.value(provider)};
                    // Some services return a row with its items. Keep them for the item request.
                    if (const auto items = row["items"].toArray(); !items.isEmpty()) {
                        QList<Media> entries;
                        for (const auto &item : items)
                            if (auto entry = shelfMedia(item.toObject()))
                                entries.append(*entry);
                        listedItems.insert(shelf.id, entries);
                    }
                    (shown ? chosen : rows).append(shelf);
                }
                emit shelves(ticket, chosen + rows);
            },
            [this, ticket] { emit shelvesFailed(ticket); });
    };
    if (providersRead) {
        list();
        return;
    }
    // Provenance is optional: an account without providers.read still gets its shelves.
    session.request(
        "providers", {},
        [this, list](QJsonValue data) {
            providersRead = true;
            for (const auto &value : data.toArray()) {
                const auto provider = value.toObject();
                providerNames.insert(provider["instance_id"].toString(),
                                     provider["name"].toString());
            }
            list();
        },
        [this, list] {
            providersRead = true;
            list();
        });
}

void MusicAssistant::requestShelf(int ticket, QString id) {
    if (const auto listed = listedItems.constFind(id); listed != listedItems.cend()) {
        emit shelfItems(ticket, *listed);
        return;
    }
    const auto slash = id.indexOf('/');
    if (slash <= 0) {
        emit shelvesFailed(ticket);
        return;
    }
    session.request(
        "music/recommendations/items",
        {{"provider", id.left(slash)}, {"item_id", id.mid(slash + 1)}},
        [this, ticket](QJsonValue data) {
            QList<Media> rows;
            for (const auto &item : data.toArray())
                if (auto entry = shelfMedia(item.toObject()))
                    rows.append(*entry);
            emit shelfItems(ticket, rows);
        },
        [this, ticket] { emit shelvesFailed(ticket); });
}
