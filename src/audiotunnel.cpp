#include "audiotunnel.h"
#include "tls.h"
#include <QNetworkProxy>
#include <QSettings>
#include <QSslSocket>
#include <QTimer>
#include <QUuid>

namespace {
constexpr int bufferSize = 128 * 1024;

// Build a fresh request upstream. Only the CLI's WebSocket challenge crosses
// the loopback boundary, never its local Host, Origin or private route.
QByteArray challenge(const QByteArray &request, const QByteArray &route) {
    if (!request.startsWith("GET " + route + " HTTP/1.1\r\n") || !request.endsWith("\r\n\r\n"))
        return {};
    const QByteArray name = "sec-websocket-key:";
    for (const auto &line : request.split('\n')) {
        if (!line.toLower().startsWith(name))
            continue;
        auto key = line.mid(name.size()).trimmed();
        auto decoded = QByteArray::fromBase64(key);
        if (decoded.size() == 16 && decoded.toBase64() == key)
            return key;
    }
    return {};
}

// Limit queued audio when either side stalls, including ciphertext pending on TLS.
void forward(QTcpSocket *from, QTcpSocket *to) {
    auto pump = [from, to] {
        if (!from->isOpen() || !to->isOpen())
            return;
        auto room = bufferSize - to->bytesToWrite();
        if (auto tls = qobject_cast<QSslSocket *>(to))
            room -= tls->encryptedBytesToWrite();
        if (room > 0 && from->bytesAvailable())
            to->write(from->read(room));
    };
    QObject::connect(from, &QTcpSocket::readyRead, to, pump);
    QObject::connect(to, &QTcpSocket::bytesWritten, from, pump);
    if (auto tls = qobject_cast<QSslSocket *>(to))
        QObject::connect(tls, &QSslSocket::encryptedBytesWritten, from, pump);
    pump();
}
} // namespace

AudioTunnel::AudioTunnel(QObject *parent) : QTcpServer(parent) {
    setProxy(QNetworkProxy::NoProxy);
    connect(this, &QTcpServer::newConnection, this, &AudioTunnel::acceptPlayer);
}

QString AudioTunnel::start(const QUrl &endpoint) {
    target = endpoint;
    route = "/" + QUuid::createUuid().toByteArray(QUuid::Id128);
    if (!listen(QHostAddress::LocalHost))
        return {};
    return "ws://127.0.0.1:" + QString::number(serverPort()) + QString::fromLatin1(route);
}

void AudioTunnel::stop() {
    close();
    if (client)
        client->abort();
}

void AudioTunnel::acceptPlayer() {
    auto socket = nextPendingConnection();
    if (client) {
        socket->deleteLater();
        return;
    }
    client = socket;
    socket->setReadBufferSize(bufferSize);
    connect(socket, &QTcpSocket::disconnected, this, [this, socket] {
        client = nullptr;
        socket->deleteLater();
    });
    auto deadline = new QTimer(socket);
    deadline->setSingleShot(true);
    connect(deadline, &QTimer::timeout, socket, &QTcpSocket::abort);
    deadline->start(2000);
    connect(socket, &QTcpSocket::readyRead, deadline, [this, socket, deadline] {
        auto request = socket->peek(8192);
        if (!request.contains("\r\n\r\n")) {
            if (request.size() == 8192)
                socket->abort();
            return;
        }
        // Only the private CLI configuration contains this per-run path.
        const auto key = challenge(request, route);
        if (key.isEmpty()) {
            socket->abort();
            return;
        }
        deadline->stop();
        socket->disconnect(deadline);
        socket->read(request.size());
        dial(key);
    });
}

void AudioTunnel::dial(QByteArray key) {
    auto local = client;
    auto tls = new QSslSocket(local);
    tls->setReadBufferSize(bufferSize);
    tls->setPeerVerifyMode(QSslSocket::VerifyPeer);
    auto active = [this, local] { return local == client; };
    const auto pin =
        QSettings().value("audioPins/" + QUrl::toPercentEncoding(Trust::origin(target))).toString();
    connect(tls, &QSslSocket::sslErrors, local, [tls, pin](const auto &errors) {
        if (!pin.isEmpty() && Trust::eligible(errors) &&
            Trust::fingerprint(tls->peerCertificate()) == pin)
            tls->ignoreSslErrors(errors);
    });
    connect(tls, &QSslSocket::errorOccurred, local, [this, active, local](auto error) {
        if (!active())
            return;
        if (error == QAbstractSocket::SslHandshakeFailedError)
            emit failed("TLS Sendspin · vérifiez le nom du serveur, la validité du certificat et "
                        "son autorité.");
        else
            local->abort(); // Let Sendspin retry transient network failures.
    });
    connect(tls, &QSslSocket::disconnected, local, &QTcpSocket::abort);
    connect(tls, &QSslSocket::encrypted, local, [this, tls, active, key, pin] {
        if (!active())
            return;
        if (!pin.isEmpty() && Trust::fingerprint(tls->peerCertificate()) != pin) {
            emit failed("TLS Sendspin · vérifiez la nouvelle empreinte du certificat.");
            return;
        }
        auto path = target.path(QUrl::FullyEncoded).toLatin1();
        auto host = target.authority(QUrl::FullyEncoded).toLatin1();
        tls->write("GET " + (path.isEmpty() ? QByteArray("/") : path) +
                   " HTTP/1.1\r\nHost: " + host +
                   "\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Version: "
                   "13\r\nSec-WebSocket-Key: " +
                   key + "\r\n\r\n");
    });
    auto upgrade = new QObject(tls);
    connect(tls, &QSslSocket::readyRead, upgrade, [this, tls, local, active, upgrade] {
        if (!active())
            return;
        auto header = tls->peek(16384);
        if (!header.contains("\r\n\r\n") && header.size() < 16384)
            return;
        // Never expose redirects (including ws://) to the CLI.
        if (!header.startsWith("HTTP/1.1 101 ") || !header.contains("\r\n\r\n")) {
            emit failed(
                "Sendspin · vérifiez le chemin WSS et la prise en charge WebSocket du proxy.");
            return;
        }
        tls->disconnect(upgrade);
        forward(local, tls);
        forward(tls, local);
    });
    tls->connectToHostEncrypted(target.host(), target.port(443));
}
