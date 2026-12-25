#include "fake_provider.h"
#include "musicassistant.h"
#include <QFile>
#include <QJsonDocument>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QSettings>
#include <QSignalSpy>
#include <QWebSocket>
#include <QWebSocketServer>

namespace {
// Plays the part of a server: playlists by ID, and background tasks that end when told to.
class PlaylistServer : public QObject {
  public:
    QWebSocketServer server{"playlists", QWebSocketServer::NonSecureMode};
    QPointer<QWebSocket> peer;
    QStringList scopes{"*"};
    QJsonObject item;
    QStringList uris;
    QList<std::pair<QString, QJsonObject>> calls;
    QSet<QString> refused;
    QString pendingTask;
    // Settle tasks at once, or leave them to finish().
    bool prompt = true;
    // The task reports success and adds nothing, as for a track that the playlist holds.
    bool adds = true;

    PlaylistServer() {
        item = {{"item_id", "9"},
                {"provider", "library"},
                {"uri", "library://playlist/9"},
                {"name", "Mix"},
                {"sort_name", "mix"},
                {"media_type", "playlist"},
                {"is_editable", true},
                {"is_dynamic", false},
                {"provider_mappings", QJsonArray{mapping("builtin", "Mix")}}};
        connect(&server, &QWebSocketServer::newConnection, this, [this] {
            peer = server.nextPendingConnection();
            connect(peer, &QWebSocket::textMessageReceived, this, &PlaylistServer::answer);
            send({{"schema_version", 65}, {"min_supported_schema_version", 28}});
        });
        if (!server.listen(QHostAddress::LocalHost))
            qFatal("no local port");
    }
    static QJsonObject mapping(const QString &provider, const QString &id) {
        return {{"provider_domain", provider}, {"provider_instance", provider}, {"item_id", id}};
    }
    QUrl url() const { return QUrl("http://127.0.0.1:" + QString::number(server.serverPort())); }
    void send(const QJsonObject &message) {
        peer->sendTextMessage(QJsonDocument(message).toJson(QJsonDocument::Compact));
    }
    void event(const QString &name, const QString &id, const QJsonValue &data) {
        send({{"event", name}, {"object_id", id}, {"data", data}});
    }
    void finish(const QString &status, const QString &error = {}) {
        event("tasks_updated", {},
              QJsonArray{
                  QJsonObject{{"id", "other"}, {"status", "failed"}},
                  QJsonObject{{"id", pendingTask}, {"status", status}, {"last_error", error}}});
    }
    int count(const QString &command) const {
        return int(std::ranges::count(calls, command, &std::pair<QString, QJsonObject>::first));
    }
    QJsonObject last(const QString &command) const {
        for (auto call = calls.crbegin(); call != calls.crend(); ++call)
            if (call->first == command)
                return call->second;
        return {};
    }
    QJsonArray rows() const {
        QJsonArray list;
        for (const auto &uri : uris)
            list.append(QJsonObject{{"uri", uri},
                                    {"name", uri.section('/', -1)},
                                    {"media_type", "track"},
                                    {"position", int(list.size()) + 1}});
        return list;
    }
    void answer(const QString &text) {
        const auto message = QJsonDocument::fromJson(text.toUtf8()).object();
        const auto command = message["command"].toString();
        const auto args = message["args"].toObject();
        calls.append({command, args});
        QJsonObject reply{{"message_id", message["message_id"]}};
        const auto task = [&] {
            pendingTask = "task" + QString::number(calls.size());
            return QJsonObject{{"id", pendingTask}, {"status", "running"}};
        };
        if (refused.contains(command)) {
            reply["error_code"] = 3;
            reply["details"] = "Refused by the server";
        } else if (command == "auth") {
            reply["result"] =
                QJsonObject{{"user", QJsonObject{{"role", "tester"}, {"user_id", "me"}}}};
        } else if (command == "auth/scopes") {
            reply["result"] = QJsonObject{{"tester", QJsonArray::fromStringList(scopes)}};
        } else if (command == "providers") {
            reply["result"] = QJsonArray{
                QJsonObject{{"instance_id", "builtin"},
                            {"supported_features", QJsonArray{"playlist_tracks_edit"}}},
                QJsonObject{{"instance_id", "stream"},
                            {"supported_features", QJsonArray{"playlist_tracks_edit"}}},
                QJsonObject{{"instance_id", "fixed"}, {"supported_features", QJsonArray{}}}};
        } else if (command == "music/playlists/library_items") {
            reply["result"] = args["offset"].toInt() ? QJsonArray{} : QJsonArray{item};
        } else if (command == "music/playlists/get" || command == "music/item_by_uri") {
            reply["result"] = item;
        } else if (command == "music/playlists/playlist_tracks") {
            reply["result"] = rows();
        } else if (command == "music/playlists/create_playlist") {
            auto made = item;
            made["item_id"] = "20";
            made["uri"] = "library://playlist/20";
            made["name"] = args["name"];
            reply["result"] = made;
        } else if (command == "music/playlists/update") {
            item = args["update"].toObject();
            reply["result"] = item;
        } else if (command == "music/playlists/add_playlist_tracks") {
            if (adds)
                for (const QJsonValue uri : args["uris"].toArray())
                    uris << uri.toString();
            reply["result"] = task();
        } else if (command == "music/playlists/remove_playlist_tracks") {
            // Like 2.10.16, it ignores the addresses and trusts the positions. All of them count
            // in the same list.
            const auto gone = args["positions_to_remove"].toArray();
            for (int at = int(uris.size()); at > 0; --at)
                if (gone.contains(at))
                    uris.removeAt(at - 1);
            reply["result"] = task();
        } else if (command == "tasks/get") {
            reply["result"] =
                QJsonObject{{"id", args["task_id"]}, {"status", prompt ? "success" : "running"}};
        } else {
            reply["result"] = QJsonArray{};
        }
        send(reply);
    }
};
// A signed-in adapter that has read its playlists.
struct Client {
    MusicAssistant ma;
    Playback playback{ma};
    PlaylistEditor editor{playback, ma};
    QSignalSpy notices{&editor, &PlaylistEditor::notice};
    QSignalSpy warnings{&playback, &Playback::warning};
    void connectTo(PlaylistServer &server) {
        ma.session.open(server.url(), "secret");
        QTRY_VERIFY(editor.canCreate());
        editor.list();
        QTRY_VERIFY(!editor.listing());
    }
    QString notice() { return notices.isEmpty() ? QString() : notices.last()[0].toString(); }
};
const QString mix = "library://playlist/9";
} // namespace

class PlaylistTest : public QObject {
    Q_OBJECT
  private slots:
    void initTestCase() {
        QCoreApplication::setOrganizationName("SillageTests");
        QQuickStyle::setStyle("Basic");
        qmlRegisterUncreatableType<Provider>("Sillage", 1, 0, "Source", "Énumérations");
        QSettings().setValue("localPlayback", false);
    }

    // The core, with a scripted source.
    void gating() {
        FakeProvider source;
        Playback playback(source);
        PlaylistEditor editor(playback, source);
        source.rights["p"] = {true, true, true};
        source.session.restore();
        // The source offers no playlist editing at all.
        QVERIFY(!editor.canCreate() && !editor.accepts("track"));
        QVERIFY(!editor.rights("p")["known"].toBool());
        editor.create("Name");
        editor.add("p", "P", {"t"});
        editor.erase("p", "P");
        QVERIFY(source.edits.isEmpty());

        source.hasPlaylists = true;
        Playback able(source);
        PlaylistEditor open(able, source);
        source.rights["fixed"] = {};
        QVERIFY(open.canCreate() && open.accepts("album") && !open.accepts("artist"));
        QVERIFY(open.rights("fixed")["known"].toBool());
        open.add("fixed", "Fixed", {"t"});
        open.rename("fixed", "New");
        open.erase("fixed", "Fixed");
        open.remove("fixed", {"1"}, {"t"});
        open.add("unknown", "Unknown", {"t"});
        open.create("   ");
        open.add("p", "P", {""});
        open.remove("p", {""}, {"t"});
        // All of the rows leave, or none of them.
        open.remove("p", {}, {});
        open.remove("p", {"1", ""}, {"t", "u"});
        open.remove("p", {"1", "2"}, {"t"});
        QVERIFY(source.edits.isEmpty());
        source.mayCreate = false;
        open.create("Name");
        QVERIFY(source.edits.isEmpty());
        open.rename("p", "  Two\nlines ");
        QCOMPARE(source.edits, QStringList{"rename p Two lines"});
    }
    void oneAtATime() {
        FakeProvider source;
        source.hasPlaylists = true;
        source.rights["p"] = source.rights["q"] = {true, true, true};
        Playback playback(source);
        PlaylistEditor editor(playback, source);
        QSignalSpy notices(&editor, &PlaylistEditor::notice);
        source.session.restore();
        editor.add("p", "P", {"a"});
        editor.add("q", "Q", {"b"});
        QCOMPARE(source.edits.size(), 1);
        // Rows of a playlist under edit are out of date. Those of another one are not.
        QVERIFY(!editor.canRemove("p", "1", "x"));
        QVERIFY(editor.canRemove("other", "1", "x") == false);
        const int first = source.edit;
        emit source.playlistEdited(first + 100, {}, 1);
        QVERIFY(notices.isEmpty());
        emit source.playlistEdited(first, {}, 1);
        QCOMPARE(notices.last()[0].toString(), "Added to “P”");
        QCOMPARE(source.edits.last(), "add q b");
        // A late repeat of the first answer does not end the second edit.
        emit source.playlistEdited(first, {}, 1);
        QVERIFY(editor.busy());
        QVERIFY(editor.canRemove("p", "1", "x"));
        emit source.playlistEdited(source.edit, {}, 0);
        QCOMPARE(notices.last()[0].toString(), "Already in “Q”");
        QVERIFY(!editor.busy());
    }
    // One notice tells what became of several songs.
    void severalSongs() {
        FakeProvider source;
        source.hasPlaylists = true;
        source.rights["p"] = {true, true, true};
        Playback playback(source);
        PlaylistEditor editor(playback, source);
        QSignalSpy notices(&editor, &PlaylistEditor::notice);
        source.session.restore();
        const auto told = [&] { return notices.last()[0].toString(); };
        editor.add("p", "100 %1", {"a", "b", "a"});
        QCOMPARE(source.edits.last(), "add p a b a");
        emit source.playlistEdited(source.edit, {}, 3);
        QCOMPARE(told(), "3 tracks added to “100 %1”");
        editor.add("p", "100 %1", {"a", "b", "c"});
        emit source.playlistEdited(source.edit, {}, 1);
        QCOMPARE(told(), "1 of 3 tracks added to “100 %1”");
        editor.add("p", "P", {"a", "b"});
        emit source.playlistEdited(source.edit, {}, 0);
        QCOMPARE(told(), "Already in “P”");
        // An album stands for its tracks.
        editor.add("p", "P", {"album"});
        emit source.playlistEdited(source.edit, {}, 12);
        QCOMPARE(told(), "Added to “P”");
        editor.remove("p", {"4", "2"}, {"d", "b"});
        QCOMPARE(source.edits.last(), "remove p 4 d 2 b");
        emit source.playlistEdited(source.edit, {}, 0);
        QCOMPARE(told(), "2 tracks removed from the playlist");
    }
    void creationWithTracks() {
        FakeProvider source;
        source.hasPlaylists = true;
        Playback playback(source);
        PlaylistEditor editor(playback, source);
        QSignalSpy notices(&editor, &PlaylistEditor::notice),
            made(&editor, &PlaylistEditor::created);
        source.session.restore();
        editor.create("New", {"a", "b"});
        emit source.playlistEdited(source.edit, {"n", "New", "", "", "playlist"}, 0);
        QCOMPARE(source.edits, (QStringList{"create New", "add n a b"}));
        emit source.playlistEditFailed(source.edit);
        QCOMPARE(notices.last()[0].toString(), "“New” was created, but nothing was added.");
        QVERIFY(made.isEmpty());
        editor.create("Empty");
        emit source.playlistEdited(source.edit, {"e", "Empty", "", "", "playlist"}, 0);
        QCOMPARE(made.size(), 1);
        QCOMPARE(made.first()[0].toMap()["key"].toString(), "e");
    }
    void disconnection() {
        FakeProvider source;
        source.hasPlaylists = true;
        source.defer = true;
        source.rights["p"] = {true, true, true};
        Playback playback(source);
        PlaylistEditor editor(playback, source);
        QSignalSpy notices(&editor, &PlaylistEditor::notice);
        QSignalSpy dismissed(&editor, &PlaylistEditor::dismissed);
        source.session.restore();
        editor.list();
        const int listing = source.lastTicket;
        editor.add("p", "P", {"a"});
        editor.add("p", "P", {"b"});
        const int interrupted = source.edit;
        source.session.connection = Connection::Offline;
        emit source.session.changed();
        QCOMPARE(dismissed.size(), 1);
        QCOMPARE(notices.size(), 1);
        QVERIFY(!editor.busy() && !editor.listing());
        // Nothing is sent again to a source that may be another one, and late answers are ignored.
        source.session.restore();
        emit source.playlistEdited(interrupted, {}, 1);
        emit source.results(listing, {{"p", "P", "", "", "playlist"}}, false);
        QCOMPARE(source.edits.size(), 1);
        QCOMPARE(notices.size(), 1);
        QCOMPARE(editor.choiceModel()->count(), 0);
    }
    void choices() {
        FakeProvider source;
        source.hasPlaylists = true;
        source.defer = true;
        source.rights["a"] = source.rights["c"] = {true, false, false};
        source.rights["b"] = {};
        Playback playback(source);
        PlaylistEditor editor(playback, source);
        source.session.restore();
        editor.list();
        const auto list = [](const QString &key) { return Media{key, key, "", "", "playlist"}; };
        emit source.results(source.lastTicket, {list("a"), list("b")}, true);
        QCOMPARE(source.lastOffset, 2);
        QVERIFY(editor.listing());
        QCOMPARE(editor.choiceModel()->count(), 0);
        emit source.results(source.lastTicket, {list("c"), list("unknown")}, false);
        QVERIFY(!editor.listing());
        QCOMPARE(editor.choiceModel()->count(), 2);
        editor.list();
        emit source.browseFailed(source.lastTicket);
        QVERIFY(editor.listingFailed());
        QCOMPARE(editor.choiceModel()->count(), 2);
    }

    // The adapter, with a scripted server.
    void rights_data() {
        QTest::addColumn<QStringList>("scopes");
        QTest::addColumn<QJsonObject>("changes");
        QTest::addColumn<QString>("expected");
        const QStringList all{"*"}, user{"library.read", "library.write"}, guest{"library.read"};
        const auto held = [](const QString &provider) {
            return QJsonArray{PlaylistServer::mapping(provider, "x")};
        };
        const auto access = [](const QString &owner, bool together) {
            return QJsonObject{
                {"access", QJsonObject{{"owner", owner}, {"collaborative", together}}}};
        };
        QTest::newRow("manager") << all << QJsonObject{} << "tracks rename erase";
        // 2.10 lets only a library manager update a playlist.
        QTest::newRow("user of 2.10") << user << QJsonObject{} << "tracks erase";
        QTest::newRow("guest") << guest << QJsonObject{} << "";
        QTest::newRow("read-only") << all << QJsonObject{{"is_editable", false}} << "";
        QTest::newRow("dynamic") << all << QJsonObject{{"is_dynamic", true}} << "";
        QTest::newRow("music service")
            << all << QJsonObject{{"provider_mappings", held("stream")}} << "tracks";
        QTest::newRow("service without edits")
            << all << QJsonObject{{"provider_mappings", held("fixed")}} << "";
        QTest::newRow("own") << user << access("me", false) << "tracks rename erase";
        QTest::newRow("of somebody else") << user << access("you", false) << "";
        QTest::newRow("collaborative") << user << access("you", true) << "tracks";
        QTest::newRow("of the home")
            << user << QJsonObject{{"access", QJsonValue::Null}} << "tracks rename erase";
        QTest::newRow("outside the library") << all << QJsonObject{{"provider", "stream"}} << "";
    }
    void rights() {
        QFETCH(QStringList, scopes);
        QFETCH(QJsonObject, changes);
        QFETCH(QString, expected);
        PlaylistServer server;
        server.scopes = scopes;
        for (auto change = changes.begin(); change != changes.end(); ++change)
            server.item[change.key()] = change.value();
        Client client;
        client.ma.session.open(server.url(), "secret");
        QTRY_VERIFY(client.ma.settings.connected());
        QTRY_VERIFY(server.count("auth/scopes") && server.count("providers"));
        client.editor.list();
        QTRY_VERIFY(client.editor.rights(mix)["known"].toBool());
        QStringList granted;
        const auto rights = client.editor.rights(mix);
        for (const auto *right : {"tracks", "rename", "erase"})
            if (rights[right].toBool())
                granted << right;
        QCOMPARE(granted.join(' '), expected);
        QCOMPARE(client.editor.canCreate(), scopes != QStringList{"library.read"});
    }
    void additions() {
        PlaylistServer server;
        server.uris = {"stream://track/a"};
        Client client;
        client.connectTo(server);
        client.editor.add(mix, "Mix", {"library://track/1", "library://track/2"});
        QTRY_COMPARE(client.notice(), "2 tracks added to “Mix”");
        const auto sent = server.last("music/playlists/add_playlist_tracks");
        QCOMPARE(sent["db_playlist_id"].toString(), "9");
        QCOMPARE(sent["uris"].toArray().size(), 2);
        // The server reports a success for a track that it skipped.
        server.adds = false;
        client.editor.add(mix, "Mix", {"library://track/1"});
        QTRY_COMPARE(client.notice(), "Already in “Mix”");
        // Background failures come later, in an event.
        server.prompt = false;
        const auto notices = client.notices.size();
        client.editor.add(mix, "Mix", {"library://track/3"});
        QTRY_COMPARE(server.count("tasks/get"), 3);
        QVERIFY(client.editor.busy());
        server.finish("running");
        server.finish("failed", "Service unavailable");
        QTRY_VERIFY(!client.editor.busy());
        QCOMPARE(client.warnings.last()[0].toString(), "Service unavailable");
        QCOMPARE(client.notices.size(), notices);
        server.refused << "music/playlists/add_playlist_tracks";
        client.editor.add(mix, "Mix", {"library://track/3"});
        QTRY_COMPARE(client.warnings.last()[0].toString(), "Refused by the server");
        QVERIFY(!client.editor.busy());
        // No edit reaches the player.
        QVERIFY(std::ranges::none_of(server.calls, [](const auto &call) {
            return call.first.startsWith("player_queues/play") ||
                   call.first.startsWith("players/cmd");
        }));
    }
    void occurrences() {
        PlaylistServer server;
        const QString a = "stream://track/a", b = "stream://track/b", c = "stream://track/c";
        server.uris = {a, b, a, c};
        Client client;
        client.connectTo(server);
        QSignalSpy results(&client.playback, &Playback::results);
        client.playback.browse(client.playback.ticket(), Section::Detail, "", mix, 0);
        QTRY_COMPARE(results.size(), 1);
        const auto rows = results.first()[1].toList();
        const auto repeated = rows[2].toMap();
        QCOMPARE(repeated["playlist"].toString(), mix);
        QCOMPARE(repeated["entry"].toString(), "3");
        // Remove the second copy, not the first one.
        client.editor.remove(mix, {"3"}, {a});
        QTRY_COMPARE(client.notice(), "Removed from the playlist");
        QCOMPARE(server.uris, (QStringList{a, b, c}));
        QCOMPARE(server.last("music/playlists/remove_playlist_tracks")["uris"].toArray(),
                 QJsonArray{a});
        // The next listing bypasses the cache once.
        for (bool fresh : {true, false}) {
            client.playback.browse(client.playback.ticket(), Section::Detail, "", mix, 0);
            QTRY_COMPARE(results.size(), fresh ? 2 : 3);
            QCOMPARE(server.last("music/playlists/playlist_tracks").contains("force_refresh"),
                     fresh);
        }
        // Somebody else changed the playlist since it was displayed. Nothing may be removed.
        server.uris = {b, a, c};
        const auto removals = server.count("music/playlists/remove_playlist_tracks");
        client.editor.remove(mix, {"1"}, {a});
        QTRY_VERIFY(!client.warnings.isEmpty());
        QCOMPARE(client.warnings.last()[0].toString(),
                 "This playlist changed in the meantime. Nothing was removed.");
        QCOMPARE(server.count("music/playlists/remove_playlist_tracks"), removals);
        QCOMPARE(server.uris, (QStringList{b, a, c}));
        client.editor.remove(mix, {"7"}, {a});
        QTRY_COMPARE(client.warnings.size(), 2);
        QCOMPARE(server.uris.size(), 3);
        // The next listing bypasses the cache after a lost connection too.
        client.ma.session.close();
        client.connectTo(server);
        results.clear();
        client.playback.browse(client.playback.ticket(), Section::Detail, "", mix, 0);
        QTRY_COMPARE(results.size(), 1);
        QVERIFY(server.last("music/playlists/playlist_tracks").contains("force_refresh"));
    }
    // Several rows leave in one edit, or all of them stay.
    void severalOccurrences() {
        PlaylistServer server;
        const QString a = "stream://track/a", b = "stream://track/b", c = "stream://track/c";
        server.uris = {a, b, a, c, b};
        Client client;
        client.connectTo(server);
        const QString command = "music/playlists/remove_playlist_tracks";
        client.editor.remove(mix, {"3", "1", "5"}, {a, a, b});
        QTRY_COMPARE(client.notice(), "3 tracks removed from the playlist");
        QCOMPARE(server.uris, (QStringList{b, c}));
        QCOMPARE(server.count(command), 1);
        QCOMPARE(server.last(command)["positions_to_remove"].toArray(), (QJsonArray{3, 1, 5}));
        // The server compares each of them with its own row.
        QCOMPARE(server.last(command)["uris"].toArray(), (QJsonArray{a, a, b}));
        // One of the rows is another song since then.
        server.uris = {b, a};
        client.editor.remove(mix, {"1", "2"}, {b, c});
        QTRY_COMPARE(client.warnings.size(), 1);
        QCOMPARE(client.warnings[0][0].toString(),
                 "This playlist changed in the meantime. Nothing was removed.");
        QCOMPARE(server.count(command), 1);
        QCOMPARE(server.uris, (QStringList{b, a}));
        QVERIFY(!client.editor.busy());
    }
    void renaming() {
        PlaylistServer server;
        Client client;
        client.connectTo(server);
        QSignalSpy renamed(&client.editor, &PlaylistEditor::renamed);
        QSignalSpy library(&client.playback, &Playback::libraryChanged);
        client.editor.rename(mix, "Autre été");
        QTRY_COMPARE(renamed.size(), 1);
        QCOMPARE(renamed.first()[1].toString(), "Autre été");
        QCOMPARE(library.size(), 1);
        const auto sent = server.last("music/playlists/update");
        QVERIFY(sent["overwrite"].toBool());
        QCOMPARE(sent["update"]["provider_mappings"].toArray().size(), 1);
        QVERIFY(!sent["update"].toObject().contains("sort_name"));
        QCOMPARE(client.playback.resolvedMedia(mix)["title"].toString(), "Autre été");
    }
    void deletion() {
        PlaylistServer server;
        Client client;
        client.connectTo(server);
        QSignalSpy removed(&client.editor, &PlaylistEditor::removed);
        // The server gave the ID to another playlist.
        const auto original = server.item;
        server.item["provider_mappings"] =
            QJsonArray{PlaylistServer::mapping("builtin", "Another")};
        client.editor.erase(mix, "Mix");
        QTRY_COMPARE(client.warnings.size(), 1);
        QCOMPARE(server.count("music/library/remove_item"), 0);
        server.item = original;
        client.editor.list();
        QTRY_VERIFY(!client.editor.listing());
        client.editor.erase(mix, "Mix");
        QTRY_COMPARE(removed.size(), 1);
        QCOMPARE(server.last("music/library/remove_item")["library_item_id"].toString(), "9");
        QVERIFY(!client.editor.rights(mix)["known"].toBool());
    }
    void outsideChanges() {
        PlaylistServer server;
        Client client;
        client.connectTo(server);
        QSignalSpy removed(&client.editor, &PlaylistEditor::removed);
        auto closed = server.item;
        closed["is_editable"] = false;
        server.event("media_item_updated", mix, closed);
        QTRY_VERIFY(!client.editor.rights(mix)["tracks"].toBool());
        server.event("media_item_deleted", mix, closed);
        QTRY_COMPARE(removed.size(), 1);
        // Rights do not outlive the connection: the next server has its own playlists.
        client.editor.list();
        QTRY_VERIFY(!client.editor.listing());
        QVERIFY(client.editor.rights(mix)["known"].toBool());
        client.ma.session.close();
        QTRY_VERIFY(!client.ma.settings.connected());
        QVERIFY(!client.ma.playlistRights(mix));
    }

    // Edits a disposable playlist of an isolated server, with SILLAGE_TEST_PLAYLISTS=1,
    // SILLAGE_TEST_URL and the token on standard input. It needs three tracks.
    void livePlaylists() {
        if (!qEnvironmentVariableIsSet("SILLAGE_TEST_PLAYLISTS"))
            QSKIP("Isolated Music Assistant server required");
        QFile input;
        QVERIFY(input.open(stdin, QIODevice::ReadOnly));
        const auto token = QString::fromUtf8(input.readAll()).trimmed();
        const QUrl url(qEnvironmentVariable("SILLAGE_TEST_URL"));
        Client client;
        auto &editor = client.editor;
        client.ma.session.open(url, token);
        QTRY_VERIFY(editor.canCreate());
        QSignalSpy results(&client.playback, &Playback::results);
        const auto read = [&](Section section, const QString &parent) {
            results.clear();
            const int ticket = client.playback.ticket();
            client.playback.browse(ticket, section, "", parent, 0);
            for (int wait = 0; wait < 100; ++wait) {
                for (const auto &answer : std::as_const(results))
                    if (answer[0].toInt() == ticket)
                        return answer[1].toList();
                QTest::qWait(50);
            }
            return QVariantList{};
        };
        const auto names = [](const QVariantList &rows) {
            QStringList list;
            for (const auto &row : rows)
                list << row.toMap()["title"].toString();
            return list;
        };
        const auto tracks = read(Section::Tracks, "");
        QVERIFY(tracks.size() >= 3);
        QStringList keys, titles = names(tracks.first(3));
        for (const auto &track : tracks.first(3))
            keys << track.toMap()["key"].toString();

        QSignalSpy created(&editor, &PlaylistEditor::created);
        QSignalSpy renamed(&editor, &PlaylistEditor::renamed);
        const auto title = "Sillage " + QString::number(QDateTime::currentMSecsSinceEpoch());
        editor.create(title);
        QTRY_COMPARE(created.size(), 1);
        const auto key = created.first()[0].toMap()["key"].toString();
        editor.add(key, title, keys);
        QTRY_VERIFY_WITH_TIMEOUT(!editor.busy(), 15000);
        QCOMPARE(client.notice(), "3 tracks added to “" + title + "”");
        editor.add(key, title, {keys[0]});
        QTRY_VERIFY_WITH_TIMEOUT(!editor.busy(), 15000);
        QCOMPARE(client.notice(), "Already in “" + title + "”");
        QCOMPARE(names(read(Section::Detail, key)), titles);

        // Another client removes the first track. The rows here are now out of date.
        const auto seen = read(Section::Detail, key);
        const auto second = seen[1].toMap();
        bool gone = false;
        client.ma.session.request(
            "music/playlists/remove_playlist_tracks",
            {{"db_playlist_id", key.section('/', -1)}, {"positions_to_remove", QJsonArray{1}}},
            [&](QJsonValue) { gone = true; });
        QTRY_VERIFY(gone);
        QTest::qWait(1500);
        editor.remove(key, {"2"}, {second["key"].toString()});
        QTRY_VERIFY_WITH_TIMEOUT(!editor.busy(), 15000);
        QCOMPARE(client.warnings.size(), 1);
        QCOMPARE(names(read(Section::Detail, key)), titles.sliced(1));
        editor.remove(key, {"1"}, {second["key"].toString()});
        QTRY_VERIFY_WITH_TIMEOUT(!editor.busy(), 15000);
        QCOMPARE(client.notice(), "Removed from the playlist");
        // Several songs leave together, and one that is not where it was keeps all of them.
        editor.add(key, title, {keys[0], keys[1]});
        QTRY_VERIFY_WITH_TIMEOUT(!editor.busy(), 15000);
        QCOMPARE(client.notice(), "2 tracks added to “" + title + "”");
        const auto turned = QStringList{titles[2], titles[0], titles[1]};
        const auto rows = read(Section::Detail, key);
        QCOMPARE(names(rows), turned);
        // The playlist may hold them under other addresses than the library.
        const auto held = [&](int row) { return rows[row].toMap()["key"].toString(); };
        editor.remove(key, {"2", "3"}, {held(1), held(0)});
        QTRY_VERIFY_WITH_TIMEOUT(!editor.busy(), 15000);
        QCOMPARE(client.warnings.size(), 2);
        QCOMPARE(names(read(Section::Detail, key)), turned);
        editor.remove(key, {"3", "2"}, {held(2), held(1)});
        QTRY_VERIFY_WITH_TIMEOUT(!editor.busy(), 15000);
        QCOMPARE(client.notice(), "2 tracks removed from the playlist");

        editor.rename(key, title + " é");
        QTRY_COMPARE(renamed.size(), 1);
        // A new connection reads what the server kept.
        client.ma.session.open(url, token);
        QTRY_VERIFY(client.ma.settings.connected() && editor.canCreate());
        QVERIFY(names(read(Section::Playlists, "")).contains(title + " é"));
        QCOMPARE(names(read(Section::Detail, key)), titles.sliced(2));
        QSignalSpy removed(&editor, &PlaylistEditor::removed);
        editor.erase(key, title);
        QTRY_VERIFY(!removed.isEmpty());
        QTest::qWait(500);
        QVERIFY(!names(read(Section::Playlists, "")).contains(title + " é"));
        QCOMPARE(client.warnings.size(), 2);
    }
};
QTEST_MAIN(PlaylistTest)
#include "playlists.moc"
