#include "masession.h"
#include "tls.h"
#include <QCoreApplication>
#include <QHostInfo>
#include <QNetworkInterface>
#include <QStandardPaths>
static QString config() {
    return QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation);
}
MaSession::MaSession() {
    connect(&transport, &Session::certificateRequested, this, [this](QVariantMap details) {
        connection = Connection::Attention;
        status = "Certificat à vérifier";
        emit changed();
        emit certificateRequested(details);
    });
    connect(&transport, &Session::ready, this, [this] {
        connection = Connection::Ready;
        status = "Connecté";
        if (!address().isEmpty() && settings.value("localPlayback", true).toBool())
            useLocal();
        else
            emit outputRequested(settings.value("output").toString());
        emit changed();
        if (!toSave.isEmpty())
            vault("store");
        else if (clearAfterLogin)
            vault("clear");
        clearAfterLogin = false;
    });
    connect(&transport, &Session::lost, this, [this] {
        routes.clear();
        connection = Connection::Offline;
        status = "Hors ligne";
        emit changed();
    });
    connect(&transport, &Session::error, this, [this](QString msg) {
        emit failure({ErrorKind::Connection, msg});
        if (!connected()) {
            connection = Connection::Failed;
            status = msg;
            emit changed();
        }
    });
    connect(&transport, &Session::commandRejected, this, [this](QString command, QString message) {
        emit failure(
            {command.startsWith("music/") ? ErrorKind::Catalog : ErrorKind::Playback, message});
    });
    connect(&daemon, &QProcess::stateChanged, this, &MaSession::changed);
    connect(&daemon, &QProcess::readyReadStandardError, this, [this] {
        // Sendspin 9.1 announces its public peer ID before connecting. Never
        // select by display name, which can be duplicated or renamed in MA.
        while (daemon.canReadLine()) {
            const auto line = daemon.readLine();
            const QByteArray marker = "Starting Sendspin daemon: ";
            const auto index = line.indexOf(marker);
            if (index < 0)
                continue;
            peerId = QString::fromUtf8(line.mid(index + marker.size()).trimmed());
            if (localWanted)
                resolveLocal();
        }
    });
    daemon.setReadChannel(QProcess::StandardError);
    connect(&daemon, &QProcess::errorOccurred, this, [this] {
        if (!localWanted)
            return;
        emit localStopped();
        emit failure(
            {ErrorKind::LocalAudio, "Impossible de démarrer Sendspin · vérifiez son installation"});
    });
    connect(&daemon, &QProcess::finished, this, [this](int code) {
        peerId.clear();
        if (localWanted)
            emit localStopped();
        if (code && localWanted)
            emit failure({ErrorKind::LocalAudio,
                          "Sendspin arrêté · vérifiez la sortie audio et le serveur"});
    });
    daemon.setStandardOutputFile(QProcess::nullDevice());
}
MaSession::~MaSession() {
    if (local()) {
        daemon.terminate();
        if (!daemon.waitForFinished(1500))
            daemon.kill();
    }
}
void MaSession::vault(QString action) {
    auto proc = new QProcess(this);
    auto version = generation;
    QStringList args{action};
    if (action == "store")
        args << "--label=Sillage · Music Assistant";
    args << "application" << "sillage" << "server" << address();
    connect(proc, &QProcess::errorOccurred, this, [this, proc](auto err) {
        if (err == QProcess::FailedToStart) {
            emit failure(
                {ErrorKind::Configuration, "secret-tool indisponible · jeton non enregistré"});
            proc->deleteLater();
        }
    });
    connect(proc, &QProcess::finished, this, [=, this](int code) {
        proc->deleteLater();
        if (version != generation)
            return;
        if (action == "lookup") {
            auto token = QString::fromUtf8(proc->readAllStandardOutput()).trimmed();
            if (!code && !token.isEmpty()) {
                login(address(), token, false);
                clearAfterLogin = false;
            } else {
                connection = Connection::Attention;
                status = "Jeton requis";
                emit changed();
            }
        } else if (code && action == "store")
            emit failure({ErrorKind::Configuration, "Le trousseau n’a pas enregistré le jeton"});
    });
    proc->start("secret-tool", args);
    if (action == "store") {
        proc->write(toSave.toUtf8());
        toSave.clear();
    }
    proc->closeWriteChannel();
}
void MaSession::restore() {
    if (!address().isEmpty())
        vault("lookup");
}
void MaSession::login(QString server, QString token, bool save) {
    QUrl url(server.trimmed(), QUrl::StrictMode);
    if (!url.isValid() || url.host().isEmpty() || !url.userInfo().isEmpty() || url.hasQuery() ||
        url.hasFragment() || !QStringList{"http", "https"}.contains(url.scheme()) ||
        token.trimmed().isEmpty()) {
        emit failure({ErrorKind::Configuration, "Indiquez une URL HTTP(S) et un jeton"});
        return;
    }
    url = url.adjusted(QUrl::StripTrailingSlash);
    ++generation;
    if (address() != url.toString()) {
        settings.remove("output");
        settings.remove("audioUrl");
        settings.remove("localPlayback");
        localWanted = false;
        if (local())
            daemon.terminate();
    }
    settings.setValue("server", url.toString());

    clearAfterLogin = !save;
    toSave = save ? token.trimmed() : QString();
    transport.open(url, token.trimmed());
    connection = Connection::Connecting;
    status = "Connexion…";
    emit changed();
}
bool MaSession::trusted() const {
    return Trust::hasDecision(QUrl(address()));
}
void MaSession::decideCertificate(bool accept, bool remember) {
    if (!accept)
        toSave.clear();
    else {
        connection = Connection::Connecting;
        status = "Connexion…";
    }
    transport.decideCertificate(accept, remember);
    emit changed();
}
void MaSession::forgetCertificate() {
    Trust::forget(QUrl(address()));
    transport.close();
    toSave.clear();
    connection = Connection::Offline;
    status = "Autorisation retirée";
    emit changed();
}
void MaSession::logout() {
    localWanted = false;
    settings.remove("localPlayback");
    Trust::forget(QUrl(address()));
    ++generation;
    if (!address().isEmpty())
        vault("clear");
    if (local())
        daemon.terminate();
    toSave.clear();
    transport.close();
    settings.remove("server");
    settings.remove("output");
    settings.remove("audioUrl");
    connection = Connection::Offline;
    status = "Hors ligne";
    emit changed();
}
void MaSession::choose(QString id) {
    localWanted = false;
    settings.setValue("localPlayback", false);
    if (local())
        daemon.terminate();
    settings.setValue("output", id);
    emit outputRequested(id);
}
void MaSession::useLocal() {
    if (!connected())
        return;
    if (local()) {
        if (!localWanted)
            return;
        emit localStarting();
        resolveLocal();
        return;
    }
    launchLocal(audioUrl());
}
void MaSession::toggleLocal(QString url) {
    if (!connected() && !local())
        return;
    if (local()) {
        localWanted = false;
        settings.setValue("localPlayback", false);
        settings.remove("output");
        emit localStopped();
        daemon.terminate();
        return;
    }
    launchLocal(url);
}
void MaSession::launchLocal(QString url) {
    QUrl endpoint(url);
    if (!endpoint.isValid() || endpoint.host().isEmpty() || !endpoint.userInfo().isEmpty() ||
        endpoint.hasFragment() || endpoint.hasQuery() ||
        !QStringList{"ws", "wss"}.contains(endpoint.scheme())) {
        emit failure({ErrorKind::LocalAudio, "Adresse Sendspin invalide"});
        return;
    }
    if (url != defaultAudioUrl(QUrl(address()), transport.internalUrl))
        settings.setValue("audioUrl", endpoint.toString());
    else
        settings.remove("audioUrl");
    settings.setValue("localPlayback", true);
    settings.remove("output");
    localWanted = true;
    emit localStarting();
    auto program = QStandardPaths::findExecutable("sendspin");
    if (program.isEmpty())
        program = QCoreApplication::applicationDirPath() + "/runtime/audio/bin/sendspin";
    daemon.start(program,
                 {"daemon", "--disable-mpris", "--hardware-volume", "false", "--settings-dir",
                  config() + "/sendspin", "--name", "Sillage · " + QHostInfo::localHostName(),
                  "--log-level", "INFO", "--url", endpoint.toString()});
}

QString MaSession::defaultAudioUrl(QUrl base, QUrl internal) {
    // Loopback reverse proxies often expose only the control API. Use the
    // advertised LAN address only when it belongs to this very computer.
    const auto host = base.host();
    const QHostAddress advertised(internal.host());
    if ((host == "localhost" || host.endsWith(".localhost") || QHostAddress(host).isLoopback()) &&
        !advertised.isNull() && QNetworkInterface::allAddresses().contains(advertised))
        base = internal;
    if (base.host().isEmpty())
        return {};
    QUrl audio;
    audio.setScheme("ws");
    audio.setHost(base.host());
    audio.setPort(8927);
    audio.setPath("/sendspin");
    return audio.toString();
}

void MaSession::updateRoutes(QHash<QString, QString> updated) {
    routes = std::move(updated);
    resolveLocal();
}
void MaSession::resolveLocal() {
    if (localWanted && !peerId.isEmpty() && connected())
        emit localResolved(routes.value(peerId, peerId));
}
