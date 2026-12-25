#include "localplayer.h"
#include <QCoreApplication>
#include <QDir>
#include <QHostInfo>
#include <QSslSocket>
#include <QStandardPaths>
#ifdef Q_OS_LINUX
#include <signal.h>
#include <sys/prctl.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

static QString audioOutput() {
#ifdef Q_OS_LINUX
    // With PipeWire-Pulse, sendspin-cli 1.0.1 repeatedly drops frames to resync (#20).
    // Keep explicit Pulse routes (including remote servers) on their chosen backend.
    if (qEnvironmentVariableIsEmpty("PULSE_SERVER") && qEnvironmentVariableIsEmpty("PULSE_SINK")) {
        const auto runtime =
            qEnvironmentVariable("PIPEWIRE_RUNTIME_DIR", qEnvironmentVariable("XDG_RUNTIME_DIR"));
        const auto remote = qEnvironmentVariable("PIPEWIRE_REMOTE", "pipewire-0");
        if (QDir::isAbsolutePath(remote) || !runtime.isEmpty()) {
            const auto path = QFile::encodeName(QDir(runtime).absoluteFilePath(remote));
            struct stat info{};
            if (::stat(path.constData(), &info) == 0 && S_ISSOCK(info.st_mode))
                return "pipewire";
        }
    }
#endif
    return "pulse";
}

LocalPlayer::LocalPlayer() {
    connect(&tunnel, &AudioTunnel::failed, this, &LocalPlayer::fail);
    if (runtime.isValid())
        socket = runtime.filePath("control");
    daemon.setStandardOutputFile(QProcess::nullDevice());
    daemon.setStandardErrorFile(QProcess::nullDevice());
    probe.setStandardErrorFile(QProcess::nullDevice());
#ifdef Q_OS_LINUX
    const auto parent = getpid();
    const auto dieWithParent = [parent] {
        if (prctl(PR_SET_PDEATHSIG, SIGKILL) != 0 || getppid() != parent)
            _exit(1);
    };
    daemon.setChildProcessModifier(dieWithParent);
    probe.setChildProcessModifier(dieWithParent);
#endif
    connect(&daemon, &QProcess::errorOccurred, this, [this](auto error) {
        if (error == QProcess::FailedToStart)
            fail("Reinstall Sillage to restore Sendspin, then retry local playback.");
    });
    connect(&daemon, &QProcess::finished, this, [this] {
        if (!stopping)
            fail("Sendspin arrêté. Vérifiez la sortie audio et le port 8928 puis réessayez.");
    });
    connect(&daemon, &QProcess::started, this, [this] {
        poll.start(250);
        emit changed();
    });
    connect(&poll, &QTimer::timeout, this, [this] {
        if (++attempts > 40) {
            fail(tr("Sendspin does not answer. Check its version and address, then choose this "
                    "computer again."));
            return;
        }
        if (probe.state() == QProcess::NotRunning)
            probe.start(daemon.program(), {"status-kv", "--config", QProcess::nullDevice(),
                                           "--control-socket", socket});
    });
    connect(&probe, &QProcess::finished, this, &LocalPlayer::readStatus);
}
LocalPlayer::~LocalPlayer() {
    stop();
}
void LocalPlayer::start(QString endpoint) {
    const auto state =
        QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation) + "/sendspin-cli";
    if (!runtime.isValid() || !QDir().mkpath(state) ||
        !QFile::setPermissions(state, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner)) {
        fail("Impossible de créer le dossier privé de Sendspin. Vérifiez les permissions.");
        return;
    }
    const QDir applicationDir(QCoreApplication::applicationDirPath());
    auto program = applicationDir.absoluteFilePath(QStringLiteral(SILLAGE_SENDSPIN_RUNTIME));
    if (!QFileInfo::exists(program))
        program = applicationDir.filePath("sendspin-cli");
    if (!QFileInfo::exists(program))
        program = QStandardPaths::findExecutable("sendspin-cli");
    if (program.isEmpty()) {
        fail("Reinstall Sillage to restore Sendspin, then retry local playback.");
        return;
    }
    attempts = 0;
    QStringList args{
        "--state-dir", state,         "--control-socket", socket,
        "--output",    audioOutput(), "--name",           "Sillage · " + QHostInfo::localHostName(),
    };
    const QUrl url(endpoint);
    if (url.scheme() == "wss") {
        if (!QSslSocket::supportsSsl()) {
            fail("TLS indisponible · vérifiez le module OpenSSL de Qt.");
            return;
        }
        QFile config(runtime.filePath("audio.conf"));
        const auto address = tunnel.start(url);
        const auto line = "server = " + address.toLatin1() + "\n";
        if (address.isEmpty() || !config.open(QIODevice::WriteOnly) ||
            config.write(line) != line.size() || !config.flush()) {
            fail("Impossible de préparer la connexion WSS locale.");
            return;
        }
        args << "--config" << config.fileName();
    } else {
        args << "--config" << QProcess::nullDevice() << "--server" << endpoint;
    }
    daemon.start(program, args);
}
void LocalPlayer::readStatus(int code) {
    const auto data = probe.readAllStandardOutput();
    if (stopping || code || !running())
        return;
    // Only consume the CLI's script interface. Never log the pairing code.
    QHash<QByteArray, QByteArray> fields;
    for (const auto &line : data.split('\n')) {
        const auto i = line.indexOf('=');
        if (i > 0)
            fields.insert(line.left(i), line.mid(i + 1));
    }
    if (fields.value("version") != "1" || fields.value("client_id").isEmpty())
        return;
    if (fields.value("connected") == "1")
        attempts = 0;
    const auto trust = fields.value("trust");
    pairing = trust == "unpaired" && fields.value("connected") == "1";
    pairingCode = pairing ? QString::fromLatin1(fields.value("pairing_code")) : QString();
    if (trust == "paired" && fields.value("connected") == "1") {
        peerId = QString::fromLatin1(fields.value("client_id"));
        poll.stop();
    } else
        poll.setInterval(1000);
    emit changed();
}
void LocalPlayer::fail(QString message) {
    stop();
    emit failed(message);
}
void LocalPlayer::stop() {
    stopping = true;
    tunnel.stop();
    poll.stop();
    if (probe.state() != QProcess::NotRunning) {
        probe.kill();
        probe.waitForFinished();
    }
    if (running()) {
        daemon.terminate();
        if (!daemon.waitForFinished(1000)) {
            daemon.kill();
            daemon.waitForFinished();
        }
    }
    pairing = false;
    pairingCode.clear();
    peerId.clear();
    stopping = false;
}
