#pragma once
#include <QObject>
#include <QSet>
#include <QUrl>
#include <QVariant>
struct Media {
    QString key, title, artist, art, kind;
    int duration = 0, year = 0;
    bool operator==(const Media &) const = default;
    QVariantMap view() const {
        return {{"key", key},   {"title", title},       {"artist", artist}, {"art", art},
                {"kind", kind}, {"duration", duration}, {"year", year}};
    }
};
struct Output {
    QString id, name;
    int volume = -1;
    bool canPause = false;
    bool operator==(const Output &) const = default;
};
enum class Transport { Stopped, Playing, Paused };
enum class Repeat { Off, All, One };
struct Timeline {
    Transport state = Transport::Stopped;
    Repeat repeat = Repeat::Off;
    bool shuffle = false;
    int index = -1, position = 0;
    Media current;
    bool operator==(const Timeline &) const = default;
};
struct QueueItem {
    Media media;
    int index;
    QString id;
};
enum class Connection { Offline, Connecting, Attention, Ready, Failed };
enum class ErrorKind { Connection, Catalog, Playback, Configuration, LocalAudio, Unsupported };
struct ProviderError {
    ErrorKind kind;
    QString message;
};

class ProviderSession : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool connected READ connected NOTIFY changed)
    Q_PROPERTY(QString status MEMBER status NOTIFY changed)
    Q_PROPERTY(bool local READ local NOTIFY changed)
  public:
    Connection connection = Connection::Offline;
    QString status = "Hors ligne";
    bool connected() const { return connection == Connection::Ready; }
    virtual void restore() = 0;
    virtual bool local() const { return false; }
    virtual void useLocal() {}
    virtual void choose(QString id) { emit outputRequested(id); }
  signals:
    void changed();
    void outputRequested(QString id);
    void localStarting();
    void localResolved(QString outputId);
    void localStopped();
    void failure(ProviderError error);
};

class QNetworkAccessManager;
class Provider : public QObject {
    Q_OBJECT
  public:
    enum class Action {
        Play,
        Pause,
        Toggle,
        Stop,
        Next,
        Previous,
        Seek,
        Volume,
        Shuffle,
        RepeatMode,
        Jump
    };
    Q_ENUM(Action)
    enum class Section { Albums, Artists, Tracks, Playlists, Search, Detail };
    Q_ENUM(Section)
    enum class Feature {
        Catalog,
        Searchable,
        Playback,
        Queue,
        Outputs,
        LocalAudio,
        Seeking,
        VolumeControl,
        Shuffling,
        Repeating
    };
    Q_ENUM(Feature)
    struct Identity {
        QString id, name;
        QUrl settings, prompt;
    };
    virtual Identity identity() const = 0;
    virtual QSet<Feature> capabilities() const = 0;
    virtual ProviderSession &sessionState() = 0;
    virtual QNetworkAccessManager *artworkNetwork(QObject *parent) const;
    virtual void browse(int ticket, Section category, QString query, QString parent,
                        int offset) = 0;
    virtual void select(QString id) = 0;
    virtual void play(QString key, QString start, bool shuffle) = 0;
    virtual void enqueue(QString key, bool next) = 0;
    virtual void control(Action action, int value) = 0;
  signals:
    void browseFailed(int ticket);
    void results(int ticket, QList<Media> rows, bool more);
    void outputs(QList<Output> devices);
    void timeline(Timeline state);
    void elapsed(int seconds);
    void upcoming(QList<QueueItem> rows);
    void libraryChanged();
};
using Action = Provider::Action;
using Section = Provider::Section;
using Feature = Provider::Feature;
