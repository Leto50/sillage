#include "selection.h"
#include <QSignalSpy>
#include <QTest>

// Which songs of a list are picked, while the list changes.
class SelectionTest : public QObject {
    Q_OBJECT

    // One song for each letter, with its place in a playlist. The same letter is the same song.
    static QVariantList rows(const QString &letters, int first = 1) {
        QVariantList rows;
        for (const auto letter : letters) {
            Media song{letter, QString(4, letter), "Artist", "", "track", 60};
            song.playlist = "mix";
            song.entry = QString::number(first + rows.size());
            rows << song.view();
        }
        return rows;
    }
    static QString picked(const Selection &selection) {
        QString letters;
        for (const auto &song : selection.songs())
            letters += song.toMap()["key"].toString();
        return letters;
    }

  private slots:
    void ranges() {
        Catalog list;
        Selection selection(list);
        list.replace(rows("abcdef"));
        QCOMPARE(picked(selection), "");
        selection.toggle(list.at(1));
        selection.extend(list.at(3));
        QCOMPARE(picked(selection), "bcd");
        // Another range from the same song takes the place of this one.
        selection.extend(list.at(0));
        QCOMPARE(picked(selection), "ab");
        // A song on its own starts the next range. What was picked before stays.
        selection.toggle(list.at(5));
        QCOMPARE(picked(selection), "abf");
        selection.extend(list.at(4));
        QCOMPARE(picked(selection), "abef");
        selection.toggle(list.at(0));
        QCOMPARE(picked(selection), "bef");
        QCOMPARE(selection.marked(), 3);

        // A song that only plays starts a range too, and ends the selection.
        selection.start(list.at(2));
        QCOMPARE(picked(selection), "");
        selection.extend(list.at(4));
        QCOMPARE(picked(selection), "cde");
        // Without any song before it, the range is this one.
        selection.clear();
        selection.extend(list.at(2));
        QCOMPARE(picked(selection), "c");
        selection.extend(list.at(1));
        QCOMPARE(picked(selection), "bc");
    }

    // The same song several times in a playlist is as many songs.
    void repeatedSongs() {
        Catalog list;
        Selection selection(list);
        list.replace(rows("aba"));
        selection.toggle(list.at(2));
        QCOMPARE(selection.marked(), 1);
        QVERIFY(!selection.has(list.at(0)) && selection.has(list.at(2)));
        selection.all();
        QCOMPARE(picked(selection), "aba");
        QCOMPARE(selection.keys(), QStringList({"a", "b", "a"}));
        // Without an entry, their numbers tell them apart. Without both, they go together.
        auto songs = rows("aba");
        for (auto &song : songs) {
            auto row = song.toMap();
            row["number"] = row["entry"].toInt();
            row.remove("entry");
            song = row;
        }
        list.replace(songs);
        selection.clear();
        selection.toggle(list.at(0));
        QVERIFY(selection.has(list.at(0)) && !selection.has(list.at(2)));
        for (auto &song : songs) {
            auto row = song.toMap();
            row.remove("number");
            song = row;
        }
        list.replace(songs);
        selection.clear();
        selection.toggle(list.at(0));
        QVERIFY(selection.has(list.at(0)) && selection.has(list.at(2)));
    }

    // All the songs of a library, whose pages come later.
    void everything() {
        Catalog list;
        Selection selection(list);
        list.replace(rows("abc"));
        selection.all(true);
        QVERIFY(selection.everything());
        QCOMPARE(selection.marked(), 0);
        QCOMPARE(picked(selection), "abc");
        list.append(rows("de", 4));
        QCOMPARE(picked(selection), "abcde");
        selection.toggle(list.at(1));
        selection.toggle(list.at(3));
        QCOMPARE(picked(selection), "ace");
        QCOMPARE(selection.marked(), 2);
        // A range takes back what it goes over.
        selection.extend(list.at(1));
        QCOMPARE(picked(selection), "abcde");
        QCOMPARE(selection.marked(), 0);
        // The songs left out at some point can be left out again.
        selection.toggle(list.at(0));
        const auto out = selection.leftOut();
        selection.toggle(list.at(4));
        selection.leaveOut(out);
        QCOMPARE(picked(selection), "bcde");
        selection.clear();
        QVERIFY(!selection.everything() && picked(selection).isEmpty());
        // A list that is here whole has no other songs.
        selection.all();
        QVERIFY(!selection.everything());
        QCOMPARE(selection.marked(), 5);
        QCOMPARE(selection.songs(2), QVariantList({list.at(0), list.at(1)}));
    }

    // The songs stay picked in another order, and those that leave the list are not any more.
    void anotherList() {
        Catalog list;
        Selection selection(list);
        const auto songs = rows("abcd");
        list.replace(songs);
        selection.toggle(list.at(0));
        selection.toggle(list.at(2));
        QSignalSpy changes(&selection, &Selection::changed);
        list.arrange(Provider::Order::ByTitle, true, "");
        QCOMPARE(picked(selection), "ca");
        list.append(rows("ef", 5));
        QCOMPARE(picked(selection), "ca");
        QVERIFY(changes.isEmpty());
        list.arrange(Provider::Order::AsListed, false, "aaaa");
        QCOMPARE(picked(selection), "a");
        QCOMPARE(changes.size(), 1);
        list.arrange(Provider::Order::AsListed, false, "");
        QCOMPARE(picked(selection), "a");
        // A range that starts from a song that left starts here.
        selection.toggle(list.at(1));
        list.replace({songs[0], songs[2], songs[3]});
        QCOMPARE(picked(selection), "a");
        selection.extend(list.at(2));
        QCOMPARE(picked(selection), "ad");

        list.clear();
        QCOMPARE(selection.marked(), 0);
        list.replace(songs);
        QCOMPARE(picked(selection), "");
        selection.all(true);
        list.clear();
        QVERIFY(!selection.everything());
        // Nothing to end, so nothing to tell.
        changes.clear();
        selection.clear();
        list.replace(songs);
        list.clear();
        QVERIFY(changes.isEmpty());
    }

    // Some songs cannot play, and a list may hold something else than songs.
    void whatIsThere() {
        Catalog list;
        Selection selection(list);
        auto songs = rows("abc");
        auto gone = songs[1].toMap();
        gone["playable"] = false;
        songs[1] = gone;
        const Media album{"album", "Album", "Artist", "", "album"};
        songs.insert(1, album.view());
        list.replace(songs);
        selection.toggle(list.at(1));
        QCOMPARE(selection.marked(), 0);
        QVERIFY(!selection.has(list.at(1)) && !selection.has({}));
        selection.toggle(list.at(0));
        selection.extend(list.at(3));
        QCOMPARE(picked(selection), "abc");
        QCOMPARE(selection.keys(), QStringList({"a", "b", "c"}));
        QCOMPARE(selection.keys(true), QStringList({"a", "c"}));
        QCOMPARE(selection.duration(), 180);
        gone["duration"] = 0;
        list.replace({songs[0], gone, songs[3]});
        QCOMPARE(picked(selection), "abc");
        // One of them does not tell its time.
        QCOMPARE(selection.duration(), 0);
        selection.all(true);
        QCOMPARE(picked(selection), "abc");
        selection.toggle(album.view());
        QCOMPARE(selection.marked(), 0);
    }
};
QTEST_APPLESS_MAIN(SelectionTest)
#include "selection.moc"
