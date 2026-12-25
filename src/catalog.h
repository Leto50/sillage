#pragma once
#include <QAbstractListModel>
#include <QVariant>
#include <algorithm>
#include <utility>

// Reconcile snapshots without invalidating surviving indexes or their delegates.
class Catalog final : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    Q_PROPERTY(QVariantMap first READ first NOTIFY firstChanged)
    // Playing time of all rows, in seconds. Zero when one of them does not tell its own.
    Q_PROPERTY(int duration READ duration NOTIFY durationChanged)
    // The artist of all rows that name one, or nothing when they differ.
    Q_PROPERTY(QString artist READ artist NOTIFY artistChanged)
  public:
    int count() const { return items.size(); }
    QVariantMap first() const { return items.value(0).toMap(); }
    int duration() const { return seconds; }
    QString artist() const { return shared; }
    int rowCount(const QModelIndex &parent = {}) const override {
        return parent.isValid() ? 0 : count();
    }
    QHash<int, QByteArray> roleNames() const override { return {{Qt::UserRole, "modelData"}}; }
    QVariant data(const QModelIndex &index, int role) const override {
        if (role != Qt::UserRole || !index.isValid())
            return {};
        return items.value(index.row());
    }
    Q_INVOKABLE QVariantMap at(int row) const { return items.value(row).toMap(); }
    Q_INVOKABLE void clear() { replace({}); }
    Q_INVOKABLE void append(const QVariantList &page) {
        if (page.isEmpty())
            return;
        const bool empty = items.isEmpty();
        beginInsertRows({}, count(), count() + page.size() - 1);
        items.append(page);
        endInsertRows();
        emit countChanged();
        if (empty)
            emit firstChanged();
        measure();
    }
    Q_INVOKABLE void replace(const QVariantList &rows) {
        if (rows == items)
            return;
        if (items.isEmpty()) {
            append(rows);
            return;
        }
        const int previousCount = count();
        const auto previousFirst = first();
        QStringList keys, wanted;
        for (const auto &row : std::as_const(items))
            keys.append(identity(row));
        for (const auto &row : rows)
            wanted.append(identity(row));
        // Rows before and after a change stay in place. Without this, removing one copy of a
        // repeated track would take out its last copy and shift every copy in between.
        const auto shortest = std::min(keys.size(), wanted.size());
        qsizetype head = 0, tail = 0;
        while (head < shortest && keys[head] == wanted[head])
            ++head;
        while (tail < shortest - head &&
               keys[keys.size() - 1 - tail] == wanted[wanted.size() - 1 - tail])
            ++tail;
        // Keep repeated tracks in occurrence order when no queue entry ID is available.
        QHash<QString, int> remaining;
        for (auto i = head; i < wanted.size() - tail; ++i)
            ++remaining[wanted[i]];
        for (int i = int(head); i < count() - tail;) {
            if (remaining[keys[i]]-- > 0) {
                ++i;
                continue;
            }
            int end = i + 1;
            while (end < count() - tail && remaining.value(keys[end]) <= 0)
                ++end;
            beginRemoveRows({}, i, end - 1);
            items.remove(i, end - i);
            keys.remove(i, end - i);
            endRemoveRows();
        }
        for (int i = 0; i < rows.size(); ++i) {
            const auto key = wanted[i];
            // Past the changed part, every row is already at its place.
            const bool settled = i < head || i >= rows.size() - tail;
            const auto from = settled ? i : keys.indexOf(key, i);
            if (from < 0 || (!settled && from >= count() - tail)) {
                beginInsertRows({}, i, i);
                items.insert(i, rows[i]);
                keys.insert(i, key);
                endInsertRows();
                continue;
            }
            if (from != i) {
                beginMoveRows({}, from, from, {}, i);
                items.move(from, i);
                keys.move(from, i);
                endMoveRows();
            }
            if (items[i] != rows[i]) {
                items[i] = rows[i];
                emit dataChanged(index(i), index(i), {Qt::UserRole});
            }
        }
        if (previousCount != count())
            emit countChanged();
        if (previousFirst != first())
            emit firstChanged();
        measure();
    }
  signals:
    void countChanged();
    void firstChanged();
    void durationChanged();
    void artistChanged();

  private:
    void measure() {
        int total = 0;
        QString artist;
        bool timed = true, alike = true;
        for (const auto &item : std::as_const(items)) {
            const auto row = item.toMap();
            const int time = row.value("duration").toInt();
            timed &= time > 0;
            total += time;
            const auto name = row.value("artist").toString().trimmed();
            if (artist.isEmpty())
                artist = name;
            alike &= name.isEmpty() || name.compare(artist, Qt::CaseInsensitive) == 0;
        }
        if (!timed)
            total = 0;
        if (!alike)
            artist.clear();
        if (std::exchange(seconds, total) != total)
            emit durationChanged();
        if (std::exchange(shared, artist) != artist)
            emit artistChanged();
    }
    static QString identity(const QVariant &item) {
        const auto row = item.toMap();
        return row.value("id", row.value("key")).toString();
    }
    QVariantList items;
    int seconds = 0;
    QString shared;
};
