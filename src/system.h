#pragma once
#include "provider.h"
class System : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantMap theme MEMBER theme NOTIFY themeChanged)
    Q_PROPERTY(QString sourceName MEMBER sourceName CONSTANT)
    Q_PROPERTY(QString sourceId MEMBER sourceId CONSTANT)
    Q_PROPERTY(QUrl settingsPage MEMBER settingsPage CONSTANT)
    Q_PROPERTY(QUrl promptPage MEMBER promptPage CONSTANT)
  public:
    explicit System(Provider &source);
    Q_INVOKABLE void reload();
  signals:
    void themeChanged();
    void warning(QString message);

  private:
    QVariantMap theme;
    QString sourceName, sourceId;
    QUrl settingsPage, promptPage;
};
