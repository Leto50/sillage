#include "catalog.h"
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
        emit ma.upcoming(initial);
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
            emit ma.upcoming(initial);
            emit ma.outputs(outputs);
        }
        QCOMPARE(moved.size() + inserted.size() + removed.size() + updated.size(), 0);
        QCOMPARE(deviceChanges.size(), 0);
        QCOMPARE(stateChanges.size(), 0);
        emit ma.upcoming({{song, 1, "b"}, {song, 2, "d"}, {song, 3, "a"}});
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
                    response["result"] = true;
                } else if (cmd == "players/all") {
                    response["result"] =
                        QJsonDocument::fromJson(
                            R"([{"player_id":"remote","name":"PC","supported_features":["pause"],"volume_level":80},{"player_id":"local","name":"PC","output_protocols":[{"protocol_domain":"sendspin","output_protocol_id":"peer"}]}])")
                            .array();
                } else if (cmd == "player_queues/get_active_queue") {
                    response["result"] = QJsonObject{{"queue_id", "active"},
                                                     {"state", "playing"},
                                                     {"current_index", 3},
                                                     {"repeat_mode", "all"}};
                } else if (cmd == "player_queues/items") {
                    response["result"] = QJsonArray{QJsonObject{{"name", "Suite"}}};
                } else if (cmd == "music/artists/library_items") {
                    response["error_code"] = 1;
                    response["details"] = "Access denied";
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
        p.play("album", "track", true);
        const QString play = "player_queues/play_media";
        QTRY_COMPARE(calls[play]["option"].toString(), "replace");
        QCOMPARE(calls[play]["queue_id"].toString(), "active");
        QCOMPARE(calls[play]["start_item"].toString(), "track");
        QVERIFY(calls[play]["shuffle"].toBool());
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
