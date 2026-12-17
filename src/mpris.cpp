#include "mpris.h"
#include "artwork.h"
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDBusError>
#include <QDBusMessage>
#include <cmath>

namespace {
const QString playerInterface = "org.mpris.MediaPlayer2.Player";
const QString noTrack = "/org/mpris/MediaPlayer2/TrackList/NoTrack";
QString failed() {
    return QDBusError::errorString(QDBusError::Failed);
}
} // namespace

Mpris::Mpris(Playback &playback, QWindow *window, ArtworkFiles *artwork, QDBusConnection bus)
    : QObject(&playback), bus(std::move(bus)) {
    new MprisRoot(*this, window);
    new MprisPlayer(*this, playback, artwork);
    if (!this->bus.isConnected() ||
        !this->bus.registerObject(path, this, QDBusConnection::ExportAdaptors)) {
        qWarning("MPRIS is unavailable: the D-Bus session bus cannot export %s", path);
        return;
    }
    // A second instance must stay discoverable without replacing the first one.
    const QString instance =
        QString(service) + ".instance" + QString::number(QCoreApplication::applicationPid());
    for (const auto &candidate : {QString(service), instance}) {
        if (this->bus.registerService(candidate)) {
            name = candidate;
            return;
        }
    }
    qWarning("MPRIS is unavailable: no D-Bus name could be registered");
    this->bus.unregisterObject(path);
}

Mpris::~Mpris() {
    if (!registered())
        return;
    bus.unregisterService(name);
    bus.unregisterObject(path);
}

void Mpris::fail(const QString &error, const QString &message) {
    if (calledFromDBus())
        sendErrorReply(error, message);
}

void Mpris::notify(const QDBusMessage &message) {
    if (registered())
        bus.send(message);
}

void MprisRoot::Raise() {
    if (!window)
        return;
    window->setWindowStates(window->windowStates() & ~Qt::WindowMinimized);
    window->show();
    window->raise();
    window->requestActivate();
}

void MprisRoot::Quit() {
    QCoreApplication::quit();
}

MprisPlayer::MprisPlayer(Mpris &owner, Playback &playback, ArtworkFiles *artwork)
    : QDBusAbstractAdaptor(&owner), owner(owner), p(playback), artwork(artwork) {
    if (artwork) {
        artwork->request(p.time.current.art);
        connect(artwork, &ArtworkFiles::changed, this, &MprisPlayer::publish);
    }
    published = snapshot();
    observe();
    connect(&p, &Playback::changed, this, [this] {
        if (this->artwork)
            this->artwork->request(p.time.current.art);
        publish();
        observe();
    });
    connect(&p, &Playback::tick, this, &MprisPlayer::observe);
}

QString MprisPlayer::status() const {
    switch (p.time.state) {
    case Transport::Playing:
        return "Playing";
    case Transport::Paused:
        return "Paused";
    case Transport::Stopped:
        break;
    }
    return "Stopped";
}

QString MprisPlayer::loop() const {
    switch (p.time.repeat) {
    case Repeat::One:
        return "Track";
    case Repeat::All:
        return "Playlist";
    case Repeat::Off:
        break;
    }
    return "None";
}

void MprisPlayer::setLoop(const QString &value) {
    static const QHash<QString, Repeat> modes{
        {"None", Repeat::Off}, {"Track", Repeat::One}, {"Playlist", Repeat::All}};
    const auto mode = modes.constFind(value);
    if (mode != modes.cend() && canPlay() && p.supports(Feature::Repeating) &&
        *mode != p.time.repeat)
        p.control(Action::RepeatMode, int(*mode));
}

void MprisPlayer::setShuffle(bool value) {
    if (canPlay() && p.supports(Feature::Shuffling) && value != p.time.shuffle)
        p.control(Action::Shuffle, value);
}

void MprisPlayer::setVolume(double value) {
    if (canVolume() && !std::isnan(value))
        p.control(Action::Volume, qRound(qBound(0., value, 1.) * 100));
}

bool MprisPlayer::canPlay() const {
    return p.canPlay() && (!p.time.current.key.isEmpty() || p.time.state == Transport::Playing);
}

QDBusObjectPath MprisPlayer::trackId() const {
    const auto &key = p.time.current.key;
    if (key.isEmpty())
        return QDBusObjectPath(noTrack);
    // Media keys are opaque and may contain characters that are invalid in object paths. The queue
    // index is left out because shuffling and queue edits move it without changing the track.
    const auto digest = QCryptographicHash::hash(key.toUtf8(), QCryptographicHash::Sha256).toHex();
    return QDBusObjectPath("/sillage/track/t" + QString::fromLatin1(digest.left(32)));
}

QVariantMap MprisPlayer::metadata() const {
    const auto &m = p.time.current;
    QVariantMap data{{"mpris:trackid", QVariant::fromValue(trackId())}};
    if (m.key.isEmpty())
        return data;
    if (m.duration > 0)
        data["mpris:length"] = qlonglong(m.duration) * second;
    if (!m.title.isEmpty())
        data["xesam:title"] = m.title;
    QStringList artists;
    for (const auto &credit : m.artists)
        if (!credit.title.isEmpty())
            artists << credit.title;
    if (artists.isEmpty() && !m.artist.isEmpty())
        artists << m.artist;
    if (!artists.isEmpty())
        data["xesam:artist"] = artists;
    if (!m.album.title.isEmpty())
        data["xesam:album"] = m.album.title;
    if (artwork && !artwork->current().isEmpty())
        data["mpris:artUrl"] = artwork->current().toString(QUrl::FullyEncoded);
    return data;
}

QVariantMap MprisPlayer::snapshot() const {
    return {{"PlaybackStatus", status()}, {"LoopStatus", loop()},   {"Shuffle", shuffle()},
            {"Metadata", metadata()},     {"Volume", volume()},     {"CanPlay", canPlay()},
            {"CanPause", canPause()},     {"CanGoNext", canSkip()}, {"CanGoPrevious", canSkip()},
            {"CanSeek", canSeek()}};
}

void MprisPlayer::publish() {
    const auto current = snapshot();
    QVariantMap changed;
    for (auto it = current.cbegin(); it != current.cend(); ++it)
        if (published.value(it.key()) != it.value())
            changed.insert(it.key(), it.value());
    published = current;
    if (changed.isEmpty())
        return;
    auto message = QDBusMessage::createSignal(Mpris::path, "org.freedesktop.DBus.Properties",
                                              "PropertiesChanged");
    message << playerInterface << changed << QStringList();
    owner.notify(message);
}

// Reports position changes that are inconsistent with the transport state, whichever client or
// provider caused them, once Playback has observed the new position.
void MprisPlayer::observe() {
    const auto track = trackId().path();
    const qint64 now = position();
    if (track == observedTrack && observedAt.isValid()) {
        qint64 expected =
            observedPosition + (observedPlaying ? observedAt.nsecsElapsed() / 1000 : 0);
        if (p.time.current.duration > 0)
            expected = qMin(expected, qlonglong(p.time.current.duration) * second);
        if (qAbs(now - expected) >= seekTolerance)
            emit Seeked(now);
    }
    observedTrack = track;
    observedPosition = now;
    observedPlaying = p.time.state == Transport::Playing;
    observedAt.start();
}

void MprisPlayer::Play() {
    if (canPlay() && p.time.state != Transport::Playing)
        p.control(Action::Play);
}

void MprisPlayer::Pause() {
    if (canPause() && p.time.state == Transport::Playing)
        p.control(Action::Pause);
}

void MprisPlayer::PlayPause() {
    if (!canPlay()) {
        owner.fail(failed(), "No track can be played on the current output.");
        return;
    }
    // Toggle matches the interface transport button. An output without pause support stops
    // instead, and the provider decides whether Play resumes from the same position.
    p.control(Action::Toggle);
}

void MprisPlayer::Stop() {
    if (!canControl()) {
        owner.fail(QDBusError::errorString(QDBusError::NotSupported),
                   "This source cannot be controlled.");
        return;
    }
    if (p.canPlay() && p.time.state != Transport::Stopped)
        p.control(Action::Stop);
}

void MprisPlayer::Next() {
    if (canSkip())
        p.control(Action::Next);
}

void MprisPlayer::Previous() {
    if (canSkip())
        p.control(Action::Previous);
}

void MprisPlayer::Seek(qlonglong Offset) {
    if (!canSeek())
        return;
    const qlonglong length = qlonglong(p.time.current.duration) * second;
    const qlonglong current = position();
    // Compare before adding so that extreme offsets from clients cannot overflow.
    if (Offset > length - current)
        Next();
    else
        seek(Offset < -current ? 0 : current + Offset);
}

void MprisPlayer::SetPosition(const QDBusObjectPath &TrackId, qlonglong Position) {
    if (canSeek() && TrackId == trackId() && Position >= 0 &&
        Position <= qlonglong(p.time.current.duration) * second)
        seek(Position);
}

void MprisPlayer::seek(qlonglong value) {
    const qlonglong seconds =
        qMin((value + second / 2) / second, qlonglong(p.time.current.duration));
    p.control(Action::Seek, int(seconds));
}

void MprisPlayer::OpenUri(const QString &) {
    owner.fail(QDBusError::errorString(QDBusError::NotSupported), "Sillage does not open URIs.");
}
