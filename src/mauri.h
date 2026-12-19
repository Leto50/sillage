#pragma once
#include <QString>

// Music Assistant addresses media as provider://kind/id.
struct MediaUri {
    QString provider, kind, id;
    bool valid() const { return !provider.isEmpty() && !kind.isEmpty() && !id.isEmpty(); }
};
inline MediaUri parseMediaUri(const QString &uri) {
    const auto sep = uri.indexOf("://");
    const auto slash = uri.indexOf('/', sep + 3);
    if (sep < 1 || slash < 0)
        return {};
    return {uri.left(sep), uri.sliced(sep + 3, slash - sep - 3), uri.sliced(slash + 1)};
}
inline QString mediaUri(const QString &provider, const QString &kind, const QString &id) {
    if (provider.isEmpty() || kind.isEmpty() || id.isEmpty())
        return {};
    return provider + "://" + kind + "/" + id;
}
