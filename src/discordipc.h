#pragma once
#include <QByteArray>
#include <QJsonObject>
#include <QLocalSocket>
#include <QObject>
#include <QPointer>
#include <QStringList>
#include <QTimer>

// Minimal client of the local RPC socket of the Discord desktop application. A frame is a
// little-endian opcode and length followed by a JSON payload. Every step is asynchronous.
class DiscordIpc : public QObject {
    Q_OBJECT
  public:
    enum class State { Closed, Unavailable, Connecting, Ready, Rejected };
    enum class Opcode : quint32 { Handshake, Frame, Close, Ping, Pong };
    struct Timing {
        int firstRetryMs = 1000;
        int lastRetryMs = 60000;
        int handshakeMs = 5000;
    };
    static constexpr int maximumPayload = 256 * 1024;

    // Empty roots disable discovery, so nothing is ever contacted.
    DiscordIpc(QStringList roots, Timing timing, QObject *parent = nullptr);
    ~DiscordIpc() override;

    // Runtime directories that may hold a Discord socket, in the order Discord documents them.
    static QStringList runtimeRoots();
    // Sockets owned by this user below the given roots, native installations before sandboxes.
    static QStringList endpoints(const QStringList &roots);
    static QByteArray frame(Opcode opcode, const QJsonObject &payload);

    void open(const QString &clientId);
    // Clears the activity and drops the connection without scheduling another attempt.
    void close();
    // Drops the connection, which makes Discord forget the activity, then connects again.
    void restart();
    // An empty activity clears the presence of this process only.
    void setActivity(const QJsonObject &activity);
    State state() const { return current; }

  signals:
    void stateChanged();
    void ready();
    // Discord refused a command or the application identifier.
    void refused(const QString &message);

  private:
    void attempt();
    void receive();
    void handle(Opcode opcode, const QByteArray &payload);
    void write(const QByteArray &bytes);
    void fail();
    void discard();
    void become(State next);

    const QStringList roots;
    const Timing timing;
    QString clientId;
    QStringList candidates;
    QPointer<QLocalSocket> socket;
    QByteArray buffer;
    QTimer retry, handshake;
    State current = State::Closed;
    int delay;
    quint64 nonce = 0;
};
