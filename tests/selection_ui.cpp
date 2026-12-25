#include "picking.h"

// Several songs of a list at once: picking them, and what their menu does with all of them.
class SelectionUiTest : public QObject, private Picking {
    Q_OBJECT

  private slots:
    void initTestCase() { prepare("selection_ui_test"); }
    void init() {
        QSettings().clear();
        limits = nullptr;
    }
    void cleanup() { close(); }

    // Ctrl takes one more song or one less, and Shift every one up to a song. A click still plays.
    void clicks() {
        openWindow();
        openPlaylist(songs());
        pick(1);
        pick(3);
        QCOMPARE(picked(), (QList{1, 3}));
        pick(1);
        QCOMPARE(picked(), QList{3});
        pick(5, Shift);
        QCOMPARE(picked(), (QList{1, 2, 3, 4, 5}));
        pick(0, Shift);
        QCOMPARE(picked(), (QList{0, 1, 3}));
        // Over what answers to a click by itself too.
        for (const auto *part : {"mediaCredit", "mediaOverflow", "trackPlayShortcut"}) {
            QTest::mouseMove(window, spot(6));
            QTRY_VERIFY(item(part, row(6)));
            const bool before = picked().contains(6);
            QTest::mouseClick(window, Qt::LeftButton, Ctrl,
                              settled(item(part, row(6))).center().toPoint());
            QCOMPARE(picked().contains(6), !before);
        }
        QVERIFY(untouched() && !menuOpen());
        QCOMPARE(nav->property("detail").toMap()["key"].toString(), "mine");

        clickAt(spot(4));
        QCOMPARE(source->startedAt, "song-4");
        QVERIFY(picked().isEmpty());
        // The next range starts from the song that plays.
        pick(6, Shift);
        QCOMPARE(picked(), (QList{4, 5, 6}));
        QCOMPARE(source->plays, 1);
    }

    // Ctrl+A picks them all, and Escape ends the selection before it closes anything.
    void keys() {
        openWindow();
        openPlaylist(songs());
        QVERIFY(QMetaObject::invokeMethod(nav, "showQueue"));
        all();
        QCOMPARE(picked().size(), 8);
        key(Qt::Key_Escape);
        QVERIFY(picked().isEmpty() && nav->property("panel").toBool());
        key(Qt::Key_Escape);
        QVERIFY(!nav->property("panel").toBool());

        QVERIFY(reach("mediaRow"));
        key(Qt::Key_Space, Ctrl);
        QCOMPARE(picked(), QList{0});
        QVERIFY(reach("mediaRow"));
        QVERIFY(reach("mediaRow"));
        key(Qt::Key_Space, Shift);
        QCOMPARE(picked(), (QList{0, 1, 2}));
        QVERIFY(untouched());
        key(Qt::Key_Menu);
        QTRY_VERIFY(opened("selectionMenu"));
        QCOMPARE(text("selectionCount"), "3 tracks");
        // Escape closes the menu alone.
        key(Qt::Key_Escape);
        QTRY_VERIFY(closed("selectionMenu"));
        QCOMPARE(picked().size(), 3);

        // Pages without songs, and those that a question covers, have nothing to pick.
        key(Qt::Key_Escape);
        visit("settings");
        all();
        QCOMPARE(ui->selection.marked(), 0);
        openPlaylist(songs());
        click(item("newPlaylist"));
        QTRY_VERIFY(opened("playlistNaming"));
        all();
        QVERIFY(picked().isEmpty());
    }

    // The songs that the search of the list found, and only those.
    void foundSongs() {
        openWindow();
        openPlaylist(songs());
        key(Qt::Key_F, Ctrl);
        QTRY_VERIFY(item("listSearchField") && item("listSearchField")->hasActiveFocus());
        type("mber");
        QCOMPARE(ui->catalog.count(), 2);
        // The words of a field are its own.
        all();
        QVERIFY(picked().isEmpty());
        QCOMPARE(item("listSearchField")->property("selectedText").toString(), "mber");
        key(Qt::Key_Return);
        all();
        QCOMPARE(picked(), (QList{0, 1}));
        choose(0, "playPickedChoice");
        QCOMPARE(source->songs, names({0, 4}));
        QVERIFY(source->rest.key.isEmpty());
        // They stay picked in the whole list, and the next Escape is for them.
        QVERIFY(QMetaObject::invokeMethod(nav->property("list").value<QObject *>(), "close"));
        QCOMPARE(picked(), (QList{0, 4}));
        // A song that is not found is not picked any more.
        pick(1);
        key(Qt::Key_F, Ctrl);
        QTRY_VERIFY(item("listSearchField"));
        type("am");
        QCOMPARE(picked(), QList{0});
    }

    // A picked song has the menu of all of them. Any other one keeps its own.
    void menus() {
        openWindow();
        openPlaylist(songs());
        for (const int at : {1, 2, 5})
            pick(at);
        openMenu(2);
        QCOMPARE(text("selectionCount"), "3 tracks");
        key(Qt::Key_Escape);
        QTRY_VERIFY(closed("selectionMenu"));
        QCOMPARE(picked(), (QList{1, 2, 5}));
        QTest::mouseMove(window, spot(5));
        click(item("mediaOverflow", row(5)));
        QTRY_VERIFY(opened("selectionMenu"));
        click(item("clearSelectionChoice"));
        QTRY_VERIFY(closed("selectionMenu"));
        QVERIFY(picked().isEmpty());

        pick(1);
        pick(2);
        openMenu(6, "mediaMenu");
        QVERIFY(picked().isEmpty());
        key(Qt::Key_Escape);
        QTRY_VERIFY(closed("mediaMenu"));
        // One song alone.
        pick(3);
        openMenu(3, "mediaMenu");
        QCOMPARE(picked(), QList{3});
        QVERIFY(untouched());
    }

    // In the order of the list, with the ones that come twice and without those that cannot play.
    void playing() {
        openWindow();
        auto rows = songs();
        rows[5] = rows[1];
        rows[3].playable = false;
        openPlaylist(rows);
        for (const int at : {5, 3, 1, 2})
            pick(at);
        const QStringList wanted{"song-1", "song-2", "song-1"};
        choose(2, "playPickedNextChoice");
        QCOMPARE(source->queuings.last(), (std::pair{true, wanted}));
        choose(2, "queuePickedChoice");
        QCOMPARE(source->queuings.last(), (std::pair{false, wanted}));
        choose(2, "playPickedChoice");
        QCOMPARE(source->songs, wanted);
        QVERIFY(source->rest.key.isEmpty());
        QCOMPARE(picked(), (QList{1, 2, 3, 5}));
        // The source plays a whole playlist by its name.
        all();
        choose(0, "playPickedChoice");
        QCOMPARE(source->played, "mine");
        QVERIFY(source->songs.isEmpty());
        choose(0, "queuePickedChoice");
        QCOMPARE(source->queuings.last(), (std::pair{false, QStringList{"mine"}}));
        // Nothing to play: the menu says so.
        key(Qt::Key_Escape);
        pick(3);
        rows[4].playable = false;
        pick(6);
        pick(6);
        openMenu(3, "mediaMenu");
        QVERIFY(!item("playPickedChoice"));
    }

    // The source cannot play a long playlist in the order of the page, so it gets every song of it.
    void wholeInAnotherOrder() {
        openWindow();
        openPlaylist(songs(250));
        click(item("sortBy1"));
        all();
        choose(0, "playPickedChoice");
        QCOMPARE(source->songs.size(), 250);
        for (const int at : {0, 120, 249})
            QCOMPARE(source->songs[at], ui->catalog.at(at)["key"].toString());
        QVERIFY(source->rest.key.isEmpty());
    }

    // All the songs of a library, those of its later pages included.
    void library() {
        openWindow();
        source->sizes[Section::Tracks] = 10;
        openLibrary(songs(4), true);
        all();
        QCOMPARE(picked(), (QList{0, 1, 2, 3}));
        pick(2);
        openMenu(0);
        QCOMPARE(text("selectionCount"), "9 tracks");
        click(item("queuePickedChoice"));
        QTRY_VERIFY(waits());
        QCOMPARE(source->lastOffset, 4);
        QVERIFY(untouched());
        answer(Section::Tracks, songs(4, 4), true);
        QTRY_COMPARE(source->lastOffset, 8);
        QVERIFY(untouched());
        answer(Section::Tracks, songs(2, 8));
        QTRY_COMPARE(source->queuings.size(), 1);
        const auto kept = names({0, 1, 3, 4, 5, 6, 7, 8, 9});
        QCOMPARE(source->queuings.last().second, kept);
        QTRY_COMPARE(picked().size(), 9);
        // Now that they are here, the next action does not ask again.
        source->history.clear();
        choose(0, "addPickedChoice");
        QTRY_VERIFY(opened("playlistChooser"));
        QVERIFY(!waits());
        key(Qt::Key_Escape);
        QTRY_VERIFY(closed("playlistChooser"));

        // Two requests wait for the same songs. The second one leaves a song out.
        visit("albums");
        openLibrary(songs(4), true);
        all();
        choose(0, "queuePickedChoice");
        pick(2);
        choose(0, "playPickedChoice");
        pick(1);
        answer(Section::Tracks, songs(1, 4));
        QTRY_COMPARE(source->plays, 1);
        QCOMPARE(source->songs, names({0, 1, 3, 4}));
        QCOMPARE(source->queuings.size(), 2);
        QCOMPARE(source->queuings.last().second, names({0, 1, 2, 3, 4}));
        QTRY_COMPARE(picked(), (QList{0, 3, 4}));
    }

    // A page that does not come: nothing is done with a part of the songs.
    void libraryThatFails() {
        openWindow();
        openLibrary(songs(4), true);
        all();
        choose(0, "playPickedNextChoice");
        QTRY_VERIFY(waits());
        emit source->browseFailed(source->tickets.value(Section::Tracks));
        QTRY_VERIFY(nav->property("failed").toBool());
        QTest::qWait(30);
        QVERIFY(untouched());
        QCOMPARE(picked().size(), 4);
        // Asking again starts from there.
        source->history.clear();
        choose(0, "playPickedNextChoice");
        QTRY_VERIFY(waits());
        answer(Section::Tracks, songs(2, 4));
        QTRY_COMPARE(source->queuings.size(), 1);
        QCOMPARE(source->queuings.last().second.size(), 6);
    }

    // The selection ends while the source still answers. A user who did not ask for it is told.
    void selectionThatEnds_data() {
        QTest::addColumn<QString>("way");
        QTest::addColumn<int>("told");
        QTest::newRow("Escape") << "Escape" << 0;
        QTest::newRow("its menu") << "clearSelectionChoice" << 0;
        QTest::newRow("another order") << "sortBy1" << 1;
        QTest::newRow("another page") << "albums" << 1;
    }
    void selectionThatEnds() {
        QFETCH(QString, way);
        openWindow();
        source->sorts[Section::Tracks] = {Order::ByTitle};
        openLibrary(songs(3), true);
        all();
        choose(0, "playPickedChoice");
        QTRY_VERIFY(waits());
        QSignalSpy told(nav, SIGNAL(alert(QString)));
        if (way == "Escape")
            key(Qt::Key_Escape);
        else if (way == "clearSelectionChoice")
            choose(0, "clearSelectionChoice");
        else if (way == "sortBy1")
            click(item(way));
        else
            visit(way);
        answer(Section::Tracks, songs(2, 3));
        QTest::qWait(30);
        QVERIFY(untouched() && !ui->selection.everything());
        QTEST(int(told.size()), "told");
    }

    // One question, one edit.
    void removal() {
        openWindow();
        auto rows = songs();
        rows[5].key = rows[1].key;
        openPlaylist(rows);
        for (const int at : {5, 1, 4})
            pick(at);
        choose(1, "removePickedChoice");
        QTRY_VERIFY(opened("trackRemoval"));
        QCOMPARE(window->findChild<QObject *>("trackRemoval")->property("title").toString(),
                 "Remove 3 tracks?");
        key(Qt::Key_Return);
        QTRY_VERIFY(closed("trackRemoval"));
        QVERIFY(untouched());
        QCOMPARE(picked().size(), 3);
        choose(1, "removePickedChoice");
        QTRY_VERIFY(opened("trackRemoval"));
        click(item("removeTracks"));
        QTRY_VERIFY(closed("trackRemoval"));
        QCOMPARE(source->edits, QStringList{"remove mine 2 song-1 5 song-4 6 song-1"});
        QVERIFY(picked().isEmpty());
        // The rows are outdated until the source has answered.
        pick(0);
        pick(2);
        openMenu(0);
        QVERIFY(item("removePickedChoice") && !item("removePickedChoice")->isEnabled());
        key(Qt::Key_Escape);
        QTRY_VERIFY(closed("selectionMenu"));

        openPlaylist(songs(), "fixed");
        all();
        openMenu(0);
        QVERIFY(item("addPickedChoice") && !item("removePickedChoice"));
    }

    // The playlist changed behind the question. It is not about songs that are gone.
    void songsThatLeave() {
        openWindow();
        openPlaylist(songs());
        for (const int at : {3, 5, 6})
            pick(at);
        choose(5, "removePickedChoice");
        QTRY_VERIFY(opened("trackRemoval"));
        const auto *question = window->findChild<QObject *>("trackRemoval");
        const auto shorten = [this](int count) {
            source->history.clear();
            emit source->libraryChanged();
            QTRY_VERIFY(waits(Section::Detail));
            answer(Section::Detail, placed(songs(count), "mine"));
        };
        shorten(6);
        QCOMPARE(question->property("title").toString(), "Remove 2 tracks?");
        shorten(3);
        QTRY_VERIFY(closed("trackRemoval"));
        QCOMPARE(question->property("title").toString(), "Remove 2 tracks?");
        QVERIFY(untouched());
    }

    void filing() {
        openWindow();
        openPlaylist(songs(), "shared");
        for (const int at : {6, 2, 3})
            pick(at);
        choose(2, "addPickedChoice");
        QTRY_VERIFY(opened("playlistChooser"));
        QCOMPARE(window->findChild<QObject *>("playlistChooser")->property("lead").toString(),
                 "3 tracks");
        answer(Section::Playlists, {list("mine", "Mine"), list("fixed", "Fixed")});
        QTRY_VERIFY(item("playlistChoice"));
        click(item("playlistChoice"));
        QTRY_VERIFY(closed("playlistChooser"));
        QCOMPARE(source->edits, QStringList{"add mine song-2 song-3 song-6"});
        emit source->playlistEdited(source->edit, {}, 3);
        // A new one takes them too.
        choose(2, "addPickedChoice");
        QTRY_VERIFY(opened("playlistChooser"));
        click(item("chooseNewPlaylist"));
        QTRY_VERIFY(opened("playlistNaming"));
        type("Road");
        key(Qt::Key_Return);
        QTRY_VERIFY(closed("playlistNaming"));
        QCOMPARE(source->edits.last(), "create Road");
        source->rights["road"] = {true, true, true};
        emit source->playlistEdited(source->edit, list("road", "Road"), 0);
        QCOMPARE(source->edits.last(), "add road song-2 song-3 song-6");
        QCOMPARE(picked().size(), 3);
        QCOMPARE(source->plays, 0);
    }

    // The songs keep their marks in another order, and lose them with the page.
    void endOfASelection() {
        openWindow();
        openPlaylist(songs());
        pick(0);
        pick(1);
        click(item("sortBy1"));
        click(item("sortBy1"));
        QCOMPARE(picked(), (QList{6, 7}));
        visit("albums");
        QCOMPARE(ui->selection.marked(), 0);
        QVERIFY(QMetaObject::invokeMethod(nav, "back", Q_ARG(QVariant, false)));
        QTRY_VERIFY(waits(Section::Detail));
        answer(Section::Detail, songs());
        QTRY_VERIFY(row(0));
        QVERIFY(picked().isEmpty());
    }

    // Thousands of songs at once take no longer than a hand notices.
    void longPlaylist() {
        openWindow();
        openPlaylist(songs(5000));
        QElapsedTimer clock;
        clock.start();
        all();
        drawn(window);
        const auto picking = clock.elapsed();
        QCOMPARE(ui->selection.marked(), 5000);
        clock.restart();
        click(item("sortBy1"));
        drawn(window);
        const auto sorting = clock.elapsed();
        QCOMPARE(ui->selection.marked(), 5000);
        pick(1);
        clock.restart();
        openMenu(2);
        const auto opening = clock.elapsed();
        clock.restart();
        click(item("queuePickedChoice"));
        const auto queuing = clock.elapsed();
        QCOMPARE(source->queuings.last().second.size(), 4999);
        qInfo("5000 songs: Ctrl+A %lld ms, another order %lld ms, their menu %lld ms, to the queue "
              "%lld ms",
              picking, sorting, opening, queuing);
        QVERIFY(std::max({picking, sorting, opening, queuing}) < 1500);
    }

    // The demo does the same with its own playlists.
    void demo() {
        open({1440, 900}, true, true);
        QTRY_VERIFY(line("playlist0") && line("playlist1"));
        visit("detail", line("playlist0")->property("modelData").toMap());
        QTRY_VERIFY(row(0) && row(4));
        auto left = demoRows("playlist0");
        pick(1);
        pick(4);
        choose(1, "removePickedChoice");
        QTRY_VERIFY(opened("trackRemoval"));
        click(item("removeTracks"));
        left.removeAt(4);
        left.removeAt(1);
        QTRY_COMPARE(ui->catalog.count(), int(left.size()));
        QCOMPARE(demoRows("playlist0"), left);
        // They play one after the other, and a new playlist takes them.
        pick(2);
        pick(0);
        choose(0, "playPickedChoice");
        QTRY_COMPARE(nav->property("now").toMap()["key"].toString(), left[0]);
        choose(0, "addPickedChoice");
        QTRY_VERIFY(opened("playlistChooser"));
        click(item("chooseNewPlaylist"));
        QTRY_VERIFY(opened("playlistNaming"));
        type("Road");
        key(Qt::Key_Return);
        QTRY_VERIFY(line("playlist-new-0"));
        QCOMPARE(demoRows("playlist-new-0"), (QStringList{left[0], left[2]}));
    }
};
QTEST_MAIN(SelectionUiTest)
#include "selection_ui.moc"
