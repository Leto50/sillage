#include "musicassistant.h"
#include "playback.h"
#include <QFile>
#include <QJsonDocument>
#include <QSignalSpy>
#include <QTest>
#include <QWebSocket>
#include <QWebSocketServer>

namespace {
// Shapes recorded from Music Assistant 2.10.16 (schema 65) and 2.11.0, with synthetic names and
// IDs.
QJsonObject row(const QString &provider, const QString &id, const QString &name,
                bool enabled = true) {
    return {{"provider", provider},   {"item_id", id},
            {"name", name},           {"uri", provider + "://folder/" + id},
            {"media_type", "folder"}, {"is_playable", false},
            {"type", "default"},      {"enabled_by_default", enabled},
            {"items", QJsonArray{}}};
}
QJsonObject entry(const QString &uri, const QString &kind, const QString &name,
                  QJsonObject extra = {}) {
    QJsonObject item{{"uri", uri},     {"media_type", kind},  {"name", name},
                     {"provider", ""}, {"is_playable", true}, {"available", QJsonValue()}};
    for (auto it = extra.begin(); it != extra.end(); ++it)
        item[it.key()] = it.value();
    return item;
}
QStringList keys(const QList<Media> &items) {
    QStringList all;
    for (const auto &item : items)
        all << item.key;
    return all;
}
} // namespace

class RecommendationsTest : public QObject {
    Q_OBJECT
  private slots:
    void mapping() {
        QWebSocketServer server("recommendations", QWebSocketServer::NonSecureMode);
        QVERIFY(server.listen(QHostAddress::LocalHost));
        bool providersReadable = true;
        // What the listener turned on and off in the official client.
        QJsonObject choices{{"shown", QJsonArray{"service--1://folder/personal_stations"}},
                            {"hidden", QJsonArray{"service--1://folder/new_releases"}},
                            {"order", QJsonArray{}}};
        QList<QJsonObject> itemRequests;
        auto inlineRow = row("service--1", "personal_stations", "Personal stations", false);
        inlineRow["items"] = QJsonArray{
            entry("service--1://playlist/ra.1", "playlist", "Station", {{"is_dynamic", true}}),
            entry("service--1://radio/ra.2", "radio", "Station", {{"is_dynamic", true}}),
            entry("service--1://radio/3", "radio", "Broadcast", {{"is_dynamic", false}})};
        auto subtitled = row("recommendations", "recently_played", "Recently played");
        subtitled["subtitle"] = "Pick up where you left off";
        const QJsonArray rows{subtitled,
                              row("recommendations", "random_albums", "Random albums", false),
                              row("service--1", "new_releases", "New releases"),
                              inlineRow,
                              row("lastfm_recommendations", "similar_tracks", "Similar"),
                              row("recommendations", "", "No ID"),
                              row("recommendations", "broken", "Broken")};
        const QJsonArray similar{
            entry("service://artist/1", "artist", "Artist"),
            entry("service://track/2", "track", "Track",
                  {{"artists",
                    QJsonArray{QJsonObject{{"name", "Artist"}, {"uri", "service://artist/1"}}}}}),
            entry("library://radio/3", "radio", "Radio"),
            entry("library://album/4", "album", "Unplayable album", {{"is_playable", false}}),
            entry("library://playlist/5", "playlist", "Playlist"),
            entry("library://track/6", "track", "Missing", {{"available", false}}),
            entry("library://podcast/7", "podcast", "Podcast"),
            entry("library://audiobook/8", "audiobook", "Audiobook"),
            entry("recommendations://folder", "folder", "Folder"),
            entry("library://genre/9", "genre", "Genre"),
            entry("x://thing/10", "thing", "Unknown"),
            QJsonObject{{"uri", "library://track/11"}, {"name", "No type"}}};
        QWebSocket *socket = nullptr;
        connect(&server, &QWebSocketServer::newConnection, this, [&] {
            socket = server.nextPendingConnection();
            socket->setParent(&server);
            socket->sendTextMessage(QJsonDocument(QJsonObject{{"schema_version", 65}}).toJson());
            connect(socket, &QWebSocket::textMessageReceived, socket, [&](QString message) {
                const auto request = QJsonDocument::fromJson(message.toUtf8()).object();
                const auto cmd = request["command"].toString();
                const auto args = request["args"].toObject();
                QJsonObject response{{"message_id", request["message_id"]}};
                const auto reject = [&] {
                    response["error_code"] = 1;
                    response["details"] = "Unavailable";
                };
                if (cmd == "auth") {
                    response["result"] = QJsonObject{
                        {"user",
                         QJsonObject{{"role", "user"},
                                     {"preferences", QJsonObject{{"discover.rows", choices}}}}}};
                } else if (cmd == "providers") {
                    if (providersReadable)
                        response["result"] = QJsonArray{
                            QJsonObject{{"instance_id", "recommendations"},
                                        {"name", "Library Recommendations"}},
                            QJsonObject{{"instance_id", "service--1"}, {"name", "Service"}},
                            QJsonObject{{"instance_id", "lastfm_recommendations"},
                                        {"name", "Last.fm"}}};
                    else
                        reject();
                } else if (cmd == "music/recommendations") {
                    response["result"] = rows;
                } else if (cmd == "music/recommendations/items") {
                    itemRequests.append(args);
                    if (args["item_id"] == "similar_tracks")
                        response["result"] = similar;
                    else if (args["item_id"] == "recently_played")
                        response["result"] = QJsonArray{};
                    else
                        reject();
                } else {
                    response["result"] = QJsonArray{};
                }
                socket->sendTextMessage(QJsonDocument(response).toJson());
            });
        });
        MusicAssistant ma;
        Playback playback(ma);
        QVERIFY(playback.supports(Feature::Discovery));
        QSignalSpy listed(&ma, &Provider::shelves), loaded(&ma, &Provider::shelfItems),
            failed(&ma, &Provider::shelvesFailed);
        const QUrl url("http://127.0.0.1:" + QString::number(server.serverPort()));
        ma.session.open(url, "secret");
        QTRY_VERIFY(ma.session.online);

        ma.requestShelves(1);
        QTRY_COMPARE(listed.size(), 1);
        QCOMPARE(listed.first()[0].toInt(), 1);
        auto shelves = listed.first()[1].value<QList<Shelf>>();
        QStringList ids, origins;
        for (const auto &shelf : shelves) {
            ids << shelf.id;
            origins << shelf.origin;
        }
        // The row that the listener turned on leads, and the server order stays for the others.
        // Rows hidden by default or by hand and rows without an ID are left out.
        QCOMPARE(ids,
                 QStringList({"service--1/personal_stations", "recommendations/recently_played",
                              "lastfm_recommendations/similar_tracks", "recommendations/broken"}));
        QCOMPARE(origins, QStringList({"Service", "Library Recommendations", "Last.fm",
                                       "Library Recommendations"}));
        QCOMPARE(shelves[1].title, "Recently played");
        QCOMPARE(shelves[1].subtitle, "Pick up where you left off");
        QCOMPARE(shelves[1].layout, Shelf::Layout::Automatic);
        QVERIFY(!shelves[1].more);

        // Items that came with the listing need no other request.
        ma.requestShelf(2, "service--1/personal_stations");
        QCOMPARE(loaded.size(), 1);
        auto items = loaded.takeFirst()[1].value<QList<Media>>();
        QCOMPARE(items.size(), 3);
        // A generated station is one whether the server lists it as a playlist or as a radio.
        QCOMPARE(items[0].kind, "station");
        QCOMPARE(items[1].kind, "station");
        QCOMPARE(items[2].kind, "radio");
        for (const auto &item : std::as_const(items)) {
            QCOMPARE(item.browsable, false);
            QCOMPARE(item.playable, true);
        }
        QVERIFY(itemRequests.isEmpty());

        ma.requestShelf(3, "lastfm_recommendations/similar_tracks");
        QTRY_COMPARE(loaded.size(), 1);
        QCOMPARE(itemRequests.size(), 1);
        QCOMPARE(itemRequests.first()["provider"].toString(), "lastfm_recommendations");
        QCOMPARE(itemRequests.first()["item_id"].toString(), "similar_tracks");
        QCOMPARE(loaded.first()[0].toInt(), 3);
        items = loaded.takeFirst()[1].value<QList<Media>>();
        QCOMPARE(keys(items),
                 QStringList({"service://artist/1", "service://track/2", "library://radio/3",
                              "library://album/4", "library://playlist/5"}));
        QCOMPARE(items[0].browsable, true);
        QCOMPARE(items[1].browsable, false);
        QCOMPARE(items[1].artists.first().key, "service://artist/1");
        QCOMPARE(items[2].kind, "radio");
        QCOMPARE(items[2].browsable, false);
        QCOMPARE(items[2].playable, true);
        // An album that cannot be played still opens its details.
        QCOMPARE(items[3].playable, false);
        QCOMPARE(items[3].browsable, true);
        QCOMPARE(items[4].kind, "playlist");
        QCOMPARE(items[4].browsable, true);

        ma.requestShelf(4, "recommendations/recently_played");
        QTRY_COMPARE(loaded.size(), 1);
        QVERIFY(loaded.takeFirst()[1].value<QList<Media>>().isEmpty());
        ma.requestShelf(5, "recommendations/broken");
        QTRY_COMPARE(failed.size(), 1);
        QCOMPARE(failed.takeFirst()[0].toInt(), 5);
        const auto sent = itemRequests.size();
        ma.requestShelf(6, "no-separator");
        QCOMPARE(failed.size(), 1);
        QCOMPARE(failed.takeFirst()[0].toInt(), 6);
        QCOMPARE(itemRequests.size(), sent);

        // Without providers.read the shelves remain, without provenance. An account without
        // choices of its own gets the rows that the server suggests.
        ma.session.close();
        QTRY_VERIFY(!ma.session.online);
        providersReadable = false;
        choices = {};
        ma.session.open(url, "secret");
        QTRY_VERIFY(ma.session.online);
        ma.requestShelves(7);
        QTRY_COMPARE(listed.size(), 2);
        shelves = listed.last()[1].value<QList<Shelf>>();
        ids.clear();
        for (const auto &shelf : std::as_const(shelves)) {
            ids << shelf.id;
            QVERIFY(shelf.origin.isEmpty());
        }
        QCOMPARE(ids,
                 QStringList({"recommendations/recently_played", "service--1/new_releases",
                              "lastfm_recommendations/similar_tracks", "recommendations/broken"}));

        ma.session.close();
    }

    // Opt-in check against a disposable Music Assistant server with an indexed library.
    void liveShelves() {
        const auto url = qEnvironmentVariable("SILLAGE_TEST_URL");
        if (url.isEmpty() || !qEnvironmentVariableIsSet("SILLAGE_TEST_SHELVES"))
            QSKIP("Isolated Music Assistant server required");
        MusicAssistant ma;
        Playback playback(ma);
        QFile token;
        QVERIFY(token.open(stdin, QIODevice::ReadOnly));
        ma.session.open(QUrl(url), QString::fromUtf8(token.readAll()).trimmed());
        QTRY_VERIFY(ma.session.online);
        QSignalSpy listed(&ma, &Provider::shelves), loaded(&ma, &Provider::shelfItems),
            failed(&ma, &Provider::shelvesFailed);
        ma.requestShelves(1);
        QTRY_COMPARE_WITH_TIMEOUT(listed.size(), 1, 30000);
        const auto shelves = listed.first()[1].value<QList<Shelf>>();
        QVERIFY(!shelves.isEmpty());
        int ticket = 1, nonEmpty = 0;
        for (const auto &shelf : shelves) {
            ma.requestShelf(++ticket, shelf.id);
            QTRY_VERIFY_WITH_TIMEOUT(loaded.size() + failed.size() == ticket - 1, 35000);
            if (loaded.isEmpty() || loaded.last()[0].toInt() != ticket) {
                qInfo().noquote() << shelf.id << "failed";
                continue;
            }
            const auto items = loaded.last()[1].value<QList<Media>>();
            QStringList kinds;
            for (const auto &item : items) {
                QVERIFY(!item.key.isEmpty());
                QVERIFY(item.playable.has_value() && item.browsable.has_value());
                QVERIFY(QStringList({"track", "album", "artist", "playlist", "station", "radio"})
                            .contains(item.kind));
                if (!kinds.contains(item.kind))
                    kinds << item.kind;
            }
            nonEmpty += !items.isEmpty();
            qInfo().noquote() << shelf.id << '|' << shelf.title << '|' << shelf.origin << '|'
                              << items.size() << kinds.join(',');
        }
        QVERIFY(nonEmpty > 0);
        ma.session.close();
    }
};

QTEST_GUILESS_MAIN(RecommendationsTest)
#include "recommendations.moc"
