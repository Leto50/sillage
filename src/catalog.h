#pragma once
#include "provider.h"
#include <QAbstractListModel>
#include <QVariant>

// The rows of a list. Snapshots of it reconcile without invalidating surviving indexes or their
// delegates. It can show itself in another order, or only the rows that a search finds. The whole
// list then stays behind them, as its source gave it.
class Catalog final : public QAbstractListModel {
    Q_OBJECT
    // The rows that are shown, and those of the whole list.
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    Q_PROPERTY(int total READ total NOTIFY totalChanged)
    // Only what a search found is shown.
    Q_PROPERTY(bool narrowed READ narrowed NOTIFY narrowedChanged)
    Q_PROPERTY(QVariantMap first READ first NOTIFY firstChanged)
    // Playing time of the whole list, in seconds. Zero when a row does not tell its own.
    Q_PROPERTY(int duration READ duration NOTIFY durationChanged)
    // The artist of all rows that name one, or nothing when they differ.
    Q_PROPERTY(QString artist READ artist NOTIFY artistChanged)
  public:
    int count() const { return int(items.size()); }
    int total() const { return int(whole.size()); }
    bool narrowed() const { return given || !words.isEmpty(); }
    QVariantMap first() const { return whole.value(0).toMap(); }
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
    // The first row that shows a song under one of these keys, or -1. When it comes several times,
    // the one that has this number in the playlist, if any.
    Q_INVOKABLE int locate(const QStringList &keys, int number) const;
    // The song is somewhere in the list, shown or not.
    Q_INVOKABLE bool holds(const QStringList &keys) const;
    // An empty list has no order and no search either.
    Q_INVOKABLE void clear();
    Q_INVOKABLE void append(const QVariantList &page);
    Q_INVOKABLE void replace(const QVariantList &rows);
    // The same list in another order. Each row stays in place and shows another item, so that a
    // long list changes at once and does not move under the pointer.
    Q_INVOKABLE void reorder(const QVariantList &rows);
    // Shows the list in this order, and only the rows that hold every word of the query.
    Q_INVOKABLE void arrange(Provider::Order order, bool reversed, const QString &query);
    // The source sorted the same list by itself. Its order takes the place of the one that the list
    // is in, unless it is not about the same rows.
    Q_INVOKABLE bool adopt(const QVariantList &rows);
    // The list is in an order that its source found.
    Q_INVOKABLE bool adopted() const { return sourced; }
    // Shows what the source of the list found in it, until the list is arranged again.
    Q_INVOKABLE void find(const QVariantList &rows);
    Q_INVOKABLE void findMore(const QVariantList &page);
    // The songs that play from this one on, at most this many: those that are shown, then the ones
    // after the last of them. The song may have left the row where the user saw it.
    Q_INVOKABLE QVariantList following(const QVariantMap &song, int row, int most) const;
    // The same for a list that its source plays by itself: the `songs` that play one by one, then
    // the one that the source has to `start` the list from. There may be none of either.
    Q_INVOKABLE QVariantMap course(const QVariantMap &song, int row, int most) const;
    // It is a song, and nothing says that it cannot play.
    static bool plays(const QVariantMap &song);
  signals:
    // The rows that are shown are not the same ones any more, or not in the same order.
    void rearranged();
    void countChanged();
    void totalChanged();
    void narrowedChanged();
    void firstChanged();
    void durationChanged();
    void artistChanged();

  private:
    // The whole list, in the order in use.
    const QVariantList &inOrder() const {
        return sorting.order == Provider::Order::AsListed ? whole : ordered;
    }
    void sort();
    QVariantList search();
    void settle(const QVariantList &rows, bool inPlace);
    // Two ways from the rows that are shown to these ones: the rows move with their items, or stay
    // and change them.
    void reconcile(const QVariantList &rows);
    void refill(const QVariantList &rows);
    void add(const QVariantList &page);
    void measure();
    int rowOf(const QVariantMap &song, int row) const;

    QVariantList items, whole, ordered;
    Provider::Sorting sorting{};
    QStringList words;
    // What the words are looked for in, and the places in the list of the rows that hold them.
    QStringList texts;
    QList<qsizetype> places;
    // The rows that are shown come from the source, which searched the list.
    bool given = false;
    bool sourced = false;
    int seconds = 0;
    QString shared;
};
