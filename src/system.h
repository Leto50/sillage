#pragma once
#include "provider.h"
#include <QFileSystemWatcher>
#include <QTimer>

class System : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantMap theme READ appearance NOTIFY themeChanged)
    Q_PROPERTY(QString themePath READ appearancePath CONSTANT)
    Q_PROPERTY(
        QStringList themeDiagnostics READ appearanceDiagnostics NOTIFY themeDiagnosticsChanged)
    Q_PROPERTY(bool updatingTheme READ isUpdatingTheme NOTIFY updatingThemeChanged)
    Q_PROPERTY(QString sourceName MEMBER sourceName CONSTANT)
    Q_PROPERTY(QString sourceId MEMBER sourceId CONSTANT)
    Q_PROPERTY(QUrl settingsPage MEMBER settingsPage CONSTANT)
    Q_PROPERTY(QUrl promptPage MEMBER promptPage CONSTANT)
  public:
    explicit System(Provider &source);
    QVariantMap appearance() const { return theme; }
    QString appearancePath() const { return themePath; }
    QStringList appearanceDiagnostics() const { return themeDiagnostics; }
    bool isUpdatingTheme() const { return updatingTheme; }
    Q_INVOKABLE void reload();
    Q_INVOKABLE void setPreference(const QString &key, const QVariant &value);
    Q_INVOKABLE void resetAppearance(bool useFile = false);
  signals:
    void themeChanged();
    void themeDiagnosticsChanged();
    void updatingThemeChanged();
    void windowPointerLeft();

  protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

  private:
    void watchTheme();

    QVariantMap preferences;
    QVariantMap theme;
    const QString themePath;
    QStringList themeDiagnostics;
    QFileSystemWatcher themeWatcher;
    QTimer reloadTimer;
    bool updatingTheme = false;
    QString sourceName, sourceId;
    QUrl settingsPage, promptPage;
};
