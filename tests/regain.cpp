#include "keyboard.h"

// What has the keyboard after a menu, a dialog or fullscreen, and once what had it no longer shows.
class RegainTest : public QObject, private Keyboard {
    Q_OBJECT

    // Opens the menu of what has the keyboard, goes down to this choice and takes it.
    void choose(const QString &name) {
        key(Qt::Key_Menu);
        QTRY_VERIFY(menuOpen());
        const auto at = [this] { return window->activeFocusItem()->objectName(); };
        for (int i = 0; i < 20 && at() != name; ++i)
            key(Qt::Key_Down);
        QCOMPARE(at(), name);
        key(Qt::Key_Return);
    }

  private slots:
    void initTestCase() { prepare("regain_test"); }
    void init() {
        QSettings().clear();
        limits = {};
    }
    void cleanup() { close(); }

    // A menu that the keyboard opened gives the outline back. After a click there is none.
    void outlineAfterMenu_data() { motions(); }
    void outlineAfterMenu() {
        QFETCH(QString, motion);
        open();
        ui->system.setPreference("motion", motion);
        album();
        QVERIFY(reach("dockOutputs"));
        auto *button = window->activeFocusItem();
        key(Qt::Key_Return);
        QTRY_VERIFY(menuOpen());
        key(Qt::Key_Escape);
        QTRY_VERIFY(!menuOpen());
        QCOMPARE(window->activeFocusItem(), button);
        QVERIFY(button->property("visualFocus").toBool());
        key(Qt::Key_Space);
        QTRY_VERIFY(menuOpen());
        QCOMPARE(toggles(), 0);
        clickAt({item("stage")->mapToScene({}).x() + 300, 100});
        QTRY_VERIFY(!menuOpen());
        QTRY_VERIFY(free());

        click(button);
        QTRY_VERIFY(menuOpen());
        key(Qt::Key_Escape);
        QTRY_VERIFY(!menuOpen());
        QVERIFY(free());
    }

    // A dialog follows the same rules.
    void outlineAfterDialog_data() { motions(); }
    void outlineAfterDialog() {
        QFETCH(QString, motion);
        open();
        ui->system.setPreference("motion", motion);
        album();
        auto *dialog = window->findChild<QObject *>("playlistNaming");
        QVERIFY(dialog && reach("newPlaylist"));
        const auto closed = [&] { return !dialog->property("visible").toBool(); };
        auto *button = window->activeFocusItem();
        key(Qt::Key_Return);
        QTRY_VERIFY(dialog->property("opened").toBool());
        key(Qt::Key_Escape);
        QTRY_VERIFY(closed());
        QCOMPARE(window->activeFocusItem(), button);
        QVERIFY(button->property("visualFocus").toBool());

        // The pointer takes over inside the dialog.
        key(Qt::Key_Return);
        QTRY_VERIFY(dialog->property("opened").toBool());
        click(item("cancelPlaylistName"));
        QTRY_VERIFY(closed());
        QVERIFY(free());

        click(button);
        QTRY_VERIFY(dialog->property("opened").toBool());
        key(Qt::Key_Escape);
        QTRY_VERIFY(closed());
        QVERIFY(free());
    }

    // From the menu of a song to the list of playlists, then to the name of a new one.
    void outlineAfterTwoDialogs_data() { motions(); }
    void outlineAfterTwoDialogs() {
        QFETCH(QString, motion);
        open();
        ui->system.setPreference("motion", motion);
        album();
        const auto shown = [this](const char *name, const char *state) {
            return window->findChild<QObject *>(name)->property(state).toBool();
        };
        const auto ask = [&] {
            choose("addToPlaylistChoice");
            QTRY_VERIFY(shown("playlistChooser", "opened"));
            QTRY_COMPARE(window->activeFocusItem()->objectName(), "playlistChoices");
            key(Qt::Key_Backtab, Qt::ShiftModifier);
            QCOMPARE(window->activeFocusItem()->objectName(), "chooseNewPlaylist");
            key(Qt::Key_Return);
        };
        QVERIFY(reach("mediaRow"));
        auto *row = window->activeFocusItem();
        ask();
        QTRY_VERIFY(shown("playlistNaming", "opened"));
        key(Qt::Key_Escape);
        QTRY_VERIFY(!shown("playlistNaming", "visible"));
        QCOMPARE(window->activeFocusItem(), row);
        QVERIFY(outlined());
        // The source is lost while the list still gives way to the name. Both close, one after the
        // other.
        ask();
        QTest::qWait(40);
        source->session.connection = Connection::Offline;
        emit source->session.changed();
        QTRY_VERIFY(!shown("playlistChooser", "visible") && !shown("playlistNaming", "visible"));
        QTRY_COMPARE(nav->property("page").toString(), "settings");
        // The keys of the page work, so something in it has the keyboard, and not the window.
        const auto *stage = window->findChild<QQuickItem *>("stage");
        QTRY_VERIFY(stage == window->activeFocusItem() ||
                    stage->isAncestorOf(window->activeFocusItem()));
        QVERIFY(!outlined());
    }

    // A choice that opens another page takes the song of the menu away, also when the same list
    // shows that page. Nothing on it has the keyboard yet, and the arrows start with its first
    // song.
    void pageFromAMenu_data() { motions(); }
    void pageFromAMenu() {
        QFETCH(QString, motion);
        open();
        ui->system.setPreference("motion", motion);
        auto songs = many("track", 40);
        for (auto &song : songs)
            song.album = {"record", "Record", "album"};
        library("tracks", Section::Tracks, songs);
        press(Qt::Key_Down, 6);
        choose("goToAlbumChoice");
        QTRY_VERIFY(source->history.contains(Section::Detail));
        source->answer(Section::Detail, many("song", 30));
        drawn(window);
        QTRY_VERIFY(!menuOpen());
        quiet();
        QCOMPARE(press(Qt::Key_Down, 2), names("song", 0, 1));
    }

    // A song leaves the queue by its menu, and the queue changes while the menu still fades out.
    // The next song then has the keyboard, and none has it after a click.
    void songThatAMenuRemoves_data() { motions(); }
    void songThatAMenuRemoves() {
        QFETCH(QString, motion);
        limits = [](FakeProvider &source) { source.hasRemoval = true; };
        open();
        ui->system.setPreference("motion", motion);
        QStringList ids = names("song", 0, 9);
        queue(ids);
        nav->setProperty("panel", true);
        QTRY_VERIFY(item("queueList"));
        item("rightPanel")->forceActiveFocus();
        press(Qt::Key_Down, 4);
        const auto removed = [&](const QString &song) {
            QCOMPARE(source->removals.last().id, song);
            ids.removeOne(song);
            queue(ids);
            QTRY_VERIFY(!menuOpen());
        };
        QCOMPARE(held(), "song-3");
        choose("removeChoice");
        removed("song-3");
        QTRY_COMPARE(held(), "song-4");
        QVERIFY(outlined());
        // The next song starts to play just before the menu closes.
        key(Qt::Key_Menu);
        QTRY_VERIFY(menuOpen());
        ids.removeFirst();
        queue(ids, false);
        key(Qt::Key_Escape);
        QTRY_VERIFY(!menuOpen());
        QCOMPARE(held(), "song-4");
        QVERIFY(outlined());
        key(Qt::Key_Menu);
        QTRY_VERIFY(menuOpen());
        click(item("removeChoice"));
        removed("song-4");
        QVERIFY(free());
    }

    // The page changes behind the menu of a song or a cover. The outline comes back to the same
    // one, or to the one that has its place.
    void pageBehindAMenu_data() {
        QTest::addColumn<QString>("motion");
        QTest::addColumn<bool>("covers");
        for (const bool covers : {false, true})
            for (const auto *motion : {"off", "full"})
                QTest::addRow("%s, motion %s", covers ? "covers" : "songs", motion)
                    << motion << covers;
    }
    void pageBehindAMenu() {
        QFETCH(QString, motion);
        QFETCH(bool, covers);
        open();
        ui->system.setPreference("motion", motion);
        auto rows = many("item", 60);
        const auto section = covers ? Section::Albums : Section::Detail;
        const auto answer = [&] {
            QTRY_VERIFY(source->history.contains(section));
            source->answer(section, rows);
            drawn(window);
        };
        if (covers)
            visit("albums");
        else
            visit("detail", Media{"mix", "Mix", "Owner", "", "playlist"}.view());
        answer();
        QTRY_VERIFY(item(covers ? "albumCard" : "mediaRow"));
        QCOMPARE(press(Qt::Key_Down, 1), QStringList{"item-0"});
        while (held() != "item-5")
            QVERIFY(next() != "lost");
        const auto change = [&](const std::function<void()> &edit) {
            key(Qt::Key_Menu);
            QTRY_VERIFY(menuOpen());
            edit();
            source->history.remove(section);
            emit source->libraryChanged();
            answer();
            key(Qt::Key_Escape);
            QTRY_VERIFY(!menuOpen());
        };
        change([&] { rows.removeAt(5); });
        QTRY_COMPARE(held(), "item-6");
        QVERIFY(outlined() && seen());
        change([&] { rows.remove(0, 3); });
        QTRY_COMPARE(held(), "item-6");
        QVERIFY(outlined() && seen());
        // A line of others comes before the last one in sight, and pushes it behind the player.
        press(Qt::Key_Down, 25);
        const auto last = held();
        const auto place = std::ranges::find(rows, last, &Media::key) - rows.begin();
        change([&] {
            for (const auto &other : many("other", covers ? 5 : 1))
                rows.insert(place, other);
        });
        QTRY_COMPARE(held(), last);
        QVERIFY(outlined() && seen());
    }

    // The next playlist of navigation has the keyboard once a dialog has deleted one.
    void deletedPlaylist_data() { motions(); }
    void deletedPlaylist() {
        QFETCH(QString, motion);
        auto rows = many("playlist", 9);
        limits = [&](FakeProvider &source) {
            for (const auto &row : rows)
                source.rights[row.key] = {true, true, true};
        };
        open();
        ui->system.setPreference("motion", motion);
        QTRY_VERIFY(source->history.contains(Section::Playlists));
        source->answer(Section::Playlists, rows);
        QTRY_COMPARE(item("sidebarPlaylistList")->property("count").toInt(), 9);
        drawn(window);
        for (int i = 0; i < 60 && held() != "playlist-0"; ++i)
            key(Qt::Key_Tab);
        press(Qt::Key_Down, 3);
        choose("deletePlaylistChoice");
        auto *dialog = window->findChild<QObject *>("playlistErasing");
        QTRY_VERIFY(dialog->property("opened").toBool());
        key(Qt::Key_Tab);
        QCOMPARE(window->activeFocusItem()->objectName(), "erasePlaylist");
        key(Qt::Key_Return);
        QCOMPARE(source->edits, QStringList{"delete playlist-3"});
        QTRY_VERIFY(!dialog->property("visible").toBool());
        rows.removeAt(3);
        emit source->playlistEdited(source->edit, {}, 0);
        source->history.remove(Section::Playlists);
        emit source->libraryChanged();
        QTRY_VERIFY(source->history.contains(Section::Playlists));
        source->answer(Section::Playlists, rows);
        QTRY_COMPARE(held(), "playlist-4");
        QTRY_VERIFY(outlined());
    }

    // The songs of an artist come behind the menu of a card, and push that card out of sight.
    void cardBehindAMenu_data() { motions(); }
    void cardBehindAMenu() {
        QFETCH(QString, motion);
        open({900, 580});
        ui->system.setPreference("motion", motion);
        const auto answer = [this](int songs) {
            QTRY_VERIFY(source->history.contains(Section::Detail));
            source->answer(Section::Detail, many("track", songs));
            emit source->similarFound(source->similarTicket, many("artist", 8));
            source->history.remove(Section::Detail);
            QTRY_VERIFY(item("artistSongs") && item("peerShelf"));
            drawn(window);
        };
        visit("detail", Media{"one", "One", "", "", "artist"}.view());
        answer(1);
        while (!held().startsWith("artist-"))
            QVERIFY(press(Qt::Key_Down, 1) != QStringList{"lost"});
        const auto card = held();
        key(Qt::Key_Menu);
        QTRY_VERIFY(menuOpen());
        emit source->libraryChanged();
        answer(12);
        key(Qt::Key_Escape);
        QTRY_VERIFY(!menuOpen());
        QTRY_COMPARE(held(), card);
        QVERIFY(outlined() && seen());
    }

    // The results of a search come again behind the menu of one of them, as after a new favorite.
    void resultsBehindAMenu_data() { motions(); }
    void resultsBehindAMenu() {
        QFETCH(QString, motion);
        open();
        ui->system.setPreference("motion", motion);
        auto rows = many("track", 6) + many("artist", 4) + many("album", 4);
        const auto answer = [&] {
            QTRY_VERIFY(source->history.contains(Section::Search));
            source->answer(Section::Search, rows);
            source->history.remove(Section::Search);
            QTRY_VERIFY(item("section-album"));
            drawn(window);
        };
        key(Qt::Key_K, Qt::ControlModifier);
        QTest::keyClick(window, 'x');
        key(Qt::Key_Return);
        answer();
        auto *suggestions = window->findChild<QObject *>("searchSuggestions");
        QTRY_VERIFY(!suggestions->property("visible").toBool());
        const auto reach = [&](const QString &result) {
            while (held() != result)
                QVERIFY(press(Qt::Key_Down, 1) != QStringList{"lost"});
        };
        const auto change = [&](const std::function<void()> &edit) {
            key(Qt::Key_Menu);
            QTRY_VERIFY(menuOpen());
            edit();
            emit source->libraryChanged();
            answer();
            key(Qt::Key_Escape);
            QTRY_VERIFY(!menuOpen());
        };
        const auto liked = [&](const QString &result, int row) {
            change([&] { rows[row].favorite = true; });
            QTRY_COMPARE(held(), result);
            QVERIFY(outlined() && seen());
            QVERIFY(holder()->property("entry").toMap().value("favorite").toBool());
        };
        reach("track-1");
        liked("track-1", 1);
        reach("album-0");
        QCOMPARE(press(Qt::Key_Right, 2), names("album", 1, 2));
        liked("album-2", 12);
        // Fewer of them make other cards. None of these has the keyboard without showing it.
        change([&] { rows.remove(1, 12); });
        QTRY_VERIFY(held().isEmpty() ? !outlined() : outlined() && seen());
        QVERIFY(press(Qt::Key_Up, 1) != QStringList{"lost"});
    }

    // The same rules over the artwork in fullscreen.
    void fullscreenKeys_data() { motions(); }
    void fullscreenKeys() {
        QFETCH(QString, motion);
        open();
        ui->system.setPreference("motion", motion);
        album();
        window->setProperty("immersive", true);
        QTRY_VERIFY(item("immersivePlayer"));
        auto *scene = item("immersivePlayer");
        QTRY_COMPARE(window->activeFocusItem(), scene);
        key(Qt::Key_Space);
        QCOMPARE(toggles(), 1);
        QVERIFY(reach("immersiveOutputs"));
        key(Qt::Key_Space);
        QTRY_VERIFY(menuOpen());
        QCOMPARE(toggles(), 1);
        key(Qt::Key_Escape);
        QTRY_VERIFY(!menuOpen());
        // The controls stay while one of them has the outline.
        QVERIFY(scene->property("keyboard").toBool());
        clickAt({200, 60});
        QVERIFY(!scene->property("keyboard").toBool());
        QCOMPARE(window->activeFocusItem(), scene);
        click(item("immersiveOutputs"));
        QTRY_VERIFY(menuOpen());
        key(Qt::Key_Escape);
        QTRY_VERIFY(!menuOpen());
        key(Qt::Key_Space);
        QCOMPARE(toggles(), 2);
    }

    // Fullscreen does not give the keyboard back to a text field.
    void fullscreenFromTheField() {
        open();
        album();
        click(item("searchField"));
        key(Qt::Key_F11);
        QTRY_VERIFY(item("immersivePlayer"));
        click(item("exitImmersive"));
        QTRY_VERIFY(!item("immersivePlayer"));
        QTRY_VERIFY(free());
    }

    // What no longer shows does not keep the keyboard: a button that other pages lack, or a card
    // that has no room beside the lyrics. Space then plays or pauses, and does not press it.
    void hiddenControls() {
        limits = [](FakeProvider &source) { source.finds = {Section::Tracks}; };
        open();
        album();
        visit("home");
        QVERIFY(reach("refreshPage"));
        key(Qt::Key_Comma, Qt::ControlModifier);
        QTRY_COMPARE(nav->property("page").toString(), "settings");
        QVERIFY(!item("refreshPage") && free());
        library("tracks", Section::Tracks, many("track", 40));
        QVERIFY(item("openListSearch"));
        item("openListSearch")->forceActiveFocus(Qt::TabFocusReason);
        key(Qt::Key_Comma, Qt::ControlModifier);
        QTRY_COMPARE(nav->property("page").toString(), "settings");
        QVERIFY(!item("openListSearch") && free());

        visit("detail", Media{"one", "One", "", "", "artist"}.view());
        QTRY_VERIFY(source->history.contains(Section::Detail));
        source->answer(Section::Detail, {});
        emit source->similarFound(source->similarTicket, many("artist", 12));
        QTRY_VERIFY(item("peerShelf"));
        drawn(window);
        QCOMPARE(press(Qt::Key_Down, 1), QStringList{"artist-0"});
        press(Qt::Key_Right, 12);
        auto *last = holder();
        QVERIFY(last);
        key(Qt::Key_L, Qt::ControlModifier);
        QTRY_VERIFY(!last->isVisible());
        QVERIFY(free());
        // Tab goes on from there, and not from the top of the window.
        key(Qt::Key_Backtab, Qt::ShiftModifier);
        QVERIFY(outlined() && seen());
        QVERIFY2(held().startsWith("artist-"), qPrintable(held()));
    }
    // The same for the lyrics in fullscreen.
    void hiddenLyrics() {
        open({1440, 900}, true, true);
        QVERIFY(QMetaObject::invokeMethod(window, "enterImmersive"));
        QTRY_VERIFY(item("immersivePlayer"));
        if (!item("immersiveLines"))
            key(Qt::Key_L, Qt::ControlModifier);
        QTRY_VERIFY(item("immersiveLines"));
        item("immersiveLines")->forceActiveFocus(Qt::TabFocusReason);
        key(Qt::Key_L, Qt::ControlModifier);
        QTRY_VERIFY(!item("immersiveLines"));
        QVERIFY(window->activeFocusItem()->isVisible() && !outlined());
        const bool plays = nav->property("playing").toBool();
        key(Qt::Key_Space);
        QCOMPARE(nav->property("playing").toBool(), !plays);
    }

    // The lyrics hide until those of the next song are there. They have the keyboard again then,
    // and so do their buttons, unless there was a click meanwhile.
    void lyricsOfTheNextSong_data() {
        QTest::addColumn<QString>("name");
        for (const auto *name :
             {"lyricsList", "lyricsLater", "immersiveLines", "immersiveFocusButton"})
            QTest::newRow(name) << name;
    }
    void lyricsOfTheNextSong() {
        QFETCH(QString, name);
        const bool immersive = name.startsWith("immersive");
        open();
        album();
        // Fullscreen starts with them.
        if (immersive) {
            QVERIFY(QMetaObject::invokeMethod(window, "enterImmersive"));
            QTRY_VERIFY(item("immersivePlayer"));
        } else {
            key(Qt::Key_L, Qt::ControlModifier);
        }
        const auto sing = [this] {
            emit source->lyricsFound(
                source->lyricTickets.last(),
                LyricsFormat::fromLrc(u"[00:01]One\n[00:02]Two\n[00:03]Three"));
        };
        QTRY_COMPARE(source->lyricTickets.size(), 1);
        sing();
        QTRY_VERIFY(item(name));
        item(name)->forceActiveFocus(Qt::TabFocusReason);
        for (const auto *next : {"first", "second", "third"}) {
            const auto asked = source->lyricTickets.size();
            queue({next});
            QTRY_COMPARE(source->lyricTickets.size(), asked + 1);
            QTRY_VERIFY(!item(name));
            const int before = toggles();
            key(Qt::Key_Space);
            QCOMPARE(toggles(), before + 1);
            const bool last = next == QString("third");
            if (last)
                clickAt(immersive ? QPointF(200, 60) : area(item("lyricsPanel")).center());
            sing();
            QTRY_VERIFY(item(name));
            drawn(window);
            QCOMPARE(window->activeFocusItem()->objectName() == name, !last);
        }
    }
    // The same for a button that the next answer brings back.
    void lyricsThatFail() {
        open();
        album();
        key(Qt::Key_L, Qt::ControlModifier);
        const auto fail = [this](int asked) {
            QTRY_COMPARE(source->lyricTickets.size(), asked);
            QVERIFY(!item("lyricsRetry"));
            emit source->lyricsFailed(source->lyricTickets.last());
            QTRY_VERIFY(item("lyricsRetry"));
            drawn(window);
        };
        fail(1);
        item("lyricsRetry")->forceActiveFocus(Qt::TabFocusReason);
        for (const int asked : {2, 3}) {
            key(Qt::Key_Return);
            fail(asked);
            QCOMPARE(window->activeFocusItem(), item("lyricsRetry"));
            QVERIFY(outlined());
        }
        click(item("lyricsRetry"));
        fail(4);
        QVERIFY(!outlined() && free());
    }
};
QTEST_MAIN(RegainTest)
#include "regain.moc"
