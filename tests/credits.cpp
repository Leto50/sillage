#include "creditsengine.h"
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSettings>
#include <QStandardPaths>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTest>
#include <QUrlQuery>

// Documents below are invented and follow the shape of MusicBrainz web service answers.
namespace {
const QString idA = "00000000-0000-4000-8000-00000000000a";
const QString idB = "00000000-0000-4000-8000-00000000000b";
const QString idC = "00000000-0000-4000-8000-00000000000c";
const QString artist1 = "11111111-0000-4000-8000-000000000001";
const QString artist2 = "11111111-0000-4000-8000-000000000002";

QJsonObject relation(const QString &type, const QString &id, const QString &name,
                     const QJsonArray &attributes = {}) {
    return {{"type", type},
            {"attributes", attributes},
            {"artist", QJsonObject{{"id", id}, {"name", name}}}};
}
QJsonObject recording(const QString &id, const QString &title, const QString &artist, int length,
                      const QString &comment = {}, const QString &album = {}) {
    return {{"id", id},
            {"title", title},
            {"length", length},
            {"disambiguation", comment},
            {"artist-credit", QJsonArray{QJsonObject{{"name", artist}}}},
            {"releases", QJsonArray{QJsonObject{{"title", album}}}}};
}
QByteArray bytes(const QJsonObject &document) {
    return QJsonDocument(document).toJson();
}
QByteArray credited(const QString &id) {
    const QJsonObject work{{"relations", QJsonArray{relation("composer", artist2, "Writer"),
                                                    relation("translator", artist1, "Nobody")}}};
    return bytes({{"id", id},
                  {"relations",
                   QJsonArray{relation("mix", artist2, "Writer"),
                              relation("producer", artist2, "Writer", {"executive"}),
                              relation("vocal", artist1, "Singer", {"lead vocals"}),
                              relation("instrument", artist1, "Singer", {"guitar", "additional"}),
                              relation("phonographic copyright", artist1, "Label"),
                              QJsonObject{{"type", "performance"}, {"work", work}}}}});
}
QVariantMap entry(const QString &key, const QStringList &isrcs = {}, const QString &id = {}) {
    return {{"key", key},
            {"title", "Song (feat. Guest)"},
            {"artists", QVariantList{QVariantMap{{"title", "Singer"}}}},
            {"album", QVariantMap{{"title", "Record"}}},
            {"duration", 200},
            {"isrcs", isrcs},
            {"recordingId", id}};
}

// Answers scripted documents by path, and records what was asked and when.
class FakeMusicBrainz : public QTcpServer {
  public:
    QStringList paths, agents;
    QList<QUrlQuery> queries;
    QList<qint64> times;
    QHash<QString, QByteArray> documents;
    int busy = 0;
    bool silent = false;
    QElapsedTimer clock;
    FakeMusicBrainz() {
        clock.start();
        listen(QHostAddress::LocalHost);
        connect(this, &QTcpServer::newConnection, this, [this] {
            const auto socket = nextPendingConnection();
            connect(socket, &QTcpSocket::readyRead, this, [this, socket] {
                const auto request = socket->peek(65536);
                if (!request.contains("\r\n\r\n"))
                    return;
                socket->readAll();
                const QUrl url(QString::fromLatin1(request.split(' ').value(1)));
                paths << url.path();
                queries << QUrlQuery(url);
                times << clock.elapsed();
                for (const auto &line : request.split('\n'))
                    if (line.toLower().startsWith("user-agent:"))
                        agents << QString::fromLatin1(line.mid(11)).trimmed();
                if (silent)
                    return;
                QByteArray status = "200 OK", body = documents.value(url.path());
                if (busy > 0) {
                    --busy;
                    status = "503 Service Unavailable";
                    body = "{}";
                } else if (body.isEmpty()) {
                    status = "404 Not Found";
                    body = "{}";
                }
                socket->write("HTTP/1.1 " + status +
                              "\r\nContent-Type: application/json\r\nContent-Length: " +
                              QByteArray::number(body.size()) + "\r\n\r\n" + body);
            });
        });
    }
    QUrl url() const { return QUrl(QString("http://127.0.0.1:%1/ws/2").arg(serverPort())); }
};
using Status = CreditsEngine::Status;
} // namespace

class CreditsTest : public QObject {
    Q_OBJECT
  private slots:
    void initTestCase() {
        QStandardPaths::setTestModeEnabled(true);
        QCoreApplication::setOrganizationName("SillageTests");
        QCoreApplication::setApplicationName("credits_test");
    }
    void init() { QSettings().clear(); }
    void cleanupTestCase() { QSettings().clear(); }

    void parsesRoles() {
        const auto credits = MusicBrainz::credits(credited(idA));
        QCOMPARE(credits.recordingId, idA);
        using Group = SongCredits::Group;
        const QList<SongCredits::Person> expected{
            {artist1, "Singer", Group::Performing, {"Lead vocals", "Additional guitar"}},
            {artist2, "Writer", Group::Writing, {"Composer"}},
            {artist2, "Writer", Group::Production, {"Mixing engineer", "Executive producer"}}};
        QCOMPARE(credits.people, expected);
        for (const QByteArray document : {"", "[]", "{}", "{\"id\":\"x\",\"relations\":3}"})
            QVERIFY(MusicBrainz::credits(document).empty());
    }

    void acceptsOnlySureMatches() {
        SongIdentity song;
        song.title = "Song (feat. Guest)";
        song.artists = {"Singer"};
        song.album = "Record";
        song.duration = 200;
        const auto ids = [&](const QJsonObject &row, bool identified = false) {
            return MusicBrainz::candidates(bytes({{"recordings", QJsonArray{row}}}), song,
                                           identified);
        };
        QCOMPARE(ids(recording(idA, "SONG", "singer", 201500)), QStringList{idA});
        QVERIFY(ids(recording(idA, "Song", "Singer", 203500)).isEmpty());
        QVERIFY(ids(recording(idA, "Song", "Singer", 0)).isEmpty());
        QVERIFY(ids(recording(idA, "Song", "Someone", 200000)).isEmpty());
        QVERIFY(ids(recording(idA, "Song (remix)", "Singer", 200000)).isEmpty());
        for (const auto comment : {"live", "explicit, live", "clean remix", "lyric video"})
            QVERIFY2(ids(recording(idA, "Song", "Singer", 200000, comment)).isEmpty(), comment);
        for (const auto comment : {"explicit", "Clean", "Dolby Atmos mix, explicit"})
            QCOMPARE(ids(recording(idA, "Song", "Singer", 200000, comment)), QStringList{idA});
        QVERIFY(ids(recording("../escape", "Song", "Singer", 200000), true).isEmpty());
        // An ISRC already names the recording, whatever its spelling.
        QCOMPARE(ids(recording(idA, "歌", "歌手", 0, "live"), true), QStringList{idA});

        // The displayed album wins over a closer duration.
        QCOMPARE(MusicBrainz::candidates(
                     bytes({{"recordings",
                             QJsonArray{recording(idA, "Song", "Singer", 200000, "", "Other"),
                                        recording(idB, "Song", "Singer", 201000, "", "Record")}}}),
                     song, false),
                 (QStringList{idB, idA}));

        QCOMPARE(MusicBrainz::isrc(" jp-abc-24-02980"), "JPABC2402980");
        QVERIFY(MusicBrainz::isrc("../../x").isEmpty());
        song.title = "A \"b\" \\";
        QVERIFY(MusicBrainz::searchQuery(song).startsWith("recording:\"A \\\"b\\\" \\\\\" AND"));
        song.version = "Live in Paris";
        QVERIFY(MusicBrainz::searchQuery(song).isEmpty());
        song.version = "Singer's Version";
        QVERIFY(MusicBrainz::searchQuery(song).isEmpty());
        for (const auto version : {"2011 Remaster", "Explicit", "Album Version", ""}) {
            song.version = version;
            QVERIFY2(!MusicBrainz::searchQuery(song).isEmpty(), version);
        }
        song.duration = 0;
        QVERIFY(MusicBrainz::searchQuery(song).isEmpty());
    }

    void identifiesThenCaches() {
        FakeMusicBrainz server;
        server.documents["/ws/2/isrc/JPABC2402980"] =
            bytes({{"recordings", QJsonArray{recording(idA, "Song", "Singer", 200000, "", "Record"),
                                             recording(idB, "Song", "Singer", 200000)}}});
        // The best recording has no credits: the next one is read.
        server.documents["/ws/2/recording/" + idA] = bytes({{"id", idA}});
        server.documents["/ws/2/recording/" + idB] = credited(idB);
        CreditsEngine engine;
        engine.inspect(entry("one", {"JPABC2402980"}));
        QCOMPARE(engine.status(), Status::Idle);
        QTest::qWait(30);
        QVERIFY2(server.paths.isEmpty(), "No request before start()");
        engine.start(server.url(), 60);
        QCOMPARE(engine.status(), Status::Loading);
        QTRY_COMPARE(engine.status(), Status::Ready);
        QCOMPARE(server.paths, (QStringList{"/ws/2/isrc/JPABC2402980", "/ws/2/recording/" + idA,
                                            "/ws/2/recording/" + idB}));
        QCOMPARE(server.queries.last().queryItemValue("inc"),
                 "artist-rels+work-rels+work-level-rels");
        QVERIFY(server.agents.first().startsWith("Sillage/"));
        QVERIFY(server.agents.first().contains("( https://"));
        for (int i = 1; i < server.times.size(); ++i)
            QVERIFY2(server.times[i] - server.times[i - 1] >= 50, "Requests are spaced");
        QCOMPARE(engine.people().size(), 3);
        QCOMPARE(engine.people().first().toMap()["group"].toString(), "performing");
        QCOMPARE(engine.link(), "https://musicbrainz.org/recording/" + idB);

        engine.inspect({});
        QCOMPARE(engine.status(), Status::Idle);
        QVERIFY(engine.people().isEmpty());
        engine.inspect(entry("one", {"JPABC2402980"}));
        QCOMPARE(engine.status(), Status::Ready);
        QCOMPARE(server.paths.size(), 3);
    }

    void searchesAsLastResort() {
        FakeMusicBrainz server;
        server.documents["/ws/2/recording"] =
            bytes({{"recordings", QJsonArray{recording(idC, "Song", "Singer", 200000)}}});
        server.documents["/ws/2/recording/" + idC] = credited(idC);
        CreditsEngine engine;
        engine.start(server.url(), 10);
        // Both identifiers are unknown there.
        engine.inspect(entry("one", {"JPABC2402980"}, idA));
        QTRY_COMPARE(engine.status(), Status::Ready);
        QCOMPARE(server.paths.size(), 4);
        QCOMPARE(server.queries[2].queryItemValue("query", QUrl::FullyDecoded),
                 "recording:\"Song (feat. Guest)\" AND artistname:\"Singer\" AND "
                 "dur:[197000 TO 203000]");
        // A song that MusicBrainz knows without credits keeps its page, to complete it there.
        server.documents["/ws/2/recording/" + idC] = bytes({{"id", idC}});
        engine.inspect(entry("bare"));
        QTRY_COMPARE(engine.status(), Status::Unavailable);
        QCOMPARE(engine.link(), "https://musicbrainz.org/recording/" + idC);
        // Nothing found is an answer, not an error.
        server.documents.clear();
        engine.inspect(entry("two"));
        QTRY_COMPARE(engine.status(), Status::Unavailable);
        QVERIFY(engine.link().isEmpty());
        // The cache tells both apart too.
        engine.inspect(entry("bare"));
        QCOMPARE(engine.link(), "https://musicbrainz.org/recording/" + idC);
    }

    void survivesBusyServerAndTrackChanges() {
        FakeMusicBrainz server;
        server.documents["/ws/2/recording/" + idA] = credited(idA);
        server.busy = 2;
        CreditsEngine engine;
        engine.start(server.url(), 10);
        engine.inspect(entry("one", {}, idA));
        QTRY_COMPARE(engine.status(), Status::Ready);
        QCOMPARE(server.paths.size(), 3);

        server.busy = 4;
        engine.inspect(entry("two", {}, idA));
        QTRY_COMPARE(engine.status(), Status::Failed);
        engine.retry();
        QTRY_COMPARE(engine.status(), Status::Ready);

        // Identifiers that arrive late replace an answer found without them.
        engine.inspect(entry("late"));
        QTRY_COMPARE(engine.status(), Status::Unavailable);
        engine.inspect(entry("late", {}, idA));
        QTRY_COMPARE(engine.status(), Status::Ready);

        // Leaving a song drops its pending answer.
        server.silent = true;
        const auto asked = server.paths.size();
        engine.inspect(entry("three", {}, idA));
        QTRY_COMPARE(server.paths.size(), asked + 1);
        engine.inspect({});
        QTest::qWait(50);
        QCOMPARE(engine.status(), Status::Idle);
    }

    void respectsThePreference() {
        FakeMusicBrainz server;
        server.documents["/ws/2/recording/" + idA] = credited(idA);
        {
            CreditsEngine engine;
            QVERIFY(engine.enabled());
            engine.setEnabled(false);
            engine.start(server.url(), 10);
            engine.inspect(entry("one", {}, idA));
            QTest::qWait(50);
            QCOMPARE(engine.status(), Status::Idle);
            QVERIFY(server.paths.isEmpty());
        }
        CreditsEngine engine;
        QVERIFY(!engine.enabled());
        engine.start(server.url(), 10);
        engine.inspect(entry("one", {}, idA));
        engine.setEnabled(true);
        QTRY_COMPARE(engine.status(), Status::Ready);
    }

    // Opt-in check of the public service with one released song.
    void liveMusicBrainz() {
        if (!qEnvironmentVariableIsSet("SILLAGE_TEST_MUSICBRAINZ"))
            QSKIP("Set SILLAGE_TEST_MUSICBRAINZ=1 to ask the public MusicBrainz service");
        for (const bool identified : {true, false}) {
            CreditsEngine engine;
            engine.start(QUrl("https://musicbrainz.org/ws/2"));
            engine.inspect({{"key", "live"},
                            {"title", "ルル"},
                            {"artist", "Ado"},
                            {"duration", 200},
                            {"isrcs", identified ? QStringList{"JPPO02402980"} : QStringList()}});
            QTRY_VERIFY_WITH_TIMEOUT(engine.status() != Status::Loading, 40000);
            for (const auto &person : engine.people())
                qInfo().noquote() << QJsonDocument::fromVariant(person).toJson(
                    QJsonDocument::Compact);
            QCOMPARE(engine.status(), Status::Ready);
        }
    }
};
QTEST_GUILESS_MAIN(CreditsTest)
#include "credits.moc"
