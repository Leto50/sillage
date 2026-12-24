#include "home.h"
#include <QQmlEngine>
#include <QSet>
#include <algorithm>

namespace {
QString layoutName(Shelf::Layout layout) {
    switch (layout) {
    case Shelf::Layout::Row:
        return "row";
    case Shelf::Layout::Grid:
        return "grid";
    case Shelf::Layout::List:
        return "list";
    default:
        return "auto";
    }
}
Shelf::Layout layoutFrom(const QString &name) {
    if (name == "row")
        return Shelf::Layout::Row;
    if (name == "grid")
        return Shelf::Layout::Grid;
    if (name == "list")
        return Shelf::Layout::List;
    return Shelf::Layout::Automatic;
}
// The Navigation page that lists the same content in full.
QString pageName(const std::optional<Section> &section) {
    if (!section)
        return {};
    switch (*section) {
    case Section::Albums:
        return "albums";
    case Section::Artists:
        return "artists";
    case Section::Playlists:
        return "playlists";
    case Section::Tracks:
        return "tracks";
    default:
        return {};
    }
}
std::optional<Section> sectionFrom(const QString &page) {
    if (page == "albums")
        return Section::Albums;
    if (page == "artists")
        return Section::Artists;
    if (page == "playlists")
        return Section::Playlists;
    if (page == "tracks")
        return Section::Tracks;
    return {};
}
// Items need a key for every action. Repeated keys add nothing to a shelf.
QVariantList usable(const QVariantList &rows) {
    QVariantList items;
    QSet<QString> seen;
    for (const auto &row : rows) {
        const auto key = row.toMap().value("key").toString();
        if (key.isEmpty() || seen.contains(key))
            continue;
        seen.insert(key);
        items.append(row);
        if (items.size() == Home::itemLimit)
            break;
    }
    return items;
}

// The kind that all items of a shelf share, for shelves with a form of their own. Radios count as
// stations.
QString sharedKind(const QVariantList &items) {
    QString shared;
    for (const auto &item : items) {
        auto kind = item.toMap().value("kind").toString();
        if (kind == "radio")
            kind = "station";
        if (!shared.isEmpty() && kind != shared)
            return {};
        shared = kind;
    }
    return shared;
}
} // namespace

Home::Home(Playback &playback, ProviderSession &session, QList<ShelfProducer *> producers,
           QObject *parent)
    : QAbstractListModel(parent), playback(playback), producers(std::move(producers)) {
    for (int i = 0; i < this->producers.size(); ++i) {
        auto *producer = this->producers[i];
        connect(producer, &ShelfProducer::listed, this,
                [this, i](int ticket, QList<Shelf> shelves) { listed(i, ticket, shelves); });
        connect(producer, &ShelfProducer::loaded, this, &Home::loaded);
        connect(producer, &ShelfProducer::failed, this, [this, i](int ticket) {
            if (listings.contains(ticket))
                listFailed(i, ticket);
            else
                loadFailed(ticket);
        });
    }
    connect(&session, &ProviderSession::changed, this, [this, &session] {
        if (!session.connected() && !previewing)
            clear();
    });
}

Home::~Home() {
    for (auto &entry : entries)
        delete entry.items;
}

QHash<int, QByteArray> Home::roleNames() const {
    return {{IdRole, "shelfId"},    {TitleRole, "title"},   {SubtitleRole, "subtitle"},
            {OriginRole, "origin"}, {LayoutRole, "layout"}, {MoreRole, "more"},
            {StatusRole, "status"}, {ItemsRole, "items"},   {KindRole, "kind"}};
}

QVariant Home::data(const QModelIndex &index, int role) const {
    if (!index.isValid() || index.row() >= count())
        return {};
    const auto &entry = entries[index.row()];
    switch (role) {
    case IdRole:
        return entry.key;
    case TitleRole:
        return entry.shelf.title;
    case SubtitleRole:
        return entry.shelf.subtitle;
    case OriginRole:
        return entry.shelf.origin;
    case LayoutRole:
        return layoutName(entry.shelf.layout);
    case MoreRole:
        return pageName(entry.shelf.more);
    case StatusRole:
        switch (entry.status) {
        case Status::Idle:
            return "idle";
        case Status::Loading:
            return "loading";
        case Status::Ready:
            return "ready";
        case Status::Empty:
            return "empty";
        case Status::Failed:
            return "failed";
        }
        return {};
    case ItemsRole:
        return QVariant::fromValue<QObject *>(entry.items.data());
    case KindRole:
        return entry.kind;
    default:
        return {};
    }
}

void Home::refresh() {
    if (previewing)
        return;
    listings.clear();
    received = QList<std::optional<QList<Shelf>>>(producers.size());
    roundFailed = false;
    setListing(true, false);
    if (producers.isEmpty()) {
        compose();
        return;
    }
    // Register every ticket before a producer can answer.
    QList<int> tickets;
    for (int i = 0; i < producers.size(); ++i) {
        tickets.append(playback.ticket());
        listings.insert(tickets.last(), i);
    }
    for (int i = 0; i < producers.size(); ++i)
        producers[i]->list(tickets[i]);
}

void Home::listed(int producer, int ticket, const QList<Shelf> &shelves) {
    if (listings.value(ticket, -1) != producer)
        return;
    listings.remove(ticket);
    received[producer] = shelves;
    if (listings.isEmpty())
        compose();
}

void Home::listFailed(int producer, int ticket) {
    if (listings.value(ticket, -1) != producer)
        return;
    listings.remove(ticket);
    roundFailed = true;
    if (listings.isEmpty())
        compose();
}

void Home::compose() {
    QList<Candidate> target;
    QSet<QString> keys;
    for (int i = 0; i < producers.size(); ++i) {
        if (!received.value(i)) {
            // Keep what this producer showed before its listing failed.
            for (const auto &entry : std::as_const(entries))
                if (entry.producer == i)
                    target.append({entry.key, i, entry.shelf});
            continue;
        }
        for (const auto &shelf : *received[i]) {
            const auto key = producers[i]->name() + '/' + shelf.id;
            if (shelf.id.isEmpty() || shelf.title.isEmpty() || keys.contains(key))
                continue;
            keys.insert(key);
            target.append({key, i, shelf});
        }
    }
    target = target.mid(0, shelfLimit);
    keys.clear();
    for (const auto &candidate : std::as_const(target))
        keys.insert(candidate.key);

    const int previousCount = count();
    for (int row = count() - 1; row >= 0; --row)
        if (!keys.contains(entries[row].key))
            remove(row);
    for (int i = 0; i < target.size(); ++i) {
        const auto &candidate = target[i];
        int from = -1;
        for (int row = i; row < count() && from < 0; ++row)
            if (entries[row].key == candidate.key)
                from = row;
        if (from < 0) {
            beginInsertRows({}, i, i);
            entries.insert(i, {candidate.key, candidate.producer, candidate.shelf, Status::Idle,
                               newCatalog()});
            endInsertRows();
            continue;
        }
        if (from != i) {
            beginMoveRows({}, from, from, {}, i);
            entries.move(from, i);
            endMoveRows();
        }
        auto &entry = entries[i];
        if (entry.shelf != candidate.shelf) {
            entry.shelf = candidate.shelf;
            emit dataChanged(index(i), index(i));
        }
        // Shelves already shown reload in the background and keep their items meanwhile.
        if (entry.status != Status::Idle)
            enqueue(entry.key);
        if (entry.status == Status::Failed)
            setStatus(i, Status::Loading);
    }
    if (previousCount != count())
        emit countChanged();
    setListing(false, roundFailed);
}

void Home::remove(int row) {
    beginRemoveRows({}, row, row);
    auto entry = entries.takeAt(row);
    endRemoveRows();
    queue.removeAll(entry.key);
    // Delegates may still hold the model during their removal.
    if (entry.items)
        entry.items->deleteLater();
}

Catalog *Home::newCatalog() {
    auto *items = new Catalog;
    // QML must never take ownership of a model that the composer reuses.
    QQmlEngine::setObjectOwnership(items, QQmlEngine::CppOwnership);
    return items;
}

void Home::request(int row) {
    if (row < 0 || row >= count())
        return;
    const auto status = entries[row].status;
    if (status != Status::Idle && status != Status::Failed)
        return;
    setStatus(row, Status::Loading);
    enqueue(entries[row].key);
}

void Home::enqueue(const QString &key) {
    if (queue.contains(key))
        return;
    for (const auto &pending : std::as_const(loads))
        if (pending == key)
            return;
    queue.append(key);
    schedulePump();
}

void Home::schedulePump() {
    if (pumpScheduled || queue.isEmpty())
        return;
    pumpScheduled = true;
    QMetaObject::invokeMethod(this, &Home::pump, Qt::QueuedConnection);
}

void Home::pump() {
    pumpScheduled = false;
    while (loads.size() < concurrentLoads && !queue.isEmpty()) {
        const auto key = queue.takeFirst();
        const int row = find(key);
        if (row < 0 || entries[row].producer < 0)
            continue;
        const int ticket = playback.ticket();
        loads.insert(ticket, key);
        producers[entries[row].producer]->load(ticket, entries[row].shelf.id);
    }
}

void Home::loaded(int ticket, const QVariantList &rows) {
    const auto key = loads.take(ticket);
    if (key.isEmpty())
        return;
    schedulePump();
    if (const int row = find(key); row >= 0)
        updateItems(row, usable(rows));
    review();
}

void Home::updateItems(int row, const QVariantList &items) {
    entries[row].items->replace(items);
    const auto kind = sharedKind(items);
    if (kind != entries[row].kind) {
        entries[row].kind = kind;
        emit dataChanged(index(row), index(row), {KindRole});
    }
    setStatus(row, items.isEmpty() ? Status::Empty : Status::Ready);
}

void Home::loadFailed(int ticket) {
    const auto key = loads.take(ticket);
    if (key.isEmpty())
        return;
    schedulePump();
    const int row = find(key);
    // A shelf that already shows items keeps them, and the page says that it is incomplete.
    if (row >= 0 && entries[row].items->count() > 0)
        setListing(listing, true);
    else if (row >= 0)
        setStatus(row, Status::Failed);
    review();
}

int Home::find(const QString &key) const {
    for (int row = 0; row < count(); ++row)
        if (entries[row].key == key)
            return row;
    return -1;
}

void Home::setStatus(int row, Status status) {
    if (entries[row].status == status)
        return;
    entries[row].status = status;
    emit dataChanged(index(row), index(row), {StatusRole});
    review();
}

void Home::setListing(bool active, bool failed) {
    const bool changed = listing != active || partial != failed;
    listing = active;
    partial = failed;
    review(changed);
}

// Also tells what else changed in the status of the page, so that it changes once.
void Home::review(bool changed) {
    const auto any = [this](Status status) {
        return std::ranges::any_of(entries,
                                   [=](const auto &entry) { return entry.status == status; });
    };
    const bool idle = any(Status::Idle);
    const bool failing = any(Status::Failed) || (partial && !idle);
    // Others can still answer after the one that failed.
    const bool waiting =
        listing || any(Status::Loading) || (failing && !(loads.isEmpty() && queue.isEmpty()));
    QString next = "empty";
    if (any(Status::Ready))
        next = "ready";
    else if (waiting)
        next = result == "failed" || result == "retrying" ? "retrying" : "loading";
    else if (failing)
        next = "failed";
    // The view asks for the shelves that nobody requested yet once it shows them.
    else if (idle)
        next = "loading";
    if (next == result && !changed)
        return;
    result = next;
    emit statusChanged();
}

QVariantMap Home::first(const QString &kind) const {
    for (const auto &entry : entries) {
        for (int i = 0; i < entry.items->count(); ++i) {
            const auto item = entry.items->data(entry.items->index(i), Qt::UserRole).toMap();
            if (item.value("kind") == kind && item.value("playable") != false)
                return item;
        }
    }
    return {};
}

void Home::clear() {
    for (auto *producer : std::as_const(producers))
        producer->cancel();
    listings.clear();
    loads.clear();
    queue.clear();
    previewing = false;
    if (!entries.isEmpty()) {
        beginResetModel();
        for (auto &entry : entries)
            if (entry.items)
                entry.items->deleteLater();
        entries.clear();
        endResetModel();
        emit countChanged();
    }
    setListing(false, false);
}

void Home::preview(const QVariantList &shelves) {
    // A demo playlist edit can immediately navigate away. Keep the existing
    // shelf models alive while Qt finishes creating their offscreen delegates.
    bool reuse = previewing && shelves.size() == count();
    for (int i = 0; reuse && i < count(); ++i)
        reuse = entries[i].shelf.id == shelves[i].toMap().value("id").toString();
    if (!reuse) {
        clear();
        previewing = true;
        if (shelves.isEmpty())
            return;
        beginResetModel();
    }
    int row = 0;
    for (const auto &value : shelves) {
        const auto map = value.toMap();
        Shelf shelf{map.value("id").toString(),
                    map.value("title").toString(),
                    map.value("subtitle").toString(),
                    map.value("origin").toString(),
                    layoutFrom(map.value("layout").toString()),
                    sectionFrom(map.value("more").toString())};
        const auto rows = usable(map.value("items").toList());
        if (reuse) {
            if (entries[row].shelf != shelf) {
                entries[row].shelf = shelf;
                emit dataChanged(index(row), index(row));
            }
            updateItems(row, rows);
        } else {
            auto *items = newCatalog();
            items->replace(rows);
            entries.append({"preview/" + shelf.id, -1, shelf,
                            items->count() ? Status::Ready : Status::Empty, items,
                            sharedKind(rows)});
        }
        ++row;
    }
    if (!reuse) {
        endResetModel();
        emit countChanged();
        review();
    }
}
