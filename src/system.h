#pragma once
#include "musicassistant.h"
#include "playback.h"
#include <QProcess>
#include <QSettings>

class System : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool trusted READ trusted NOTIFY changed)
    Q_PROPERTY(QString address READ address NOTIFY changed)
    Q_PROPERTY(QString audioUrl READ audioUrl NOTIFY changed)
    Q_PROPERTY(bool connected READ connected NOTIFY changed)
    Q_PROPERTY(bool local READ local NOTIFY changed)
    Q_PROPERTY(QString status MEMBER status NOTIFY changed)
    Q_PROPERTY(QVariantMap theme MEMBER theme NOTIFY themeChanged)
  public:
    System(MusicAssistant &ma, Playback &playback);
    ~System();
    QString address() const { return settings.value("server").toString(); }
    static QString defaultAudioUrl(QUrl base, QUrl internal = {});
    QString audioUrl() const {
        return settings.value("audioUrl", defaultAudioUrl(QUrl(address()), ma.session.internalUrl))
            .toString();
    }
    bool connected() const { return ma.session.online; }
    bool local() const { return daemon.state() != QProcess::NotRunning; }
    Q_INVOKABLE void login(QString address, QString token, bool save);
    bool trusted() const;
    Q_INVOKABLE void decideCertificate(bool accept, bool remember);
    Q_INVOKABLE void forgetCertificate();
    Q_INVOKABLE void logout();
    Q_INVOKABLE void restore();
    Q_INVOKABLE void useLocal();
    Q_INVOKABLE void toggleLocal(QString url);
    Q_INVOKABLE void reload();
    Q_INVOKABLE void choose(QString id);
  signals:
    void changed();
    void themeChanged();
    void certificateRequested(QVariantMap details);
    void warning(QString message);

  private:
    void vault(QString action);
    MusicAssistant &ma;
    Playback &playback;
    QSettings settings;
    QProcess daemon;
    QString peerId;
    bool localWanted = false;
    void launchLocal(QString url);

    bool clearAfterLogin = false;
    QString status = "Hors ligne", toSave;
    QVariantMap theme;
    int generation = 0;
};
