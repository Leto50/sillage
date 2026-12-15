#pragma once
#include <QNetworkAccessManager>
#include <QSslCertificate>
#include <QSslError>

// The QML image loader can run on a different thread from the WebSocket.
namespace Trust {
QString origin(const QUrl &url);
QString fingerprint(const QSslCertificate &cert);
bool eligible(const QList<QSslError> &errors);
bool accepted(const QUrl &url, const QSslCertificate &cert);
bool hasDecision(const QUrl &url);
void accept(const QUrl &url, const QSslCertificate &cert, bool remember);
void forget(const QUrl &url);
} // namespace Trust
class ArtworkNetwork final : public QNetworkAccessManager {
  public:
    explicit ArtworkNetwork(QObject *parent = nullptr);
};
