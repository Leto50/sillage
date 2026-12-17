#include "artwork.h"
#include <QBuffer>
#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QImageReader>
#include <QImageWriter>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QSaveFile>

namespace {
constexpr auto privateFile = QFileDevice::ReadOwner | QFileDevice::WriteOwner;
constexpr auto privateFolder = privateFile | QFileDevice::ExeOwner;

QString baseName(const QString &source) {
    return QString::fromLatin1(
        QCryptographicHash::hash(source.toUtf8(), QCryptographicHash::Sha256).toHex());
}
} // namespace

ArtworkFiles::ArtworkFiles(QNetworkAccessManager *network, QString directory, Limits limits,
                           QObject *parent)
    : QObject(parent), network(network), folder(std::move(directory)), limits(limits) {
    // Bounds the whole download, while the transfer timeout only detects a stalled connection.
    deadline.setSingleShot(true);
    connect(&deadline, &QTimer::timeout, this, &ArtworkFiles::cancel);
}

ArtworkFiles::~ArtworkFiles() {
    cancel();
}

void ArtworkFiles::cancel() {
    deadline.stop();
    if (!pending)
        return;
    auto reply = pending.data();
    pending.clear();
    reply->disconnect(this);
    reply->abort();
    reply->deleteLater();
}

void ArtworkFiles::publish(const QUrl &next) {
    if (file == next)
        return;
    file = next;
    emit changed();
}

void ArtworkFiles::request(const QString &next) {
    if (next == source)
        return;
    cancel();
    source = next;
    const QUrl url(source);
    if (url.isLocalFile()) {
        const QFileInfo info(url.toLocalFile());
        publish(info.isFile() && info.isReadable() ? url : QUrl());
        return;
    }
    if (const auto path = cached(); !path.isEmpty()) {
        QFile existing(path);
        if (existing.open(QIODevice::ReadWrite))
            existing.setFileTime(QDateTime::currentDateTimeUtc(),
                                 QFileDevice::FileModificationTime);
        publish(QUrl::fromLocalFile(path));
        return;
    }
    publish({});
    if (!network || !url.isValid() || (url.scheme() != "https" && url.scheme() != "http"))
        return;
    QNetworkRequest request(url);
    request.setTransferTimeout(limits.timeoutMs);
    request.setMaximumRedirectsAllowed(3);
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                         QNetworkRequest::NoLessSafeRedirectPolicy);
    request.setAttribute(QNetworkRequest::CacheLoadControlAttribute,
                         QNetworkRequest::PreferNetwork);
    auto reply = network->get(request);
    pending = reply;
    deadline.start(limits.timeoutMs);
    const auto limit = limits.bytes;
    connect(reply, &QNetworkReply::downloadProgress, this,
            [reply, limit](qint64 received, qint64 total) {
                if (received > limit || total > limit)
                    reply->abort();
            });
    connect(reply, &QNetworkReply::finished, this, [this, reply] { finish(reply); });
}

void ArtworkFiles::finish(QNetworkReply *reply) {
    reply->deleteLater();
    if (reply != pending)
        return;
    pending.clear();
    deadline.stop();
    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const auto bytes = reply->error() == QNetworkReply::NoError && status == 200
                           ? reply->read(limits.bytes + 1)
                           : QByteArray();
    // A failed download is retried only after the track's artwork changes again.
    if (bytes.isEmpty() || bytes.size() > limits.bytes || !store(bytes))
        return;
    publish(QUrl::fromLocalFile(cached()));
    prune();
}

QString ArtworkFiles::cached() const {
    if (source.isEmpty())
        return {};
    const auto base = QDir(folder).filePath(baseName(source));
    for (const auto *suffix : {".jpg", ".png"})
        if (QFileInfo::exists(base + suffix))
            return base + suffix;
    return {};
}

bool ArtworkFiles::store(const QByteArray &bytes) {
    QBuffer buffer;
    buffer.setData(bytes);
    buffer.open(QIODevice::ReadOnly);
    QImageReader reader(&buffer);
    reader.setDecideFormatFromContent(true);
    reader.setAutoTransform(true);
    // Decoding runs on the interface thread. Some formats decode at full size before scaling.
    reader.setAllocationLimit(64);
    const QSize size = reader.size();
    if (!reader.canRead() || size.isEmpty() || qint64(size.width()) * size.height() > 4096 * 4096)
        return false;
    if (size.width() > limits.edge || size.height() > limits.edge)
        reader.setScaledSize(size.scaled(limits.edge, limits.edge, Qt::KeepAspectRatio));
    const QImage image = reader.read();
    if (image.isNull())
        return false;
    if (!QDir().mkpath(folder) || !QFile::setPermissions(folder, privateFolder))
        return false;
    // JPEG keeps opaque covers small. PNG preserves transparency and needs no plugin.
    static const bool jpeg = QImageWriter::supportedImageFormats().contains("jpeg");
    const bool png = image.hasAlphaChannel() || !jpeg;
    QSaveFile output(QDir(folder).filePath(baseName(source)) + (png ? ".png" : ".jpg"));
    if (!output.open(QIODevice::WriteOnly) || !output.setPermissions(privateFile))
        return false;
    return image.save(&output, png ? "PNG" : "JPEG", 90) && output.commit();
}

void ArtworkFiles::prune() const {
    // The current file always survives, then the most recently used ones up to the limit.
    const auto entries = QDir(folder).entryInfoList({"*.jpg", "*.png"}, QDir::Files, QDir::Time);
    const auto keep = QFileInfo(file.toLocalFile()).absoluteFilePath();
    int kept = 1;
    for (const auto &entry : entries) {
        if (entry.absoluteFilePath() == keep)
            continue;
        if (kept < limits.files)
            ++kept;
        else
            QFile::remove(entry.absoluteFilePath());
    }
}
