#include "catalog.h"
#include "system.h"
#include "tls.h"
#include <QJsonDocument>
#include <QSignalSpy>
#include <QSslConfiguration>
#include <QSslKey>
#include <QTemporaryDir>
#include <QTest>
#include <QWebSocketServer>

class Tests : public QObject {
    Q_OBJECT
  private slots:
    void localRouting() {
        MusicAssistant ma;
        Playback playback(ma);
        const Output browser{"browser", "Firefox", 100, {}};
        const Output other{"remote", "Sillage", 80, {"other-peer"}};
        const Output pc{"universal", "Sillage", 25, {"local-peer"}};
        playback.waitForLocal();
        emit ma.outputs({browser, other});
        playback.play("library://track/1");
        QVERIFY(playback.state()["pending"].toBool());
        playback.identifyLocal("local-peer");
        QVERIFY(playback.device.id.isEmpty());
        emit ma.outputs({browser, other, pc});
        QCOMPARE(playback.device.id, pc.id);
        QVERIFY(playback.state()["local"].toBool());
        QVERIFY(!playback.state()["pending"].toBool());
        emit ma.outputs({browser});
        QVERIFY(playback.device.id.isEmpty());
        playback.select(browser.id);
        emit ma.outputs({pc, browser});
        QCOMPARE(playback.device.id, browser.id);
        playback.waitForLocal();
        playback.play("library://track/1");
        playback.control("play_pause");
        QVERIFY(!playback.state()["pending"].toBool());
        playback.identifyLocal("local-peer");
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
        QCOMPARE(System::defaultAudioUrl(QUrl("https://music.example/ma")),
                 "ws://music.example:8927/sendspin");
        QCOMPARE(System::defaultAudioUrl(QUrl("http://[::1]:8095")), "ws://[::1]:8927/sendspin");
        QVERIFY(System::defaultAudioUrl({}).isEmpty());
        QCOMPARE(
            System::defaultAudioUrl(QUrl("https://music.localhost"), QUrl("http://127.0.0.1:8095")),
            "ws://127.0.0.1:8927/sendspin");
        QCOMPARE(
            System::defaultAudioUrl(QUrl("https://music.example"), QUrl("http://127.0.0.1:8095")),
            "ws://music.example:8927/sendspin");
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
    }
    void protocol() {
        QWebSocketServer server("test", QWebSocketServer::NonSecureMode);
        QVERIFY(server.listen(QHostAddress::LocalHost));
        MusicAssistant ma;
        Playback p(ma);
        QSignalSpy rows(&p, &Playback::results);
        QSignalSpy auth(&ma.session, &Session::ready);
        connect(&server, &QWebSocketServer::newConnection, this, [&] {
            auto ws = server.nextPendingConnection();
            ws->setParent(&server);
            ws->sendTextMessage(R"({"schema_version":65})");
            connect(ws, &QWebSocket::textMessageReceived, ws, [ws](QString message) {
                auto m = QJsonDocument::fromJson(message.toUtf8()).object();
                auto cmd = m["command"].toString();
                QJsonObject response{{"message_id", m["message_id"]}};
                auto send = [&] { ws->sendTextMessage(QJsonDocument(response).toJson()); };
                if (cmd == "auth") {
                    QCOMPARE(m["args"].toObject()["token"].toString(), "secret");
                    response["result"] = true;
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
        p.browse(12, "detail", "", "library://playlist/a/b", 0);
        QTRY_COMPARE(rows.size(), 1);
        QCOMPARE(rows.first().at(1).toList().size(), 2);
        server.findChild<QWebSocket *>()->close();
        QTRY_COMPARE_WITH_TIMEOUT(auth.count(), 2, 4000);
        ma.session.close();
    }
    void live() {
        if (!qEnvironmentVariableIsSet("SILLAGE_TEST_URL"))
            QSKIP("Serveur de test isolé requis");
        MusicAssistant ma;
        Playback p(ma);
        System sys(ma, p);
        connect(&p, &Playback::warning, this, [](QString msg) { qWarning() << msg; });
        QFile file;
        QVERIFY(file.open(stdin, QIODevice::ReadOnly));
        ma.session.open(QUrl(qEnvironmentVariable("SILLAGE_TEST_URL")),
                        QString::fromUtf8(file.readAll()).trimmed());
        QTRY_VERIFY(ma.session.online);
        QSignalSpy rows(&p, &Playback::results);
        p.browse(1, "albums", "", "", 0);
        QTRY_VERIFY(!rows.empty());
        auto albums = rows.takeFirst()[1].toList();
        QVERIFY(!albums.empty());
        auto key = albums.first().toMap()["key"].toString();
        p.browse(2, "detail", "", key, 0);
        QTRY_VERIFY(!rows.empty());
        QCOMPARE(rows.takeFirst()[1].toList().size(), 3);
        p.browse(3, "search", "Silence", "", 0);
        QTRY_VERIFY_WITH_TIMEOUT(!rows.empty(), 20000);
        QVERIFY(!rows.takeFirst()[1].toList().empty());
        for (auto kind : {"artists", "tracks", "playlists"}) {
            p.browse(4, kind, "", "", 0);
            QTRY_VERIFY(!rows.empty());
            auto list = rows.takeFirst()[1].toList();
            QVERIFY(!list.empty());
            if (QString(kind) != "tracks") {
                p.browse(5, "detail", "", list.first().toMap()["key"].toString(), 0);
                QTRY_VERIFY(!rows.empty());
                rows.clear();
            }
        }
        sys.toggleLocal(qEnvironmentVariable("SILLAGE_TEST_SPIN"));
        QTRY_VERIFY_WITH_TIMEOUT(p.state()["local"].toBool(), 35000);
        p.play(key);
        QTRY_COMPARE_WITH_TIMEOUT(p.time.state, "playing", 20000);
        QTRY_COMPARE(p.property("queue").toList().size(), 2);
        qInfo() << p.time.current.title;
        QTRY_VERIFY_WITH_TIMEOUT(p.position() > 2, 8000);
        p.control("pause");
        QTRY_VERIFY_WITH_TIMEOUT(p.time.state == "paused" || p.time.state == "idle", 10000);
        p.control("play");
        QTRY_COMPARE_WITH_TIMEOUT(p.time.state, "playing", 10000);
        p.control("seek", 30);
        QTRY_VERIFY_WITH_TIMEOUT(p.position() >= 29, 10000);
        p.control("volume_set", 42);
        QTRY_COMPARE(p.device.volume, 42);
        p.control("next");
        QTRY_COMPARE_WITH_TIMEOUT(p.time.index, 1, 10000);
        p.control("previous");
        QTRY_COMPARE_WITH_TIMEOUT(p.time.index, 0, 10000);
        p.enqueue(p.time.current.key, false);
        QTRY_COMPARE_WITH_TIMEOUT(p.property("queue").toList().size(), 3, 10000);
        p.control("stop");
        QTRY_VERIFY_WITH_TIMEOUT(p.time.state != "playing", 10000);
    }
};
QTEST_GUILESS_MAIN(Tests)
#include "tests.moc"
