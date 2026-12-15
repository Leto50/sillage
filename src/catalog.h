#pragma once
#include <QAbstractListModel>

// Keep persistent delegates and scroll position when the next library page arrives.
class Catalog final : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY countChanged)
  public:
    int count() const { return items.size(); }
    int rowCount(const QModelIndex &parent = {}) const override {
        return parent.isValid() ? 0 : count();
    }
    QHash<int, QByteArray> roleNames() const override { return {{Qt::UserRole, "modelData"}}; }
    QVariant data(const QModelIndex &index, int role) const override {
        if (role != Qt::UserRole || !index.isValid())
            return {};
        return items.value(index.row());
    }
    Q_INVOKABLE void clear() {
        beginResetModel();
        items.clear();
        endResetModel();
        emit countChanged();
    }
    Q_INVOKABLE void append(const QVariantList &page) {
        if (page.isEmpty())
            return;
        beginInsertRows({}, count(), count() + page.size() - 1);
        items.append(page);
        endInsertRows();
        emit countChanged();
    }
  signals:
    void countChanged();

  private:
    QVariantList items;
};
