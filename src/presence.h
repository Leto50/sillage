#pragma once
#include "provider.h"
#include <QJsonObject>

// Pure construction of the Discord activity from playback state and the user's choices.
namespace Presence {
struct Settings {
    bool title = true, artist = true, album = true, progress = true, link = false;
    bool showPaused = false;
    // "track", "icon" or "none".
    QString artwork = "track";
    QString details = "{title}";
    QString state = "{artist}";
};

// Limits that Discord applies to activity text and addresses.
constexpr int textLimit = 128;
constexpr int imageLimit = 256;
constexpr int linkLimit = 512;
// Key of the Sillage icon among the art assets of the Discord application.
constexpr auto iconAsset = "sillage";

// Accepts literal text and the {title}, {artist} and {album} placeholders.
bool validTemplate(const QString &pattern);
// Drops the separators around placeholders that have no value.
QString expand(const QString &pattern, const QString &title, const QString &artist,
               const QString &album);
// The address if anyone may see it, or an empty string. Only plain HTTPS addresses of public
// hosts qualify, without credentials, ports, query parameters or fragments.
QString publicUrl(const QString &address, int limit);
// An empty object when nothing must be shown. `now` is in milliseconds since the Unix epoch.
QJsonObject activity(const Timeline &time, int position, const Settings &settings, qint64 now);
// Equal activities, ignoring timestamp differences below the position resolution.
bool equivalent(const QJsonObject &left, const QJsonObject &right);
} // namespace Presence
