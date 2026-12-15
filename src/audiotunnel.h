#pragma once
#include <QTcpServer>
#include <QUrl>

// One listener per player run. The CLI owns WebSocket framing and retries.
class AudioTunnel final : public QTcpServer {
    Q_OBJECT
  public:
    explicit AudioTunnel(QObject *parent);
    QString start(const QUrl &endpoint);
    void stop();
  signals:
    void failed(QString message);

  private:
    QUrl target;
    QByteArray route;
    QTcpSocket *client = nullptr;
    void acceptPlayer();
    void dial(QByteArray key);
};
