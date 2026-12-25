#pragma once
#include <QJsonValue>
#include <QRegularExpression>
#include <QString>
#include <utility>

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
inline QString itemUri(const QJsonValue &item, const QString &kind) {
    const auto uri = item["uri"].toString();
    if (const auto ref = parseMediaUri(uri); ref.valid() && ref.kind == kind)
        return uri;
    return mediaUri(item["provider"].toString(), kind, item["item_id"].toString());
}
// Apple Music leaves the album or the artists out of many songs. The server then writes their name
// in place of their ID, and such an ID finds nothing. Real ones are numbers, or start with a short
// prefix for the items of an account.
inline bool standsForName(const QString &provider, const QString &id) {
    static const QRegularExpression real(R"(^(?:\d+|(?:a|i|l|p|r|pl|ra)\.[A-Za-z0-9_-]+)$)");
    return provider.startsWith("apple_music") && !real.match(id).hasMatch();
}
// Since 2.11, the server cuts the content of a playlist, an album or an artist after 500 entries.
// Earlier versions ignore this argument and return everything.
inline const std::pair<QString, QJsonValue> everything{"limit", 0};
