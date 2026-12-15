#pragma once
#include "catalog.h"
#include "provider.h"
#include <QElapsedTimer>
#include <QTimer>

class Playback : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantMap state READ state NOTIFY changed)
    Q_PROPERTY(Catalog *devices READ deviceModel CONSTANT)
    Q_PROPERTY(Catalog *queue READ queueModel CONSTANT)
    Q_PROPERTY(int position READ position NOTIFY tick)
  public:
    explicit Playback(Provider &source);
    Catalog *deviceModel() { return &devices; }
    Catalog *queueModel() { return &queue; }
    QVariantMap state() const;
    int position() const;
    Q_INVOKABLE bool supports(Provider::Feature feature) const {
        return features.contains(feature);
    }
    Q_INVOKABLE void choose(QString id);
    Q_INVOKABLE void useLocal();
    bool canPlay() const;
    bool canPause() const { return canPlay() && (!needsOutput() || device.canPause); }
    Q_INVOKABLE void play(QString key, QString start = "", bool random = false);
    Q_INVOKABLE void enqueue(QString key, bool next);
    Q_INVOKABLE void setVisible(bool visible);
    Q_INVOKABLE void control(Provider::Action action, int value = 0);
    Q_INVOKABLE void browse(int ticket, Provider::Section category, QString query, QString parent,
                            int offset);
    Timeline time;
    Output device{"", "", -1};
  signals:
    void changed();
    void tick();
    void browseFailed(int ticket);
    void results(int ticket, QVariantList rows, bool more);
    void libraryChanged();
    void failure(ProviderError error);
    void warning(QString message);

  private:
    void select(QString id);
    void waitForLocal();
    void identifyLocal(QString outputId);
    void cancelLocal();
    bool waiting() const { return startup.isActive(); }
    QString preferred;

    Provider &source;
    const QSet<Feature> features;
    bool require(Feature feature);
    bool needsOutput() const { return supports(Feature::Outputs) || supports(Feature::LocalAudio); }
    QList<Output> outputs;
    Catalog queue, devices;
    void updateDevices();
    QElapsedTimer clock;
    QTimer timer, startup;
    QString pendingKey, pendingStart, localOutputId;
    bool pendingRandom = false;
    void resolveOutput();
    bool visible = true;
};
