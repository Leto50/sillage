#pragma once
#include "playback.h"
#include <QDBusAbstractAdaptor>
#include <QDBusConnection>
#include <QDBusContext>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QElapsedTimer>
#include <QPointer>
#include <QWindow>

class ArtworkFiles;
class MprisPlayer;

// Owns the MPRIS object, its bus name and its adaptors. Commands from D-Bus are checked here
// before they reach Playback, so unsupported requests never surface as interface warnings.
class Mpris : public QObject, protected QDBusContext {
    Q_OBJECT
  public:
    static constexpr auto path = "/org/mpris/MediaPlayer2";
    static constexpr auto service = "org.mpris.MediaPlayer2.sillage";
    Mpris(Playback &playback, QWindow *window, ArtworkFiles *artwork,
          QDBusConnection bus = QDBusConnection::sessionBus());
    ~Mpris() override;
    bool registered() const { return !name.isEmpty(); }
    QString serviceName() const { return name; }
    // Replies with a D-Bus error when the current call came from the bus.
    void fail(const QString &error, const QString &message);
    void notify(const QDBusMessage &message);

  private:
    QDBusConnection bus;
    QString name;
};

class MprisRoot : public QDBusAbstractAdaptor {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.mpris.MediaPlayer2")
    Q_PROPERTY(QString Identity READ identity CONSTANT)
    Q_PROPERTY(QString DesktopEntry READ desktopEntry CONSTANT)
    Q_PROPERTY(bool CanQuit READ canQuit CONSTANT)
    Q_PROPERTY(bool CanRaise READ canRaise CONSTANT)
    Q_PROPERTY(bool HasTrackList READ hasTrackList CONSTANT)
    Q_PROPERTY(QStringList SupportedUriSchemes READ none CONSTANT)
    Q_PROPERTY(QStringList SupportedMimeTypes READ none CONSTANT)
  public:
    MprisRoot(Mpris &owner, QWindow *window) : QDBusAbstractAdaptor(&owner), window(window) {}
    QString identity() const { return "Sillage"; }
    QString desktopEntry() const { return "sillage"; }
    bool canQuit() const { return true; }
    bool canRaise() const { return window; }
    bool hasTrackList() const { return false; }
    QStringList none() const { return {}; }
  public slots:
    void Raise();
    void Quit();

  private:
    QPointer<QWindow> window;
};

class MprisPlayer : public QDBusAbstractAdaptor {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.mpris.MediaPlayer2.Player")
    // Published as in MPRIS 2.2 so that Position and CanControl keep their change annotations.
    Q_CLASSINFO(
        "D-Bus Introspection",
        "<interface name=\"org.mpris.MediaPlayer2.Player\">\n"
        "  <method name=\"Next\"/>\n"
        "  <method name=\"Previous\"/>\n"
        "  <method name=\"Pause\"/>\n"
        "  <method name=\"PlayPause\"/>\n"
        "  <method name=\"Stop\"/>\n"
        "  <method name=\"Play\"/>\n"
        "  <method name=\"Seek\"><arg direction=\"in\" type=\"x\" name=\"Offset\"/></method>\n"
        "  <method name=\"SetPosition\">\n"
        "    <arg direction=\"in\" type=\"o\" name=\"TrackId\"/>\n"
        "    <arg direction=\"in\" type=\"x\" name=\"Position\"/>\n"
        "  </method>\n"
        "  <method name=\"OpenUri\"><arg direction=\"in\" type=\"s\" name=\"Uri\"/></method>\n"
        "  <signal name=\"Seeked\"><arg type=\"x\" name=\"Position\"/></signal>\n"
        "  <property name=\"PlaybackStatus\" type=\"s\" access=\"read\"/>\n"
        "  <property name=\"LoopStatus\" type=\"s\" access=\"readwrite\"/>\n"
        "  <property name=\"Rate\" type=\"d\" access=\"readwrite\"/>\n"
        "  <property name=\"Shuffle\" type=\"b\" access=\"readwrite\"/>\n"
        "  <property name=\"Metadata\" type=\"a{sv}\" access=\"read\">\n"
        "    <annotation name=\"org.qtproject.QtDBus.QtTypeName\" value=\"QVariantMap\"/>\n"
        "  </property>\n"
        "  <property name=\"Volume\" type=\"d\" access=\"readwrite\"/>\n"
        "  <property name=\"Position\" type=\"x\" access=\"read\">\n"
        "    <annotation name=\"org.freedesktop.DBus.Property.EmitsChangedSignal\" "
        "value=\"false\"/>\n"
        "  </property>\n"
        "  <property name=\"MinimumRate\" type=\"d\" access=\"read\"/>\n"
        "  <property name=\"MaximumRate\" type=\"d\" access=\"read\"/>\n"
        "  <property name=\"CanGoNext\" type=\"b\" access=\"read\"/>\n"
        "  <property name=\"CanGoPrevious\" type=\"b\" access=\"read\"/>\n"
        "  <property name=\"CanPlay\" type=\"b\" access=\"read\"/>\n"
        "  <property name=\"CanPause\" type=\"b\" access=\"read\"/>\n"
        "  <property name=\"CanSeek\" type=\"b\" access=\"read\"/>\n"
        "  <property name=\"CanControl\" type=\"b\" access=\"read\">\n"
        "    <annotation name=\"org.freedesktop.DBus.Property.EmitsChangedSignal\" "
        "value=\"false\"/>\n"
        "  </property>\n"
        "</interface>\n")
    Q_PROPERTY(QString PlaybackStatus READ status)
    Q_PROPERTY(QString LoopStatus READ loop WRITE setLoop)
    Q_PROPERTY(bool Shuffle READ shuffle WRITE setShuffle)
    Q_PROPERTY(QVariantMap Metadata READ metadata)
    Q_PROPERTY(double Volume READ volume WRITE setVolume)
    Q_PROPERTY(qlonglong Position READ position)
    Q_PROPERTY(double Rate READ rate WRITE setRate)
    Q_PROPERTY(double MinimumRate READ rate)
    Q_PROPERTY(double MaximumRate READ rate)
    Q_PROPERTY(bool CanControl READ canControl)
    Q_PROPERTY(bool CanPlay READ canPlay)
    Q_PROPERTY(bool CanPause READ canPause)
    Q_PROPERTY(bool CanGoNext READ canSkip)
    Q_PROPERTY(bool CanGoPrevious READ canSkip)
    Q_PROPERTY(bool CanSeek READ canSeek)
  public:
    static constexpr qint64 second = 1000000;
    // Provider positions have one-second resolution, so smaller jumps are indistinguishable from
    // estimate drift and are not reported as seeks.
    static constexpr qint64 seekTolerance = 2 * second;
    MprisPlayer(Mpris &owner, Playback &playback, ArtworkFiles *artwork);

    QString status() const;
    QString loop() const;
    void setLoop(const QString &value);
    bool shuffle() const { return p.time.shuffle; }
    void setShuffle(bool value);
    QVariantMap metadata() const;
    double volume() const { return qMax(0, p.device.volume) / 100.; }
    void setVolume(double value);
    qlonglong position() const { return qlonglong(p.position()) * second; }
    double rate() const { return 1; }
    // MPRIS treats a rate of zero as a pause request. Other rates are unsupported.
    void setRate(double value) {
        if (value == 0)
            Pause();
    }
    bool canControl() const { return p.supports(Feature::Playback); }
    bool canPlay() const;
    bool canPause() const { return canPlay() && p.canPause(); }
    bool canSkip() const { return canPlay(); }
    bool canSeek() const {
        return canPlay() && p.supports(Feature::Seeking) && p.time.current.duration > 0;
    }
    QDBusObjectPath trackId() const;

  public slots:
    void Play();
    void Pause();
    void PlayPause();
    void Stop();
    void Next();
    void Previous();
    // Parameter names follow the MPRIS specification in introspection data.
    void Seek(qlonglong Offset);
    void SetPosition(const QDBusObjectPath &TrackId, qlonglong Position);
    void OpenUri(const QString &Uri);
  signals:
    void Seeked(qlonglong position);

  private:
    QVariantMap snapshot() const;
    void publish();
    void observe();
    void seek(qlonglong value);
    bool canVolume() const {
        return canPlay() && p.supports(Feature::VolumeControl) && p.device.volume >= 0;
    }

    Mpris &owner;
    Playback &p;
    QPointer<ArtworkFiles> artwork;
    QVariantMap published;
    QString observedTrack;
    qint64 observedPosition = 0;
    bool observedPlaying = false;
    QElapsedTimer observedAt;
};
