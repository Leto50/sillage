#include "system.h"
#include "tls.h"
#include <QColor>
#include <QCoreApplication>
#include <QDir>
#include <QHostInfo>
#include <QJsonDocument>
#include <QNetworkInterface>
#include <QStandardPaths>
static QString config() {
    return QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation);
}
System::System(MusicAssistant &ma, Playback &controller) : ma(ma), playback(controller) {
    reload();
    connect(&ma.session, &Session::certificateRequested, this, [this](QVariantMap details) {
        status = "Certificat à vérifier";
        emit changed();
        emit certificateRequested(details);
    });
    connect(&ma.session, &Session::ready, this, [this] {
        status = "Connecté";
        if (!address().isEmpty() && settings.value("localPlayback", true).toBool())
            useLocal();
        else
            playback.select(settings.value("output").toString());
        emit changed();
        if (!toSave.isEmpty())
            vault("store");
        else if (clearAfterLogin)
            vault("clear");
        clearAfterLogin = false;
    });
    connect(&ma.session, &Session::lost, this, [this] {
        playback.cancelLocal();
        status = "Hors ligne";
        emit changed();
    });
    connect(&ma.session, &Session::error, this, [this](QString msg) {
        if (!connected()) {
            status = msg;
            emit changed();
        }
    });
    connect(&daemon, &QProcess::stateChanged, this, &System::changed);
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
                playback.identifyLocal(peerId);
        }
    });
    daemon.setReadChannel(QProcess::StandardError);
    connect(&daemon, &QProcess::errorOccurred, this, [this] {
        if (!localWanted)
            return;
        playback.cancelLocal();
        emit warning("Impossible de démarrer Sendspin · vérifiez son installation");
    });
    connect(&daemon, &QProcess::finished, this, [this](int code) {
        peerId.clear();
        if (localWanted)
            playback.cancelLocal();
        if (code && localWanted)
            emit warning("Sendspin arrêté · vérifiez la sortie audio et le serveur");
    });
    daemon.setStandardOutputFile(QProcess::nullDevice());
}
System::~System() {
    if (local()) {
        daemon.terminate();
        if (!daemon.waitForFinished(1500))
            daemon.kill();
    }
}
void System::reload() {
    QFile file(config() + "/theme.json");
    theme.clear();
    if (file.open(QIODevice::ReadOnly)) {
        auto doc = QJsonDocument::fromJson(file.read(65536));
        if (!doc.isObject())
            emit warning("Fichier theme.json invalide");
        else {
            auto obj = doc.object();
            for (auto key : {"background", "sidebar", "surface", "hover", "border", "text",
                             "secondary", "accent", "onAccent"}) {
                auto value = obj.value(key).toString();
                if (QColor::isValidColorName(value))
                    theme[key] = value;
            }
            if (obj["font"].isString())
                theme["font"] = obj["font"].toString();
            auto number = [&](QString key, int low, int high) {
                if (obj[key].isDouble())
                    theme[key] = qBound(low, obj[key].toInt(), high);
            };
            number("duration", 0, 500);
            number("radius", 0, 24);
            number("size", 11, 18);
            number("spacing", 5, 12);
            number("sidebarWidth", 185, 260);
        }
    }
    emit themeChanged();
}
void System::vault(QString action) {
    auto proc = new QProcess(this);
    auto version = generation;
    QStringList args{action};
    if (action == "store")
        args << "--label=Sillage · Music Assistant";
    args << "application" << "sillage" << "server" << address();
    connect(proc, &QProcess::errorOccurred, this, [this, proc](auto err) {
        if (err == QProcess::FailedToStart) {
            emit warning("secret-tool indisponible · jeton non enregistré");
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
                status = "Jeton requis";
                emit changed();
            }
        } else if (code && action == "store")
            emit warning("Le trousseau n’a pas enregistré le jeton");
    });
    proc->start("secret-tool", args);
    if (action == "store") {
        proc->write(toSave.toUtf8());
        toSave.clear();
    }
    proc->closeWriteChannel();
}
void System::restore() {
    if (!address().isEmpty())
        vault("lookup");
}
void System::login(QString server, QString token, bool save) {
    QUrl url(server.trimmed(), QUrl::StrictMode);
    if (!url.isValid() || url.host().isEmpty() || !url.userInfo().isEmpty() || url.hasQuery() ||
        url.hasFragment() || !QStringList{"http", "https"}.contains(url.scheme()) ||
        token.trimmed().isEmpty()) {
        emit warning("Indiquez une URL HTTP(S) et un jeton");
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
    ma.session.open(url, token.trimmed());
    status = "Connexion…";
    emit changed();
}
bool System::trusted() const {
    return Trust::hasDecision(QUrl(address()));
}
void System::decideCertificate(bool accept, bool remember) {
    if (!accept)
        toSave.clear();
    else
        status = "Connexion…";
    ma.session.decideCertificate(accept, remember);
    emit changed();
}
void System::forgetCertificate() {
    Trust::forget(QUrl(address()));
    ma.session.close();
    toSave.clear();
    status = "Autorisation retirée";
    emit changed();
}
void System::logout() {
    localWanted = false;
    settings.remove("localPlayback");
    Trust::forget(QUrl(address()));
    ++generation;
    if (!address().isEmpty())
        vault("clear");
    if (local())
        daemon.terminate();
    toSave.clear();
    ma.session.close();
    settings.remove("server");
    settings.remove("output");
    settings.remove("audioUrl");
    status = "Hors ligne";
    emit changed();
}
void System::choose(QString id) {
    if (playback.state()["local"].toBool() && playback.device.id == id)
        return;
    localWanted = false;
    settings.setValue("localPlayback", false);
    if (local())
        daemon.terminate();
    settings.setValue("output", id);
    playback.select(id);
}
void System::useLocal() {
    if (!connected())
        return;
    if (local()) {
        if (!localWanted)
            return;
        playback.waitForLocal();
        playback.identifyLocal(peerId);
        return;
    }
    launchLocal(audioUrl());
}
void System::toggleLocal(QString url) {
    if (local()) {
        localWanted = false;
        settings.setValue("localPlayback", false);
        settings.remove("output");
        playback.cancelLocal();
        daemon.terminate();
        return;
    }
    launchLocal(url);
}
void System::launchLocal(QString url) {
    QUrl endpoint(url);
    if (!endpoint.isValid() || endpoint.host().isEmpty() || !endpoint.userInfo().isEmpty() ||
        endpoint.hasFragment() || endpoint.hasQuery() ||
        !QStringList{"ws", "wss"}.contains(endpoint.scheme())) {
        emit warning("Adresse Sendspin invalide");
        return;
    }
    if (url != defaultAudioUrl(QUrl(address()), ma.session.internalUrl))
        settings.setValue("audioUrl", endpoint.toString());
    else
        settings.remove("audioUrl");
    settings.setValue("localPlayback", true);
    settings.remove("output");
    localWanted = true;
    playback.waitForLocal();
    auto program = QStandardPaths::findExecutable("sendspin");
    if (program.isEmpty())
        program = QCoreApplication::applicationDirPath() + "/runtime/audio/bin/sendspin";
    daemon.start(program,
                 {"daemon", "--disable-mpris", "--hardware-volume", "false", "--settings-dir",
                  config() + "/sendspin", "--name", "Sillage · " + QHostInfo::localHostName(),
                  "--log-level", "INFO", "--url", endpoint.toString()});
}

QString System::defaultAudioUrl(QUrl base, QUrl internal) {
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
