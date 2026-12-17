#include "fake_provider.h"
#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLocalServer>
#include <QLocalSocket>
#include <QSettings>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QtEndian>

using Opcode = DiscordIpc::Opcode;
using State = DiscordIpc::State;

// Stands in for the Discord client on a socket below a temporary runtime directory.
class FakeDiscord : public QObject {
  public:
    struct Received {
        Opcode opcode;
        QJsonObject payload;
    };
    QList<Received> frames;
    bool acceptHandshake = true;

    FakeDiscord() {
        connect(&server, &QLocalServer::newConnection, this, [this] {
            client = server.nextPendingConnection();
            buffer.clear();
            connect(client, &QLocalSocket::readyRead, this, &FakeDiscord::receive);
        });
    }
    bool listen(const QString &directory, const QString &name = "discord-ipc-0") {
        QDir().mkpath(directory);
        return server.listen(directory + '/' + name);
    }
    void stop() {
        server.close();
        if (client)
            client->abort();
        buffer.clear();
    }
    void send(const QByteArray &bytes) {
        client->write(bytes);
        client->flush();
    }
    int connections() const {
        return int(std::ranges::count(frames, Opcode::Handshake, &Received::opcode));
    }
    // Activities of SET_ACTIVITY commands, with an empty object for a cleared presence.
    QList<QJsonObject> activities() const {
        QList<QJsonObject> result;
        for (const auto &frame : frames)
            if (frame.payload["cmd"] == "SET_ACTIVITY")
                result << frame.payload["args"]["activity"].toObject();
        return result;
    }
    QJsonObject last() const {
        const auto all = activities();
        return all.isEmpty() ? QJsonObject() : all.last();
    }

  private:
    void receive() {
        if (!client)
            return;
        buffer += client->readAll();
        while (buffer.size() >= 8) {
            const auto opcode = Opcode(qFromLittleEndian<quint32>(buffer.constData()));
            const auto length = qFromLittleEndian<quint32>(buffer.constData() + 4);
            if (buffer.size() < 8 + qsizetype(length))
                return;
            frames.append({opcode, QJsonDocument::fromJson(buffer.mid(8, length)).object()});
            buffer.remove(0, 8 + length);
            if (opcode == Opcode::Handshake && acceptHandshake)
                send(DiscordIpc::frame(Opcode::Frame, {{"cmd", "DISPATCH"}, {"evt", "READY"}}));
        }
    }
    QLocalServer server;
    QPointer<QLocalSocket> client;
    QByteArray buffer;
};

namespace {
const QString clientId = "123456789012345678";

Timeline playing(const QString &title = "Song", int position = 0, int duration = 200) {
    Timeline t;
    t.state = Transport::Playing;
    t.position = position;
    t.current = {title, title, "Artist", "https://server/private", "track", duration};
    t.current.album.title = "Album";
    t.current.publicArt = "https://covers.example.org/a.jpg";
    t.current.publicLink = "https://open.spotify.com/track/abc";
    return t;
}

DiscordPresence::Options options(const QString &root) {
    DiscordPresence::Options result;
    result.clientId = clientId;
    result.roots = {root};
    result.timing = {10, 50, 500};
    result.coalesceMs = 20;
    result.windowMs = 200;
    result.updatesPerWindow = 100;
    return result;
}

// A source, its playback and an enabled presence connected to a fake client.
struct Session {
    QTemporaryDir directory;
    FakeDiscord discord;
    FakeProvider source;
    Playback playback{source};
    std::unique_ptr<DiscordPresence> presence;

    explicit Session(int updatesPerWindow = 100, int windowMs = 200) {
        QSettings().clear();
        auto config = options(directory.path());
        config.updatesPerWindow = updatesPerWindow;
        config.windowMs = windowMs;
        discord.listen(directory.path());
        presence = std::make_unique<DiscordPresence>(playback, config);
        source.session.restore();
        presence->set("enabled", true);
        presence->start();
    }
    bool connected() {
        return QTest::qWaitFor([this] { return presence->status() == "connected"; });
    }
    void show(const Timeline &t) { emit source.timeline(t); }
};
} // namespace

class DiscordTest : public QObject {
    Q_OBJECT
  private slots:
    void initTestCase() {
        QCoreApplication::setOrganizationName("SillageTests");
        QCoreApplication::setApplicationName("discord_test");
    }
    void cleanupTestCase() { QSettings().clear(); }

    void templates_data() {
        QTest::addColumn<QString>("pattern");
        QTest::addColumn<QString>("title");
        QTest::addColumn<QString>("artist");
        QTest::addColumn<QString>("album");
        QTest::addColumn<QString>("result");
        const auto row = [](const char *name, const char *pattern, const char *title,
                            const char *artist, const char *album, const char *result) {
            QTest::newRow(name) << QString::fromUtf8(pattern) << QString::fromUtf8(title)
                                << QString::fromUtf8(artist) << QString::fromUtf8(album)
                                << QString::fromUtf8(result);
        };
        row("all", "{artist} - {title}", "T", "A", "B", "A - T");
        row("missing-second", "{artist} - {title}", "", "A", "", "A");
        row("missing-first", "{artist} - {title}", "T", "", "", "T");
        row("missing-middle", "{title} · {artist} · {album}", "T", "", "B", "T · B");
        row("prefix", "by {artist}", "", "A", "", "by A");
        row("prefix-empty", "by {artist}", "T", "", "B", "");
        row("brackets", "{title} ({album})", "T", "", "B", "T (B)");
        row("brackets-empty", "{title} ({album})", "T", "", "", "T");
        row("brackets-alone", "{title} ({album})", "", "", "B", "B");
        row("square", "[{title}] {artist}", "T", "", "", "[T]");
        row("opening", "({album}) {title}", "", "", "B", "(B)");
        row("unopened", "({album}) {title}", "T", "", "", "T");
        row("split-pair", "{title} ({artist} - {album})", "T", "", "B", "T - B");
        row("smiley", "{title} :)", "T", "", "", "T :)");
        row("literal", "Music", "", "", "", "Music");
        row("repeated", "{title}{title}", "T", "", "", "TT");
        row("whitespace", "{title}", " two\nlines ", "", "", "two lines");
        row("no-recursion", "{title}", "{artist}", "secret", "", "{artist}");
    }
    void templates() {
        QFETCH(QString, pattern);
        QFETCH(QString, title);
        QFETCH(QString, artist);
        QFETCH(QString, album);
        QTEST(Presence::expand(pattern, title, artist, album), "result");
    }
    void templateValidation() {
        QVERIFY(Presence::validTemplate(""));
        QVERIFY(Presence::validTemplate("{title} by {artist} on {album}"));
        for (auto bad : {"{year}", "{title", "title}", "{{title}}", "${x}", "{}"})
            QVERIFY2(!Presence::validTemplate(bad), bad);
        QVERIFY(!Presence::validTemplate(QString(129, 'a')));
    }
    void publicAddresses_data() {
        QTest::addColumn<QString>("address");
        QTest::addColumn<bool>("accepted");
        const auto row = [](const char *address, bool accepted) {
            QTest::newRow(address) << QString(address) << accepted;
        };
        row("https://i.scdn.co/image/abc", true);
        row("https://covers.example.org:443/a.jpg", true);
        row("http://i.scdn.co/image/abc", false);
        row("file:///home/user/cover.jpg", false);
        row("/home/user/cover.jpg", false);
        row("data:image/png;base64,AA==", false);
        row("https://user:secret@example.org/a.jpg", false);
        row("https://example.org/a.jpg?token=secret", false);
        row("https://example.org/a.jpg#secret", false);
        row("https://example.org:8095/a.jpg", false);
        row("https://music.example.org/imageproxy/abc", false);
        row("https://localhost/a.jpg", false);
        row("https://nas/a.jpg", false);
        row("https://nas.local/a.jpg", false);
        row("https://nas.lan./a.jpg", false);
        row("https://music.home.arpa/a.jpg", false);
        row("https://server.internal/a.jpg", false);
        row("https://nas.tailnet-name.ts.net/a.jpg", false);
        row("https://192.168.1.10/a.jpg", false);
        row("https://127.1/a.jpg", false);
        row("https://8.8.8.8/a.jpg", false);
        row("https://[fd00::1]/a.jpg", false);
    }
    void publicAddresses() {
        QFETCH(QString, address);
        QFETCH(bool, accepted);
        QCOMPARE(!Presence::publicUrl(address, Presence::imageLimit).isEmpty(), accepted);
    }
    void content() {
        Presence::Settings settings;
        auto a = Presence::activity(playing("Song", 30), 30, settings, 100000);
        QCOMPARE(a["type"].toInt(), 2);
        QCOMPARE(a["details"].toString(), "Song");
        QCOMPARE(a["state"].toString(), "Artist");
        QCOMPARE(a["assets"].toObject()["large_image"].toString(),
                 "https://covers.example.org/a.jpg");
        QCOMPARE(a["assets"].toObject()["large_text"].toString(), "Album");
        QCOMPARE(a["timestamps"].toObject()["start"].toInteger(), 70000);
        QCOMPARE(a["timestamps"].toObject()["end"].toInteger(), 270000);
        QVERIFY(!a.contains("buttons"));
        QVERIFY(!QJsonDocument(a).toJson().contains("server/private"));

        settings.link = true;
        a = Presence::activity(playing(), 0, settings, 0);
        QCOMPARE(a["buttons"].toArray()[0].toObject()["url"].toString(),
                 "https://open.spotify.com/track/abc");

        // Hidden fields must not survive in captions, templates or links.
        settings.album = false;
        settings.details = "{album} {title}";
        a = Presence::activity(playing(), 0, settings, 0);
        QCOMPARE(a["details"].toString(), "Song");
        QVERIFY(!a["assets"].toObject().contains("large_text"));
        QVERIFY(!a.contains("buttons"));
        settings.title = settings.artist = false;
        a = Presence::activity(playing(), 0, settings, 0);
        QVERIFY(!a.contains("details") && !a.contains("state"));
        const auto bytes = QJsonDocument(a).toJson();
        QVERIFY(!bytes.contains("Song") && !bytes.contains("Artist") && !bytes.contains("\"Album"));

        settings = {};
        settings.progress = false;
        QVERIFY(!Presence::activity(playing(), 0, settings, 0).contains("timestamps"));
        settings.artwork = "icon";
        QCOMPARE(Presence::activity(playing(), 0, settings, 0)["assets"]
                     .toObject()["large_image"]
                     .toString(),
                 Presence::iconAsset);
        settings.artwork = "none";
        QVERIFY(!Presence::activity(playing(), 0, settings, 0).contains("assets"));
    }
    void missingAndLongMetadata() {
        Presence::Settings settings;
        auto t = playing("x", 5, 0);
        t.current.artist.clear();
        t.current.album.title.clear();
        t.current.publicArt = "https://example.org/" + QString(300, 'a');
        auto a = Presence::activity(t, 5, settings, 10000);
        QCOMPARE(a["details"].toString().size(), 2);
        QVERIFY(!a.contains("state"));
        QCOMPARE(a["assets"].toObject()["large_image"].toString(), Presence::iconAsset);
        QCOMPARE(a["timestamps"].toObject()["start"].toInteger(), 5000);
        QVERIFY(!a["timestamps"].toObject().contains("end"));

        // 126 characters followed by surrogate pairs must not be cut in half.
        t.current.title = QString(126, 'a') + QString::fromUtf8("🎵🎵");
        const auto details = Presence::activity(t, 0, settings, 0)["details"].toString();
        QCOMPARE(details, QString(126, 'a') + QChar(0x2026));
        t.current.title = QString::fromUtf8("Éléphant 象 🎵");
        QCOMPARE(Presence::activity(t, 0, settings, 0)["details"].toString(), t.current.title);
    }
    void stoppedAndPaused() {
        Presence::Settings settings;
        auto t = playing();
        t.state = Transport::Stopped;
        QVERIFY(Presence::activity(t, 0, settings, 0).isEmpty());
        QVERIFY(Presence::activity({}, 0, settings, 0).isEmpty());
        t.state = Transport::Paused;
        QVERIFY(Presence::activity(t, 0, settings, 0).isEmpty());
        settings.showPaused = true;
        const auto a = Presence::activity(t, 0, settings, 0);
        QCOMPARE(a["state"].toString(), QString::fromUtf8("Paused · Artist"));
        QVERIFY(!a.contains("timestamps"));
    }
    void discovery() {
        QTemporaryDir directory;
        FakeDiscord native, flatpak, vesktop;
        QVERIFY(DiscordIpc::endpoints({directory.path()}).isEmpty());
        QVERIFY(flatpak.listen(directory.filePath("app/com.discordapp.Discord")));
        QVERIFY(vesktop.listen(directory.filePath(".flatpak/dev.vencord.Vesktop/xdg-run")));
        QVERIFY(native.listen(directory.path(), "discord-ipc-3"));
        const auto found = DiscordIpc::endpoints({directory.path()});
        QCOMPARE(found.size(), 3);
        QVERIFY(found[0].endsWith("/discord-ipc-3"));
        QVERIFY(found[1].contains("com.discordapp.Discord"));
        QVERIFY(DiscordIpc::endpoints({}).isEmpty());
    }
    void framing() {
        QTemporaryDir directory;
        FakeDiscord discord;
        discord.acceptHandshake = false;
        QVERIFY(discord.listen(directory.path()));
        DiscordIpc ipc({directory.path()}, {10, 50, 5000});
        QSignalSpy refused(&ipc, &DiscordIpc::refused);
        ipc.open(clientId);
        QTRY_COMPARE(discord.connections(), 1);
        QCOMPARE(discord.frames[0].payload["v"].toInt(), 1);
        QCOMPARE(discord.frames[0].payload["client_id"].toString(), clientId);

        const auto ready = DiscordIpc::frame(Opcode::Frame, {{"evt", "READY"}});
        for (const char byte : ready.chopped(1)) {
            discord.send(QByteArray(1, byte));
            QCoreApplication::processEvents();
        }
        QTest::qWait(20);
        QCOMPARE(ipc.state(), State::Connecting);
        // The last byte arrives together with two further frames.
        discord.send(ready.right(1) + DiscordIpc::frame(Opcode::Ping, {{"seq", 7}}) +
                     DiscordIpc::frame(Opcode::Frame, {{"evt", "ERROR"},
                                                       {"data", QJsonObject{{"message", "bad"}}}}));
        QTRY_COMPARE(ipc.state(), State::Ready);
        QTRY_COMPARE(discord.frames.last().opcode, Opcode::Pong);
        QCOMPARE(discord.frames.last().payload["seq"].toInt(), 7);
        QCOMPARE(refused.size(), 1);
        QCOMPARE(refused[0][0].toString(), "bad");

        // An oversized frame drops the connection instead of being buffered.
        discord.send(QByteArray::fromHex("01000000ffffff7f"));
        QTRY_COMPARE(discord.connections(), 2);
    }
    void unknownApplication() {
        QTemporaryDir directory;
        FakeDiscord discord;
        discord.acceptHandshake = false;
        QVERIFY(discord.listen(directory.path()));
        DiscordIpc ipc({directory.path()}, {10, 20, 5000});
        QSignalSpy refused(&ipc, &DiscordIpc::refused);
        ipc.open(clientId);
        QTRY_COMPARE(discord.connections(), 1);
        discord.send(
            DiscordIpc::frame(Opcode::Close, {{"code", 4000}, {"message", "Invalid Client ID"}}));
        QTRY_COMPARE(ipc.state(), State::Rejected);
        QTest::qWait(100);
        QCOMPARE(discord.connections(), 1);
        QCOMPARE(refused.size(), 1);
    }
    void silentHandshake() {
        QTemporaryDir directory;
        FakeDiscord discord;
        discord.acceptHandshake = false;
        QVERIFY(discord.listen(directory.path()));
        DiscordIpc ipc({directory.path()}, {10, 20, 30});
        ipc.open(clientId);
        QTRY_VERIFY(discord.connections() >= 2);
        QVERIFY(ipc.state() != State::Ready);
    }
    void lateStartAndRestart() {
        QSettings().clear();
        QTemporaryDir directory;
        FakeProvider source;
        Playback playback(source);
        DiscordPresence presence(playback, options(directory.path()));
        source.session.restore();
        emit source.timeline(playing());
        presence.start();
        presence.set("enabled", true);
        QTRY_COMPARE(presence.status(), "unavailable");

        FakeDiscord discord;
        QVERIFY(discord.listen(directory.path()));
        QTRY_COMPARE(presence.status(), "connected");
        QTRY_COMPARE(discord.last()["details"].toString(), "Song");

        discord.stop();
        QTRY_COMPARE(presence.status(), "unavailable");
        discord.frames.clear();
        QVERIFY(discord.listen(directory.path()));
        QTRY_COMPARE(discord.last()["details"].toString(), "Song");
    }
    void disabledStaysSilent() {
        QSettings().clear();
        QTemporaryDir directory;
        FakeDiscord discord;
        QVERIFY(discord.listen(directory.path()));
        FakeProvider source;
        Playback playback(source);
        DiscordPresence presence(playback, options(directory.path()));
        source.session.restore();
        presence.start();
        emit source.timeline(playing());
        QTest::qWait(80);
        QCOMPARE(presence.status(), "disabled");
        QVERIFY(discord.frames.isEmpty());
    }
    void needsStartAndIdentifier() {
        QSettings().clear();
        QTemporaryDir directory;
        FakeDiscord discord;
        QVERIFY(discord.listen(directory.path()));
        FakeProvider source;
        Playback playback(source);
        {
            DiscordPresence demo(playback, options(directory.path()));
            demo.set("enabled", true);
            QCOMPARE(demo.status(), "inactive");
        }
        auto config = options(directory.path());
        config.clientId.clear();
        DiscordPresence unconfigured(playback, config);
        unconfigured.start();
        QCOMPARE(unconfigured.status(), "unconfigured");
        QTest::qWait(50);
        QVERIFY(discord.frames.isEmpty());
    }
    void followsPlayback() {
        Session s;
        QVERIFY(s.connected());
        QTest::qWait(60);
        QVERIFY(s.discord.activities().isEmpty());

        s.show(playing("First", 10));
        QTRY_COMPARE(s.discord.activities().size(), 1);
        const auto start = s.discord.last()["timestamps"].toObject()["start"].toInteger();

        // Position updates that agree with the clock send nothing.
        emit s.source.elapsed(10);
        emit s.source.elapsed(11);
        QTest::qWait(80);
        QCOMPARE(s.discord.activities().size(), 1);

        emit s.source.elapsed(90);
        QTRY_COMPARE(s.discord.activities().size(), 2);
        QVERIFY(start - s.discord.last()["timestamps"].toObject()["start"].toInteger() > 70000);

        s.show(playing("Second"));
        QTRY_COMPARE(s.discord.last()["details"].toString(), "Second");

        auto paused = playing("Second", 20);
        paused.state = Transport::Paused;
        s.show(paused);
        QTRY_COMPARE(s.discord.activities().size(), 4);
        QVERIFY(s.discord.last().isEmpty());
        s.show(playing("Second", 20));
        QTRY_COMPARE(s.discord.last()["details"].toString(), "Second");

        // Selecting another output empties the timeline before the new one arrives.
        s.show({});
        QTRY_VERIFY(s.discord.last().isEmpty());
        s.show(playing("Elsewhere"));
        QTRY_COMPARE(s.discord.last()["details"].toString(), "Elsewhere");

        s.source.session.connection = Connection::Offline;
        emit s.source.session.changed();
        QTRY_VERIFY(s.discord.last().isEmpty());
    }
    void appliesSettingsAtOnce() {
        Session s;
        QVERIFY(s.connected());
        s.show(playing());
        QTRY_COMPARE(s.discord.activities().size(), 1);
        QVERIFY(s.presence->set("artist", false));
        QTRY_VERIFY(!s.discord.last().contains("state"));
        QVERIFY(s.presence->set("state", "{album}"));
        QTRY_COMPARE(s.discord.last()["state"].toString(), "Album");
        QVERIFY(s.presence->set("artwork", "icon"));
        QTRY_COMPARE(s.discord.last()["assets"].toObject()["large_image"].toString(),
                     Presence::iconAsset);
        s.discord.frames.clear();
        QVERIFY(s.presence->set("enabled", false));
        QTRY_COMPARE(s.discord.activities().size(), 1);
        QVERIFY(s.discord.last().isEmpty());
        s.show(playing("Secret"));
        QTest::qWait(60);
        QCOMPARE(s.discord.activities().size(), 1);
    }
    void respectsTheRateLimit() {
        Session s(3, 600);
        QVERIFY(s.connected());
        QElapsedTimer elapsed;
        elapsed.start();
        for (int i = 0; i < 2; ++i) {
            s.show(playing(QString("Track %1").arg(i)));
            QTRY_COMPARE(s.discord.activities().size(), i + 1);
        }
        // Automatic updates leave one slot free, and only the latest one waits for it.
        for (int i = 2; i < 6; ++i)
            s.show(playing(QString("Track %1").arg(i)));
        QTest::qWait(150);
        QCOMPARE(s.discord.activities().size(), 2);
        QTRY_COMPARE(s.discord.activities().size(), 3);
        QVERIFY(elapsed.elapsed() >= 600);
        QCOMPARE(s.discord.last()["details"].toString(), "Track 5");
    }
    void hidingBeyondTheLimitDropsThePresence() {
        Session s(2, 500);
        QVERIFY(s.connected());
        s.show(playing("One"));
        QTRY_COMPARE(s.discord.activities().size(), 1);
        QVERIFY(s.presence->set("album", false));
        QTRY_COMPARE(s.discord.activities().size(), 2);
        // No slot is left: the connection closes so that the old text disappears.
        QVERIFY(s.presence->set("artist", false));
        QTRY_COMPARE(s.discord.connections(), 2);
        QCOMPARE(s.discord.activities().size(), 2);
        // The reduced activity follows once the window has room again.
        QTRY_COMPARE(s.discord.activities().size(), 3);
        QVERIFY(!s.discord.last().contains("state"));
    }
    void enablingBeyondTheLimitKeepsThePresence() {
        Session s(2, 500);
        QVERIFY(s.connected());
        s.presence->set("album", false);
        s.show(playing("One"));
        QTRY_COMPARE(s.discord.activities().size(), 1);
        s.presence->set("artwork", "icon");
        QTRY_COMPARE(s.discord.activities().size(), 2);
        // Showing more can wait for a slot, so nothing is taken down meanwhile.
        s.presence->set("album", true);
        QTest::qWait(100);
        QCOMPARE(s.discord.connections(), 1);
        QTRY_COMPARE(s.discord.activities().size(), 3);
        QCOMPARE(s.discord.last()["assets"].toObject()["large_text"].toString(), "Album");
    }
    void clearsOnExit() {
        Session s;
        QVERIFY(s.connected());
        s.show(playing());
        QTRY_COMPARE(s.discord.activities().size(), 1);
        s.presence.reset();
        QTRY_COMPARE(s.discord.activities().size(), 2);
        QVERIFY(s.discord.last().isEmpty());
        for (const auto &frame : s.discord.frames)
            if (frame.payload["cmd"] == "SET_ACTIVITY")
                QCOMPARE(frame.payload["args"]["pid"].toInteger(),
                         QCoreApplication::applicationPid());
    }
    void persistsValidSettings() {
        QSettings().clear();
        FakeProvider source;
        Playback playback(source);
        {
            DiscordPresence presence(playback, options("unused"));
            QVERIFY(!presence.settings()["enabled"].toBool());
            QVERIFY(presence.set("enabled", true));
            QVERIFY(presence.set("album", false));
            QVERIFY(presence.set("details", "{artist}"));
            QVERIFY(!presence.set("details", "{secret}"));
            QVERIFY(!presence.set("artwork", "https://example.org"));
            QVERIFY(!presence.set("paused", "keep"));
            QVERIFY(!presence.set("title", "maybe"));
            QVERIFY(!presence.set("clientId", "1"));
        }
        QSettings().setValue("discord/state", "{broken");
        DiscordPresence restored(playback, options("unused"));
        QVERIFY(restored.settings()["enabled"].toBool());
        QVERIFY(!restored.settings()["album"].toBool());
        QCOMPARE(restored.settings()["details"].toString(), "{artist}");
        QCOMPARE(restored.settings()["state"].toString(), "{artist}");
        restored.reset();
        QVERIFY(restored.settings()["enabled"].toBool());
        QVERIFY(restored.settings()["album"].toBool());
        QCOMPARE(restored.settings()["details"].toString(), "{title}");
    }
    void previewsTheProposedContent() {
        QSettings().clear();
        FakeProvider source;
        Playback playback(source);
        DiscordPresence presence(playback, options("unused"));
        source.session.restore();
        auto preview = presence.preview();
        QVERIFY(preview["sample"].toBool());
        QCOMPARE(preview["image"].toString(), "track");
        QVERIFY(preview["progress"].toBool());

        auto paused = playing();
        paused.state = Transport::Paused;
        emit source.timeline(paused);
        QVERIFY(presence.preview()["hidden"].toBool());
        presence.set("paused", "show");
        preview = presence.preview();
        QVERIFY(!preview["sample"].toBool() && !preview["hidden"].toBool());
        QCOMPARE(preview["details"].toString(), "Song");
        QVERIFY(!preview["progress"].toBool());
    }
    void applicationIdentifier() {
        const auto previous = qgetenv("SILLAGE_DISCORD_APPLICATION_ID");
        qputenv("SILLAGE_DISCORD_APPLICATION_ID", clientId.toUtf8());
        QCOMPARE(DiscordPresence::defaultClientId(), clientId);
        qputenv("SILLAGE_DISCORD_APPLICATION_ID", "not-an-id");
        QVERIFY(DiscordPresence::defaultClientId().isEmpty());
        qunsetenv("SILLAGE_DISCORD_APPLICATION_ID");
        QVERIFY(!DiscordPresence::defaultClientId().isEmpty());
        if (!previous.isNull())
            qputenv("SILLAGE_DISCORD_APPLICATION_ID", previous);
    }
};
QTEST_GUILESS_MAIN(DiscordTest)
#include "discord.moc"
