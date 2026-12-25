#include "session.h"
#include "tls.h"
#include <QJsonDocument>
#include <QLocale>
#include <QSslConfiguration>

Session::Session() {
    retry.setSingleShot(true);
    deadline.setSingleShot(true);
    connect(&retry, &QTimer::timeout, this, &Session::start);
    connect(&deadline, &QTimer::timeout, this, [this] { socket.abort(); });
    connect(&socket, &QWebSocket::textMessageReceived, this, &Session::receive);
    connect(&socket, &QWebSocket::sslErrors, this, [this](const QList<QSslError> &errors) {
        const auto cert = socket.sslConfiguration().peerCertificate();
        const bool eligible = Trust::eligible(errors) && !cert.isNull();
        if (eligible && Trust::accepted(base, cert)) {
            socket.ignoreSslErrors(errors);
            return;
        }
        enabled = false;
        retry.stop();
        deadline.stop();
        if (eligible) {
            pendingCert = cert;
        } else {
            secret.clear();
            tlsFailure = "Certificat HTTPS invalide pour " + base.host();
            for (auto &error : errors)
                if (!Trust::eligible({error})) {
                    tlsFailure += " · " + error.errorString();
                    break;
                }
        }
    });
    connect(&socket, &QWebSocket::errorOccurred, this, [this](auto) {
        if (enabled && socket.state() == QAbstractSocket::UnconnectedState && !retry.isActive()) {
            deadline.stop();
            emit error("Serveur inaccessible · nouvelle tentative");
            retry.start(delay);
        }
    });
    connect(&socket, &QWebSocket::disconnected, this, [this] {
        deadline.stop();
        pending.clear();
        online = false;
        role.clear();
        user.clear();
        playerFilter.clear();
        shownRows.clear();
        hiddenRows.clear();
        emit lost();
        if (!pendingCert.isNull()) {
            emit certificateRequested(
                {{"origin", Trust::origin(base)},
                 {"issuer", pendingCert.issuerInfo(QSslCertificate::CommonName).join(", ")},
                 {"expires",
                  QLocale().toString(pendingCert.expiryDate().toLocalTime(), QLocale::ShortFormat)},
                 {"fingerprint", Trust::fingerprint(pendingCert)},
                 {"changed", Trust::hasDecision(base)}});
            return;
        }
        if (!tlsFailure.isEmpty())
            emit error(tlsFailure);
        if (enabled) {
            emit error("Connexion interrompue · nouvel essai dans " +
                       QString::number(delay / 1000) + " s");
            retry.start(delay);
            delay = qMin(delay * 2, 30000);
        }
    });
}
Session::~Session() {
    // The socket says that it closes while it is destroyed, after most of this object is gone.
    socket.disconnect(this);
}
void Session::close() {
    enabled = false;
    tlsFailure.clear();
    pendingCert.clear();
    retry.stop();
    deadline.stop();
    socket.abort();
    pending.clear();
    online = false;
    role.clear();
    user.clear();
    playerFilter.clear();
    shownRows.clear();
    hiddenRows.clear();
    secret.clear();
}
void Session::open(QUrl url, QString token) {
    close();
    base = url;
    internalUrl = QUrl();
    secret = token;
    enabled = true;
    delay = 1000;
    start();
}
void Session::start() {
    auto url = base;
    url.setScheme(base.scheme() == "https" ? "wss" : "ws");
    url.setPath(base.path() + "/ws");
    greeting = true;
    deadline.start(15000);
    socket.ignoreSslErrors(QList<QSslError>{});
    socket.open(url);
}
void Session::decideCertificate(bool accept, bool remember) {
    if (pendingCert.isNull())
        return;
    if (!accept)
        return reject("Certificat refusé · connexion annulée");
    Trust::accept(base, pendingCert, remember);
    pendingCert.clear();
    enabled = true;
    start();
}
void Session::reject(QString reason) {
    close();
    emit error(reason);
}
void Session::request(QString command, QJsonObject args, Callback done,
                      std::function<void()> failed, bool patient) {
    if (!online && command != "auth")
        return;
    auto id = QString::number(++serial);
    pending.insert(id, {std::move(done), std::move(failed), {}, command});
    socket.sendTextMessage(
        QJsonDocument(QJsonObject{{"message_id", id}, {"command", command}, {"args", args}})
            .toJson(QJsonDocument::Compact));
    QTimer::singleShot(30000, this, [this, id, patient] {
        if (patient) {
            if (auto late = pending.take(id); late.failed)
                late.failed();
            return;
        }
        if (pending.remove(id)) {
            emit error("Le serveur ne répond plus");
            socket.abort();
        }
    });
}
void Session::receive(QString text) {
    const auto obj = QJsonDocument::fromJson(text.toUtf8()).object();
    if (greeting) {
        greeting = false;
        schema = obj["schema_version"].toInt();
        if (schema < 65 || obj["min_supported_schema_version"].toInt() > 65)
            return reject("Serveur incompatible · schéma 65 requis");
        internalUrl = QUrl(obj["internal_url"].toString());
        request("auth", {{"token", secret}}, [this](QJsonValue auth) {
            role = auth["user"]["role"].toString();
            user = auth["user"]["user_id"].toString();
            for (QJsonValue id : auth["user"]["player_filter"].toArray())
                playerFilter.insert(id.toString());
            const auto rows = auth["user"]["preferences"]["discover.rows"];
            for (QJsonValue uri : rows["shown"].toArray())
                shownRows.insert(uri.toString());
            for (QJsonValue uri : rows["hidden"].toArray())
                hiddenRows.insert(uri.toString());
            deadline.stop();
            online = true;
            delay = 1000;
            emit ready();
        });
        return;
    }
    if (obj.contains("event")) {
        if (online)
            emit event(obj["event"].toString(), obj["object_id"].toString(), obj["data"]);
        return;
    }
    auto it = pending.find(obj["message_id"].toString());
    if (it == pending.end())
        return;
    if (obj.contains("error_code")) {
        const auto command = it->command;
        auto failed = std::move(it->failed);
        pending.erase(it);
        if (failed)
            failed();
        if (command == "auth")
            return reject("Authentification refusée · vérifiez le jeton");
        emit commandRejected(command, obj["details"].toString("Commande refusée par le serveur"));
        return;
    }
    QJsonValue result = obj["result"];
    if (obj["partial"].toBool() || !it->parts.isEmpty()) {
        for (const auto &item : obj["result"].toArray())
            it->parts.append(item);
        if (obj["partial"].toBool())
            return;
        result = it->parts;
    }
    auto done = std::move(it->done);
    pending.erase(it);
    if (done)
        done(result);
}
