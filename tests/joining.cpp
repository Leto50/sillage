#include "scripted_server.h"

// The way of several songs to a queue: in which order lists join it, and what ends them. The server
// here has two outputs with a queue each.
namespace {
constexpr auto playMedia = "player_queues/play_media";
constexpr auto activeQueue = "player_queues/get_active_queue", entries = "player_queues/items";
const QString kitchen = "kitchen", garden = "garden";

class House : public Server {
  public:
    // The songs of each queue, from the one that plays on.
    QHash<QString, QStringList> queues;
    // The server looks for the songs of a request until letIn(). They come before its answer.
    bool busy = false;
    // It does not find this one.
    QString missing;
    // The queue that an output plays, when it is not its own.
    QHash<QString, QString> groups;

    House() {
        answers.insert("auth/scopes",
                       [](const QJsonObject &) { return QJsonObject{{"user", QJsonArray{"*"}}}; });
        answers.insert("players/all", [](const QJsonObject &) {
            return QJsonArray{QJsonObject{{"player_id", kitchen}, {"name", "Kitchen"}},
                              QJsonObject{{"player_id", garden}, {"name", "Garden"}}};
        });
        answers.insert(activeQueue, [this](const QJsonObject &args) {
            const auto output = args["player_id"].toString(), id = groups.value(output, output);
            const auto size = queues[id].size();
            return QJsonObject{{"queue_id", id},
                               {"state", size ? "playing" : "idle"},
                               {"current_index", size ? QJsonValue(0) : QJsonValue()},
                               {"items", size}};
        });
        answers.insert(entries, [this](const QJsonObject &args) {
            QJsonArray rows;
            const auto songs = queues[args["queue_id"].toString()];
            for (const auto &song : songs.mid(args["offset"].toInt(), args["limit"].toInt()))
                rows << QJsonObject{{"queue_item_id", song}};
            return rows;
        });
        answers.insert("player_queues/delete_item", [this](const QJsonObject &args) {
            const auto id = args["item_id_or_index"].toString();
            return queues[args["queue_id"].toString()].removeOne(id)
                       ? std::optional<QJsonValue>(QJsonValue())
                       : std::nullopt;
        });
        answers.insert(playMedia, [this](const QJsonObject &args) -> std::optional<QJsonValue> {
            if (!missing.isEmpty() && songsOf(args).contains(missing))
                return std::nullopt;
            if (busy) {
                late = playMedia;
                outside << args;
            } else {
                add(args);
            }
            return QJsonValue();
        });
    }
    void letIn() {
        busy = false;
        for (const auto &args : std::exchange(outside, {}))
            add(args);
        letGo();
    }
    // What the server was asked to play, as "add kitchen b1-b10".
    QStringList sent() const {
        QStringList all;
        for (const auto &args : of(playMedia)) {
            const auto songs = songsOf(args);
            const auto last = songs.size() > 1 ? '-' + songs.last() : QString();
            all << args["option"].toString() + ' ' + args["queue_id"].toString() + ' ' +
                       songs.first() + last;
        }
        return all;
    }

  private:
    QList<QJsonObject> outside;
    static QStringList songsOf(const QJsonObject &args) {
        const auto media = args["media"];
        QStringList songs;
        for (const QJsonValue &song : media.isArray() ? media.toArray() : QJsonArray{media})
            songs << parseMediaUri(song.toString()).id;
        return songs;
    }
    void add(const QJsonObject &args) {
        auto &queue = queues[args["queue_id"].toString()];
        const auto songs = songsOf(args), before = queue;
        if (args["option"] == "replace")
            queue = songs;
        else if (args["option"] == "next")
            queue = before.first(1) + songs + before.sliced(1);
        else
            queue += songs;
    }
};

struct Client {
    MusicAssistant source;
    Playback playback{source};
    explicit Client(const House &house) { open(house); }
    void open(const House &house) {
        source.session.open(house.url(), "secret");
        [&] { QTRY_VERIFY(playback.canEnqueue() || playback.deviceModel()->count() == 2); }();
        select(kitchen);
    }
    // The queue is known once the server has told about it, and what the account may do there.
    void select(const QString &output) {
        playback.choose(output);
        [&] { QTRY_VERIFY(playback.canEnqueue()); }();
        QTest::qWait(50);
    }
    // Starts one song on the chosen output.
    void start(House &house, const QString &output, const QString &song) {
        playback.playSongs({mediaUri("library", "track", song)});
        [&] { QTRY_COMPARE(house.queues[output], QStringList{song}); }();
        emit source.session.event("queue_updated", output, {});
        [&] { QTRY_VERIFY(playback.state()["playing"].toBool()); }();
        QTest::qWait(50);
    }
};
// Songs named by a letter and a number, from 1 on.
QStringList names(QChar letter, int count) {
    QStringList all;
    for (int at = 1; at <= count; ++at)
        all << letter + QString::number(at);
    return all;
}
QStringList songs(QChar letter, int count) {
    auto all = names(letter, count);
    for (auto &name : all)
        name = mediaUri("library", "track", name);
    return all;
}
QString song(const QString &name) {
    return mediaUri("library", "track", name);
}
// The requests have settled when nothing more is asked.
void settle(const House &house) {
    for (qsizetype before = -1; before != house.asked.size();) {
        before = house.asked.size();
        QTest::qWait(60);
    }
}
} // namespace

class JoiningTest : public QObject {
    Q_OBJECT

  private slots:
    // Each list comes behind the ones before it, and none comes into the middle of another one.
    void behind() {
        House house;
        Client client(house);
        client.start(house, kitchen, "a");
        client.playback.enqueueSongs(songs('b', 25), false);
        client.playback.enqueueSongs(songs('c', 12), false);
        client.playback.enqueue(song("d"), false);
        const auto whole = QStringList{"a"} + names('b', 25) + names('c', 12) + QStringList{"d"};
        QTRY_COMPARE(house.queues[kitchen], whole);
    }
    // What the user adds last plays first, as with single songs.
    void next() {
        House house;
        Client client(house);
        client.start(house, kitchen, "a");
        client.playback.enqueueSongs(songs('b', 25), true);
        client.playback.enqueueSongs(songs('c', 12), true);
        client.playback.enqueue(song("d"), true);
        const auto whole = QStringList{"a", "d"} + names('c', 12) + names('b', 25);
        QTRY_COMPARE(house.queues[kitchen], whole);
    }
    // A long list that fills the end of the queue does not hold up what plays next.
    void nextMeanwhile() {
        House house;
        Client client(house);
        client.start(house, kitchen, "a");
        house.asked.clear();
        house.busy = true;
        client.playback.enqueueSongs(songs('b', 25), false);
        client.playback.enqueueSongs(songs('c', 2), false);
        client.playback.enqueue(song("d"), true);
        QTRY_COMPARE(house.sent(), QStringList({"add kitchen b1-b10", "next kitchen d"}));
        settle(house);
        QCOMPARE(house.sent().size(), 2);
        house.letIn();
        const auto whole = QStringList{"a", "d"} + names('b', 25) + names('c', 2);
        QTRY_COMPARE(house.queues[kitchen], whole);
    }
    // The songs that a choice brings come before what the user adds afterwards. In a queue that was
    // empty, the first of them is there to be followed.
    void afterAChoice() {
        House house;
        Client client(house);
        house.busy = true;
        client.playback.playSongs(songs('a', 25));
        client.playback.enqueue(song("d"), false);
        client.playback.enqueueSongs(songs('e', 3), true);
        settle(house);
        QCOMPARE(house.sent(), QStringList{"replace kitchen a1"});
        house.letIn();
        const auto whole =
            QStringList{"a1"} + names('e', 3) + names('a', 25).sliced(1) + QStringList{"d"};
        QTRY_COMPARE(house.queues[kitchen], whole);

        // The same with an album, which the server knows whole.
        house.busy = true;
        client.playback.play("library://playlist/p");
        client.playback.enqueue(song("d"), false);
        settle(house);
        house.letIn();
        QTRY_COMPARE(house.queues[kitchen], QStringList({"p", "d"}));
        // A choice that the server refuses leaves the queue as it was.
        house.missing = "gone";
        client.playback.playSongs({song("gone"), song("f")});
        client.playback.enqueue(song("g"), false);
        QTRY_COMPARE(house.queues[kitchen], QStringList({"p", "d", "g"}));
        settle(house);
        QCOMPARE(house.queues[kitchen], QStringList({"p", "d", "g"}));
        // Songs that it does not find are missing, and the next list still comes.
        house.missing = "h1";
        client.playback.enqueueSongs(songs('h', 12), false);
        client.playback.enqueue(song("i"), false);
        QTRY_COMPARE(house.queues[kitchen], QStringList({"p", "d", "g", "h11", "h12", "i"}));
    }
    // What the user adds to an empty queue stays, even when a part of what they emptied comes late.
    void emptied() {
        House house;
        Client client(house);
        client.start(house, kitchen, "a");
        client.playback.enqueueSongs(songs('b', 5), false);
        QTRY_COMPARE(house.queues[kitchen].size(), 6);
        house.busy = true;
        client.playback.enqueueSongs(songs('c', 25), false);
        client.playback.enqueueSongs(songs('d', 25), false);
        settle(house);
        house.asked.clear();
        client.source.clearUpcoming();
        client.playback.enqueue(song("e"), false);
        client.playback.enqueue(song("f"), true);
        // The queue is empty at once, and the new songs wait for the late ones to leave.
        QTRY_COMPARE(house.queues[kitchen], QStringList{"a"});
        settle(house);
        QVERIFY(house.sent().isEmpty());
        house.letIn();
        QTRY_COMPARE(house.queues[kitchen], QStringList({"a", "f", "e"}));
        settle(house);
        QCOMPARE(house.queues[kitchen], QStringList({"a", "f", "e"}));

        // Without a late part, they only wait until the queue was read.
        house.asked.clear();
        client.source.clearUpcoming();
        client.playback.enqueue(song("g"), false);
        QTRY_COMPARE(house.queues[kitchen], QStringList({"a", "g"}));
        settle(house);
        QCOMPARE(house.queues[kitchen], QStringList({"a", "g"}));
        // Emptied again, the queue loses what was added in between.
        client.source.clearUpcoming();
        client.playback.enqueue(song("h"), false);
        client.source.clearUpcoming();
        client.playback.enqueue(song("i"), false);
        QTRY_COMPARE(house.queues[kitchen], QStringList({"a", "i"}));
        settle(house);
        QCOMPARE(house.queues[kitchen], QStringList({"a", "i"}));
        // What the user chose since then stays whole.
        client.source.clearUpcoming();
        client.playback.playSongs(songs('j', 12));
        QTRY_COMPARE(house.queues[kitchen], names('j', 12));
        settle(house);
        QCOMPARE(house.queues[kitchen], names('j', 12));
        // A choice that was still on its way keeps only its first song.
        house.busy = true;
        client.playback.playSongs(songs('k', 12));
        client.source.clearUpcoming();
        settle(house);
        house.letIn();
        QTRY_COMPARE(house.queues[kitchen], QStringList{"k1"});
        settle(house);
        QCOMPARE(house.queues[kitchen], QStringList{"k1"});
    }
    // The server refuses to tell what the queue holds, so nothing leaves it. The next songs still
    // join it.
    void refusedReading() {
        House house;
        Client client(house);
        client.start(house, kitchen, "a");
        house.busy = true;
        client.playback.enqueueSongs(songs('b', 5), false);
        settle(house);
        const auto answer = house.answers[activeQueue];
        house.answers[activeQueue] = [](const QJsonObject &) { return std::nullopt; };
        house.late = activeQueue;
        client.source.clearUpcoming();
        client.playback.enqueue(song("e"), false);
        settle(house);
        house.answers[activeQueue] = answer;
        house.letIn();
        QTRY_COMPARE(house.queues[kitchen], QStringList{"a"} + names('b', 5) + QStringList{"e"});
    }
    // An album takes the place of a queue that is still being emptied. It is emptied in turn.
    void emptiedTwice() {
        House house;
        Client client(house);
        client.start(house, kitchen, "a");
        house.late = activeQueue;
        client.source.clearUpcoming();
        client.playback.play("library://playlist/p");
        QTRY_COMPARE(house.queues[kitchen], QStringList{"p"});
        house.queues[kitchen] << "p2" << "p3";
        settle(house);
        client.source.clearUpcoming();
        client.playback.enqueue(song("e"), false);
        settle(house);
        house.letGo();
        QTRY_COMPARE(house.queues[kitchen], QStringList({"p", "e"}));
    }
    // Another client starts something. What was still to come stays out, and so does a list that
    // waited behind it. What the user adds to that music joins it.
    void anotherClient() {
        House house;
        Client client(house);
        client.start(house, kitchen, "a");
        const auto answer = house.answers[entries];
        // The part that follows the first look at the queue is on its way for a while.
        house.answers[entries] = [&](const QJsonObject &args) {
            house.busy = true;
            return answer(args);
        };
        client.playback.enqueueSongs(songs('b', 25), false);
        client.playback.enqueueSongs(songs('c', 12), false);
        QTRY_COMPARE(house.sent().last(), "add kitchen b11-b20");
        house.answers[entries] = answer;
        house.queues[kitchen] = QStringList{"x"};
        client.playback.enqueue(song("e"), false);
        settle(house);
        house.letIn();
        const auto theirs = QStringList{"x"} + names('b', 20).sliced(10) + QStringList{"e"};
        QTRY_COMPARE(house.queues[kitchen], theirs);
        settle(house);
        QCOMPARE(house.queues[kitchen], theirs);
        // A choice made during such a look is not mistaken for the queue that it replaced.
        house.late = entries;
        client.playback.enqueueSongs(songs('f', 12), false);
        QTRY_COMPARE(house.waiting.size(), 1);
        client.playback.playSongs(songs('g', 12));
        settle(house);
        house.letGo();
        QTRY_COMPARE(house.queues[kitchen], names('g', 12));
    }
    // An output plays the queue of its group. While the user chooses it again, the server has not
    // named that queue yet.
    void chosenAgain() {
        House house;
        house.groups[kitchen] = "house";
        Client client(house);
        client.start(house, "house", "a");
        house.busy = true;
        client.playback.enqueueSongs(songs('b', 5), false);
        client.playback.enqueueSongs(songs('c', 2), false);
        settle(house);
        house.late = activeQueue;
        client.playback.choose(kitchen);
        settle(house);
        house.letIn();
        QTRY_COMPARE(house.queues["house"], QStringList{"a"} + names('b', 5) + names('c', 2));
        QVERIFY(house.queues[kitchen].isEmpty());
    }
    // Each output has its own queue. What happens in one does not end the list of the other.
    void twoOutputs() {
        House house;
        Client client(house);
        client.select(garden);
        client.start(house, garden, "g");
        client.playback.enqueueSongs(songs('h', 3), false);
        QTRY_COMPARE(house.queues[garden].size(), 4);
        client.select(kitchen);
        client.start(house, kitchen, "a");
        house.busy = true;
        client.playback.enqueueSongs(songs('b', 25), false);
        settle(house);
        client.select(garden);
        client.source.clearUpcoming();
        QTRY_COMPARE(house.queues[garden], QStringList{"g"});
        client.playback.playSongs(songs('i', 12));
        settle(house);
        house.letIn();
        QTRY_COMPARE(house.queues[garden], names('i', 12));
        QTRY_COMPARE(house.queues[kitchen], QStringList{"a"} + names('b', 25));
    }
    // The user goes to another output before the queue is empty. What they added still joins it,
    // and the other queue stays as it is.
    void outputLeftMeanwhile() {
        House house;
        Client client(house);
        client.select(garden);
        client.start(house, garden, "g");
        client.playback.enqueueSongs(songs('h', 3), false);
        QTRY_COMPARE(house.queues[garden].size(), 4);
        client.select(kitchen);
        client.start(house, kitchen, "a");
        house.busy = true;
        client.playback.enqueueSongs(songs('b', 25), false);
        settle(house);
        client.source.clearUpcoming();
        client.playback.enqueue(song("c"), false);
        client.select(garden);
        settle(house);
        house.letIn();
        QTRY_COMPARE(house.queues[kitchen].last(), "c");
        client.select(kitchen);
        client.source.clearUpcoming();
        client.playback.enqueue(song("d"), false);
        client.playback.choose(garden);
        QTRY_COMPARE(house.queues[kitchen].last(), "d");
        settle(house);
        QCOMPARE(house.queues[garden], QStringList({"g", "h1", "h2", "h3"}));
    }
    // A lost connection ends every list, and nothing waits for them afterwards.
    void lostConnection() {
        House house;
        Client client(house);
        client.start(house, kitchen, "a");
        house.busy = true;
        client.playback.enqueueSongs(songs('b', 25), false);
        client.playback.enqueueSongs(songs('c', 25), false);
        settle(house);
        client.source.session.close();
        QTRY_VERIFY(!client.playback.canEnqueue());
        house.waiting.clear();
        house.letIn();
        house.asked.clear();
        client.open(house);
        client.playback.enqueue(song("d"), false);
        QTRY_COMPARE(house.sent(), QStringList{"add kitchen d"});
        settle(house);
        QCOMPARE(house.sent().size(), 1);
    }
};
QTEST_GUILESS_MAIN(JoiningTest)
#include "joining.moc"
