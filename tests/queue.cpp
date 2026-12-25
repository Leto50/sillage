#include "live.h"
#include <QJsonDocument>
#include <QSignalSpy>
#include <QTest>
#include <QWebSocket>
#include <QWebSocketServer>

// Moves of upcoming queue entries: what Playback shows and sends, and what the Music Assistant
// adapter makes of it on a scripted server.
namespace {
// A source that lists a queue and answers moves when the test says so.
class Source final : public Provider {
  public:
    class Online final : public ProviderSession {
      public:
        void restore() override { set(Connection::Ready); }
        void set(Connection state) {
            connection = state;
            emit changed();
        }
    } session;
    const bool reorders;
    explicit Source(bool reorders) : reorders(reorders) {}
    QList<QueueMove> moves;
    QList<int> tickets;
    Identity identity() const override { return {"test", "Test", {}, {}}; }
    QSet<Feature> capabilities() const override {
        QSet<Feature> features{Feature::Playback, Feature::Queue, Feature::Outputs};
        if (reorders)
            features.insert(Feature::QueueReordering);
        return features;
    }
    ProviderSession &sessionState() override { return session; }
    void browse(int, Section, QString, QString, int, Sorting) override {}
    void select(QString) override {}
    void play(QString, QString, bool) override { QFAIL("A move must not start the playback"); }
    void enqueue(QString, bool) override {}
    void control(Action, int) override { QFAIL("A move must not control the playback"); }
    void moveUpcoming(int ticket, QueueMove move) override {
        tickets << ticket;
        moves << move;
    }
    // Every entry plays the same track, so only its ID tells it apart. The first `locked` entries
    // after the current one belong to the player.
    void list(const QString &ids, int current = 0, int locked = 0) {
        Timeline now;
        now.state = Transport::Playing;
        now.index = current;
        now.current = {"same", "Same", "Artist", "", "track", 100};
        now.position = 12;
        emit timeline(now);
        QList<QueueItem> rows;
        for (int at = 0; at < ids.size(); ++at) {
            QueueItem row{now.current, at, ids.mid(at, 1), "speaker", "q"};
            row.movable = at > current + locked;
            rows << row;
        }
        emit queued(rows);
    }
};
struct Fixture {
    Source source;
    Playback playback;
    QSignalSpy resets{playback.queueModel(), &Catalog::modelReset};
    explicit Fixture(bool reorders = true) : source(reorders), playback(source) {}
    void open() {
        source.session.restore();
        emit source.outputs({{"speaker", "Speaker", 50, true}, {"other", "Other", 50, true}});
        emit source.session.outputRequested("speaker");
    }
    QString order() {
        QString ids;
        auto *model = playback.entryModel();
        for (int at = 0; at < model->count(); ++at) {
            const auto row = model->at(at);
            if (row["index"].toInt() != at)
                return "wrong index at " + QString::number(at);
            ids += row["id"].toString();
        }
        return ids;
    }
    void move(const QString &id, const QString &place) {
        playback.moveUpcoming("speaker", "q", id, place);
    }
};
} // namespace

class QueueTests : public QObject {
    Q_OBJECT
  private slots:
    void places_data() {
        QTest::addColumn<QString>("id");
        QTest::addColumn<QString>("place");
        QTest::addColumn<QString>("order");
        QTest::addColumn<QString>("after");
        QTest::addColumn<QString>("before");
        QTest::newRow("down") << "b" << "d" << "acdbe" << "d" << "e";
        QTest::newRow("up") << "d" << "c" << "abdce" << "b" << "c";
        QTest::newRow("first") << "e" << "b" << "aebcd" << "a" << "b";
        QTest::newRow("last") << "b" << "e" << "acdeb" << "e" << "";
        QTest::newRow("same place") << "c" << "c" << "abcde" << "" << "";
        QTest::newRow("current entry") << "a" << "c" << "abcde" << "" << "";
        QTest::newRow("before the current entry") << "c" << "a" << "abcde" << "" << "";
        QTest::newRow("unknown entry") << "x" << "c" << "abcde" << "" << "";
        QTest::newRow("unknown place") << "c" << "x" << "abcde" << "" << "";
    }
    void places() {
        QFETCH(QString, id);
        QFETCH(QString, place);
        QFETCH(QString, order);
        QFETCH(QString, after);
        QFETCH(QString, before);
        Fixture f;
        f.open();
        f.source.list("abcde");
        const auto now = f.playback.time;
        f.move(id, place);
        QCOMPARE(f.order(), order);
        QCOMPARE(f.playback.time, now);
        if (after.isEmpty() && before.isEmpty()) {
            QVERIFY(f.source.moves.isEmpty());
            return;
        }
        QCOMPARE(f.source.moves, (QList<QueueMove>{{{"speaker", "q", id}, after, before}}));
        emit f.source.queueMoved(f.source.tickets.last());
        QCOMPARE(f.order(), order);
        // The source reports the same order. Rows never reset.
        f.source.list(order);
        QCOMPARE(f.order(), order);
        QVERIFY(f.resets.isEmpty());
    }
    void limits() {
        Fixture f;
        f.open();
        f.source.list("abcdef", 1, 1);
        // Played, current and loaded entries stay, and nothing goes before them.
        for (const auto *id : {"a", "b", "c"})
            QVERIFY(!f.playback.canMoveUpcoming("speaker", "q", id));
        QVERIFY(f.playback.canMoveUpcoming("speaker", "q", "d"));
        QVERIFY(!f.playback.canMoveUpcoming("other", "q", "d"));
        QVERIFY(!f.playback.canMoveUpcoming("speaker", "p", "d"));
        QCOMPARE(f.playback.upcomingNear("d", -1), "");
        QCOMPARE(f.playback.upcomingNear("d", 1), "e");
        QCOMPARE(f.playback.upcomingNear("f", 1), "");
        QCOMPARE(f.playback.upcomingNear("c", 1), "");
        f.move("e", "c");
        QVERIFY(f.source.moves.isEmpty());
        // The last listed entry hides what follows it, so nothing can go behind it.
        emit f.source.unlisted(10, -1);
        QCOMPARE(f.playback.upcomingNear("e", 1), "");
        f.move("d", "f");
        QCOMPARE(f.order(), "abcedf");
        QCOMPARE(f.source.moves.last().after, "e");
        QCOMPARE(f.source.moves.last().before, "f");

        Fixture without(false);
        without.open();
        without.source.list("abc");
        QVERIFY(!without.playback.canMoveUpcoming("speaker", "q", "b"));
        QVERIFY(!without.playback.queueModel()->at(0)["movable"].toBool());
        without.move("b", "c");
        QVERIFY(without.source.moves.isEmpty());
    }
    void rollback() {
        Fixture f;
        f.open();
        f.source.list("abcde");
        f.move("b", "d");
        f.move("e", "c");
        QCOMPARE(f.order(), "aecdb");
        QCOMPARE(f.source.moves.size(), 1);
        // A refusal also drops the moves that were built on it.
        emit f.source.queueMoveFailed(f.source.tickets.last());
        QCOMPARE(f.order(), "abcde");
        QCOMPARE(f.source.moves.size(), 1);
        emit f.source.queueMoved(f.source.tickets.last());
        QCOMPARE(f.order(), "abcde");
    }
    void sequence() {
        Fixture f;
        f.open();
        f.source.list("abcdef");
        // Fast steps of one entry: one request on its way and one for the final place.
        for (const auto *place : {"c", "d", "e", "f"})
            f.move("b", place);
        QCOMPARE(f.order(), "acdefb");
        QCOMPARE(f.source.moves.size(), 1);
        const int stale = f.source.tickets.last();
        emit f.source.queueMoved(stale);
        QCOMPARE(f.order(), "acdefb");
        QCOMPARE(f.source.moves.size(), 2);
        QCOMPARE(f.source.moves.last(), (QueueMove{{"speaker", "q", "b"}, "f", ""}));
        // An answer counts once.
        emit f.source.queueMoved(stale);
        emit f.source.queueMoveFailed(stale);
        QCOMPARE(f.order(), "acdefb");
        emit f.source.queueMoved(f.source.tickets.last());
        QCOMPARE(f.source.moves.size(), 2);
        QCOMPARE(f.order(), "acdefb");
    }
    void concurrentChanges() {
        Fixture f;
        f.open();
        f.source.list("abcdef");
        f.move("b", "d");
        QCOMPARE(f.order(), "acdbef");
        // A change elsewhere keeps the move. One at its place shows what the source has.
        f.source.list("abcde");
        QCOMPARE(f.order(), "acdbe");
        f.source.list("abcdxe");
        QCOMPARE(f.order(), "abcdxe");
        f.source.list("acde");
        QCOMPARE(f.order(), "acde");
        // The playback reached the entry meanwhile.
        f.source.list("abcde", 1);
        QCOMPARE(f.order(), "abcde");
    }
    void interruptions() {
        Fixture f;
        f.open();
        f.source.list("abcd");
        f.move("b", "c");
        const int first = f.source.tickets.last();
        f.source.session.set(Connection::Offline);
        QCOMPARE(f.playback.entryModel()->count(), 0);
        f.open();
        f.source.list("abcd");
        QCOMPARE(f.order(), "abcd");
        // Nothing is sent again, and the late answer is ignored.
        emit f.source.queueMoved(first);
        QCOMPARE(f.order(), "abcd");
        QCOMPARE(f.source.moves.size(), 1);
        f.move("b", "c");
        const int second = f.source.tickets.last();
        QVERIFY(second != first);
        emit f.source.session.outputRequested("other");
        f.source.list("abcd");
        QCOMPARE(f.order(), "abcd");
        emit f.source.queueMoved(second);
        QCOMPARE(f.order(), "abcd");
    }

    void server() {
        QWebSocketServer server("queue", QWebSocketServer::NonSecureMode);
        QVERIFY(server.listen(QHostAddress::LocalHost));
        QWebSocket *socket = nullptr;
        QStringList ids{"now", "loaded", "a", "b", "c", "d"};
        bool dynamic = false, refuse = false, ignore = false;
        QString route = "q";
        QList<QJsonObject> sent;
        QStringList others;
        // What another client does between the reading and the move.
        std::function<void()> meanwhile;
        const auto send = [&](const QJsonObject &message) {
            socket->sendTextMessage(QJsonDocument(message).toJson());
        };
        const auto changed = [&] {
            for (const auto *name : {"queue_items_updated", "queue_updated"})
                send({{"event", name}, {"object_id", "q"}, {"data", QJsonObject{}}});
        };
        const QJsonObject track{{"uri", "library://track/1"},
                                {"media_type", "track"},
                                {"name", "Same"},
                                {"duration", 100}};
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
                    response["result"] = QJsonArray{QJsonObject{{"player_id", "speaker"}}};
                } else if (cmd == "player_queues/get_active_queue") {
                    response["result"] =
                        QJsonObject{{"queue_id", route},
                                    {"state", "playing"},
                                    {"current_index", 0},
                                    {"last_locked_index", 1},
                                    {"is_dynamic", dynamic},
                                    {"items", ids.size()},
                                    {"current_item", QJsonObject{{"media_item", track}}}};
                } else if (cmd == "player_queues/items") {
                    QJsonArray page;
                    for (const auto &id : ids.mid(args["offset"].toInt(), args["limit"].toInt()))
                        page.append(QJsonObject{{"queue_item_id", id}, {"media_item", track}});
                    response["result"] = page;
                } else if (cmd == "player_queues/move_item") {
                    sent << args;
                    if (meanwhile)
                        std::exchange(meanwhile, {})();
                    const auto at = ids.indexOf(args["queue_item_id"].toString());
                    const auto to = at + args["pos_shift"].toInt();
                    if (refuse) {
                        response["error_code"] = 1;
                        response["details"] = "Not editable";
                    } else if (!ignore && at > 1 && to > 1 && to <= ids.size()) {
                        ids.insert(to, ids.takeAt(at));
                        changed();
                    }
                } else if (!cmd.startsWith("music/") && cmd != "providers") {
                    others << cmd;
                }
                send(response);
            });
        });
        MusicAssistant ma;
        Playback playback(ma);
        QSignalSpy failure(&playback, &Playback::warning);
        QSignalSpy moved(&ma, &Provider::queueMoved), failed(&ma, &Provider::queueMoveFailed);
        const auto shown = [&] {
            QStringList rows;
            for (int at = 0; at < playback.entryModel()->count(); ++at)
                rows << playback.entryModel()->at(at)["id"].toString();
            return rows;
        };
        const auto message = [&] { return failure.isEmpty() ? "" : failure.last()[0].toString(); };
        ma.session.open(QUrl("http://127.0.0.1:" + QString::number(server.serverPort())), "secret");
        QTRY_COMPARE(playback.deviceModel()->count(), 1);
        playback.choose("speaker");
        QTRY_COMPARE(shown(), ids);
        QVERIFY(!playback.canMoveUpcoming("speaker", "q", "loaded"));
        const auto move = [&](const QString &id, const QString &place) {
            playback.moveUpcoming("speaker", "q", id, place);
        };

        move("a", "c");
        QCOMPARE(shown(), (QStringList{"now", "loaded", "b", "c", "a", "d"}));
        QTRY_COMPARE(moved.size(), 1);
        QCOMPARE(ids, (QStringList{"now", "loaded", "b", "c", "a", "d"}));
        QCOMPARE(sent.last(),
                 (QJsonObject{{"queue_id", "q"}, {"queue_item_id", "a"}, {"pos_shift", 2}}));
        move("d", "b");
        QTRY_COMPARE(moved.size(), 2);
        QCOMPARE(ids, (QStringList{"now", "loaded", "d", "b", "c", "a"}));
        move("d", "a");
        QTRY_COMPARE(moved.size(), 3);
        QCOMPARE(ids, (QStringList{"now", "loaded", "b", "c", "a", "d"}));
        QTRY_COMPARE(shown(), ids);
        QVERIFY(failure.isEmpty());

        // Another client changed the queue, and its event is still on the way. Entries that only
        // shifted are found again. A place that is gone moves nothing.
        ids.removeOne("b");
        move("d", "c");
        QTRY_COMPARE(failed.size(), 0);
        QTRY_VERIFY(moved.size() + failed.size() == 4);
        QCOMPARE(ids, (QStringList{"now", "loaded", "c", "a", "d"}));
        QCOMPARE(message(), "The queue changed in the meantime. Nothing was moved.");
        QTRY_COMPARE(shown(), ids);
        ids.insert(2, "e");
        move("c", "a");
        QTRY_COMPARE(moved.size(), 4);
        QCOMPARE(ids, (QStringList{"now", "loaded", "e", "a", "c", "d"}));
        QTRY_COMPARE(shown(), ids);

        // The server may refuse a move, ignore it, or be overtaken by another client.
        refuse = true;
        move("c", "e");
        QTRY_COMPARE(failed.size(), 2);
        QCOMPARE(message(), "Not editable");
        QTRY_COMPARE(shown(), ids);
        refuse = false;
        ignore = true;
        move("c", "e");
        QTRY_COMPARE(failed.size(), 3);
        QCOMPARE(message(), "The queue changed during this move. Check its order.");
        QTRY_COMPARE(shown(), ids);
        ignore = false;
        meanwhile = [&] { ids.move(3, 5); };
        move("e", "c");
        QTRY_COMPARE(failed.size(), 4);
        QTRY_COMPARE(shown(), ids);

        const auto requests = sent.size();
        dynamic = true;
        move("d", "c");
        QTRY_COMPARE(failed.size(), 5);
        QCOMPARE(message(), "This queue manages upcoming tracks automatically.");
        QTRY_VERIFY(!playback.canMoveUpcoming("speaker", "q", "d"));
        dynamic = false;
        changed();
        QTRY_VERIFY(playback.canMoveUpcoming("speaker", "q", "d"));
        route = "elsewhere";
        move("d", "c");
        QTRY_COMPARE(failed.size(), 6);
        QCOMPARE(message(), "The playback queue has changed.");
        QCOMPARE(sent.size(), requests);
        QCOMPARE(others, QStringList());
        ma.session.close();
    }

    // Reorders the queue. It needs four tracks of a minute or more.
    void liveReorder() {
        Live live;
        if (live.output.isEmpty())
            QSKIP("Isolated Music Assistant server and disposable output required");
        live.open();
        auto &ma = live.ma;
        auto &playback = live.playback;
        const auto output = live.output, queue = live.queue;
        QSignalSpy warnings(&playback, &Playback::warning);
        const auto ask = [&](const QString &command, const QJsonObject &args) {
            return live.ask(command, args);
        };

        QStringList tracks;
        for (const QJsonValue &track : ask("music/tracks/library_items", {}).toArray())
            tracks << track["uri"].toString();
        QVERIFY(tracks.size() >= 4);
        ask("player_queues/shuffle", {{"queue_id", queue}, {"shuffle_enabled", false}});
        // The playing track, the same one three more times, and three others.
        const QJsonArray media{tracks[0], tracks[0], tracks[0], tracks[0],
                               tracks[1], tracks[2], tracks[3]};
        ask("player_queues/play_media",
            {{"queue_id", queue}, {"media", media}, {"option", "replace"}});
        QTRY_COMPARE_WITH_TIMEOUT(playback.time.state, Transport::Playing, 20000);

        const auto held = [&] {
            QStringList ids;
            for (const QJsonValue &item :
                 ask("player_queues/items", {{"queue_id", queue}, {"limit", 50}, {"offset", 0}})
                     .toArray())
                ids << item["queue_item_id"].toString();
            return ids;
        };
        const auto shown = [&] {
            QStringList ids;
            for (int at = 0; at < playback.queueModel()->count(); ++at)
                ids << playback.queueModel()->at(at)["id"].toString();
            return ids;
        };
        const auto upcoming = [&] { return held().sliced(playback.time.index + 1); };
        QTRY_COMPARE(shown().size(), 6);
        auto ids = upcoming();
        QCOMPARE(shown(), ids);
        const auto move = [&](int from, int to) {
            QSignalSpy done(&ma, &Provider::queueMoved);
            playback.moveUpcoming(output, queue, ids[from], ids[to]);
            ids.move(from, to);
            return shown() == ids && QTest::qWaitFor([&] { return !done.isEmpty(); }, 10000) &&
                   shown() == ids && upcoming() == ids;
        };
        QTRY_VERIFY_WITH_TIMEOUT(playback.position() > 3, 10000);
        const auto current = held().at(playback.time.index);
        QElapsedTimer clock;
        clock.start();
        const auto position = playback.position();
        // Among three entries of one track, exactly the named one moves.
        const auto free = [&](int at) { return playback.canMoveUpcoming(output, queue, ids[at]); };
        QTRY_VERIFY(free(1));
        qInfo() << "First upcoming entry movable" << free(0);
        QVERIFY(move(2, 4));
        QVERIFY(move(5, 1));
        QVERIFY(move(1, 2));
        QVERIFY(move(1, 5));
        if (free(0)) {
            QVERIFY(move(3, 0));
            QVERIFY(move(0, 2));
        }
        // The playback did not notice.
        QCOMPARE(held().at(playback.time.index), current);
        QCOMPARE(playback.time.state, Transport::Playing);
        // Positions have whole seconds.
        const auto drift = playback.position() - position - clock.elapsed() / 1000.0;
        qInfo() << "Position drift in seconds" << drift;
        QVERIFY(qAbs(drift) < 1.5);
        QCOMPARE(warnings.size(), 0);

        // Moves from another connection appear here. A place that no longer exists is refused.
        ask("player_queues/move_item",
            {{"queue_id", queue}, {"queue_item_id", ids[3]}, {"pos_shift", 2}});
        const QueueMove outdated{{output, queue, ids[1]}, ids[3], ids[4]};
        ids.move(3, 5);
        QTRY_COMPARE(shown(), ids);
        QSignalSpy refused(&ma, &Provider::queueMoveFailed);
        ma.moveUpcoming(999, outdated);
        QTRY_COMPARE(refused.size(), 1);
        QCOMPARE(upcoming(), ids);
        QCOMPARE(warnings.size(), 1);

        // A new connection lists the same order.
        ma.session.open(live.url, live.token);
        QTRY_VERIFY(!ma.session.online || shown().isEmpty());
        QTRY_VERIFY(ma.session.online);
        QTRY_COMPARE_WITH_TIMEOUT(shown(), ids, 15000);
        QCOMPARE(upcoming(), ids);

        // Shuffled queues reorder their play order, and repeat does not matter.
        ask("player_queues/repeat", {{"queue_id", queue}, {"repeat_mode", "all"}});
        const auto sorted = ids;
        ask("player_queues/shuffle", {{"queue_id", queue}, {"shuffle_enabled", true}});
        QTest::qWait(1500);
        ids = upcoming();
        QTRY_COMPARE(shown(), ids);
        QTRY_VERIFY(free(1));
        QVERIFY(move(4, 1));
        QVERIFY(move(1, 3));
        ask("player_queues/shuffle", {{"queue_id", queue}, {"shuffle_enabled", false}});
        QTest::qWait(1500);
        ids = upcoming();
        QTRY_COMPARE(shown(), ids);
        qInfo() << "Order before shuffle restored with its moves" << (ids == sorted);
        ask("player_queues/repeat", {{"queue_id", queue}, {"repeat_mode", "off"}});

        // Remove, play next and jump still name the right entries.
        QVERIFY(move(4, 2));
        playback.removeUpcoming(output, queue, ids[2]);
        ids.removeAt(2);
        QTRY_COMPARE(shown(), ids);
        QCOMPARE(upcoming(), ids);
        playback.enqueue(tracks[1], true);
        QTRY_COMPARE(shown().size(), ids.size() + 1);
        QCOMPARE(shown().sliced(shown().size() - 3), ids.sliced(ids.size() - 3));
        const auto next = shown().at(2);
        playback.playQueued(output, queue, next, playback.time.index + 3);
        QTRY_COMPARE_WITH_TIMEOUT(held().at(playback.time.index), next, 15000);
        QCOMPARE(warnings.size(), 1);

        // Near the end of a track, the player already holds the next one, which stays in place.
        ids = upcoming();
        playback.control(Action::Seek, playback.time.current.duration - 20);
        QTRY_VERIFY_WITH_TIMEOUT(!free(0) && free(1), 10000);
        QVERIFY(move(2, 1));
        QCOMPARE(warnings.size(), 1);
        playback.control(Action::Stop);
        QTRY_VERIFY_WITH_TIMEOUT(playback.time.state != Transport::Playing, 10000);
    }

    // Plays lists of songs, which need a library of forty songs, then an album, an artist and a
    // playlist.
    void liveSongs() {
        Live live;
        if (live.output.isEmpty())
            QSKIP("Isolated Music Assistant server and disposable output required");
        live.open();
        auto &playback = live.playback;
        const auto queue = live.queue;
        QSignalSpy warnings(&playback, &Playback::warning), failures(&playback, &Playback::failure);
        const auto ask = [&](const QString &command, const QJsonObject &args) {
            return live.ask(command, args);
        };
        QStringList songs;
        for (const QJsonValue &song : ask("music/tracks/library_items", {{"limit", 100}}).toArray())
            songs << song["uri"].toString();
        QVERIFY(songs.size() >= 40);
        const auto held = [&] { return live.held(); };
        const auto heard = [&] { return live.heard(); };

        // The chosen song starts, then all the others follow in the order of the list.
        QElapsedTimer clock;
        clock.start();
        playback.playSongs(songs);
        QTRY_VERIFY_WITH_TIMEOUT(heard().contains(songs[0]), 20000);
        qInfo() << "First song heard after" << clock.elapsed() << "ms";
        QTRY_COMPARE_WITH_TIMEOUT(held().size(), songs.size(), 60000);
        qInfo() << songs.size() << "songs in the queue after" << clock.elapsed() << "ms";
        QCOMPARE(held(), songs);
        QVERIFY(heard().contains(songs[0]));
        QVERIFY(playback.time.origin.key.isEmpty());
        playback.control(Action::Next);
        QTRY_VERIFY_WITH_TIMEOUT(heard().contains(songs[1]), 20000);

        // Another choice, another client and an emptied queue all end the list, at any time.
        for (const int wait : {0, 60, 300}) {
            playback.playSongs(songs);
            QTest::qWait(wait);
            playback.playSongs({songs[7], songs[8]});
            QTRY_VERIFY_WITH_TIMEOUT(heard().contains(songs[7]), 20000);
            QTest::qWait(1500);
            QCOMPARE(held(), songs.sliced(7, 2));

            playback.playSongs(songs);
            QTRY_VERIFY_WITH_TIMEOUT(heard().contains(songs[0]), 20000);
            QTest::qWait(wait);
            QTRY_VERIFY(playback.canClearUpcoming());
            playback.clearUpcoming();
            QTest::qWait(2500);
            QCOMPARE(held(), songs.first(1));
            QVERIFY(heard().contains(songs[0]));

            // Before the first song plays, the server does not tell whose choice it is.
            playback.playSongs(songs.sliced(20));
            QTRY_VERIFY_WITH_TIMEOUT(heard().contains(songs[20]), 20000);
            QTest::qWait(wait);
            ask("player_queues/play_media",
                {{"queue_id", queue}, {"media", songs[9]}, {"option", "replace"}});
            QTRY_VERIFY_WITH_TIMEOUT(heard().contains(songs[9]), 20000);
            QTest::qWait(1500);
            // The part that was on its way may follow, but never the rest.
            const auto theirs = held();
            qInfo() << "Songs that joined those of another client" << theirs.size() - 1;
            QCOMPARE(theirs.first(), songs[9]);
            QVERIFY(theirs.size() <= 11);
        }
        QCOMPARE(warnings.size(), 0);
        QCOMPARE(failures.size(), 0);

        // Whatever plays names the page that it comes from. The server tells it since 2.11.0.
        const bool named = live.ma.session.schema >= 133;
        const auto origin = [&] {
            return QStringList{playback.time.origin.key} + playback.time.origin.aliases;
        };
        for (const QString kind : {"albums", "artists", "playlists"}) {
            const auto page = ask("music/" + kind + "/library_items", {{"limit", 1}})[0]["uri"];
            playback.play(page.toString());
            QTRY_VERIFY_WITH_TIMEOUT(
                origin().contains(page.toString()) == named && !heard().isEmpty(), 20000);
        }
        // The queue tells when it is over.
        playback.playSongs(songs.first(2));
        QTRY_COMPARE(held(), songs.first(2));
        QTRY_VERIFY_WITH_TIMEOUT(heard().contains(songs[0]), 20000);
        playback.control(Action::Next);
        QTRY_VERIFY_WITH_TIMEOUT(heard().contains(songs[1]), 20000);
        QVERIFY(!playback.time.ended);
        playback.control(Action::Seek, playback.time.current.duration - 6);
        QTRY_VERIFY_WITH_TIMEOUT(playback.time.ended, 30000);
        playback.play(songs[0]);
        QTRY_VERIFY_WITH_TIMEOUT(heard().contains(songs[0]), 20000);
        QVERIFY(!playback.time.ended);
        playback.control(Action::Stop);
        QTRY_VERIFY_WITH_TIMEOUT(playback.time.state != Transport::Playing, 10000);
    }
    // Several songs join what plays, in their order: next, behind the others, in a shuffled queue
    // and in one that is over. The library needs sixty songs.
    void liveJoin() {
        Live live;
        if (live.output.isEmpty())
            QSKIP("Isolated Music Assistant server and disposable output required");
        live.open();
        auto &playback = live.playback;
        QSignalSpy warnings(&playback, &Playback::warning), failures(&playback, &Playback::failure);
        QStringList songs;
        const auto library = live.ask("music/tracks/library_items", {{"limit", 60}}).toArray();
        for (const QJsonValue &song : library)
            songs << song["uri"].toString();
        QCOMPARE(songs.size(), 60);
        // Since 2.11.0, they come before those that the server adds by itself.
        if (live.ma.session.schema >= 133) {
            live.goesOn(true);
            playback.playSongs(songs.first(2));
            QTRY_VERIFY_WITH_TIMEOUT(live.held().size() > 2, 30000);
            const auto added = live.held().sliced(2);
            playback.enqueueSongs(songs.sliced(10, 25), false);
            QTRY_COMPARE_WITH_TIMEOUT(live.held(), songs.first(2) + songs.sliced(10, 25) + added,
                                      30000);
            live.goesOn(false);
        }
        const auto starts = [&](const QStringList &chosen) {
            playback.playSongs(chosen);
            QTRY_VERIFY_WITH_TIMEOUT(live.heard().contains(chosen[0]), 20000);
            QTRY_COMPARE_WITH_TIMEOUT(live.held(), chosen, 20000);
        };

        // Right after the current song, or after the one that the server has already loaded.
        const auto follows = [&](const QStringList &chosen, const QString &current) {
            QElapsedTimer clock;
            clock.start();
            const auto before = live.held();
            playback.enqueueSongs(chosen, true);
            QTRY_COMPARE_WITH_TIMEOUT(live.held().size(), before.size() + chosen.size(), 30000);
            qInfo() << chosen.size() << "songs play next after" << clock.elapsed() << "ms";
            const auto after = live.held();
            const auto first = after.indexOf(chosen[0]), place = after.indexOf(current);
            QVERIFY(place >= 0 && (first == place + 1 || first == place + 2));
            QCOMPARE(after.sliced(first, chosen.size()), chosen);
            QCOMPARE(after.first(first) + after.sliced(first + chosen.size()), before);
        };
        starts(songs.first(3));
        follows(songs.sliced(10, 25), songs[0]);
        const auto behind = live.held() + songs.sliced(40, 12);
        playback.enqueueSongs(songs.sliced(40, 12), false);
        QTRY_COMPARE_WITH_TIMEOUT(live.held(), behind, 30000);
        playback.control(Action::Next);
        QTRY_VERIFY_WITH_TIMEOUT(live.heard().contains(behind[1]), 20000);

        // They stay together in a shuffled queue too.
        playback.control(Action::Shuffle, 1);
        QTRY_VERIFY_WITH_TIMEOUT(playback.time.shuffle, 10000);
        QTest::qWait(1000);
        follows(songs.sliced(52, 8), behind[1]);
        playback.control(Action::Shuffle, 0);
        QTRY_VERIFY_WITH_TIMEOUT(!playback.time.shuffle, 10000);

        // What played stays in a queue that is over, and the songs come behind it.
        starts(songs.first(2));
        playback.control(Action::Next);
        QTRY_VERIFY_WITH_TIMEOUT(live.heard().contains(songs[1]), 20000);
        playback.control(Action::Seek, playback.time.current.duration - 6);
        QTRY_VERIFY_WITH_TIMEOUT(playback.time.ended, 30000);
        playback.enqueueSongs(songs.sliced(5, 3), true);
        QTRY_COMPARE_WITH_TIMEOUT(live.held(), songs.first(2) + songs.sliced(5, 3), 20000);
        // Play goes on with the first of them.
        playback.control(Action::Play);
        QTRY_VERIFY_WITH_TIMEOUT(live.heard().contains(songs[5]), 20000);
        QCOMPARE(warnings.size(), 0);
        QCOMPARE(failures.size(), 0);
        playback.control(Action::Stop);
        QTRY_VERIFY_WITH_TIMEOUT(playback.time.state != Transport::Playing, 10000);
    }
};
QTEST_GUILESS_MAIN(QueueTests)
#include "queue.moc"
