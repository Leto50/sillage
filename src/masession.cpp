#include "masession.h"
#include "tls.h"
#include <QNetworkInterface>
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
        audio.stop();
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
        // Search, lyrics and waveforms report failures through their own tickets. A library shows
        // no total and an artist no neighbours when the server does not tell them.
        if (command == "music/search" || command == "metadata/get_track_lyrics" ||
            command == "music/tracks/track_albums" || command == "audio_analysis/wave_form" ||
            command == "music/artists/similar_artists" || command.endsWith("/count"))
            return;
        emit failure(
            {command.startsWith("music/") ? ErrorKind::Catalog : ErrorKind::Playback, message});
    });
    connect(&audio, &LocalPlayer::changed, this, [this] {
        resolveLocal();
        emit changed();
    });
    connect(&audio, &LocalPlayer::failed, this, [this](QString message) {
        emit localStopped();
        emit changed();
        emit failure({ErrorKind::LocalAudio, message});
    });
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
bool MaSession::stuck() const {
    return connection == Connection::Attention ||
           (connection == Connection::Failed && !transport.persists());
}
bool MaSession::login(QString server, QString token, bool save) {
    QUrl url(server.trimmed(), QUrl::StrictMode);
    if (!url.isValid() || url.host().isEmpty() || !url.userInfo().isEmpty() || url.hasQuery() ||
        url.hasFragment() || !QStringList{"http", "https"}.contains(url.scheme()) ||
        token.trimmed().isEmpty()) {
        emit failure({ErrorKind::Configuration, "Indiquez une URL HTTP(S) et un jeton"});
        return false;
    }
    url = url.adjusted(QUrl::StripTrailingSlash);
    ++generation;
    if (address() != url.toString()) {
        settings.remove("output");
        settings.remove("audioUrl");
        settings.remove("localPlayback");
        audio.stop();
    }
    settings.setValue("server", url.toString());

    clearAfterLogin = !save;
    toSave = save ? token.trimmed() : QString();
    transport.open(url, token.trimmed());
    connection = Connection::Connecting;
    status = "Connexion…";
    emit changed();
    return true;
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
    audio.stop();
    Trust::forget(QUrl(address()));
    transport.close();
    toSave.clear();
    connection = Connection::Offline;
    status = "Autorisation retirée";
    emit changed();
}
void MaSession::logout() {
    settings.remove("localPlayback");
    Trust::forget(QUrl(address()));
    ++generation;
    if (!address().isEmpty())
        vault("clear");
    audio.stop();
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
    settings.setValue("localPlayback", false);
    audio.stop();
    emit changed();
    settings.setValue("output", id);
    emit outputRequested(id);
}
void MaSession::useLocal() {
    if (!connected())
        return;
    if (local()) {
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
        settings.setValue("localPlayback", false);
        settings.remove("output");
        emit localStopped();
        audio.stop();
        emit changed();
        return;
    }
    launchLocal(url);
}
void MaSession::launchLocal(QString url) {
    QUrl endpoint(url, QUrl::StrictMode);
    if (!endpoint.isValid() || endpoint.host().isEmpty() || !endpoint.userInfo().isEmpty() ||
        endpoint.hasFragment() || endpoint.hasQuery() || endpoint.port() == 0 ||
        (endpoint.scheme() != "ws" && endpoint.scheme() != "wss")) {
        emit failure({ErrorKind::LocalAudio,
                      "Adresse Sendspin ws:// ou wss:// requise, sans identifiants ni paramètres"});
        return;
    }
    if (url != defaultAudioUrl(QUrl(address()), transport.internalUrl))
        settings.setValue("audioUrl", endpoint.toString(QUrl::FullyEncoded));
    else
        settings.remove("audioUrl");
    settings.setValue("localPlayback", true);
    settings.remove("output");
    emit localStarting();
    audio.start(endpoint.toString(QUrl::FullyEncoded));
    emit changed();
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
    if (!audio.peerId.isEmpty() && connected())
        emit localResolved(routes.value(audio.peerId));
}
