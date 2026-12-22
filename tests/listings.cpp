#include "mauri.h"
#include "musicassistant.h"
#include "playback.h"
#include <QJsonDocument>
#include <QSignalSpy>
#include <QTest>
#include <QWebSocket>
#include <QWebSocketServer>
#include <optional>

// The pages of artists and albums join the library with what the music services list. Shapes
// recorded from Music Assistant 2.11.0, with synthetic names and IDs.
namespace {
const QString service = "apple_music--a";

QJsonObject copyOf(const QString &id, const QString &url = {}) {
    return {{"provider_domain", "apple_music"},
            {"provider_instance", service},
            {"item_id", id},
            {"available", true},
            {"url", url}};
}
QJsonObject item(const QString &provider, const QString &kind, const QString &id,
                 const QString &name, QJsonObject extra = {}) {
    QJsonObject all{{"provider", provider},
                    {"item_id", id},
                    {"name", name},
                    {"media_type", kind},
                    {"uri", mediaUri(provider, kind, id)}};
    for (auto it = extra.begin(); it != extra.end(); ++it)
        all[it.key()] = it.value();
    return all;
}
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
QStringList keys(const QList<Media> &rows) {
    QStringList all;
    for (const auto &row : rows)
        all << row.key;
    return all;
}

// A server that answers from a table, and keeps some answers back.
class Server : public QWebSocketServer {
  public:
    using Answer = std::function<std::optional<QJsonValue>(const QJsonObject &)>;
    Server() : QWebSocketServer("listings", NonSecureMode) {
        if (!listen(QHostAddress::LocalHost))
            qFatal("No port for the test server");
        connect(this, &QWebSocketServer::newConnection, this, [this] {
            socket = nextPendingConnection();
            socket->setParent(this);
            socket->sendTextMessage(R"({"schema_version":65})");
            connect(socket, &QWebSocket::textMessageReceived, this, &Server::receive);
        });
    }
    QUrl url() const { return QUrl("http://127.0.0.1:" + QString::number(serverPort())); }
    QHash<QString, Answer> answers;
    // Items by address, for music/item_by_uri.
    QHash<QString, QJsonObject> records;
    // The songs of albums, by address.
    QHash<QString, QJsonArray> albums;
    QList<std::pair<QString, QJsonObject>> asked;
    // Answers about this place wait for release().
    QString late;
    QList<QJsonObject> waiting;
    void letGo() {
        late.clear();
        for (const auto &answer : std::exchange(waiting, {}))
            socket->sendTextMessage(QJsonDocument(answer).toJson());
    }
    QList<QJsonObject> of(const QString &command) const {
        QList<QJsonObject> found;
        for (const auto &[name, args] : asked)
            if (name == command)
                found << args;
        return found;
    }

  private:
    QWebSocket *socket = nullptr;
    void receive(const QString &message) {
        const auto request = QJsonDocument::fromJson(message.toUtf8()).object();
        const auto command = request["command"].toString();
        const auto args = request["args"].toObject();
        asked.append({command, args});
        QJsonObject response{{"message_id", request["message_id"]}};
        const auto place = args.contains("uri") ? parseMediaUri(args["uri"].toString()).provider
                                                : args["provider_instance_id_or_domain"].toString();
        std::optional<QJsonValue> result = QJsonValue(QJsonArray{});
        if (command == "auth")
            result = QJsonObject{{"user", QJsonObject{{"role", "user"}}}};
        else if (answers.contains(command))
            result = answers[command](args);
        else if (command == "music/item_by_uri") {
            const auto uri = args["uri"].toString();
            result = records.contains(uri) ? std::optional<QJsonValue>(records[uri]) : std::nullopt;
        } else if (command == "music/albums/album_tracks") {
            const auto uri = mediaUri(place, "album", args["item_id"].toString());
            result = albums.contains(uri) ? std::optional<QJsonValue>(albums[uri]) : std::nullopt;
        }
        if (result)
            response["result"] = *result;
        else
            response["error_code"] = 1;
        if (!late.isEmpty() && place == late)
            waiting << response;
        else
            socket->sendTextMessage(QJsonDocument(response).toJson());
    }
};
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
    struct Client {
        MusicAssistant source;
        Playback playback{source};
        QSignalSpy results{&source, &Provider::results}, failed{&source, &Provider::browseFailed};
        void open(const Server &server) {
            source.session.open(server.url(), "secret");
            QTRY_VERIFY(source.session.online);
        }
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
        const QString play = "player_queues/play_media";
        client.source.play(album, "library://track/5", false);
        QTRY_COMPARE(server.of(play).size(), 1);
        QCOMPARE(server.of(play)[0]["media"].toString(), service + "://album/2001");
        QCOMPARE(server.of(play)[0]["start_item"].toString(), "apple_music://track/1002");
        client.source.play(album, "", true);
        client.source.enqueue(album, true);
        QTRY_COMPARE(server.of(play).size(), 3);
        QCOMPARE(server.of(play)[1]["media"].toString(), service + "://album/2001");
        QVERIFY(!server.of(play)[1].contains("start_item"));
        QCOMPARE(server.of(play)[2]["media"].toString(), service + "://album/2001");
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
        const QString play = "player_queues/play_media";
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
