#pragma once
#include "shell.h"

// A window with songs to pick and playlists in the left column. Songs can join two of them, a third
// one is read-only, and the source has not described the last one.
struct Picking : Shell {
    static constexpr auto Ctrl = Qt::ControlModifier, Shift = Qt::ShiftModifier;
    static Media list(const QString &key, const QString &title) {
        return {key, title, "Owner", "", "playlist"};
    }
    static QList<Media> songs(int count = 8, int first = 0) {
        const QStringList titles{"Amber", "Birch", "Cedar", "Dune",
                                 "Ember", "Fjord", "Grove", "Haze"};
        QList<Media> rows;
        for (int at = first; at < first + count; ++at) {
            Media song{name(at), titles[at % 8], "Artist", "", "track", 60};
            song.artists = {{"artist", "Artist", "artist"}};
            rows << song;
        }
        return rows;
    }
    static QString name(int at) { return "song-" + QString::number(at); }
    static QStringList names(const QList<int> &places) {
        QStringList all;
        for (const int place : places)
            all << name(place);
        return all;
    }

    QQuickItem *page() {
        return window->findChild<QObject *>("pageContent")->property("item").value<QQuickItem *>();
    }
    QQuickItem *row(int index) {
        QQuickItem *row = nullptr;
        QMetaObject::invokeMethod(page(), "itemAtIndex", Q_RETURN_ARG(QQuickItem *, row),
                                  Q_ARG(int, index));
        return row;
    }
    // The places of the songs that look picked.
    QList<int> picked() {
        QList<int> places;
        for (int at = 0; at < ui->catalog.count(); ++at)
            if (row(at) && row(at)->property("picked").toBool())
                places << at;
        return places;
    }
    // The list has its new rows at the next frame. Until then, this place holds the previous one.
    QPoint spot(int at, double across = 0.5) {
        drawn(window);
        const auto place = settled(row(at));
        return QPointF(place.left() + place.width() * across, place.center().y()).toPoint();
    }
    void pick(int at, Qt::KeyboardModifiers with = Ctrl) {
        QTest::mouseClick(window, Qt::LeftButton, with, spot(at));
        QCoreApplication::processEvents();
    }
    void all() { key(Qt::Key_A, Ctrl); }
    void type(const char *words) {
        for (; *words; ++words)
            QTest::keyClick(window, *words);
        QCoreApplication::processEvents();
    }
    bool opened(const char *popup) {
        return window->findChild<QObject *>(popup)->property("opened").toBool();
    }
    bool closed(const char *popup) {
        return !window->findChild<QObject *>(popup)->property("visible").toBool();
    }
    QString text(const char *what) {
        return item(what) ? item(what)->property("text").toString() : "";
    }
    void openMenu(int at, const char *menu = "selectionMenu") {
        clickAt(spot(at), Qt::RightButton);
        QTRY_VERIFY(opened(menu));
    }
    // Opens the menu of this song, which is picked, and takes a line of it.
    void choose(int at, const char *line) {
        openMenu(at);
        click(item(line));
        QTRY_VERIFY(closed("selectionMenu"));
    }
    void answer(Section section, const QList<Media> &rows, bool more = false) {
        const int ticket = source->tickets.value(section);
        source->history.remove(section);
        emit source->results(ticket, rows, more);
        QCoreApplication::processEvents();
    }
    // The playlists of the left column. Songs can join two of them.
    void openWindow(const QSize &size = {1440, 900}, int more = 0) {
        open(size);
        source->queues = true;
        source->rights["mine"] = {true, true, true};
        source->rights["shared"] = {true, false, false};
        source->rights["fixed"] = {};
        QList<Media> lists{list("mine", "Mine"), list("shared", "Shared"), list("fixed", "Fixed"),
                           list("dim", "Unknown")};
        for (int at = 0; at < more; ++at) {
            const auto key = "more-" + QString::number(at);
            source->rights[key] = {true, true, true};
            lists << list(key, "More " + QString::number(at));
        }
        QTRY_VERIFY(source->history.contains(Section::Playlists));
        answer(Section::Playlists, lists);
        QTRY_VERIFY(line("mine"));
        // The home page asks for songs of its own, which must not pass for those of the library.
        QTRY_VERIFY(source->history.contains(Section::Tracks));
        source->history.remove(Section::Tracks);
    }
    // The same as the rows of a playlist.
    static QList<Media> placed(QList<Media> rows, const QString &key) {
        for (int at = 0; at < rows.size(); ++at) {
            rows[at].playlist = key;
            rows[at].entry = QString::number(at + 1);
            rows[at].number = at + 1;
        }
        return rows;
    }
    void openPlaylist(const QList<Media> &rows, const QString &key = "mine") {
        visit("detail", list(key, key).view());
        QTRY_VERIFY(source->history.contains(Section::Detail));
        answer(Section::Detail, placed(rows, key));
        QTRY_VERIFY(row(0));
    }
    void openLibrary(const QList<Media> &rows, bool more = false) {
        visit("tracks");
        QTRY_VERIFY(source->history.contains(Section::Tracks));
        answer(Section::Tracks, rows, more);
        QTRY_VERIFY(row(0));
    }
    bool waits(Section section = Section::Tracks) { return source->history.contains(section); }
    // Nothing played, and nothing else changed at the source.
    bool untouched() {
        return source->plays == 0 && source->actions.isEmpty() && source->edits.isEmpty() &&
               source->queuings.isEmpty();
    }

    // The line of a playlist in the left column.
    QQuickItem *line(const QString &key) {
        auto *column = item("sidebarPlaylistList");
        for (int at = 0; column && at < column->property("count").toInt(); ++at) {
            QQuickItem *found = nullptr;
            QMetaObject::invokeMethod(column, "itemAtIndex", Q_RETURN_ARG(QQuickItem *, found),
                                      Q_ARG(int, at));
            if (found && found->property("modelData").toMap()["key"] == key)
                return found;
        }
        return nullptr;
    }
    // The songs of a playlist of the demo, which keeps its own.
    QStringList demoRows(const QString &key) {
        QVariant rows;
        QMetaObject::invokeMethod(
            nav->property("playlists").value<QObject *>(), "tracks", Q_RETURN_ARG(QVariant, rows),
            Q_ARG(QVariant, QVariantMap({{"key", key}, {"kind", "playlist"}})));
        if (rows.canConvert<QJSValue>())
            rows = rows.value<QJSValue>().toVariant();
        QStringList keys;
        for (const auto &row : rows.toList())
            keys << row.toMap()["key"].toString();
        return keys;
    }
};
