#include "mpris.h"
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDBusConnection>
#include <QDBusMessage>
void RootAdaptor::Quit() {
    QCoreApplication::quit();
}
static const QString path = "/org/mpris/MediaPlayer2";
static QDBusObjectPath track(const QString &key) {
    return QDBusObjectPath(
        "/org/mpris/MediaPlayer2/t" +
        QString(QCryptographicHash::hash(key.toUtf8(), QCryptographicHash::Sha256).toHex()));
}
QVariantMap Mpris::metadata() const {
    auto &m = p.time.current;
    if (m.title.isEmpty())
        return {};
    return {{"mpris:trackid", QVariant::fromValue(track(m.key))},
            {"mpris:length", m.duration * 1000000LL},
            {"xesam:title", m.title},
            {"xesam:artist", QStringList{m.artist}},
            {"mpris:artUrl", m.art}};
}
Mpris::Mpris(Playback &player, QWindow *window) : QDBusAbstractAdaptor(&player), p(player) {
    new RootAdaptor(p, window);
    auto bus = QDBusConnection::sessionBus();
    if (!bus.registerService("org.mpris.MediaPlayer2.sillage"))
        return;
    bus.registerObject(path, &p, QDBusConnection::ExportAdaptors);
    connect(&p, &Playback::changed, this, [this, bus] {
        auto msg = QDBusMessage::createSignal(path, "org.freedesktop.DBus.Properties",
                                              "PropertiesChanged");
        msg << QString("org.mpris.MediaPlayer2.Player")
            << QVariantMap{{"PlaybackStatus", status()}, {"Volume", volume()},
                           {"Metadata", metadata()},     {"CanControl", can()},
                           {"CanSeek", seekable()},      {"CanPlay", can()},
                           {"CanPause", can()},          {"CanGoNext", can()},
                           {"CanGoPrevious", can()}}
            << QStringList{};
        bus.send(msg);
    });
}
void Mpris::Seek(qlonglong offset) {
    SetPosition(track(p.time.current.key), position() + offset);
}
void Mpris::SetPosition(QDBusObjectPath id, qlonglong value) {
    if (seekable() && id == track(p.time.current.key) && value >= 0 &&
        value <= p.time.current.duration * 1000000LL) {
        p.control(Action::Seek, value / 1000000);
        emit Seeked(value);
    }
}
