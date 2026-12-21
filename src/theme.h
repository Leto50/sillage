#pragma once
#include <QImage>
#include <QStringList>
#include <QVariantMap>

namespace Theme {
struct Result {
    QVariantMap values;
    QStringList diagnostics;
};

bool prefersLightText(const QImage &sample);
Result read(const QString &path, const QVariantMap &preferences = {});
} // namespace Theme
