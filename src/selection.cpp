#include "selection.h"
#include <algorithm>
#include <utility>

namespace {
// What tells a song of the list from the others, or nothing for what is not a song.
QString nameOf(const QVariantMap &song) {
    const auto key = song.value("key").toString();
    if (key.isEmpty() || song.value("kind") != "track")
        return {};
    const auto entry = song.value("entry").toString();
    if (!entry.isEmpty())
        return key + '\n' + entry;
    const int number = song.value("number").toInt();
    return number > 0 ? key + '\n' + QString::number(number) : key;
}
} // namespace

Selection::Selection(Catalog &list) : list(list) {
    connect(&list, &Catalog::rearranged, this, &Selection::follow);
}

bool Selection::has(const QVariantMap &song) const {
    const auto name = nameOf(song);
    return !name.isEmpty() && marks.contains(name) != whole;
}

void Selection::toggle(const QVariantMap &song) {
    const auto name = nameOf(song);
    if (name.isEmpty())
        return;
    if (!marks.remove(name))
        marks.insert(name);
    kept = marks;
    anchor = name;
    touch();
}

void Selection::extend(const QVariantMap &song) {
    const int to = rowOf(nameOf(song));
    if (to < 0)
        return;
    int from = rowOf(anchor);
    // Nothing to start from: the range starts here.
    if (from < 0) {
        kept = marks;
        anchor = nameOf(song);
        from = to;
    }
    marks = kept;
    for (int row = std::min(from, to); row <= std::max(from, to); ++row) {
        const auto name = nameOf(list.at(row));
        if (whole)
            marks.remove(name);
        else if (!name.isEmpty())
            marks.insert(name);
    }
    touch();
}

void Selection::start(const QVariantMap &song) {
    clear();
    anchor = nameOf(song);
}

void Selection::all(bool more) {
    marks.clear();
    whole = more;
    for (int row = 0; row < list.count() && !whole; ++row)
        if (const auto name = nameOf(list.at(row)); !name.isEmpty())
            marks.insert(name);
    kept = marks;
    touch();
}

void Selection::clear() {
    anchor.clear();
    kept.clear();
    const bool some = !marks.isEmpty();
    marks.clear();
    if (std::exchange(whole, false) || some)
        touch();
}

QStringList Selection::leftOut() const {
    return whole ? QStringList(marks.cbegin(), marks.cend()) : QStringList();
}

void Selection::leaveOut(const QStringList &songs) {
    const QSet<QString> out(songs.cbegin(), songs.cend());
    if (!whole || marks == out)
        return;
    marks = out;
    touch();
}

QVariantList Selection::songs(int most) const {
    QVariantList found;
    for (int row = 0; row < list.count() && found.size() != most; ++row)
        if (const auto song = list.at(row); has(song))
            found << song;
    return found;
}

QStringList Selection::keys(bool playable) const {
    QStringList found;
    for (int row = 0; row < list.count(); ++row)
        if (const auto song = list.at(row); has(song) && (!playable || Catalog::plays(song)))
            found << song.value("key").toString();
    return found;
}

int Selection::duration() const {
    int total = 0;
    for (int row = 0; row < list.count(); ++row) {
        const auto song = list.at(row);
        if (!has(song))
            continue;
        const int time = song.value("duration").toInt();
        if (time <= 0)
            return 0;
        total += time;
    }
    return total;
}

// The list shows other rows, or the same ones in another order.
void Selection::follow() {
    if (whole ? list.count() > 0 : marks.isEmpty())
        return;
    if (list.count() == 0) {
        clear();
        return;
    }
    QSet<QString> here;
    for (int row = 0; row < list.count(); ++row)
        here.insert(nameOf(list.at(row)));
    const auto before = marks.size();
    marks.intersect(here);
    kept.intersect(here);
    if (marks.size() != before)
        touch();
}

void Selection::touch() {
    ++serial;
    emit changed();
}

int Selection::rowOf(const QString &name) const {
    for (int row = 0; row < list.count() && !name.isEmpty(); ++row)
        if (nameOf(list.at(row)) == name)
            return row;
    return -1;
}
