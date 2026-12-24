#pragma once
#include "catalog.h"
#include "shelves.h"
#include <QPointer>

// Composes the home page from independent shelf producers. Shelves keep their identity and
// position across refreshes, and their items load on demand with bounded concurrency.
class Home final : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    // True until the first listing round settles.
    Q_PROPERTY(bool loading READ loading NOTIFY statusChanged)
    // True when a producer could not list its shelves, or a shelf kept older items.
    Q_PROPERTY(bool incomplete READ incomplete NOTIFY statusChanged)
    // What the shelves amount to: "ready" as soon as one has something, "loading" until then, and
    // "empty" when none has. Nothing came at all when it is "failed", then "retrying" while the
    // page asks for it again.
    Q_PROPERTY(QString outcome READ outcome NOTIFY statusChanged)
  public:
    enum Role {
        IdRole = Qt::UserRole + 1,
        TitleRole,
        SubtitleRole,
        OriginRole,
        LayoutRole,
        MoreRole,
        StatusRole,
        ItemsRole,
        KindRole
    };
    static constexpr int shelfLimit = 24;
    static constexpr int itemLimit = 24;
    // Some Music Assistant 2.10.16 rows, such as Last.fm suggestions, take about 13 s each.
    static constexpr int concurrentLoads = 4;

    Home(Playback &playback, ProviderSession &session, QList<ShelfProducer *> producers,
         QObject *parent = nullptr);
    ~Home() override;
    int count() const { return int(entries.size()); }
    bool loading() const { return listing; }
    bool incomplete() const { return partial; }
    QString outcome() const { return result; }
    int rowCount(const QModelIndex &parent = {}) const override {
        return parent.isValid() ? 0 : count();
    }
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    // Lists every producer again. Shelves already shown stay in place and reload their items.
    Q_INVOKABLE void refresh();
    // Loads the items of a shelf that has none yet, or retries a failed one.
    Q_INVOKABLE void request(int row);
    Q_INVOKABLE void clear();
    // Shows fixed shelves without producers, for demo mode.
    Q_INVOKABLE void preview(const QVariantList &shelves);
    // The first playable item of this kind across loaded shelves.
    Q_INVOKABLE QVariantMap first(const QString &kind) const;

  signals:
    void countChanged();
    void statusChanged();

  private:
    enum class Status { Idle, Loading, Ready, Empty, Failed };
    struct Entry {
        QString key;
        int producer = -1;
        Shelf shelf;
        Status status = Status::Idle;
        QPointer<Catalog> items;
        QString kind;
    };
    struct Candidate {
        QString key;
        int producer;
        Shelf shelf;
    };
    void listed(int producer, int ticket, const QList<Shelf> &shelves);
    void listFailed(int producer, int ticket);
    void compose();
    void loaded(int ticket, const QVariantList &rows);
    void updateItems(int row, const QVariantList &items);
    void loadFailed(int ticket);
    void enqueue(const QString &key);
    void pump();
    void schedulePump();
    int find(const QString &key) const;
    void setStatus(int row, Status status);
    void setListing(bool active, bool failed);
    void review(bool changed = false);
    void remove(int row);
    Catalog *newCatalog();

    Playback &playback;
    QList<ShelfProducer *> producers;
    QList<Entry> entries;
    // Listing tickets of the current round, by producer, and the shelves received so far.
    QHash<int, int> listings;
    QList<std::optional<QList<Shelf>>> received;
    bool roundFailed = false;
    QHash<int, QString> loads;
    QStringList queue;
    bool pumpScheduled = false;
    bool listing = false, partial = false, previewing = false;
    QString result = "empty";
};
