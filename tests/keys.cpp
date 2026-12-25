#include "shell.h"

// The keys of the player, in the window and over the artwork, and the way back to the song that
// plays among the others.
class KeysTest : public QObject, private Shell {
    Q_OBJECT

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
    void loud(int volume) {
        speaker.volume = volume;
        emit source->outputs({speaker});
        QCoreApplication::processEvents();
    }
    // What the source was told last, as "action value".
    QString told() const {
        if (source->actions.isEmpty())
            return "nothing";
        return QMetaEnum::fromType<Action>().valueToKey(int(source->actions.last())) +
               QString(" %1").arg(source->values.last());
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
    void toTheSong() { key(Qt::Key_J, Qt::ControlModifier); }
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

  private slots:
    void initTestCase() { prepare("keys_test"); }
    void init() {
        QSettings().clear();
        now = {};
        speaker.volume = 50;
        limits = nullptr;
    }
    void cleanup() { close(); }

    // M silences the output and gives it back the level that was in use, like the button.
    void mute() {
        open();
        const auto level = [&] { return item("volumeSlider")->property("value").toInt(); };
        key(Qt::Key_M);
        QCOMPARE(told(), "Volume 0");
        QCOMPARE(level(), 0);
        key(Qt::Key_M);
        QCOMPARE(told(), "Volume 50");
        click(item("volumeButton"));
        QCOMPARE(told(), "Volume 0");
        key(Qt::Key_M);
        QCOMPARE(told(), "Volume 50");
        key(Qt::Key_M);
        click(item("volumeButton"));
        QCOMPARE(told(), "Volume 50");

        // The steps of a wheel on its way to silence do not count.
        const auto place = settled(item("volumeSlider")).center();
        for (int notch = 0; notch < 12; ++notch)
            QTest::wheelEvent(window, place, {0, -120});
        QTRY_COMPARE(told(), "Volume 0");
        for (const int late : {20, 5, 0})
            loud(late);
        const auto *volume = nav->property("volume").value<QObject *>();
        QTRY_VERIFY_WITH_TIMEOUT(volume->property("aim").toReal() < 0, 2000);
        key(Qt::Key_M);
        QCOMPARE(told(), "Volume 50");

        // Something else silenced the output.
        QTRY_VERIFY_WITH_TIMEOUT(volume->property("aim").toReal() < 0, 2000);
        loud(30);
        loud(0);
        key(Qt::Key_M);
        QCOMPARE(told(), "Volume 30");
    }

    // Each output has a level of its own, also after a silence.
    void muteTwoOutputs() {
        open();
        const Output other{"other", "Other", 20, true, {}};
        const auto choose = [&](const QString &id) {
            speaker.volume = 0;
            auto silent = other;
            silent.volume = 0;
            emit source->session.outputRequested(id);
            QCoreApplication::processEvents();
            emit source->outputs({speaker, silent});
            QCoreApplication::processEvents();
        };
        emit source->outputs({speaker, other});
        key(Qt::Key_M);
        emit source->session.outputRequested("other");
        QCoreApplication::processEvents();
        QCOMPARE(item("volumeSlider")->property("value").toInt(), 20);
        key(Qt::Key_M);
        QCOMPARE(told(), "Volume 0");
        choose("speaker");
        key(Qt::Key_M);
        QCOMPARE(told(), "Volume 50");
        choose("other");
        key(Qt::Key_M);
        QCOMPARE(told(), "Volume 20");
    }

    // The same keys in the window and over the artwork.
    void shuffleAndRepeat() {
        open();
        play(songs(1).first());
        for (const bool immersive : {false, true}) {
            if (immersive)
                fullscreen(true);
            now.shuffle = false;
            now.repeat = Repeat::Off;
            report();
            key(Qt::Key_S, Qt::ControlModifier);
            QCOMPARE(told(), "Shuffle 1");
            now.shuffle = true;
            report();
            key(Qt::Key_S, Qt::ControlModifier);
            QCOMPARE(told(), "Shuffle 0");
            for (const auto next : {Repeat::All, Repeat::One, Repeat::Off}) {
                key(Qt::Key_R, Qt::ControlModifier);
                QCOMPARE(told(), QString("RepeatMode %1").arg(int(next)));
                now.repeat = next;
                report();
            }
            key(Qt::Key_M);
            QCOMPARE(told(), "Volume 0");
            key(Qt::Key_M);
            QCOMPARE(told(), "Volume 50");
        }
    }

    // The large cover of a page leaves the player its keys.
    void besideTheCover() {
        open();
        play(songs()[250], mix());
        auto album = record();
        album.art = "qrc:/assets/art/2.jpg";
        visit("detail", album.view());
        answer(songs(8));
        QTRY_VERIFY(item("featuredCover") && item("featuredCover")->isEnabled());
        click(item("featuredCover"));
        QTRY_VERIFY(item("zoomedCover"));
        key(Qt::Key_M);
        QCOMPARE(told(), "Volume 0");
        key(Qt::Key_S, Qt::ControlModifier);
        QCOMPARE(told(), "Shuffle 1");
        toTheSong();
        QCOMPARE(subject("key"), "mix");
        QTRY_VERIFY(!item("zoomedCover"));
    }

    // The controls over the artwork come back to answer a key.
    void fullscreenAnswers() {
        open();
        play(songs(1).first());
        fullscreen(true);
        auto *scene = item("immersivePlayer");
        for (const auto &[pressed, modifiers] :
             {std::pair(Qt::Key_M, Qt::NoModifier), {Qt::Key_S, Qt::ControlModifier}}) {
            scene->setProperty("awake", false);
            key(pressed, modifiers);
            QVERIFY(scene->property("awake").toBool());
        }
    }

    // A text field keeps its letters, and nothing plays differently meanwhile.
    void textField() {
        open();
        openMix(placed(songs(3)));
        source->actions.clear();
        for (const auto *name : {"searchField", "listSearchField"}) {
            key(QString(name) == "searchField" ? Qt::Key_K : Qt::Key_F, Qt::ControlModifier);
            QTRY_VERIFY(item(name) && item(name)->hasActiveFocus());
            key(Qt::Key_M);
            key(Qt::Key_S, Qt::ControlModifier);
            key(Qt::Key_R, Qt::ControlModifier);
            QCOMPARE(item(name)->property("text").toString(), "m");
            QCOMPARE(told(), "nothing");
        }
    }

    // A key that stays down counts once.
    void held() {
        open();
        play(songs(1).first());
        for (const auto pressed : {Qt::Key_M, Qt::Key_S}) {
            const auto modifiers = pressed == Qt::Key_M ? Qt::NoModifier : Qt::ControlModifier;
            source->actions.clear();
            QTest::keyPress(window, pressed, modifiers);
            for (int again = 0; again < 3; ++again)
                QTest::simulateEvent(window, true, pressed, modifiers, {}, true);
            QTest::keyRelease(window, pressed, modifiers);
            QCoreApplication::processEvents();
            QCOMPARE(source->actions.size(), 1);
        }
    }

    // Nothing leaves for a source or an output that cannot do it, nor from behind a menu or a
    // dialog.
    void withoutEffect() {
        open();
        play(songs(1).first());
        const auto silent = [&] {
            source->actions.clear();
            key(Qt::Key_M);
            key(Qt::Key_S, Qt::ControlModifier);
            key(Qt::Key_R, Qt::ControlModifier);
            return told() == "nothing";
        };
        click(item("dockOutputs"));
        QTRY_VERIFY(menuOpen());
        QVERIFY(silent());
        key(Qt::Key_Escape);
        QTRY_VERIFY(!menuOpen());
        click(item("newPlaylist"));
        auto *dialog = window->findChild<QObject *>("playlistNaming");
        QTRY_VERIFY(dialog->property("opened").toBool());
        QVERIFY(silent());
        click(item("cancelPlaylistName"));
        QTRY_VERIFY(!dialog->property("visible").toBool());

        QVERIFY(!silent());

        close();
        limits = [](FakeProvider &source) { source.hasShuffling = source.hasRepeating = false; };
        open();
        play(songs(1).first());
        loud(-1);
        QVERIFY(silent());
    }

    void hints() {
        open();
        play(songs(1).first());
        QStringList named;
        const std::function<void(QQuickItem *)> read = [&](QQuickItem *from) {
            for (auto *child : from->childItems()) {
                named << child->property("hint").toString();
                read(child);
            }
        };
        read(item("playerDock"));
        for (const auto *hint :
             {"Mute or restore volume (M)", "Shuffle (Ctrl+S)", "Repeat (Ctrl+R)"})
            QVERIFY2(named.contains(hint), hint);
    }

    // From another page, the playlist opens with the song in its middle, however far it is.
    void playlistFromAnotherPage() {
        open();
        play(songs()[250], mix());
        visit("albums");
        const int before = visited();
        toTheSong();
        QCOMPARE(subject("key"), "mix");
        answer(placed(songs()));
        QTRY_VERIFY(row(250));
        QVERIFY(row(250)->property("current").toBool());
        QVERIFY(std::abs(offMiddle(250)) < 10);
        QCOMPARE(visited(), before + 1);
        QVERIFY(QMetaObject::invokeMethod(nav, "back", Q_ARG(QVariant, false)));
        QCOMPARE(pageName(), "albums");
    }

    // The list of the open page goes there by itself, and stops at its ends.
    void openPlaylist_data() {
        QTest::addColumn<QString>("motion");
        QTest::newRow("still") << "off";
        QTest::newRow("moving") << "full";
    }
    void openPlaylist() {
        QFETCH(QString, motion);
        open();
        ui->system.setPreference("motion", motion);
        openMix(placed(songs()));
        play(songs()[250], mix());
        const int before = visited(), asked = source->requests.size();
        for (const double from : {0., 5000., 22000.}) {
            scroll(from);
            toTheSong();
            QTRY_VERIFY(row(250) && std::abs(offMiddle(250)) < 10);
        }
        play(songs()[0], mix());
        toTheSong();
        QTRY_COMPARE(top(), 0.);
        play(songs()[399], mix());
        toTheSong();
        QTRY_VERIFY(page()->property("atYEnd").toBool());
        QVERIFY(settled(row(399)).bottom() < area(item("playerDock")).top());
        QCOMPARE(visited(), before);
        QCOMPARE(source->requests.size(), asked);
        QCOMPARE(source->plays, 0);
    }

    // The user has the last word on where the list goes.
    void scrollMeanwhile() {
        open();
        ui->system.setPreference("motion", "full");
        openMix(placed(songs()));
        play(songs()[250], mix());
        toTheSong();
        QTest::wheelEvent(window, settled(item("stage")).center(), {0, 1200});
        QTRY_VERIFY(!page()->property("moving").toBool());
        const auto place = top();
        QTest::qWait(400);
        QCOMPARE(top(), place);
        QVERIFY(!row(250) || std::abs(offMiddle(250)) > 100);
    }

    // The search stays when it shows the song, and ends otherwise.
    void outOfASearch() {
        open();
        openMix(placed(songs()));
        play(songs()[250], mix());
        const auto searching = [this] {
            return nav->property("list").value<QObject *>()->property("searching").toBool();
        };
        // The songs with this digit. There are 88 of them before the one that plays.
        find("song 2");
        QCOMPARE(ui->catalog.count(), 157);
        toTheSong();
        QVERIFY(searching());
        QCOMPARE(ui->catalog.count(), 157);
        QVERIFY(row(88) && row(88)->property("current").toBool());
        QVERIFY(std::abs(offMiddle(88)) < 10);
        // The field gives the keyboard back.
        QVERIFY(free());

        find("song 3");
        QCOMPARE(ui->catalog.count(), 157);
        toTheSong();
        QVERIFY(!searching());
        QCOMPARE(ui->catalog.count(), 400);
        QTRY_VERIFY(row(250) && std::abs(offMiddle(250)) < 10);
        QVERIFY(free());
    }

    // The page was still loading, or its answer is on its way.
    void whileItLoads() {
        open();
        play(songs()[250], mix());
        visit("detail", mix().view());
        toTheSong();
        QCOMPARE(subject("key"), "mix");
        answer(placed(songs()));
        QTRY_VERIFY(row(250) && std::abs(offMiddle(250)) < 10);
        // The user has seen it, so a refresh leaves the page where it is.
        scroll(0);
        emit source->libraryChanged();
        QCoreApplication::processEvents();
        answer(placed(songs(390)));
        QCOMPARE(ui->catalog.count(), 390);
        QCOMPARE(top(), 0.);
    }

    // The library changed behind a search that does not show the song. It comes back as it was,
    // then the source lists it again. The song is in the middle both times.
    void changedBehindASearch() {
        open();
        source->finds = {Section::Tracks};
        const auto reply = [this](const QList<Media> &rows) {
            QTRY_VERIFY(source->history.contains(Section::Tracks));
            source->answer(Section::Tracks, rows);
            drawn(window);
        };
        visit("tracks");
        reply(songs());
        play(songs()[250]);
        find("3");
        QTRY_COMPARE(source->lastQuery, "3");
        reply(songs(8));
        emit source->libraryChanged();
        reply(songs(8));
        toTheSong();
        QVERIFY(row(250) && std::abs(offMiddle(250)) < 10);
        QVERIFY(source->lastQuery.isEmpty());
        reply(songs());
        QVERIFY(row(250) && std::abs(offMiddle(250)) < 10);
    }

    // The same song comes several times. The source may tell which copy plays.
    void repeatedSong() {
        open();
        auto rows = songs();
        rows[90].key = rows[300].key = "song-9";
        openMix(placed(rows));
        play(rows[9], mix());
        toTheSong();
        QVERIFY(row(9) && std::abs(offMiddle(9)) < 10);
        now.originPlace = 301;
        report();
        toTheSong();
        QVERIFY(row(300) && std::abs(offMiddle(300)) < 10);
        // The playlist changed since.
        now.originPlace = 200;
        report();
        toTheSong();
        QVERIFY(row(9) && std::abs(offMiddle(9)) < 10);
    }

    // The numbers of a long playlist are whole, between the edge of the row and the picture.
    void longNumbers() {
        open();
        openMix(placed(songs(5000)));
        for (const QSize size : {QSize(1892, 1004), QSize(900, 580)})
            for (const auto *density : {"standard", "compact"}) {
                ui->system.setPreference("density", density);
                QVERIFY(resized(window, size));
                for (const int far : {9, 99, 999, 4990}) {
                    QMetaObject::invokeMethod(page(), "positionViewAtIndex", Q_ARG(int, far),
                                              Q_ARG(int, 1));
                    QTRY_VERIFY(row(far));
                    const auto *text = item("songNumber", row(far));
                    QCOMPARE(text->property("text").toString(), QString::number(far + 1));
                    QVERIFY(!text->property("truncated").toBool());
                    const double half = text->property("contentWidth").toDouble() / 2,
                                 middle = text->x() + text->width() / 2;
                    QVERIFY(middle - half > 3);
                    QVERIFY(middle + half + 3 < row(far)
                                                    ->property("columns")
                                                    .value<QObject *>()
                                                    ->property("coverX")
                                                    .toDouble());
                }
            }
    }

    // The page and the row know the playlist and the song by other keys than the queue does.
    void otherKeys() {
        open();
        openMix(placed(songs()));
        auto song = songs()[250];
        song.key = "library-7";
        song.aliases = {"song-250"};
        auto origin = mix();
        origin.key = "library-mix";
        origin.aliases = {"mix"};
        play(song, origin);
        const int before = visited();
        toTheSong();
        QVERIFY(row(250) && row(250)->property("current").toBool());
        QVERIFY(std::abs(offMiddle(250)) < 10);
        QCOMPARE(visited(), before);
    }

    // An album, or all tracks of an artist.
    void otherOrigins() {
        open();
        play(songs()[30], record());
        toTheSong();
        QCOMPARE(subject("key"), "record");
        answer(songs(60));
        QTRY_VERIFY(row(30) && std::abs(offMiddle(30)) < 10);

        // The page of the artist does not show the song, but the one of all their tracks does.
        play(songs()[45], person());
        visit("detail", person().view());
        answer(songs(60));
        QTRY_COMPARE(page()->objectName(), "artistPage");
        const int asked = source->requests.size();
        toTheSong();
        QTRY_COMPARE(page()->objectName(), "trackPage");
        QCOMPARE(subject("part"), "tracks");
        QTRY_VERIFY(row(45) && std::abs(offMiddle(45)) < 10);
        QCOMPARE(source->requests.size(), asked);
    }

    // The source does not tell where the music comes from: the open list if it has the song, else
    // the album of the song.
    void unknownOrigin() {
        open();
        play(songs()[250]);
        visit("tracks");
        QTRY_VERIFY(source->history.contains(Section::Tracks));
        source->answer(Section::Tracks, songs());
        QTRY_VERIFY(row(0));
        toTheSong();
        QCOMPARE(pageName(), "tracks");
        QVERIFY(std::abs(offMiddle(250)) < 10);
        visit("home");
        toTheSong();
        QCOMPARE(subject("key"), "record");
        answer(songs(300));
        QTRY_VERIFY(row(250) && std::abs(offMiddle(250)) < 10);

        // A result of the search of everything is no list to go on with.
        QVERIFY(QMetaObject::invokeMethod(nav, "submitSearch", Q_ARG(QVariant, "song")));
        QTRY_VERIFY(source->history.contains(Section::Search));
        source->answer(Section::Search, songs(8));
        play(songs()[3]);
        toTheSong();
        QCOMPARE(subject("key"), "record");

        // On the page of an artist, all of their tracks.
        visit("detail", person().view());
        source->history.clear();
        QCoreApplication::processEvents();
        source->answer(Section::Detail, songs(60));
        emit source->results(source->tickets.value(Section::Detail), songs(60), false);
        QTRY_COMPARE(ui->catalog.count(), 60);
        toTheSong();
        QCOMPARE(subject("key"), "person");
        QCOMPARE(subject("part"), "tracks");
    }

    // The song has left the playlist since it started. The album still has it.
    void goneFromTheList() {
        open();
        play(songs()[250], mix());
        toTheSong();
        answer(placed(songs(100)));
        QTRY_VERIFY(row(0));
        QCOMPARE(top(), 0.);
        toTheSong();
        QCOMPARE(subject("key"), "record");
    }

    // Without a known place, nothing is offered and the key does nothing.
    void nowhere() {
        open();
        auto stray = songs()[1];
        stray.album = {};
        play(stray);
        visit("albums");
        const auto resolved = ways();
        QCOMPARE(resolved, QStringList{"Go to song|Ctrl+I"});
        toTheSong();
        QCOMPARE(pageName(), "albums");
        // A radio station is no song.
        play({"radio", "Radio", "", "", "radio"}, mix());
        toTheSong();
        QCOMPARE(pageName(), "albums");
    }

    // The fullscreen player closes, and the song stays in the middle although the window only gets
    // its size back a little later. Once the user has scrolled, the page follows them.
    void fromFullscreen() {
        open();
        play(songs()[250], mix());
        openMix(placed(songs()));
        fullscreen(true);
        toTheSong();
        QTRY_VERIFY(!item("immersivePlayer"));
        for (const QSize size : {QSize(1440, 640), QSize(1440, 900)}) {
            QVERIFY(resized(window, size));
            QTRY_VERIFY(row(250) && std::abs(offMiddle(250)) < 10);
        }
        QTest::wheelEvent(window, settled(item("stage")).center(), {0, 1200});
        QTRY_VERIFY(!page()->property("moving").toBool());
        QVERIFY(resized(window, {1440, 640}));
        QVERIFY(!row(250) || std::abs(offMiddle(250)) > 100);

        visit("albums");
        fullscreen(true);
        toTheSong();
        QTRY_VERIFY(!item("immersivePlayer"));
        QCOMPARE(subject("key"), "mix");
    }

    // The menu of the song in the player has the same way, with its key.
    void menu() {
        open();
        play(songs()[250], mix());
        visit("albums");
        QCOMPARE(ways(),
                 QStringList({"Go to song|Ctrl+I", "Go to playlist|Ctrl+J", "Go to album|"}));
        openMix(placed(songs()));
        QCOMPARE(ways(), QStringList({"Go to song|Ctrl+I", "Show in list|Ctrl+J", "Go to album|"}));
        click(item("mediaOverflow", item("playerDock")));
        QTRY_VERIFY(item("showPlayingChoice"));
        click(item("showPlayingChoice"));
        QTRY_VERIFY(!menuOpen());
        QTRY_VERIFY(row(250) && std::abs(offMiddle(250)) < 10);
        QVERIFY(free());
        fullscreen(true);
        QCOMPARE(ways(), QStringList({"Go to song|", "Go to playlist|Ctrl+J", "Go to album|"}));
        fullscreen(false);

        play(songs()[250], person());
        QCOMPARE(ways(), QStringList({"Go to song|Ctrl+I", "Go to tracks by Person|Ctrl+J",
                                      "Go to album|"}));
        // The line of the album takes the key, and there is no second one.
        for (const auto &origin : {record(), Media()}) {
            visit("albums");
            play(songs()[250], origin);
            QCOMPARE(ways(), QStringList({"Go to song|Ctrl+I", "Go to album|Ctrl+J"}));
        }
        click(item("mediaOverflow", item("playerDock")));
        QTRY_VERIFY(item("goToAlbumChoice"));
        source->history.clear();
        click(item("goToAlbumChoice"));
        QTRY_COMPARE(subject("key"), "record");
        answer(songs(300));
        QTRY_VERIFY(row(250) && std::abs(offMiddle(250)) < 10);
        QCOMPARE(ways(), QStringList({"Go to song|Ctrl+I", "Show in list|Ctrl+J"}));

        // Another song has no such line, and no key.
        click(row(249), Qt::RightButton);
        QTRY_VERIFY(menuOpen());
        QVERIFY(!item("showPlayingChoice"));
        QCOMPARE(item("goToSongChoice")->property("note").toString(), "");
    }

    // The demo has its own player, and the same keys.
    void demo() {
        open({1440, 900}, true, true);
        visit("albums");
        const auto *volume = nav->property("volume").value<QObject *>();
        QCOMPARE(volume->property("level").toInt(), 65);
        key(Qt::Key_M);
        QCOMPARE(volume->property("level").toInt(), 0);
        key(Qt::Key_M);
        QCOMPARE(volume->property("level").toInt(), 65);
        toTheSong();
        QCOMPARE(subject("kind"), "playlist");
        QCOMPARE(ui->catalog.count(), nav->property("originSize").toInt());
        const int playing = nav->property("originPlace").toInt() - 1;
        QTRY_VERIFY(row(playing) && row(playing)->property("current").toBool());
        QVERIFY(settled(row(playing)).bottom() < area(item("playerDock")).top());
    }
};
QTEST_MAIN(KeysTest)
#include "keys.moc"
