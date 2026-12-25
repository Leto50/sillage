#include "catalog.h"
#include "lyricsengine.h"
#include "musicassistant.h"
#include "playback.h"
#include "tls.h"
#include <QAbstractItemModelTester>
#include <QJsonDocument>
#include <QLocalServer>
#include <QSignalSpy>
#include <QSslConfiguration>
#include <QSslKey>
#include <QSslServer>
#include <QTemporaryDir>
#include <QTest>
#include <QWebSocketServer>

class Tests : public QObject {
    Q_OBJECT
  private slots:
    void incrementalModels() {
        MusicAssistant ma;
        Playback playback(ma);
        auto queue = playback.queueModel();
        auto devices = playback.deviceModel();
        QAbstractItemModelTester tester(queue,
                                        QAbstractItemModelTester::FailureReportingMode::QtTest);
        const Media song{"song", "Title", "", "", "track"};
        const QList<QueueItem> initial{{song, 1, "a"}, {song, 2, "b"}, {song, 3, "c"}};
        const QList<Output> outputs{{"pc", "PC"}, {"tv", "TV"}};
        emit ma.queued(initial);
        emit ma.outputs(outputs);
        QPersistentModelIndex selected(queue->index(1)), tv(devices->index(1));
        QSignalSpy reset(queue, &Catalog::modelReset), moved(queue, &Catalog::rowsMoved),
            inserted(queue, &Catalog::rowsInserted), removed(queue, &Catalog::rowsRemoved),
            updated(queue, &Catalog::dataChanged), deviceChanges(devices, &Catalog::dataChanged),
            deviceReset(devices, &Catalog::modelReset);
        QSignalSpy stateChanges(&playback, &Playback::changed);
        for (int i = 0; i < 10; ++i) {
            Timeline time;
            time.position = i;
            emit ma.timeline(time);
            emit ma.session.event("queue_time_updated", "", i);
            emit ma.queued(initial);
            emit ma.outputs(outputs);
        }
        QCOMPARE(moved.size() + inserted.size() + removed.size() + updated.size(), 0);
        QCOMPARE(deviceChanges.size(), 0);
        QCOMPARE(stateChanges.size(), 0);
        emit ma.queued({{song, 1, "b"}, {song, 2, "d"}, {song, 3, "a"}});
        QCOMPARE(selected.row(), 0);
        QCOMPARE(queue->first()["id"].toString(), "b");
        QCOMPARE(queue->first()["index"].toInt(), 1);
        QCOMPARE(moved.size(), 1);
        QCOMPARE(inserted.size(), 1);
        QCOMPARE(removed.size(), 1);
        QCOMPARE(updated.size(), 2);
        emit ma.outputs({{"tv", "Salon"}, {"pc", "PC"}});
        QCOMPARE(tv.row(), 0);
        QCOMPARE(deviceChanges.size(), 1);
        QCOMPARE(deviceReset.size() + reset.size(), 0);
    }
    void queuePlaces() {
        MusicAssistant ma;
        Playback playback(ma);
        const auto media = [](const char *key) { return Media{key, key, "", "", "track"}; };
        const auto places = [&playback] {
            QStringList list;
            const auto *model = playback.entryModel();
            for (int i = 0; i < model->count(); ++i) {
                const auto row = model->data(model->index(i), Qt::UserRole).toMap();
                list << row["place"].toString().left(1) + row["key"].toString();
            }
            return list;
        };
        QCOMPARE(playback.currentEntry(), -1);
        Timeline now;
        now.index = 1;
        now.current = media("b");
        emit ma.timeline(now);
        QCOMPARE(places(), QStringList{"cb"});
        emit ma.queued({{media("a"), 0, "0", "o", "q", true},
                        {media("b"), 1, "1", "o", "q", true},
                        {media("c"), 2, "2", "o", "q", true},
                        {media("d"), 3, "3", "o", "q", true}});
        QCOMPARE(places(), (QStringList{"ea", "cb", "uc", "ud"}));
        QCOMPARE(playback.currentEntry(), 1);
        QCOMPARE(playback.queueModel()->count(), 2);
        QCOMPARE(playback.queueModel()->first()["key"].toString(), "c");
        // Only upcoming entries can be removed.
        QVERIFY(!playback.entryModel()->first()["removable"].toBool());
        QVERIFY(playback.queueModel()->first()["removable"].toBool());

        // The next track is already listed, so every row keeps its delegate.
        QSignalSpy inserted(playback.entryModel(), &Catalog::rowsInserted),
            removed(playback.entryModel(), &Catalog::rowsRemoved),
            moved(playback.entryModel(), &Catalog::rowsMoved);
        now.index = 2;
        now.current = media("c");
        emit ma.timeline(now);
        QCOMPARE(places(), (QStringList{"ea", "eb", "cc", "ud"}));
        QCOMPARE(playback.currentEntry(), 2);
        QCOMPARE(inserted.size() + removed.size() + moved.size(), 0);

        // Another queue replaced this one: keep the known rows until the source lists it.
        now.index = 0;
        now.current = media("x");
        emit ma.timeline(now);
        QCOMPARE(places(), (QStringList{"ea", "eb", "cc", "ud"}));
        emit ma.queued({{media("x"), 0, "4"}, {media("y"), 1, "5"}});
        QCOMPARE(places(), (QStringList{"cx", "uy"}));

        // The same goes for a window that starts after the new entry, or when nothing is current.
        now.index = 41;
        now.current = media("q");
        emit ma.timeline(now);
        const QList<QueueItem> window{
            {media("p"), 40, "40"}, {media("q"), 41, "41"}, {media("r"), 42, "42"}};
        emit ma.queued(window);
        QCOMPARE(places(), (QStringList{"ep", "cq", "ur"}));
        now.index = 0;
        now.current = media("n");
        emit ma.timeline(now);
        QCOMPARE(places(), (QStringList{"ep", "cq", "ur"}));
        now.index = -1;
        now.current = {};
        emit ma.timeline(now);
        QCOMPARE(places(), (QStringList{"ep", "cq", "ur"}));
        now.index = 0;
        now.current = media("x");
        emit ma.timeline(now);
        emit ma.queued({{media("x"), 0, "4"}, {media("y"), 1, "5"}});
        QCOMPARE(places(), (QStringList{"cx", "uy"}));

        // A source may know only what comes next, without any index for the current track.
        now.index = -1;
        emit ma.queued({{media("y"), 1, "5"}});
        emit ma.timeline(now);
        QCOMPARE(places(), (QStringList{"cx", "uy"}));
        now.current = media("z");
        emit ma.timeline(now);
        QCOMPARE(places(), (QStringList{"cz", "uy"}));
        emit ma.queued({});
        QCOMPARE(places(), QStringList{"cz"});
        emit ma.timeline({});
        QVERIFY(places().isEmpty());
        QCOMPARE(playback.currentEntry(), -1);
    }
    void localRouting() {
        MusicAssistant ma;
        Playback playback(ma);
        ma.settings.connection = Connection::Ready;
        const Output browser{"browser", "Firefox", 100};
        const Output other{"remote", "Sillage", 80};
        const Output pc{"universal", "Sillage", 25};
        emit ma.settings.localStarting();
        emit ma.outputs({browser, other});
        playback.play("library://track/1");
        QVERIFY(playback.state()["pending"].toBool());
        emit ma.settings.localResolved(pc.id);
        QVERIFY(playback.device.id.isEmpty());
        emit ma.outputs({browser, other, pc});
        QCOMPARE(playback.device.id, pc.id);
        QVERIFY(playback.state()["local"].toBool());
        QVERIFY(!playback.state()["pending"].toBool());
        emit ma.settings.localResolved({});
        QVERIFY(playback.device.id.isEmpty());
        emit ma.outputs({browser});
        QVERIFY(playback.device.id.isEmpty());
        playback.choose(browser.id);
        emit ma.outputs({pc, browser});
        QCOMPARE(playback.device.id, browser.id);
        emit ma.settings.localStarting();
        playback.play("library://track/1");
        playback.control(Action::Toggle);
        QVERIFY(!playback.state()["pending"].toBool());
        emit ma.settings.localResolved(pc.id);
        QCOMPARE(playback.device.id, pc.id);
    }
    void tlsScope() {
        const auto path = Trust::origin(QUrl("https://server.example/ma"));
        QCOMPARE(path, "https://server.example:443");
        const QSslError local(QSslError::UnableToGetLocalIssuerCertificate);
        QVERIFY(Trust::eligible({local}));
        QVERIFY(!Trust::eligible({local, QSslError(QSslError::HostNameMismatch)}));
        QVERIFY(!Trust::eligible({local, QSslError(QSslError::CertificateExpired)}));
        QVERIFY(!Trust::eligible({QSslError(QSslError::CertificateRevoked)}));
        QCOMPARE(Trust::origin(QUrl("wss://server.example:443/ws")), path);
        QVERIFY(Trust::origin(QUrl("https://server.example:8443")) != path);
        QVERIFY(Trust::origin(QUrl("https://other.example")) != path);
        QVERIFY(Trust::origin(QUrl("http://server.example")).isEmpty());
    }
    void audioUrl() {
        QCOMPARE(MaSession::defaultAudioUrl(QUrl("https://music.example/ma")),
                 "ws://music.example:8927/sendspin");
        QCOMPARE(MaSession::defaultAudioUrl(QUrl("http://[::1]:8095")), "ws://[::1]:8927/sendspin");
        QVERIFY(MaSession::defaultAudioUrl({}).isEmpty());
        QCOMPARE(MaSession::defaultAudioUrl(QUrl("https://music.localhost"),
                                            QUrl("http://127.0.0.1:8095")),
                 "ws://127.0.0.1:8927/sendspin");
        QCOMPARE(MaSession::defaultAudioUrl(QUrl("https://music.example"),
                                            QUrl("http://127.0.0.1:8095")),
                 "ws://music.example:8927/sendspin");
    }
    void sendspinPeer_data() {
        QTest::addColumn<QByteArray>("player");
        QTest::addColumn<QString>("peer");
        const QByteArray native =
            R"("output_protocols":[{"output_protocol_id":"native","protocol_domain":"sendspin","is_native":true,"available":true}])";
        const QByteArray info =
            R"("protocols":[{"protocol_id":"peer","domain":"sendspin","role":"native","available":true}])";
        QTest::newRow("2.10 protocol id")
            << QByteArray(
                   R"({"player_id":"p","output_protocols":[{"protocol_domain":"sendspin","output_protocol_id":"peer"}]})")
            << "peer";
        QTest::newRow("2.11 native output")
            << "{\"player_id\":\"p\"," + native + "," + info + "}" << "peer";
        QTest::newRow("sendspin player without outputs")
            << QByteArray(R"({"player_id":"peer","provider":"sendspin"})") << "peer";
        QTest::newRow("native without protocol info")
            << "{\"player_id\":\"p\"," + native + "}" << QString();
        QTest::newRow("unavailable native protocol")
            << "{\"player_id\":\"p\"," + native + "," +
                   QByteArray(info).replace("\"available\":true", "\"available\":false") + "}"
            << QString();
        QTest::newRow("audio protocol only")
            << "{\"player_id\":\"p\"," + native + "," +
                   QByteArray(info).replace("\"native\"", "\"audio\"") + "}"
            << QString();
        QTest::newRow("grouped") << "{\"player_id\":\"p\",\"group_members\":[\"p\",\"q\"]," +
                                        native + "," + info + "}"
                                 << QString();
        QTest::newRow("synced") << "{\"player_id\":\"p\",\"synced_to\":\"q\"," + native + "," +
                                       info + "}"
                                << QString();
        QTest::newRow("other domain")
            << QByteArray(
                   R"({"player_id":"p","output_protocols":[{"protocol_domain":"airplay","output_protocol_id":"peer"}]})")
            << QString();
    }
    void sendspinPeer() {
        QFETCH(QByteArray, player);
        QFETCH(QString, peer);
        const auto doc = QJsonDocument::fromJson(player);
        QVERIFY(doc.isObject());
        QCOMPARE(MusicAssistant::sendspinPeer(doc.object()), peer);
    }
    void audioTls_data() {
        QTest::addColumn<QString>("mode");
        for (auto mode :
             {"ca", "untrusted", "pinned", "changed", "wrongHost", "expired", "redirect", "cancel"})
            QTest::newRow(mode) << QString(mode);
    }
    void audioTls() {
        QFETCH(QString, mode);
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        const auto keyPath = tmp.filePath("server.key");
        const auto certPath = tmp.filePath("server.pem");
        QStringList args{"req",
                         "-x509",
                         "-newkey",
                         "ec",
                         "-pkeyopt",
                         "ec_paramgen_curve:prime256v1",
                         "-nodes",
                         "-subj",
                         "/CN=localhost",
                         "-addext",
                         "subjectAltName=DNS:localhost",
                         "-keyout",
                         keyPath,
                         "-out",
                         certPath};
        if (mode == "expired")
            args << "-not_before" << "20010101000000Z" << "-not_after" << "20010102000000Z";
        QProcess gen;
        gen.start("openssl", args);
        if (!gen.waitForStarted())
            QSKIP("openssl requis");
        QVERIFY(gen.waitForFinished());
        if (gen.exitCode() && mode == "expired" &&
            gen.readAllStandardError().contains("Unknown option"))
            QSKIP("openssl req -not_after requis");
        QCOMPARE(gen.exitCode(), 0);
        QFile key(keyPath);
        QVERIFY(key.open(QIODevice::ReadOnly));
        auto cert = QSslCertificate::fromPath(certPath).first();
        const auto defaults = QSslConfiguration::defaultConfiguration();
        auto config = defaults;
        config.setLocalCertificate(cert);
        config.setPrivateKey(QSslKey(&key, QSsl::Ec));
        config.setPeerVerifyMode(QSslSocket::VerifyNone);
        QWebSocketServer server("audio", QWebSocketServer::SecureMode);
        server.setSslConfiguration(config);
        QVERIFY(server.listen(QHostAddress::LocalHost));
        QUrl url("wss://localhost/proxy/a%20b");
        url.setPort(server.serverPort());
        QSslServer proxy;
        if (mode == "redirect" || mode == "cancel") {
            proxy.setSslConfiguration(config);
            QVERIFY(proxy.listen(QHostAddress::LocalHost));
            url.setPort(proxy.serverPort());
        }
        if (mode == "wrongHost")
            url.setHost("127.0.0.1");
        auto pinKey = "audioPins/" + QUrl::toPercentEncoding(Trust::origin(url));
        auto restore = qScopeGuard([&] {
            QSslConfiguration::setDefaultConfiguration(defaults);
            QSettings().remove(pinKey);
            Trust::forget(url);
        });
        if (mode == "ca" || mode == "changed") {
            auto trusted = defaults;
            trusted.addCaCertificate(cert);
            QSslConfiguration::setDefaultConfiguration(trusted);
        }
        if (mode == "untrusted")
            Trust::accept(url, cert, false); // API trust must not authorize audio.
        else if (mode == "changed")
            QSettings().setValue(pinKey, QString(32 * 3 - 1, '0'));
        else if (mode != "ca")
            QSettings().setValue(pinKey, Trust::fingerprint(cert));

        AudioTunnel tunnel(nullptr);
        QSignalSpy failure(&tunnel, &AudioTunnel::failed);
        const QUrl local(tunnel.start(url));
        QVERIFY(local.isValid());
        QWebSocket cli;
        QSignalSpy received(&cli, &QWebSocket::binaryMessageReceived);
        cli.open(local);
        if (mode == "redirect" || mode == "cancel") {
            QTRY_VERIFY(proxy.hasPendingConnections());
            auto peer = proxy.nextPendingConnection();
            QTRY_VERIFY(peer->bytesAvailable());
            QVERIFY(peer->readAll().startsWith("GET /proxy/a%20b HTTP/1.1\r\nHost: localhost:" +
                                               QByteArray::number(proxy.serverPort()) + "\r\n"));
            if (mode == "cancel") {
                tunnel.stop();
                QTRY_COMPARE(peer->state(), QAbstractSocket::UnconnectedState);
                QVERIFY(failure.isEmpty());
                return;
            }
            peer->write("HTTP/1.1 302 Found\r\nLocation: ws://127.0.0.1/plain\r\n\r\n");
        }
        if (mode != "ca" && mode != "pinned") {
            QTRY_COMPARE(failure.size(), 1);
            QVERIFY(!server.hasPendingConnections());
            QVERIFY(!cli.isValid());
            tunnel.stop();
            return;
        }
        for (int attempt = 0; attempt < 2; ++attempt) {
            if (attempt)
                cli.open(local);
            QTRY_VERIFY(server.hasPendingConnections());
            auto peer = server.nextPendingConnection();
            peer->setParent(&server);
            QCOMPARE(peer->requestUrl().authority(), url.authority());
            QCOMPARE(peer->requestUrl().path(), url.path());
            connect(peer, &QWebSocket::binaryMessageReceived, peer, &QWebSocket::sendBinaryMessage);
            QTRY_VERIFY(cli.isValid());
            const QByteArray pcm(300000, 'x');
            cli.sendBinaryMessage(pcm);
            QTRY_COMPARE(received.size(), 1);
            QCOMPARE(received.takeFirst().first().toByteArray(), pcm);
            if (!attempt)
                peer->close();
            else
                tunnel.stop();
            QTRY_COMPARE(cli.state(), QAbstractSocket::UnconnectedState);
        }
        QVERIFY(failure.isEmpty());
        QVERIFY(!tunnel.isListening());
    }
    void tlsDialog() {
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        const auto keyPath = tmp.filePath("server.key");
        const auto certPath = tmp.filePath("server.pem");
        QProcess gen;
        gen.start("openssl",
                  {"req", "-x509", "-newkey", "ec", "-pkeyopt", "ec_paramgen_curve:prime256v1",
                   "-nodes", "-days", "1", "-subj", "/CN=localhost", "-addext",
                   "subjectAltName=IP:127.0.0.1", "-keyout", keyPath, "-out", certPath});
        if (!gen.waitForStarted())
            QSKIP("openssl requis");
        QVERIFY(gen.waitForFinished());
        QCOMPARE(gen.exitCode(), 0);
        QFile key(keyPath);
        QVERIFY(key.open(QIODevice::ReadOnly));
        auto cert = QSslCertificate::fromPath(certPath).first();
        QSslConfiguration config = QSslConfiguration::defaultConfiguration();
        config.setLocalCertificate(cert);
        config.setPrivateKey(QSslKey(&key, QSsl::Ec));
        config.setPeerVerifyMode(QSslSocket::VerifyNone);
        QWebSocketServer server("tls", QWebSocketServer::SecureMode);
        server.setSslConfiguration(config);
        QVERIFY(server.listen(QHostAddress::LocalHost));
        auto url = QUrl("https://127.0.0.1:" + QString::number(server.serverPort()));
        int auth = 0;
        connect(&server, &QWebSocketServer::newConnection, this, [&] {
            auto ws = server.nextPendingConnection();
            ws->setParent(&server);
            ws->sendTextMessage(R"({"schema_version":65})");
            connect(ws, &QWebSocket::textMessageReceived, ws, [&, ws](QString message) {
                auto m = QJsonDocument::fromJson(message.toUtf8()).object();
                ++auth;
                ws->sendTextMessage(
                    QJsonDocument(QJsonObject{{"message_id", m["message_id"]}, {"result", true}})
                        .toJson());
            });
        });
        Session session;
        QSignalSpy prompt(&session, &Session::certificateRequested);
        session.open(url, "secret");
        QTRY_COMPARE(prompt.count(), 1);
        QCOMPARE(prompt.first()[0].toMap()["fingerprint"].toString(), Trust::fingerprint(cert));
        QCOMPARE(auth, 0);
        session.decideCertificate(false, false);
        QVERIFY(!Trust::hasDecision(url));
        session.open(url, "secret");
        QTRY_COMPARE(prompt.count(), 2);
        session.decideCertificate(true, false);
        QTRY_VERIFY(session.online);
        QCOMPARE(auth, 1);
        session.close();
        session.open(url, "secret");
        QTRY_VERIFY(session.online);
        QCOMPARE(prompt.count(), 2);
        QCOMPARE(auth, 2);
        session.close();
        Trust::forget(url);
        QVERIFY(!Trust::accepted(url, cert));
    }
    void pagination() {
        Catalog catalog;
        QSignalSpy changes(&catalog, &Catalog::rowsInserted);
        catalog.append({1, 2});
        auto first = QPersistentModelIndex(catalog.index(0));
        catalog.append({3});
        QCOMPARE(first.data(Qt::UserRole).toInt(), 1);
        QCOMPARE(catalog.count(), 3);
        QCOMPARE(changes.size(), 2);
        catalog.clear();
        QVERIFY(!first.isValid());
    }
    void mapping() {
        MusicAssistant ma;
        ma.session.base = QUrl("https://server/ma");
        auto m = ma.media(
            QJsonDocument::fromJson(
                R"({"media_item":{"name":"Été","media_type":"track","uri":"track42","artists":[{"name":"Zoé"}]},"duration":201,"image":{"proxy_id":"abc"}})")
                .object());
        QCOMPARE(m.title, "Été");
        QCOMPARE(m.artist, "Zoé");
        QCOMPARE(m.duration, 201);
        QCOMPARE(m.art, "https://server/ma/imageproxy/abc?size=512");
        QVERIFY(m.publicArt.isEmpty() && m.publicLink.isEmpty());

        // Large displays ask the proxy for one of its own sizes, up to the original.
        const QString proxy = "https://server/ma/imageproxy/abc?size=";
        QCOMPARE(ma.artwork(m.art, 100), m.art);
        QCOMPARE(ma.artwork(m.art, 560), m.art);
        QCOMPARE(ma.artwork(m.art, 1080), proxy + "1024");
        QCOMPARE(ma.artwork(m.art, 1440), proxy + "0");
        for (const QString other : {"https://i.scdn.co/image/x", "https://other/ma/imageproxy/abc",
                                    "https://server/other/cover.jpg", "qrc:/assets/art/1.jpg", ""})
            QCOMPARE(ma.artwork(other, 2000), other);

        // Only the remote original of a proxied image and public catalog pages may be shared.
        QJsonObject image{{"proxy_id", "abc"},
                          {"path", "https://i.scdn.co/image/x"},
                          {"remotely_accessible", true}};
        const QJsonArray mappings{QJsonObject{{"url", "https://music.myhome.net/track/1"}},
                                  QJsonObject{{"url", QJsonValue()}},
                                  QJsonObject{{"url", "https://open.spotify.com/track/1"}}};
        const QJsonObject item{{"name", "Song"}, {"image", image}, {"provider_mappings", mappings}};
        m = ma.media(item);
        QCOMPARE(m.art, "https://server/ma/imageproxy/abc?size=512");
        QCOMPARE(m.publicArt, "https://i.scdn.co/image/x");
        QCOMPARE(m.publicLink, "https://open.spotify.com/track/1");
        // A public address outside the known image hosts may belong to the user's own server.
        image["path"] = "https://music.myhome.net/cover.jpg";
        m = ma.media({{"name", "Song"}, {"image", image}});
        QCOMPARE(m.art, "https://server/ma/imageproxy/abc?size=512");
        QVERIFY(m.publicArt.isEmpty());

        // A local cover does not prevent sharing a public one of the same album.
        image["path"] = "/music/cover.jpg";
        image["remotely_accessible"] = false;
        const QJsonObject remote{{"type", "thumb"},
                                 {"path", "https://coverartarchive.org/release/x/front"},
                                 {"remotely_accessible", true}};
        const QJsonObject album{{"metadata", QJsonObject{{"images", QJsonArray{remote}}}}};
        m = ma.media({{"name", "Song"}, {"image", image}, {"album", album}});
        QCOMPARE(m.publicArt, "https://coverartarchive.org/release/x/front");
        m = ma.media({{"name", "Song"}, {"image", image}});
        QVERIFY(m.publicArt.isEmpty());
    }
    void mediaActions() {
        QWebSocketServer server("media", QWebSocketServer::NonSecureMode);
        QVERIFY(server.listen(QHostAddress::LocalHost));
        MusicAssistant ma;
        Playback playback(ma);
        const QJsonObject track{
            {"uri", "library://track/10"},
            {"item_id", "10"},
            {"provider", "library"},
            {"media_type", "track"},
            {"name", "Song"},
            {"favorite", false},
            {"artists",
             QJsonArray{QJsonObject{{"provider", "one"}, {"item_id", "a"}, {"name", "Same"}},
                        QJsonObject{{"uri", "two://artist/b"}, {"name", "Same"}},
                        QJsonObject{{"name", "Unknown"}}}},
            {"album", QJsonObject{{"uri", "library://album/20"}, {"name", "Album"}}},
            {"provider_mappings",
             QJsonArray{QJsonObject{{"provider_instance", "one"}, {"item_id", "song"}}}}};
        const auto media = ma.media(track);
        QCOMPARE(media.artists[0].key, "one://artist/a");
        QCOMPARE(media.artists[1].key, "two://artist/b");
        QCOMPARE(media.artists[0].title, media.artists[1].title);
        QVERIFY(media.artists[2].key.isEmpty());
        QCOMPARE(media.album.key, "library://album/20");

        QWebSocket *socket = nullptr;
        bool favorite = false, reject = false, delayRead = false;
        int buffer = 1;
        QString selectedQueue = "route";
        QJsonObject deferred;
        QList<QString> metadataReads;
        QJsonObject deleteArgs;
        QStringList occurrences{"current", "buffered", "duplicate-1", "duplicate-2"};
        const auto send = [&](QJsonObject message) {
            socket->sendTextMessage(QJsonDocument(message).toJson());
        };
        const auto applyFavorite = [&](bool value) {
            favorite = value;
            auto data = track;
            data["favorite"] = value;
            send({{"event", "media_item_updated"}, {"object_id", media.key}, {"data", data}});
        };
        connect(&server, &QWebSocketServer::newConnection, this, [&] {
            socket = server.nextPendingConnection();
            socket->setParent(&server);
            send({{"schema_version", 65}});
            connect(socket, &QWebSocket::textMessageReceived, socket, [&](QString message) {
                const auto request = QJsonDocument::fromJson(message.toUtf8()).object();
                const auto cmd = request["command"].toString();
                const auto args = request["args"].toObject();
                QJsonObject response{{"message_id", request["message_id"]}};
                if (cmd == "auth") {
                    response["result"] = QJsonObject{{"user", QJsonObject{{"role", "admin"}}}};
                } else if (cmd == "auth/scopes") {
                    response["result"] = QJsonObject{{"admin", QJsonArray{"*"}}};
                } else if (cmd == "players/all") {
                    response["result"] = QJsonArray{QJsonObject{{"player_id", "output"}}};
                } else if (cmd == "player_queues/get_active_queue") {
                    response["result"] = QJsonObject{{"queue_id", selectedQueue},
                                                     {"state", "playing"},
                                                     {"current_index", 0},
                                                     {"index_in_buffer", buffer},
                                                     {"current_item", track}};
                } else if (cmd == "player_queues/items") {
                    QJsonArray items;
                    for (const auto &id : occurrences.sliced(args["offset"].toInt()))
                        items.append(QJsonObject{{"queue_item_id", id}, {"media_item", track}});
                    response["result"] = items;
                } else if (cmd == "player_queues/delete_item") {
                    deleteArgs = args;
                    occurrences.removeOne(args["item_id_or_index"].toString());
                } else if (cmd == "music/item_by_uri") {
                    const auto key = args["uri"].toString();
                    metadataReads.append(key);
                    if (key == "one://track/missing") {
                        response["error_code"] = 1;
                        response["details"] = "Unavailable";
                    } else {
                        response["result"] = track;
                    }
                } else if (cmd == "music/get_library_item") {
                    auto data = track;
                    data["favorite"] = favorite;
                    response["result"] = data;
                    if (delayRead) {
                        deferred = response;
                        return;
                    }
                } else if (cmd == "music/favorites/add_item" && reject) {
                    response["error_code"] = 1;
                    response["details"] = "Denied";
                } else if (cmd == "music/favorites/add_item") {
                    applyFavorite(true);
                } else if (cmd == "music/favorites/remove_item") {
                    QCOMPARE(args["library_item_id"].toString(), "10");
                    applyFavorite(false);
                }
                send(response);
            });
        });
        ma.session.open(QUrl("http://127.0.0.1:" + QString::number(server.serverPort())), "secret");
        QTRY_VERIFY(playback.canSetPreference(media.key, false));
        QVERIFY(!playback.canSetPreference(media.key, true));
        QVERIFY(!playback.canSetPreference("builtin://radio/other", false));
        QTRY_COMPARE(playback.deviceModel()->count(), 1);
        playback.choose("output");
        QTRY_COMPARE(playback.queueModel()->count(), 3);
        QVERIFY(!playback.canRemoveUpcoming("output", "route", "buffered"));
        QVERIFY(!playback.canRemoveUpcoming("other", "route", "duplicate-2"));
        QVERIFY(playback.canRemoveUpcoming("output", "route", "duplicate-2"));
        selectedQueue = "other-route";
        QSignalSpy failure(&playback, &Playback::failure);
        playback.removeUpcoming("output", "route", "duplicate-2");
        QTRY_COMPARE(failure.size(), 1);
        QVERIFY(deleteArgs.isEmpty());
        selectedQueue = "route";
        buffer = 2;
        playback.removeUpcoming("output", "route", "duplicate-1");
        QTRY_COMPARE(failure.size(), 2);
        QVERIFY(deleteArgs.isEmpty());
        playback.removeUpcoming("output", "route", "duplicate-2");
        QTRY_COMPARE(deleteArgs["item_id_or_index"].toString(), "duplicate-2");
        QCOMPARE(deleteArgs["queue_id"].toString(), "route");
        QTRY_COMPARE(playback.queueModel()->count(), 2);
        QCOMPARE(occurrences, (QStringList{"current", "buffered", "duplicate-1"}));
        QCOMPARE(playback.time.current.key, media.key);
        QVERIFY(playback.canEnqueue());

        const QString alias = "one://track/song";
        playback.setPreference(alias, false, true);
        QTRY_VERIFY(playback.canSetPreference(alias, false));
        QCOMPARE(playback.preference(media.key, false), QVariant(true));
        QCOMPARE(playback.preference(alias, false), QVariant(true));
        playback.setPreference(alias, false, false);
        QTRY_VERIFY(playback.canSetPreference(alias, false));
        QCOMPARE(playback.preference(alias, false), QVariant(false));
        reject = true;
        playback.setPreference(alias, false, true);
        QTRY_COMPARE(failure.size(), 3);
        QTRY_VERIFY(playback.canSetPreference(alias, false));
        QCOMPARE(playback.preference(alias, false), QVariant(false));
        metadataReads.clear();
        delayRead = true;
        const QString missing = "one://track/missing";
        const QString other = "one://track/other";
        playback.resolveMedia(alias);
        QTRY_VERIFY(!deferred.isEmpty());
        playback.resolveMedia(alias);
        playback.resolveMedia(missing);
        playback.resolveMedia(other);
        playback.resolveMedia(other);
        QCOMPARE(metadataReads, QList<QString>{alias});
        applyFavorite(true);
        delayRead = false;
        send(deferred);
        QTRY_VERIFY(!playback.resolvedMedia(other).isEmpty());
        QTRY_VERIFY(playback.preference(other, false).isValid());
        QCOMPARE(metadataReads, (QList<QString>{alias, missing, other}));
        QVERIFY(playback.resolvedMedia(missing).isEmpty());
        QCOMPARE(playback.preference(alias, false), QVariant(true));
        ma.session.close();
        QTRY_VERIFY(!playback.preference(alias, false).isValid());
    }
    void queueActions() {
        QWebSocketServer server("queue", QWebSocketServer::NonSecureMode);
        QVERIFY(server.listen(QHostAddress::LocalHost));
        MusicAssistant ma;
        Playback playback(ma);
        QStringList ids;
        for (int at = 0; at < 640; ++at)
            ids << QString::number(at);
        int current = 0;
        QJsonValue locked = 1, timer;
        bool timers = true, dynamic = false, refuse = false, hold = false;
        QString route = "leader";
        QJsonObject container{{"uri", "library://album/1"}, {"media_type", "album"}, {"name", "A"}};
        int playlists = 0;
        // Offset and size of every queue read, and every removal.
        QList<std::pair<int, int>> reads;
        QStringList removed;
        int pending = 0, busiest = 0, refused = 0;
        QList<QJsonObject> held;
        QList<QJsonObject> timerCalls;
        QWebSocket *socket = nullptr;
        const auto send = [&](QJsonObject message) {
            socket->sendTextMessage(QJsonDocument(message).toJson());
        };
        const auto report = [&](const char *event, QString id) {
            send({{"event", event}, {"object_id", id}, {"data", QJsonObject{}}});
        };
        const auto entry = [&](const QString &id) {
            return QJsonObject{
                {"queue_item_id", id},
                {"origin", QJsonObject{{"container", container}}},
                {"duration", id == "630" ? 0 : 60.37},
                {"media_item", QJsonObject{{"uri", "library://track/" + id},
                                           {"media_type", "track"},
                                           {"name", id},
                                           {"provider_mappings",
                                            QJsonArray{QJsonObject{{"provider_instance", "disk"},
                                                                   {"item_id", id}}}},
                                           {"duration", id == "630" ? 0 : 60.37}}}};
        };
        connect(&server, &QWebSocketServer::newConnection, this, [&] {
            socket = server.nextPendingConnection();
            socket->setParent(&server);
            send({{"schema_version", 133}, {"min_supported_schema_version", 28}});
            connect(socket, &QWebSocket::textMessageReceived, socket, [&](QString message) {
                const auto request = QJsonDocument::fromJson(message.toUtf8()).object();
                const auto cmd = request["command"].toString();
                const auto args = request["args"].toObject();
                QJsonObject response{{"message_id", request["message_id"]}};
                if (cmd == "auth") {
                    response["result"] = QJsonObject{{"user", QJsonObject{{"role", "admin"}}}};
                } else if (cmd == "auth/scopes") {
                    response["result"] = QJsonObject{{"admin", QJsonArray{"*"}}};
                } else if (cmd == "players/all") {
                    QJsonObject leader{{"player_id", "leader"}},
                        follower{{"player_id", "follower"}, {"synced_to", "leader"}};
                    if (timers) {
                        leader["sleep_timer_mode"] = timer;
                        follower["sleep_timer_mode"] = QJsonValue();
                    }
                    response["result"] = QJsonArray{leader, follower};
                } else if (cmd == "player_queues/get_active_queue") {
                    response["result"] = QJsonObject{
                        {"queue_id", route},           {"state", "playing"},
                        {"items", ids.size()},         {"is_dynamic", dynamic},
                        {"current_index", current},    {"index_in_buffer", current + 3},
                        {"last_locked_index", locked}, {"current_item", entry(ids[current])}};
                } else if (cmd == "player_queues/items") {
                    const int offset = args["offset"].toInt();
                    QJsonArray page;
                    for (const auto &id : ids.mid(offset, args["limit"].toInt()))
                        page.append(entry(id));
                    reads.append({offset, int(page.size())});
                    response["result"] = page;
                } else if (cmd == "music/playlists/playlist_tracks") {
                    // The queue holds what follows the first ten tracks. The playlist knows them by
                    // their address at the music service.
                    ++playlists;
                    QCOMPARE(args["item_id"].toString(), "7");
                    QCOMPARE(args["limit"].toInt(-1), 0);
                    QJsonArray tracks;
                    for (int at = -10; at < 640; ++at)
                        tracks.append(QJsonObject{{"uri", "disk://track/" + QString::number(at)}});
                    response["result"] = tracks;
                } else if (cmd == "player_queues/delete_item") {
                    const auto id = args["item_id_or_index"].toString();
                    QCOMPARE(args["queue_id"].toString(), "leader");
                    if (refuse) {
                        ++refused;
                        response["error_code"] = 1;
                        response["details"] = "Unknown entry";
                        send(response);
                        return;
                    }
                    QVERIFY(ids.removeOne(id));
                    removed << id;
                    if (hold) {
                        held << response;
                        return;
                    }
                    busiest = qMax(busiest, ++pending);
                    // Answer later, like a server with other work to do.
                    QTimer::singleShot(0, socket, [&, response] {
                        --pending;
                        report("queue_items_updated", "leader");
                        report("queue_updated", "leader");
                        send(response);
                    });
                    return;
                } else if (cmd.startsWith("players/sleep_timer/")) {
                    timerCalls.append({{"command", cmd}, {"args", args}});
                    timer = cmd.endsWith("set") ? args["mode"] : QJsonValue();
                    report("player_sleep_timer_updated", "leader");
                }
                send(response);
            });
        });
        ma.session.open(QUrl("http://127.0.0.1:" + QString::number(server.serverPort())), "secret");
        QTRY_COMPARE(playback.deviceModel()->count(), 2);
        // A grouped player follows its leader.
        playback.choose("follower");
        QTRY_COMPARE(playback.queueModel()->count(), 100);
        QTRY_VERIFY(playback.canClearUpcoming());

        // The size is free, the playing time of unlisted entries is read on demand.
        QCOMPARE(playback.upcomingCount(), 639);
        QCOMPARE(playback.upcomingTime(), -1);
        reads.clear();
        playback.measureQueue(true);
        // Fractions of a second count, and an entry without a time does not hide the others.
        QTRY_COMPARE(playback.upcomingTime(), 638 * 60);
        QVERIFY(playback.upcomingPartial());
        QCOMPARE(playback.time.current.duration, 60);
        // A playlist lists the current track by its address at the music service.
        QCOMPARE(playback.time.current.key, "library://track/0");
        QCOMPARE(playback.state()["aliases"].toStringList(), QStringList{"disk://track/0"});
        QCOMPARE(reads, (QList<std::pair<int, int>>{{101, 500}, {601, 39}}));
        // It stays known when the playback advances.
        reads.clear();
        current = 1;
        report("queue_updated", "leader");
        QTRY_COMPARE(playback.upcomingCount(), 638);
        QTRY_COMPARE(reads.size(), 1);
        QCOMPARE(playback.upcomingTime(), 637 * 60);
        // Another queue content is another time.
        ids.removeOne("630");
        report("queue_items_updated", "leader");
        report("queue_updated", "leader");
        QTRY_VERIFY(!playback.upcomingPartial() && playback.upcomingTime() == 637 * 60);
        playback.measureQueue(false);

        // Entries carry their place in the playlist that they come from, while it is displayed.
        const auto number = [&](int at) {
            const auto *model = playback.entryModel();
            return model->data(model->index(at), Qt::UserRole).toMap()["number"].toInt();
        };
        QCOMPARE(playback.state()["origin"].toMap()["title"].toString(), "A");
        playback.numberQueue(true);
        container = {{"uri", "library://playlist/7"}, {"media_type", "playlist"}, {"name", "P"}};
        report("queue_items_updated", "leader");
        QTRY_COMPARE(playback.state()["originSize"].toInt(), 650);
        QCOMPARE(playback.state()["origin"].toMap()["title"].toString(), "P");
        QCOMPARE(playback.state()["originPlace"].toInt(), 12);
        QTRY_COMPARE(number(1), 12);
        QCOMPARE(number(101), 112);
        report("queue_updated", "leader");
        QTest::qWait(150);
        QCOMPARE(playlists, 1);
        playback.numberQueue(false);

        // A display that scrolls through the queue gets the rest of it, page by page.
        const auto listed = [&] { return playback.entryModel()->count(); };
        const auto complete = [&] {
            for (int at = 0; at < listed(); ++at) {
                const auto row =
                    playback.entryModel()->data(playback.entryModel()->index(at), Qt::UserRole);
                if (row.toMap()["id"].toString() != ids.value(at))
                    return false;
            }
            return listed() == ids.size();
        };
        QCOMPARE(listed(), 102);
        QVERIFY(!playback.canListMore(true));
        reads.clear();
        for (int size : {302, 502, 639}) {
            QVERIFY(playback.canListMore(false));
            playback.listMore(false);
            QVERIFY(!playback.canListMore(false));
            QTRY_COMPARE(listed(), size);
        }
        QVERIFY(!playback.canListMore(false) && complete());
        QCOMPARE(reads, (QList<std::pair<int, int>>{{102, 200}, {302, 200}, {502, 137}}));
        QCOMPARE(playback.upcomingCount(), 637);
        QCOMPARE(playback.upcomingTime(), 637 * 60);
        // The playback moves on without another full read.
        reads.clear();
        current = 2;
        report("queue_updated", "leader");
        QTRY_COMPARE(playback.currentEntry(), 2);
        QTest::qWait(150);
        QVERIFY(complete());
        QCOMPARE(reads, (QList<std::pair<int, int>>{{0, 103}}));
        // A jump drops what the usual listing would leave out before the new place.
        reads.clear();
        current = 300;
        report("queue_updated", "leader");
        QTRY_COMPARE(listed(), 369);
        QCOMPARE(playback.currentEntry(), 30);
        QCOMPARE(reads, (QList<std::pair<int, int>>{{270, 131}}));
        // An entry far from the current one is still removable.
        removed.clear();
        locked = 301;
        playback.removeUpcoming("follower", "leader", "600");
        QTRY_COMPARE(removed, QStringList{"600"});
        QTRY_COMPARE(listed(), 368);
        removed.clear();
        // Closing the display gives the memory back, and earlier entries come on request too.
        playback.listLess();
        QCOMPARE(listed(), 131);
        QCOMPARE(playback.currentEntry(), 30);
        QVERIFY(playback.canListMore(true));
        playback.listMore(true);
        QTRY_COMPARE(listed(), 331);
        QCOMPARE(playback.currentEntry(), 230);
        playback.listLess();
        // A change elsewhere in the queue replaces the listing.
        current = 1;
        locked = 1;
        ids.move(50, 60);
        report("queue_items_updated", "leader");
        report("queue_updated", "leader");
        QTRY_COMPARE(playback.currentEntry(), 1);
        QTRY_COMPARE(listed(), 102);

        const auto stops = [&] { return playback.state()["stopsAfterCurrent"]; };
        QCOMPARE(stops(), QVariant(false));
        QVERIFY(playback.canStopAfterCurrent());
        playback.stopAfterCurrent(true);
        QTRY_COMPARE(stops(), QVariant(true));
        QCOMPARE(timerCalls.last()["command"].toString(), "players/sleep_timer/set");
        QCOMPARE(timerCalls.last()["args"].toObject(),
                 (QJsonObject{{"player_id", "follower"}, {"mode", "end_of_item"}}));
        playback.stopAfterCurrent(false);
        QTRY_COMPARE(stops(), QVariant(false));
        QCOMPARE(timerCalls.last()["command"].toString(), "players/sleep_timer/clear");
        // A timer that counts minutes is something else.
        timer = "duration";
        report("player_sleep_timer_updated", "leader");
        QTest::qWait(250);
        QCOMPARE(stops(), QVariant(false));
        // Servers before 2.11 cannot stop there.
        timers = false;
        report("player_updated", "leader");
        QTRY_VERIFY(!stops().isValid());
        QVERIFY(!playback.canStopAfterCurrent());
        const auto calls = timerCalls.size();
        playback.stopAfterCurrent(true);

        // A queue that took the place of the listed one is left alone.
        QSignalSpy failure(&playback, &Playback::failure);
        route = "other";
        playback.clearUpcoming();
        QTRY_COMPARE(failure.size(), 1);
        QVERIFY(removed.isEmpty());
        route = "leader";
        // A dynamic queue fills itself again.
        dynamic = true;
        playback.clearUpcoming();
        QTRY_COMPARE(failure.size(), 2);
        QVERIFY(removed.isEmpty());
        dynamic = false;

        // The current entry and the one that the player already holds stay.
        locked = 2;
        reads.clear();
        playback.clearUpcoming();
        playback.clearUpcoming();
        QTRY_COMPARE(playback.upcomingCount(), 1);
        QCOMPARE(ids, (QStringList{"0", "1", "2"}));
        QCOMPARE(removed.size(), 635);
        QVERIFY2(busiest <= 8, qPrintable(QString::number(busiest)));
        // A long removal ends with a single refresh.
        QCOMPARE(reads, (QList<std::pair<int, int>>{{3, 500}, {503, 135}, {0, 3}}));
        QCOMPARE(playback.upcomingTime(), 60);
        QCOMPARE(playback.time.index, 1);
        QVERIFY(!playback.canClearUpcoming());
        QCOMPARE(failure.size(), 2);
        QCOMPARE(timerCalls.size(), calls);

        const auto refill = [&](int count) {
            ids.clear();
            for (int at = 0; at < count; ++at)
                ids << QString::number(at);
            report("queue_items_updated", "leader");
            report("queue_updated", "leader");
        };
        // The playing entry stays, even if the server reports it before it locks it.
        locked = 0;
        refill(4);
        QTRY_VERIFY(playback.upcomingCount() == 2 && playback.canClearUpcoming());
        playback.clearUpcoming();
        QTRY_COMPARE(playback.upcomingCount(), 0);
        QCOMPARE(ids, (QStringList{"0", "1"}));
        // A queue that refuses a removal is not the one that was read. The others are not tried.
        refuse = true;
        refill(40);
        QTRY_VERIFY(playback.upcomingCount() == 38 && playback.canClearUpcoming());
        playback.clearUpcoming();
        QTRY_VERIFY(refused > 0);
        QTest::qWait(150);
        QVERIFY2(refused <= 8, qPrintable(QString::number(refused)));
        QCOMPARE(ids.size(), 40);
        refuse = false;
        // Emptying a queue does not hold back the news of another one.
        hold = true;
        removed.clear();
        playback.clearUpcoming();
        QTRY_COMPARE(held.size(), 8);
        route = "other";
        playback.choose("leader");
        QTRY_COMPARE(playback.time.index, 1);
        current = 0;
        report("queue_updated", "other");
        QTRY_COMPARE(playback.time.index, 0);
        hold = false;
        for (const auto &answer : std::as_const(held))
            send(answer);
        QTRY_COMPARE(removed.size(), 38);
        ma.session.close();
    }
    void lyricsProtocol() {
        QWebSocketServer server("lyrics", QWebSocketServer::NonSecureMode);
        QVERIFY(server.listen(QHostAddress::LocalHost));
        MusicAssistant ma;
        Playback playback(ma);
        QVERIFY(playback.supports(Feature::Lyrics));
        // Synthetic lyrics in the shapes Music Assistant 2.10.16 stores.
        const QHash<QString, QJsonObject> tracks{
            {"library://track/1",
             {{"uri", "library://track/1"},
              {"media_type", "track"},
              {"duration", 200.25},
              {"metadata", QJsonObject{{"lyrics", "one\ntwo"},
                                       {"lrc_lyrics", "[00:01.00]one\n[00:02.50]two"}}}}},
            {"library://track/2",
             {{"uri", "library://track/2"}, {"media_type", "track"}, {"duration", 180}}},
            {"library://track/4",
             {{"uri", "library://track/4"}, {"media_type", "track"}, {"duration", 90}}}};
        QStringList lookups;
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
                    response["result"] = QJsonObject{{"user", QJsonObject{{"role", "admin"}}}};
                } else if (cmd == "music/item_by_uri") {
                    const auto uri = args["uri"].toString();
                    if (tracks.contains(uri))
                        response["result"] = tracks[uri];
                    else
                        reject();
                } else if (cmd == "metadata/get_track_lyrics") {
                    const auto uri = args["track"]["uri"].toString();
                    lookups.append(uri);
                    if (uri == "library://track/2")
                        response["result"] = QJsonArray{"Plain only", QJsonValue()};
                    else
                        reject();
                } else {
                    response["result"] = QJsonArray{};
                }
                socket->sendTextMessage(QJsonDocument(response).toJson());
            });
        });
        QSignalSpy found(&ma, &Provider::lyricsFound), failed(&ma, &Provider::lyricsFailed),
            changed(&ma, &Provider::lyricsChanged), failure(&playback, &Playback::failure);
        ma.session.open(QUrl("http://127.0.0.1:" + QString::number(server.serverPort())), "secret");
        QTRY_VERIFY(ma.session.online);
        const auto answer = [&](int ticket) {
            for (const auto &args : std::as_const(found))
                if (args[0].toInt() == ticket)
                    return args[1].value<Lyrics>();
            return Lyrics{};
        };

        // Stored LRC needs no extra lookup.
        ma.requestLyrics(1, "library://track/1");
        QTRY_COMPARE(found.size(), 1);
        auto lyrics = answer(1);
        QCOMPARE(lyrics.timing, LyricsTiming::Line);
        QCOMPARE(lyrics.source, "Music Assistant");
        QCOMPARE(lyrics.lines.size(), 2);
        QCOMPARE(lyrics.lines[1].start, 2500);
        QCOMPARE(lyrics.lines[1].end, 200250);
        QVERIFY(lookups.isEmpty());

        // Without stored lyrics, the server's providers are asked once.
        ma.requestLyrics(2, "library://track/2");
        QTRY_COMPARE(found.size(), 2);
        QCOMPARE(lookups, QStringList{"library://track/2"});
        lyrics = answer(2);
        QCOMPARE(lyrics.timing, LyricsTiming::None);
        QCOMPARE(lyrics.lines.first().text, "Plain only");

        // A rejected lookup means no lyrics and stays out of the notifications.
        const auto warnings = failure.size();
        ma.requestLyrics(4, "library://track/4");
        QTRY_COMPARE(found.size(), 3);
        QVERIFY(answer(4).empty());
        QCOMPARE(failure.size(), warnings);

        // A failed track read is a failure that the engine may retry.
        ma.requestLyrics(3, "library://track/3");
        QTRY_COMPARE(failed.size(), 1);
        QCOMPARE(failed.first()[0].toInt(), 3);

        ma.requestLyrics(5, "library://album/1");
        QCOMPARE(found.size(), 4);
        QVERIFY(answer(5).empty());

        socket->sendTextMessage(QJsonDocument(QJsonObject{{"event", "media_item_updated"},
                                                          {"object_id", "library://track/2"},
                                                          {"data", tracks["library://track/2"]}})
                                    .toJson());
        QTRY_COMPARE(changed.size(), 1);
        QCOMPARE(changed.first()[0].toString(), "library://track/2");

        // Position reports keep their fractional seconds.
        emit ma.session.event("queue_time_updated", "", 12.75);
        QCOMPARE(playback.time.position, 12.75);
        QCOMPARE(playback.elapsedMs(), 12750);
        ma.session.close();
    }
    void protocol() {
        QWebSocketServer server("test", QWebSocketServer::NonSecureMode);
        QVERIFY(server.listen(QHostAddress::LocalHost));
        MusicAssistant ma;
        Playback p(ma);
        QSignalSpy rows(&p, &Playback::results);
        QHash<QString, QJsonObject> calls;
        QSignalSpy auth(&ma.session, &Session::ready);
        connect(&server, &QWebSocketServer::newConnection, this, [&] {
            auto ws = server.nextPendingConnection();
            ws->setParent(&server);
            ws->sendTextMessage(R"({"schema_version":65})");
            connect(ws, &QWebSocket::textMessageReceived, ws, [ws, &calls](QString message) {
                auto m = QJsonDocument::fromJson(message.toUtf8()).object();
                auto cmd = m["command"].toString();
                calls.insert(cmd, m["args"].toObject());
                QJsonObject response{{"message_id", m["message_id"]}};
                auto send = [&] { ws->sendTextMessage(QJsonDocument(response).toJson()); };
                if (cmd == "auth") {
                    QCOMPARE(m["args"].toObject()["token"].toString(), "secret");
                    response["result"] = QJsonObject{{"user", QJsonObject{{"role", "user"}}}};
                } else if (cmd == "auth/scopes") {
                    response["result"] = QJsonObject{{"user", QJsonArray{"queues.control"}}};
                } else if (cmd == "players/all") {
                    response["result"] =
                        QJsonDocument::fromJson(
                            R"([{"player_id":"remote","name":"PC","supported_features":["pause"],"volume_level":80},{"player_id":"local","name":"PC","output_protocols":[{"protocol_domain":"sendspin","output_protocol_id":"native","is_native":true}],"protocols":[{"protocol_id":"peer","domain":"sendspin","role":"native"}]}])")
                            .array();
                } else if (cmd == "player_queues/get_active_queue") {
                    response["result"] = QJsonObject{{"queue_id", "active"},
                                                     {"state", "playing"},
                                                     {"current_index", 3},
                                                     {"repeat_mode", "all"}};
                } else if (cmd == "player_queues/items") {
                    QJsonArray entries;
                    const auto args = m["args"].toObject();
                    for (int i = args["offset"].toInt(); i < 5; ++i)
                        entries.append(QJsonObject{{"name", QString("Entry %1").arg(i)}});
                    response["result"] = entries;
                } else if (cmd == "music/item_by_uri") {
                    const auto key = calls[cmd]["uri"].toString();
                    response["result"] = QJsonObject{
                        {"uri", key.endsWith("/mapped") ? QString("library://artist/21") : key},
                        {"name", "Artist"},
                        {"media_type", "artist"},
                        {"duration", 0},
                        {"image", QJsonObject{{"proxy_id", "artist-art"}}},
                        {"metadata",
                         QJsonDocument::fromJson(
                             R"({"description":"A duo.<br/><br/>From <b>Nantes</b> &amp; Lyon.",
                                 "genres":["synthpop","Ambient"],"artist_entity_type":"group",
                                 "life_span":{"begin":"2016-03"},"images":[
                                 {"type":"thumb","proxy_id":"square"},
                                 {"type":"landscape","proxy_id":"titled"},
                                 {"type":"fanart","proxy_id":"stage"}]})")
                             .object()}};
                } else if (cmd == "music/artists/artist_tracks") {
                    response["result"] = calls[cmd]["item_id"] == "21"
                                             ? QJsonArray{QJsonObject{{"name", "Library track"}}}
                                             : QJsonArray{};
                } else if (cmd == "music/artists/top_tracks") {
                    response["result"] = QJsonArray{QJsonObject{{"name", "Provider track"}}};
                } else if (cmd == "music/artists/artist_albums") {
                    response["result"] = QJsonArray{QJsonObject{
                        {"name", "Artist album"}, {"media_type", "album"}, {"album_type", "ep"}}};
                } else if (cmd == "music/artists/similar_artists" &&
                           calls[cmd]["item_id"] == "mapped") {
                    response["result"] = QJsonArray{
                        QJsonObject{{"uri", "remote://artist/near"},
                                    {"name", "Near"},
                                    {"media_type", "artist"},
                                    {"metadata", QJsonObject{{"description", "A long text"}}}}};
                } else if (cmd == "music/artists/similar_artists") {
                    response["error_code"] = 1;
                    response["details"] = "Invalid command";
                } else if (cmd == "music/artists/library_items") {
                    response["error_code"] = 1;
                    response["details"] = "Access denied";
                } else if (cmd == "music/albums/count") {
                    response["result"] = 340;
                } else if (cmd == "music/tracks/count") {
                    response["error_code"] = 1;
                    response["details"] = "Invalid command";
                } else if (cmd == "music/search") {
                    response["result"] =
                        QJsonObject{{"tracks", QJsonArray{QJsonObject{{"name", "Test"}}}}};
                } else if (cmd == "music/playlists/playlist_tracks") {
                    QCOMPARE(m["args"].toObject()["item_id"].toString(), "a/b");
                    response["result"] = QJsonArray{QJsonObject{{"name", "A"}}};
                    response["partial"] = true;
                    send();
                    response["partial"] = false;
                    response["result"] = QJsonArray{QJsonObject{{"name", "B"}}};
                } else
                    response["result"] = QJsonArray{};
                send();
            });
        });
        ma.session.open(QUrl("http://127.0.0.1:" + QString::number(server.serverPort())), "secret");
        QTRY_COMPARE(auth.count(), 1);
        p.browse(12, Section::Detail, "", "library://playlist/a/b", 0);
        QTRY_COMPARE(rows.size(), 1);
        QCOMPARE(rows.first().at(1).toList().size(), 2);
        p.browse(13, Section::Search, "Test", "", 0);
        QTRY_COMPARE(rows.size(), 2);
        QCOMPARE(rows.last()[1].toList().first().toMap()["title"].toString(), "Test");
        QCOMPARE(calls["music/search"]["search_query"].toString(), "Test");
        p.browse(14, Section::Albums, "", "", 60);
        QTRY_COMPARE(rows.size(), 3);
        QCOMPARE(calls["music/albums/library_items"]["offset"].toInt(), 60);
        QSignalSpy totals(&p, &Playback::counted), refusals(&p, &Playback::failure);
        p.count(18, Section::Albums);
        QTRY_COMPARE(totals.size(), 1);
        QCOMPARE(totals.first(), QVariantList({18, 340}));
        // An older server refuses the command. The library then shows no total, and no error.
        p.count(19, Section::Tracks);
        p.count(20, Section::Albums);
        QTRY_COMPARE(totals.size(), 2);
        QCOMPARE(totals.last()[0].toInt(), 20);
        QVERIFY(refusals.isEmpty());
        const QString artist = "remote://artist/mapped";
        p.browse(16, Section::Detail, "", artist, 0);
        QTRY_COMPARE(rows.size(), 4);
        QCOMPARE(rows.last()[0].toInt(), 16);
        QCOMPARE(calls["music/artists/artist_tracks"]["item_id"].toString(), "21");
        QCOMPARE(calls["music/artists/artist_tracks"]["provider_instance_id_or_domain"].toString(),
                 "library");
        QCOMPARE(calls["music/artists/artist_albums"]["item_id"].toString(), "21");
        QCOMPARE(calls["music/artists/top_tracks"]["item_id"].toString(), "21");
        // The ranked song, the one of the library, then the album.
        const auto listing = rows.last()[1].toList();
        QCOMPARE(listing.size(), 3);
        QCOMPARE(listing[0].toMap()["popular"].toBool(), true);
        QCOMPARE(listing[1].toMap()["title"].toString(), "Library track");
        QCOMPARE(listing[1].toMap()["popular"].toBool(), false);
        QVERIFY(p.resolvedMedia(artist)["art"].toString().contains("artist-art"));
        QCOMPARE(rows.last()[1].toList().last().toMap()["albumType"].toString(), "ep");
        const auto described = p.resolvedMedia(artist);
        // The plain wide picture comes before the one that may carry a name.
        QVERIFY(described["wideArt"].toString().contains("stage"));
        QCOMPARE(described["biography"].toString(), "A duo.\n\nFrom Nantes & Lyon.");
        QCOMPARE(described["genres"].toStringList(), QStringList({"Ambient", "synthpop"}));
        QCOMPARE(described["formed"].toInt(), 2016);
        QCOMPARE(described["born"].toInt(), 0);
        // Neighbours come without the texts that only their own page shows. An older server refuses
        // the command, which is no error for the user.
        QSignalSpy neighbours(&p, &Playback::similarFound);
        p.similar(21, "remote://artist/unknown");
        p.similar(22, artist);
        QTRY_COMPARE(neighbours.size(), 1);
        QCOMPARE(neighbours.first()[0].toInt(), 22);
        const auto near = neighbours.first()[1].toList().value(0).toMap();
        QCOMPARE(near["key"].toString(), "remote://artist/near");
        QVERIFY(near["biography"].toString().isEmpty());
        QCOMPARE(
            calls["music/artists/similar_artists"]["provider_instance_id_or_domain"].toString(),
            "remote");
        QVERIFY(refusals.isEmpty());

        p.browse(17, Section::Detail, "", "remote://artist/catalog-only", 0);
        QTRY_COMPARE(rows.size(), 5);
        QCOMPARE(rows.last()[0].toInt(), 17);
        QCOMPARE(calls["music/artists/top_tracks"]["item_id"].toString(), "catalog-only");
        QCOMPARE(rows.last()[1].toList().size(), 2);
        QSignalSpy rejected(&p, &Playback::failure);
        QSignalSpy failed(&p, &Playback::browseFailed);
        p.browse(15, Section::Artists, "", "", 0);
        QTRY_COMPARE(rejected.size(), 1);
        QCOMPARE(failed.size(), 1);
        QCOMPARE(failed.first()[0].toInt(), 15);
        QCOMPARE(rejected.first()[0].value<ProviderError>().kind, ErrorKind::Catalog);
        QVERIFY(ma.settings.connected());
        QTRY_COMPARE(p.deviceModel()->count(), 2);
        p.choose("remote");
        QTRY_COMPARE(p.time.state, Transport::Playing);
        QCOMPARE(p.time.repeat, Repeat::All);
        QVERIFY(p.canPause());
        QCOMPARE(p.device.volume, -1);
        p.control(Action::Volume, 10);
        QCOMPARE(rejected.last()[0].value<ProviderError>().kind, ErrorKind::Unsupported);
        QTRY_COMPARE(p.queueModel()->count(), 1);
        QCOMPARE(p.queueModel()->first()["index"].toInt(), 4);
        QCOMPARE(calls["player_queues/items"]["offset"].toInt(), 0);
        QCOMPARE(p.entryModel()->count(), 5);
        QCOMPARE(p.currentEntry(), 3);
        QCOMPARE(p.entryModel()->first()["place"].toString(), "earlier");
        p.play("album", "track", true);
        const QString play = "player_queues/play_media";
        QTRY_COMPARE(calls[play]["option"].toString(), "replace");
        QCOMPARE(calls[play]["queue_id"].toString(), "active");
        QCOMPARE(calls[play]["start_item"].toString(), "track");
        QVERIFY(calls[play]["shuffle"].toBool());
        QTRY_VERIFY(p.canEnqueue());
        p.enqueue("track", true);
        QTRY_COMPARE(calls[play]["option"].toString(), "next");
        p.enqueue("track", false);
        QTRY_COMPARE(calls[play]["option"].toString(), "add");
        p.control(Action::Toggle);
        p.control(Action::Jump, 4);
        QTRY_COMPARE(calls["players/cmd/play_pause"]["player_id"].toString(), "remote");
        QTRY_COMPARE(calls["player_queues/play_index"]["index"].toInt(), 4);
        QTemporaryDir bin;
        QVERIFY(bin.isValid());
        const auto path = qgetenv("PATH");
        qputenv("PATH", bin.path().toUtf8());
        const auto restorePath = qScopeGuard([&] { qputenv("PATH", path); });
        ma.settings.toggleLocal("wss://localhost/sendspin?token=forbidden");
        QCOMPARE(p.device.id, "remote");
        ma.settings.toggleLocal("ws://localhost:8927/sendspin");
        QVERIFY(!ma.settings.local());
        QVERIFY(!p.state()["waiting"].toBool());
        QVERIFY(p.device.id.isEmpty());
        QCOMPARE(rejected.last()[0].value<ProviderError>().kind, ErrorKind::LocalAudio);
        QFile stub(bin.filePath("sendspin-cli"));
        QVERIFY(stub.open(QIODevice::WriteOnly));
        stub.write(R"(#!/bin/sh
if [ "$1" = status-kv ]; then
    echo version=1
    echo client_id=peer
    echo connected=1
    if [ -f "$0.paired" ]; then
        echo trust=paired
    else
        echo trust=unpaired
        echo pairing_code=123456
    fi
    exit 0
fi
exec /bin/sleep 20
)");
        stub.close();
        QVERIFY(stub.setPermissions(QFile::ReadOwner | QFile::ExeOwner));
        ma.settings.toggleLocal("wss://localhost/proxy/sendspin");
        QCOMPARE(ma.settings.audioUrl(), "wss://localhost/proxy/sendspin");
        QTRY_VERIFY(ma.settings.pairing());
        QCOMPARE(ma.settings.pairingCode(), "123456");
        QVERIFY(p.device.id.isEmpty());
        QFile paired(stub.fileName() + ".paired");
        QVERIFY(paired.open(QIODevice::WriteOnly));
        QTRY_COMPARE(p.device.id, "local");
        QVERIFY(ma.settings.pairingCode().isEmpty());
        QVERIFY(!p.canPause());
        QVERIFY(p.state()["local"].toBool());
        p.choose("remote");
        QTRY_VERIFY(!ma.settings.local());
        QCOMPARE(p.device.id, "remote");
        server.findChild<QWebSocket *>()->close();
        QTRY_COMPARE_WITH_TIMEOUT(auth.count(), 2, 4000);
        ma.session.close();
    }
#ifdef Q_OS_LINUX
    // What the interface tells of a connection. No keyring is involved.
    void connectionStates() {
        QTemporaryDir empty;
        const auto path = qgetenv("PATH");
        const auto restore = qScopeGuard([&] {
            qputenv("PATH", path);
            QSettings().remove("server");
        });
        qputenv("PATH", QFile::encodeName(empty.path()));
        QSettings().remove("server");
        QWebSocketServer server("test", QWebSocketServer::NonSecureMode);
        QVERIFY(server.listen(QHostAddress::LocalHost));
        connect(&server, &QWebSocketServer::newConnection, this, [&] {
            auto ws = server.nextPendingConnection();
            ws->setParent(&server);
            ws->sendTextMessage(R"({"schema_version":65})");
            connect(ws, &QWebSocket::textMessageReceived, ws, [ws](QString message) {
                const auto m = QJsonDocument::fromJson(message.toUtf8()).object();
                QJsonObject response{{"message_id", m["message_id"]}};
                if (m["args"].toObject()["token"] == "good")
                    response["result"] = QJsonObject{{"user", QJsonObject{{"role", "user"}}}};
                else
                    response["error_code"] = 20;
                ws->sendTextMessage(QJsonDocument(response).toJson());
            });
        });
        MaSession session;
        QSignalSpy failures(&session, &ProviderSession::failure);
        QVERIFY(!session.configured() && !session.stuck());
        const auto address = QString("http://127.0.0.1:%1").arg(server.serverPort());
        for (const QString wrong : {"", "music.example", "ftp://music.example",
                                    "http://me@music.example", "http://music.example?token=1"})
            QVERIFY(!session.login(wrong, "good", true));
        QVERIFY(!session.login(address, " ", true));
        QCOMPARE(failures.size(), 6);
        QVERIFY(!session.configured());

        QVERIFY(session.login(address, "wrong", true));
        QVERIFY(session.configured() && !session.stuck());
        QCOMPARE(session.address(), address);
        // Another token is needed, and the reason stays on screen.
        QTRY_VERIFY(session.stuck());
        QVERIFY(session.status.contains("jeton"));
        QVERIFY(session.login(address, "good", true));
        QVERIFY(!session.stuck());
        QTRY_VERIFY(session.connected());
        // A lost server is asked again, so there is nothing to change.
        server.close();
        for (auto *ws : server.findChildren<QWebSocket *>())
            ws->abort();
        QTRY_VERIFY(!session.connected());
        QTRY_COMPARE(session.connection, Connection::Failed);
        QVERIFY(session.configured() && !session.stuck());
        session.transport.close();
    }
    void localAudioRouting() {
        QTemporaryDir bin;
        QVERIFY(bin.isValid());
        const auto env = QProcessEnvironment::systemEnvironment();
        const auto restore = qScopeGuard([&] {
            for (auto key : {"PATH", "PIPEWIRE_RUNTIME_DIR", "PIPEWIRE_REMOTE", "PULSE_SINK",
                             "PULSE_SERVER"}) {
                if (env.contains(key))
                    qputenv(key, env.value(key).toLocal8Bit());
                else
                    qunsetenv(key);
            }
        });
        qputenv("PATH", bin.path().toLocal8Bit());
        qputenv("PIPEWIRE_RUNTIME_DIR", bin.path().toLocal8Bit());
        qunsetenv("PIPEWIRE_REMOTE");
        qunsetenv("PULSE_SINK");
        qunsetenv("PULSE_SERVER");
        QFile stub(bin.filePath("sendspin-cli"));
        QVERIFY(stub.open(QIODevice::WriteOnly));
        stub.write(R"(#!/bin/sh
[ "$1" = status-kv ] && exit 0
while [ -n "$2" ]; do
    if [ "$1" = --output ]; then
        echo "$2" > "$0.output"
        exec /bin/sleep 20
    fi
    shift
done
)");
        stub.close();
        QVERIFY(stub.setPermissions(QFile::ReadOwner | QFile::ExeOwner));
        const auto check = [&](const QByteArray &backend) {
            QFile output(stub.fileName() + ".output");
            LocalPlayer player;
            player.start("ws://localhost:8927/sendspin");
            QTRY_VERIFY(output.size() > 0);
            QVERIFY(output.open(QIODevice::ReadOnly));
            QCOMPARE(output.readAll().trimmed(), backend);
            QVERIFY(output.remove());
        };
        check("pulse");
        QLocalServer pipewire;
        QVERIFY(pipewire.listen(bin.filePath("pipewire-0")));
        check("pipewire");
        qputenv("PULSE_SINK", "monitor-test");
        check("pulse");
        qunsetenv("PULSE_SINK");
        qputenv("PULSE_SERVER", "remote");
        check("pulse");
    }
#endif
    void liveMediaActions() {
        const auto output = qEnvironmentVariable("SILLAGE_TEST_MEDIA_OUTPUT");
        if (output.isEmpty())
            QSKIP("Isolated Music Assistant server and disposable output required");
        MusicAssistant ma;
        Playback playback(ma);
        QSignalSpy warnings(&playback, &Playback::warning);
        QFile token;
        QVERIFY(token.open(stdin, QIODevice::ReadOnly));
        ma.session.open(QUrl(qEnvironmentVariable("SILLAGE_TEST_URL")),
                        QString::fromUtf8(token.readAll()).trimmed());
        QTRY_VERIFY(ma.session.online);
        ma.settings.choose(output);
        QTRY_COMPARE(playback.device.id, output);
        QSignalSpy rows(&playback, &Playback::results);
        playback.browse(1, Section::Search, "Silence 1", "", 0);
        QTRY_VERIFY(!rows.empty());
        const auto search = rows.takeFirst()[1].toList();
        QVariantMap track;
        for (const auto &row : search) {
            if (row.toMap()["kind"] == "track" && row.toMap()["title"] == "Silence 1") {
                track = row.toMap();
                break;
            }
        }
        QVERIFY(!track.isEmpty());
        const auto key = track["key"].toString();
        const auto album = track["album"].toMap()["key"].toString();
        QVERIFY(!track["artists"].toList().isEmpty());
        const auto artist = track["artists"].toList().first().toMap()["key"].toString();
        for (const auto &parent : {album, artist}) {
            QVERIFY(!parent.isEmpty());
            playback.browse(2, Section::Detail, "", parent, 0);
            QTRY_VERIFY(!rows.empty());
            QVERIFY(!rows.takeFirst()[1].toList().isEmpty());
        }
        QTRY_VERIFY(playback.canSetPreference(key, false));
        QVERIFY(!playback.canSetPreference(key, true));
        for (bool value : {true, false}) {
            playback.setPreference(key, false, value);
            QTRY_COMPARE(playback.preference(key, false), QVariant(value));
            QTRY_VERIFY(playback.canSetPreference(key, false));
            QJsonValue stored;
            ma.session.request("music/item_by_uri", {{"uri", key}},
                               [&](QJsonValue data) { stored = data; });
            QTRY_VERIFY(stored.isObject());
            QCOMPARE(stored["favorite"].toBool(), value);
        }

        playback.play(key);
        QTRY_COMPARE_WITH_TIMEOUT(playback.time.state, Transport::Playing, 15000);
        for (int i = 0; i < 3; ++i) {
            playback.enqueue(key, false);
            QTRY_COMPARE(playback.queueModel()->count(), i + 1);
        }
        const auto row = [&](int index) {
            auto *model = playback.queueModel();
            return model->data(model->index(index), Qt::UserRole).toMap();
        };
        const auto retained = row(0)["id"];
        const auto duplicate = row(1)["id"];
        const auto target = row(2);
        QCOMPARE(target["key"].toString(), key);
        QCOMPARE(row(1)["key"].toString(), key);
        QVERIFY(target["id"] != duplicate);
        QVERIFY(target["removable"].toBool());
        playback.removeUpcoming(output, target["queue"].toString(), target["id"].toString());
        QTRY_COMPARE(playback.queueModel()->count(), 2);
        QCOMPARE(row(0)["id"], retained);
        QCOMPARE(row(1)["id"], duplicate);
        QCOMPARE(playback.time.current.key, key);
        QCOMPARE(playback.time.state, Transport::Playing);
        QCOMPARE(warnings.size(), 0);
        playback.control(Action::Stop);
        QTRY_VERIFY(playback.time.state != Transport::Playing);
    }
    // Plays tests/lyrics-fixture.sh tracks on a disposable output of an isolated server.
    void liveLyrics() {
        const auto output = qEnvironmentVariable("SILLAGE_TEST_LYRICS_OUTPUT");
        if (output.isEmpty())
            QSKIP("Isolated Music Assistant server with the lyrics fixture required");
        MusicAssistant ma;
        Playback playback(ma);
        LyricsEngine lyrics(playback, ma);
        QFile token;
        QVERIFY(token.open(stdin, QIODevice::ReadOnly));
        ma.session.open(QUrl(qEnvironmentVariable("SILLAGE_TEST_URL")),
                        QString::fromUtf8(token.readAll()).trimmed());
        QTRY_VERIFY(ma.session.online);
        ma.settings.choose(output);
        QTRY_COMPARE(playback.device.id, output);
        lyrics.setEnabled(true);
        const auto key = [&](const QString &title) {
            QSignalSpy rows(&playback, &Playback::results);
            playback.browse(1, Section::Search, title, "", 0);
            if (!rows.wait(20000))
                return QString();
            for (const auto &row : rows.first()[1].toList())
                if (row.toMap()["kind"] == "track" && row.toMap()["title"] == title)
                    return row.toMap()["key"].toString();
            return QString();
        };
        const auto text = [&](int index) {
            return lyrics.lineModel()
                ->data(lyrics.lineModel()->index(index), Qt::UserRole)
                .toMap()["text"]
                .toString();
        };
        const auto start = [&](int index) { return lyrics.document().lines.value(index).start; };
        const auto sidecar = key("Sidecar Timing");
        QVERIFY(!sidecar.isEmpty());
        playback.play(sidecar);
        QTRY_COMPARE_WITH_TIMEOUT(playback.time.current.key, sidecar, 15000);
        QTRY_COMPARE_WITH_TIMEOUT(lyrics.status(), LyricsEngine::Status::Synced, 15000);
        QCOMPARE(lyrics.source(), "Music Assistant");
        QCOMPARE(lyrics.precision(), 10);
        QVERIFY(!lyrics.wordTimed());
        QCOMPARE(lyrics.lineModel()->count(), 10);
        QCOMPARE(text(3), "Word tags here");
        QCOMPARE(text(6), QString::fromUtf8("Unicode: café, 夜空, שלום, 🎶"));
        QCOMPARE(text(7), "A repeated chorus line");
        QTRY_COMPARE_WITH_TIMEOUT(playback.time.state, Transport::Playing, 15000);

        // Each line change happens once the estimated position reaches the line.
        QList<qint64> lags;
        connect(&lyrics, &LyricsEngine::progressed, this, [&] {
            if (lyrics.current() >= 0 && lyrics.running())
                lags.append(playback.elapsedMs() - start(lyrics.current()));
        });
        QTRY_VERIFY_WITH_TIMEOUT(lyrics.current() >= 3, 20000);
        // Compare the estimate with the server's own position, read at the same moment.
        QList<qint64> drift;
        for (int i = 0; i < 4; ++i) {
            QJsonObject queue;
            ma.session.request("player_queues/get_active_queue", {{"player_id", output}},
                               [&](QJsonValue q) { queue = q.toObject(); });
            QTRY_VERIFY(!queue.isEmpty());
            double server = queue["elapsed_time"].toDouble();
            const auto stamp = queue["elapsed_time_last_updated"].toDouble();
            server += QDateTime::currentMSecsSinceEpoch() / 1000. - stamp;
            drift.append(playback.elapsedMs() - qRound64(server * 1000));
            QTest::qWait(700);
        }
        qInfo() << "line lag ms" << lags << "estimate minus server ms" << drift;
        for (auto lag : std::as_const(lags))
            QVERIFY2(lag >= 0 && lag < 100, "Line changes follow the estimated position");
        for (auto value : std::as_const(drift))
            QVERIFY2(qAbs(value) < 1000, "Estimate stays within a second of the server");

        // Click-to-seek lands in the chosen line and the engine follows the reported position.
        lyrics.seekTo(8);
        QTRY_COMPARE_WITH_TIMEOUT(lyrics.current(), 8, 5000);
        QVERIFY(playback.elapsedMs() >= 34000);
        playback.control(Action::Pause);
        QTRY_VERIFY_WITH_TIMEOUT(playback.time.state != Transport::Playing, 10000);
        QVERIFY(!lyrics.running());
        const int held = lyrics.current();
        QTest::qWait(1500);
        QCOMPARE(lyrics.current(), held);
        lyrics.setOffset(-4000);
        QCOMPARE(lyrics.current(), 9);
        lyrics.setOffset(0);
        QCOMPARE(lyrics.current(), held);
        playback.control(Action::Seek, 3);
        QTRY_COMPARE_WITH_TIMEOUT(lyrics.current(), 0, 10000);
        playback.control(Action::Play);
        QTRY_COMPARE_WITH_TIMEOUT(playback.time.state, Transport::Playing, 10000);
        QTRY_COMPARE_WITH_TIMEOUT(lyrics.current(), 1, 10000);

        // Track changes replace the lyrics; precision and format come from the server.
        const auto tagged = key("Tagged Timing");
        playback.play(tagged);
        QTRY_COMPARE_WITH_TIMEOUT(playback.time.current.key, tagged, 15000);
        QTRY_COMPARE_WITH_TIMEOUT(lyrics.status(), LyricsEngine::Status::Synced, 15000);
        QCOMPARE(lyrics.precision(), 1);
        QCOMPARE(start(0), 1250);
        QCOMPARE(text(0), "Tagged line one");
        const auto plain = key("Plain Words");
        playback.play(plain);
        QTRY_COMPARE_WITH_TIMEOUT(lyrics.status(), LyricsEngine::Status::Plain, 15000);
        QCOMPARE(text(3), QString::fromUtf8("Second stanza, accents éàü"));
        QVERIFY(!lyrics.canSeek());
        const auto none = key("No Lyrics");
        playback.play(none);
        QTRY_COMPARE_WITH_TIMEOUT(lyrics.status(), LyricsEngine::Status::Unavailable, 35000);
        playback.control(Action::Stop);
        QTRY_VERIFY_WITH_TIMEOUT(playback.time.state != Transport::Playing, 10000);
    }
    void live() {
        if (!qEnvironmentVariableIsSet("SILLAGE_TEST_URL"))
            QSKIP("Serveur de test isolé requis");
        MusicAssistant ma;
        Playback p(ma);
        auto &sys = ma.settings;
        connect(&p, &Playback::warning, this, [](QString msg) { qWarning() << msg; });
        QFile file;
        QVERIFY(file.open(stdin, QIODevice::ReadOnly));
        ma.session.open(QUrl(qEnvironmentVariable("SILLAGE_TEST_URL")),
                        QString::fromUtf8(file.readAll()).trimmed());
        QTRY_VERIFY(ma.session.online);
        QSignalSpy rows(&p, &Playback::results);
        p.browse(1, Section::Albums, "", "", 0);
        QTRY_VERIFY(!rows.empty());
        auto albums = rows.takeFirst()[1].toList();
        QVERIFY(!albums.empty());
        auto key = albums.first().toMap()["key"].toString();
        p.browse(2, Section::Detail, "", key, 0);
        QTRY_VERIFY(!rows.empty());
        QCOMPARE(rows.takeFirst()[1].toList().size(), 3);
        p.browse(3, Section::Search, "Silence", "", 0);
        QTRY_VERIFY_WITH_TIMEOUT(!rows.empty(), 20000);
        QVERIFY(!rows.takeFirst()[1].toList().empty());
        for (auto kind : {Section::Artists, Section::Tracks, Section::Playlists}) {
            p.browse(4, kind, "", "", 0);
            QTRY_VERIFY(!rows.empty());
            auto list = rows.takeFirst()[1].toList();
            QVERIFY(!list.empty());
            if (kind != Section::Tracks) {
                p.browse(5, Section::Detail, "", list.first().toMap()["key"].toString(), 0);
                QTRY_VERIFY(!rows.empty());
                rows.clear();
            }
        }
        sys.toggleLocal(qEnvironmentVariable("SILLAGE_TEST_SPIN"));
        p.play(key);
        QVERIFY(p.state()["pending"].toBool());
        QTRY_VERIFY_WITH_TIMEOUT(p.state()["local"].toBool(), 35000);
        QTRY_COMPARE_WITH_TIMEOUT(p.time.state, Transport::Playing, 20000);
        QTRY_COMPARE(p.queueModel()->count(), 2);
        qInfo() << p.time.current.title;
        QTRY_VERIFY_WITH_TIMEOUT(p.position() > 2, 8000);
        p.control(Action::Pause);
        QTRY_VERIFY_WITH_TIMEOUT(
            p.time.state == Transport::Paused || p.time.state == Transport::Stopped, 10000);
        qInfo() << "Pause result" << int(p.time.state) << "CanPause" << p.canPause();
        p.control(Action::Play);
        QTRY_COMPARE_WITH_TIMEOUT(p.time.state, Transport::Playing, 10000);
        p.control(Action::Seek, 30);
        QTRY_VERIFY_WITH_TIMEOUT(p.position() >= 29, 10000);
        p.control(Action::Volume, 38);
        QTRY_COMPARE(p.device.volume, 38);
        p.control(Action::Volume, 42);
        QTRY_COMPARE(p.device.volume, 42);
        p.control(Action::Next);
        QTRY_COMPARE_WITH_TIMEOUT(p.time.index, 1, 10000);
        p.control(Action::Previous);
        QTRY_COMPARE_WITH_TIMEOUT(p.time.index, 0, 10000);
        p.enqueue(p.time.current.key, false);
        QTRY_COMPARE_WITH_TIMEOUT(p.queueModel()->count(), 3, 10000);
        p.control(Action::Stop);
        QTRY_VERIFY_WITH_TIMEOUT(p.time.state != Transport::Playing, 10000);
    }
};
QTEST_GUILESS_MAIN(Tests)
#include "tests.moc"
