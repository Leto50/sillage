#include "keyboard.h"

// The way of the keyboard through the pages. Tab and the arrows never lead out of sight.
class FocusTest : public QObject, private Keyboard {
    Q_OBJECT

  private slots:
    void initTestCase() { prepare("focus_test"); }
    void init() {
        QSettings().clear();
        limits = [](FakeProvider &source) { source.hasRemoval = source.hasDiscovery = true; };
    }
    void cleanup() { close(); }

    // Every card of a row that goes sideways, and the shelves under the player. A shelf that shows
    // a part of its songs keeps the others out of the way.
    void homePage_data() {
        QTest::addColumn<QSize>("size");
        QTest::addColumn<QString>("player");
        QTest::newRow("wide") << QSize(1440, 900) << "floating";
        QTest::newRow("narrow") << QSize(939, 1004) << "floating";
        QTest::newRow("fixed") << QSize(900, 580) << "fixed";
    }
    void homePage() {
        QFETCH(QSize, size);
        QFETCH(QString, player);
        open(size);
        setLooks({{"playerStyle", player}});
        home({{"album", "Albums", {}, {}, {}, {}},
              {"artist", "Artists", {}, {}, {}, {}},
              {"track", "Songs", {}, {}, Shelf::Layout::List, {}},
              {"playlist", "Lists", {}, {}, Shelf::Layout::Grid, {}}},
             {{"playlist", many("playlist", 40)}});
        const auto forward = around("navigate-home");
        QVERIFY2(forward.size() > 30, qPrintable(forward.join(' ')));
        QCOMPARE(forward.first(24), names("album", 0, 11) + names("artist", 0, 11));
        QCOMPARE(forward.sliced(24, 5), names("track", 0, 4));
        const auto shown = forward.sliced(29);
        QCOMPARE(shown, names("playlist", 0, int(shown.size()) - 1));
        QVERIFY(shown.size() < 40);
        // The rows are at their ends now, and the way back shows every card again.
        auto backward = around("navigate-home", true);
        std::ranges::reverse(backward);
        QCOMPARE(backward, forward);
    }

    // The page of the demo ends right after its last shelf. The keyboard may come before the page
    // is complete.
    void demoHome_data() {
        QTest::addColumn<bool>("loading");
        QTest::newRow("loaded") << false;
        QTest::newRow("loading") << true;
    }
    void demoHome() {
        QFETCH(bool, loading);
        open({1440, 900}, true, true);
        QTRY_VERIFY(item("shelfRow"));
        QQmlIncubationController idle;
        if (loading)
            engine->setIncubationController(&idle);
        const auto forward = around("navigate-home");
        QVERIFY2(forward.size() > 30, qPrintable(forward.join(' ')));
        auto backward = around("navigate-home", true);
        std::ranges::reverse(backward);
        QCOMPARE(backward, forward);
    }

    // The songs come in the order in which they are read, also after a scroll in both directions.
    void longList() {
        open();
        library("tracks", Section::Tracks, many("track", 200));
        auto *page = item("trackPage");
        const auto top = [&] { return page->property("contentY").toReal(); };
        const auto start = top();
        QCOMPARE(press(Qt::Key_Down, 40), names("track", 0, 39));
        for (int i = 38; i > 20; --i)
            QCOMPARE(next(true), "track-" + QString::number(i));
        for (int i = 22; i < 44; ++i)
            QCOMPARE(next(), "track-" + QString::number(i));
        // The title of the page comes back with the first song, which may already show.
        QCOMPARE(press(Qt::Key_Up, 43), names("track", 42, 0));
        QCOMPARE(top(), start);
        press(Qt::Key_Down, 11);
        press(Qt::Key_Up, 10);
        QCOMPARE(held(), "track-1");
        QVERIFY(top() > start);
        press(Qt::Key_Up, 1);
        QCOMPARE(held(), "track-0");
        QCOMPARE(top(), start);
        key(Qt::Key_Down, Qt::ShiftModifier);
        QCOMPARE(held(), "track-0");
        QCOMPARE(source->plays, 0);
        key(Qt::Key_Return);
        QCOMPARE(source->startedAt.isEmpty() ? source->songs.value(0) : source->startedAt,
                 "track-0");
    }

    // The arrows keep their column, and a shorter line gives its last cover.
    void covers() {
        open();
        library("albums", Section::Albums, many("album", 53));
        QCOMPARE(press(Qt::Key_Down, 1), QStringList{"album-0"});
        const auto width = [this] { return area(window->activeFocusItem()).left(); };
        const auto left = width();
        int columns = 1;
        while (press(Qt::Key_Right, 1) == QStringList{"album-" + QString::number(columns)} &&
               columns < 20)
            ++columns;
        QVERIFY(columns > 3 && 53 % columns > 1);
        // The end of a line holds the keyboard.
        QCOMPARE(held(), "album-" + QString::number(columns - 1));
        const int lines = 53 / columns;
        QStringList down;
        for (int line = 1; line < lines; ++line)
            down << "album-" + QString::number(line * columns + columns - 1);
        QCOMPARE(press(Qt::Key_Down, lines - 1), down);
        QCOMPARE(press(Qt::Key_Down, 1), QStringList{"album-52"});
        QCOMPARE(press(Qt::Key_Up, 1), QStringList{"album-" + QString::number(52 - columns)});
        QCOMPARE(press(Qt::Key_Left, 52 % columns).last(),
                 "album-" + QString::number((lines - 1) * columns));
        QCOMPARE(width(), left);
        // Tab goes through them in their order, and not through the ones that left.
        const int from = (lines - 1) * columns;
        for (int i = from + 1; i < 53; ++i)
            QCOMPARE(next(), "album-" + QString::number(i));
        const auto place = [this] { return item("libraryGrid")->property("contentY").toReal(); };
        for (int i = 51; i > 53 - 5 * columns; --i) {
            const auto before = place();
            QCOMPARE(next(true), "album-" + QString::number(i));
            // The way back enters a cover by its last button. When the page moves, all of it comes.
            QVERIFY(place() == before || inSight(holder()));
        }
    }

    // A key that stays down never loses its column, however fast the lines come.
    void heldArrow_data() { motions(); }
    void heldArrow() {
        QFETCH(QString, motion);
        open();
        library("albums", Section::Albums, many("album", 300));
        setLooks({{"motion", motion}});
        press(Qt::Key_Down, 1);
        press(Qt::Key_Right, 2);
        QCOMPARE(held(), "album-2");
        key(Qt::Key_Down);
        const int columns = held().section('-', 1).toInt() - 2;
        QVERIFY(columns > 3);
        for (int line = 2; line < 25; ++line) {
            hold(Qt::Key_Down);
            QCOMPARE(held(), "album-" + QString::number(line * columns + 2));
        }
        QVERIFY(seen());
        for (int line = 23; line >= 0; --line) {
            hold(Qt::Key_Up);
            QCOMPARE(held(), "album-" + QString::number(line * columns + 2));
        }
        QVERIFY(seen());
    }

    // From one shelf to the next, the closest column. Without the keyboard on the page, the arrows
    // start with what shows.
    void shelves() {
        open();
        home({{"album", "Albums", {}, {}, {}, {}}, {"artist", "Artists", {}, {}, {}, {}}});
        key(Qt::Key_Right);
        QVERIFY(!outlined());
        QCOMPARE(press(Qt::Key_Down, 1), QStringList{"album-0"});
        QCOMPARE(press(Qt::Key_Right, 11), names("album", 1, 11));
        QCOMPARE(press(Qt::Key_Left, 11), names("album", 10, 0));
        QCOMPARE(press(Qt::Key_Right, 2), names("album", 1, 2));
        QCOMPARE(press(Qt::Key_Down, 1), QStringList{"artist-2"});
        QCOMPARE(press(Qt::Key_Up, 1), QStringList{"album-2"});
        item("stage")->forceActiveFocus();
        QCOMPARE(press(Qt::Key_Up, 1), QStringList{"artist-0"});
    }

    // A fallback font can make both the album title and the artist taller than the usual
    // line. The shelf must still show the bottom of the artist's focus ring.
    void tallCredit() {
        open();
        auto albums = many("album", 12);
        albums.first().title = "静かな海";
        albums.first().artists = {{"artist", "夜の図書館", "artist"}};
        home({{"album", "Albums", {}, {}, {}, {}}}, {{"album", albums}});
        QCOMPARE(press(Qt::Key_Down, 1), QStringList{"album-0"});
        auto *link = item("mediaCredit", holder());
        QVERIFY(link);
        link->forceActiveFocus(Qt::TabFocusReason);
        QVERIFY(outlined() && seen());
        const auto row = area(item("shelfRow"));
        QVERIFY2(row.contains(area(link)), qPrintable(QString("Artist bottom %1, shelf bottom %2")
                                                          .arg(area(link).bottom())
                                                          .arg(row.bottom())));
    }

    // The arrow at the end of a shelf keeps the keyboard, and Tab goes on from there.
    void endOfAShelf() {
        open();
        home({{"album", "Albums", {}, {}, {}, {}}});
        QQuickItem *arrow = nullptr;
        for (int i = 0; i < 40 && !arrow; ++i) {
            key(Qt::Key_Tab);
            auto *focus = window->activeFocusItem();
            if (focus->property("direction").toInt() == 1)
                arrow = focus;
        }
        QVERIFY(arrow);
        for (int i = 0; i < 15; ++i) {
            key(Qt::Key_Return);
            QVERIFY(window->activeFocusItem() == arrow && outlined());
        }
        QTRY_VERIFY(item("shelfRow")->property("atXEnd").toBool());
        key(Qt::Key_Backtab, Qt::ShiftModifier);
        QVERIFY(outlined() && !arrow->isEnabled());
        key(Qt::Key_Tab);
        QVERIFY(held().startsWith("album-") && seen());
    }

    // The wheel takes a song away with its outline. No other song gets it, and Return plays
    // nothing.
    void songOutOfSight() {
        open();
        library("tracks", Section::Tracks, many("track", 200));
        auto *page = item("trackPage");
        press(Qt::Key_Down, 4);
        QCOMPARE(held(), "track-3");
        for (const int place : {3000, 6000, 0}) {
            page->setProperty("contentY", place);
            drawn(window);
            QTRY_VERIFY(!outlined());
            key(Qt::Key_Return);
            QCOMPARE(source->plays, 0);
        }
        // The arrows start again from what shows, and the page stays where it is.
        for (const auto way : {Qt::Key_Down, Qt::Key_Up}) {
            page->setProperty("contentY", 3000);
            drawn(window);
            key(way);
            QVERIFY(outlined() && seen());
            QVERIFY(held().section('-', 1).toInt() > 40);
            QVERIFY(qAbs(page->property("contentY").toReal() - 3000) < 40);
            click(item("stage"), Qt::MiddleButton);
            QVERIFY(!outlined());
        }
    }

    // Tab enters a list near what it shows, not at its first song or cover.
    void tabAfterAScroll() {
        open();
        const auto near = [&](const QString &list, const QString &button) {
            auto *view = item(list);
            view->setProperty("contentY", 3000);
            drawn(window);
            // The song that plays is above its queue.
            const auto name = enter(button, "song-0");
            const auto place = view->property("contentY").toReal();
            QVERIFY2(name.section('-', 1).toInt() > 40 && qAbs(place - 3000) < 500,
                     qPrintable(list + ' ' + name + ' ' + QString::number(place)));
        };
        library("albums", Section::Albums, many("album", 300));
        near("libraryGrid", "navigate-home");
        library("tracks", Section::Tracks, many("track", 200));
        near("trackPage", "navigate-home");
        queue(names("song", 0, 100));
        nav->setProperty("panel", true);
        QTRY_VERIFY(item("queueList"));
        near("queueList", "closeRightPanel");
    }

    // An album starts with a header that has buttons.
    void albumPage() {
        open({1000, 700});
        visit("detail", Media{"record", "Record", "Artist", "", "album"}.view());
        QTRY_VERIFY(source->history.contains(Section::Detail));
        source->answer(Section::Detail, many("track", 40));
        QTRY_VERIFY(item("mediaRow"));
        drawn(window);
        QCOMPARE(around("navigate-home"), names("track", 0, 39));
        QCOMPARE(around("navigate-home", true), names("track", 39, 0));
    }

    // With full motion, the wheel and the next page take over from a move that is not over.
    void interruptedMove() {
        open();
        library("tracks", Section::Tracks, many("track", 200));
        setLooks({{"motion", "full"}});
        auto *page = item("trackPage");
        const auto at = [&] { return page->property("contentY").toReal(); };
        const auto start = at();
        press(Qt::Key_Down, 20);
        QVERIFY(holder());
        settled(holder());
        const auto before = at();
        QVERIFY(before > start);
        key(Qt::Key_Down);
        QTest::wheelEvent(window, area(page).center(), {0, -120});
        QTest::qWait(400);
        // A song and a notch.
        QVERIFY(at() > before + 100);
        press(Qt::Key_Down, 3);
        key(Qt::Key_Down);
        source->history.remove(Section::Detail);
        visit("detail", Media{"mix", "Mix", "Owner", "", "playlist"}.view());
        QTRY_VERIFY(source->history.contains(Section::Detail));
        source->answer(Section::Detail, many("song", 100));
        QTest::qWait(400);
        page = item("trackPage");
        QCOMPARE(at(), page->property("originY").toReal());
    }

    // A page that the keyboard opens or leaves gives the focus to none of its songs and covers. The
    // arrows then start with the first ones that show.
    void fromPageToPage() {
        open();
        library("albums", Section::Albums, many("album", 40));
        press(Qt::Key_Down, 2);
        const auto album = held();
        key(Qt::Key_Return);
        QTRY_COMPARE(nav->property("detail").toMap()["key"].toString(), album);
        QTRY_VERIFY(source->history.contains(Section::Detail));
        auto songs = many("track", 30);
        for (auto &song : songs)
            song.album = {"record", "Record", "album"};
        source->answer(Section::Detail, songs);
        QTRY_VERIFY(item("mediaRow"));
        drawn(window);
        quiet();
        QCOMPARE(press(Qt::Key_Down, 2), names("track", 0, 1));
        source->history.remove(Section::Albums);
        key(Qt::Key_Left, Qt::AltModifier);
        QTRY_COMPARE(nav->property("page").toString(), "albums");
        QTRY_VERIFY(source->history.contains(Section::Albums));
        source->answer(Section::Albums, many("album", 40));
        QTRY_VERIFY(item("libraryGrid") && item("albumCard"));
        drawn(window);
        quiet();
        QCOMPARE(press(Qt::Key_Down, 1), QStringList{"album-0"});

        // From a song to its album, the list stays the same one.
        library("tracks", Section::Tracks, songs);
        press(Qt::Key_Down, 5);
        for (int i = 0; i < 9 && window->activeFocusItem()->property("text") != "Record"; ++i)
            key(Qt::Key_Tab);
        QCOMPARE(window->activeFocusItem()->property("text").toString(), "Record");
        source->history.remove(Section::Detail);
        key(Qt::Key_Return);
        QTRY_VERIFY(source->history.contains(Section::Detail));
        source->answer(Section::Detail, many("song", 30));
        QTRY_VERIFY(item("mediaRow"));
        drawn(window);
        quiet();
        QCOMPARE(press(Qt::Key_Down, 2), names("song", 0, 1));

        // The grid of the albums becomes the one of the artists.
        library("albums", Section::Albums, many("album", 40));
        press(Qt::Key_Down, 2);
        library("artists", Section::Artists, many("artist", 40));
        quiet();
        QCOMPARE(press(Qt::Key_Down, 1), QStringList{"artist-0"});
    }

    // The page of an artist has lists of its own, for the songs and for the similar artists.
    void artistPage() {
        open();
        const auto arrive = [&] {
            QTRY_VERIFY(source->history.contains(Section::Detail));
            source->answer(Section::Detail, many("track", 12));
            emit source->similarFound(source->similarTicket, many("artist", 8));
            source->history.remove(Section::Detail);
            QTRY_VERIFY(item("artistSongs") && item("peerShelf"));
            drawn(window);
        };
        visit("detail", Media{"one", "One", "", "", "artist"}.view());
        arrive();
        press(Qt::Key_Down, 2);
        QVERIFY(held().startsWith("track-"));
        visit("detail", Media{"two", "Two", "", "", "artist"}.view());
        arrive();
        quiet();
        for (int i = 0; i < 9 && !held().startsWith("artist-"); ++i)
            press(Qt::Key_Down, 1);
        press(Qt::Key_Right, 2);
        QCOMPARE(held(), "artist-2");
        key(Qt::Key_Return);
        QTRY_COMPARE(nav->property("detail").toMap()["key"].toString(), "artist-2");
        arrive();
        quiet();
        QCOMPARE(press(Qt::Key_Down, 1), QStringList{"track-0"});
    }

    // Return can arrive after a shelf loses the focused item but before Qt draws the next frame.
    void removedShelfItem_data() {
        QTest::addColumn<QString>("kind");
        QTest::addColumn<QString>("layout");
        QTest::newRow("album") << QString("album") << QString("row");
        QTest::newRow("station") << QString("station") << QString("row");
        QTest::newRow("track") << QString("track") << QString("list");
        QTest::newRow("playlist") << QString("playlist") << QString("grid");
    }
    void removedShelfItem() {
        QFETCH(QString, kind);
        QFETCH(QString, layout);
        open();
        QVariantList rows;
        for (const auto &row : many(kind, 6))
            rows << row.view();
        const auto show = [&] {
            ui->home.preview({QVariantMap{
                {"id", kind}, {"title", "Picks"}, {"layout", layout}, {"items", rows}}});
        };
        show();
        QTRY_VERIFY(item("homeShelf"));
        drawn(window);
        QCOMPARE(press(Qt::Key_Down, 1), QStringList{kind + "-0"});
        rows.removeFirst();
        show();
        key(Qt::Key_Return);
        QCOMPARE(nav->property("page").toString(), "home");
        QCOMPARE(source->plays, 0);
    }

    // The shelves of the home page get other items while one of them has the keyboard.
    void freshShelves() {
        open();
        const QList<Shelf> shelves{{"album", "Albums", {}, {}, {}, {}},
                                   {"track", "Songs", {}, {}, Shelf::Layout::List, {}},
                                   {"playlist", "Lists", {}, {}, Shelf::Layout::Grid, {}}};
        home(shelves);
        // The source reports a change, and answers with the items of these names.
        const auto change = [&](const QString &suffix) {
            QHash<QString, QList<Media>> rows;
            for (const auto &shelf : shelves) {
                auto &items = rows[shelf.id];
                items = many(shelf.id + suffix, 12);
                for (auto &item : items)
                    item.kind = shelf.id;
            }
            const auto listings = source->shelfListings.size();
            source->shelfRequests.clear();
            emit source->libraryChanged();
            QTRY_VERIFY(source->shelfListings.size() > listings);
            home(shelves, rows);
            // Qt lays out the new delegates on the next frame, before the next arrow key.
            drawn(window);
            QCoreApplication::processEvents();
        };
        for (const auto &shelf : shelves) {
            for (int i = 0; i < 12 && !held().startsWith(shelf.id); ++i)
                press(Qt::Key_Down, 1);
            QVERIFY(outlined() && held().startsWith(shelf.id));
            change("-new");
            QVERIFY(outlined() || held().isEmpty());
            QVERIFY(!outlined() || held().startsWith(shelf.id + "-new"));
            change("");
        }
    }

    // Far from the song that plays, Ctrl+J takes the keyboard there, also when the page moves.
    void playingSong_data() { heldArrow_data(); }
    void playingSong() {
        QFETCH(QString, motion);
        open();
        const auto songs = many("track", 200);
        const Media mix{"mix", "Mix", "Owner", "", "playlist"};
        visit("detail", mix.view());
        QTRY_VERIFY(source->history.contains(Section::Detail));
        source->answer(Section::Detail, songs);
        QTRY_VERIFY(item("mediaRow"));
        drawn(window);
        setLooks({{"motion", motion}});
        Timeline now;
        now.state = Transport::Playing;
        now.current = songs[150];
        now.origin = mix;
        emit source->timeline(now);
        press(Qt::Key_Down, 3);
        key(Qt::Key_J, Qt::ControlModifier);
        QTRY_COMPARE(held(), "track-150");
        QVERIFY(outlined() && seen());
        QCOMPARE(press(Qt::Key_Down, 1), QStringList{"track-151"});
    }

    // Several songs leave a playlist at once, the one with the keyboard among them.
    void smallerPlaylist() {
        open();
        visit("detail", Media{"mix", "Mix", "Owner", "", "playlist"}.view());
        QTRY_VERIFY(source->history.contains(Section::Detail));
        const auto songs = many("track", 40);
        source->answer(Section::Detail, songs);
        QTRY_VERIFY(item("mediaRow"));
        drawn(window);
        press(Qt::Key_Down, 6);
        QCOMPARE(held(), "track-5");
        QVariantList rows;
        for (const auto &song : songs.first(2) + songs.sliced(6))
            rows << song.view();
        ui->catalog.replace(rows);
        QTRY_COMPARE(held(), "track-6");
        QVERIFY(outlined() && seen());
    }

    // Down and up in a long queue, one song at a time.
    void queuePanel() {
        open();
        QStringList ids = names("song", 0, 60);
        queue(ids);
        nav->setProperty("panel", true);
        QTRY_VERIFY(item("queueList"));
        item("rightPanel")->forceActiveFocus();
        // The song that plays is above the others.
        QCOMPARE(press(Qt::Key_Down, 41), names("song", 0, 40));
        QCOMPARE(press(Qt::Key_Up, 40), names("song", 39, 0));
        // The page has the keyboard again once the lyrics hide the queue, or the panel is closed.
        library("albums", Section::Albums, many("album", 9));
        press(Qt::Key_Down, 5);
        QCOMPARE(held(), "song-5");
        key(Qt::Key_L, Qt::ControlModifier);
        QVERIFY(!item("queueList") && !outlined());
        QCOMPARE(press(Qt::Key_Down, 1), QStringList{"album-0"});
        item("closeRightPanel")->forceActiveFocus(Qt::TabFocusReason);
        key(Qt::Key_Return);
        QTRY_VERIFY(!item("rightPanel"));
        QCOMPARE(press(Qt::Key_Down, 1), QStringList{"album-0"});
    }

    // The queue moves on, or loses and gets other songs, while one of them has the keyboard. It
    // keeps it, or leaves it to the one that takes its place, and to none out of sight.
    void changingQueue() {
        open();
        QStringList ids = names("song", 0, 60);
        queue(ids);
        nav->setProperty("panel", true);
        QTRY_VERIFY(item("queueList"));
        auto *list = item("queueList");
        const auto change = [&](const std::function<void()> &edit) {
            edit();
            queue(ids);
            QCoreApplication::processEvents();
        };
        const auto scroll = [&](int by) {
            list->setProperty("contentY", list->property("contentY").toReal() + by);
            drawn(window);
        };
        const auto at = [&] { return list->property("contentY").toReal(); };
        item("rightPanel")->forceActiveFocus();
        press(Qt::Key_Down, 9);
        QCOMPARE(held(), "song-8");
        change([&] { ids = ids.sliced(2); });
        QCOMPARE(held(), "song-8");
        // Several songs leave at once, the one with the keyboard among them.
        change([&] { ids.remove(ids.indexOf("song-6"), 4); });
        QTRY_COMPARE(held(), "song-10");
        QVERIFY(outlined());
        // Songs come before it and change places, then it leaves.
        change([&] { ids.insert(2, "new"); });
        change([&] { ids.move(ids.indexOf("song-10"), 3); });
        for (const auto &[from, to] : {std::pair{1, 9}, {12, 1}, {14, 2}})
            change([&] { ids.move(from, to); });
        QCOMPARE(held(), "song-10");
        const auto after = ids[ids.indexOf("song-10") + 1];
        change([&] { ids.removeOne("song-10"); });
        QTRY_COMPARE(held(), after);
        QVERIFY(outlined());
        // The wheel took it out of sight before it played. The queue stays there, and the arrows
        // start again with the song that plays, above it, then with the first one that shows.
        press(Qt::Key_Up, 20);
        press(Qt::Key_Down, 1);
        QCOMPARE(held(), ids[1]);
        for (const int by : {250, 1200}) {
            scroll(by);
            const auto before = at();
            change([&] { ids.removeFirst(); });
            QTest::qWait(50);
            QVERIFY(held().isEmpty() && !outlined());
            QVERIFY(qAbs(at() - before) < 80);
            QCOMPARE(press(Qt::Key_Down, 1), QStringList{ids.first()});
            QVERIFY(!press(Qt::Key_Down, 1).contains("lost"));
            QVERIFY(qAbs(at() - before) < 80);
            press(Qt::Key_Up, 40);
            press(Qt::Key_Down, 1);
        }
        // The song that starts gives it to the next one.
        QCOMPARE(held(), ids[1]);
        change([&] { ids.removeFirst(); });
        QTRY_COMPARE(held(), ids[1]);
        // Others replace all the songs after the first one.
        press(Qt::Key_Down, 3);
        change([&] { ids = ids.first(2) + names("other", 0, 4); });
        QTRY_COMPARE(held(), "other-0");
        QVERIFY(outlined());
    }

    // When a song leaves the queue, the one that takes its place has the keyboard.
    void removedSong_data() {
        QTest::addColumn<bool>("demo");
        QTest::newRow("source") << false;
        QTest::newRow("demo") << true;
    }
    void removedSong() {
        QFETCH(bool, demo);
        open({1440, 900}, true, demo);
        QStringList ids = names("song", 0, 6);
        if (!demo)
            queue(ids);
        nav->setProperty("panel", true);
        QTRY_VERIFY(item("queueList"));
        auto *list = item("queueList");
        const auto count = [&] { return list->property("count").toInt(); };
        const auto remove = [&] {
            const auto song = held();
            for (int i = 0; i < 12 && window->activeFocusItem()->objectName() != "removeUpcoming";
                 ++i)
                key(Qt::Key_Tab);
            const int before = count();
            key(Qt::Key_Return);
            if (!demo) {
                QCOMPARE(source->removals.last().id, song);
                ids.removeOne(song);
                queue(ids);
            }
            QTRY_COMPARE(count(), before - 1);
        };
        item("rightPanel")->forceActiveFocus();
        const auto songs = press(Qt::Key_Down, 5).mid(1);
        press(Qt::Key_Up, 2);
        QCOMPARE(held(), songs[1]);
        const auto place = area(window->activeFocusItem());
        remove();
        QTRY_COMPARE(held(), songs[2]);
        QVERIFY(outlined());
        QCOMPARE(area(window->activeFocusItem()), place);
        // The last one gives it to the one before.
        press(Qt::Key_Down, 30);
        const auto last = held();
        press(Qt::Key_Up, 1);
        const auto before = held();
        press(Qt::Key_Down, 1);
        QCOMPARE(held(), last);
        remove();
        QTRY_COMPARE(held(), before);
        QVERIFY(outlined() && seen());
    }

    // Tab stops once in the playlists of the navigation. The arrows go through them, and Return
    // opens the one that they reached.
    void navigation() {
        open();
        QTRY_VERIFY(source->history.contains(Section::Playlists));
        source->answer(Section::Playlists, many("playlist", 60));
        auto *list = item("sidebarPlaylistList");
        QVERIFY(list);
        QTRY_COMPARE(list->property("count").toInt(), 60);
        drawn(window);
        QCOMPARE(around("navigate-home").count("playlist-0"), 1);
        QCOMPARE(around("navigate-home").filter("playlist-").size(), 1);
        for (int i = 0; i < 60 && held() != "playlist-0"; ++i)
            key(Qt::Key_Tab);
        QCOMPARE(press(Qt::Key_Down, 50), names("playlist", 1, 50));
        QCOMPARE(press(Qt::Key_Up, 45), names("playlist", 49, 5));
        // Tab comes back to the same one.
        key(Qt::Key_Tab);
        QVERIFY(held().isEmpty());
        key(Qt::Key_Backtab, Qt::ShiftModifier);
        QCOMPARE(held(), "playlist-5");
        key(Qt::Key_Return);
        QTRY_COMPARE(nav->property("page").toString(), "detail");
        QCOMPARE(nav->property("detail").toMap()["key"].toString(), "playlist-5");
        source->answer(Section::Detail, many("track", 3));
        // The list stays where the wheel left it when a playlist comes.
        list->setProperty("contentY", 900);
        source->history.remove(Section::Playlists);
        emit source->libraryChanged();
        QTRY_VERIFY(source->history.contains(Section::Playlists));
        source->answer(Section::Playlists, many("playlist", 61));
        QTRY_COMPARE(list->property("count").toInt(), 61);
        drawn(window);
        QCOMPARE(list->property("contentY").toReal(), 900.);
    }

    // The outline of a slider stands off its handle, whose colour is often close to it.
    void sliders() {
        limits = [](FakeProvider &source) { source.hasSeeking = true; };
        open({1440, 900}, true, true);
        QVERIFY(QMetaObject::invokeMethod(nav, "showTrack", Q_ARG(QVariant, nav->property("now"))));
        for (const auto *look : {"waveform", "bar"}) {
            ui->system.setPreference("progressStyle", look);
            for (const auto *name : {"trackWaveform", "progressSlider", "volumeSlider"}) {
                QTRY_VERIFY(item(name));
                auto *handle = item(name)->property("handle").value<QQuickItem *>();
                auto *ring = handle->childItems().first();
                QVERIFY(!ring->isVisible());
                item(name)->forceActiveFocus(Qt::TabFocusReason);
                QVERIFY(ring->isVisible() && handle->opacity() == 1);
                QVERIFY(area(ring).adjusted(4, 4, -4, -4).contains(area(handle)));
                for (auto *holder = ring->parentItem(); holder; holder = holder->parentItem())
                    QVERIFY2(!holder->clip() || area(holder).contains(area(ring)), name);
            }
        }
    }

    // In a text field, the arrows move the cursor.
    void fields() {
        open();
        auto *field = item("searchField");
        field->forceActiveFocus(Qt::TabFocusReason);
        for (const auto letter : {Qt::Key_A, Qt::Key_B, Qt::Key_C})
            QTest::keyClick(window, letter);
        key(Qt::Key_Left);
        key(Qt::Key_Left);
        QVERIFY(field->hasActiveFocus());
        QCOMPARE(field->property("cursorPosition").toInt(), 1);
        // The playlists are below it.
        source->answer(Section::Playlists, many("playlist", 9));
        QTRY_VERIFY(item("sidebarPlaylistList"));
        for (const auto way : {Qt::Key_Left, Qt::Key_Left, Qt::Key_Up, Qt::Key_Down}) {
            key(way);
            QVERIFY(field->hasActiveFocus());
        }
        // The songs of a playlist go on under the field that searches in them.
        visit("detail", Media{"mix", "Mix", "Owner", "", "playlist"}.view());
        QTRY_VERIFY(source->history.contains(Section::Detail));
        source->answer(Section::Detail, many("track", 60));
        QTRY_VERIFY(item("mediaRow"));
        for (int place = 500; place < 560; place += 8) {
            item("trackPage")->setProperty("contentY", place);
            drawn(window);
            key(Qt::Key_F, Qt::ControlModifier);
            field = item("listSearchField");
            QVERIFY(field);
            for (const auto way : {Qt::Key_Left, Qt::Key_Right, Qt::Key_Up}) {
                key(way);
                QVERIFY(field->hasActiveFocus());
            }
            QCOMPARE(item("trackPage")->property("contentY").toInt(), place);
        }
    }

    // A page may start with what the keyboard reaches. It then stops at its start and at its end.
    void endsOfAPage() {
        open();
        QQmlComponent page(engine.get());
        page.setData("import QtQuick\n"
                     "import QtQuick.Controls\n"
                     "import \"qrc:/ui\"\n"
                     "Flickable { id: page; anchors.fill: parent; contentHeight: 2000\n"
                     "  FocusReveal { view: page }\n"
                     "  Button { objectName: \"top\"; y: 10 }\n"
                     "  Button { objectName: \"end\"; y: 1990 - height } }",
                     QUrl());
        const std::unique_ptr<QObject> made(page.createWithInitialProperties(
            {{"parent", QVariant::fromValue(item("stage"))}}, qmlContext(window)));
        QVERIFY2(made, qPrintable(page.errorString()));
        const auto *view = qobject_cast<QQuickItem *>(made.get());
        const auto at = [&](const char *button) {
            view->findChild<QQuickItem *>(button)->forceActiveFocus(Qt::TabFocusReason);
            return view->property("contentY").toReal();
        };
        QCOMPARE(at("end"), 2000 - view->height());
        QCOMPARE(at("top"), 0.);
    }

    // Every control of the settings, in both directions.
    void settingsPage_data() {
        QTest::addColumn<QString>("section");
        for (const auto *section : {"look", "layout", "source", "services"})
            QTest::newRow(section) << section;
    }
    void settingsPage() {
        QFETCH(QString, section);
        open({939, 700}, true, true);
        visit("settings");
        QTRY_VERIFY(item("settings-" + section));
        click(item("settings-" + section));
        drawn(window);
        for (const bool back : {false, true}) {
            const auto met = around("navigate-home", back);
            QVERIFY2(met.size() < 3 && met.value(0) != "no end", qPrintable(met.join(' ')));
        }
    }

    // The fullscreen queue shows every button that Tab reaches, in both directions.
    void fullscreenQueue() {
        open({1280, 800}, true, true);
        // Some songs are over, and their name lies above them.
        auto *player = nav->property("demoPlayer").value<QObject *>();
        for (int i = 0; i < 4; ++i)
            QVERIFY(QMetaObject::invokeMethod(player, "step", Q_ARG(QVariant, 1)));
        fullscreen({1280, 800});
        const auto forward = around("immersiveQueueButton");
        QVERIFY2(forward.size() > 8, qPrintable(forward.join(' ')));
        auto backward = around("immersiveQueueButton", true);
        std::ranges::reverse(backward);
        // The songs that are over come after a scroll. Only the way back meets them.
        QCOMPARE(backward.last(forward.size()), forward);
        QVERIFY(backward.size() > forward.size());
        item("immersiveQueueList")->forceActiveFocus();
        const int count = item("immersiveQueueList")->property("count").toInt();
        const auto down = press(Qt::Key_Down, count - 1);
        QVERIFY(!down.contains("lost"));
        auto up = press(Qt::Key_Up, count - 2);
        QVERIFY(!up.contains("lost"));
        QCOMPARE(up.last(), down.first());
        // The song that takes the place of a removed one has the keyboard.
        press(Qt::Key_Down, count);
        press(Qt::Key_Up, 3);
        const auto next = press(Qt::Key_Down, 1).first();
        press(Qt::Key_Up, 1);
        QVERIFY(reach("removeUpcoming"));
        key(Qt::Key_Return);
        QTRY_COMPARE(item("immersiveQueueList")->property("count").toInt(), count - 1);
        QTRY_COMPARE(held(), next);
        QVERIFY(outlined() && seen());
        // The wheel shows the songs that are over with their name, which hides none of them.
        item("immersiveQueueList")->forceActiveFocus();
        for (int i = 0; i < 20 && !item("queueEarlier"); ++i) {
            QTest::wheelEvent(window, area(item("immersiveQueueList")).center(), {0, 120});
            drawn(window);
        }
        QVERIFY(item("queueEarlier"));
        up = press(Qt::Key_Up, count);
        QVERIFY(item("queueEarlier"));
        QVERIFY2(!up.contains("lost"), qPrintable(up.join(' ')));
    }

    // Nothing came before the first song.
    void freshFullscreenQueue() {
        open({1280, 800});
        queue(names("song", 0, 20));
        fullscreen({1280, 800});
        item("immersiveQueueList")->forceActiveFocus();
        QCOMPARE(press(Qt::Key_Down, 21), names("song", 0, 20));
        QCOMPARE(press(Qt::Key_Up, 20), names("song", 19, 0));
    }
};

QTEST_MAIN(FocusTest)
#include "focus.moc"
