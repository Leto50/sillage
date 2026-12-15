#pragma once
#include "masession.h"
#include "provider.h"
class MusicAssistant final : public Provider {
  public:
    MusicAssistant();
    Identity identity() const override {
        return {"music-assistant", "Music Assistant", QUrl("qrc:/ui/MusicAssistantSettings.qml"),
                QUrl("qrc:/ui/CertificatePrompt.qml")};
    }
    QSet<Feature> capabilities() const override {
        return {Feature::Catalog,   Feature::Searchable, Feature::Playback, Feature::Queue,
                Feature::Outputs,   Feature::LocalAudio, Feature::Seeking,  Feature::VolumeControl,
                Feature::Shuffling, Feature::Repeating};
    }
    MaSession settings;
    ProviderSession &sessionState() override { return settings; }
    QNetworkAccessManager *artworkNetwork(QObject *parent) const override;
    Session &session = settings.transport;
    void browse(int, Section, QString, QString, int) override;
    void select(QString) override;
    void play(QString, QString, bool) override;
    void enqueue(QString, bool) override;
    void control(Action, int) override;
    Media media(QJsonObject item) const;

  private:
    QString player, queue;
    int revision = 0, deviceRevision = 0;
    QTimer refresh, library, queueRefresh;
    void devices();
    void sync();
    void handle(QString name, QString id, QJsonValue data);
};
