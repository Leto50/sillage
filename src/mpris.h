#pragma once
#include "playback.h"
#include <QDBusAbstractAdaptor>
#include <QDBusObjectPath>
#include <QWindow>
class RootAdaptor : public QDBusAbstractAdaptor {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.mpris.MediaPlayer2")
    Q_PROPERTY(QString Identity READ identity CONSTANT)
    Q_PROPERTY(bool CanQuit READ yes CONSTANT)
    Q_PROPERTY(bool CanRaise READ yes CONSTANT)
    Q_PROPERTY(bool HasTrackList READ no CONSTANT)
    Q_PROPERTY(QStringList SupportedUriSchemes READ empty CONSTANT)
    Q_PROPERTY(QStringList SupportedMimeTypes READ empty CONSTANT)
  public:
    RootAdaptor(Playback &p, QWindow *w) : QDBusAbstractAdaptor(&p), window(w) {}
    QString identity() const { return "Sillage"; }
    bool yes() const { return true; }
    bool no() const { return false; }
    QStringList empty() const { return {}; }
  public slots:
    void Raise() {
        window->showNormal();
        window->requestActivate();
    }
    void Quit();

  private:
    QWindow *window;
};
class Mpris : public QDBusAbstractAdaptor {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.mpris.MediaPlayer2.Player")
    Q_PROPERTY(QString PlaybackStatus READ status)
    Q_PROPERTY(QVariantMap Metadata READ metadata)
    Q_PROPERTY(double Volume READ volume WRITE setVolume)
    Q_PROPERTY(qlonglong Position READ position)
    Q_PROPERTY(bool CanControl READ can)
    Q_PROPERTY(bool CanPlay READ can)
    Q_PROPERTY(bool CanPause READ canPause)
    Q_PROPERTY(bool CanGoNext READ can)
    Q_PROPERTY(bool CanGoPrevious READ can)
    Q_PROPERTY(bool CanSeek READ seekable)
    Q_PROPERTY(double Rate READ one WRITE setRate)
    Q_PROPERTY(double MinimumRate READ one)
    Q_PROPERTY(double MaximumRate READ one)
  public:
    Mpris(Playback &p, QWindow *w);
    bool can() const { return p.canPlay(); }
    bool canPause() const { return p.canPause(); }
    bool seekable() const {
        return can() && p.supports(Feature::Seeking) && p.time.current.duration > 0;
    }
    double one() const { return 1; }
    void setRate(double) {}
    QString status() const {
        return p.time.state == Transport::Playing  ? "Playing"
               : p.time.state == Transport::Paused ? "Paused"
                                                   : "Stopped";
    }
    double volume() const { return qMax(0, p.device.volume) / 100.; }
    void setVolume(double v) { p.control(Action::Volume, qRound(qBound(0., v, 1.) * 100)); }
    qlonglong position() const { return p.position() * 1000000LL; }
    QVariantMap metadata() const;
  public slots:
    void Play() { p.control(Action::Play); }
    void Pause() {
        if (canPause())
            p.control(Action::Pause);
    }
    void PlayPause() {
        if (canPause() || p.time.state != Transport::Playing)
            p.control(Action::Toggle);
    }
    void Stop() { p.control(Action::Stop); }
    void Next() { p.control(Action::Next); }
    void Previous() { p.control(Action::Previous); }
    void Seek(qlonglong offset);
    void SetPosition(QDBusObjectPath id, qlonglong value);
    void OpenUri(QString) {}
  signals:
    void Seeked(qlonglong position);

  private:
    Playback &p;
};
