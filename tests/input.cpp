#include "shell.h"

// What the keys reach, what a click leaves behind, and the other gestures of a mouse.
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

    // Return leaves the search of a library before the source has answered. The keyboard waits in
    // the field for the songs found, and nothing of what the page still shows plays.
    void listSearchLetsGo() {
        open();
        source->finds = {Section::Tracks};
        const auto answer = [this](const QString &key) {
            emit source->results(source->lastTicket, {{key, key, "Artist", "", "track", 60}},
                                 false);
            drawn(window);
        };
        const auto type = [this](const QString &text) {
            for (const QChar letter : text)
                QTest::keyClick(window, letter.toLatin1());
        };
        visit("tracks");
        QTRY_COMPARE(source->requests.last(), Section::Tracks);
        answer("before");
        QTRY_VERIFY(item("mediaRow"));
        key(Qt::Key_F, Qt::ControlModifier);
        auto *field = item("listSearchField");
        QVERIFY(field && field->hasActiveFocus());
        type("found");
        for (const auto early : {Qt::Key_Return, Qt::Key_Return, Qt::Key_Down})
            key(early);
        QCOMPARE(source->lastQuery, "found");
        QVERIFY(field->hasActiveFocus());
        answer("found");
        QTRY_VERIFY(!field->hasActiveFocus());
        QCOMPARE(source->plays, 0);
        key(Qt::Key_Return);
        QCOMPARE(source->songs, QStringList{"found"});

        // The keyboard stays with a user who goes on typing, and with one who went elsewhere.
        key(Qt::Key_F, Qt::ControlModifier);
        type("a");
        key(Qt::Key_Return);
        type("b");
        answer("other");
        QVERIFY(field->hasActiveFocus());
        key(Qt::Key_Return);
        QCOMPARE(source->lastQuery, "ab");
        clickAt({item("stage")->mapToScene({}).x() + 300, 100});
        answer("late");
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
        for (const auto *name : {"settings-layout", "density-compact", "player-fixed-bottom",
                                 "player-floating-bottom", "settings-look", "columnStyle-solid"}) {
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
            // The space bar presses a button when it goes up.
            QTRY_COMPARE(menuOpen(), held != Qt::Key_Space);
            hold(held);
            QTest::keyRelease(window, held);
            QTRY_VERIFY(menuOpen());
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

    // The same on what the keyboard has reached: a song, its mark and a switch.
    void heldOnAnItem() {
        open();
        album();
        const auto press = [this](Qt::Key held, Qt::KeyboardModifiers with = {}) {
            QTest::keyPress(window, held, with);
            for (int again = 0; again < 3; ++again)
                hold(held, with);
            QTest::keyRelease(window, held, with);
            QCoreApplication::processEvents();
        };
        int before = 0;
        // The first row has the song that plays, which would pause and go on.
        for (const auto held : {Qt::Key_Return, Qt::Key_Enter, Qt::Key_Space}) {
            QVERIFY(reach("mediaRow"));
            press(held);
            QCOMPARE(source->plays + toggles(), ++before);
        }
        QCOMPARE(source->plays, 2);
        press(Qt::Key_Space, Qt::ControlModifier);
        QCOMPARE(ui->selection.marked(), 1);
        QCOMPARE(source->plays + toggles(), before);

        visit("settings");
        QTRY_VERIFY(item("settings-look"));
        click(item("settings-look"));
        QVERIFY(reach("toggle-showBackdrop"));
        auto *toggle = window->activeFocusItem();
        for (const auto held : {Qt::Key_Return, Qt::Key_Enter, Qt::Key_Space}) {
            const bool on = toggle->property("on").toBool();
            press(held);
            QCOMPARE(toggle->property("on").toBool(), !on);
        }
        // A text field still repeats its spaces.
        auto *field = item("searchField");
        click(field);
        for (int again = 0; again < 3; ++again)
            QTest::simulateEvent(window, true, Qt::Key_Space, Qt::NoModifier, " ", true);
        QCOMPARE(field->property("text").toString(), "   ");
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

    // The side buttons of a mouse go back and forward, wherever the pointer is.
    void sideButtons() {
        open();
        album();
        visit("albums");
        const auto page = [this] { return nav->property("page").toString(); };
        clickAt({700, 400}, Qt::BackButton);
        QCOMPARE(page(), "detail");
        click(item("playerControls"), Qt::BackButton);
        QCOMPARE(page(), "home");
        // There is nothing before the first page.
        clickAt({700, 400}, Qt::BackButton);
        QCOMPARE(page(), "home");
        click(item("toggleSidebar"), Qt::ForwardButton);
        QCOMPARE(page(), "detail");
        source->answer(Section::Detail, {{"song", "Song", "Artist", "", "track", 60}});
        QTRY_VERIFY(item("mediaRow"));
        click(item("mediaRow"), Qt::ForwardButton);
        QCOMPARE(page(), "albums");
        clickAt({700, 400}, Qt::ForwardButton);
        QCOMPARE(page(), "albums");
        QCOMPARE(source->plays, 0);

        // An open menu only closes.
        QTRY_VERIFY(item("dockOutputs"));
        click(item("dockOutputs"));
        QTRY_VERIFY(menuOpen());
        clickAt({700, 400}, Qt::BackButton);
        QTRY_VERIFY(!menuOpen());
        QCOMPARE(page(), "albums");
    }

    // A finger does what a click does. It has no buttons, so it opens no menu and leaves no page.
    // The list follows it from anywhere in a row, whether it is slow or quick.
    void fingers() {
        open();
        album(60);
        std::unique_ptr<QPointingDevice> screen(QTest::createTouchDevice());
        const auto touch = [&](QPointF place, int steps = 0, int step = 0) {
            auto at = place.toPoint();
            QTest::touchEvent(window, screen.get()).press(1, at);
            drawn(window);
            for (; steps > 0; --steps) {
                at.ry() -= step;
                QTest::touchEvent(window, screen.get()).move(1, at);
                drawn(window);
            }
            QTest::touchEvent(window, screen.get()).release(1, at);
            QCoreApplication::processEvents();
        };
        auto *songs =
            window->findChild<QObject *>("pageContent")->property("item").value<QQuickItem *>();
        QVERIFY(songs);
        const auto top = [&] { return songs->property("contentY").toDouble(); };
        // The song in the middle of the page, always the same one.
        const auto middle = [&] {
            QQuickItem *row = nullptr;
            songs->setProperty("contentY", 0);
            QMetaObject::invokeMethod(songs, "itemAt", Q_RETURN_ARG(QQuickItem *, row),
                                      Q_ARG(double, songs->width() / 2),
                                      Q_ARG(double, songs->height() / 2));
            return settled(row);
        };
        for (const int down : {4, 28, 52})
            for (const auto &[steps, step] : {std::pair{40, 2}, {4, 30}}) {
                const auto place = middle();
                touch({place.center().x(), place.top() + down}, steps, step);
                QVERIFY2(top() > 40, qPrintable(QString("%1, %2").arg(down).arg(step)));
                QMetaObject::invokeMethod(songs, "cancelFlick");
            }
        QCOMPARE(source->plays, 0);
        QCOMPARE(nav->property("page").toString(), "detail");

        touch(middle().center());
        QCOMPARE(source->plays, 1);
        QCOMPARE(nav->property("detail").toMap()["key"].toString(), "record");
        visit("albums");
        source->answer(Section::Albums, {{"other", "Other", "Artist", "", "album"}});
        QTRY_VERIFY(item("albumCard"));
        touch(settled(item("albumCard")).center());
        QCOMPARE(nav->property("detail").toMap()["key"].toString(), "other");
        QVERIFY(!menuOpen());
        QCOMPARE(source->plays, 1);
    }

    // The wheel changes the volume over its button and its slider. The source hears of it at a pace
    // that it can follow, and has the last word.
    void volumeWheel() {
        open();
        ui->system.setPreference("density", "standard");
        QTRY_VERIFY(item("volumeSlider") && item("volumeSlider")->isEnabled());
        auto *slider = item("volumeSlider");
        const auto overSlider = settled(slider).center();
        const auto overButton = settled(item("volumeButton")).center();
        const auto level = [&] { return slider->property("value").toInt(); };
        const auto sent = [&] { return source->values; };
        const auto turn = [&](QPointF place, int angle, Qt::ScrollPhase phase = Qt::NoScrollPhase) {
            QTest::wheelEvent(window, place, {0, angle}, {}, Qt::NoModifier, phase);
        };
        const auto report = [&](int volume) {
            speaker.volume = volume;
            emit source->outputs({speaker});
        };
        // The source has had the time to answer.
        const auto settles = [&] {
            const auto *volume = nav->property("volume").value<QObject *>();
            return QTest::qWaitFor([&] { return volume->property("aim").toReal() < 0; }, 2000);
        };
        QCOMPARE(level(), 50);
        turn(overSlider, 120);
        QCOMPARE(level(), 55);
        QCOMPARE(sent(), QList<int>{55});
        QCOMPARE(source->actions.last(), Action::Volume);
        // Finer steps add up. The latest one reaches the source a little later.
        for (int part = 0; part < 6; ++part)
            turn(overButton, -40);
        QCOMPARE(level(), 45);
        QTRY_COMPARE(sent().last(), 45);
        QVERIFY(sent().size() <= 3);
        // An answer that comes late does not pull the slider back.
        report(55);
        QCOMPARE(level(), 45);
        report(45);
        QVERIFY(settles());
        QCOMPARE(level(), 45);
        report(20);
        QTRY_COMPARE(level(), 20);
        // Fingers on a touchpad go further, for a smaller step.
        turn(overSlider, 120, Qt::ScrollUpdate);
        QCOMPARE(level(), 22);

        // The button and the slider answer at once too, even right after the wheel.
        click(item("volumeButton"));
        QCOMPARE(level(), 0);
        QCOMPARE(sent().last(), 0);
        click(item("volumeButton"));
        QCOMPARE(level(), 22);
        QCOMPARE(sent().last(), 22);

        // Another output has a level of its own.
        const Output other{"other", "Other", 70, true, {}};
        emit source->outputs({speaker, other});
        emit source->session.outputRequested("other");
        QCOMPARE(level(), 70);
        emit source->session.outputRequested("speaker");
        QCOMPARE(level(), 20);

        // It stops at both ends, and does nothing without a volume.
        const auto before = sent().size();
        for (int notch = 0; notch < 8; ++notch)
            turn(overSlider, -120);
        QCOMPARE(level(), 0);
        QTRY_COMPARE(sent().last(), 0);
        QVERIFY(sent().size() - before <= 3);
        // The last step was still on its way when the output lost its volume.
        turn(overSlider, 120);
        turn(overSlider, 120);
        const auto silent = sent().size();
        report(-1);
        QTRY_VERIFY(!slider->isEnabled());
        turn(overSlider, 120);
        QTest::qWait(150);
        QCOMPARE(sent().size(), silent);
    }
};

QTEST_MAIN(InputTest)
#include "input.moc"
