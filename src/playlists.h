#pragma once
#include "playback.h"
#include <QQueue>

// Edits the source's playlists for the interface. Edits run one after another, since a position or
// a count read during one edit is wrong during the next.
class PlaylistEditor final : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool available READ available CONSTANT)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    // Changes whenever rights or pending edits may have changed.
    Q_PROPERTY(int revision READ revision NOTIFY changed)
    // Playlists that accept tracks, for the chooser.
    Q_PROPERTY(Catalog *choices READ choiceModel CONSTANT)
    Q_PROPERTY(bool listing READ listing NOTIFY changed)
    Q_PROPERTY(bool listingFailed READ listingFailed NOTIFY changed)
  public:
    PlaylistEditor(Playback &playback, Provider &source);
    bool available() const { return playback.supports(Feature::PlaylistEditing); }
    bool busy() const { return !edits.isEmpty(); }
    int revision() const { return serial; }
    Catalog *choiceModel() { return &choices; }
    bool listing() const { return ticket >= 0; }
    bool listingFailed() const { return failedListing; }
    Q_INVOKABLE bool canCreate() const;
    Q_INVOKABLE bool accepts(QString kind) const;
    // The rights on this playlist, with `known` false while the source has not described it.
    Q_INVOKABLE QVariantMap rights(QString key) const;
    Q_INVOKABLE bool canRemove(QString playlist, QString entry, QString key) const;
    // Lists the playlists that accept tracks.
    Q_INVOKABLE void list();
    Q_INVOKABLE void create(QString name, QStringList media = {});
    Q_INVOKABLE void rename(QString key, QString name);
    Q_INVOKABLE void add(QString key, QString title, QStringList media);
    // Rows of one playlist, each by its entry and its media. They leave it in one edit.
    Q_INVOKABLE void remove(QString playlist, QStringList entries, QStringList media);
    Q_INVOKABLE void erase(QString key, QString title);
  signals:
    void changed();
    // What the source confirmed, in words for the user.
    void notice(QString message);
    // An empty playlist that the user asked for.
    void created(QVariantMap playlist);
    void renamed(QString key, QString title);
    void removed(QString key);
    // The source went away, and what the user was choosing with it.
    void dismissed();

  private:
    enum class Kind { Create, Rename, Add, Remove, Erase };
    struct Edit {
        Kind kind;
        QString key, title;
        QStringList media = {}, entries = {};
        // This playlist was just made for these tracks.
        bool fresh = false;
    };
    bool online() const { return available() && source.sessionState().connected(); }
    bool pending(const QString &key) const;
    static QString tidy(const QString &name) { return name.simplified().left(200); }
    void submit(Edit edit);
    void run();
    void finish(const Media &playlist, int added);
    void next();
    void touch();
    void drop();
    void listPage(int offset);

    Playback &playback;
    Provider &source;
    Catalog choices;
    // The first one is at the source.
    QQueue<Edit> edits;
    int running = -1, ticket = -1, serial = 0;
    QList<Media> found;
    bool failedListing = false;
};
