#include "catalog.h"
#include "arrangement.h"
#include <algorithm>
#include <utility>

namespace {
QString identity(const QVariant &item) {
    const auto row = item.toMap();
    return row.value("id", row.value("key")).toString();
}
QString keyOf(const QVariant &item) {
    return item.toMap().value("key").toString();
}
QString entryOf(const QVariant &item) {
    return item.toMap().value("entry").toString();
}
} // namespace

bool Catalog::plays(const QVariantMap &song) {
    const auto playable = song.value("playable");
    return song.value("kind") == "track" && !song.value("key").toString().isEmpty() &&
           !(playable.typeId() == QMetaType::Bool && !playable.toBool());
}

int Catalog::locate(const QStringList &keys, int number) const {
    int first = -1;
    for (int row = 0; row < count(); ++row) {
        const auto item = at(row);
        if (!keys.contains(item.value("key").toString()))
            continue;
        if (number <= 0 || item.value("number").toInt() == number)
            return row;
        if (first < 0)
            first = row;
    }
    return first;
}

bool Catalog::holds(const QStringList &keys) const {
    const auto named = [&](const QVariant &item) { return keys.contains(keyOf(item)); };
    return std::ranges::any_of(items, named) || std::ranges::any_of(whole, named);
}

void Catalog::clear() {
    const bool before = narrowed();
    given = false;
    words.clear();
    sorting = {};
    settle({}, true);
    if (before)
        emit narrowedChanged();
}

void Catalog::append(const QVariantList &page) {
    if (page.isEmpty())
        return;
    if (sorting.order != Order::AsListed || !words.isEmpty()) {
        settle(whole + page, false);
        return;
    }
    const bool empty = whole.isEmpty();
    whole.append(page);
    if (!given)
        add(page);
    emit totalChanged();
    if (empty)
        emit firstChanged();
    measure();
}

void Catalog::replace(const QVariantList &rows) {
    if (rows == whole)
        return;
    if (whole.isEmpty())
        append(rows);
    else
        settle(rows, false);
}

void Catalog::reorder(const QVariantList &rows) {
    settle(rows, true);
}

void Catalog::arrange(Provider::Order order, bool reversed, const QString &query) {
    const bool before = narrowed();
    const Sorting wanted{order, reversed};
    given = false;
    words = Arrangement::words(query);
    if (std::exchange(sorting, wanted) != wanted)
        sort();
    refill(search());
    if (before != narrowed())
        emit narrowedChanged();
}

bool Catalog::adopt(const QVariantList &rows) {
    if (sorting.order == Order::AsListed || rows.size() != whole.size())
        return false;
    // A song that comes several times has as many places. The source may tell which one is which.
    QHash<QString, QList<qsizetype>> held;
    for (qsizetype place = 0; place < whole.size(); ++place)
        held[keyOf(whole[place])] << place;
    QVariantList sorted;
    sorted.reserve(rows.size());
    for (const auto &row : rows) {
        auto &copies = held[keyOf(row)];
        const auto entry = entryOf(row);
        const auto copy =
            entry.isEmpty()
                ? copies.cbegin()
                : std::ranges::find(std::as_const(copies), entry,
                                    [this](qsizetype place) { return entryOf(whole[place]); });
        if (copy == copies.cend())
            return false;
        sorted << whole[*copy];
        copies.erase(copy);
    }
    ordered = sorted;
    sourced = true;
    texts.clear();
    if (!given)
        refill(search());
    return true;
}

void Catalog::find(const QVariantList &rows) {
    const bool before = narrowed();
    given = true;
    words.clear();
    texts.clear();
    places.clear();
    refill(rows);
    if (!before)
        emit narrowedChanged();
}

void Catalog::findMore(const QVariantList &page) {
    if (given && !page.isEmpty())
        add(page);
}

QVariantList Catalog::following(const QVariantMap &song, int row, int most) const {
    const int start = rowOf(song, row);
    if (start < 0)
        return {song};
    QVariantList songs;
    const auto take = [&](const QVariantList &rows, qsizetype from) {
        for (auto i = from; i < rows.size() && songs.size() < most; ++i)
            if (plays(rows[i].toMap()))
                songs << rows[i];
    };
    take(items, start);
    if (!places.isEmpty())
        take(inOrder(), places.last() + 1);
    return songs;
}

QVariantMap Catalog::course(const QVariantMap &song, int row, int most) const {
    const auto &rows = inOrder();
    const auto next = [&](qsizetype place) {
        do
            ++place;
        while (place < rows.size() && !plays(rows[place].toMap()));
        return place;
    };
    QList<qsizetype> route;
    const int first = given ? -1 : rowOf(song, row);
    for (int i = first; i >= 0 && i < count(); ++i)
        if (const auto place = places.isEmpty() ? i : places[i]; plays(rows[place].toMap()))
            route << place;
    if (route.isEmpty())
        return {{"songs", QVariantList{song}}, {"start", QString()}};
    // The list goes on by itself from the last of these songs, or from the ones just before it.
    auto last = route.size() - 1;
    while (last > 0 && next(route[last - 1]) == route[last])
        --last;
    QVariantList songs;
    for (const auto place : route.first(last))
        songs << rows[place];
    // The source would start from the first copy of a song that comes several times.
    auto start = route[last];
    QSet<QString> earlier;
    for (qsizetype place = 0; place < start; ++place)
        earlier << keyOf(rows[place]);
    for (; start < rows.size() && earlier.contains(keyOf(rows[start])); start = next(start))
        songs << rows[start];
    if (songs.size() > most)
        return {{"songs", songs.first(most)}, {"start", QString()}};
    return {{"songs", songs}, {"start", start < rows.size() ? keyOf(rows[start]) : QString()}};
}

int Catalog::rowOf(const QVariantMap &song, int row) const {
    const auto key = song.value("key").toString();
    if (keyOf(items.value(row)) == key)
        return row;
    const auto at = std::ranges::find(items, key, keyOf);
    return at == items.cend() ? -1 : int(at - items.cbegin());
}

void Catalog::sort() {
    texts.clear();
    ordered.clear();
    sourced = false;
    if (sorting.order == Order::AsListed)
        return;
    QList<Arrangement::Line> lines;
    lines.reserve(whole.size());
    for (const auto &row : std::as_const(whole))
        lines << Arrangement::line(row);
    ordered.reserve(whole.size());
    for (const auto place : Arrangement::sorted(lines, sorting))
        ordered << whole[place];
}

// The rows that hold the words, or all of them without any.
QVariantList Catalog::search() {
    const auto &rows = inOrder();
    places.clear();
    if (words.isEmpty()) {
        texts.clear();
        return rows;
    }
    if (texts.isEmpty())
        for (const auto &row : rows)
            texts << Arrangement::text(Arrangement::line(row));
    QVariantList holding;
    for (qsizetype place = 0; place < rows.size(); ++place) {
        if (!Arrangement::holds(texts[place], words))
            continue;
        places << place;
        holding << rows[place];
    }
    return holding;
}

void Catalog::settle(const QVariantList &rows, bool inPlace) {
    const auto previousFirst = first();
    const auto previousTotal = total();
    whole = rows;
    sort();
    const auto next = search();
    if (!given)
        inPlace || items.isEmpty() ? refill(next) : reconcile(next);
    if (previousTotal != total())
        emit totalChanged();
    if (previousFirst != first())
        emit firstChanged();
    measure();
}

void Catalog::add(const QVariantList &page) {
    beginInsertRows({}, count(), count() + int(page.size()) - 1);
    items.append(page);
    endInsertRows();
    emit countChanged();
    emit rearranged();
}

void Catalog::refill(const QVariantList &rows) {
    const auto previousCount = count();
    const auto common = std::min(items.size(), rows.size());
    qsizetype start = 0;
    while (start < common && items[start] == rows[start])
        ++start;
    if (items.size() > common) {
        beginRemoveRows({}, int(common), count() - 1);
        items.resize(common);
        endRemoveRows();
    }
    if (start < common) {
        std::copy(rows.cbegin() + start, rows.cbegin() + common, items.begin() + start);
        emit dataChanged(index(int(start)), index(int(common) - 1), {Qt::UserRole});
    }
    if (rows.size() > common) {
        beginInsertRows({}, int(common), int(rows.size()) - 1);
        items = rows;
        endInsertRows();
    }
    if (previousCount != count())
        emit countChanged();
    emit rearranged();
}

void Catalog::reconcile(const QVariantList &rows) {
    const int previousCount = count();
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
    emit rearranged();
}

void Catalog::measure() {
    int total = 0;
    QString artist;
    bool timed = true, alike = true;
    for (const auto &item : std::as_const(whole)) {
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
