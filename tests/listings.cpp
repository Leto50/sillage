#include "scripted_server.h"

// The pages of artists and albums join the library with what the music services list. Shapes
// recorded from Music Assistant 2.11.0, with synthetic names and IDs.
namespace {
QJsonObject picture(const QString &name) {
    return {{"images", QJsonArray{QJsonObject{{"type", "thumb"},
                                              {"path", "https://example.test/" + name},
                                              {"remotely_accessible", true}}}}};
}
// A song as Apple Music gives it: the web address holds the only number of its album.
QJsonObject song(const QString &id, const QString &name, const QString &album,
                 QJsonObject extra = {}) {
    QJsonObject all{
        {"provider_mappings",
         QJsonArray{copyOf(id, "https://music.apple.com/fr/album/a-name/" + album + "?i=" + id)}},
        {"metadata", picture("song-" + id)}};
    for (auto it = extra.begin(); it != extra.end(); ++it)
        all[it.key()] = it.value();
    return item("apple_music", "track", id, name, all);
}
QJsonObject release(const QString &id, const QString &name, int year, QJsonObject extra = {}) {
    QJsonObject all{{"provider_mappings", QJsonArray{copyOf(id)}},
                    {"metadata", picture("album-" + id)},
                    {"album_type", "album"},
                    {"year", year}};
    for (auto it = extra.begin(); it != extra.end(); ++it)
        all[it.key()] = it.value();
    return item("apple_music", "album", id, name, all);
}
QJsonObject reference(const QString &provider, const QString &kind, const QString &id,
                      const QString &name) {
    return item(provider, kind, id, name);
}
// The library's own row of a song of this service.
QJsonObject owned(const QJsonObject &song, const QString &id, const QString &album,
                  const QString &albumName) {
    auto all = song;
    all["provider"] = "library";
    all["item_id"] = id;
    all["uri"] = "library://track/" + id;
    all["favorite"] = true;
    all["album"] = reference("library", "album", album, albumName);
    return all;
}
} // namespace

class ListingsTest : public QObject {
    Q_OBJECT
    // The library knows this album by its name only, and has one of its three songs.
    static void addNamedAlbum(Server &server) {
        const auto second = song("1002", "Second", "2001");
        server.records.insert("library://album/12",
                              item("library", "album", "12", "Estuary",
                                   {{"provider_mappings", QJsonArray{copyOf("Estuary")}},
                                    {"album_type", "unknown"},
                                    {"favorite", true}}));
        server.records.insert(
            service + "://album/2001",
            release("2001", "Estuary", 2019,
                    {{"artists", QJsonArray{reference("apple_music", "artist", "31", "Alma")}}}));
        server.albums.insert("library://album/12", QJsonArray{owned(second, "5", "12", "Estuary")});
        server.albums.insert(
            service + "://album/2001",
            QJsonArray{song("1001", "First", "2001"), second, song("1003", "Third", "2001")});
    }
    static constexpr auto playMedia = "player_queues/play_media";
    // A speaker that plays from this collection, or from none, until its queue ends.
    static void addSpeaker(Server &server, const QJsonObject *container, const bool *ended) {
        server.answers.insert("auth/scopes", [](const QJsonObject &) {
            return QJsonObject{{"user", QJsonArray{"*"}}};
        });
        server.answers.insert("players/all", [](const QJsonObject &) {
            return QJsonArray{QJsonObject{{"player_id", "speaker"}, {"name", "Speaker"}}};
        });
        server.answers.insert("player_queues/get_active_queue", [=](const QJsonObject &) {
            QJsonObject entry{{"queue_item_id", "1"}, {"media_item", song("1002", "Second", "9")}};
            if (!container->isEmpty())
                entry["origin"] = QJsonObject{{"container", *container}};
            return QJsonObject{{"queue_id", "speaker"}, {"state", *ended ? "idle" : "playing"},
                               {"ended", *ended},       {"items", 1},
                               {"current_index", 0},    {"current_item", entry}};
        });
    }
    struct Client {
        MusicAssistant source;
        Playback playback{source};
        QSignalSpy results{&source, &Provider::results}, failed{&source, &Provider::browseFailed};
        void open(const Server &server) {
            source.session.open(server.url(), "secret");
            QTRY_VERIFY(source.session.online);
        }
        // With a player, so that the server tells what plays. The rights of the account come a
        // little later, and nothing joins the queue before.
        void listen(const Server &server) {
            open(server);
            QTRY_COMPARE(playback.deviceModel()->count(), 1);
            playback.choose("speaker");
            QTRY_VERIFY(!server.of("player_queues/get_active_queue").isEmpty());
            QTRY_VERIFY(playback.canEnqueue());
        }
        QStringList origins() const { return playback.state()["originKeys"].toStringList(); }
        QList<Media> rows(int at = 0) const { return results[at][1].value<QList<Media>>(); }
        bool partial(int at = 0) const { return results[at][2].toBool(); }
    };

  private slots:
    void wholeAlbum() {
        Server server;
        addNamedAlbum(server);
        Client client;
        client.open(server);
        const QString album = "library://album/12";
        client.source.browse(1, Section::Detail, "", album, 0);
        QTRY_COMPARE(client.results.size(), 1);
        QVERIFY(!client.partial());
        // The song of the library stays itself, at its place in the album.
        QCOMPARE(keys(client.rows()), QStringList({"apple_music://track/1001", "library://track/5",
                                                   "apple_music://track/1003"}));
        QCOMPARE(client.rows()[1].favorite, true);
        for (const auto &row : client.rows())
            QCOMPARE(row.album.key, album);
        const auto header = client.playback.resolvedMedia(album);
        QCOMPARE(header["art"].toString(), "https://example.test/album-2001");
        QCOMPARE(header["year"].toInt(), 2019);
        QCOMPARE(header["albumType"].toString(), "album");
        QCOMPARE(header["favorite"], true);
        QCOMPARE(header["artists"].toList().size(), 1);

        // The library's album holds one song, so the whole one plays, from the chosen song on.
        const QString play = playMedia;
        client.source.play(album, "library://track/5", false);
        QTRY_COMPARE(server.of(play).size(), 1);
        QCOMPARE(server.of(play)[0]["media"].toString(), service + "://album/2001");
        QCOMPARE(server.of(play)[0]["start_item"].toString(), "apple_music://track/1002");
        client.source.play(album, "", true);
        client.source.enqueue(album, true);
        QTRY_COMPARE(server.of(play).size(), 3);
        QCOMPARE(server.of(play)[1]["media"].toString(), service + "://album/2001");
        QVERIFY(!server.of(play)[1].contains("start_item"));
        QCOMPARE(server.of(play)[2]["media"].toArray(), QJsonArray{service + "://album/2001"});
        // Nothing would play from a song that the service does not list there.
        client.source.play(album, "library://track/99", false);
        QTRY_COMPARE(server.of(play).size(), 4);
        QCOMPARE(server.of(play)[3]["media"].toString(), album);
        QCOMPARE(server.of(play)[3]["start_item"].toString(), "library://track/99");
    }
    void albumPlayedFromACard() {
        Server server;
        addNamedAlbum(server);
        server.records.insert("library://album/13",
                              item("library", "album", "13", "Ritual",
                                   {{"provider_mappings", QJsonArray{copyOf("2002")}}}));
        Client client;
        client.open(server);
        const QString play = playMedia;
        client.source.play("library://album/12", "", false);
        QTRY_COMPARE(server.of(play).size(), 1);
        QCOMPARE(server.of(play)[0]["media"].toString(), service + "://album/2001");
        // The server knows this one. The second time, there is nothing left to ask.
        client.source.play("library://album/13", "", false);
        QTRY_COMPARE(server.of(play).size(), 2);
        QCOMPARE(server.of(play)[1]["media"].toString(), "library://album/13");
        const auto before = server.asked.size();
        client.source.play("library://album/13", "", false);
        QTRY_COMPARE(server.asked.size(), before + 1);
        // Only the last choice plays.
        emit client.source.session.event("media_item_updated", "library://album/12", {});
        client.source.play("library://album/12", "", false);
        client.source.play("library://track/5", "", false);
        QTRY_COMPARE(server.of(play).size(), 4);
        QTest::qWait(100);
        QCOMPARE(server.of(play).size(), 4);
        QCOMPARE(server.of(play)[3]["media"].toString(), "library://track/5");
    }
    void albumChangedAtTheServer() {
        Server server;
        addNamedAlbum(server);
        Client client;
        client.open(server);
        const QString album = "library://album/12", whole = service + "://album/2001";
        const auto played = [&] {
            const auto request = server.of(playMedia).last();
            return QStringList{request["media"].toString(), request["start_item"].toString()};
        };
        // Its page was never read, and yet this song is at the service only.
        client.source.play(album, "apple_music://track/1003", false);
        QTRY_COMPARE(server.of(playMedia).size(), 1);
        QCOMPARE(played(), QStringList({whole, "apple_music://track/1003"}));

        client.source.browse(1, Section::Detail, "", album, 0);
        QTRY_COMPARE(client.results.size(), 1);
        // The server completes its items in the background, while their page is open.
        emit client.source.session.event("media_item_updated", album, {});
        client.source.play(album, "apple_music://track/1003", false);
        QTRY_COMPARE(server.of(playMedia).size(), 2);
        QCOMPARE(played(), QStringList({whole, "apple_music://track/1003"}));
        client.source.play(album, "library://track/5", false);
        QTRY_COMPARE(server.of(playMedia).size(), 3);
        QCOMPARE(played(), QStringList({whole, "apple_music://track/1002"}));
        // The place is still known when the server no longer answers about the album.
        server.records.remove(album);
        emit client.source.session.event("media_item_updated", album, {});
        client.source.play(album, "library://track/5", false);
        QTRY_COMPARE(server.of(playMedia).size(), 4);
        QCOMPARE(played(), QStringList({whole, "apple_music://track/1002"}));
        // Its songs are elsewhere once the album is.
        addNamedAlbum(server);
        server.albums.insert(
            album, QJsonArray{owned(song("1002", "Second", "2009"), "5", "12", "Estuary")});
        emit client.source.session.event("media_item_updated", album, {});
        client.source.play(album, "library://track/5", false);
        QTRY_COMPARE(server.of(playMedia).size(), 5);
        QCOMPARE(played(), QStringList({album, "library://track/5"}));
    }
    // An output in a group plays the queue of that group, which the server names a little later.
    void songsForAGroup() {
        Server server;
        const QJsonObject nowhere;
        const bool ended = false;
        addSpeaker(server, &nowhere, &ended);
        server.answers.insert("player_queues/get_active_queue", [](const QJsonObject &) {
            return QJsonObject{{"queue_id", "group"}, {"state", "idle"}};
        });
        server.answers.insert("player_queues/items", [](const QJsonObject &args) {
            return args["queue_id"].toString() == "group"
                       ? QJsonArray{QJsonObject{{"queue_item_id", "ours"}}}
                       : QJsonArray();
        });
        server.answers.insert(playMedia, [](const QJsonObject &) { return QJsonValue(); });
        Client client;
        client.open(server);
        QTRY_COMPARE(client.playback.deviceModel()->count(), 1);
        client.playback.choose("speaker");
        client.playback.playSongs({"library://track/1", "library://track/2"});
        QTRY_COMPARE(server.of(playMedia).size(), 2);
        QCOMPARE(server.of(playMedia)[0]["queue_id"].toString(), "speaker");
        QCOMPARE(server.of(playMedia)[1]["queue_id"].toString(), "group");
        QCOMPARE(server.of(playMedia)[1]["option"].toString(), "add");
    }
    void songsOfAList() {
        Server server;
        const QJsonObject nowhere;
        const bool ended = false;
        addSpeaker(server, &nowhere, &ended);
        QStringList songs;
        for (int at = 0; at < 25; ++at)
            songs << "library://track/" + QString::number(at);
        // The first entry changes when somebody else fills the queue.
        QString head = "ours";
        server.answers.insert("player_queues/items", [&](const QJsonObject &) {
            return QJsonArray{QJsonObject{{"queue_item_id", head}}};
        });
        // The second part has no song that the server finds.
        std::function<void()> onPart;
        server.answers.insert(playMedia, [&](const QJsonObject &args) -> std::optional<QJsonValue> {
            if (args["option"] == "add" && onPart)
                onPart();
            if (args["media"].toArray().contains("library://track/11"))
                return std::nullopt;
            return QJsonValue();
        });
        Client client;
        client.listen(server);
        client.playback.playSongs(songs);
        QTRY_COMPARE(server.of(playMedia).size(), 4);
        QTest::qWait(100);
        const auto requests = server.of(playMedia);
        QCOMPARE(requests.size(), 4);
        // The chosen song starts alone and at once, in the order of the list.
        QCOMPARE(requests[0]["media"].toString(), songs[0]);
        QCOMPARE(requests[0]["option"].toString(), "replace");
        QCOMPARE(requests[0]["shuffle"], QJsonValue(false));
        QStringList added;
        for (const auto &request : requests.sliced(1)) {
            QCOMPARE(request["option"].toString(), "add");
            QCOMPARE(request["queue_id"].toString(), "speaker");
            QVERIFY(request["media"].toArray().size() <= 10);
            for (const QJsonValue song : request["media"].toArray())
                added << song.toString();
        }
        QCOMPARE(added, songs.sliced(1));

        // Another choice ends the list, and so does an emptied queue.
        onPart = [&] { client.playback.play("library://track/99"); };
        client.playback.playSongs(songs);
        QTRY_COMPARE(server.of(playMedia).size(), 7);
        QTest::qWait(100);
        QCOMPARE(server.of(playMedia).size(), 7);
        QCOMPARE(server.of(playMedia).last()["media"].toString(), "library://track/99");
        onPart = [&] { client.source.clearUpcoming(); };
        client.playback.playSongs(songs);
        QTRY_COMPARE(server.of(playMedia).size(), 9);
        QTest::qWait(100);
        QCOMPARE(server.of(playMedia).size(), 9);
        // What another client plays there does not get the rest of the list.
        onPart = [&] { head = "theirs"; };
        client.playback.playSongs(songs);
        QTRY_COMPARE(server.of(playMedia).size(), 11);
        QTest::qWait(100);
        QCOMPARE(server.of(playMedia).size(), 11);
        // A list of one song asks for nothing else.
        onPart = {};
        client.playback.playSongs({"", "library://track/7"});
        QTRY_COMPARE(server.of(playMedia).size(), 12);
        QTest::qWait(50);
        QCOMPARE(server.of(playMedia).size(), 12);
        QCOMPARE(server.of(playMedia).last()["media"].toString(), "library://track/7");
        client.playback.playSongs({});
        QTest::qWait(50);
        QCOMPARE(server.of(playMedia).size(), 12);
    }
    // Several songs join a queue at once and keep their order. Each request that plays next goes
    // right after the current entry, so the last songs go first.
    void songsThatJoin_data() {
        QTest::addColumn<int>("schema");
        QTest::addColumn<QJsonObject>("state");
        QTest::addColumn<bool>("next");
        QTest::addColumn<int>("count");
        QTest::addColumn<QStringList>("parts");
        const QJsonObject shuffled{{"shuffle_enabled", true}};
        QTest::newRow("behind the others") << 65 << QJsonObject{} << false << 25
                                           << QStringList{"add 0-9", "add 10-19", "add 20-24"};
        QTest::newRow("next") << 65 << QJsonObject{} << true << 25
                              << QStringList{"next 15-24", "next 5-14", "next 0-4"};
        QTest::newRow("one song") << 65 << QJsonObject{} << true << 1 << QStringList{"next 0-0"};
        // The older server keeps only the first song of a request in its place.
        QTest::newRow("next, shuffled")
            << 65 << shuffled << true << 3 << QStringList{"next 2-2", "next 1-1", "next 0-0"};
        QTest::newRow("next, shuffled by a newer server")
            << 133 << shuffled << true << 12 << QStringList{"next 2-11", "next 0-1"};
        // Nothing plays that they could follow.
        QTest::newRow("next, in an empty queue")
            << 65 << QJsonObject{{"items", 0}} << true << 12 << QStringList{"add 0-9", "add 10-11"};
        QTest::newRow("next, at the end of the queue") << 65 << QJsonObject{{"ended", true}} << true
                                                       << 12 << QStringList{"add 0-9", "add 10-11"};
    }
    void songsThatJoin() {
        QFETCH(int, schema);
        QFETCH(QJsonObject, state);
        QFETCH(bool, next);
        QFETCH(int, count);
        QFETCH(QStringList, parts);
        Server server;
        server.schema = schema;
        const QJsonObject nowhere;
        const bool ended = false;
        addSpeaker(server, &nowhere, &ended);
        server.answers.insert("player_queues/get_active_queue", [&](const QJsonObject &) {
            QJsonObject queue{
                {"queue_id", "speaker"}, {"state", "playing"}, {"items", 4}, {"current_index", 0}};
            for (auto it = state.begin(); it != state.end(); ++it)
                queue[it.key()] = it.value();
            return queue;
        });
        server.answers.insert("player_queues/items", [](const QJsonObject &) {
            return QJsonArray{QJsonObject{{"queue_item_id", "ours"}}};
        });
        server.answers.insert(playMedia, [](const QJsonObject &) { return QJsonValue(); });
        Client client;
        client.listen(server);
        QTRY_VERIFY(client.playback.state()["playing"].toBool());
        QStringList songs;
        for (int at = 0; at < count; ++at)
            songs << "library://track/" + QString::number(at);
        client.playback.enqueueSongs(songs, next);
        QTRY_COMPARE(server.of(playMedia).size(), parts.size());
        QTest::qWait(50);
        QStringList sent;
        for (const auto &request : server.of(playMedia)) {
            const auto media = request["media"].toArray();
            QCOMPARE(request["queue_id"].toString(), "speaker");
            const auto first = songs.indexOf(media.first().toString());
            for (qsizetype at = 0; at < media.size(); ++at)
                QCOMPARE(media.at(at).toString(), songs[first + at]);
            sent << QString("%1 %2-%3")
                        .arg(request["option"].toString())
                        .arg(first)
                        .arg(first + media.size() - 1);
        }
        QCOMPARE(sent, parts);
    }
    void songsThatJoinAnotherTime() {
        Server server;
        const QJsonObject nowhere;
        const bool ended = false;
        addSpeaker(server, &nowhere, &ended);
        server.answers.insert("player_queues/items", [](const QJsonObject &) {
            return QJsonArray{QJsonObject{{"queue_item_id", "ours"}}};
        });
        // The server finds none of the first ten songs.
        server.answers.insert(playMedia, [&](const QJsonObject &args) -> std::optional<QJsonValue> {
            if (args["media"].toArray().contains("library://track/3"))
                return std::nullopt;
            return QJsonValue();
        });
        Client client;
        client.listen(server);
        int refusals = 0;
        connect(&client.source.session, &Session::commandRejected, this,
                [&](const QString &command) { refusals += command == playMedia; });
        QStringList songs;
        for (int at = 0; at < 25; ++at)
            songs << "library://track/" + QString::number(at);
        client.playback.enqueueSongs(songs, false);
        QTRY_COMPARE(server.of(playMedia).size(), 3);
        // The user learns why some are missing, and the others are there.
        QCOMPARE(refusals, 1);
        // An emptied queue takes songs again.
        client.source.clearUpcoming();
        client.playback.enqueueSongs(songs, false);
        QTRY_COMPARE(server.of(playMedia).size(), 6);
        // Another choice replaces the queue, so what was still to come does not join it. One part
        // at most was on its way.
        client.playback.enqueueSongs(songs, false);
        client.playback.play("library://album/40");
        QTRY_VERIFY(server.of(playMedia).last()["option"] == "replace");
        const auto sent = server.of(playMedia).size();
        QVERIFY(sent <= 8);
        QTest::qWait(100);
        QCOMPARE(server.of(playMedia).size(), sent);
        // Nothing to add asks for nothing.
        client.playback.enqueueSongs({}, true);
        client.playback.enqueueSongs({""}, true);
        QTest::qWait(50);
        QCOMPARE(server.of(playMedia).size(), sent);
    }
    // A part of the list may be on its way when the user empties the queue. It leaves with the
    // rest.
    void emptiedList() {
        Server server;
        const QJsonObject nowhere;
        const bool ended = false;
        addSpeaker(server, &nowhere, &ended);
        QStringList queue{"first"};
        server.answers.insert("player_queues/items", [&](const QJsonObject &args) {
            QJsonArray rows;
            for (const auto &id : queue.mid(args["offset"].toInt(), args["limit"].toInt()))
                rows << QJsonObject{{"queue_item_id", id}};
            return rows;
        });
        server.answers.insert("player_queues/delete_item", [&](const QJsonObject &args) {
            queue.removeOne(args["item_id_or_index"].toString());
            return QJsonValue();
        });
        server.answers.insert(playMedia, [&](const QJsonObject &args) {
            if (args["option"] == "add")
                server.late = playMedia;
            return QJsonValue();
        });
        Client client;
        client.listen(server);
        QStringList songs;
        for (int at = 0; at < 25; ++at)
            songs << "library://track/" + QString::number(at);
        client.playback.playSongs(songs);
        QTRY_COMPARE(server.waiting.size(), 1);
        client.source.clearUpcoming();
        QTRY_VERIFY(!server.of("player_queues/items").isEmpty());
        QTest::qWait(50);
        queue << "second" << "third";
        server.letGo();
        QTRY_COMPARE(queue, QStringList{"first"});
        QTest::qWait(50);
        QCOMPARE(server.of(playMedia).size(), 2);

        // What the user chose since then stays.
        client.playback.playSongs(songs);
        QTRY_COMPARE(server.waiting.size(), 1);
        client.source.clearUpcoming();
        client.playback.play("library://album/40");
        QTRY_COMPARE(server.of(playMedia).size(), 5);
        queue = {"album", "side"};
        server.letGo();
        QTest::qWait(100);
        QCOMPARE(queue, QStringList({"album", "side"}));
    }
    void namesOfWhatPlays() {
        Server server;
        addNamedAlbum(server);
        // The server names the album of the page the way the music service does.
        QJsonObject container = reference("apple_music", "album", "2001", "Estuary");
        bool ended = false;
        addSpeaker(server, &container, &ended);
        Client client;
        client.listen(server);
        QTRY_COMPARE(client.origins(), QStringList{"apple_music://album/2001"});
        const QString page = "library://album/12";
        client.source.browse(1, Section::Detail, "", page, 0);
        QTRY_COMPARE(client.origins(), QStringList({"apple_music://album/2001", page}));

        // A card may lead to an album that the library holds under another address.
        const QString card = service + "://album/77";
        server.answers.insert(playMedia, [&](const QJsonObject &) -> std::optional<QJsonValue> {
            container = reference("library", "album", "40", "Ritual");
            return QJsonValue();
        });
        client.playback.play(card);
        QTRY_COMPARE(client.origins(), QStringList({"library://album/40", card}));
        // Refused, so the card is not what plays.
        const QString refused = service + "://album/78";
        server.answers.insert(playMedia, [](const QJsonObject &) { return std::nullopt; });
        QSignalSpy failures(&client.playback, &Playback::failure);
        client.playback.play(refused);
        QTRY_COMPARE(failures.size(), 1);
        container = reference("library", "album", "41", "Void");
        emit client.source.session.event("queue_updated", "speaker", {});
        QTRY_COMPARE(client.origins(), QStringList{"library://album/41"});
        // A song on its own comes from nowhere.
        server.answers.insert(playMedia, [&](const QJsonObject &) -> std::optional<QJsonValue> {
            container = {};
            return QJsonValue();
        });
        client.playback.play("library://track/5");
        QTRY_VERIFY(client.origins().isEmpty());
        container = reference("library", "album", "42", "Canopy");
        emit client.source.session.event("queue_updated", "speaker", {});
        QTRY_COMPARE(client.origins(), QStringList{"library://album/42"});
        // The server stays on the last song of a queue that it played to the end.
        QVERIFY(!client.playback.state()["ended"].toBool());
        ended = true;
        emit client.source.session.event("queue_updated", "speaker", {});
        QTRY_VERIFY(client.playback.state()["ended"].toBool());
        QCOMPARE(client.playback.state()["current"].toMap()["title"].toString(), "Second");
    }
    // The report of a first choice may come once the user already made a second one.
    void namesOfQuickChoices() {
        Server server;
        QJsonObject container = reference("library", "album", "50", "Before");
        const bool ended = false;
        addSpeaker(server, &container, &ended);
        Client client;
        client.listen(server);
        QTRY_COMPARE(client.origins(), QStringList{"library://album/50"});
        const QString first = service + "://album/60", second = service + "://album/61";
        server.late = playMedia;
        client.playback.play(first);
        client.playback.play(second);
        QTRY_COMPARE(server.of(playMedia).size(), 2);
        container = reference("library", "album", "51", "First");
        emit client.source.session.event("queue_updated", "speaker", {});
        QTRY_COMPARE(client.origins().value(0), "library://album/51");
        QCOMPARE(client.origins().size(), 1);
        container = reference("library", "album", "52", "Second");
        server.letGo();
        QTRY_COMPARE(client.origins(), QStringList({"library://album/52", second}));
        container = reference("library", "album", "51", "First");
        emit client.source.session.event("queue_updated", "speaker", {});
        QTRY_COMPARE(client.origins(), QStringList{"library://album/51"});
    }
    void lateService() {
        Server server;
        addNamedAlbum(server);
        server.late = service;
        Client client;
        client.open(server);
        client.source.browse(4, Section::Detail, "", "library://album/12", 0);
        // The page does not wait for a slow service.
        QTRY_COMPARE_WITH_TIMEOUT(client.results.size(), 1, 4000);
        QVERIFY(client.partial());
        QCOMPARE(keys(client.rows()), QStringList({"library://track/5"}));
        // Until then, the album has the picture of its song.
        QCOMPARE(client.playback.resolvedMedia("library://album/12")["art"].toString(),
                 "https://example.test/song-1002");
        server.letGo();
        QTRY_COMPARE(client.results.size(), 2);
        QCOMPARE(client.results[1][0].toInt(), 4);
        QVERIFY(!client.partial(1));
        QCOMPARE(client.rows(1).size(), 3);
        QCOMPARE(client.playback.resolvedMedia("library://album/12")["art"].toString(),
                 "https://example.test/album-2001");
    }
    void failingService() {
        Server server;
        addNamedAlbum(server);
        server.records.remove(service + "://album/2001");
        server.albums.remove(service + "://album/2001");
        Client client;
        client.open(server);
        client.source.browse(5, Section::Detail, "", "library://album/12", 0);
        QTRY_COMPARE(client.results.size(), 1);
        QVERIFY(!client.partial());
        QCOMPARE(keys(client.rows()), QStringList({"library://track/5"}));
        // An unknown album fails as a whole.
        client.source.browse(6, Section::Detail, "", "library://album/404", 0);
        QTRY_COMPARE(client.failed.size(), 1);
        QCOMPARE(client.failed[0][0].toInt(), 6);
    }
    void artistCatalog() {
        Server server;
        addNamedAlbum(server);
        const auto second = song("1002", "Second", "2001", {{"external_ids", QJsonArray{}}});
        // Apple Music ranks songs without telling the numbers of their artists and albums.
        auto hit = song("1009", "Hit", "2003",
                        {{"artists", QJsonArray{reference(service, "artist", "Alma", "Alma"),
                                                reference(service, "artist", "Guest", "Guest")}},
                         {"album", reference(service, "album", "Tides", "Tides")}});
        // The library has the same recording from another album.
        auto single = song("1010", "Shared", "2005");
        single["external_ids"] = QJsonArray{QJsonArray{"isrc", "FR0000000001"}};
        auto ranked = song("1011", "Shared", "2003");
        ranked["external_ids"] = single["external_ids"];
        const auto artist = item("library", "artist", "7", "Alma",
                                 {{"provider_mappings", QJsonArray{copyOf("31")}}});
        server.records.insert("library://artist/7", artist);
        server.answers.insert("music/artists/top_tracks", [&](const QJsonObject &args) {
            return args["item_id"] == "7" ? QJsonArray{hit, ranked} : QJsonArray{};
        });
        server.answers.insert("music/artists/artist_tracks", [&](const QJsonObject &) {
            return QJsonArray{owned(second, "5", "12", "Estuary"),
                              owned(single, "6", "14", "Shared")};
        });
        const auto named = server.records["library://album/12"];
        server.answers.insert("music/artists/artist_albums", [&](const QJsonObject &args) {
            if (args["provider_instance_id_or_domain"] == "library")
                return QJsonArray{named, item("library", "album", "14", "Shared",
                                              {{"provider_mappings", QJsonArray{copyOf("2005")}},
                                               {"album_type", "single"},
                                               {"year", 2020}})};
            return QJsonArray{
                release("2001", "Estuary", 2019),
                release("2003", "Tides", 2023, {{"metadata", QJsonObject{{"explicit", false}}}}),
                release("2004", "Tides", 2023, {{"metadata", QJsonObject{{"explicit", true}}}}),
                release("2005", "Shared", 2020, {{"album_type", "single"}}),
                release("2006", "Estuary", 2019, {{"album_type", "single"}}),
                release("2007", "Tides", 2023, {{"version", "Live"}})};
        });
        Client client;
        client.open(server);
        client.source.browse(7, Section::Detail, "", "library://artist/7", 0);
        QTRY_COMPARE(client.results.size(), 1);
        QVERIFY(!client.partial());
        QCOMPARE(server.of("music/artists/artist_albums").size(), 2);
        QCOMPARE(server.of("music/artists/artist_albums")[1]["item_id"].toString(), "31");
        const auto rows = client.rows();
        // The most played songs lead, then the other songs of the library. An owned recording takes
        // the place of its copy. The whole catalog follows: one row per release, and the explicit
        // one of two editions.
        QCOMPARE(keys(rows), QStringList({"apple_music://track/1009", "library://track/6",
                                          "library://track/5", "library://album/12",
                                          "library://album/14", "apple_music://album/2004",
                                          "apple_music://album/2006", "apple_music://album/2007"}));
        QVERIFY(rows[0].popular && rows[1].popular && !rows[2].popular);
        // Links lead to real pages: this artist, and the album in the address of the song.
        QCOMPARE(rows[0].artists[0].key, "library://artist/7");
        QCOMPARE(rows[0].album.key, service + "://album/2003");
        QCOMPARE(rows[0].album.title, "Tides");
        // The library did not know the year and the picture of its album.
        QCOMPARE(rows[3].year, 2019);
        QCOMPARE(rows[3].art, "https://example.test/album-2001");
        QCOMPARE(rows[3].albumType, "album");
        QCOMPARE(rows[3].favorite, true);
    }
    void artistKnownByName() {
        Server server;
        server.records.insert(
            service + "://artist/31",
            item("apple_music", "artist", "31", "Alma",
                 {{"provider_mappings", QJsonArray{copyOf("31")}}, {"metadata", picture("alma")}}));
        server.records.insert("library://artist/8",
                              item("library", "artist", "8", "Alma",
                                   {{"provider_mappings", QJsonArray{copyOf("Alma")}}}));
        server.answers.insert("music/search", [](const QJsonObject &args) -> QJsonValue {
            const bool known = args["search_query"] == "Alma";
            const auto found = [](const QString &id, const QString &name) {
                return item("apple_music", "artist", id, name,
                            {{"provider_mappings", QJsonArray{copyOf(id)}}});
            };
            return QJsonObject{
                {"artists", known ? QJsonArray{found("30", "Alma Mater"), found("31", "Alma")}
                                  : QJsonArray{}}};
        });
        QString owned = "2001";
        server.answers.insert("music/artists/artist_albums", [&](const QJsonObject &args) {
            if (args["provider_instance_id_or_domain"] == "library")
                return QJsonArray{item("library", "album", "12", "Estuary",
                                       {{"provider_mappings", QJsonArray{copyOf(owned)}}})};
            return QJsonArray{release("2001", "Estuary", 2019), release("2002", "Ritual", 2021)};
        });
        Client client;
        client.open(server);
        // The link of a song may hold a name where the number of the artist should be.
        const QString link = service + "://artist/Alma";
        client.source.browse(8, Section::Detail, "", link, 0);
        QTRY_COMPARE(client.results.size(), 1);
        QCOMPARE(client.rows().size(), 2);
        QCOMPARE(client.playback.resolvedMedia(link)["art"].toString(),
                 "https://example.test/alma");
        client.source.browse(9, Section::Detail, "", service + "://artist/Nobody", 0);
        QTRY_COMPARE(client.failed.size(), 1);
        // The library may have the artist by name too. Their common album proves who it is.
        client.source.browse(10, Section::Detail, "", "library://artist/8", 0);
        QTRY_COMPARE(client.results.size(), 2);
        QCOMPARE(keys(client.rows(1)),
                 QStringList({"library://album/12", "apple_music://album/2002"}));
        // Without one, it may be somebody else with the same name.
        owned = "9999";
        client.source.browse(11, Section::Detail, "", "library://artist/8", 0);
        QTRY_COMPARE(client.results.size(), 3);
        QCOMPARE(keys(client.rows(2)), QStringList({"library://album/12"}));
    }
    void songLinks() {
        MusicAssistant source;
        auto track = song("1001", "First", "2001");
        track["album"] = reference(service, "album", "Estuary", "Estuary");
        QCOMPARE(source.media(track).album.key, service + "://album/2001");
        QCOMPARE(source.media(track).album.title, "Estuary");
        // Known albums keep their address, and so does one whose number nothing tells.
        track["album"] = reference("library", "album", "12", "Estuary");
        QCOMPARE(source.media(track).album.key, "library://album/12");
        track["album"] = reference(service, "album", "2009", "Estuary");
        QCOMPARE(source.media(track).album.key, service + "://album/2009");
        track["album"] = reference(service, "album", "Estuary", "Estuary");
        track["provider_mappings"] = QJsonArray{copyOf("1001")};
        QCOMPARE(source.media(track).album.key, service + "://album/Estuary");
        // The address must be the one of this song.
        track["provider_mappings"] =
            QJsonArray{copyOf("1001", "https://music.apple.com/fr/album/x/2001?i=1002")};
        QCOMPARE(source.media(track).album.key, service + "://album/Estuary");
        QVERIFY(standsForName(service, "m.o.v.e"));
        QVERIFY(standsForName(service, "1989 (Deluxe)"));
        QVERIFY(!standsForName(service, "1440833098"));
        QVERIFY(!standsForName(service, "l.aBc-12"));
        // Every other service has IDs of its own shape.
        QVERIFY(!standsForName("filesystem_local--b", "Alma/Estuary"));
    }
    void borrowedCovers() {
        Server server;
        server.albums.insert("library://album/12",
                             QJsonArray{owned(song("1002", "Second", "2001"), "5", "12", "E")});
        server.answers.insert("music/albums/library_items", [](const QJsonObject &) {
            return QJsonArray{
                item("library", "album", "11", "Canopy", {{"metadata", picture("canopy")}}),
                item("library", "album", "12", "Estuary"), item("library", "album", "13", "Void")};
        });
        Client client;
        client.open(server);
        for (int visit = 0; visit < 2; ++visit) {
            client.source.browse(20 + visit, Section::Albums, "", "", 0);
            QTRY_COMPARE(client.results.size(), visit + 1);
            const auto rows = client.rows(visit);
            QCOMPARE(rows[0].art, "https://example.test/canopy");
            QCOMPARE(rows[1].art, "https://example.test/song-1002");
            QVERIFY(rows[2].art.isEmpty());
        }
        // The first visit asked for two pictures and got one. The second asked for the other again.
        const auto asked = server.of("music/albums/album_tracks");
        QCOMPARE(asked.size(), 3);
        QVERIFY(asked[0]["in_library_only"].toBool());
        QCOMPARE(asked[0]["limit"].toInt(), 1);
        QCOMPARE(asked[2]["item_id"].toString(), "13");
    }
};
QTEST_GUILESS_MAIN(ListingsTest)
#include "listings.moc"
