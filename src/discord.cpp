#include "discord.h"
#include <QDateTime>
#include <QJsonArray>
#include <QRegularExpression>
#include <QSettings>

#ifndef SILLAGE_DISCORD_APPLICATION_ID
#define SILLAGE_DISCORD_APPLICATION_ID ""
#endif

namespace {
constexpr auto group = "discord";

const QVariantMap &defaults() {
    static const Presence::Settings initial;
    static const QVariantMap values{{"enabled", false},
                                    {"title", initial.title},
                                    {"artist", initial.artist},
                                    {"album", initial.album},
                                    {"progress", initial.progress},
                                    {"link", initial.link},
                                    {"paused", initial.showPaused ? "show" : "hide"},
                                    {"artwork", initial.artwork},
                                    {"details", initial.details},
                                    {"state", initial.state}};
    return values;
}

// The value in its canonical type, or an invalid value when the setting must be refused.
QVariant checked(const QString &key, const QVariant &value) {
    const auto text = value.toString();
    if (!defaults().contains(key))
        return {};
    if (defaults()[key].typeId() == QMetaType::Bool) {
        if (value.typeId() == QMetaType::Bool || text == "true" || text == "false")
            return value.toBool();
        return {};
    }
    const bool valid = key == "artwork"  ? text == "track" || text == "icon" || text == "none"
                       : key == "paused" ? text == "hide" || text == "show"
                                         : Presence::validTemplate(text);
    return valid ? QVariant(text) : QVariant();
}
} // namespace

QString DiscordPresence::defaultClientId() {
    const auto id =
        qEnvironmentVariable("SILLAGE_DISCORD_APPLICATION_ID", SILLAGE_DISCORD_APPLICATION_ID);
    static const QRegularExpression snowflake("^[0-9]{17,20}$");
    return snowflake.match(id).hasMatch() ? id : QString();
}

DiscordPresence::DiscordPresence(Playback &playback, Options opts, QObject *parent)
    : QObject(parent), playback(playback), options(std::move(opts)),
      ipc(options.roots, options.timing), values(defaults()) {
    QSettings stored;
    stored.beginGroup(group);
    for (const auto &key : defaults().keys())
        if (const auto value = checked(key, stored.value(key));
            stored.contains(key) && value.isValid())
            values[key] = value;
    clock.start();
    pending.setSingleShot(true);
    connect(&pending, &QTimer::timeout, this, &DiscordPresence::publish);
    connect(&ipc, &DiscordIpc::stateChanged, this, [this] {
        if (ipc.state() != DiscordIpc::State::Ready) {
            sent = {};
            pending.stop();
        }
        emit statusChanged();
    });
    connect(&ipc, &DiscordIpc::ready, this, [this] {
        problem.clear();
        emit statusChanged();
        schedule(false);
    });
    connect(&ipc, &DiscordIpc::refused, this, [this](const QString &message) {
        problem = message;
        emit statusChanged();
    });
    connect(&playback, &Playback::changed, this, [this] {
        schedule(false);
        emit previewChanged();
    });
    // Positions arrive here, so seeks are noticed without any timer of our own.
    connect(&playback, &Playback::tick, this, [this] { schedule(false); });
}

void DiscordPresence::start() {
    active = true;
    connectOrClose();
    emit statusChanged();
}

QString DiscordPresence::status() const {
    if (!enabled())
        return "disabled";
    if (!active)
        return "inactive";
    if (options.clientId.isEmpty())
        return "unconfigured";
    switch (ipc.state()) {
    case DiscordIpc::State::Ready:
        return problem.isEmpty() ? "connected" : "error";
    case DiscordIpc::State::Rejected:
        return "error";
    case DiscordIpc::State::Unavailable:
        return "unavailable";
    default:
        return "connecting";
    }
}

Presence::Settings DiscordPresence::choices() const {
    Presence::Settings result;
    result.title = values["title"].toBool();
    result.artist = values["artist"].toBool();
    result.album = values["album"].toBool();
    result.progress = values["progress"].toBool();
    result.link = values["link"].toBool();
    result.showPaused = values["paused"] == "show";
    result.artwork = values["artwork"].toString();
    result.details = values["details"].toString();
    result.state = values["state"].toString();
    return result;
}

QJsonObject DiscordPresence::current() const {
    return Presence::activity(playback.time, playback.position(), choices(),
                              QDateTime::currentMSecsSinceEpoch());
}

QVariantMap DiscordPresence::preview() const {
    Timeline time = playback.time;
    const bool sample = time.current.key.isEmpty();
    if (sample) {
        time.current = {"sample", "Song title", "Artist name", "", "track", 210};
        time.current.album.title = "Album name";
        time.current.publicArt = time.current.publicLink = "https://example.org/sample";
    }
    if (sample || time.state == Transport::Stopped)
        time.state = Transport::Playing;
    const auto activity = Presence::activity(time, 0, choices(), 0);
    const auto assets = activity["assets"].toObject();
    const auto image = assets["large_image"].toString();
    return {{"sample", sample},
            {"hidden", activity.isEmpty()},
            {"details", activity["details"].toString()},
            {"state", activity["state"].toString()},
            {"album", assets["large_text"].toString()},
            {"image", image.isEmpty()                ? "none"
                      : image == Presence::iconAsset ? "icon"
                                                     : "track"},
            {"art", sample ? QString() : time.current.art},
            {"progress", activity.contains("timestamps")},
            {"button", activity.contains("buttons")}};
}

bool DiscordPresence::set(const QString &key, const QVariant &value) {
    const auto next = checked(key, value);
    if (!next.isValid())
        return false;
    if (values[key] == next)
        return true;
    values[key] = next;
    QSettings stored;
    stored.beginGroup(group);
    stored.setValue(key, next);
    // Turning something on can wait for the rate limit. Any other change may hide data.
    apply(!(next.typeId() == QMetaType::Bool && next.toBool()) && next != "show");
    return true;
}

void DiscordPresence::reset() {
    // Restoring the display options never turns sharing on or off.
    const auto sharing = values["enabled"];
    values = defaults();
    values["enabled"] = sharing;
    QSettings stored;
    stored.beginGroup(group);
    stored.remove("");
    stored.setValue("enabled", sharing);
    apply(true);
}

void DiscordPresence::apply(bool mayHide) {
    emit settingsChanged();
    emit previewChanged();
    connectOrClose();
    emit statusChanged();
    schedule(true, mayHide);
}

void DiscordPresence::connectOrClose() {
    const bool wanted = active && enabled() && !options.clientId.isEmpty();
    const auto state = ipc.state();
    if (!wanted) {
        ipc.close();
        return;
    }
    if (state == DiscordIpc::State::Closed || state == DiscordIpc::State::Rejected) {
        problem.clear();
        ipc.open(options.clientId);
    }
}

void DiscordPresence::schedule(bool userChange, bool mayHide) {
    if (ipc.state() != DiscordIpc::State::Ready) {
        userPending = hidePending = false;
        return;
    }
    userPending = userPending || userChange;
    hidePending = hidePending || mayHide;
    if (Presence::equivalent(current(), sent)) {
        pending.stop();
        userPending = hidePending = false;
    } else if (userChange)
        pending.start(0);
    else if (!pending.isActive())
        pending.start(options.coalesceMs);
}

void DiscordPresence::publish() {
    if (ipc.state() != DiscordIpc::State::Ready)
        return;
    const auto next = current();
    if (Presence::equivalent(next, sent)) {
        userPending = hidePending = false;
        return;
    }
    const auto now = clock.elapsed();
    while (!updates.isEmpty() && now - updates.first() >= options.windowMs)
        updates.removeFirst();
    // One slot stays free so that a settings change is never held back by track changes.
    const int limit = options.updatesPerWindow - (userPending ? 0 : 1);
    if (updates.size() >= limit) {
        // Data the user just hid must not stay visible: dropping the connection removes it.
        if (hidePending && !sent.isEmpty())
            ipc.restart();
        else
            pending.start(int(updates[updates.size() - limit] + options.windowMs - now));
        return;
    }
    updates << now;
    userPending = hidePending = false;
    sent = next;
    if (!problem.isEmpty()) {
        problem.clear();
        emit statusChanged();
    }
    ipc.setActivity(next);
}
