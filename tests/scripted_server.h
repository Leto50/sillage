#pragma once
#include "mauri.h"
#include "musicassistant.h"
#include "playback.h"
#include <QJsonDocument>
#include <QSignalSpy>
#include <QTest>
#include <QWebSocket>
#include <QWebSocketServer>
#include <optional>

// A Music Assistant server for the suites of its adapter, with synthetic names and IDs.
inline const QString service = "apple_music--a";

inline QJsonObject copyOf(const QString &id, const QString &url = {}) {
    return {{"provider_domain", "apple_music"},
            {"provider_instance", service},
            {"item_id", id},
            {"available", true},
            {"url", url}};
}
inline QJsonObject item(const QString &provider, const QString &kind, const QString &id,
                        const QString &name, QJsonObject extra = {}) {
    QJsonObject all{{"provider", provider},
                    {"item_id", id},
                    {"name", name},
                    {"media_type", kind},
                    {"uri", mediaUri(provider, kind, id)}};
    for (auto it = extra.begin(); it != extra.end(); ++it)
        all[it.key()] = it.value();
    return all;
}
inline QStringList keys(const QList<Media> &rows) {
    QStringList all;
    for (const auto &row : rows)
        all << row.key;
    return all;
}

// A server that answers from a table, and keeps some answers back.
class Server : public QWebSocketServer {
  public:
    using Answer = std::function<std::optional<QJsonValue>(const QJsonObject &)>;
    Server() : QWebSocketServer("test", NonSecureMode) {
        if (!listen(QHostAddress::LocalHost))
            qFatal("No port for the test server");
        connect(this, &QWebSocketServer::newConnection, this, [this] {
            socket = nextPendingConnection();
            socket->setParent(this);
            socket->sendTextMessage(
                QJsonDocument(QJsonObject{{"schema_version", schema}}).toJson());
            connect(socket, &QWebSocket::textMessageReceived, this, &Server::receive);
        });
    }
    QUrl url() const { return QUrl("http://127.0.0.1:" + QString::number(serverPort())); }
    // Newer servers sort playlists.
    int schema = 65;
    QHash<QString, Answer> answers;
    // Items by address, for music/item_by_uri.
    QHash<QString, QJsonObject> records;
    // The songs of albums, by address.
    QHash<QString, QJsonArray> albums;
    QList<std::pair<QString, QJsonObject>> asked;
    // Answers about this place, or to this command, wait for letGo().
    QString late;
    QList<QJsonObject> waiting;
    void letGo() {
        late.clear();
        for (const auto &answer : std::exchange(waiting, {}))
            socket->sendTextMessage(QJsonDocument(answer).toJson());
    }
    QList<QJsonObject> of(const QString &command) const {
        QList<QJsonObject> found;
        for (const auto &[name, args] : asked)
            if (name == command)
                found << args;
        return found;
    }

  private:
    QWebSocket *socket = nullptr;
    void receive(const QString &message) {
        const auto request = QJsonDocument::fromJson(message.toUtf8()).object();
        const auto command = request["command"].toString();
        const auto args = request["args"].toObject();
        asked.append({command, args});
        QJsonObject response{{"message_id", request["message_id"]}};
        const auto place = args.contains("uri") ? parseMediaUri(args["uri"].toString()).provider
                                                : args["provider_instance_id_or_domain"].toString();
        std::optional<QJsonValue> result = QJsonValue(QJsonArray{});
        if (command == "auth")
            result = QJsonObject{{"user", QJsonObject{{"role", "user"}}}};
        else if (answers.contains(command))
            result = answers[command](args);
        else if (command == "music/item_by_uri") {
            const auto uri = args["uri"].toString();
            result = records.contains(uri) ? std::optional<QJsonValue>(records[uri]) : std::nullopt;
        } else if (command == "music/albums/album_tracks") {
            const auto uri = mediaUri(place, "album", args["item_id"].toString());
            result = albums.contains(uri) ? std::optional<QJsonValue>(albums[uri]) : std::nullopt;
        }
        if (result)
            response["result"] = *result;
        else
            response["error_code"] = 1;
        if (!late.isEmpty() && (place == late || command == late))
            waiting << response;
        else
            socket->sendTextMessage(QJsonDocument(response).toJson());
    }
};
