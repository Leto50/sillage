#pragma once
#include "analysis.h"
#include "lyrics.h"
#include <QObject>
#include <QSet>
#include <QUrl>
#include <QVariant>
#include <algorithm>
#include <optional>
struct MediaLink {
    QString key, title, kind;
    bool operator==(const MediaLink &) const = default;
    QVariantMap view() const { return {{"key", key}, {"title", title}, {"kind", kind}}; }
};
// One edition of a track that the source can play, as the source describes it.
struct MediaSource {
    QString provider, format;
    // Zero when unknown. Lossy editions leave sample rate and bit depth at zero.
    int sampleRate = 0, bitDepth = 0, bitRate = 0;
    bool lossless = false, available = true;
    // A file that the user owns and can tag.
    bool local = false;
    bool operator==(const MediaSource &) const = default;
    QVariantMap view() const {
        return {{"provider", provider},   {"format", format},   {"sampleRate", sampleRate},
                {"bitDepth", bitDepth},   {"bitRate", bitRate}, {"lossless", lossless},
                {"available", available}, {"local", local}};
    }
};
enum class Preference { Favorite, Disliked };
Q_DECLARE_METATYPE(Preference)

struct Media {
    QString key, title, artist, art, kind;
    int duration = 0, year = 0;
    QList<MediaLink> artists;
    MediaLink album;
    std::optional<bool> favorite, disliked;
    // Actions the source confirmed for this item. Unset keeps the behavior of its kind.
    std::optional<bool> playable, browsable;
    // Addresses that anyone may open, for sharing outside this computer. Empty when unknown.
    QString publicArt, publicLink;
    // Editions behind a track, best first. Empty when the source did not describe them.
    QList<MediaSource> sources;
    // ISO release date, when the source knows more than the year.
    QString releaseDate;
    // Edition qualifier kept apart from the title, such as "Live".
    QString version;
    // Open identifiers of the recording: MusicBrainz ID and ISRCs.
    QString recordingId;
    QStringList isrcs;
    // For the current item and its origin: their other keys at the source, where a list or a page
    // may use one of them.
    QStringList aliases;
    // For a row of a playlist: the playlist that lists it, the source's own identity of this
    // occurrence, which tells repeated tracks apart, and its place there from one, in whatever
    // order the rows come. Without a place, only a playlist in its own order shows numbers.
    QString playlist, entry;
    int number = 0;
    // For an album: "album", "single", "ep", "live" or another word of the source.
    QString albumType;
    // For a song of an artist: it is among the most played ones, which the source lists first.
    bool popular = false;
    // For an artist: a wide picture that can fill the top of a page, a text about them, their
    // genres, and the year in which a group was formed or a person was born.
    QString wideArt, biography;
    QStringList genres;
    int formed = 0, born = 0;
    bool operator==(const Media &) const = default;
    QVariantMap view() const {
        QVariantList credits, editions;
        for (const auto &credit : artists)
            credits.append(credit.view());
        for (const auto &edition : sources)
            editions.append(edition.view());
        return {{"key", key},
                {"title", title},
                {"artist", artist},
                {"art", art},
                {"kind", kind},
                {"duration", duration},
                {"year", year},
                {"artists", credits},
                {"sources", editions},
                {"releaseDate", releaseDate},
                {"version", version},
                {"recordingId", recordingId},
                {"isrcs", isrcs},
                {"playlist", playlist},
                {"entry", entry},
                {"number", number},
                {"albumType", albumType},
                {"popular", popular},
                {"wideArt", wideArt},
                {"biography", biography},
                {"genres", genres},
                {"formed", formed},
                {"born", born},
                {"link", publicLink},
                {"album", album.view()},
                {"favorite", favorite ? QVariant(*favorite) : QVariant()},
                {"disliked", disliked ? QVariant(*disliked) : QVariant()},
                {"playable", playable ? QVariant(*playable) : QVariant()},
                {"browsable", browsable ? QVariant(*browsable) : QVariant()}};
    }
};
struct Output {
    QString id, name;
    int volume = -1;
    bool canPause = false;
    // Playback ends with the current item. Unset when this output cannot stop there by itself.
    std::optional<bool> stopsAfterCurrent;
    bool operator==(const Output &) const = default;
};
enum class Transport { Stopped, Playing, Paused };
enum class Repeat { Off, All, One };
struct Timeline {
    Transport state = Transport::Stopped;
    Repeat repeat = Repeat::Off;
    bool shuffle = false;
    int index = -1;
    // Seconds since the start of the current item, with the precision the source reports.
    double position = 0;
    Media current;
    // The playlist, album or other collection that the current item was played from. Empty when the
    // source does not know it.
    Media origin;
    // Place of the current item in the playlist that it was played from, from one, and the size of
    // that playlist. Zeros when they are unknown.
    int originPlace = 0, originSize = 0;
    // The queue played to its end. The current item is only the last one that was heard.
    bool ended = false;
    bool operator==(const Timeline &) const = default;
};
struct QueueOccurrence {
    QString output, queue, id;
    bool valid() const { return !output.isEmpty() && !queue.isEmpty() && !id.isEmpty(); }
    bool operator==(const QueueOccurrence &) const = default;
};
// An upcoming entry and the place it goes to, named by its neighbours there as the user sees them.
// The source can then refuse a move when its queue changed since. The entry itself is never one of
// them. An empty neighbour is an end of the queue.
struct QueueMove {
    QueueOccurrence entry;
    QString after, before;
    bool valid() const { return entry.valid() && !(after.isEmpty() && before.isEmpty()); }
    bool operator==(const QueueMove &) const = default;
};
// One row of a playlist. The entry is opaque, and the key is the media that the user sees there, so
// that a source can refuse an edit when its playlist changed since.
struct PlaylistOccurrence {
    QString playlist, entry, key;
    bool valid() const { return !playlist.isEmpty() && !entry.isEmpty() && !key.isEmpty(); }
    bool operator==(const PlaylistOccurrence &) const = default;
};
// What this account may change on one playlist, as far as the source tells.
struct PlaylistRights {
    // Add and remove entries.
    bool tracks = false;
    bool rename = false;
    // Delete the playlist itself. Removing a reference to somebody else's playlist is not that.
    bool erase = false;
    bool operator==(const PlaylistRights &) const = default;
};
struct QueueItem {
    Media media;
    int index;
    QString id;
    QString output, queue;
    bool removable = false;
    bool playable = true;
    // Place in the playlist that this entry comes from, from one, or zero when it is unknown. The
    // queue may hold only a part of the playlist, in another order.
    int number = 0;
    // It can change places with the other movable entries.
    bool movable = false;
    bool operator==(const QueueItem &) const = default;
    QueueOccurrence occurrence() const { return {output, queue, id}; }
};
enum class Connection { Offline, Connecting, Attention, Ready, Failed };
enum class ErrorKind { Connection, Catalog, Playback, Configuration, LocalAudio, Unsupported };
struct ProviderError {
    ErrorKind kind;
    QString message;
};

class ProviderSession : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool connected READ connected NOTIFY changed)
    // Whether the source knows where to connect. Until then, the window shows its login form.
    Q_PROPERTY(bool configured READ configured NOTIFY changed)
    Q_PROPERTY(QString status MEMBER status NOTIFY changed)
    Q_PROPERTY(bool local READ local NOTIFY changed)
  public:
    Connection connection = Connection::Offline;
    QString status = "Hors ligne";
    bool connected() const { return connection == Connection::Ready; }
    virtual bool configured() const { return true; }
    virtual void restore() = 0;
    virtual bool local() const { return false; }
    virtual void useLocal() {}
    virtual void choose(QString id) { emit outputRequested(id); }
  signals:
    void changed();
    void outputRequested(QString id);
    void localStarting();
    void localResolved(QString outputId);
    void localStopped();
    void failure(ProviderError error);
};

// Entity kinds that Section::Search returns, and the most rows per kind (0 when unknown).
struct SearchScope {
    QStringList kinds;
    int limit = 0;
};

class QNetworkAccessManager;
class Provider : public QObject {
    Q_OBJECT
  public:
    enum class Action {
        Play,
        Pause,
        Toggle,
        Stop,
        Next,
        Previous,
        Seek,
        Volume,
        Shuffle,
        RepeatMode,
        Jump
    };
    Q_ENUM(Action)
    enum class Section { Albums, Artists, Tracks, Playlists, Search, Detail };
    Q_ENUM(Section)
    // Orders of a list of songs. A playlist has one by itself.
    enum class Order { AsListed, ByTitle, ByArtist, ByAlbum, ByDuration };
    Q_ENUM(Order)
    struct Sorting {
        Order order;
        bool reversed;
        bool operator==(const Sorting &) const = default;
    };
    // A playlist from one of its songs on, in this order.
    struct Rest {
        QString key, start;
        Sorting sorting;
    };
    enum class Feature {
        Catalog,
        Searchable,
        Playback,
        Queue,
        Outputs,
        LocalAudio,
        Seeking,
        VolumeControl,
        Shuffling,
        Repeating,
        Favorites,
        NegativePreference,
        // Remove one upcoming entry, and drop all of them at once. A source may do only one of
        // these.
        QueueRemoval,
        QueueClearing,
        // Move one upcoming entry to another place.
        QueueReordering,
        Lyrics,
        Analysis,
        Waveform,
        Discovery,
        // Create playlists and change those that playlistRights() opens.
        PlaylistEditing
    };
    Q_ENUM(Feature)
    // A group of media for the home page. The producer describes it and Sillage renders it.
    struct Shelf {
        enum class Layout { Automatic, Row, Grid, List };
        // Stable within the producer that lists it.
        QString id;
        QString title, subtitle;
        // The service that supplied the content, when the producer knows it.
        QString origin;
        Layout layout = Layout::Automatic;
        // A complete listing of the same content, when the source has one.
        std::optional<Section> more;
        bool operator==(const Shelf &) const = default;
    };
    struct Identity {
        QString id, name;
        // Interface files of the source: its settings, its questions and its first login.
        QUrl settings, prompt, login = {};
    };
    virtual Identity identity() const = 0;
    virtual QSet<Feature> capabilities() const = 0;
    virtual ProviderSession &sessionState() = 0;
    virtual QNetworkAccessManager *artworkNetwork(QObject *parent) const;
    virtual SearchScope searchScope() const { return {{"track", "artist", "album", "playlist"}}; }
    // A section of the library lists what the query finds, when canFind() says so: each of its
    // words is somewhere in the title, the artist or the album, whatever its case and its accents.
    // The order is one that canSort() offers, or the source's own.
    virtual void browse(int ticket, Section category, QString query, QString parent, int offset,
                        Sorting sorting = {}) = 0;
    virtual bool canFind(Section) const { return false; }
    // For Section::Tracks, and for Section::Detail, which stands for the songs of a playlist.
    // Sillage sorts a playlist by itself when its source does not, and then plays its songs one by
    // one.
    virtual bool canSort(Section, Order) const { return false; }
    // Artists close to this one, closest first. Answer with similarFound(ticket, ...), or not at
    // all when the source knows none.
    virtual void requestSimilar(int /*ticket*/, QString /*key*/) {}
    // How many items a library section holds in all. Answer with counted(ticket, ...), or not at
    // all when the source cannot tell.
    virtual void requestCount(int /*ticket*/, Section) {}
    virtual void select(QString id) = 0;
    virtual void play(QString key, QString start, bool shuffle) = 0;
    // Songs that no album or playlist holds together, in this order, then the rest of a playlist
    // when it has a key. The first one starts at once. Without songs, the rest does. A source that
    // plays one thing at a time leaves the others out.
    virtual void playSongs(QStringList keys, Rest rest = {}) {
        play(keys.value(0, rest.key), keys.isEmpty() ? rest.start : QString(), false);
    }
    virtual void enqueue(QString key, bool next) = 0;
    // Several songs at once, in this order: right after the current entry, or behind the others.
    virtual void enqueueSongs(QStringList keys, bool next) {
        // Each of them goes right after the current entry, so the last one goes first.
        if (next)
            std::ranges::reverse(keys);
        for (const auto &key : std::as_const(keys))
            enqueue(key, next);
    }
    virtual void control(Action action, int value) = 0;
    virtual bool canEnqueue() const { return true; }
    virtual bool canSetPreference(Preference, const QString &) const { return false; }
    virtual void setPreference(Preference, QString, bool) {}
    // The same artwork for a display of this many pixels. Media::art is sized for lists.
    virtual QString artwork(const QString &art, int) const { return art; }
    virtual void removeUpcoming(QueueOccurrence) {}
    // For sources with Feature::QueueClearing. Drop everything after the current entry, unlisted
    // entries included. The current one plays on.
    virtual void clearUpcoming() {}
    // For sources with Feature::QueueReordering. Answer with queueMoved(ticket) once the source
    // holds the entry there, or with queueMoveFailed(ticket) after the session reported why. Move
    // nothing when the neighbours are no longer side by side. Sillage sends one move at a time.
    virtual void moveUpcoming(int, QueueMove) {}
    // For outputs that report stopsAfterCurrent.
    virtual void stopAfterCurrent(bool) {}
    // The playing time of unlisted entries is needed only while it is displayed.
    virtual void measureQueue(bool) {}
    // The numbers of the entries in their playlist are needed only while they are displayed.
    virtual void numberQueue(bool) {}
    // A display that scrolls through the queue needs at least this many entries on each side of the
    // current one. Answer with queued(). Zeros restore the usual listing.
    virtual void listQueue(int /*earlier*/, int /*upcoming*/) {}
    // Jump to any entry that queued() listed, earlier ones included.
    virtual void playQueued(QueueOccurrence, int fallbackIndex) {
        control(Action::Jump, fallbackIndex);
    }
    virtual void resolveMedia(QString, bool) {}
    // Answer with lyricsFound(ticket, ...) or lyricsFailed(ticket). An empty result means that the
    // source has no lyrics for this item. Sources declare Feature::Lyrics.
    virtual void requestLyrics(int, QString) {}
    // Answer with analysisFound(ticket, ...) or analysisFailed(ticket). An empty result means
    // that the source has no tempo or key for this item. Sources declare Feature::Analysis.
    virtual void requestAnalysis(int, QString) {}
    // Answer with waveformFound(ticket, ...) or waveformFailed(ticket). An empty result means
    // that the source has no energy envelope for this item. Sources declare Feature::Waveform.
    virtual void requestWaveform(int, QString) {}
    // Sources with Feature::Discovery list their shelves with shelves(ticket, ...) and the items of
    // one shelf with shelfItems(ticket, ...). Either request may end with shelvesFailed(ticket).
    virtual void requestShelves(int) {}
    virtual void requestShelf(int, QString) {}
    // Sources with Feature::PlaylistEditing. Each edit ends with playlistEdited(ticket, ...) once
    // the source confirmed it, or with playlistEditFailed(ticket) after the session reported why.
    // Sillage sends one edit at a time. A confirmed edit also reports libraryChanged().
    virtual bool canCreatePlaylist() const { return false; }
    // Kinds of media that addToPlaylist() takes. An album stands for its tracks.
    virtual QStringList playlistContent() const { return {"track"}; }
    // Unset while the source has not described this playlist. resolveMedia() asks for it, and
    // mediaActionsChanged() tells about a change.
    virtual std::optional<PlaylistRights> playlistRights(const QString &) const { return {}; }
    virtual void createPlaylist(int, QString /*name*/) {}
    virtual void renamePlaylist(int, QString /*key*/, QString /*name*/) {}
    virtual void addToPlaylist(int, QString /*key*/, QStringList /*media*/) {}
    // Rows of one playlist, which leave it together. Must not remove any of them when the playlist
    // no longer holds one of these media there.
    virtual void removeFromPlaylist(int, QList<PlaylistOccurrence>) {}
    virtual void deletePlaylist(int, QString /*key*/) {}

  signals:
    void browseFailed(int ticket);
    // For Section::Detail, `more` means that these are the rows known so far. The same ticket then
    // brings the whole list, once a slower service answered.
    void results(int ticket, QList<Media> rows, bool more);
    void counted(int ticket, int total);
    void similarFound(int ticket, QList<Media> artists);
    void outputs(QList<Output> devices);
    void timeline(Timeline state);
    void elapsed(double seconds);
    // Entries around the current one, in queue order. Timeline::index tells earlier, current and
    // upcoming entries apart, so report the timeline first. Earlier entries are optional.
    void queued(QList<QueueItem> rows);
    // Upcoming entries that queued() left out, and their playing time, or -1 while it is unknown.
    // It is partial when some of them have no known time. A report holds until the next one.
    void unlisted(int count, int seconds, bool partial = false);
    void queueMoved(int ticket);
    void queueMoveFailed(int ticket);
    void libraryChanged();
    void mediaActionsChanged();
    void preferenceChanged(Preference, QStringList keys, bool value);
    void mediaResolved(Media media);
    void lyricsFound(int ticket, Lyrics text);
    void lyricsFailed(int ticket);
    // Lyrics for this media key may have changed at the source.
    void lyricsChanged(QString key);
    void analysisFound(int ticket, TrackAnalysis analysis);
    void analysisFailed(int ticket);
    void waveformFound(int ticket, Waveform waveform);
    void waveformFailed(int ticket);
    void shelves(int ticket, QList<Provider::Shelf> list);
    void shelfItems(int ticket, QList<Media> items);
    void shelvesFailed(int ticket);
    // The playlist as it is now, and how many entries it gained. Zero additions mean that it held
    // them already. A deleted playlist has no key.
    void playlistEdited(int ticket, Media playlist, int added);
    void playlistEditFailed(int ticket);
    // This playlist is gone, or this account lost sight of it.
    void playlistRemoved(QString key);
};
using Action = Provider::Action;
using Section = Provider::Section;
using Feature = Provider::Feature;
using Shelf = Provider::Shelf;
using Order = Provider::Order;
using Sorting = Provider::Sorting;
using Rest = Provider::Rest;
