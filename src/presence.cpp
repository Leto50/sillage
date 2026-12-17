#include "presence.h"
#include <QHostAddress>
#include <QJsonArray>
#include <QRegularExpression>
#include <QUrl>

namespace {
constexpr int listening = 2;
// Provider positions have one-second resolution, so smaller shifts are estimate drift.
constexpr qint64 timestampTolerance = 2000;

const QRegularExpression &placeholder() {
    static const QRegularExpression pattern("\\{(title|artist|album)\\}");
    return pattern;
}

// Discord refuses text shorter than two characters and longer than the limit.
QString fit(QString text) {
    if (text.isEmpty())
        return {};
    if (text.size() > Presence::textLimit) {
        int end = Presence::textLimit - 1;
        if (text.at(end - 1).isHighSurrogate())
            --end;
        text = text.left(end) + QChar(0x2026);
    }
    return text.size() < 2 ? text + QChar(0x200B) : text;
}

bool privateHost(const QString &host) {
    static const QStringList suffixes{
        ".local",   ".localhost", ".lan",     ".home",  ".internal", ".intranet",    ".corp",
        ".private", ".test",      ".invalid", ".onion", ".arpa",     ".localdomain", ".ts.net"};
    QHostAddress literal;
    const auto label = host.section('.', -1);
    return literal.setAddress(host) || !host.contains('.') || label.isEmpty() ||
           label[0].isDigit() ||
           std::ranges::any_of(suffixes, [&](const QString &s) { return host.endsWith(s); });
}
} // namespace

bool Presence::validTemplate(const QString &pattern) {
    auto rest = pattern;
    rest.remove(placeholder());
    return pattern.size() <= textLimit && !rest.contains('{') && !rest.contains('}');
}

QString Presence::expand(const QString &pattern, const QString &title, const QString &artist,
                         const QString &album) {
    static const QString opening = "([", closing = ")]";
    QString result, expected;
    // Literal text, without the closing half of a bracket whose opening half was left out.
    const auto keep = [&](QStringView literal) {
        for (const QChar c : literal) {
            if (const auto i = opening.indexOf(c); i >= 0)
                expected += closing[i];
            else if (const auto j = closing.indexOf(c); j >= 0 && pattern.contains(opening[j])) {
                if (!expected.endsWith(c))
                    continue;
                expected.chop(1);
            }
            result += c;
        }
    };
    // Dropped text still closes the brackets that were written.
    const auto drop = [&](QStringView literal) {
        for (const QChar c : literal)
            if (expected.endsWith(c)) {
                expected.chop(1);
                result += c;
            }
    };
    qsizetype from = 0;
    bool first = true, closed = false;
    for (auto it = placeholder().globalMatch(pattern); it.hasNext(); first = false) {
        const auto match = it.next();
        const auto literal = QStringView(pattern).mid(from, match.capturedStart() - from);
        from = match.capturedEnd();
        const auto name = match.captured(1);
        const auto value = (name == "title"    ? title
                            : name == "artist" ? artist
                                               : album)
                               .simplified();
        // A separator only belongs between two values, a prefix only before the first placeholder.
        const bool joined = first || !result.isEmpty();
        closed = joined && !value.isEmpty();
        if (value.isEmpty()) {
            drop(literal);
            continue;
        }
        if (joined)
            keep(literal);
        result += value;
    }
    if (first)
        return pattern.simplified();
    const auto rest = QStringView(pattern).mid(from);
    if (closed)
        keep(rest);
    else
        drop(rest);
    return result.simplified();
}

QString Presence::publicUrl(const QString &address, int limit) {
    const QUrl url(address, QUrl::StrictMode);
    if (!url.isValid() || url.scheme() != "https" || !url.userInfo().isEmpty() || url.hasQuery() ||
        url.hasFragment() || (url.port() != -1 && url.port() != 443))
        return {};
    auto host = url.host().toLower();
    if (host.endsWith('.'))
        host.chop(1);
    // Server image proxies stay private even when the server has a public name.
    if (privateHost(host) || url.path().contains("imageproxy", Qt::CaseInsensitive))
        return {};
    const auto encoded = url.toString(QUrl::FullyEncoded);
    return encoded.size() <= limit ? encoded : QString();
}

QJsonObject Presence::activity(const Timeline &time, int position, const Settings &settings,
                               qint64 now) {
    const auto &media = time.current;
    const bool paused = time.state == Transport::Paused;
    if (media.key.isEmpty() || time.state == Transport::Stopped || (paused && !settings.showPaused))
        return {};

    const auto title = settings.title ? media.title : QString();
    const auto artist = settings.artist ? media.artist : QString();
    const auto album = settings.album ? media.album.title : QString();
    QJsonObject result{{"type", listening}, {"instance", false}};

    const auto details = fit(expand(settings.details, title, artist, album));
    if (!details.isEmpty())
        result["details"] = details;
    auto state = expand(settings.state, title, artist, album);
    if (paused)
        state = state.isEmpty() ? "Paused" : "Paused · " + state;
    if (const auto text = fit(state); !text.isEmpty())
        result["state"] = text;

    // A paused track carries no timer, and an unknown duration never yields an end.
    if (settings.progress && !paused) {
        const qint64 start = now - qint64(position) * 1000;
        QJsonObject timestamps{{"start", start}};
        if (media.duration > 0)
            timestamps["end"] = start + qint64(media.duration) * 1000;
        result["timestamps"] = timestamps;
    }

    if (settings.artwork != "none") {
        const auto cover =
            settings.artwork == "track" ? publicUrl(media.publicArt, imageLimit) : QString();
        QJsonObject assets{{"large_image", cover.isEmpty() ? QString(iconAsset) : cover}};
        if (const auto text = fit(album.simplified()); !text.isEmpty())
            assets["large_text"] = text;
        result["assets"] = assets;
    }

    // A media page names the track, so it needs every text field to be shared.
    if (settings.link && settings.title && settings.artist && settings.album)
        if (const auto url = publicUrl(media.publicLink, linkLimit); !url.isEmpty())
            result["buttons"] = QJsonArray{QJsonObject{{"label", "Open track"}, {"url", url}}};
    return result;
}

bool Presence::equivalent(const QJsonObject &left, const QJsonObject &right) {
    auto first = left, second = right;
    const auto a = first.take("timestamps").toObject(), b = second.take("timestamps").toObject();
    if (first != second || a.keys() != b.keys())
        return false;
    return std::ranges::all_of(a.keys(), [&](const QString &key) {
        return qAbs(a[key].toInteger() - b[key].toInteger()) < timestampTolerance;
    });
}
