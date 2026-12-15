#include "system.h"
#include <QColor>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QStandardPaths>
QNetworkAccessManager *Provider::artworkNetwork(QObject *parent) const {
    return new QNetworkAccessManager(parent);
}
System::System(Provider &source) {
    auto info = source.identity();
    sourceId = info.id;
    sourceName = info.name;
    settingsPage = info.settings;
    promptPage = info.prompt;
    reload();
}
void System::reload() {
    QFile file(QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation) + "/theme.json");
    theme.clear();
    if (file.open(QIODevice::ReadOnly)) {
        auto doc = QJsonDocument::fromJson(file.read(65536));
        if (!doc.isObject())
            emit warning("Fichier theme.json invalide");
        else {
            auto obj = doc.object();
            for (auto key : {"background", "sidebar", "surface", "hover", "border", "text",
                             "secondary", "accent", "onAccent"}) {
                auto value = obj.value(key).toString();
                if (QColor::isValidColorName(value))
                    theme[key] = value;
            }
            if (obj["font"].isString())
                theme["font"] = obj["font"].toString();
            auto number = [&](QString key, int low, int high) {
                if (obj[key].isDouble())
                    theme[key] = qBound(low, obj[key].toInt(), high);
            };
            number("duration", 0, 500);
            number("radius", 0, 24);
            number("size", 11, 18);
            number("spacing", 5, 12);
            number("sidebarWidth", 185, 260);
        }
    }
    emit themeChanged();
}
