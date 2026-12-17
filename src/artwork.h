#pragma once
#include <QObject>
#include <QPointer>
#include <QTimer>
#include <QUrl>

class QNetworkAccessManager;
class QNetworkReply;

// Copies the current track's artwork into a private cache so that local desktop clients can read
// it without the provider's credentials, certificate decisions or network access.
class ArtworkFiles : public QObject {
    Q_OBJECT
  public:
    struct Limits {
        qint64 bytes = 8 * 1024 * 1024;
        int edge = 1024;
        int files = 32;
        int timeoutMs = 15000;
    };
    ArtworkFiles(QNetworkAccessManager *network, QString directory, Limits limits,
                 QObject *parent = nullptr);
    ArtworkFiles(QNetworkAccessManager *network, QString directory, QObject *parent = nullptr)
        : ArtworkFiles(network, std::move(directory), Limits{}, parent) {}
    ~ArtworkFiles() override;
    // Selects the artwork of the current track. Equal sources are ignored.
    void request(const QString &source);
    // A file URL for the current artwork, or an empty URL while it is missing or loading.
    QUrl current() const { return file; }
    QString directory() const { return folder; }

  signals:
    void changed();

  private:
    void cancel();
    void publish(const QUrl &next);
    void finish(QNetworkReply *reply);
    QString cached() const;
    bool store(const QByteArray &bytes);
    void prune() const;

    QNetworkAccessManager *network;
    const QString folder;
    const Limits limits;
    QString source;
    QUrl file;
    QPointer<QNetworkReply> pending;
    QTimer deadline;
};
