#pragma once
#include <QStringList>
#include <QVariantMap>

namespace Theme {
struct Result {
    QVariantMap values;
    QStringList diagnostics;
};

Result read(const QString &path, const QVariantMap &preferences = {});
} // namespace Theme
