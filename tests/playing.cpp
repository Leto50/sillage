#include "fake_provider.h"
#include "settled.h"
#include <QQmlIncubationController>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QSettings>
#include <memory>

// What a click plays, pauses or opens, with a scripted source.
class PlayingTest : public QObject {
    Q_OBJECT

    std::unique_ptr<FakeProvider> source;
    std::unique_ptr<Interface> ui;
    std::unique_ptr<QQmlApplicationEngine> engine;
    QQuickWindow *window = nullptr;
    QObject *nav = nullptr, *menu = nullptr;
    Output speaker{"speaker", "Speaker", 50, true, {}};

    void open(bool demo = false, const QSize &size = {1440, 900}) {
        source = std::make_unique<FakeProvider>();
        source->defer = source->hasPanels = source->hasSearch = source->selectable = true;
        source->hasLyrics = true;
        ui = std::make_unique<Interface>(*source);
        ui->system.setPreference("motion", "off");
        engine = std::make_unique<QQmlApplicationEngine>();
        ui->load(*engine, demo);
        QVERIFY(!engine->rootObjects().isEmpty());
        window = qobject_cast<QQuickWindow *>(engine->rootObjects().first());
        QVERIFY(window);
        window->resize(size);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        nav = window->findChild<QObject *>("navigation");
        menu = window->findChild<QObject *>("mediaMenu");
        QVERIFY(nav && menu);
        if (demo)
            return;
        ui->session.restore();
        emit source->outputs({speaker});
        emit source->session.outputRequested("speaker");
    }
    // Delegates belong to the visual tree, not to the object tree.
    QList<QQuickItem *> shown(const QString &name, QQuickItem *from = nullptr) {
        QList<QQuickItem *> items;
        for (auto *item : (from ? from : window->contentItem())->childItems()) {
            if (item->objectName() == name && item->isVisible() && item->height() > 0)
                items << item;
            items << shown(name, item);
        }
        return items;
    }
    QQuickItem *item(const QString &name, QQuickItem *from = nullptr) {
        return shown(name, from).value(0);
    }
    QQuickItem *page() {
        return window->findChild<QObject *>("pageContent")->property("item").value<QQuickItem *>();
    }
    // The row of a song in the open list. The list keeps old rows for later, so ask it.
    QQuickItem *row(const QString &key) {
        for (int index = 0; index < page()->property("count").toInt(); ++index) {
            QQuickItem *row = nullptr;
            QMetaObject::invokeMethod(page(), "itemAtIndex", Q_RETURN_ARG(QQuickItem *, row),
                                      Q_ARG(int, index));
            if (row && row->property("entry").toMap()["key"].toString() == key)
                return row;
        }
        return nullptr;
    }
    // Qt prepares the next rows of a list in the background, and reports those that never get used.
    void settle() { QTRY_COMPARE(engine->incubationController()->incubatingObjectCount(), 0); }
    void visit(const QString &name, const QVariantMap &detail = {}) {
        settle();
        QVERIFY(QMetaObject::invokeMethod(nav, "visit", Q_ARG(QVariant, name),
                                          Q_ARG(QVariant, detail), Q_ARG(QVariant, "")));
    }
    void show(const Media &media, const QList<Media> &rows) {
        visit("detail", media.view());
        QTRY_VERIFY(source->history.contains(Section::Detail));
        source->answer(Section::Detail, rows);
        QTRY_VERIFY(!nav->property("loading").toBool());
    }
    void click(QQuickItem *target, Qt::MouseButton button = Qt::LeftButton) {
        QVERIFY(target);
        QTest::mouseClick(window, button, Qt::NoModifier, settled(target).center().toPoint());
    }
    void point(QQuickItem *target) {
        QVERIFY(target);
        QTest::mouseMove(window, settled(target).center().toPoint());
    }
    // What the source reports, unlike the guess that follows a click.
    void report(const Media &song, const Media &origin = {}, Transport state = Transport::Playing,
                bool ended = false) {
        Timeline now;
        now.state = state;
        now.current = song;
        now.origin = origin;
        now.ended = ended;
        emit source->timeline(now);
        QCoreApplication::processEvents();
    }
    // How often the source was asked to start something, and to pause or resume.
    std::pair<int, int> asked() const {
        return {source->plays, int(source->actions.count(Action::Toggle))};
    }
    QString nowPlaying() const { return nav->property("now").toMap()["title"].toString(); }
    QStringList upcoming() const {
        QStringList titles;
        for (const auto &song : nav->property("next").toList())
            titles << song.toMap()["title"].toString();
        return titles;
    }

    static QList<Media> songs(int count) {
        QList<Media> rows;
        for (int i = 0; i < count; ++i)
            rows.append({"song-" + QString::number(i), "Song " + QString::number(i), "Artist", "",
                         "track", 60});
        return rows;
    }
    static Media album() {
        Media record{"record", "Record", "Artist", "", "album"};
        record.artists = {{"artist", "Artist", "artist"}};
        return record;
    }

  private slots:
    void initTestCase() {
        QCoreApplication::setOrganizationName("SillageTests");
        QCoreApplication::setApplicationName("playing_test");
        QQuickStyle::setStyle("Basic");
        qmlRegisterUncreatableType<Provider>("Sillage", 1, 0, "Source", "Enumerations");
    }
    void init() { QSettings().clear(); }
    void cleanup() {
        engine.reset();
        ui.reset();
        source.reset();
        window = nullptr;
        speaker = {"speaker", "Speaker", 50, true, {}};
        QSettings().clear();
    }

    // A song of a list goes on with the songs below it. The next click on it pauses it.
    void songOfAList() {
        open();
        visit("tracks");
        QTRY_VERIFY(source->history.contains(Section::Tracks));
        auto rows = songs(5);
        rows[3].playable = false;
        source->answer(Section::Tracks, rows);
        QTRY_COMPARE(shown("mediaRow", page()).size(), 5);
        click(row("song-1"));
        QCOMPARE(source->songs, QStringList({"song-1", "song-2", "song-4"}));
        QCOMPARE(asked(), std::pair(1, 0));

        report(rows[1]);
        QTRY_VERIFY(row("song-1")->property("current").toBool());
        click(row("song-1"));
        QCOMPARE(asked(), std::pair(1, 1));
        // The cover does the same as the rest of the row, and tells which one it is.
        point(row("song-1"));
        QTRY_VERIFY(item("trackPlayShortcut", row("song-1")));
        QCOMPARE(item("trackPlayShortcut", row("song-1"))->property("glyph").toString(), "pause");
        report(rows[1], {}, Transport::Paused);
        QTRY_COMPARE(item("trackPlayShortcut", row("song-1"))->property("glyph").toString(),
                     "play");
        click(item("trackPlayShortcut", row("song-1")));
        QCOMPARE(asked(), std::pair(1, 2));

        // A double click starts the song. Its second half does not pause it.
        QTest::mouseDClick(window, Qt::LeftButton, Qt::NoModifier,
                           settled(row("song-2")).center().toPoint());
        QCOMPARE(asked(), std::pair(2, 2));
        QCOMPARE(source->songs, QStringList({"song-2", "song-4"}));

        // Nothing goes on after the end of the queue. Its last song starts again, with the list.
        report(rows[4], {}, Transport::Paused, true);
        QTRY_VERIFY(!row("song-4")->property("current").toBool());
        click(row("song-4"));
        QCOMPARE(asked(), std::pair(3, 2));
        QCOMPARE(source->songs, QStringList{"song-4"});
    }

    // A library is much longer than what a queue needs.
    void songOfALongList() {
        open();
        visit("tracks");
        QTRY_VERIFY(source->history.contains(Section::Tracks));
        source->answer(Section::Tracks, songs(150));
        QTRY_VERIFY(row("song-0"));
        click(row("song-0"));
        QCOMPARE(source->songs.size(), 100);
        QCOMPARE(source->songs.last(), "song-99");
    }

    // An album or a playlist plays from its song on, as a whole. A search result plays alone.
    void songOfACollection() {
        open();
        const auto rows = songs(3);
        const Media list{"list", "List", "Owner", "", "playlist"};
        for (const auto &whole : {album(), list}) {
            report({"elsewhere", "Elsewhere", "Artist", "", "track", 60});
            show(whole, rows);
            QTRY_COMPARE(shown("mediaRow", page()).size(), 3);
            click(row("song-1"));
            QCOMPARE(source->played, whole.key);
            QCOMPARE(source->startedAt, "song-1");
            QVERIFY(source->songs.isEmpty());
            // The answer to a click only names what was asked, so the row waits for the source.
            report(rows[1], whole);
            QTRY_VERIFY(row("song-1")->property("current").toBool());
            const auto before = asked();
            click(row("song-1"));
            QCOMPARE(asked(), std::pair(before.first, before.second + 1));
        }
        QVERIFY(QMetaObject::invokeMethod(nav, "submitSearch", Q_ARG(QVariant, "song")));
        QTRY_VERIFY(source->history.contains(Section::Search));
        source->answer(Section::Search, rows);
        QVERIFY(QMetaObject::invokeMethod(nav, "showCategory", Q_ARG(QVariant, "track")));
        QTRY_VERIFY(row("song-2"));
        click(row("song-2"));
        QCOMPARE(source->played, "song-2");
        QVERIFY(source->startedAt.isEmpty() && source->songs.isEmpty());
    }

    // The large button of a page starts what the page shows, then pauses and resumes it.
    void mainButton() {
        open();
        const auto rows = songs(3);
        show(album(), rows);
        QTRY_VERIFY(item("playEntity", page()));
        auto *button = item("playEntity", page());
        const auto glyph = [button] { return button->property("glyph").toString(); };
        const auto width = button->width();
        QCOMPARE(glyph(), "play");
        click(button);
        QCOMPARE(source->played, "record");
        QCOMPARE(asked(), std::pair(1, 0));

        report(rows[0], album());
        QTRY_COMPARE(glyph(), "pause");
        QCOMPARE(button->property("text").toString(), "Pause");
        // The buttons beside it stay in place.
        QCOMPARE(button->width(), width);
        click(button);
        QCOMPARE(asked(), std::pair(1, 1));
        report(rows[0], album(), Transport::Paused);
        QTRY_COMPARE(glyph(), "play");
        click(button);
        QCOMPARE(asked(), std::pair(1, 2));
        QTest::mouseDClick(window, Qt::LeftButton, Qt::NoModifier,
                           settled(button).center().toPoint());
        QCOMPARE(asked(), std::pair(1, 3));

        // The source may know the album by several keys.
        auto copy = album();
        copy.key = "service-record";
        report(rows[0], copy);
        QTRY_COMPARE(glyph(), "play");
        copy.aliases = {"record"};
        report(rows[0], copy);
        QTRY_COMPARE(glyph(), "pause");

        // The song plays from elsewhere, or nothing plays any more: the button starts the album.
        report(rows[0]);
        QTRY_COMPARE(glyph(), "play");
        click(button);
        QCOMPARE(asked(), std::pair(2, 3));
        report(rows[2], album(), Transport::Paused, true);
        QTRY_COMPARE(glyph(), "play");
        click(button);
        QCOMPARE(asked(), std::pair(3, 3));
    }

    // A card opens its page. Its button plays, or pauses what plays already.
    void cards() {
        open();
        visit("albums");
        QTRY_VERIFY(source->history.contains(Section::Albums));
        auto other = album();
        other.key = "other";
        source->answer(Section::Albums, {album(), other});
        QTRY_COMPARE(shown("albumCard", page()).size(), 2);
        const auto card = [this](const char *key) -> QQuickItem * {
            for (auto *card : shown("albumCard", page()))
                if (card->property("entry").toMap()["key"].toString() == key)
                    return card;
            return nullptr;
        };
        const auto button = [&](const char *key) { return item("playShortcut", card(key)); };
        report(songs(1).first(), album());
        point(card("record"));
        QTRY_VERIFY(button("record"));
        QCOMPARE(button("record")->property("glyph").toString(), "pause");
        click(button("record"));
        QCOMPARE(asked(), std::pair(0, 1));
        point(card("other"));
        QTRY_VERIFY(button("other"));
        QCOMPARE(button("other")->property("glyph").toString(), "play");
        click(button("other"));
        QCOMPARE(source->played, "other");
        QCOMPARE(nav->property("page").toString(), "albums");
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                          settled(card("other")).topLeft().toPoint() + QPoint(30, 30));
        QTRY_COMPARE(nav->property("page").toString(), "detail");
        QCOMPARE(asked(), std::pair(1, 1));
    }

    // The title in the player leads to the page of the song. A station has no page.
    void playerTitle() {
        open();
        auto song = songs(1).first();
        song.album = {"record", "Record", "album"};
        report(song);
        const auto title = [this] {
            return item("dockTitle")->property("item").value<QQuickItem *>();
        };
        QTRY_COMPARE(title()->property("text").toString(), "Song 0");
        const auto start = [&] { return settled(title()).topLeft().toPoint() + QPoint(8, 10); };
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, start());
        QTRY_COMPARE(nav->property("page").toString(), "track");
        QCOMPARE(nav->property("detail").toMap()["key"].toString(), "song-0");
        QCOMPARE(asked(), std::pair(0, 0));

        visit("tracks");
        auto station = song;
        station.key = "station";
        station.kind = "station";
        report(station);
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, start());
        QTest::qWait(40);
        QCOMPARE(nav->property("page").toString(), "tracks");
        QCOMPARE(asked(), std::pair(0, 0));
    }

    // The queue has the switch that ends the playback after the current track.
    void stopAfterTheTrack() {
        open();
        report(songs(1).first());
        QVERIFY(QMetaObject::invokeMethod(nav, "showQueue"));
        QTRY_VERIFY(item("closeRightPanel"));
        // An output that cannot stop by itself does not offer it.
        QVERIFY(!item("panelStopAfterCurrent"));
        speaker.stopsAfterCurrent = false;
        emit source->outputs({speaker});
        QTRY_VERIFY(item("panelStopAfterCurrent"));
        click(item("panelStopAfterCurrent"));
        QCOMPARE(source->stops, QList<bool>{true});
        speaker.stopsAfterCurrent = true;
        emit source->outputs({speaker});
        QTRY_VERIFY(item("panelStopAfterCurrent")->property("active").toBool());
        click(item("panelStopAfterCurrent"));
        QCOMPARE(source->stops, (QList<bool>{true, false}));
        // The lyrics have no use for it.
        QVERIFY(QMetaObject::invokeMethod(nav, "showLyrics"));
        QTRY_VERIFY(!item("panelStopAfterCurrent"));
    }

    // The button of the queue moves aside when the column opens. A second click at the same place
    // must not find a button that changes the playback.
    void secondClickOnTheQueue() {
        open();
        speaker.stopsAfterCurrent = false;
        emit source->outputs({speaker});
        report(songs(1).first());
        for (const QSize size : {QSize(1892, 1004), QSize(939, 1004), QSize(900, 580)}) {
            QVERIFY(resized(window, size));
            for (const auto *density : {"standard", "compact"}) {
                ui->system.setPreference("density", density);
                const auto place = settled(item("toggleQueue")).center().toPoint();
                QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, place);
                QTRY_VERIFY(item("panelStopAfterCurrent"));
                settled(item("panelStopAfterCurrent"));
                QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, place);
                QVERIFY2(source->stops.isEmpty(), density);
                QCOMPARE(asked(), std::pair(0, 0));
                nav->setProperty("panel", false);
                QTRY_VERIFY(!item("closeRightPanel"));
            }
        }
    }

    // Every control has one place: the panels above the column that they open, the output beside
    // the volume, and the refresh on the only page that does not follow the library by itself.
    void onePlaceEach() {
        open();
        report(songs(1).first());
        auto *bar = item("pageToolbar"), *dock = item("playerDock");
        QVERIFY(bar && dock);
        for (const auto *name : {"home", "albums", "artists", "tracks", "playlists"}) {
            visit(name);
            QCOMPARE(!!item("refreshPage", bar), QString(name) == "home");
            QCOMPARE(shown("toggleQueue").size(), 1);
            QCOMPARE(shown("toggleLyrics").size(), 1);
            QCOMPARE(shown("dockOutputs").size(), 1);
            QVERIFY(bar->isAncestorOf(item("toggleQueue")));
            QVERIFY(dock->isAncestorOf(item("dockOutputs")));
            QCOMPARE(shown("navigate-playlists").size(), 1);
        }
        for (const auto *glyph : {"audio-lines", "mic-vocal"})
            for (const auto *button : dock->findChildren<QQuickItem *>())
                QVERIFY(button->property("glyph").toString() != glyph);
    }

    // The menu of the song that plays has no "Play now", which would drop the songs after it.
    void menuOfTheSong() {
        open();
        const auto rows = songs(2);
        report(rows[0]);
        const auto offered = [&](const QVariantMap &entry, const QVariant &place = {}) {
            QMetaObject::invokeMethod(menu, "showFor", Q_ARG(QVariant, entry),
                                      Q_ARG(QVariant, QVariant::fromValue(window->contentItem())),
                                      Q_ARG(QVariant, QPointF(40, 40)), Q_ARG(QVariant, place));
            const bool found =
                menu->findChild<QQuickItem *>("playNowChoice")->property("offered").toBool();
            QMetaObject::invokeMethod(menu, "close");
            return found;
        };
        QVERIFY(!offered(rows[0].view()));
        // In a list, the rest of the list follows it.
        QVERIFY(offered(rows[0].view(), QVariantMap{{"page", true}}));
        QVERIFY(offered(rows[1].view()));
        QVERIFY(offered(album().view()));
        // The same song may come again later in the queue.
        auto entry = rows[0].view();
        entry["id"] = "7";
        entry["place"] = "upcoming";
        QVERIFY(offered(entry));
        entry["place"] = "current";
        QVERIFY(!offered(entry));
    }

    // An album names its artist once. A song only names the artists that differ.
    void albumArtists() {
        open();
        auto rows = songs(3);
        show(album(), rows);
        const auto credits = [this](const char *key) {
            QStringList names;
            if (auto *song = row(key))
                for (auto *name : shown("mediaCredit", song))
                    names << name->property("label").toString();
            return names;
        };
        QTRY_VERIFY(row("song-0"));
        QCOMPARE(credits("song-0"), QStringList());
        rows[1].artist = "Artist, Guest";
        rows[1].artists = {{"artist", "Artist", "artist"}, {"guest", "Guest", "artist"}};
        visit("albums");
        show(album(), rows);
        QTRY_COMPARE(credits("song-1"), QStringList({"Artist", "Guest"}));
        QCOMPARE(credits("song-0"), QStringList());
        QCOMPARE(credits("song-2"), QStringList());
    }

    // A page that did not come says so, and asks again where the user looks.
    void retry() {
        open();
        visit("tracks");
        QTRY_VERIFY(source->history.contains(Section::Tracks));
        emit source->browseFailed(source->history.take(Section::Tracks).last());
        QTRY_VERIFY(item("retry", page()));
        click(item("retry", page()));
        QTRY_VERIFY(source->history.contains(Section::Tracks));
        QTRY_VERIFY(!item("retry", page()));
        const auto rows = songs(4);
        const auto first = source->history.take(Section::Tracks).last();
        emit source->results(first, rows, true);
        // The list is short, so it asks for more at once.
        QTRY_VERIFY(source->history.contains(Section::Tracks));
        QCOMPARE(source->lastOffset, 4);
        emit source->browseFailed(source->history.take(Section::Tracks).last());
        QTRY_VERIFY(item("retry", page()));
        QCOMPARE(shown("mediaRow", page()).size(), 4);
        click(item("retry", page()));
        QTRY_VERIFY(source->history.contains(Section::Tracks));
        QCOMPARE(source->lastOffset, 4);
        emit source->results(source->history.take(Section::Tracks).last(), {songs(5).last()},
                             false);
        QTRY_COMPARE(shown("mediaRow", page()).size(), 5);
        QVERIFY(!item("retry", page()));

        visit("albums");
        QTRY_VERIFY(source->history.contains(Section::Albums));
        emit source->browseFailed(source->history.take(Section::Albums).last());
        QTRY_VERIFY(item("retry", page()));
        click(item("retry", page()));
        QTRY_VERIFY(source->history.contains(Section::Albums));
        source->answer(Section::Albums, {album()});
        QTRY_COMPARE(shown("albumCard", page()).size(), 1);
        QVERIFY(!item("retry", page()));
    }

    // A list that lost its next rows waits for the user. Scrolling near its end asks for nothing.
    void retryWaitsForTheUser() {
        open();
        visit("tracks");
        QTRY_VERIFY(source->history.contains(Section::Tracks));
        const auto rows = songs(60);
        source->answer(Section::Tracks, rows, true);
        source->history.clear();
        QTRY_VERIFY(row("song-0"));
        const auto scroll = [this](qreal to) {
            page()->setProperty("contentY", to);
            QTest::qWait(20);
        };
        scroll(1200);
        QTRY_VERIFY(source->history.contains(Section::Tracks));
        QCOMPARE(source->lastOffset, 60);
        emit source->browseFailed(source->history.take(Section::Tracks).last());
        QTRY_VERIFY(nav->property("failed").toBool());
        const auto asked = source->requests.size();
        for (int step = 1; step < 6; ++step)
            scroll(1200 + 40 * step);
        QCOMPARE(source->requests.size(), asked);
        QVERIFY(QMetaObject::invokeMethod(nav, "retry"));
        QTRY_VERIFY(source->history.contains(Section::Tracks));
        QCOMPARE(source->lastOffset, 60);
        source->answer(Section::Tracks, {songs(61).last()}, false);
        QTRY_VERIFY(!nav->property("loading").toBool());

        // The whole list is asked for again when it is the refresh that failed.
        visit("albums");
        visit("tracks");
        QTRY_VERIFY(source->history.contains(Section::Tracks));
        source->answer(Section::Tracks, rows, true);
        source->history.clear();
        emit source->libraryChanged();
        QTRY_VERIFY(source->history.contains(Section::Tracks));
        QCOMPARE(source->lastOffset, 0);
        emit source->browseFailed(source->history.take(Section::Tracks).last());
        QTRY_VERIFY(nav->property("failed").toBool());
        QVERIFY(QMetaObject::invokeMethod(nav, "retry"));
        QTRY_VERIFY(source->history.contains(Section::Tracks));
        QCOMPARE(source->lastOffset, 0);
    }

    // The rows of a list may move under an open menu. The song in the menu still plays, with those
    // that follow it now.
    void listThatChangedUnderItsMenu() {
        open();
        visit("tracks");
        QTRY_VERIFY(source->history.contains(Section::Tracks));
        auto rows = songs(4);
        source->answer(Section::Tracks, rows);
        QTRY_VERIFY(row("song-1"));
        const auto playNow = [this] {
            auto *choice = menu->findChild<QQuickItem *>("playNowChoice");
            QVERIFY(choice);
            QVERIFY(QMetaObject::invokeMethod(choice, "triggered"));
            QMetaObject::invokeMethod(menu, "close");
        };
        const auto change = [&](const QList<Media> &now) {
            emit source->libraryChanged();
            QTRY_VERIFY(source->history.contains(Section::Tracks));
            source->answer(Section::Tracks, now);
            QTRY_COMPARE(ui->catalog.count(), int(now.size()));
        };
        click(row("song-1"), Qt::RightButton);
        QTRY_VERIFY(menu->property("visible").toBool());
        rows.prepend({"new", "New", "Artist", "", "track", 60});
        change(rows);
        playNow();
        QCOMPARE(source->songs, QStringList({"song-1", "song-2", "song-3"}));

        click(row("song-2"), Qt::RightButton);
        QTRY_VERIFY(menu->property("visible").toBool());
        rows.removeAt(3);
        change(rows);
        playNow();
        QCOMPARE(source->songs, QStringList{"song-2"});
    }

    // The demo has a queue of its own, which answers like the one of a source.
    void demoQueue() {
        open(true);
        visit("tracks");
        QTRY_VERIFY(shown("mediaRow", page()).size() > 3);
        const auto title = [this](int at) { return ui->catalog.at(at)["title"].toString(); };
        const auto key = [this](int at) { return ui->catalog.at(at)["key"].toString(); };
        const int count = ui->catalog.count();
        click(row(key(1)));
        QTRY_COMPARE(nowPlaying(), title(1));
        QCOMPARE(upcoming().size(), count - 2);
        QCOMPARE(upcoming().first(), title(2));
        QVERIFY(nav->property("playing").toBool());
        click(row(key(1)));
        QTRY_VERIFY(!nav->property("playing").toBool());
        QCOMPARE(nowPlaying(), title(1));

        QVERIFY(QMetaObject::invokeMethod(
            nav, "enqueue", Q_ARG(QVariant, QVariant(ui->catalog.at(0))), Q_ARG(QVariant, true)));
        QCOMPARE(upcoming().mid(0, 2), QStringList({title(0), title(2)}));
        const auto control = [this](Provider::Action action) {
            QMetaObject::invokeMethod(nav, "cmd", Q_ARG(QVariant, int(action)), Q_ARG(QVariant, 0));
        };
        control(Action::Next);
        QCOMPARE(nowPlaying(), title(0));
        control(Action::Previous);
        QCOMPARE(nowPlaying(), title(1));
        QCOMPARE(upcoming().first(), title(0));

        // An album plays from its first song, and its page can pause it.
        visit("albums");
        const auto record = ui->catalog.at(0);
        visit("detail", record);
        QTRY_VERIFY(item("playEntity", page()));
        click(item("playEntity", page()));
        QTRY_COMPARE(nowPlaying(), title(0));
        QCOMPARE(upcoming().size(), ui->catalog.count() - 1);
        QTRY_COMPARE(item("playEntity", page())->property("glyph").toString(), "pause");
        QVERIFY(source->plays == 0 && source->actions.isEmpty());
    }
};
QTEST_MAIN(PlayingTest)
#include "playing.moc"
