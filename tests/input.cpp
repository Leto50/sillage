#include "shell.h"

// What the keys reach, and what a click leaves behind.
class InputTest : public QObject, private Shell {
    Q_OBJECT

  private slots:
    void initTestCase() { prepare("input_test"); }
    void init() { QSettings().clear(); }
    void cleanup() { close(); }

    // The search field gives the focus back to the first click anywhere else, and keeps its words.
    void searchLetsGo() {
        open();
        album();
        nav->setProperty("panel", true);
        auto *field = item("searchField"), *stage = item("stage"), *dock = item("playerDock");
        QVERIFY(field && stage && dock);
        const auto page = settled(stage), player = settled(dock), column = settled(item("sidebar"));
        const QList<std::pair<const char *, QPointF>> places{
            {"the page", {page.center().x(), page.top() + 90}},
            {"the edge of the player", {player.center().x(), player.bottom() - 4}},
            {"the navigation", {column.center().x(), column.bottom() - 120}},
            {"a button", settled(item("dockOutputs")).center()},
            {"a song", settled(item("mediaRow")).center()},
            {"the queue", settled(item("rightPanel")).center()}};
        for (const auto button : {Qt::LeftButton, Qt::RightButton})
            for (const auto &[name, place] : places) {
                click(field);
                QVERIFY2(field->hasActiveFocus(), name);
                key(Qt::Key_A, Qt::ControlModifier);
                QTest::keyClick(window, Qt::Key_A);
                QTRY_VERIFY(window->findChild<QObject *>("searchSuggestions")
                                ->property("visible")
                                .toBool());
                clickAt(place, button);
                QVERIFY2(!field->hasActiveFocus(), name);
                QTRY_VERIFY(!window->findChild<QObject *>("searchSuggestions")
                                 ->property("visible")
                                 .toBool());
                // The click can open a menu, which has the focus then.
                key(Qt::Key_Escape);
                QTRY_VERIFY2(free(), name);
            }
        QCOMPARE(field->property("text").toString(), "a");
        // A second click in the field changes nothing.
        click(field);
        click(field);
        QVERIFY(field->hasActiveFocus());
    }

    // A suggestion that plays leaves the field too, although the page stays the same.
    void suggestionLetsGo() {
        open();
        auto *field = item("searchField");
        click(field);
        QTest::keyClick(window, Qt::Key_S);
        QTRY_VERIFY(source->history.contains(Section::Search));
        source->answer(Section::Search, {{"song", "Song", "Artist", "", "track", 60}});
        QTRY_VERIFY(item("suggestion"));
        click(item("suggestion"));
        QCOMPARE(source->played, "song");
        QTRY_VERIFY(!item("suggestion"));
        QVERIFY(free());
    }

    // Without an output, a suggestion opens the list of outputs, which answers the keyboard.
    void suggestionWithoutAnOutput() {
        open({1440, 900}, false);
        key(Qt::Key_K, Qt::ControlModifier);
        QTest::keyClick(window, Qt::Key_S);
        QTRY_VERIFY(source->history.contains(Section::Search));
        source->answer(Section::Search, {{"song", "Song", "Artist", "", "track", 60}});
        QTRY_VERIFY(item("suggestion"));
        key(Qt::Key_Down);
        key(Qt::Key_Return);
        QTRY_VERIFY(menuOpen());
        QVERIFY(source->played.isEmpty());
        for (int line = 0; line < 3 && !item("output")->property("lit").toBool(); ++line)
            key(Qt::Key_Down);
        QVERIFY(item("output")->property("lit").toBool());
        key(Qt::Key_Return);
        QTRY_VERIFY(!menuOpen());
        QCOMPARE(source->played, "song");
        QCOMPARE(source->plays, 1);
        QVERIFY(free());
    }

    // Whatever is clicked works, and keeps neither the focus nor an outline.
    void clickedControls() {
        open();
        album();
        nav->setProperty("panel", true);
        for (const auto *name :
             {"volumeSlider", "volumeButton", "favoriteShortcut", "playEntity", "mediaRow",
              "mediaCredit", "goBack", "goForward", "navigate-albums", "navigate-playlists",
              "toggleQueue", "toggleLyrics", "toggleSidebar"}) {
            QTRY_VERIFY2(item(name) || QString(name) == "favoriteShortcut", name);
            if (!item(name))
                continue;
            click(item(name));
            QTRY_VERIFY2(free(), name);
        }
        visit("settings");
        for (const auto *name : {"settings-layout", "density-compact", "sidebarPosition-right",
                                 "sidebarPosition-left", "settings-look", "columnStyle-solid"}) {
            QTRY_VERIFY2(item(name), name);
            click(item(name));
            QTRY_VERIFY2(free(), name);
        }
    }

    // Tab outlines a control. Return and Space press it once, and a click anywhere ends that.
    void outlinedControls() {
        open();
        album();
        for (const auto pressed : {Qt::Key_Return, Qt::Key_Enter, Qt::Key_Space}) {
            nav->setProperty("panel", false);
            QVERIFY(reach("toggleQueue"));
            key(pressed);
            QVERIFY(nav->property("panel").toBool());
            QCOMPARE(toggles(), 0);
        }
        clickAt({item("stage")->mapToScene({}).x() + 300, 100});
        QVERIFY(free());
        // A slider has no use for Space.
        const int before = toggles();
        QVERIFY(reach("volumeSlider"));
        key(Qt::Key_Space);
        QCOMPARE(toggles(), before + 1);
    }

    // A key that stays down counts once, whatever opens under it.
    void heldKeys() {
        open();
        album();
        for (const auto held : {Qt::Key_Return, Qt::Key_Enter, Qt::Key_Space}) {
            QVERIFY(reach("mediaOverflow"));
            QTest::keyPress(window, held);
            for (int again = 0; again < 3; ++again)
                hold(held);
            QTRY_VERIFY(menuOpen());
            hold(held);
            QTest::keyRelease(window, held);
            QVERIFY(menuOpen());
            QCOMPARE(source->plays, 0);
            QCOMPARE(toggles(), 0);
            key(Qt::Key_Escape);
            QTRY_VERIFY(!menuOpen());
        }
        clickAt({item("stage")->mapToScene({}).x() + 300, 100});
        for (const bool immersive : {false, true}) {
            window->setProperty("immersive", immersive);
            QTRY_COMPARE(!!item("immersivePlayer"), immersive);
            const int before = toggles();
            QTest::keyPress(window, Qt::Key_Space);
            for (int again = 0; again < 3; ++again)
                hold(Qt::Key_Space);
            QTest::keyRelease(window, Qt::Key_Space);
            QCOMPARE(toggles(), before + 1);
        }
    }

    // A menu that the keyboard opened gives the outline back. After a click there is none.
    void outlineAfterMenu() {
        open();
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
    void outlineAfterDialog() {
        open();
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

    // The same rules over the artwork in fullscreen.
    void fullscreenKeys() {
        open();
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
};

QTEST_MAIN(InputTest)
#include "input.moc"
