#pragma once
#include <QJsonArray>
#include <QJsonObject>
#include <QSet>
#include <QTimer>
#include <QWebSocket>
#include <functional>

class Session : public QObject {
    Q_OBJECT
  public:
    using Callback = std::function<void(QJsonValue)>;
    Session();
    ~Session() override;
    void open(QUrl base, QString token);
    void close();
    void decideCertificate(bool accept, bool remember);
    // A patient request may legitimately take long, so its timeout fails only that request.
    void request(QString command, QJsonObject args = {}, Callback done = {},
                 std::function<void()> failed = {}, bool patient = false);
    bool online = false;
    // Connected, or still trying to. It gives up when the token or the certificate is refused.
    bool persists() const { return enabled; }
    // The version of what the server understands.
    int schema = 0;
    QString role, user;
    QSet<QString> playerFilter;
    // Recommendation rows that the listener turned on or off in the official client.
    QSet<QString> shownRows, hiddenRows;
    QUrl base, internalUrl;
  signals:
    void ready();
    void certificateRequested(QVariantMap details);
    void lost();
    void error(QString message);
    void commandRejected(QString command, QString message);
    void event(QString name, QString id, QJsonValue data);

  private:
    struct Request {
        Callback done;
        std::function<void()> failed;
        QJsonArray parts;
        QString command;
    };
    QHash<QString, Request> pending;
    QWebSocket socket;
    QTimer retry, deadline;
    int delay = 1000;
    quint64 serial = 0;
    QString secret, tlsFailure;
    QSslCertificate pendingCert;
    bool enabled = false, greeting = false;
    void start();
    void receive(QString text);
    void reject(QString reason);
};
