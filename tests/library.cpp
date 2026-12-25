#include "arrangement.h"
#include "live.h"
#include "scripted_server.h"

// The library of Music Assistant and its playlists: the orders that the server knows, what a search
// finds, and what plays from there. The rules were read in Music Assistant 2.10.16, which speaks
// schema 65, and in 2.11.0, which speaks schema 133.
class LibraryTest : public QObject {
    Q_OBJECT

    static QJsonObject track(const QString &id, const QString &title, const QString &artist,
                             int duration = 60, int position = 0) {
        auto song = item("library", "track", id, title,
                         {{"duration", duration},
                          {"artists", QJsonArray{item("library", "artist", artist, artist)}}});
        if (position > 0)
            song["position"] = position;
        return song;
    }
    static QStringList titles(const QList<Media> &rows) {
        QStringList all;
        for (const auto &row : rows)
            all << row.title;
        return all;
    }
    static constexpr auto tracks = "music/tracks/library_items";
    static constexpr auto playlistTracks = "music/playlists/playlist_tracks";
    static constexpr auto playMedia = "player_queues/play_media";
    static inline const QString mix = "library://playlist/7";

    struct Client {
        MusicAssistant source;
        Playback playback{source};
        QSignalSpy results{&source, &Provider::results}, failed{&source, &Provider::browseFailed};
        void open(const Server &server) {
            source.session.open(server.url(), "secret");
            QTRY_VERIFY(source.session.online);
        }
        // With a player and what it plays, for the commands that need one.
        void listen(Server &server) {
            server.answers.insert("auth/scopes", [](const QJsonObject &) {
                return QJsonObject{{"user", QJsonArray{"*"}}};
            });
            server.answers.insert("players/all", [](const QJsonObject &) {
                return QJsonArray{QJsonObject{{"player_id", "speaker"}, {"name", "Speaker"}}};
            });
            server.answers.insert("player_queues/get_active_queue", [](const QJsonObject &) {
                return QJsonObject{{"queue_id", "speaker"}, {"state", "idle"}};
            });
            server.answers.insert("player_queues/items", [](const QJsonObject &) {
                return QJsonArray{QJsonObject{{"queue_item_id", "ours"}}};
            });
            server.answers.insert(playMedia, [](const QJsonObject &) { return QJsonValue(); });
            open(server);
            QTRY_COMPARE(playback.deviceModel()->count(), 1);
            playback.choose("speaker");
        }
        // The rows of the next answer to a request.
        QList<Media> rows() const { return results.last()[1].value<QList<Media>>(); }
        bool more() const { return results.last()[2].toBool(); }
    };

  private slots:
    void orders_data() {
        QTest::addColumn<int>("schema");
        QTest::addColumn<Order>("order");
        QTest::addColumn<bool>("reversed");
        QTest::addColumn<QJsonObject>("args");
        QTest::newRow("its own") << 65 << Order::AsListed << false << QJsonObject{};
        QTest::newRow("title") << 65 << Order::ByTitle << false
                               << QJsonObject{{"order_by", "sort_name"}};
        QTest::newRow("title, reversed")
            << 65 << Order::ByTitle << true << QJsonObject{{"order_by", "sort_name_desc"}};
        QTest::newRow("artist") << 65 << Order::ByArtist << false
                                << QJsonObject{{"order_by", "track_artist_name"}};
        QTest::newRow("time, reversed")
            << 65 << Order::ByDuration << true << QJsonObject{{"order_by", "duration_desc"}};
        // No server sorts its songs by album.
        QTest::newRow("album") << 65 << Order::ByAlbum << false << QJsonObject{};
        QTest::newRow("newer, title")
            << 133 << Order::ByTitle << false
            << QJsonObject{{"sort_field", "sort_name"}, {"sort_direction", "asc"}};
        QTest::newRow("newer, artist, reversed")
            << 133 << Order::ByArtist << true
            << QJsonObject{{"sort_field", "artist_name"}, {"sort_direction", "desc"}};
        QTest::newRow("newer, time")
            << 133 << Order::ByDuration << false
            << QJsonObject{{"sort_field", "duration"}, {"sort_direction", "asc"}};
    }
    void orders() {
        QFETCH(int, schema);
        QFETCH(Order, order);
        QFETCH(bool, reversed);
        QFETCH(QJsonObject, args);
        Server server;
        server.schema = schema;
        server.answers.insert(tracks, [](const QJsonObject &) {
            return QJsonArray{track("2", "Two", "Alma"), track("1", "One", "Cassia")};
        });
        Client client;
        client.open(server);
        client.source.browse(1, Section::Tracks, "", "", 120, {order, reversed});
        QTRY_COMPARE(client.results.size(), 1);
        args.insert("limit", 60);
        args.insert("offset", 120);
        QCOMPARE(server.of(tracks).last(), args);
        // The order is the one of the server.
        QCOMPARE(titles(client.rows()), QStringList({"Two", "One"}));
        QVERIFY(!client.more());
    }

    void whatIsOffered() {
        Server older, newer;
        newer.schema = 133;
        Client before, after;
        before.open(older);
        after.open(newer);
        for (auto *client : {&before, &after}) {
            const auto &source = client->source;
            QVERIFY(source.canSort(Section::Tracks, Order::ByTitle));
            QVERIFY(source.canSort(Section::Tracks, Order::ByArtist));
            QVERIFY(source.canSort(Section::Tracks, Order::ByDuration));
            QVERIFY(!source.canSort(Section::Tracks, Order::ByAlbum));
            QVERIFY(!source.canSort(Section::Albums, Order::ByTitle));
            for (const auto section :
                 {Section::Tracks, Section::Albums, Section::Artists, Section::Playlists})
                QVERIFY(source.canFind(section));
            QVERIFY(!source.canFind(Section::Detail));
            QVERIFY(!source.canFind(Section::Search));
        }
        // Only a newer server sorts a playlist. Sillage does it for the others.
        QVERIFY(!before.source.canSort(Section::Detail, Order::ByTitle));
        QVERIFY(after.source.canSort(Section::Detail, Order::ByAlbum));
    }

    // The server puts what the titles hold first, then what the artists made. The page has one
    // order.
    void oneWord() {
        Server server;
        server.answers.insert(tracks, [](const QJsonObject &) {
            return QJsonArray{track("3", "Rivière", "Orbit", 200),
                              track("1", "Zenith", "Alma Rivière", 90),
                              track("2", "Arches", "Alma Rivière", 300)};
        });
        Client client;
        client.open(server);
        client.source.browse(1, Section::Tracks, "  riviere ", "", 0, {Order::ByTitle, false});
        QTRY_COMPARE(client.results.size(), 1);
        QCOMPARE(titles(client.rows()), QStringList({"Arches", "Rivière", "Zenith"}));
        QCOMPARE(server.of(tracks).size(), 1);
        QCOMPARE(server.of(tracks)[0]["search"].toString(), "riviere");
        QCOMPARE(server.of(tracks)[0]["limit"].toInt(), 200);
        client.source.browse(2, Section::Tracks, "riviere", "", 0, {Order::ByDuration, true});
        QTRY_COMPARE(client.results.size(), 2);
        QCOMPARE(titles(client.rows()), QStringList({"Arches", "Rivière", "Zenith"}));
        // Without an order, by name.
        client.source.browse(3, Section::Tracks, "riviere", "", 0);
        QTRY_COMPARE(client.results.size(), 3);
        QCOMPARE(titles(client.rows()), QStringList({"Arches", "Rivière", "Zenith"}));
    }

    // The server only finds a text as it is written, in one name. Each of the longest words is
    // looked for on its own then, and what comes has to hold all of them.
    void severalWords() {
        Server server;
        const auto both = track("1", "Loin des villes", "Alma Rivière"),
                   other = track("2", "Loin", "Cassia"),
                   same = track("3", "Arches", "Alma Rivière"),
                   turned = track("4", "Rivière loin", "Orbit");
        server.answers.insert(tracks, [&](const QJsonObject &args) {
            const auto text = args["search"].toString();
            if (text == "loin riviere")
                return QJsonArray{turned};
            return text == "riviere" ? QJsonArray{turned, both, same}
                                     : QJsonArray{turned, both, other};
        });
        Client client;
        client.open(server);
        client.source.browse(1, Section::Tracks, "loin riviere", "", 0, {Order::ByTitle, false});
        QTRY_COMPARE(client.results.size(), 1);
        QCOMPARE(titles(client.rows()), QStringList({"Loin des villes", "Rivière loin"}));
        QVERIFY(!client.more());
        QStringList searched;
        for (const auto &args : server.of(tracks))
            searched << args["search"].toString();
        QCOMPARE(searched, QStringList({"loin riviere", "riviere", "loin"}));
        // Around a dash, the server would look for an artist and a title.
        client.source.browse(2, Section::Tracks, "loin - riviere", "", 0);
        QTRY_COMPARE(client.results.size(), 2);
        QCOMPARE(server.of(tracks)[3]["search"].toString(), "loin riviere");
        // Many words are not many requests.
        client.source.browse(3, Section::Tracks, "a loin de la riviere", "", 0);
        QTRY_COMPARE(client.results.size(), 3);
        QCOMPARE(server.of(tracks).size(), 9);
        QCOMPARE(server.of(tracks).last()["search"].toString(), "loin");
        // A sign inside a word parts it for Sillage only. The server has looked for it already.
        client.source.browse(4, Section::Tracks, " loin´riviere ", "", 0);
        QTRY_COMPARE(client.results.size(), 4);
        QCOMPARE(titles(client.rows()), QStringList({"Loin", "Loin des villes", "Rivière loin"}));
        QCOMPARE(server.of(tracks).size(), 10);
        QCOMPARE(server.of(tracks).last()["search"].toString(), "loin´riviere");
        QVERIFY(client.failed.isEmpty());
    }

    // More than one page comes as the server has it.
    void manyResults() {
        Server server;
        server.answers.insert(tracks, [](const QJsonObject &args) {
            QJsonArray rows;
            const int from = args["offset"].toInt();
            for (int at = from; at < qMin(from + args["limit"].toInt(), 260); ++at)
                rows << track(QString::number(at), "Song " + QString::number(1000 - at), "Alma");
            return rows;
        });
        Client client;
        client.open(server);
        client.source.browse(1, Section::Tracks, "so ng", "", 0, {Order::ByTitle, false});
        QTRY_COMPARE(client.results.size(), 1);
        QCOMPARE(client.rows().size(), 200);
        QCOMPARE(client.rows().first().title, "Song 1000");
        QVERIFY(client.more());
        client.source.browse(2, Section::Tracks, "so ng", "", 200, {Order::ByTitle, false});
        QTRY_COMPARE(client.results.size(), 2);
        QCOMPARE(client.rows().size(), 60);
        QCOMPARE(client.rows().first().title, "Song 800");
        QVERIFY(!client.more());
        QCOMPARE(server.of(tracks).size(), 2);
    }

    void failures() {
        Server server;
        server.answers.insert(tracks,
                              [](const QJsonObject &) { return std::optional<QJsonValue>(); });
        Client client;
        client.open(server);
        client.source.browse(1, Section::Tracks, "one", "", 0);
        client.source.browse(2, Section::Tracks, "", "", 0, {Order::ByArtist, false});
        QTRY_COMPARE(client.failed.size(), 2);
        QCOMPARE(client.failed[0][0].toInt(), 1);
        QCOMPARE(client.failed[1][0].toInt(), 2);
        // One of the words finds nothing more. The others still count.
        server.answers.insert(tracks, [](const QJsonObject &args) -> std::optional<QJsonValue> {
            if (args["search"] == "loin")
                return std::nullopt;
            return QJsonArray{track("1", "Loin", "Rivière")};
        });
        client.source.browse(3, Section::Tracks, "loin riviere", "", 0);
        QTRY_COMPARE(client.results.size(), 1);
        QCOMPARE(titles(client.rows()), QStringList{"Loin"});
    }

    // The rows of a playlist keep their places in it, in whatever order they come.
    void playlist() {
        Server server;
        server.schema = 133;
        server.answers.insert(playlistTracks, [](const QJsonObject &args) {
            const auto one = track("1", "Zenith", "Alma", 60, 1),
                       two = track("2", "Arches", "Alma", 60, 2);
            return args.contains("sort_field")
                       ? QJsonArray{two, one, track("3", "Unplaced", "Alma")}
                       : QJsonArray{one, two, track("3", "Unplaced", "Alma")};
        });
        Client client;
        client.open(server);
        const auto places = [&] {
            QStringList all;
            for (const auto &row : client.rows())
                all << QString::number(row.number) + ':' + row.entry;
            return all;
        };
        client.source.browse(1, Section::Detail, "", mix, 0);
        QTRY_COMPARE(client.results.size(), 1);
        QCOMPARE(places(), QStringList({"1:1", "2:2", "3:3"}));
        QVERIFY(!server.of(playlistTracks)[0].contains("sort_field"));
        client.source.browse(2, Section::Detail, "", mix, 0, {Order::ByAlbum, true});
        QTRY_COMPARE(client.results.size(), 2);
        // A row without its place could be removed instead of another one.
        QCOMPARE(places(), QStringList({"2:2", "1:1", "0:"}));
        QCOMPARE(server.of(playlistTracks)[1]["sort_field"].toString(), "album_name");
        QCOMPARE(server.of(playlistTracks)[1]["sort_direction"].toString(), "desc");
        QCOMPARE(server.of(playlistTracks)[1]["item_id"].toString(), "7");
    }

    // The server goes on with the playlist by itself, from the chosen song and in the same order.
    void restOfAPlaylist() {
        Server server;
        server.schema = 133;
        Client client;
        client.listen(server);
        client.playback.playSongs({}, mix, "library://track/2", Order::ByTitle, true);
        QTRY_COMPARE(server.of(playMedia).size(), 1);
        QCOMPARE(server.of(playMedia)[0], (QJsonObject{{"media", mix},
                                                       {"start_item", "library://track/2"},
                                                       {"sort_field", "name"},
                                                       {"sort_direction", "desc"},
                                                       {"queue_id", "speaker"},
                                                       {"option", "replace"},
                                                       {"shuffle", false}}));
        // Songs that a search found come first, one part after the other.
        QStringList songs;
        for (int at = 0; at < 12; ++at)
            songs << "library://track/" + QString::number(at);
        client.playback.playSongs(songs, mix, "library://track/40");
        QTRY_COMPARE(server.of(playMedia).size(), 5);
        const auto asked = server.of(playMedia).sliced(1);
        QCOMPARE(asked[0]["media"].toString(), songs[0]);
        QCOMPARE(asked[0]["option"].toString(), "replace");
        QVERIFY(!asked[0].contains("start_item"));
        QCOMPARE(asked[1]["media"].toArray().size(), 10);
        QCOMPARE(asked[2]["media"].toArray(), QJsonArray{songs[11]});
        QCOMPARE(asked[3], (QJsonObject{{"media", mix},
                                        {"start_item", "library://track/40"},
                                        {"queue_id", "speaker"},
                                        {"option", "add"}}));
        QTest::qWait(50);
        QCOMPARE(server.of(playMedia).size(), 5);
        // One song and the rest.
        client.playback.playSongs({songs[0]}, mix, "library://track/40");
        QTRY_COMPARE(server.of(playMedia).size(), 7);
        QCOMPARE(server.of(playMedia)[6]["option"].toString(), "add");
        // Another choice meanwhile leaves the rest out.
        server.late = playMedia;
        client.playback.playSongs({songs[0]}, mix, "library://track/40");
        QTRY_COMPARE(server.waiting.size(), 1);
        client.playback.playSongs({songs[5]});
        QTRY_COMPARE(server.waiting.size(), 2);
        server.letGo();
        QTest::qWait(100);
        QCOMPARE(server.of(playMedia).size(), 9);
        // Nothing to play asks for nothing.
        client.playback.playSongs({});
        QTest::qWait(50);
        QCOMPARE(server.of(playMedia).size(), 9);
    }

    // What a real server sorts, finds and plays. See docs/validation.md.
    void liveLists() {
        Live live;
        if (live.output.isEmpty())
            QSKIP("Isolated Music Assistant server and disposable output required");
        live.open();
        auto &source = live.ma;
        QSignalSpy results(&source, &Provider::results), failed(&source, &Provider::browseFailed),
            warnings(&live.playback, &Playback::warning);
        int ticket = 0;
        // The rows of a list, page after page. A long library does not have to come whole.
        constexpr int enough = 300;
        const auto list = [&](Section section, const QString &query, const QString &parent,
                              Sorting sorting) {
            QList<Media> rows;
            for (bool more = true; more && failed.isEmpty() && rows.size() < enough;) {
                results.clear();
                source.browse(++ticket, section, query, parent, int(rows.size()), sorting);
                [&] { QTRY_VERIFY_WITH_TIMEOUT(!results.isEmpty() || !failed.isEmpty(), 30000); }();
                if (results.isEmpty())
                    break;
                rows << results.last()[1].value<QList<Media>>();
                more = results.last()[2].toBool();
            }
            return rows;
        };
        const auto sortedKeys = [](const QList<Media> &rows) {
            auto all = keys(rows);
            all.sort();
            return all;
        };
        const auto whole = list(Section::Tracks, "", "", {});
        QVERIFY(whole.size() >= 40);
        for (const auto order : {Order::ByTitle, Order::ByArtist, Order::ByDuration}) {
            const auto up = list(Section::Tracks, "", "", {order, false}),
                       down = list(Section::Tracks, "", "", {order, true});
            QCOMPARE(up.size(), whole.size());
            QCOMPARE(down.size(), whole.size());
            if (whole.size() < enough) {
                QCOMPARE(sortedKeys(up), sortedKeys(whole));
                QCOMPARE(sortedKeys(down), sortedKeys(whole));
            }
            QVERIFY(keys(up) != keys(down));
            if (order == Order::ByDuration) {
                QVERIFY(std::ranges::is_sorted(up, {}, &Media::duration));
                QVERIFY(std::ranges::is_sorted(down, std::greater{}, &Media::duration));
            } else {
                qInfo() << order << titles(up.first(8)) << titles(down.first(8));
            }
        }

        // The last word of the title and the first one of the artist, in capitals and without
        // accents.
        for (const auto &song : whole.first(40)) {
            const auto query = Arrangement::words(song.title).last() + ' ' +
                               Arrangement::words(song.artist).first();
            const auto found = list(Section::Tracks, query.toUpper(), "", {Order::ByTitle, false});
            QVERIFY2(keys(found).contains(song.key), qPrintable(query));
        }
        QVERIFY(list(Section::Tracks, "nothing has this name", "", {}).isEmpty());
        QCOMPARE(failed.size(), 0);
        if (!source.canSort(Section::Detail, Order::ByTitle)) {
            qInfo() << "This server does not sort playlists";
            return;
        }

        const auto made = live.ask("music/playlists/create_playlist", {{"name", "Sillage check"}});
        const auto playlist = made["uri"].toString();
        const auto some = whole.first(qMin(100, int(whole.size())));
        live.ask("music/playlists/add_playlist_tracks",
                 {{"db_playlist_id", made["item_id"]},
                  {"uris", QJsonArray::fromStringList(keys(some))}});
        QTRY_COMPARE_WITH_TIMEOUT(list(Section::Detail, "", playlist, {}).size(), some.size(),
                                  60000);
        const auto listed = list(Section::Detail, "", playlist, {});
        for (const auto order : {Order::ByTitle, Order::ByArtist, Order::ByAlbum, Order::ByDuration,
                                 Order::AsListed}) {
            for (const bool reversed : {false, true}) {
                if (reversed && order == Order::AsListed)
                    continue;
                const auto page = list(Section::Detail, "", playlist, {order, reversed});
                // Every row still tells its place in the playlist.
                QCOMPARE(page.size(), listed.size());
                for (const auto &row : page)
                    QCOMPARE(row.key, listed[row.number - 1].key);
                const auto names = titles(page);
                // The server goes on after the chosen song as the page does.
                live.playback.playSongs({}, playlist, page[10].key, order, reversed);
                QTRY_COMPARE_WITH_TIMEOUT(live.playback.time.current.title, names[10], 10000);
                QTRY_COMPARE_WITH_TIMEOUT(live.held("name"), names.sliced(10), 10000);
                QCOMPARE(live.playback.time.origin.title, "Sillage check");
                // Two songs that a search found, then the rest after the second one.
                live.playback.playSongs({page[3].key, page[7].key}, playlist, page[8].key, order,
                                        reversed);
                QTRY_COMPARE_WITH_TIMEOUT(live.playback.time.current.title, names[3], 10000);
                QTRY_COMPARE_WITH_TIMEOUT(
                    live.held("name"), (QStringList{names[3], names[7]} + names.sliced(8)), 10000);
            }
        }
        live.playback.control(Action::Stop);
        live.ask("music/library/remove_item",
                 {{"media_type", "playlist"}, {"library_item_id", made["item_id"]}});
        QCOMPARE(warnings.size(), 0);
        QCOMPARE(failed.size(), 0);
    }
};
QTEST_GUILESS_MAIN(LibraryTest)
#include "library.moc"
