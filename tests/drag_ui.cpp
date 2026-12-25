#include "picking.h"
#include <QQmlProperty>

// Songs that the pointer takes from a list to a playlist of the left column.
class DragUiTest : public QObject, private Picking {
    Q_OBJECT

    QPoint lineSpot(const QString &key) { return settled(line(key)).center().toPoint(); }
    bool lit(const QString &key) { return line(key)->property("lit").toBool(); }
    bool dimmed(const QString &key) {
        return line(key)->property("contentItem").value<QQuickItem *>()->opacity() < 1;
    }
    bool dragging() {
        return window->findChild<QObject *>("songDrag")->property("dragging").toBool();
    }
    double top() { return page()->property("contentY").toDouble(); }
    void press(const QPoint &at) {
        QTest::mouseMove(window, at);
        drawn(window);
        QTest::mousePress(window, Qt::LeftButton, Qt::NoModifier, at);
    }
    void slide(const QPoint &from, const QPoint &to, int steps = 8) {
        for (int step = 1; step <= steps; ++step) {
            QTest::mouseMove(window, from + (to - from) * step / steps);
            QTest::qWait(4);
        }
    }
    void let(const QPoint &at) {
        QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier, at);
        QCoreApplication::processEvents();
    }
    // Takes a song over a playlist, and holds it there.
    void take(int at, const QString &key) {
        const auto from = spot(at), to = lineSpot(key);
        press(from);
        slide(from, to);
        QTRY_VERIFY(dragging());
    }

  private slots:
    void initTestCase() { prepare("drag_ui_test"); }
    void init() {
        QSettings().clear();
        limits = nullptr;
    }
    void cleanup() { close(); }

    // One song goes to the playlist under the pointer. Those that do not take it are dimmed.
    void dragOne() {
        openWindow({1440, 900});
        openPlaylist(songs(40));
        const double place = top();
        pick(5);
        take(2, "shared");
        QTRY_VERIFY(lit("shared"));
        QVERIFY(!lit("mine") && !lit("fixed"));
        QVERIFY(dimmed("mine") && dimmed("fixed") && !dimmed("shared"));
        QCOMPARE(text("draggedLabel"), "Cedar");
        QTRY_COMPARE(window->cursor().shape(), Qt::ClosedHandCursor);
        QVERIFY(untouched());
        let(lineSpot("shared"));
        QVERIFY(!dragging());
        QCOMPARE(source->edits, QStringList{"add shared song-2"});
        QTRY_VERIFY(!item("draggedSongs"));
        QVERIFY(lit("mine") && !lit("shared") && !dimmed("fixed"));
        // Neither the click nor the scrolling happened, and the selection is still there.
        QCOMPARE(source->plays, 0);
        QCOMPARE(top(), place);
        QCOMPARE(picked(), QList{5});
        QVERIFY(page()->property("interactive").toBool());
    }

    void dragAll() {
        openWindow();
        openPlaylist(songs(), "fixed");
        for (const int at : {6, 1, 4})
            pick(at);
        take(4, "mine");
        QCOMPARE(text("draggedLabel"), "3 tracks");
        let(lineSpot("mine"));
        QCOMPARE(source->edits, QStringList{"add mine song-1 song-4 song-6"});
        QCOMPARE(picked(), (QList{1, 4, 6}));
        QCOMPARE(source->plays, 0);
    }

    // A name that looks like a page of the web shows as it is written, beside the pointer and in a
    // tooltip too.
    void plainNames() {
        openWindow();
        auto rows = songs();
        rows[2].title = "<font size=1></font>";
        openPlaylist(rows);
        take(2, "shared");
        QCOMPARE(text("draggedLabel"), rows[2].title);
        QVERIFY(item("draggedLabel")->property("contentWidth").toDouble() > 50);
        let(lineSpot("shared"));
        const auto *tip =
            QQmlProperty::read(row(2), "ToolTip.toolTip", qmlContext(row(2))).value<QObject *>();
        QVERIFY(tip);
        QCOMPARE(tip->property("contentItem").value<QObject *>()->property("textFormat").toInt(),
                 int(Qt::PlainText));
    }

    // Anywhere else, and on a playlist that refuses, the songs change nothing.
    void dropElsewhere() {
        openWindow();
        openPlaylist(songs());
        for (const auto &place :
             {lineSpot("fixed"), lineSpot("mine"), spot(4), QPoint(700, 40),
              settled(item("navigate-albums")).center().toPoint(),
              settled(item("playerDock")).center().toPoint(), QPoint(-30, 400)}) {
            const auto from = spot(2);
            press(from);
            slide(from, place);
            QTRY_VERIFY(dragging());
            let(place);
            QVERIFY(!dragging());
        }
        // Escape too, whatever the hand does next. It ends nothing else.
        pick(1);
        pick(2);
        nav->setProperty("panel", true);
        take(2, "shared");
        key(Qt::Key_Escape);
        QVERIFY(!dragging());
        const double before = top();
        slide(lineSpot("shared"), spot(5));
        slide(spot(5), lineSpot("shared"));
        let(lineSpot("shared"));
        QCOMPARE(top(), before);
        QVERIFY(untouched());
        QCOMPARE(picked(), (QList{1, 2}));
        QVERIFY(nav->property("panel").toBool());
        QCOMPARE(nav->property("detail").toMap()["key"].toString(), "mine");
        // The next one works.
        take(2, "shared");
        let(lineSpot("shared"));
        QCOMPARE(source->edits, QStringList{"add shared song-1 song-2"});
    }

    // The whole way in one event, from a link in the row.
    void quickHand() {
        openWindow();
        openPlaylist(songs());
        const auto to = lineSpot("shared");
        press(settled(item("mediaCredit", row(3))).center().toPoint());
        QTest::mouseMove(window, to);
        QTRY_VERIFY(dragging());
        QTRY_VERIFY(lit("shared"));
        let(to);
        QCOMPARE(source->edits, QStringList{"add shared song-3"});
        QCOMPARE(nav->property("detail").toMap()["key"].toString(), "mine");
        // A hand that shakes still plays the song.
        const auto from = spot(3);
        press(from);
        slide(from, from + QPoint(3, 2), 2);
        let(from + QPoint(3, 2));
        QCOMPARE(source->startedAt, "song-3");
    }

    // The source has not described a playlist: it is asked, and the answer counts at once.
    void unknownPlaylist() {
        openWindow();
        openPlaylist(songs());
        source->resolved.clear();
        take(1, "dim");
        QVERIFY(!lit("dim") && !dimmed("dim"));
        QCOMPARE(source->resolved, QStringList{"dim"});
        slide(lineSpot("dim"), lineSpot("dim") + QPoint(8, 4));
        QCOMPARE(source->resolved.size(), 1);
        source->rights["dim"] = {true, false, false};
        emit source->mediaActionsChanged();
        QTRY_VERIFY(lit("dim"));
        let(lineSpot("dim"));
        QCOMPARE(source->edits, QStringList{"add dim song-1"});
    }

    // Near its ends, the list of playlists goes on under a still pointer.
    void columnThatScrolls() {
        openWindow({1440, 700}, 40);
        openPlaylist(songs());
        auto *column = item("sidebarPlaylistList");
        const auto y = [&] { return column->property("contentY").toDouble(); };
        const auto place = settled(column);
        const auto from = spot(1);
        press(from);
        const QPoint low(place.center().x(), place.bottom() - 4), high(low.x(), place.top() + 4);
        slide(from, low);
        QTRY_VERIFY(y() > 200);
        // The playlist that arrives under the pointer is the one that would get the song. It shows
        // whole, even where the end of the list cuts it.
        const auto aimed = [&] {
            const auto target =
                window->findChild<QObject *>("songDrag")->property("target").toMap();
            return target.isEmpty() ? nullptr : line(target["key"].toString());
        };
        QTRY_VERIFY(aimed() && aimed()->y() + aimed()->height() > y() + column->height() + 4);
        QVERIFY(aimed()->property("lit").toBool());
        QCOMPARE(aimed()->opacity(), 1);
        slide(low, high);
        QTRY_COMPARE(y(), column->property("originY").toDouble());
        QTRY_VERIFY(lit("shared") || dimmed("mine"));
        // Beside the column it stands still.
        slide(high, low);
        slide(low, spot(3));
        const double still = y();
        QTest::qWait(60);
        QCOMPARE(y(), still);
        let(spot(3));
        QVERIFY(untouched());
    }

    // Fingers on a touch screen scroll the list, and what lies over the songs keeps its gestures.
    void otherGestures() {
        openWindow();
        openPlaylist(songs(40));
        std::unique_ptr<QPointingDevice> screen(QTest::createTouchDevice());
        auto at = spot(4);
        const auto start = top();
        QTest::touchEvent(window, screen.get()).press(1, at);
        for (int step = 0; step < 12; ++step) {
            at -= QPoint(4, 14);
            QTest::touchEvent(window, screen.get()).move(1, at);
            QTest::qWait(8);
        }
        QVERIFY(!dragging());
        QTest::touchEvent(window, screen.get()).release(1, at);
        QTRY_VERIFY(top() > start + 60);
        QTRY_VERIFY(!page()->property("moving").toBool());
        QVERIFY(untouched());

        const auto player = settled(item("playerDock")).center().toPoint();
        press(player);
        slide(player, lineSpot("shared"));
        QVERIFY(!dragging());
        let(lineSpot("shared"));
        QVERIFY(source->edits.isEmpty());
        // Without the left column, a song has nowhere to go.
        click(item("toggleSidebar"));
        QTRY_VERIFY(!item("sidebarPlaylistList") || settled(item("sidebar")).width() == 0);
        const auto from = spot(6);
        press(from);
        slide(from, from + QPoint(-300, 10));
        QVERIFY(!dragging());
        let(from + QPoint(-300, 10));
        QVERIFY(source->edits.isEmpty());
    }

    // A source without playlists to edit offers neither the choice nor the drag.
    void withoutPlaylists() {
        limits = [](FakeProvider &source) { source.hasPlaylists = false; };
        openWindow();
        openPlaylist(songs());
        pick(1);
        pick(2);
        openMenu(1);
        QVERIFY(item("playPickedChoice") && !item("addPickedChoice") &&
                !item("removePickedChoice"));
        key(Qt::Key_Escape);
        QTRY_VERIFY(closed("selectionMenu"));
        const auto from = spot(1);
        press(from);
        slide(from, lineSpot("shared"));
        QVERIFY(!dragging());
        let(lineSpot("shared"));
        QVERIFY(untouched());
    }

    // The page changes under the hand.
    void navigationDuringADrag() {
        openWindow();
        openPlaylist(songs());
        take(2, "shared");
        visit("albums");
        QVERIFY(!dragging());
        let(lineSpot("shared"));
        QVERIFY(untouched());
        QCOMPARE(nav->property("page").toString(), "albums");
        // The songs that were dragged are gone.
        openPlaylist(songs());
        pick(1);
        pick(2);
        take(2, "shared");
        source->history.clear();
        emit source->libraryChanged();
        QTRY_VERIFY(waits(Section::Detail));
        answer(Section::Detail, {});
        QTRY_VERIFY(!dragging());
        let(lineSpot("shared"));
        QVERIFY(untouched());
    }

    // The songs of an artist and those of a search are picked and dragged in the same way.
    void otherPages() {
        openWindow();
        visit("detail", QVariantMap{{"key", "artist"}, {"title", "Artist"}, {"kind", "artist"}});
        QTRY_VERIFY(waits(Section::Detail));
        answer(Section::Detail, songs(6));
        QTRY_VERIFY(item("mediaRow"));
        auto *song = item("mediaRow");
        QTRY_VERIFY(settled(song).width() > 100);
        const auto at = [&] { return settled(song).center().toPoint(); };
        const double place = top();
        press(at());
        slide(at(), lineSpot("mine"));
        QTRY_VERIFY(dragging());
        let(lineSpot("mine"));
        QCOMPARE(source->edits, QStringList{"add mine song-0"});
        QCOMPARE(top(), place);
        emit source->playlistEdited(source->edit, {}, 1);
        // The page shows a few of the songs, so there is no picking them all.
        all();
        QCOMPARE(ui->selection.marked(), 0);
        QTest::mouseClick(window, Qt::LeftButton, Ctrl, at());
        QVERIFY(song->property("picked").toBool());

        // The closest result shows apart, so a range could hold it unseen: Shift takes one song.
        visit("search");
        nav->setProperty("query", "a");
        QVERIFY(QMetaObject::invokeMethod(nav, "submitSearch", Q_ARG(QVariant, "song")));
        QTRY_VERIFY(waits(Section::Search));
        answer(Section::Search, songs(6));
        QTRY_VERIFY(item("searchOverview") && item("mediaRow", item("searchOverview")));
        song = item("mediaRow", item("searchOverview"));
        QTest::mouseClick(window, Qt::LeftButton, Shift, at());
        QCOMPARE(ui->selection.marked(), 1);
        QVERIFY(song->property("picked").toBool());
        QCOMPARE(source->plays, 0);
    }

    // The demo does the same with its own playlists.
    void demo() {
        open({1440, 900}, true, true);
        QTRY_VERIFY(line("playlist0"));
        // The home page is left once it is built. The new playlist opens its own page.
        visit("tracks");
        click(item("newPlaylist"));
        QTRY_VERIFY(opened("playlistNaming"));
        type("Road");
        key(Qt::Key_Return);
        QTRY_VERIFY(line("playlist-new-0"));
        visit("tracks");
        QTRY_VERIFY(row(3));
        const QStringList songs{ui->catalog.at(0)["key"].toString(),
                                ui->catalog.at(3)["key"].toString()};
        pick(3);
        pick(0);
        take(0, "playlist-new-0");
        QTRY_VERIFY(lit("playlist-new-0"));
        QVERIFY(dimmed("playlist2") && !dimmed("playlist0"));
        let(lineSpot("playlist-new-0"));
        QCOMPARE(demoRows("playlist-new-0"), songs);
    }
};
QTEST_MAIN(DragUiTest)
#include "drag_ui.moc"
