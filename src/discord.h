#pragma once
#include "discordipc.h"
#include "playback.h"
#include "presence.h"
#include <QElapsedTimer>

// Publishes the selected playback as Discord Rich Presence. Nothing is contacted until the user
// enables it and the application calls start().
class DiscordPresence : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantMap settings READ settings NOTIFY settingsChanged)
    Q_PROPERTY(QString status READ status NOTIFY statusChanged)
    Q_PROPERTY(QString diagnostic READ diagnostic NOTIFY statusChanged)
    Q_PROPERTY(QVariantMap preview READ preview NOTIFY previewChanged)
  public:
    struct Options {
        QString clientId = defaultClientId();
        QStringList roots = DiscordIpc::runtimeRoots();
        DiscordIpc::Timing timing;
        // Groups the bursts of updates that follow a track change or a seek.
        int coalesceMs = 500;
        // Discord accepts five activity updates in twenty seconds.
        int windowMs = 20000;
        int updatesPerWindow = 5;
    };
    DiscordPresence(Playback &playback, Options options, QObject *parent = nullptr);
    explicit DiscordPresence(Playback &playback, QObject *parent = nullptr)
        : DiscordPresence(playback, Options{}, parent) {}

    // The public application identifier, which a developer may override in the environment.
    static QString defaultClientId();

    void start();
    QVariantMap settings() const { return values; }
    QString status() const;
    QString diagnostic() const { return problem; }
    // What the current track, or a sample one, would publish with the saved settings.
    QVariantMap preview() const;
    // Saves a setting and applies it at once. Invalid keys and values are refused.
    Q_INVOKABLE bool set(const QString &key, const QVariant &value);
    Q_INVOKABLE void reset();

  signals:
    void settingsChanged();
    void statusChanged();
    void previewChanged();

  private:
    bool enabled() const { return values["enabled"].toBool(); }
    Presence::Settings choices() const;
    QJsonObject current() const;
    void connectOrClose();
    // `mayHide` marks a change after which the published activity may show too much.
    void schedule(bool userChange, bool mayHide = false);
    void publish();
    void apply(bool mayHide);

    Playback &playback;
    const Options options;
    DiscordIpc ipc;
    QVariantMap values;
    QJsonObject sent;
    QString problem;
    QTimer pending;
    QElapsedTimer clock;
    QList<qint64> updates;
    bool active = false, userPending = false, hidePending = false;
};
