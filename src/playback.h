#pragma once
#include "catalog.h"
#include "provider.h"
#include <QCache>
#include <QElapsedTimer>
#include <QTimer>
#include <functional>

class Playback : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantMap state READ state NOTIFY changed)
    Q_PROPERTY(Catalog *devices READ deviceModel CONSTANT)
    // Upcoming entries only.
    Q_PROPERTY(Catalog *queue READ queueModel CONSTANT)
    // Earlier entries, the current one and upcoming ones. Each row names its place.
    Q_PROPERTY(Catalog *entries READ entryModel CONSTANT)
    Q_PROPERTY(int currentEntry READ currentEntry NOTIFY currentEntryChanged)
    // Everything before the current entry, listed or not.
    Q_PROPERTY(int earlierCount READ earlierCount NOTIFY changed)
    // Everything after the current entry. The time is in seconds, or -1 while it is unknown.
    Q_PROPERTY(int upcomingCount READ upcomingCount NOTIFY upcomingChanged)
    Q_PROPERTY(int upcomingTime READ upcomingTime NOTIFY upcomingChanged)
    // Some entries have no known time, so the playback lasts longer than that.
    Q_PROPERTY(bool upcomingPartial READ upcomingPartial NOTIFY upcomingChanged)
    Q_PROPERTY(int detailsRevision READ detailsRevision NOTIFY mediaDetailsChanged)
    Q_PROPERTY(int mediaRevision READ mediaRevision NOTIFY mediaActionsChanged)
    Q_PROPERTY(int position READ position NOTIFY tick)
    Q_PROPERTY(QStringList searchKinds READ searchKinds CONSTANT)
    Q_PROPERTY(int searchLimit READ searchLimit CONSTANT)
  public:
    explicit Playback(Provider &source);
    Catalog *deviceModel() { return &devices; }
    Catalog *queueModel() { return &queue; }
    Catalog *entryModel() { return &entries; }
    int currentEntry() const { return currentRow; }
    int earlierCount() const { return qMax(0, time.index); }
    int upcomingCount() const { return upcoming.count; }
    int upcomingTime() const { return upcoming.seconds; }
    bool upcomingPartial() const { return upcoming.partial; }
    QStringList searchKinds() const { return scope.kinds; }
    int searchLimit() const { return scope.limit; }
    QVariantMap state() const;
    int position() const;
    // Estimated playback position, from the latest report plus monotonic time while playing.
    qint64 elapsedMs() const;
    bool advancing() const { return time.state == Transport::Playing; }
    bool online() const { return source.sessionState().connected(); }
    Q_INVOKABLE bool supports(Provider::Feature feature) const {
        return features.contains(feature);
    }
    // The same artwork, detailed enough for a display of this many pixels.
    Q_INVOKABLE QString artwork(const QString &art, int edge) const {
        return source.artwork(art, edge);
    }
    Q_INVOKABLE void choose(QString id);
    Q_INVOKABLE void useLocal();
    bool canPlay() const;
    bool canPause() const { return canPlay() && (!needsOutput() || device.canPause); }
    Q_INVOKABLE void play(QString key, QString start = "", bool random = false);
    // The songs of a list, from the chosen one on, then the rest of a playlist when it has a key.
    Q_INVOKABLE void playSongs(QStringList keys, QString rest = "", QString start = "",
                               Provider::Order order = Provider::Order::AsListed,
                               bool reversed = false);
    Q_INVOKABLE bool canEnqueue() const;
    Q_INVOKABLE void enqueue(QString key, bool next);
    // Several songs, in this order.
    Q_INVOKABLE void enqueueSongs(QStringList keys, bool next);
    int mediaRevision() const { return revision; }
    int detailsRevision() const { return resolvedRevision; }
    Q_INVOKABLE QVariant preference(QString key, bool negative) const;
    Q_INVOKABLE bool canSetPreference(QString key, bool negative) const;
    Q_INVOKABLE void setPreference(QString key, bool negative, bool value);
    Q_INVOKABLE bool canRemoveUpcoming(QString output, QString queueId, QString id) const;
    Q_INVOKABLE void removeUpcoming(QString output, QString queueId, QString id);
    Q_INVOKABLE bool canMoveUpcoming(QString output, QString queueId, QString id) const;
    // Moves an upcoming entry to the place of another one, which makes room for it. The rows show
    // it there at once, and go back if the source refuses.
    Q_INVOKABLE void moveUpcoming(QString output, QString queueId, QString id, QString place);
    // The entry this many places further, if both can change places, or nothing.
    Q_INVOKABLE QString upcomingNear(QString id, int steps) const;
    Q_INVOKABLE bool canClearUpcoming() const;
    Q_INVOKABLE void clearUpcoming();
    bool canStopAfterCurrent() const;
    Q_INVOKABLE void stopAfterCurrent(bool stop);
    Q_INVOKABLE void measureQueue(bool wanted) { source.measureQueue(wanted); }
    Q_INVOKABLE void numberQueue(bool wanted) { source.numberQueue(wanted); }
    // The listed entries are a part of the queue. Ask for more while the user scrolls through it,
    // and give them back afterwards.
    Q_INVOKABLE bool canListMore(bool earlier) const;
    Q_INVOKABLE void listMore(bool earlier);
    Q_INVOKABLE void listLess();
    Q_INVOKABLE void playQueued(QString output, QString queueId, QString id, int index);
    Q_INVOKABLE void resolveMedia(QString key, bool relationships = true);
    Q_INVOKABLE QVariantMap resolvedMedia(QString key) const;
    Q_INVOKABLE void setVisible(bool visible);
    Q_INVOKABLE void control(Provider::Action action, int value = 0);
    Q_INVOKABLE void browse(int ticket, Provider::Section category, QString query, QString parent,
                            int offset, Provider::Order order = Provider::Order::AsListed,
                            bool reversed = false);
    // What the source does by itself with a section of its library, or with the songs of a
    // playlist.
    Q_INVOKABLE bool canFind(Provider::Section section) const { return source.canFind(section); }
    Q_INVOKABLE bool canSort(Provider::Section section, Provider::Order order) const {
        return source.canSort(section, order);
    }
    Q_INVOKABLE void count(int ticket, Provider::Section section);
    Q_INVOKABLE void similar(int ticket, QString key);
    // Every browse request takes its ticket here, so requests from QML and C++ never collide.
    Q_INVOKABLE int ticket() { return ++serial; }
    Timeline time;
    Output device{"", "", -1};
  signals:
    void changed();
    void tick();
    void browseFailed(int ticket);
    void results(int ticket, QVariantList rows, bool more);
    void counted(int ticket, int total);
    void similarFound(int ticket, QVariantList artists);
    void libraryChanged();
    void mediaActionsChanged();
    void mediaDetailsChanged();
    void currentEntryChanged();
    void upcomingChanged();
    void failure(ProviderError error);
    void warning(QString message);

  private:
    void select(QString id);
    void waitForLocal();
    void identifyLocal(QString outputId);
    void cancelLocal();
    bool waiting() const { return startup.isActive(); }
    QString preferred;

    Provider &source;
    const QSet<Feature> features;
    const SearchScope scope;
    bool require(Feature feature);
    bool requireQueue();
    bool needsOutput() const { return supports(Feature::Outputs) || supports(Feature::LocalAudio); }
    QList<Output> outputs;
    Catalog queue, entries, devices;
    void updateQueue();
    void updateDevices();
    QElapsedTimer clock;
    QTimer timer, startup;
    QString localOutputId;
    // A choice that waits for this computer to be ready.
    std::function<void()> pending;
    void begin(std::function<void()> choice);
    void resolveOutput();
    // Entries as the source reports them, and as they are displayed, with the moves that it has not
    // confirmed yet.
    QList<QueueItem> listed, shown;
    // The first move is at the source, under this ticket. The others wait for its answer.
    QList<QueueMove> moves;
    int moving = 0;
    bool movable(const QueueItem &item) const;
    // The entries after this move, or nothing when they changed too much for it.
    std::optional<QList<QueueItem>> moved(QList<QueueItem> rows, const QueueMove &move) const;
    void sendMove();
    void endMove(int ticket, bool done);
    int currentRow = -1;
    struct Extent {
        int count = 0, seconds = 0;
        bool partial = false;
        bool operator==(const Extent &) const = default;
    };
    Extent upcoming, unlisted;
    bool listingMore = false;
    void updateExtent();
    // False while the listed entries describe an older queue than the timeline.
    bool settled = true;
    // The source lists only what comes next, so no entry matches the timeline.
    bool nextOnly = false;
    QHash<QString, bool> favorites, dislikes;
    QCache<QString, Media> resolved{64};
    int revision = 0, resolvedRevision = 0, serial = 0;
    void updateMediaActions();
    bool visible = true;
};
