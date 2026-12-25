#include "shell.h"
#include <QQmlProperty>

// The order and the search of the open list, with a source that does both for its library, or
// neither.
class ListsTest : public QObject, private Shell {
    Q_OBJECT

    static constexpr auto title = Order::ByTitle, artist = Order::ByArtist, album = Order::ByAlbum,
                          time = Order::ByDuration;
    // Songs whose titles, artists and times are all in another order.
    static QList<Media> songs(int count = 6) {
        const QStringList titles{"Équinoxe",       "Arches",    "Cendres",
                                 "Dernière plage", "Belvédère", "Fugue"},
            artists{"Cassia", "Orbite", "Alma", "Cassia", "Modulor", "Alma"};
        QList<Media> rows;
        for (int at = 0; at < count; ++at) {
            Media song{"song-" + QString::number(at), titles[at % 6], artists[at % 6], "", "track",
                       100 + (at * 37) % 60};
            if (at >= 6)
                song.title += ' ' + QString::number(at);
            song.album = {"album-" + QString::number(at % 4),
                          "Album " + QString::number(9 - at % 4), "album"};
            rows << song;
        }
        return rows;
    }
    static Media mix() { return {"mix", "Mix", "Owner", "", "playlist"}; }
    // The same as the rows of a playlist.
    static QList<Media> placed(QList<Media> rows) {
        for (int at = 0; at < rows.size(); ++at) {
            rows[at].playlist = "mix";
            rows[at].entry = QString::number(at + 1);
            rows[at].number = at + 1;
        }
        return rows;
    }
    static QStringList keys(const QList<int> &places) {
        QStringList all;
        for (const int place : places)
            all << "song-" + QString::number(place);
        return all;
    }

    QQuickItem *page() {
        return window->findChild<QObject *>("pageContent")->property("item").value<QQuickItem *>();
    }
    QObject *list() { return nav->property("list").value<QObject *>(); }
    QQuickItem *field() { return item("listSearchField"); }
    QQuickItem *name(Order order) { return item("sortBy" + QString::number(int(order)), page()); }
    // The order that the names show, as "2 up". Nothing when none does.
    QString arrow() {
        QString shown;
        for (const auto order : {title, artist, album, time}) {
            if (!name(order) || !name(order)->property("used").toBool())
                continue;
            const auto glyph = item("sortArrow", name(order))->property("glyph").toString();
            shown += QString::number(int(order)) + (glyph == "chevron-up" ? " up" : " down");
        }
        return shown;
    }
    // The keys of the rows, as the page has them.
    QStringList shown() {
        QStringList all;
        for (int row = 0; row < ui->catalog.count(); ++row)
            all << ui->catalog.at(row)["key"].toString();
        return all;
    }
    QQuickItem *row(int index) {
        QQuickItem *row = nullptr;
        QMetaObject::invokeMethod(page(), "itemAtIndex", Q_RETURN_ARG(QQuickItem *, row),
                                  Q_ARG(int, index));
        return row;
    }
    // The number beside a song.
    int number(int index) { return row(index) ? row(index)->property("number").toInt() : -1; }
    void type(const QString &text) {
        for (const QChar letter : text)
            QTest::keyClick(window, letter.toLatin1());
        QCoreApplication::processEvents();
    }
    void find(const QString &text) {
        key(Qt::Key_F, Qt::ControlModifier);
        QTRY_VERIFY(field() && field()->hasActiveFocus());
        type(text);
    }
    double top() {
        return page()->property("contentY").toDouble() - page()->property("originY").toDouble();
    }
    void scroll(double offset) {
        page()->setProperty("contentY", page()->property("originY").toDouble() + offset);
        drawn(window);
    }
    void openMix(const QList<Media> &rows) {
        visit("detail", mix().view());
        QTRY_VERIFY(source->history.contains(Section::Detail));
        source->answer(Section::Detail, rows);
        QTRY_VERIFY(row(0));
    }
    // A library with a source that does everything that sources can.
    void openLibrary(const QList<Media> &rows, bool more = false) {
        open();
        source->finds = {Section::Tracks, Section::Albums, Section::Artists, Section::Playlists};
        source->sorts[Section::Tracks] = {title, artist, time};
        visit("tracks");
        QTRY_VERIFY(source->history.contains(Section::Tracks));
        reply(rows, more);
        QTRY_VERIFY(row(0));
    }
    // Answers the latest request of the library only.
    void reply(const QList<Media> &rows, bool more = false, Section section = Section::Tracks) {
        const int ticket = source->tickets.value(section);
        source->history.remove(section);
        emit source->results(ticket, rows, more);
        QCoreApplication::processEvents();
    }
    bool waits(Section section = Section::Tracks) { return source->history.contains(section); }
    // Something else plays, so the button of the page starts it again.
    void playElsewhere() {
        Timeline now;
        now.state = Transport::Playing;
        now.current = {"elsewhere", "Elsewhere", "Artist", "", "track", 60};
        emit source->timeline(now);
        QCoreApplication::processEvents();
    }

  private slots:
    void initTestCase() { prepare("lists_test"); }
    void init() { QSettings().clear(); }
    void cleanup() { close(); }

    // The source sorts its library. The arrow answers at once, and the rows change where they are.
    void library() {
        openLibrary(songs(), true);
        QCOMPARE(source->lastSorting, (Sorting{title, false}));
        QCOMPARE(arrow(), "1 up");
        QVERIFY(!row(0)->property("number").toInt());
        auto *first = row(0);
        QSignalSpy inserted(&ui->catalog, &Catalog::rowsInserted),
            removed(&ui->catalog, &Catalog::rowsRemoved);
        click(name(artist));
        QCOMPARE(arrow(), "2 up");
        QCOMPARE(source->lastSorting, (Sorting{artist, false}));
        QCOMPARE(source->lastOffset, 0);
        QCOMPARE(shown(), keys({0, 1, 2, 3, 4, 5}));
        auto sorted = songs();
        std::ranges::reverse(sorted);
        reply(sorted, true);
        QCOMPARE(shown(), keys({5, 4, 3, 2, 1, 0}));
        QCOMPARE(row(0), first);
        QVERIFY(inserted.isEmpty() && removed.isEmpty());
        // The next rows come in the same order.
        source->history.clear();
        QVERIFY(QMetaObject::invokeMethod(nav, "fetch"));
        QCOMPARE(source->lastOffset, 6);
        QCOMPARE(source->lastSorting, (Sorting{artist, false}));
        reply(songs(8).sliced(6), true);
        QCOMPARE(ui->catalog.count(), 8);

        // A library has no order of its own, so the third click sorts again.
        click(name(artist));
        QCOMPARE(arrow(), "2 down");
        QCOMPARE(source->lastSorting, (Sorting{artist, true}));
        reply(songs());
        click(name(artist));
        QCOMPARE(arrow(), "2 up");
        reply(songs());

        // What the source cannot do is not offered.
        QVERIFY(!name(album)->isEnabled());
        const auto before = source->requests.size();
        click(name(album));
        QCOMPARE(source->requests.size(), before);
        QCOMPARE(arrow(), "2 up");
    }

    // The order goes back to the one of the rows when the source does not answer.
    void refusedOrder() {
        openLibrary(songs());
        click(name(time));
        QCOMPARE(arrow(), "4 up");
        emit source->browseFailed(source->tickets.value(Section::Tracks));
        QTRY_COMPARE(arrow(), "1 up");
        QCOMPARE(shown(), keys({0, 1, 2, 3, 4, 5}));
        // So does the next visit.
        visit("home");
        visit("tracks");
        QCOMPARE(source->lastSorting, (Sorting{title, false}));
        reply(songs());
        QCOMPARE(arrow(), "1 up");
        click(name(time));
        reply(songs());
        QCOMPARE(arrow(), "4 up");
    }

    // A source that neither sorts nor searches: the names are plain, and Ctrl+F searches
    // everything.
    void withoutSupport() {
        open();
        visit("tracks");
        QTRY_VERIFY(waits());
        reply(songs());
        QTRY_VERIFY(row(0));
        QCOMPARE(source->lastSorting, (Sorting{Order::AsListed, false}));
        QCOMPARE(arrow(), "");
        for (const auto order : {title, artist, album, time})
            QVERIFY(!name(order)->isEnabled());
        QVERIFY(!item("openListSearch"));
        key(Qt::Key_F, Qt::ControlModifier);
        QTRY_COMPARE(window->activeFocusItem(), item("searchField"));
        // Sillage holds a playlist whole, so it does both there.
        openMix(placed(songs()));
        QVERIFY(name(title)->isEnabled() && item("openListSearch"));
        for (const auto *place : {"home", "settings"}) {
            visit(place);
            QVERIFY(!item("openListSearch"));
        }
    }

    // A playlist gets its own order back with the third click, and its numbers never change.
    void playlistOrder() {
        open();
        openMix(placed(songs()));
        QCOMPARE(arrow(), "");
        const int asked = source->requests.size();
        click(name(title));
        QCOMPARE(shown(), keys({1, 4, 2, 3, 0, 5}));
        QCOMPARE(arrow(), "1 up");
        QTRY_COMPARE(number(0), 2);
        QCOMPARE(number(4), 1);
        click(name(title));
        QCOMPARE(shown(), keys({5, 0, 3, 2, 4, 1}));
        QCOMPARE(arrow(), "1 down");
        click(name(title));
        QCOMPARE(shown(), keys({0, 1, 2, 3, 4, 5}));
        QCOMPARE(arrow(), "");
        QCOMPARE(number(0), 1);
        // The songs that tie keep the order of the playlist, and another column starts upwards.
        click(name(artist));
        QCOMPARE(shown(), keys({2, 5, 0, 3, 4, 1}));
        click(name(album));
        QCOMPARE(shown(), keys({3, 2, 1, 5, 0, 4}));
        QCOMPARE(arrow(), "3 up");
        QCOMPARE(source->requests.size(), asked);
    }

    // Tab reaches the names, and the keys do what a click does.
    void namesFromTheKeyboard() {
        open();
        openMix(placed(songs()));
        QVERIFY(reach("sortBy1"));
        key(Qt::Key_Return);
        QCOMPARE(arrow(), "1 up");
        hold(Qt::Key_Return);
        QCOMPARE(arrow(), "1 up");
        key(Qt::Key_Space);
        QCOMPARE(arrow(), "1 down");
        QCOMPARE(QQmlProperty::read(name(title), "Accessible.description", qmlContext(name(title)))
                     .toString(),
                 "Descending");
        key(Qt::Key_Tab);
        QCOMPARE(window->activeFocusItem(), name(artist));
        // A click does not leave the focus there.
        click(name(time));
        QVERIFY(free());
    }

    // What plays after a song is what the list shows after it.
    void playlistOfAnotherSource() {
        open();
        openMix(placed(songs()));
        click(row(2));
        QCOMPARE(source->played, "mix");
        QCOMPARE(source->startedAt, "song-2");
        click(name(title));
        click(row(1));
        // This source cannot play the playlist in that order, so it gets the songs.
        QCOMPARE(source->songs, keys({4, 2, 3, 0, 5}));
        QVERIFY(source->rest.key.isEmpty());
        // So does the main button, from the first song on.
        click(item("playEntity", page()));
        QCOMPARE(source->songs, keys({1, 4, 2, 3, 0, 5}));
        click(item("shuffleEntity", page()));
        QCOMPARE(source->played, "mix");
        QVERIFY(source->songs.isEmpty());
        click(name(title));
        click(name(title));
        playElsewhere();
        const int plays = source->plays;
        click(item("playEntity", page()));
        QCOMPARE(source->plays, plays + 1);
        QCOMPARE(source->played, "mix");
        QVERIFY(source->songs.isEmpty() && source->startedAt.isEmpty());
        // A radio among the songs plays alone, whatever the order.
        visit("home");
        openMix(placed(songs(2) + QList{Media{"radio", "Brume", "", "", "radio"}}));
        click(name(title));
        QCOMPARE(shown(), QStringList({"song-1", "radio", "song-0"}));
        click(row(1));
        QCOMPARE(source->played, "radio");
        QVERIFY(source->songs.isEmpty());
    }

    // A source that sorts playlists goes on with them by itself. Its order is the one that shows.
    void playlistOfASortingSource() {
        open();
        source->sorts[Section::Detail] = {title, artist, album, time};
        const auto rows = placed(songs());
        openMix(rows);
        source->history.clear();
        click(name(title));
        QCOMPARE(shown(), keys({1, 4, 2, 3, 0, 5}));
        QVERIFY(waits(Section::Detail));
        QCOMPARE(source->lastSorting, (Sorting{title, false}));
        // It has not answered yet, so the songs play one by one.
        click(row(3));
        QCOMPARE(source->songs, keys({3, 0, 5}));
        QVERIFY(source->rest.key.isEmpty());
        // It puts an accent after the other letters.
        reply({rows[1], rows[4], rows[2], rows[3], rows[5], rows[0]}, false, Section::Detail);
        QCOMPARE(shown(), keys({1, 4, 2, 3, 5, 0}));
        playElsewhere();
        click(row(3));
        QVERIFY(source->songs.isEmpty());
        QCOMPARE(source->rest.key, "mix");
        QCOMPARE(source->rest.start, "song-3");
        QCOMPARE(source->rest.sorting, (Sorting{title, false}));
        playElsewhere();
        click(item("playEntity", page()));
        QCOMPARE(source->rest.start, "song-1");

        // The playlist changed since. Its answer is about another list, and Sillage keeps its own.
        click(name(time));
        reply(rows.first(4), false, Section::Detail);
        QCOMPARE(ui->catalog.count(), 6);
        click(row(0));
        QVERIFY(source->rest.key.isEmpty());
        QCOMPARE(source->songs.size(), 6);
        // Its own order needs no answer.
        source->history.clear();
        click(name(time));
        click(name(time));
        QCOMPARE(arrow(), "");
        playElsewhere();
        click(row(0));
        QCOMPARE(source->rest.key, "mix");
        QCOMPARE(source->rest.start, "song-0");
        QCOMPARE(source->rest.sorting, (Sorting{Order::AsListed, false}));
    }

    // The songs found play first, then the playlist goes on after the last one of them.
    void searchInAPlaylist() {
        open();
        openMix(placed(songs()));
        find("ALMA");
        QCOMPARE(shown(), keys({2, 5}));
        QTRY_COMPARE(number(0), 3);
        QCOMPARE(number(1), 6);
        click(row(0));
        QCOMPARE(source->songs, keys({2}));
        QCOMPARE(source->rest.key, "mix");
        QCOMPARE(source->rest.start, "song-5");
        // The field stays with its words while the user does something else.
        QVERIFY(field() && !field()->hasActiveFocus());
        QCOMPARE(field()->property("text").toString(), "ALMA");
        QVERIFY(free());

        key(Qt::Key_F, Qt::ControlModifier);
        QVERIFY(field()->hasActiveFocus());
        // Its words are selected, so that the next ones replace them.
        type("cassia plage");
        QCOMPARE(shown(), keys({3}));
        click(row(0));
        QVERIFY(source->songs.isEmpty());
        QCOMPARE(source->rest.start, "song-3");
        key(Qt::Key_F, Qt::ControlModifier);
        type("nowhere");
        QVERIFY(shown().isEmpty());
        // The page keeps its columns, and the main button plays the playlist.
        QVERIFY(name(title));
        QVERIFY(item("playEntity", page())->isEnabled());
        key(Qt::Key_Escape);
        QCOMPARE(shown(), keys({0, 1, 2, 3, 4, 5}));
        QTRY_VERIFY(!field());
        QVERIFY(free());
    }

    // Escape brings the list back where it was, and the first song found is always in view.
    void placeOfASearch() {
        open();
        openMix(placed(songs(300)));
        for (const double start : {0.0, 9000.0}) {
            scroll(start);
            const auto before = top();
            find("cendres 2");
            drawn(window);
            QVERIFY(ui->catalog.count() > 10);
            const auto place = settled(row(0)).top();
            const auto bar = area(item("pageToolbar")).bottom();
            QVERIFY(place >= bar && place < window->height() / 2);
            // Fewer songs do not move the first one.
            type("0");
            QTRY_VERIFY(ui->catalog.count() < 10);
            QCOMPARE(settled(row(0)).top(), place);
            key(Qt::Key_Escape);
            QCOMPARE(ui->catalog.count(), 300);
            QCOMPARE(top(), before);
        }
        // The panel closes with the next Escape only.
        nav->setProperty("panel", true);
        find("a");
        key(Qt::Key_Escape);
        QVERIFY(nav->property("panel").toBool() && !list()->property("searching").toBool());
        key(Qt::Key_Escape);
        QVERIFY(!nav->property("panel").toBool());
    }

    // The keys go from the field to the songs found.
    void searchFromTheKeyboard() {
        open();
        openMix(placed(songs()));
        find("alma");
        key(Qt::Key_Down);
        QVERIFY(!field()->hasActiveFocus());
        QCOMPARE(page()->property("currentIndex").toInt(), 0);
        key(Qt::Key_Down);
        QCOMPARE(page()->property("currentIndex").toInt(), 1);
        key(Qt::Key_Return);
        QCOMPARE(source->rest.start, "song-5");
        QCOMPARE(toggles(), 0);
        key(Qt::Key_Escape);
        QCOMPARE(ui->catalog.count(), 6);
        // Return leaves the field too. Nothing found leaves the focus there.
        find("orbite");
        key(Qt::Key_Return);
        key(Qt::Key_Return);
        QCOMPARE(source->rest.start, "song-1");
        find("nowhere");
        key(Qt::Key_Return);
        QVERIFY(field()->hasActiveFocus());
    }

    // The button opens the field and the same place closes it. An empty field closes by itself.
    void searchFromTheMouse() {
        open();
        openMix(placed(songs()));
        const auto place = settled(item("openListSearch")).center();
        clickAt(place);
        QVERIFY(field() && field()->hasActiveFocus());
        type("alma");
        QCOMPARE(ui->catalog.count(), 2);
        settled(item("closeListSearch"));
        clickAt(place);
        QVERIFY(!field());
        QCOMPARE(ui->catalog.count(), 6);
        QVERIFY(free());
        settled(item("openListSearch"));
        clickAt(place);
        QVERIFY(field());
        // Beside the songs, where nothing answers.
        clickAt({area(page()).left() + 4, area(page()).center().y()});
        QTRY_VERIFY(!field());
        QVERIFY(free());
    }

    // The field has room in every window, with and without the panel that covers a part of the
    // page.
    void roomForTheField() {
        open();
        openMix(placed(songs()));
        for (const QSize size : {QSize(1892, 1004), QSize(939, 1004), QSize(900, 580)}) {
            QVERIFY(resized(window, size));
            for (const bool panel : {false, true}) {
                nav->setProperty("panel", panel);
                drawn(window);
                QVERIFY(item("goBack"));
                key(Qt::Key_F, Qt::ControlModifier);
                QTRY_VERIFY(field());
                settled(item("closeListSearch"));
                const auto text =
                    field()->mapRectToScene({0, 0, field()->width(), field()->height()});
                QVERIFY2(text.width() > 100, qPrintable(QString::number(text.width())));
                for (const auto *other : {"goForward", "toggleQueue"})
                    if (auto *button = item(other))
                        QVERIFY(!area(button).intersects(text));
                QVERIFY(text.left() > area(page()).left());
                key(Qt::Key_Escape);
                QTRY_VERIFY(item("goBack"));
            }
        }
    }

    // The source searches its library once the user stops typing, and the page stays behind it.
    void searchInTheLibrary() {
        openLibrary(songs(120), true);
        scroll(1200);
        source->history.clear();
        const auto before = top();
        const int asked = source->requests.size();
        find("alma");
        QCOMPARE(source->requests.size(), asked);
        QTRY_COMPARE(source->requests.size(), asked + 1);
        QCOMPARE(source->lastQuery, "alma");
        QCOMPARE(source->lastSorting, (Sorting{title, false}));
        QCOMPARE(ui->catalog.count(), 120);
        reply(songs(6).sliced(4), true);
        QCOMPARE(shown(), keys({4, 5}));
        // The rest of what it found, then the same in another order.
        QVERIFY(QMetaObject::invokeMethod(nav, "fetch"));
        QCOMPARE(source->lastOffset, 2);
        QCOMPARE(source->lastQuery, "alma");
        reply(songs(4).sliced(3));
        QCOMPARE(shown(), keys({4, 5, 3}));
        click(row(1));
        QCOMPARE(source->songs, keys({5, 3}));
        const int found = source->requests.size();
        key(Qt::Key_Escape);
        QCOMPARE(ui->catalog.count(), 120);
        QCOMPARE(top(), before);
        QCOMPARE(source->requests.size(), found);
        // The list goes on from there.
        QVERIFY(QMetaObject::invokeMethod(nav, "fetch"));
        QCOMPARE(source->lastOffset, 120);
        QVERIFY(source->lastQuery.isEmpty());
        reply({});

        // What the user types while the source looks for something else is not mixed with it.
        find("al");
        QTRY_COMPARE(source->lastQuery, "al");
        const int late = source->lastTicket;
        type("bum");
        QTRY_COMPARE(source->lastQuery, "album");
        emit source->results(late, songs(1), false);
        QCOMPARE(ui->catalog.count(), 120);
        reply({});
        QCOMPARE(ui->catalog.count(), 0);
        // A search that ends before its answer leaves nothing behind.
        key(Qt::Key_F, Qt::ControlModifier);
        type("late");
        QTRY_COMPARE(source->lastQuery, "late");
        key(Qt::Key_Escape);
        QCOMPARE(ui->catalog.count(), 120);
        reply(songs(1));
        QCOMPARE(ui->catalog.count(), 120);
        QVERIFY(!nav->property("loading").toBool());
    }

    // The library or its order changed while a search was in front of it.
    void changesBehindASearch() {
        openLibrary(songs());
        find("alma");
        QTRY_COMPARE(source->lastQuery, "alma");
        reply(songs(2));
        source->history.clear();
        emit source->libraryChanged();
        QTRY_VERIFY(waits());
        QCOMPARE(source->lastQuery, "alma");
        reply(songs(3));
        QCOMPARE(ui->catalog.count(), 3);
        key(Qt::Key_Escape);
        QVERIFY(source->lastQuery.isEmpty());
        QCOMPARE(ui->catalog.count(), 6);
        reply(songs(7));
        QCOMPARE(ui->catalog.count(), 7);

        find("alma");
        QTRY_COMPARE(source->lastQuery, "alma");
        reply(songs(2));
        click(name(time));
        QCOMPARE(source->lastQuery, "alma");
        QCOMPARE(source->lastSorting, (Sorting{time, false}));
        reply(songs(3));
        key(Qt::Key_Escape);
        QVERIFY(source->lastQuery.isEmpty());
        QCOMPARE(source->lastSorting, (Sorting{time, false}));
        QCOMPARE(arrow(), "4 up");
        reply(songs(4));
        QCOMPARE(ui->catalog.count(), 4);
    }

    // The source could not search. Nothing pretends to be a result, and the user can ask again.
    void failedSearch() {
        openLibrary(songs());
        find("alma");
        QTRY_COMPARE(source->lastQuery, "alma");
        emit source->browseFailed(source->tickets.value(Section::Tracks));
        QTRY_VERIFY(item("retry", page()));
        QCOMPARE(ui->catalog.count(), 0);
        source->history.clear();
        click(item("retry", page()));
        QVERIFY(waits());
        QCOMPARE(source->lastQuery, "alma");
        reply(songs(2));
        QCOMPARE(ui->catalog.count(), 2);
        key(Qt::Key_Escape);
        reply(songs());
        QCOMPARE(ui->catalog.count(), 6);
    }

    // Albums, artists and playlists are searched too. Those of the left column stay whole.
    void searchInTheAlbums() {
        openLibrary(songs());
        QList<Media> albums;
        for (int at = 0; at < 60; ++at)
            albums << Media{"album-" + QString::number(at), "Album " + QString::number(at),
                            "Artist", "", "album"};
        visit("albums");
        reply(albums, false, Section::Albums);
        QTRY_COMPARE(page()->objectName(), "libraryGrid");
        QTRY_COMPARE(page()->property("count").toInt(), 60);
        scroll(900);
        const auto before = top();
        find("five");
        // The first Return asks the source at once. The second one opens nothing yet.
        key(Qt::Key_Return);
        QCOMPARE(source->lastQuery, "five");
        key(Qt::Key_Return);
        QCOMPARE(nav->property("page").toString(), "albums");
        reply({albums[5]}, false, Section::Albums);
        QTRY_COMPARE(page()->property("count").toInt(), 1);
        QTRY_VERIFY(item("albumCard", page()));
        QVERIFY(settled(item("albumCard", page())).top() < window->height() / 2);
        QTRY_VERIFY(!field()->hasActiveFocus());
        key(Qt::Key_Return);
        QCOMPARE(nav->property("page").toString(), "detail");
        QCOMPARE(nav->property("detail").toMap()["key"].toString(), "album-5");
        // Back brings the search and its result, and Escape the page where it was.
        source->history.clear();
        QVERIFY(QMetaObject::invokeMethod(nav, "back", Q_ARG(QVariant, false)));
        QCOMPARE(source->lastQuery, "five");
        QTRY_COMPARE(field()->property("text").toString(), "five");
        reply({albums[5]}, false, Section::Albums);
        QTRY_COMPARE(page()->property("count").toInt(), 1);
        key(Qt::Key_Escape);
        QVERIFY(source->lastQuery.isEmpty());
        reply(albums, false, Section::Albums);
        QTRY_COMPARE(page()->property("count").toInt(), 60);
        QTRY_COMPARE(top(), before);

        visit("playlists");
        reply({mix()}, false, Section::Playlists);
        QCOMPARE(ui->playlists.count(), 1);
        find("other");
        QTRY_COMPARE(source->lastQuery, "other");
        reply({}, false, Section::Playlists);
        QCOMPARE(page()->property("count").toInt(), 0);
        QCOMPARE(ui->playlists.count(), 1);
    }

    // Back and forward bring back the order, the search and the place of a page.
    void history() {
        open();
        openMix(placed(songs(80)));
        click(name(artist));
        find("alma");
        scroll(300);
        const auto place = top();
        const auto rows = shown();
        QVERIFY(rows.size() > 10 && place > 0);
        visit("home");
        QVERIFY(!item("listSearchField"));
        QVERIFY(!list()->property("searching").toBool());
        source->history.clear();
        QVERIFY(QMetaObject::invokeMethod(nav, "back", Q_ARG(QVariant, false)));
        QVERIFY(waits(Section::Detail));
        reply(placed(songs(80)), false, Section::Detail);
        QCOMPARE(shown(), rows);
        QTRY_COMPARE(top(), place);
        QCOMPARE(arrow(), "2 up");
        QCOMPARE(field()->property("text").toString(), "alma");
        QVERIFY(!field()->hasActiveFocus());
        key(Qt::Key_Escape);
        QCOMPARE(ui->catalog.count(), 80);
        QCOMPARE(arrow(), "2 up");

        // A new visit keeps the order that the user chose, but not what they looked for.
        find("alma");
        visit("home");
        visit("detail", mix().view());
        reply(placed(songs(80)), false, Section::Detail);
        QCOMPARE(ui->catalog.count(), 80);
        QCOMPARE(arrow(), "2 up");
        // Another playlist has its own.
        visit("detail", Media{"other", "Other", "Owner", "", "playlist"}.view());
        reply(placed(songs(3)), false, Section::Detail);
        QCOMPARE(arrow(), "");
        QCOMPARE(shown(), keys({0, 1, 2}));
        // The entry of the page that is open leads out of its search.
        find("arches");
        QCOMPARE(ui->catalog.count(), 1);
        visit("detail", Media{"other", "Other", "Owner", "", "playlist"}.view());
        QCOMPARE(ui->catalog.count(), 3);
        QVERIFY(!list()->property("searching").toBool());
    }

    // The page of an artist and the one of all their songs share a list.
    void songsOfAnArtist() {
        open();
        const Media person{"artist", "Artist", "", "", "artist"};
        visit("detail", person.view());
        QTRY_VERIFY(waits(Section::Detail));
        reply(songs(), false, Section::Detail);
        auto all = person.view();
        all["part"] = "tracks";
        visit("detail", all);
        QTRY_VERIFY(name(title));
        click(name(title));
        QCOMPARE(shown(), keys({1, 4, 2, 3, 0, 5}));
        click(row(1));
        QCOMPARE(source->songs, keys({4, 2, 3, 0, 5}));
        find("alma");
        QCOMPARE(shown(), keys({2, 5}));
        QVERIFY(QMetaObject::invokeMethod(nav, "back", Q_ARG(QVariant, false)));
        QTRY_COMPARE(page()->objectName(), "artistPage");
        QCOMPARE(shown(), keys({0, 1, 2, 3, 4, 5}));
        QVERIFY(!item("openListSearch") && !item("listSearchField"));
        QVERIFY(QMetaObject::invokeMethod(nav, "back", Q_ARG(QVariant, true)));
        QCOMPARE(shown(), keys({2, 5}));
        QTRY_COMPARE(arrow(), "1 up");
    }

    // A long playlist changes at once, and its rows stay: they only show other songs.
    void longPlaylist() {
        open();
        openMix(placed(songs(5000)));
        auto *first = row(0);
        QSignalSpy inserted(&ui->catalog, &Catalog::rowsInserted),
            removed(&ui->catalog, &Catalog::rowsRemoved), moved(&ui->catalog, &Catalog::rowsMoved);
        QElapsedTimer clock;
        clock.start();
        click(name(title));
        QVERIFY(inserted.isEmpty() && removed.isEmpty() && moved.isEmpty());
        QCOMPARE(row(0), first);
        const auto sorting = clock.restart();
        key(Qt::Key_F, Qt::ControlModifier);
        clock.restart();
        QTest::keyClick(window, Qt::Key_A);
        drawn(window);
        const auto searching = clock.restart();
        key(Qt::Key_Escape);
        drawn(window);
        const auto back = clock.elapsed();
        QCOMPARE(ui->catalog.count(), 5000);
        qInfo(
            "5000 songs on the page: a click on a column %lld ms, a letter %lld ms, Escape %lld ms",
            sorting, searching, back);
        QVERIFY(std::max({sorting, searching, back}) < 1500);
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

    // The demo sorts and searches its lists, and its player follows them.
    void demo() {
        open({1440, 900}, true, true);
        visit("tracks");
        QTRY_VERIFY(row(0));
        click(name(title));
        QCOMPARE(row(0)->property("entry").toMap()["title"].toString(), "À contre-jour");
        const auto second = ui->catalog.at(1)["title"].toString(),
                   third = ui->catalog.at(2)["title"].toString();
        click(row(1));
        QCOMPARE(nav->property("now").toMap()["title"].toString(), second);
        QCOMPARE(nav->property("next").toList().first().toMap()["title"].toString(), third);
        visit("albums");
        find("mirage");
        QCOMPARE(ui->catalog.count(), 1);
        const auto playlists =
            nav->property("playlists").value<QObject *>()->property("demoPlaylists").toList();
        visit("detail", playlists.first().toMap());
        QTRY_VERIFY(row(0));
        click(name(time));
        QVERIFY(row(1)->property("number").toInt() != 2);
        click(row(1));
        QCOMPARE(nav->property("originPlace").toInt(), ui->catalog.at(1)["number"].toInt());
        QCOMPARE(nav->property("originSize").toInt(), ui->catalog.count());
    }
};
QTEST_MAIN(ListsTest)
#include "lists.moc"
