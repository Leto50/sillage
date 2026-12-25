#pragma once
#include "interface.h"
#include <QTest>

// A source with scripted replies, shared by the UI suites.
class FakeSession final : public ProviderSession {
  public:
    void restore() override {
        connection = Connection::Ready;
        status = "Prêt";
        emit changed();
    }
};

class FakeProvider : public Provider {
  public:
    FakeSession session;
    // The latest request: what plays, the song it starts from, the songs of a list and the playlist
    // that goes on after them.
    QString played, startedAt;
    QStringList songs;
    Rest rest{};
    int plays = 0;
    QList<Action> actions;
    QList<Section> requests;
    QStringList searched;
    bool defer = false;
    bool hasPanels = false;
    bool selectable = false;
    bool hasSearch = false;
    bool hasLyrics = false;
    bool hasSeeking = false;
    bool hasVolume = false;
    bool hasShuffling = false;
    bool hasRepeating = false;
    bool hasAnalysis = false;
    bool hasWaveform = false;
    bool hasRemoval = false;
    bool hasClearing = false;
    bool hasReordering = false;
    QList<int> lyricTickets, analysisTickets, waveformTickets;
    int lastTicket = 0, lastOffset = 0;
    int searchCap = 0;
    QHash<Section, int> tickets;
    // Every ticket per section, oldest first. Home shelves and the sidebar both list playlists.
    QHash<Section, QList<int>> history;
    // Shelves of the source itself, for Feature::Discovery.
    bool hasDiscovery = false;
    bool hasCatalog = true;
    QList<int> shelfListings;
    QList<std::pair<int, QString>> shelfRequests;
    Identity identity() const override { return {"test", "Test", {}, {}}; }
    QSet<Feature> capabilities() const override {
        QSet<Feature> features{Feature::Playback};
        if (hasCatalog)
            features.insert(Feature::Catalog);
        if (hasPanels)
            features.unite({Feature::Queue, Feature::Outputs});
        if (hasRemoval)
            features.insert(Feature::QueueRemoval);
        if (hasClearing)
            features.insert(Feature::QueueClearing);
        if (hasReordering)
            features.insert(Feature::QueueReordering);
        if (hasSearch)
            features.insert(Feature::Searchable);
        if (hasLyrics)
            features.insert(Feature::Lyrics);
        if (hasSeeking)
            features.insert(Feature::Seeking);
        if (hasVolume)
            features.insert(Feature::VolumeControl);
        if (hasShuffling)
            features.insert(Feature::Shuffling);
        if (hasRepeating)
            features.insert(Feature::Repeating);
        if (hasAnalysis)
            features.insert(Feature::Analysis);
        if (hasWaveform)
            features.insert(Feature::Waveform);
        if (hasPlaylists)
            features.insert(Feature::PlaylistEditing);
        if (hasDiscovery)
            features.insert(Feature::Discovery);
        return features;
    }
    ProviderSession &sessionState() override { return session; }
    SearchScope searchScope() const override {
        return {{"track", "artist", "album", "playlist"}, searchCap};
    }
    // The sections that the source searches and the orders that it knows by itself, then what the
    // latest listing asked for.
    QSet<Section> finds;
    QHash<Section, QSet<Order>> sorts;
    QString lastQuery;
    Sorting lastSorting{};
    bool canFind(Section section) const override { return finds.contains(section); }
    bool canSort(Section section, Order order) const override {
        return sorts.value(section).contains(order);
    }
    void browse(int ticket, Section section, QString query, QString, int offset,
                Sorting sorting) override {
        requests << section;
        lastQuery = query;
        lastSorting = sorting;
        if (section == Section::Search)
            searched << query;
        tickets[section] = ticket;
        history[section].append(ticket);
        lastTicket = ticket;
        lastOffset = offset;
        if (defer)
            return;
        QList<Media> items;
        if (section == Section::Tracks)
            items.append({"opaque", "Titre", "Artiste", "", "track", 45});
        emit results(ticket, items, false);
    }
    // Sizes of the library sections. A section that is not listed has no answer.
    QHash<Section, int> sizes;
    void requestCount(int ticket, Section section) override {
        if (sizes.contains(section))
            emit counted(ticket, sizes.value(section));
    }
    // Artists whose neighbours were asked for. Tests answer with similarFound().
    QStringList similarTo;
    int similarTicket = 0;
    void requestSimilar(int ticket, QString key) override {
        similarTicket = ticket;
        similarTo << key;
    }
    void playSongs(QStringList keys, Rest next) override {
        play(keys.value(0, next.key), keys.isEmpty() ? next.start : QString(), false);
        songs = keys;
        rest = next;
    }
    void play(QString key, QString start, bool) override {
        ++plays;
        played = key;
        startedAt = start;
        songs.clear();
        rest = {};
        Timeline t;
        t.state = Transport::Playing;
        t.current = {key, "Titre", "Artiste", "", "track", 45};
        emit timeline(t);
    }
    void select(QString) override {
        if (!selectable)
            QFAIL("Unexpected output selection");
    }
    // Songs that joined the queue: whether they play next, then their keys. Only a test that
    // expects some takes them.
    bool queues = false;
    QList<std::pair<bool, QStringList>> queuings;
    void enqueue(QString key, bool next) override { enqueueSongs({key}, next); }
    void enqueueSongs(QStringList keys, bool next) override {
        if (!queues)
            QFAIL("Unexpected queue command");
        queuings.append({next, keys});
    }
    void control(Action action, int value) override {
        actions << action;
        values << value;
    }
    // Detailed copies of artwork, for displays larger than a list.
    QHash<QString, QString> largeArt;
    QString artwork(const QString &art, int edge) const override {
        return edge > 512 ? largeArt.value(art, art) : art;
    }
    QList<int> values;
    QList<QueueOccurrence> removals;
    void removeUpcoming(QueueOccurrence entry) override { removals << entry; }
    int clearings = 0;
    void clearUpcoming() override { ++clearings; }
    // Moves that the source received, and the ticket of the latest one.
    QList<QueueMove> moves;
    int moving = 0;
    void moveUpcoming(int ticket, QueueMove move) override {
        moving = ticket;
        moves << move;
    }
    QList<bool> stops;
    void stopAfterCurrent(bool stop) override { stops << stop; }
    bool measuring = false;
    void measureQueue(bool wanted) override { measuring = wanted; }
    bool numbering = false;
    void numberQueue(bool wanted) override { numbering = wanted; }
    QList<std::pair<int, int>> listings;
    void listQueue(int earlier, int upcoming) override { listings.append({earlier, upcoming}); }
    QStringList resolved;
    void resolveMedia(QString key, bool) override { resolved << key; }
    void requestLyrics(int ticket, QString) override { lyricTickets << ticket; }
    void requestAnalysis(int ticket, QString) override { analysisTickets << ticket; }
    void requestWaveform(int ticket, QString) override { waveformTickets << ticket; }
    void requestShelves(int ticket) override { shelfListings << ticket; }
    void requestShelf(int ticket, QString id) override { shelfRequests.append({ticket, id}); }
    // Playlist edits, as "verb key details", and the ticket of the latest one.
    bool hasPlaylists = false;
    bool mayCreate = true;
    QHash<QString, PlaylistRights> rights;
    QStringList edits;
    int edit = 0;
    void note(int ticket, const QStringList &words) {
        edit = ticket;
        edits << words.join(' ');
    }
    bool canCreatePlaylist() const override { return mayCreate; }
    QStringList playlistContent() const override { return {"track", "album"}; }
    std::optional<PlaylistRights> playlistRights(const QString &key) const override {
        return rights.contains(key) ? std::optional(rights.value(key)) : std::nullopt;
    }
    void createPlaylist(int ticket, QString name) override { note(ticket, {"create", name}); }
    void renamePlaylist(int ticket, QString key, QString name) override {
        note(ticket, {"rename", key, name});
    }
    void addToPlaylist(int ticket, QString key, QStringList media) override {
        note(ticket, QStringList{"add", key} + media);
    }
    void removeFromPlaylist(int ticket, QList<PlaylistOccurrence> rows) override {
        QStringList words{"remove", rows.value(0).playlist};
        for (const auto &row : std::as_const(rows))
            words << row.entry << row.key;
        note(ticket, words);
    }
    void deletePlaylist(int ticket, QString key) override { note(ticket, {"delete", key}); }
    // Answers every request of this section that is still waiting. More may follow a part.
    void answer(Section section, const QList<Media> &rows, bool part = false) {
        for (int ticket : part ? history.value(section) : history.take(section))
            emit results(ticket, rows, part);
    }
};
