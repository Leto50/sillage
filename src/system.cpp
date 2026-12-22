#include "system.h"
#include "theme.h"
#include <QClipboard>
#include <QFileInfo>
#include <QGuiApplication>
#include <QJsonDocument>
#include <QNetworkAccessManager>
#include <QSettings>
#include <QStandardPaths>
#include <algorithm>

namespace {
// Upper bound for a stored value. The layout applies the real limit.
constexpr int MaxSidebarWidth = 1000;
} // namespace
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
    QSettings settings;
    settings.beginGroup("appearance");
    sidebarWidth = std::clamp(settings.value("sidebarWidth").toInt(), 0, MaxSidebarWidth);
    if (settings.contains("preferences")) {
        preferences = QJsonDocument::fromJson(settings.value("preferences").toByteArray())
                          .toVariant()
                          .toMap();
    } else {
        if (settings.value("compact").toString() == "true")
            preferences["density"] = "compact";
        if (settings.value("animations").toString() == "false")
            preferences["motion"] = "off";
        if (!settings.value("accent").toString().isEmpty())
            preferences["accent"] = settings.value("accent");
    }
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
    auto next = Theme::read(themePath, preferences);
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

void System::copyText(const QString &text) const { QGuiApplication::clipboard()->setText(text); }

void System::setPreference(const QString &key, const QVariant &value) {
    if (!theme.contains(key))
        return;
    if (value.toString().isEmpty())
        preferences.remove(key);
    else
        preferences[key] = value;
    QSettings settings;
    settings.beginGroup("appearance");
    settings.setValue("preferences",
                      QJsonDocument::fromVariant(preferences).toJson(QJsonDocument::Compact));
    for (const auto legacy :
         {"animations", "compact", "showSidebar", "showPlayer", "showVolume", "accent"})
        settings.remove(legacy);
    reload();
}

void System::setSidebarWidth(int width) {
    width = std::clamp(width, 0, MaxSidebarWidth);
    if (width == sidebarWidth)
        return;
    sidebarWidth = width;
    QSettings settings;
    if (width)
        settings.setValue("appearance/sidebarWidth", width);
    else
        settings.remove("appearance/sidebarWidth");
    emit sidebarWidthChanged();
}

void System::resetAppearance(bool useFile) {
    setSidebarWidth(0);
    preferences.clear();
    setPreference("mode", useFile ? "custom" : "dark");
}

bool System::prefersLightText(const QImage &sample) const {
    return Theme::prefersLightText(sample);
}

QVariantMap System::columnColors(const QVariant &sample) const {
    return Theme::columnColors(theme, sample.value<QImage>());
}
