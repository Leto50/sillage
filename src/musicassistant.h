#pragma once
#include "malisting.h"
#include "maplaylists.h"
#include "masession.h"
#include "provider.h"
#include <QHash>
#include <QQueue>
#include <memory>
class MusicAssistant final : public Provider {
  public:
    MusicAssistant();
    Identity identity() const override {
        return {"music-assistant", "Music Assistant", QUrl("qrc:/ui/MusicAssistantSettings.qml"),
                QUrl("qrc:/ui/CertificatePrompt.qml"), QUrl("qrc:/ui/MusicAssistantLogin.qml")};
    }
    QSet<Feature> capabilities() const override {
        return {Feature::Catalog,        Feature::Searchable,    Feature::Playback,
                Feature::Queue,          Feature::Outputs,       Feature::LocalAudio,
                Feature::Seeking,        Feature::VolumeControl, Feature::Shuffling,
                Feature::Repeating,      Feature::Favorites,     Feature::QueueRemoval,
                Feature::QueueClearing,  Feature::Lyrics,        Feature::Analysis,
                Feature::Waveform,       Feature::Discovery,     Feature::PlaylistEditing,
                Feature::QueueReordering};
    }
    MaSession settings;
    ProviderSession &sessionState() override { return settings; }
    QNetworkAccessManager *artworkNetwork(QObject *parent) const override;
    SearchScope searchScope() const override;
    Session &session = settings.transport;
    MaPlaylists playlists{session};
    void browse(int, Section, QString, QString, int, Sorting = {}) override;
    bool canFind(Section section) const override;
    bool canSort(Section section, Order order) const override;
    void requestCount(int ticket, Section section) override;
    void requestSimilar(int ticket, QString key) override;
    void select(QString) override;
    void play(QString, QString, bool) override;
    void playSongs(QStringList keys, Rest rest = {}) override;
    void enqueue(QString, bool) override;
    void enqueueSongs(QStringList keys, bool next) override;
    bool canEnqueue() const override;
    void control(Action, int) override;
    Media media(QJsonObject item) const;
    // Sendspin client id that plays a standalone player directly, or empty.
    static QString sendspinPeer(const QJsonObject &player);
    bool canSetPreference(Preference kind, const QString &key) const override;
    void setPreference(Preference, QString key, bool value) override;
    QString artwork(const QString &art, int edge) const override;
    void removeUpcoming(QueueOccurrence occurrence) override;
    void clearUpcoming() override;
    void moveUpcoming(int ticket, QueueMove move) override;
    void stopAfterCurrent(bool stop) override;
    void measureQueue(bool wanted) override;
    void listQueue(int earlier, int upcoming) override;
    void numberQueue(bool wanted) override;
    void playQueued(QueueOccurrence occurrence, int fallbackIndex) override;
    void resolveMedia(QString key, bool relationships) override;
    void requestLyrics(int ticket, QString key) override;
    void requestAnalysis(int ticket, QString key) override;
    void requestWaveform(int ticket, QString key) override;
    void requestShelves(int ticket) override;
    void requestShelf(int ticket, QString id) override;
    bool canCreatePlaylist() const override { return playlists.writer; }
    QStringList playlistContent() const override { return {"track", "album"}; }
    std::optional<PlaylistRights> playlistRights(const QString &key) const override {
        return playlists.rights(key);
    }
    void createPlaylist(int ticket, QString name) override { playlists.create(ticket, name); }
    void renamePlaylist(int ticket, QString key, QString name) override {
        playlists.rename(ticket, key, name);
    }
    void addToPlaylist(int ticket, QString key, QStringList media) override;
    void removeFromPlaylist(int ticket, QList<PlaylistOccurrence> rows) override {
        playlists.remove(ticket, rows);
    }
    void deletePlaylist(int ticket, QString key) override { playlists.erase(ticket, key); }
    // A recommendation entry with an action that Sillage supports, or nothing.
    std::optional<Media> shelfMedia(const QJsonObject &item) const;

  private:
    QString imageAddress(const QJsonValue &image) const;
    Media profile(const QJsonObject &item) const;
    QString player, queue;
    // The server has named the queue of the output. Until then, it goes by the name of the output.
    bool routed = false;
    bool libraryWrite = false, queueControl = false, preferencePending = false;
    struct Resolution {
        QString key;
        bool details;
    };
    QQueue<Resolution> resolutions;
    QString currentLookup;
    struct TrackRead {
        std::function<void(QJsonObject)> done;
        std::function<void()> failed;
    };
    // Concurrent reads of the same track share one music/item_by_uri request.
    QHash<QString, QList<TrackRead>> trackReads;
    void readTrack(const QString &key, std::function<void(QJsonObject)> done,
                   std::function<void()> failed);
    void requestEnvelope(int ticket, QList<QJsonObject> mappings, qint64 duration, bool answered);
    // Display names of the server's provider instances, for shelf provenance.
    QHash<QString, QString> providerNames;
    bool providersRead = false;
    // Items that a recommendation listing already carried, by shelf ID.
    QHash<QString, QList<Media>> listedItems;
    void queueResolution(QString key, bool details);
    void resolveNext();
    QHash<QString, quint64> favoriteEvents;
    quint64 eventSerial = 0;
    void readFavorite(QString key, std::function<void(QJsonValue)> done,
                      std::function<void()> failed = {});
    void publishFavorite(QJsonObject item, QString key, quint64 since);
    bool canEditQueue(const QString &id) const;
    void actOnOccurrence(QueueOccurrence occurrence, bool remove);
    // Reads the queue again before an edit. Reports a failure when another one took its place.
    void confirmQueue(std::function<void(QJsonValue)> done, std::function<void()> failed = {});
    // A move on its way to the server. The boundary is the last entry that the player owns.
    struct Moving {
        int ticket;
        QueueMove move;
        int boundary = -1;
        bool sent = false;
    };
    // Reads the entries around the move, then sends it, or checks that the server made it.
    void placeEntry(Moving moving);
    void endMove(int ticket, const QString &problem = {});
    // What an edit or a sum needs to know about an entry.
    struct Entry {
        QString id;
        int seconds;
    };
    // Reads every entry from this position on.
    void readEntries(int from, QList<Entry> found, std::function<void(QList<Entry>)> done,
                     std::function<void()> failed = {});
    // Entries that wait for their removal. It lives as long as its requests.
    struct Removal {
        QString queue;
        QStringList ids;
        int waiting = 0;
        // It is not known yet which entries leave, or more of them came in the meantime.
        bool reading = false, again = false;
        void stopReading() { reading = again = false; }
    };
    std::weak_ptr<Removal> removal;
    // The removal that empties the selected queue, if any.
    std::shared_ptr<Removal> ongoingRemoval() const;
    void emptyQueue();
    void readRemoval(std::shared_ptr<Removal> entries);
    void removeEntries(std::shared_ptr<Removal> entries);
    // Where the playback stands in the queue, from its latest report.
    struct Standing {
        int index = -1, boundary = -1, size = 0;
        bool editable = false, playable = false, shuffled = false, ended = false;
    };
    Standing standing;
    // Entries listed on each side of the current one, unless the display needs more.
    static constexpr int earlierLimit = 30, upcomingLimit = 100;
    // The part of the queue that Sillage shows. It grows while the user scrolls through it.
    struct Listing {
        int from = 0, edition = 0;
        QList<QueueItem> rows;
        int end() const { return from + int(rows.size()); }
    };
    Listing listing;
    // Changes with the content of the queue, so that answers about two contents are never joined.
    int edition = 1;
    // Entries needed on each side of the current one.
    int earlierNeeded = earlierLimit, upcomingNeeded = upcomingLimit;
    // Places in the playlist that the queue plays from, by the addresses of its tracks.
    struct Numbering {
        QString playlist;
        QHash<QString, int> places;
        int size = 0;
    };
    Numbering numbering;
    bool numbersWanted = false;
    // The playlist of the latest request.
    QString numberingAsked;
    void readNumbers(const QString &playlist);
    int numberOf(QJsonValue entry) const;
    void readListing(int from, int to, bool whole);
    void completeListing();
    void trimListing();
    void reportListing();
    bool measuring = false;
    // Playing time of each entry from `measuredFrom` on, until the queue changes.
    int measuredFrom = 0;
    QList<int> measured;
    // Start of the measure in progress, or -1 when the queue changed since.
    std::weak_ptr<int> measurement;
    void forgetEntries();
    void leaveQueue();
    void reportUnlisted();
    int revision = 0, deviceRevision = 0, routeRevision = 0;
    QTimer refresh, library, queueRefresh;
    // The order as the server takes it, or nothing for its own one.
    QJsonObject sortArgs(Section section, Sorting sorting) const;
    void readLibrary(Section section, const QJsonObject &args,
                     std::function<void(QList<Media>)> done, std::function<void()> failed);
    void browseLibrary(int ticket, Section section, const QString &query, int offset,
                       Sorting sorting);
    void findWords(Section section, QJsonObject args, const QString &query,
                   const QList<Media> &known, std::function<void(QList<Media>)> done);
    // The rows of an answer, with what joins them to the rows of another one.
    QList<Listed> listed(const QJsonArray &items) const;
    static QStringList serviceCopies(const QJsonValue &item);
    // An artist page: its key, where the artist is, and the same artist at the services.
    struct ArtistRead {
        QString key, address, name;
        QStringList services;
        // The service was searched by name, so it may be about somebody else.
        bool guessed = false;
    };
    struct ArtistLists {
        QJsonArray ranking, songs, albums, releases;
        int failures = 0;
    };
    void browseArtist(int ticket, const QString &key);
    void describeArtist(int ticket, const QString &key, const QString &address);
    void listArtist(int ticket, const ArtistRead &artist);
    QList<Media> artistRows(const ArtistRead &artist, const ArtistLists &lists) const;
    // Answers with an address at a music service, or with nothing.
    void findArtist(const QString &name, std::function<void(QString)> done);
    struct AlbumRead {
        QString key;
        QJsonObject record;
        QJsonArray songs;
        bool answered = false;
    };
    void readAlbum(const QString &key, std::shared_ptr<AlbumRead> album,
                   std::function<void()> described, std::function<void()> done);
    void browseAlbum(int ticket, const QString &key);
    // Where to play an album that the library holds only by name, and where each song of its page
    // is there. The key is empty for every other album.
    struct WholeAlbum {
        QString key;
        QHash<QString, QString> places;
        // False once the album changed at the server.
        bool checked = false;
    };
    QHash<QString, WholeAlbum> wholeAlbums;
    // The library may also hold an album without a picture. Its songs have one.
    QHash<QString, QString> songCovers;
    void coverAlbums(const QList<Media> &rows, std::function<void(QList<Media>)> done);
    void findWhole(const QString &key, std::function<void(WholeAlbum)> done);
    // The server looks up every song of a request before it answers, and a music service lets it
    // ask only a few times per second. The other commands of the player wait meanwhile, so a list
    // joins the queue in small parts.
    static constexpr int songsAtOnce = 10;
    // What the user sent to a queue and that is not all there yet. The rest of a playlist may
    // follow the songs. Those that play next come from the last one to the first, since each part
    // goes right after the current entry.
    struct SongList {
        // An output in a group plays the queue of that group, which the server may name later.
        QString output, queue;
        QStringList keys = {};
        bool next = false;
        int atOnce = songsAtOnce;
        Rest rest = {};
        // The queue starts again with it.
        bool replaces = false;
        // The first entry of the queue, which tells that it is still the same one.
        QString first = {};
        // Whether a part of it was sent before, and whether one is on its way.
        bool begun = false, sent = false;
        // The user emptied the queue in the meantime.
        bool cleared = false;
        bool over() const { return cleared || (keys.isEmpty() && rest.key.isEmpty()); }
        bool shares(const SongList &other) const {
            return queue == other.queue || output == other.output;
        }
    };
    using Joining = std::shared_ptr<SongList>;
    // In the order in which the user asked for them.
    QList<Joining> joining;
    bool isHere(const SongList &list) const { return list.shares({player, queue}); }
    void followOutput(SongList &list) const {
        if (!routed || list.output != player || list.queue == queue)
            return;
        list.queue = queue;
        list.first.clear();
    }
    Joining choose();
    void join(const SongList &list);
    void goOn();
    void addSongs(const Joining &list);
    void addPart(const Joining &list);
    void advance(const Joining &list);
    void leave(const Joining &list);
    QJsonObject restArgs(const Rest &rest) const;
    // The server names a collection its own way, which may not be the key that led to it. This
    // keeps the keys of each address, so that a page knows when its own content plays.
    QMultiHash<QString, QString> names;
    void learnName(const QString &address, const QString &key);
    // The collection that the server just started, until it tells the address of it.
    QString naming;
    void nameNext(const QString &key, const Joining &choice);
    // Address of the collection that plays now.
    QString origin;
    void nameOrigin(Media &container);
    void devices();
    void sync();
    void handle(QString name, QString id, QJsonValue data);
};
