#pragma once
#include "provider.h"
#include "session.h"
class MusicAssistant final : public Provider {
  public:
    MusicAssistant();
    Session session;
    void browse(int, QString, QString, QString, int) override;
    void select(QString) override;
    void play(QString, QString, bool) override;
    void enqueue(QString, bool) override;
    void control(QString, int) override;
    Media media(QJsonObject item) const;

  private:
    QString player, queue;
    int revision = 0;
    QTimer refresh, library, queueRefresh;
    void devices();
    void sync();
    void handle(QString name, QString id, QJsonValue data);
};
