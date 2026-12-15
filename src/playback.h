#pragma once
#include "provider.h"
#include <QElapsedTimer>
#include <QTimer>

class Playback : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantMap state READ state NOTIFY changed)
    Q_PROPERTY(QVariantList devices MEMBER devices NOTIFY devicesChanged)
    Q_PROPERTY(QVariantList queue MEMBER queue NOTIFY queueChanged)
    Q_PROPERTY(int position READ position NOTIFY tick)
  public:
    explicit Playback(Provider &source);
    QVariantMap state() const;
    int position() const;
    Q_INVOKABLE void select(QString id);
    Q_INVOKABLE void play(QString key, QString start = "", bool random = false);
    Q_INVOKABLE void enqueue(QString key, bool next);
    Q_INVOKABLE void setVisible(bool visible);
    Q_INVOKABLE void control(QString action, int value = 0);
    Q_INVOKABLE void browse(int ticket, QString category, QString query, QString parent,
                            int offset);
    Timeline time;
    Output device{"", "", -1};
    void waitForLocal();
    void identifyLocal(QString endpoint);
    void cancelLocal();
    bool waiting() const { return startup.isActive(); }
    QString preferred;

  signals:
    void changed();
    void tick();
    void devicesChanged();
    void queueChanged();
    void results(int ticket, QVariantList rows, bool more);
    void libraryChanged();
    void warning(QString message);

  private:
    Provider &source;
    QList<Output> outputs;
    QVariantList queue, devices;
    QElapsedTimer clock;
    QTimer timer, startup;
    QString pendingKey, pendingStart, localEndpoint;
    bool pendingRandom = false;
    void resolveOutput();
    bool visible = true;
};
