#include "song_page.h"

// The way back to a song when its source does not know where it comes from: the page where the user
// started it. The names of these pages beside the queue lead there too.
class OriginsTest : public QObject, private SongPage {
    Q_OBJECT

    // The library comes in parts of a hundred songs, for as long as the window asks for more.
    void serve(const QList<Media> &all, int parts = 99) {
        QTRY_VERIFY(source->history.contains(Section::Tracks));
        while (parts-- > 0 && source->history.remove(Section::Tracks)) {
            const int from = source->lastOffset;
            emit source->results(source->tickets.value(Section::Tracks), all.mid(from, 100),
                                 from + 100 < all.size());
            QCoreApplication::processEvents();
        }
    }
    void openLibrary(const QList<Media> &all) {
        visit("tracks");
        serve(all, 1);
        QTRY_VERIFY(row(0));
    }
    void start(int index) {
        QMetaObject::invokeMethod(page(), "positionViewAtIndex", Q_ARG(int, index), Q_ARG(int, 1));
        QTRY_VERIFY(row(index));
        click(row(index));
    }
    // The source has not answered yet.
    void silently(const std::function<void()> &starting) {
        source->blockSignals(true);
        starting();
        source->blockSignals(false);
    }
    bool inTheMiddle(int index) {
        return QTest::qWaitFor([&] { return row(index) && std::abs(offMiddle(index)) < 10; });
    }
    void search(const QString &text) {
        QVERIFY(QMetaObject::invokeMethod(nav, "submitSearch", Q_ARG(QVariant, text)));
        QTRY_VERIFY(source->history.contains(Section::Search));
        source->answer(Section::Search, songs(30));
        QTRY_VERIFY(item("mediaRow", page()));
    }
    // The name beside the queue, if any, then the place of the song there.
    QStringList origin(const char *name = "panelOrigin", const char *place = "panelPlace") {
        QStringList words;
        for (const auto *part : {name, place})
            if (auto *text = item(part))
                words << text->property("text").toString();
        return words;
    }
    void showQueue() {
        QVERIFY(QMetaObject::invokeMethod(nav, "showQueue"));
        QTRY_VERIFY(item("closeRightPanel"));
    }

  private slots:
    void initTestCase() { prepare("origins_test"); }
    void init() {
        QSettings().clear();
        now = {};
        limits = nullptr;
    }
    void cleanup() { close(); }

    // A long library loads again as far as the songs that were started, and no further.
    void fromTheLibrary() {
        open();
        const auto all = songs(1000);
        openLibrary(all);
        for (const int more : {200, 300}) {
            QVERIFY(QMetaObject::invokeMethod(nav, "fetch"));
            serve(all, 1);
            QCOMPARE(ui->catalog.count(), more);
        }
        start(250);
        QCOMPARE(source->songs.size(), 50);
        QCOMPARE(source->songs.last(), "song-299");
        for (const int at : {250, 299}) {
            play(all[at]);
            visit("home");
            QCOMPARE(ways(),
                     QStringList({"Go to song|Ctrl+I", "Go to Morceaux|Ctrl+J", "Go to album|"}));
            toTheSong();
            QCOMPARE(pageName(), "tracks");
            serve(all);
            QCOMPARE(ui->catalog.count(), 400);
            QVERIFY(inTheMiddle(at));
        }
        // The page is open, but not as far as the song.
        visit("home");
        openLibrary(all);
        const int before = visited();
        QCOMPARE(ways(), QStringList({"Go to song|Ctrl+I", "Show in list|Ctrl+J", "Go to album|"}));
        toTheSong();
        serve(all, 1);
        QCOMPARE(source->lastOffset, 100);
        // A second press meanwhile does not start over.
        toTheSong();
        QCOMPARE(source->lastOffset, 100);
        serve(all);
        QVERIFY(inTheMiddle(299));
        QCOMPARE(visited(), before);
        // This song was not started here.
        play(all[700]);
        toTheSong();
        QCOMPARE(subject("key"), "record");
    }

    // The library comes back with the search and the order that it had, whatever happened since.
    void fromASearchOfTheLibrary() {
        limits = [](FakeProvider &source) {
            source.finds = {Section::Tracks};
            source.sorts[Section::Tracks] = {Order::ByTitle, Order::ByArtist};
        };
        open();
        openLibrary(songs());
        click(item("sortBy2", page()));
        serve(songs(), 1);
        find("3");
        QTRY_COMPARE(source->lastQuery, "3");
        // None of them is among the first songs of the library.
        const auto found = songs().mid(200, 60);
        serve(found);
        start(40);
        play(found[45]);

        visit("home");
        openLibrary(songs());
        click(item("sortBy1", page()));
        serve(songs(), 1);
        toTheSong();
        const int asked = source->lastTicket;
        toTheSong();
        QCOMPARE(source->lastTicket, asked);
        QCOMPARE(source->lastQuery, "3");
        QCOMPARE(source->lastSorting.order, Order::ByArtist);
        serve(found);
        QVERIFY(inTheMiddle(45));
        QCOMPARE(item("listSearchField")->property("text").toString(), "3");
        QVERIFY(item("sortBy2", page()));
        // The whole library is still behind the search.
        key(Qt::Key_F, Qt::ControlModifier);
        key(Qt::Key_Escape);
        QTRY_VERIFY(source->lastQuery.isEmpty());
        serve(songs(), 1);
        QCOMPARE(ui->catalog.count(), 100);
    }

    // The library has another order now, and only its first songs are there.
    void sortedSince() {
        limits = [](FakeProvider &source) {
            source.finds = {Section::Tracks};
            source.sorts[Section::Tracks] = {Order::ByTitle, Order::ByArtist};
        };
        open();
        openLibrary(songs());
        QVERIFY(QMetaObject::invokeMethod(nav, "fetch"));
        serve(songs(), 1);
        start(150);
        play(songs()[150]);
        find("3");
        QTRY_COMPARE(source->lastQuery, "3");
        serve(songs().mid(300, 60));
        click(item("sortBy2", page()));
        // The rows do not have this order yet when another song starts from them.
        silently([&] { start(10); });
        QCOMPARE(source->songs.first(), "song-310");
        serve(songs().mid(200, 60));
        toTheSong();
        QVERIFY(source->lastQuery.isEmpty());
        QCOMPARE(source->lastSorting.order, Order::ByTitle);
        serve(songs());
        QVERIFY(inTheMiddle(150));
        play(songs()[310]);
        toTheSong();
        QCOMPARE(source->lastQuery, "3");
        QCOMPARE(source->lastSorting.order, Order::ByTitle);
    }

    // The library does not have the song any more. The album still does.
    void lostByTheLibrary() {
        open();
        openLibrary(songs());
        start(5);
        play(songs()[5]);
        visit("home");
        toTheSong();
        auto fewer = songs();
        fewer.removeAt(5);
        serve(fewer);
        QTRY_VERIFY(row(0));
        QCOMPARE(top(), 0.);
        toTheSong();
        QCOMPARE(subject("key"), "record");
        // The next one is still there.
        play(songs()[6]);
        toTheSong();
        QCOMPARE(pageName(), "tracks");
    }

    // The page of an artist only shows a few of their songs, so all of them open.
    void fromAnArtist() {
        open();
        visit("detail", person().view());
        answer(songs(60));
        QTRY_VERIFY(item("mediaRow", page()));
        click(item("mediaRow", page()));
        QCOMPARE(source->songs.size(), 60);
        play(songs()[45]);
        visit("home");
        QCOMPARE(ways(), QStringList({"Go to song|Ctrl+I", "Go to tracks by Person|Ctrl+J",
                                      "Go to album|"}));
        toTheSong();
        QCOMPARE(subject("key"), "person");
        QCOMPARE(subject("part"), "tracks");
        answer(songs(60));
        QVERIFY(inTheMiddle(45));
    }

    // Songs of a playlist play one by one when the user picked them, or sorted the playlist in a
    // way that its source does not know.
    void fromAPlaylist_data() {
        QTest::addColumn<bool>("picked");
        QTest::newRow("picked") << true;
        QTest::newRow("sorted") << false;
    }
    void fromAPlaylist() {
        QFETCH(bool, picked);
        open();
        openMix(placed(songs(60)));
        if (picked) {
            for (const int at : {30, 50}) {
                QMetaObject::invokeMethod(page(), "positionViewAtIndex", Q_ARG(int, at),
                                          Q_ARG(int, 1));
                QTRY_VERIFY(row(at));
                QTest::mouseClick(window, Qt::LeftButton, Qt::ControlModifier,
                                  settled(row(at)).center().toPoint());
            }
            click(row(50), Qt::RightButton);
            QTRY_VERIFY(item("playPickedChoice"));
            click(item("playPickedChoice"));
            QCOMPARE(source->songs, QStringList({"song-30", "song-50"}));
        } else {
            click(item("sortBy1", page()));
            click(item("sortBy1", page()));
            start(40);
            QCOMPARE(source->songs.size(), 20);
        }
        QVERIFY(source->rest.key.isEmpty());
        const auto last = source->songs.last();
        play(songs()[last.mid(5).toInt()]);
        visit("home");
        toTheSong();
        QCOMPARE(subject("key"), "mix");
        answer(placed(songs(60)));
        int at = 0;
        while (ui->catalog.at(at)["key"] != last)
            ++at;
        QCOMPARE(at, picked ? 50 : 59);
        QTRY_VERIFY(row(at) && row(at)->property("current").toBool());
        QVERIFY(settled(row(at)).bottom() < area(item("playerDock")).top());

        // It has another name since, then it is gone.
        QVERIFY(QMetaObject::invokeMethod(nav, "retitle", Q_ARG(QVariant, "mix"),
                                          Q_ARG(QVariant, "Evening")));
        QCOMPARE(nav->property("originName").toString(), "Evening");
        QVERIFY(QMetaObject::invokeMethod(nav, "forget", Q_ARG(QVariant, "mix")));
        QCOMPARE(pageName(), "home");
        toTheSong();
        QCOMPARE(subject("key"), "record");
    }

    // A result of the search leads back to the results, all of them or only the songs.
    void fromTheSearch() {
        open();
        search("song");
        click(item("mediaRow", page()));
        QCOMPARE(source->plays, 1);
        visit("albums");
        QCOMPARE(ways(), QStringList({"Go to song|Ctrl+I", "Go to search results|Ctrl+J"}));
        toTheSong();
        QCOMPARE(pageName(), "search");
        QCOMPARE(nav->property("query").toString(), "song");
        QTRY_VERIFY(item("mediaRow", page()));
        page()->setProperty("contentY", 40);
        toTheSong();
        QTRY_COMPARE(page()->property("contentY").toDouble(), 0.);

        QVERIFY(QMetaObject::invokeMethod(nav, "showCategory", Q_ARG(QVariant, "track")));
        QTRY_VERIFY(row(0));
        start(20);
        search("other");
        toTheSong();
        QCOMPARE(nav->property("query").toString(), "song");
        QCOMPARE(nav->property("category").toString(), "track");
        QVERIFY(inTheMiddle(20));
        QCOMPARE(source->searched, QStringList({"song", "other"}));
    }

    // Without a list to come back to, it is the album, even if the open page or the last one has
    // the song.
    void fromElsewhere() {
        open();
        openLibrary(songs());
        start(5);
        // What the source tells comes first, even if it has no page.
        play(songs()[5], {"jazz", "Jazz", "", "", "genre"});
        QCOMPARE(nav->property("originName").toString(), "Jazz");
        QVERIFY(nav->property("originPage").isNull());
        play(songs()[5]);
        for (const int at : {9, 10}) {
            silently([&] {
                QMetaObject::invokeMethod(nav, "open", Q_ARG(QVariant, songs()[at].view()),
                                          Q_ARG(QVariant, QVariant()));
            });
            QCOMPARE(source->played, songs()[at].key);
            QCOMPARE(nav->property("originName").toString(), at == 9 ? "Morceaux" : "");
            play(songs()[at]);
            QCOMPARE(nav->property("originName").toString(), "");
            visit("home");
        }
        // Another song that was in the library too, which the source adds by itself.
        play(songs()[11]);
        QCOMPARE(nav->property("originName").toString(), "");
        toTheSong();
        QCOMPARE(subject("key"), "record");
    }

    // The songs start once there is an output, and that is when their page counts.
    void withoutAnOutput() {
        open({1440, 900}, false);
        openLibrary(songs());
        start(5);
        QVERIFY(source->songs.isEmpty());
        QVERIFY(nav->property("launches").toList().isEmpty());
        QTRY_VERIFY(item("output"));
        click(item("output"));
        QTRY_COMPARE(source->songs.size(), 95);
        play(songs()[5]);
        QCOMPARE(nav->property("originName").toString(), "Morceaux");
    }

    // The name stays until the new songs play, and belongs to one connection.
    void whileTheSongsChange() {
        open();
        showQueue();
        openLibrary(songs());
        start(5);
        QCOMPARE(origin(), QStringList{"Morceaux"});
        const auto theirs = songs().mid(200, 60);
        visit("detail", person().view());
        answer(theirs);
        QTRY_VERIFY(item("mediaRow", page()));
        silently([&] { click(item("mediaRow", page())); });
        QCOMPARE(source->played, theirs[0].key);
        QCOMPARE(origin(), QStringList{"Morceaux"});
        play(theirs[0]);
        QCOMPARE(origin(), QStringList{"Person"});
        // The songs of an album are not known, and what was started before does not count for them.
        silently([&] {
            QMetaObject::invokeMethod(nav, "play", Q_ARG(QVariant, record().view()),
                                      Q_ARG(QVariant, false), Q_ARG(QVariant, QVariant()));
        });
        QCOMPARE(source->played, "record");
        QCOMPARE(origin(), QStringList{"Person"});
        play(theirs[1]);
        QCOMPARE(origin(), QStringList());

        for (const auto state : {Connection::Offline, Connection::Ready}) {
            source->session.connection = state;
            emit source->session.changed();
            QCoreApplication::processEvents();
        }
        play(theirs[0]);
        QVERIFY(nav->property("originName").toString().isEmpty());
    }

    // What the source tells comes first. The names beside the queue lead to the song, not to the
    // top of the list, in the window and in fullscreen.
    void names() {
        open();
        showQueue();
        play(songs()[1]);
        QueueItem next{songs()[251], 1, "next", "speaker", "q", true};
        emit source->queued({next});
        QTRY_VERIFY(item("mediaRow", item("queueList")));
        const auto first = [&] { return settled(item("mediaRow", item("queueList"))).top(); };
        const double alone = first();
        QCOMPARE(origin(), QStringList());
        now.originPlace = 251;
        now.originSize = 400;
        play(songs()[250], mix());
        QCOMPARE(origin(), QStringList({"Mix", "251 of 400"}));
        const auto name = settled(item("panelOrigin"));
        QVERIFY(name.top() > settled(item("panelSong")).bottom() && name.bottom() <= first());
        QVERIFY(name.width() < 60);
        click(item("panelOrigin"));
        QCOMPARE(subject("key"), "mix");
        answer(placed(songs()));
        QVERIFY(inTheMiddle(250));
        const int before = visited();
        scroll(0);
        click(item("panelOrigin"));
        QVERIFY(inTheMiddle(250));
        QCOMPARE(visited(), before);

        scroll(0);
        fullscreen(true);
        click(item("immersiveQueueButton"));
        QTRY_COMPARE(origin("queueOrigin", "queuePlace"), QStringList({"Mix", "251 of 400"}));
        click(item("queueOrigin"));
        QTRY_VERIFY(!item("immersivePlayer"));
        QVERIFY(inTheMiddle(250));

        // Without a name, the songs take their place back.
        now.originPlace = now.originSize = 0;
        play(songs()[1]);
        QCOMPARE(origin(), QStringList());
        QTRY_COMPARE(first(), alone);
    }

    // In fullscreen, the name joins the song once what played before it shows.
    void lookingBack() {
        open({1280, 800});
        openLibrary(songs());
        start(5);
        now.index = 1;
        play(songs()[5]);
        QList<QueueItem> entries;
        for (int at = 0; at < 3; ++at)
            entries << QueueItem{songs()[4 + at], at, QString::number(at), "speaker", "q"};
        emit source->queued(entries);
        fullscreen(true);
        click(item("immersiveQueueButton"));
        QTRY_COMPARE(origin("queueOrigin", "queueTitle"), QStringList({"Morceaux", "Up next"}));
        QTest::wheelEvent(window, area(item("immersiveQueueList")).center(), {0, 120});
        QTRY_VERIFY(item("queueEarlier"));
        QTRY_COMPARE(origin("queueOrigin", "queueTitle"),
                     QStringList({"Morceaux", "Continue playing"}));
        const auto line = [this](const char *name) { return settled(item(name)).center().y(); };
        QVERIFY(std::abs(line("queueOrigin") - line("queueTitle")) < 3);
    }

    void demo() {
        open({1440, 900}, true, true);
        visit("tracks");
        QTRY_VERIFY(row(7));
        click(row(7));
        visit("home");
        toTheSong();
        QCOMPARE(pageName(), "tracks");
        QTRY_VERIFY(row(7) && row(7)->property("current").toBool());
    }
};
QTEST_MAIN(OriginsTest)
#include "origins.moc"
