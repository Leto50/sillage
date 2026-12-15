#pragma once
#include <QAbstractListModel>
#include <QVariant>

// Reconcile snapshots without invalidating surviving indexes or their delegates.
class Catalog final : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    Q_PROPERTY(QVariantMap first READ first NOTIFY firstChanged)
  public:
    int count() const { return items.size(); }
    QVariantMap first() const { return items.value(0).toMap(); }
    int rowCount(const QModelIndex &parent = {}) const override {
        return parent.isValid() ? 0 : count();
    }
    QHash<int, QByteArray> roleNames() const override { return {{Qt::UserRole, "modelData"}}; }
    QVariant data(const QModelIndex &index, int role) const override {
        if (role != Qt::UserRole || !index.isValid())
            return {};
        return items.value(index.row());
    }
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
        // Keep repeated tracks in occurrence order when no queue entry ID is available.
        QHash<QString, int> remaining;
        for (const auto &row : rows)
            ++remaining[identity(row)];
        QStringList keys;
        for (const auto &row : std::as_const(items))
            keys.append(identity(row));
        for (int i = 0; i < count();) {
            if (remaining[keys[i]]-- > 0) {
                ++i;
                continue;
            }
            int end = i + 1;
            while (end < count() && remaining.value(keys[end]) <= 0)
                ++end;
            beginRemoveRows({}, i, end - 1);
            items.remove(i, end - i);
            keys.remove(i, end - i);
            endRemoveRows();
        }
        for (int i = 0; i < rows.size(); ++i) {
            const auto key = identity(rows[i]);
            const auto from = keys.indexOf(key, i);
            if (from < 0) {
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
    }
  signals:
    void countChanged();
    void firstChanged();

  private:
    static QString identity(const QVariant &item) {
        const auto row = item.toMap();
        return row.value("id", row.value("key")).toString();
    }
    QVariantList items;
};
