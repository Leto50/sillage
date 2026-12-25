#pragma once
#include "shell.h"

// A song in the player, and the page that shows it among others.
struct SongPage : Shell {
    Timeline now;
    static Media mix() { return {"mix", "Mix", "Owner", "", "playlist"}; }
    static Media record() { return {"record", "Record", "Artist", "", "album"}; }
    static Media person() { return {"person", "Person", "", "", "artist"}; }
    static QList<Media> songs(int count = 400) {
        QList<Media> rows;
        for (int at = 0; at < count; ++at) {
            Media song{"song-" + QString::number(at),
                       "Song " + QString::number(at),
                       "Artist",
                       "",
                       "track",
                       60};
            song.album = {"record", "Record", "album"};
            rows << song;
        }
        return rows;
    }
    // The same as the rows of the playlist.
    static QList<Media> placed(QList<Media> rows) {
        for (int at = 0; at < rows.size(); ++at) {
            rows[at].playlist = "mix";
            rows[at].entry = QString::number(at + 1);
            rows[at].number = at + 1;
        }
        return rows;
    }
    void play(const Media &song, const Media &origin = {}) {
        now.state = Transport::Playing;
        now.current = song;
        now.origin = origin;
        report();
    }
    void report() {
        emit source->timeline(now);
        QCoreApplication::processEvents();
    }
    void fullscreen(bool on) {
        key(on ? Qt::Key_F11 : Qt::Key_Escape);
        QTRY_COMPARE(!!item("immersivePlayer"), on);
    }

    QQuickItem *page() {
        return window->findChild<QObject *>("pageContent")->property("item").value<QQuickItem *>();
    }
    QString subject(const char *what) { return nav->property("detail").toMap()[what].toString(); }
    QString pageName() { return nav->property("page").toString(); }
    int visited() { return int(nav->property("history").toList().size()); }
    QQuickItem *row(int index) {
        QQuickItem *row = nullptr;
        QMetaObject::invokeMethod(page(), "itemAtIndex", Q_RETURN_ARG(QQuickItem *, row),
                                  Q_ARG(int, index));
        return row;
    }
    // The place of a row between the toolbar and the player, from their middle.
    double offMiddle(int index) {
        const double free =
            (area(item("pageToolbar")).bottom() + area(item("playerDock")).top()) / 2;
        return row(index) ? settled(row(index)).center().y() - free : 1e6;
    }
    double top() {
        return page()->property("contentY").toDouble() - page()->property("originY").toDouble();
    }
    void scroll(double offset) {
        page()->setProperty("contentY", page()->property("originY").toDouble() + offset);
        drawn(window);
    }
    void answer(const QList<Media> &rows) {
        QTRY_VERIFY(source->history.contains(Section::Detail));
        source->answer(Section::Detail, rows);
        QCoreApplication::processEvents();
    }
    void openMix(const QList<Media> &rows) {
        visit("detail", mix().view());
        answer(rows);
        QTRY_VERIFY(row(0));
    }
    // Qt reports a page that goes away before all of it is there, and its parts start to come with
    // the next frame.
    void toTheSong() {
        QTRY_VERIFY(page());
        drawn(window);
        QTRY_COMPARE(engine->incubationController()->incubatingObjectCount(), 0);
        key(Qt::Key_J, Qt::ControlModifier);
    }
    void find(const QString &text) {
        key(Qt::Key_F, Qt::ControlModifier);
        QTRY_VERIFY(item("listSearchField") && item("listSearchField")->hasActiveFocus());
        for (const QChar letter : text)
            QTest::keyClick(window, letter.toLatin1());
        QCoreApplication::processEvents();
    }
    // The lines of the menu of the player that lead somewhere, and their keys.
    QStringList ways() {
        click(
            item("mediaOverflow", item("playerDock") ? item("playerDock") : item("immersiveCard")));
        QStringList lines;
        for (const auto *name : {"goToSongChoice", "showPlayingChoice", "goToAlbumChoice"})
            if (auto *line = item(name))
                lines << line->property("text").toString() + '|' +
                             line->property("note").toString();
        key(Qt::Key_Escape);
        [&] { QTRY_VERIFY(!menuOpen()); }();
        return lines;
    }
};
