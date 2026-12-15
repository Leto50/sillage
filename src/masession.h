#pragma once
#include "provider.h"
#include "session.h"
#include <QProcess>
#include <QSettings>

class MaSession : public ProviderSession {
    Q_OBJECT
    Q_PROPERTY(bool trusted READ trusted NOTIFY changed)
    Q_PROPERTY(QString address READ address NOTIFY changed)
    Q_PROPERTY(QString audioUrl READ audioUrl NOTIFY changed)
  public:
    MaSession();
    Session transport;
    void updateRoutes(QHash<QString, QString> routes);
    ~MaSession();
    QString address() const { return settings.value("server").toString(); }
    static QString defaultAudioUrl(QUrl base, QUrl internal = {});
    QString audioUrl() const {
        return settings.value("audioUrl", defaultAudioUrl(QUrl(address()), transport.internalUrl))
            .toString();
    }
    bool local() const override { return daemon.state() != QProcess::NotRunning; }
    Q_INVOKABLE void login(QString address, QString token, bool save);
    bool trusted() const;
    Q_INVOKABLE void decideCertificate(bool accept, bool remember);
    Q_INVOKABLE void forgetCertificate();
    Q_INVOKABLE void logout();
    void restore() override;
    void useLocal() override;
    Q_INVOKABLE void toggleLocal(QString url);
    void choose(QString id) override;
  signals:
    void certificateRequested(QVariantMap details);

  private:
    void vault(QString action);
    QSettings settings;
    QProcess daemon;
    QString peerId;
    bool localWanted = false;
    void launchLocal(QString url);

    bool clearAfterLogin = false;
    QString toSave;
    QHash<QString, QString> routes;
    void resolveLocal();
    int generation = 0;
};
