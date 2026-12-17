#include "discordipc.h"
#include <QCoreApplication>
#include <QFileInfo>
#include <QJsonDocument>
#include <QtEndian>
#include <sys/socket.h>
#include <unistd.h>

namespace {
constexpr int headerSize = 8;
constexpr int sockets = 10;
constexpr int closeFlushMs = 200;
// Discord closes the handshake with this code when the application identifier is unknown.
constexpr int invalidClientId = 4000;

// Checked on the open connection: a path in a shared folder can be replaced after discovery.
bool sameUser(qintptr descriptor) {
    ucred peer{};
    socklen_t size = sizeof peer;
    return getsockopt(int(descriptor), SOL_SOCKET, SO_PEERCRED, &peer, &size) == 0 &&
           peer.uid == getuid();
}
} // namespace

DiscordIpc::DiscordIpc(QStringList roots, Timing timing, QObject *parent)
    : QObject(parent), roots(std::move(roots)), timing(timing), delay(timing.firstRetryMs) {
    retry.setSingleShot(true);
    handshake.setSingleShot(true);
    connect(&retry, &QTimer::timeout, this, &DiscordIpc::attempt);
    connect(&handshake, &QTimer::timeout, this, &DiscordIpc::fail);
}

DiscordIpc::~DiscordIpc() {
    disconnect();
    close();
}

QStringList DiscordIpc::runtimeRoots() {
    QStringList result;
    for (const auto *variable : {"XDG_RUNTIME_DIR", "TMPDIR", "TMP", "TEMP"})
        if (const auto value = qEnvironmentVariable(variable); !value.isEmpty())
            result << value;
    result << "/tmp";
    result.removeDuplicates();
    return result;
}

QStringList DiscordIpc::endpoints(const QStringList &roots) {
    static const QStringList folders{"",
                                     "app/com.discordapp.Discord/",
                                     "app/com.discordapp.DiscordCanary/",
                                     "app/dev.vencord.Vesktop/",
                                     ".flatpak/dev.vencord.Vesktop/xdg-run/",
                                     "snap.discord/",
                                     "snap.discord-canary/"};
    QStringList found;
    for (const auto &root : roots)
        for (const auto &folder : folders)
            for (int i = 0; i < sockets; ++i) {
                const QString path = root + '/' + folder + "discord-ipc-" + QString::number(i);
                const QFileInfo info(path);
                // Another local account must not receive listening data through a shared folder.
                if (info.exists() && info.ownerId() == getuid())
                    found << path;
            }
    return found;
}

QByteArray DiscordIpc::frame(Opcode opcode, const QJsonObject &payload) {
    const auto body = QJsonDocument(payload).toJson(QJsonDocument::Compact);
    QByteArray bytes(headerSize, Qt::Uninitialized);
    qToLittleEndian<quint32>(quint32(opcode), bytes.data());
    qToLittleEndian<quint32>(quint32(body.size()), bytes.data() + 4);
    return bytes + body;
}

void DiscordIpc::open(const QString &id) {
    close();
    clientId = id;
    delay = timing.firstRetryMs;
    become(State::Connecting);
    retry.start(0);
}

void DiscordIpc::close() {
    retry.stop();
    if (current == State::Ready && socket) {
        // A client that already exited reports it while we write. That must not free the socket.
        socket->disconnect(this);
        setActivity({});
        socket->flush();
        if (socket->bytesToWrite() > 0)
            socket->waitForBytesWritten(closeFlushMs);
    }
    discard();
    candidates.clear();
    become(State::Closed);
}

void DiscordIpc::restart() {
    if (current == State::Closed || current == State::Rejected)
        return;
    discard();
    candidates.clear();
    become(State::Connecting);
    retry.start(timing.firstRetryMs);
}

void DiscordIpc::setActivity(const QJsonObject &activity) {
    if (current != State::Ready)
        return;
    QJsonObject args{{"pid", QCoreApplication::applicationPid()}};
    if (!activity.isEmpty())
        args["activity"] = activity;
    write(frame(Opcode::Frame,
                {{"cmd", "SET_ACTIVITY"}, {"args", args}, {"nonce", QString::number(++nonce)}}));
}

void DiscordIpc::attempt() {
    discard();
    if (candidates.isEmpty())
        candidates = endpoints(roots);
    if (candidates.isEmpty()) {
        fail();
        return;
    }
    const auto path = candidates.takeFirst();
    become(State::Connecting);
    socket = new QLocalSocket(this);
    connect(socket, &QLocalSocket::connected, this, [this] {
        if (!sameUser(socket->socketDescriptor())) {
            fail();
            return;
        }
        write(frame(Opcode::Handshake, {{"v", 1}, {"client_id", clientId}}));
    });
    connect(socket, &QLocalSocket::readyRead, this, &DiscordIpc::receive);
    connect(socket, &QLocalSocket::disconnected, this, &DiscordIpc::fail);
    connect(socket, &QLocalSocket::errorOccurred, this, &DiscordIpc::fail);
    handshake.start(timing.handshakeMs);
    socket->connectToServer(path);
}

void DiscordIpc::receive() {
    if (!socket)
        return;
    buffer += socket->readAll();
    while (socket && buffer.size() >= headerSize) {
        const auto opcode = qFromLittleEndian<quint32>(buffer.constData());
        const auto length = qFromLittleEndian<quint32>(buffer.constData() + 4);
        if (length > maximumPayload) {
            fail();
            return;
        }
        if (buffer.size() < headerSize + qsizetype(length))
            return;
        const auto payload = buffer.mid(headerSize, length);
        buffer.remove(0, headerSize + length);
        handle(Opcode(opcode), payload);
    }
}

void DiscordIpc::handle(Opcode opcode, const QByteArray &payload) {
    const auto message = QJsonDocument::fromJson(payload).object();
    switch (opcode) {
    case Opcode::Ping:
        write(frame(Opcode::Pong, message));
        break;
    case Opcode::Close:
        if (message["code"].toInt() == invalidClientId) {
            const auto reason = message["message"].toString();
            discard();
            candidates.clear();
            become(State::Rejected);
            emit refused(reason);
        } else
            fail();
        break;
    case Opcode::Frame:
        // The reply to the handshake also describes the account. Nothing of it is kept.
        if (message["evt"] == "READY") {
            handshake.stop();
            candidates.clear();
            delay = timing.firstRetryMs;
            become(State::Ready);
            emit ready();
        } else if (message["evt"] == "ERROR")
            emit refused(message["data"]["message"].toString());
        break;
    default:
        break;
    }
}

void DiscordIpc::write(const QByteArray &bytes) {
    if (socket)
        socket->write(bytes);
}

void DiscordIpc::fail() {
    const bool established = current == State::Ready;
    discard();
    if (current == State::Closed || current == State::Rejected)
        return;
    if (established)
        candidates.clear();
    if (!candidates.isEmpty()) {
        retry.start(0);
        return;
    }
    become(State::Unavailable);
    retry.start(delay);
    delay = qMin(delay * 2, timing.lastRetryMs);
}

void DiscordIpc::discard() {
    handshake.stop();
    buffer.clear();
    if (!socket)
        return;
    auto *old = socket.data();
    socket.clear();
    old->disconnect(this);
    old->abort();
    old->deleteLater();
}

void DiscordIpc::become(State next) {
    if (current == next)
        return;
    current = next;
    emit stateChanged();
}
