#include "system.h"
#include "theme.h"
#include <QFileInfo>
#include <QNetworkAccessManager>
#include <QStandardPaths>
QNetworkAccessManager *Provider::artworkNetwork(QObject *parent) const {
    return new QNetworkAccessManager(parent);
}
System::System(Provider &source)
    : themePath(QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation) +
                "/theme.json") {
    auto info = source.identity();
    sourceId = info.id;
    sourceName = info.name;
    settingsPage = info.settings;
    promptPage = info.prompt;
    reloadTimer.setSingleShot(true);
    reloadTimer.setInterval(120);
    const auto scheduleReload = [this] { reloadTimer.start(); };
    connect(&themeWatcher, &QFileSystemWatcher::fileChanged, this, scheduleReload);
    connect(&themeWatcher, &QFileSystemWatcher::directoryChanged, this, scheduleReload);
    connect(&reloadTimer, &QTimer::timeout, this, &System::reload);
    reload();
}

void System::watchTheme() {
    // Follow the closest existing parent so first-time creation and atomic saves are detected.
    QFileInfo directory(QFileInfo(themePath).absolutePath());
    while (!directory.isDir()) {
        const auto parent = directory.absolutePath();
        if (parent == directory.absoluteFilePath())
            break;
        directory.setFile(parent);
    }
    const auto path = directory.absoluteFilePath();
    const auto watched = themeWatcher.directories();
    if (!watched.contains(path) && themeWatcher.addPath(path) && !watched.isEmpty())
        themeWatcher.removePaths(watched);
    if (QFileInfo(themePath).isFile() && !themeWatcher.files().contains(themePath))
        themeWatcher.addPath(themePath);
}

void System::reload() {
    reloadTimer.stop();
    watchTheme();
    auto next = Theme::read(themePath);
    if (theme != next.values) {
        updatingTheme = true;
        emit updatingThemeChanged();
        theme.swap(next.values);
        emit themeChanged();
        updatingTheme = false;
        emit updatingThemeChanged();
    }
    if (themeDiagnostics != next.diagnostics) {
        themeDiagnostics.swap(next.diagnostics);
        for (const auto &message : themeDiagnostics)
            qWarning().noquote() << themePath << message;
        emit themeDiagnosticsChanged();
    }
}
