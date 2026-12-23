#pragma once
#include "provider.h"
#include <QFileSystemWatcher>
#include <QImage>
#include <QLibraryInfo>
#include <QTimer>
#include <QVersionNumber>

class System : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantMap theme READ appearance NOTIFY themeChanged)
    Q_PROPERTY(QString themePath READ appearancePath CONSTANT)
    Q_PROPERTY(
        QStringList themeDiagnostics READ appearanceDiagnostics NOTIFY themeDiagnosticsChanged)
    // What the user chose here, whatever the theme file says.
    Q_PROPERTY(QStringList overrides READ overriddenKeys NOTIFY overridesChanged)
    Q_PROPERTY(bool updatingTheme READ isUpdatingTheme NOTIFY updatingThemeChanged)
    Q_PROPERTY(QString sourceName MEMBER sourceName CONSTANT)
    Q_PROPERTY(QString sourceId MEMBER sourceId CONSTANT)
    Q_PROPERTY(QUrl settingsPage MEMBER settingsPage CONSTANT)
    Q_PROPERTY(QUrl promptPage MEMBER promptPage CONSTANT)
    Q_PROPERTY(QUrl loginPage MEMBER loginPage CONSTANT)
    // Whether a grid tells a cell that it sets it aside for later. Before Qt 6.9, it does not.
    Q_PROPERTY(bool gridPools READ gridPools CONSTANT)
    // Requested navigation width in pixels. 0 keeps the default; QML clamps it to the layout.
    Q_PROPERTY(
        int sidebarWidth READ navigationWidth WRITE setSidebarWidth NOTIFY sidebarWidthChanged)
  public:
    explicit System(Provider &source);
    QVariantMap appearance() const { return theme; }
    QString appearancePath() const { return themePath; }
    QStringList appearanceDiagnostics() const { return themeDiagnostics; }
    QStringList overriddenKeys() const { return preferences.keys(); }
    bool isUpdatingTheme() const { return updatingTheme; }
    bool gridPools() const { return QLibraryInfo::version() >= QVersionNumber(6, 9); }
    int navigationWidth() const { return sidebarWidth; }
    void setSidebarWidth(int width);
    Q_INVOKABLE QVariantMap columnColors(const QVariant &sample) const;
    Q_INVOKABLE void reload();
    Q_INVOKABLE void copyText(const QString &text) const;
    Q_INVOKABLE void setPreference(const QString &key, const QVariant &value);
    Q_INVOKABLE void resetAppearance(bool useFile = false);
  signals:
    void themeChanged();
    void themeDiagnosticsChanged();
    void overridesChanged();
    void updatingThemeChanged();
    void sidebarWidthChanged();

  private:
    void watchTheme();

    QVariantMap preferences;
    QVariantMap theme;
    const QString themePath;
    QStringList themeDiagnostics;
    QFileSystemWatcher themeWatcher;
    QTimer reloadTimer;
    bool updatingTheme = false;
    int sidebarWidth = 0;
    QString sourceName, sourceId;
    QUrl settingsPage, promptPage, loginPage;
};
