#include "arrangement.h"
#include "catalog.h"
#include <QElapsedTimer>
#include <QSignalSpy>
#include <QTest>
#include <algorithm>

// The order and the search of a list that is here whole, and what plays from there.
class ArrangementTest : public QObject {
    Q_OBJECT

    static Media song(const QString &title, const QString &artist = "Artist",
                      const QString &album = "Album", int duration = 60) {
        Media media{title.toLower(), title, artist, "", "track", duration};
        media.album = {album.toLower(), album, "album"};
        return media;
    }
    static QVariantList rows(const QList<Media> &songs) {
        QVariantList rows;
        for (const auto &song : songs)
            rows << song.view();
        return rows;
    }
    static QStringList titles(const Catalog &list) {
        QStringList all;
        for (int row = 0; row < list.count(); ++row)
            all << list.at(row)["title"].toString();
        return all;
    }
    static QStringList keys(const QVariant &songs) {
        QStringList all;
        for (const auto &song : songs.toList())
            all << song.toMap()["key"].toString();
        return all;
    }
    static QStringList named(const QStringList &names, bool reversed = false) {
        QList<Media> songs;
        for (const auto &name : names)
            songs << song(name);
        Catalog list;
        list.replace(rows(songs));
        list.arrange(Order::ByTitle, reversed, "");
        return titles(list);
    }

  private slots:
    // As in a dictionary: neither the case, the accents nor the first sign of a title count, and
    // the numbers follow one another.
    void names() {
        QCOMPARE(named({"Zoo", "équinoxe", "Eclipse", "Étoile", "Abri"}),
                 QStringList({"Abri", "Eclipse", "équinoxe", "Étoile", "Zoo"}));
        QCOMPARE(
            named({"Jam", "(I Can't Get No) Satisfaction", "Hello", "…And Justice for All"}),
            QStringList({"…And Justice for All", "Hello", "(I Can't Get No) Satisfaction", "Jam"}));
        QCOMPARE(named({"Part 10", "Part 2", "Part 1"}),
                 QStringList({"Part 1", "Part 2", "Part 10"}));
        QCOMPARE(named({"Lanterne", "La nuit"}), QStringList({"La nuit", "Lanterne"}));
        QCOMPARE(named({"B", "C", "A"}, true), QStringList({"C", "B", "A"}));
    }

    // The version of a title counts after its name.
    void versions() {
        auto live = song("Recital"), plain = song("Recital"), other = song("Rechant");
        live.version = "Live";
        Catalog list;
        list.replace(rows({live, plain, other}));
        list.arrange(Order::ByTitle, false, "");
        QCOMPARE(list.at(0)["title"], "Rechant");
        QCOMPARE(list.at(1)["version"], "");
        QCOMPARE(list.at(2)["version"], "Live");
    }

    void columns() {
        const QVariantList songs =
            rows({song("One", "Cassia", "Reefs", 200), song("Two", "Alma", "", 100),
                  song("Three", "cassia", "Atlas", 0), song("Four", "", "Zenith", 300)});
        Catalog list;
        list.replace(songs);
        const auto sorted = [&](Order order, bool reversed) {
            list.arrange(order, reversed, "");
            return titles(list);
        };
        // The songs that tie keep the order of the list. What is unknown comes last both ways.
        QCOMPARE(sorted(Order::ByArtist, false), QStringList({"Two", "One", "Three", "Four"}));
        QCOMPARE(sorted(Order::ByArtist, true), QStringList({"One", "Three", "Two", "Four"}));
        QCOMPARE(sorted(Order::ByAlbum, false), QStringList({"Three", "One", "Four", "Two"}));
        QCOMPARE(sorted(Order::ByAlbum, true), QStringList({"Four", "One", "Three", "Two"}));
        QCOMPARE(sorted(Order::ByDuration, false), QStringList({"Two", "One", "Four", "Three"}));
        QCOMPARE(sorted(Order::ByDuration, true), QStringList({"Four", "One", "Two", "Three"}));
        // The list has its own order back, whatever happened to it.
        QCOMPARE(sorted(Order::AsListed, false), QStringList({"One", "Two", "Three", "Four"}));
        QCOMPARE(list.total(), 4);
    }

    void words_data() {
        QTest::addColumn<QString>("query");
        QTest::addColumn<QStringList>("found");
        const QStringList all{"Équinoxe", "Cœur battant", "Back in Black", "Station 12"};
        QTest::newRow("nothing") << "" << all;
        QTest::newRow("spaces") << "   " << all;
        QTest::newRow("only signs") << "?!" << all;
        QTest::newRow("no accent") << "equi" << QStringList{"Équinoxe"};
        QTest::newRow("case") << "BLACK" << QStringList{"Back in Black"};
        QTest::newRow("ligature") << "coeur" << QStringList{"Cœur battant"};
        QTest::newRow("typed ligature") << "cœur" << QStringList{"Cœur battant"};
        QTest::newRow("any order") << "black back" << QStringList{"Back in Black"};
        QTest::newRow("title and artist") << "acdc black" << QStringList{"Back in Black"};
        QTest::newRow("sign in the query") << "ac/dc" << QStringList{"Back in Black"};
        QTest::newRow("album") << "transmission" << QStringList{"Station 12"};
        QTest::newRow("version") << "live" << QStringList{"Station 12"};
        QTest::newRow("across two columns") << "blackac" << QStringList();
        QTest::newRow("one word is missing") << "back white" << QStringList();
    }
    void words() {
        QFETCH(QString, query);
        QFETCH(QStringList, found);
        auto live = song("Station 12", "Modulor", "Transmission");
        live.version = "Live";
        Catalog list;
        list.replace(rows({song("Équinoxe", "Maison Nord"), song("Cœur battant", "Alma Rivière"),
                           song("Back in Black", "AC/DC"), live}));
        list.arrange(Order::AsListed, false, query);
        QCOMPARE(titles(list), found);
        QCOMPARE(list.total(), 4);
        QCOMPARE(list.narrowed(), found.size() < 4);
    }

    // Everybody owns their playlists, so the name of the owner finds nothing there.
    void owners() {
        const Media mine{"list", "Evening", "Leto", "", "playlist"};
        Catalog list;
        list.replace({mine.view()});
        list.arrange(Order::AsListed, false, "leto");
        QCOMPARE(list.count(), 0);
        list.arrange(Order::AsListed, false, "even");
        QCOMPARE(list.count(), 1);
    }

    // Where a song is, under any of its keys. The number tells the copies apart.
    void locate() {
        auto songs = QList{song("One"), song("Two"), song("One"), song("Three")};
        for (int at = 0; at < songs.size(); ++at)
            songs[at].number = at + 1;
        Catalog list;
        list.replace(rows(songs));
        QCOMPARE(list.locate({"three"}, 0), 3);
        QCOMPARE(list.locate({"other", "two"}, 0), 1);
        QCOMPARE(list.locate({"one"}, 0), 0);
        QCOMPARE(list.locate({"one"}, 3), 2);
        QCOMPARE(list.locate({"one"}, 2), 0);
        QCOMPARE(list.locate({"other"}, 0), -1);
        QCOMPARE(list.locate({}, 1), -1);
        // A search hides it, but the list still has it. So does what the source found.
        list.arrange(Order::ByTitle, true, "two");
        QCOMPARE(list.locate({"two"}, 0), 0);
        QCOMPARE(list.locate({"three"}, 0), -1);
        QVERIFY(list.holds({"three"}) && !list.holds({"other"}));
        list.find(rows({song("Far")}));
        QCOMPARE(list.locate({"far"}, 0), 0);
        QVERIFY(list.holds({"far"}) && list.holds({"three"}));
    }

    // An order and a search hold for what the list becomes, and the whole list is still there.
    void changes() {
        Catalog list;
        list.replace(rows({song("Cedar", "Alma"), song("Birch", "Cassia"), song("Aspen", "Alma")}));
        QSignalSpy narrowed(&list, &Catalog::narrowedChanged), resets(&list, &Catalog::modelReset);
        list.arrange(Order::ByTitle, false, "alma");
        QCOMPARE(titles(list), QStringList({"Aspen", "Cedar"}));
        QCOMPARE(narrowed.size(), 1);
        list.replace(rows({song("Cedar", "Alma"), song("Aspen", "Alma"), song("Beech", "Alma")}));
        QCOMPARE(titles(list), QStringList({"Aspen", "Beech", "Cedar"}));
        list.append(rows({song("Alder", "Alma"), song("Maple", "Orbit")}));
        QCOMPARE(titles(list), QStringList({"Alder", "Aspen", "Beech", "Cedar"}));
        // The facts are those of the whole list.
        QCOMPARE(list.total(), 5);
        QCOMPARE(list.duration(), 5 * 60);
        QCOMPARE(list.first()["title"], "Cedar");
        QVERIFY(list.artist().isEmpty());
        list.arrange(Order::AsListed, false, "");
        QCOMPARE(titles(list), QStringList({"Cedar", "Aspen", "Beech", "Alder", "Maple"}));
        QCOMPARE(narrowed.size(), 2);
        list.arrange(Order::ByTitle, true, "alma");
        list.clear();
        QVERIFY(!list.count() && !list.total() && !list.narrowed());
        // The next list starts from nothing.
        list.replace(rows({song("Two"), song("One")}));
        QCOMPARE(titles(list), QStringList({"Two", "One"}));
        QVERIFY(resets.isEmpty());
    }

    // The source searched its library. Its answer is all that is shown, and the list stays behind.
    void foundElsewhere() {
        Catalog list;
        list.replace(rows({song("One"), song("Two")}));
        list.find(rows({song("Three")}));
        QVERIFY(list.narrowed());
        list.findMore(rows({song("Four")}));
        list.append(rows({song("Five")}));
        QCOMPARE(titles(list), QStringList({"Three", "Four"}));
        QCOMPARE(list.total(), 3);
        // Nobody knows where these songs are in the list, so nothing follows the last of them.
        QCOMPARE(keys(list.following(list.at(0), 0, 100)), QStringList({"three", "four"}));
        list.find({});
        QCOMPARE(list.count(), 0);
        QVERIFY(list.narrowed());
        list.arrange(Order::AsListed, false, "");
        QCOMPARE(titles(list), QStringList({"One", "Two", "Five"}));
        QVERIFY(!list.narrowed());
        // Without a search, there is nothing to add to.
        list.findMore(rows({song("Six")}));
        QCOMPARE(list.count(), 3);
        list.find(rows({song("Three")}));
        list.clear();
        QCOMPARE(list.count(), 0);
    }

    // What plays from a song on: what the list shows, then the songs after the last one of them.
    void following() {
        auto silent = song("Silent", "Alma");
        silent.playable = false;
        Catalog list;
        list.replace(rows({song("One", "Alma"), song("Two", "Cassia"), silent,
                           song("Three", "Alma"), song("Four", "Cassia"), song("Five", "Cassia")}));
        const auto next = [&](int row, int most = 100) {
            return keys(list.following(list.at(row), row, most));
        };
        QCOMPARE(next(1), QStringList({"two", "three", "four", "five"}));
        QCOMPARE(next(1, 2), QStringList({"two", "three"}));
        list.arrange(Order::ByTitle, false, "");
        QCOMPARE(next(0), QStringList({"five", "four", "one", "three", "two"}));
        list.arrange(Order::AsListed, false, "alma");
        QCOMPARE(titles(list), QStringList({"One", "Silent", "Three"}));
        QCOMPARE(next(0), QStringList({"one", "three", "four", "five"}));
        // A menu may name a row that changed since.
        QCOMPARE(keys(list.following(song("Three").view(), 0, 100)),
                 QStringList({"three", "four", "five"}));
        QCOMPARE(keys(list.following(song("Gone").view(), 0, 100)), QStringList("gone"));
    }

    // The same when the source plays the list by itself from any song.
    void course() {
        auto silent = song("Silent", "Orbit");
        silent.playable = false;
        const auto again = song("One", "Alma");
        Catalog list;
        list.replace(
            rows({song("One", "Alma"), song("Two", "Cassia"), song("Three", "Alma"), silent,
                  song("Four", "Alma"), song("Five", "Cassia"), again, song("Six", "Cassia")}));
        const auto plan = [&](int row, int most = 100) {
            const auto way = list.course(list.at(row), row, most);
            return std::pair(keys(way["songs"]), way["start"].toString());
        };
        using Plan = std::pair<QStringList, QString>;
        QCOMPARE(plan(0), Plan({}, "one"));
        QCOMPARE(plan(4), Plan({}, "four"));
        // The source would start from the first copy, which other songs follow.
        QCOMPARE(plan(6), Plan({"one"}, "six"));
        // The songs found play first. The list goes on from the last ones, which follow one
        // another.
        list.arrange(Order::AsListed, false, "alma");
        QCOMPARE(titles(list), QStringList({"One", "Three", "Four", "One"}));
        QCOMPARE(plan(0), Plan({"one", "three", "four", "one"}, "six"));
        QCOMPARE(plan(0, 3), Plan({"one", "three", "four"}, ""));
        list.arrange(Order::AsListed, false, "three");
        QCOMPARE(plan(0), Plan({}, "three"));
        list.arrange(Order::AsListed, false, "cassia");
        QCOMPARE(titles(list), QStringList({"Two", "Five", "Six"}));
        QCOMPARE(plan(0), Plan({"two", "five"}, "six"));
        QCOMPARE(plan(2), Plan({}, "six"));
        // An unplayable song between two others does not part them.
        list.arrange(Order::AsListed, false, "t");
        list.replace(rows({song("Two"), song("Three"), silent, song("Ten")}));
        QCOMPARE(titles(list), QStringList({"Two", "Three", "Silent", "Ten"}));
        QCOMPARE(plan(1), Plan({}, "three"));
        // The last song of the list has nothing after it.
        QCOMPARE(plan(3), Plan({}, "ten"));
        QCOMPARE(list.course(song("Gone").view(), 0, 100)["start"], "");
    }

    // The source sorts the playlist its own way, and goes on with it from there.
    void adopted() {
        const auto place = [](Media song, int number) {
            song.entry = QString::number(number);
            song.number = number;
            return song.view();
        };
        const auto one = song("The One"), two = song("Two"), again = song("Again");
        Catalog list;
        const auto numbers = [&] {
            QList<int> all;
            for (int row = 0; row < list.count(); ++row)
                all << list.at(row)["number"].toInt();
            return all;
        };
        list.replace({place(one, 1), place(two, 2), place(again, 3), place(one, 4)});
        QVERIFY(!list.adopt({place(again, 3), place(one, 1), place(one, 4), place(two, 2)}));
        QCOMPARE(numbers(), QList({1, 2, 3, 4}));
        list.arrange(Order::ByTitle, false, "");
        QCOMPARE(numbers(), QList({3, 1, 4, 2}));
        // This source starts a title after its article, and with the last copy of a song.
        QVERIFY(list.adopt({place(again, 3), place(one, 4), place(one, 1), place(two, 2)}));
        QCOMPARE(numbers(), QList({3, 4, 1, 2}));
        // One that does not tell the places has equal copies of a song.
        const QVariantList unplaced{one.view(), again.view(), two.view(), one.view()};
        QVERIFY(list.adopt(unplaced));
        QCOMPARE(numbers(), QList({1, 3, 2, 4}));
        list.arrange(Order::ByTitle, false, "one");
        QCOMPARE(numbers(), QList({1, 4}));
        const auto way = list.course(list.at(0), 0, 100);
        QCOMPARE(keys(way["songs"]), QStringList({"the one", "the one"}));
        QCOMPARE(way["start"], "");
        // Its answer may be about a playlist that changed since.
        QVERIFY(!list.adopt({place(again, 3), place(one, 1), place(two, 2)}));
        QVERIFY(!list.adopt({place(one, 5), place(again, 3), place(two, 2), place(one, 1)}));
        QVERIFY(!list.adopt({song("New").view(), again.view(), two.view(), one.view()}));
        list.arrange(Order::ByTitle, false, "");
        QCOMPARE(numbers(), QList({1, 3, 2, 4}));
        // The next version of the playlist goes by the order of Sillage again.
        list.replace({place(two, 1), place(one, 2), place(again, 3)});
        QCOMPARE(numbers(), QList({3, 2, 1}));
    }

    // A long playlist changes its order at once, and keeps its rows: they only show other songs.
    void longList() {
        constexpr int size = 5000;
        QList<Media> songs;
        for (int i = 0; i < size; ++i) {
            auto next = song(QString("Title %1").arg((i * 7919) % size),
                             QString("Artist %1").arg((i * 31) % 400),
                             QString("Album %1").arg((i * 17) % 900), 60 + i % 300);
            next.key = "song-" + QString::number(i);
            songs << next;
        }
        Catalog list;
        list.replace(rows(songs));
        QSignalSpy moved(&list, &Catalog::rowsMoved), inserted(&list, &Catalog::rowsInserted),
            removed(&list, &Catalog::rowsRemoved), resets(&list, &Catalog::modelReset);
        QElapsedTimer clock;
        clock.start();
        list.arrange(Order::ByTitle, false, "");
        const auto sorting = clock.restart();
        QCOMPARE(list.at(0)["title"], "Title 0");
        QCOMPARE(list.at(4999)["title"], "Title 4999");
        QVERIFY(moved.isEmpty() && inserted.isEmpty() && removed.isEmpty());
        clock.restart();
        list.arrange(Order::ByTitle, false, "4");
        const auto firstLetter = clock.restart();
        list.arrange(Order::ByTitle, false, "49 art");
        const auto nextLetter = clock.restart();
        QCOMPARE(removed.size(), 2);
        QVERIFY(moved.isEmpty() && resets.isEmpty());
        clock.restart();
        list.arrange(Order::AsListed, false, "");
        const auto back = clock.restart();
        QCOMPARE(list.count(), size);
        QCOMPARE(list.at(0)["key"], "song-0");
        const auto sum = list.course(list.at(size - 1), size - 1, 100);
        QCOMPARE(sum["start"], "song-4999");
        qInfo("5000 songs: sorted in %lld ms, first letter %lld ms, next one %lld ms, whole again "
              "%lld ms, a click %lld ms",
              sorting, firstLetter, nextLetter, back, clock.elapsed());
        // Far above what they take, for a computer that does something else meanwhile.
        QVERIFY(std::max({sorting, firstLetter, nextLetter, back}) < 1000);
    }
};
QTEST_GUILESS_MAIN(ArrangementTest)
#include "arrangement.moc"
