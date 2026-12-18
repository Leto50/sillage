#pragma once
#include "credits.h"
#include <QCache>
#include <QElapsedTimer>
#include <QNetworkReply>
#include <QObject>
#include <QPointer>
#include <QTimer>
#include <QUrl>
#include <QVariant>

class QNetworkAccessManager;

// Credits of the song that a page shows, read from MusicBrainz. It sends nothing before start(),
// while disabled, or without a song to show, and at most one request per second.
class CreditsEngine : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool enabled READ enabled WRITE setEnabled NOTIFY enabledChanged)
    Q_PROPERTY(Status status READ status NOTIFY changed)
    // Rows of {name, group, roles}. The group is "performing", "writing" or "production".
    Q_PROPERTY(QVariantList people READ people NOTIFY changed)
    // Public page of the recording, for attribution and corrections. Empty when MusicBrainz did
    // not recognize the song.
    Q_PROPERTY(QString link READ link NOTIFY changed)
  public:
    enum class Status { Idle, Loading, Unavailable, Ready, Failed };
    Q_ENUM(Status)

    explicit CreditsEngine(QObject *parent = nullptr);
    // MusicBrainz asks for no more than one request per second.
    void start(QUrl service, int spacingMs = 1100);
    bool enabled() const { return on; }
    void setEnabled(bool value);
    Status status() const { return state; }
    QVariantList people() const { return rows; }
    QString link() const { return page; }

    // Shows the credits of this media row. An empty row clears the view.
    Q_INVOKABLE void inspect(QVariantMap entry);
    Q_INVOKABLE void retry();
    // Demo mode shows invented people that the page labels as such.
    Q_INVOKABLE void preview(QVariantList people);

  signals:
    void enabledChanged();
    void changed();

  private:
    enum class Step { Recording, Isrc, Search };
    struct Request {
        Step step;
        QString value;
    };
    QNetworkAccessManager *network = nullptr;
    QUrl service;
    int spacing = 1100, attempts = 0;
    bool on = true;
    Status state = Status::Idle;
    QVariantList rows;
    QString page, key, recognized;
    SongIdentity song;
    QList<Request> plan;
    QTimer pause;
    QElapsedTimer sinceRequest;
    QPointer<QNetworkReply> reply;
    QCache<QString, SongCredits> answers{64};

    // What an answer depends on: the media and the identifiers known for it.
    QString question() const;
    void load();
    void stop();
    void next(int minimumDelay = 0);
    void send();
    void receive(QNetworkReply *answer);
    void show(const SongCredits &credits, Status status);
};
