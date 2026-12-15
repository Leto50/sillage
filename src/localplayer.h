#pragma once
#include "audiotunnel.h"
#include <QProcess>
#include <QTemporaryDir>
#include <QTimer>

class LocalPlayer final : public QObject {
    Q_OBJECT
  public:
    LocalPlayer();
    ~LocalPlayer();
    void start(QString endpoint);
    void stop();
    bool running() const { return daemon.state() != QProcess::NotRunning; }
    QString peerId, pairingCode;
    bool pairing = false;
  signals:
    void changed();
    void failed(QString message);

  private:
    AudioTunnel tunnel{this};
    QTemporaryDir runtime;
    QProcess daemon, probe;
    QTimer poll;
    QString socket;
    bool stopping = false;
    int attempts = 0;
    void readStatus(int code);
    void fail(QString message);
};
