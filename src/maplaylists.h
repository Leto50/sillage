#pragma once
#include "provider.h"
#include "session.h"

// Playlist edits of Music Assistant. The server changes library playlists only, and runs additions
// and removals as background tasks after it has answered.
class MaPlaylists final : public QObject {
    Q_OBJECT
  public:
    explicit MaPlaylists(Session &session) : session(session) {}
    // Granted to this account: library.write, then library.manage.
    bool writer = false, manager = false;
    // Music services that let the server edit the tracks of their playlists.
    void setProviders(const QJsonArray &providers);
    // Remembers what the server says about a playlist, also under the address that asked for it.
    // True when the rights may have changed.
    bool learn(const QJsonObject &item, const QString &alias = {});
    std::optional<PlaylistRights> rights(const QString &key) const;
    // True once after an edit that cached tracks may not show.
    bool takeStale(const QString &key) { return stale.remove(key); }
    void create(int ticket, const QString &name);
    void rename(int ticket, const QString &key, const QString &name);
    void add(int ticket, const QString &key, const QStringList &media);
    void remove(int ticket, const QList<PlaylistOccurrence> &rows);
    void erase(int ticket, const QString &key);
    void handle(const QString &name, const QString &id, const QJsonValue &data);
    void reset();
  signals:
    void edited(int ticket, QJsonObject playlist, int added);
    void failed(int ticket);
    void problem(QString message);
    // What an event or the list of services changed.
    void learned();
    void removed(QString key);

  private:
    struct Facts {
        // Library ID, and identity at the service that holds the playlist.
        QString id, origin;
        QStringList providers;
        bool editable = false;
        // Music Assistant keeps the playlist itself, so its name and existence are its own.
        bool own = false;
        // Since 2.11, playlists have owners, who may rename them without managing the library.
        bool owners = false, restricted = false, collaborative = false;
        QString owner;
        bool operator==(const Facts &) const = default;
    };
    struct Watch {
        std::function<void()> done, failed;
    };
    using Failure = std::function<void()>;
    static Facts describe(const QJsonObject &item);
    Failure refusal(int ticket);
    void tracks(const QString &id, bool fresh, std::function<void(QJsonArray)> done,
                Failure failed);
    // Reads the playlist and checks that it is still the one the user saw.
    void confirm(const QString &key, std::function<void(QJsonObject)> done, Failure failed);
    void follow(const QJsonValue &task, std::function<void()> done, Failure failed);
    void ask(const QString &task);
    void settle(const QJsonValue &task);

    Session &session;
    QHash<QString, Facts> facts;
    QHash<QString, Watch> tasks;
    QSet<QString> stale, editors;
    bool editorsKnown = false;
};
