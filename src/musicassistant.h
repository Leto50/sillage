#pragma once
#include "masession.h"
#include "provider.h"
#include <QHash>
#include <QQueue>
class MusicAssistant final : public Provider {
  public:
    MusicAssistant();
    Identity identity() const override {
        return {"music-assistant", "Music Assistant", QUrl("qrc:/ui/MusicAssistantSettings.qml"),
                QUrl("qrc:/ui/CertificatePrompt.qml")};
    }
    QSet<Feature> capabilities() const override {
        return {Feature::Catalog,   Feature::Searchable, Feature::Playback,  Feature::Queue,
                Feature::Outputs,   Feature::LocalAudio, Feature::Seeking,   Feature::VolumeControl,
                Feature::Shuffling, Feature::Repeating,  Feature::Favorites, Feature::QueueRemoval,
                Feature::Lyrics,    Feature::Analysis,   Feature::Waveform,
                Feature::Discovery};
    }
    MaSession settings;
    ProviderSession &sessionState() override { return settings; }
    QNetworkAccessManager *artworkNetwork(QObject *parent) const override;
    SearchScope searchScope() const override;
    Session &session = settings.transport;
    void browse(int, Section, QString, QString, int) override;
    void select(QString) override;
    void play(QString, QString, bool) override;
    void enqueue(QString, bool) override;
    bool canEnqueue() const override;
    void control(Action, int) override;
    Media media(QJsonObject item) const;
    // Sendspin client id that plays a standalone player directly, or empty.
    static QString sendspinPeer(const QJsonObject &player);
    bool canSetPreference(Preference kind, const QString &key) const override;
    void setPreference(Preference, QString key, bool value) override;
    QString artwork(const QString &art, int edge) const override;
    void removeUpcoming(QueueOccurrence occurrence) override;
    void playQueued(QueueOccurrence occurrence, int fallbackIndex) override;
    void resolveMedia(QString key, bool relationships) override;
    void requestLyrics(int ticket, QString key) override;
    void requestAnalysis(int ticket, QString key) override;
    void requestWaveform(int ticket, QString key) override;
    void requestShelves(int ticket) override;
    void requestShelf(int ticket, QString id) override;
    // A recommendation entry with an action that Sillage supports, or nothing.
    std::optional<Media> shelfMedia(const QJsonObject &item) const;

  private:
    QString player, queue;
    bool libraryWrite = false, queueControl = false, preferencePending = false;
    struct Resolution {
        QString key;
        bool details;
    };
    QQueue<Resolution> resolutions;
    QString currentLookup;
    struct TrackRead {
        std::function<void(QJsonObject)> done;
        std::function<void()> failed;
    };
    // Concurrent reads of the same track share one music/item_by_uri request.
    QHash<QString, QList<TrackRead>> trackReads;
    void readTrack(const QString &key, std::function<void(QJsonObject)> done,
                   std::function<void()> failed);
    void requestEnvelope(int ticket, QList<QJsonObject> mappings, qint64 duration, bool answered);
    // Display names of the server's provider instances, for shelf provenance.
    QHash<QString, QString> providerNames;
    bool providersRead = false;
    // Items that a recommendation listing already carried, by shelf ID.
    QHash<QString, QList<Media>> listedItems;
    void queueResolution(QString key, bool details);
    void resolveNext();
    QHash<QString, quint64> favoriteEvents;
    quint64 eventSerial = 0;
    void readFavorite(QString key, std::function<void(QJsonValue)> done,
                      std::function<void()> failed = {});
    void publishFavorite(QJsonObject item, QString key, quint64 since);
    bool canEditQueue(const QString &id) const;
    void actOnOccurrence(QueueOccurrence occurrence, bool remove);
    int revision = 0, deviceRevision = 0, routeRevision = 0;
    QTimer refresh, library, queueRefresh;
    void browseArtist(int ticket, const QString &key);
    void devices();
    void sync();
    void handle(QString name, QString id, QJsonValue data);
};
