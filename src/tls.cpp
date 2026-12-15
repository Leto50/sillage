#include "tls.h"
#include <QCryptographicHash>
#include <QMutex>
#include <QNetworkReply>
#include <QSettings>
#include <QSslConfiguration>

namespace {
QMutex lock;
QHash<QString, QString> temporary;
QString key(const QUrl &url) {
    return "tls/" + QString::fromLatin1(QUrl::toPercentEncoding(Trust::origin(url)));
}
QString stored(const QUrl &url) {
    if (Trust::origin(url).isEmpty())
        return {};
    QMutexLocker guard(&lock);
    auto k = key(url);
    if (temporary.contains(k))
        return temporary.value(k);
    return QSettings().value(k).toString();
}
} // namespace
QString Trust::origin(const QUrl &url) {
    if ((url.scheme() != "https" && url.scheme() != "wss") || url.host().isEmpty())
        return {};
    QUrl origin;
    origin.setScheme("https");
    origin.setHost(url.host());
    origin.setPort(url.port(443));
    return origin.toString();
}
QString Trust::fingerprint(const QSslCertificate &cert) {
    return cert.isNull()
               ? QString()
               : QString::fromLatin1(cert.digest(QCryptographicHash::Sha256).toHex(':').toUpper());
}
bool Trust::eligible(const QList<QSslError> &errors) {
    if (errors.empty())
        return false;
    for (const auto &error : errors) {
        switch (error.error()) {
        case QSslError::SelfSignedCertificate:
        case QSslError::SelfSignedCertificateInChain:
        case QSslError::UnableToGetIssuerCertificate:
        case QSslError::UnableToGetLocalIssuerCertificate:
        case QSslError::UnableToVerifyFirstCertificate:
        case QSslError::CertificateUntrusted:
            break;
        default:
            return false;
        }
    }
    return true;
}
bool Trust::accepted(const QUrl &url, const QSslCertificate &cert) {
    return !cert.isNull() && stored(url) == fingerprint(cert);
}
bool Trust::hasDecision(const QUrl &url) {
    return !stored(url).isEmpty();
}
void Trust::accept(const QUrl &url, const QSslCertificate &cert, bool remember) {
    if (origin(url).isEmpty() || cert.isNull())
        return;
    QMutexLocker guard(&lock);
    const auto k = key(url);
    temporary.insert(k, fingerprint(cert));
    if (remember)
        QSettings().setValue(k, fingerprint(cert));
}
void Trust::forget(const QUrl &url) {
    if (origin(url).isEmpty())
        return;
    QMutexLocker guard(&lock);
    temporary.remove(key(url));
    QSettings().remove(key(url));
}
ArtworkNetwork::ArtworkNetwork(QObject *parent) : QNetworkAccessManager(parent) {
    connect(this, &QNetworkAccessManager::sslErrors, this,
            [](QNetworkReply *reply, const QList<QSslError> &errors) {
                if (Trust::eligible(errors) &&
                    Trust::accepted(reply->url(), reply->sslConfiguration().peerCertificate()))
                    reply->ignoreSslErrors(errors);
            });
}
