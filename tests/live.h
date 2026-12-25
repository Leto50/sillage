#pragma once
#include "musicassistant.h"
#include "playback.h"
#include <QFile>
#include <QTest>
#include <optional>

// Sillage and another client of an isolated Music Assistant server, for the opt-in cases. They use
// a disposable output, whose queue they replace. SILLAGE_TEST_QUEUE_OUTPUT, SILLAGE_TEST_URL and
// the token on standard input name them.
class Live {
  public:
    const QString output = qEnvironmentVariable("SILLAGE_TEST_QUEUE_OUTPUT");
    const QUrl url{qEnvironmentVariable("SILLAGE_TEST_URL")};
    QString token, queue;
    MusicAssistant ma, other;
    Playback playback{ma};
    void open() {
        QFile input;
        QVERIFY(input.open(stdin, QIODevice::ReadOnly));
        token = QString::fromUtf8(input.readAll()).trimmed();
        for (auto *client : {&other, &ma})
            client->session.open(url, token);
        QTRY_VERIFY(ma.session.online && other.session.online);
        ma.settings.choose(output);
        QTRY_COMPARE(playback.device.id, output);
        queue =
            ask("player_queues/get_active_queue", {{"player_id", output}})["queue_id"].toString();
        goesOn(false);
    }
    // Whether the server adds songs of its own to a queue that is nearly over. No case expects it
    // unless it asks for it.
    void goesOn(bool on) {
        ask("player_queues/autoplay", {{"queue_id", queue}, {"autoplay_enabled", on}});
    }
    // The other client reads what the server holds, and edits the queue behind our back.
    QJsonValue ask(const QString &command, const QJsonObject &args) {
        std::optional<QJsonValue> answer;
        other.session.request(command, args, [&](QJsonValue data) { answer = data; });
        [&] { QTRY_VERIFY_WITH_TIMEOUT(answer, 15000); }();
        return answer.value_or(QJsonValue());
    }
    // The songs of the queue by address or by name, in the order in which they play.
    QStringList held(const QString &field = "uri") {
        QStringList songs;
        for (const QJsonValue &item :
             ask("player_queues/items", {{"queue_id", queue}, {"limit", 200}, {"offset", 0}})
                 .toArray())
            songs << item["media_item"][field].toString();
        return songs;
    }
    // The addresses of the song that is heard.
    QStringList heard() const {
        const auto &song = playback.time.current;
        return playback.time.state == Transport::Playing ? QStringList{song.key} + song.aliases
                                                         : QStringList();
    }
};
