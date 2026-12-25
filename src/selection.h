#pragma once
#include "catalog.h"
#include <QSet>

// The songs of a list that the user picked, to do one thing with all of them. A song that leaves
// the list is not picked any more. A library comes in pages, so all of its songs can be picked
// before they are there.
class Selection final : public QObject {
    Q_OBJECT
    // Changes whenever has() may.
    Q_PROPERTY(int revision READ revision NOTIFY changed)
    // Every song of the list, but the marked ones. Without that, the marked songs are the picked
    // ones.
    Q_PROPERTY(bool everything READ everything NOTIFY changed)
    Q_PROPERTY(int marked READ marked NOTIFY changed)
  public:
    explicit Selection(Catalog &list);
    int revision() const { return serial; }
    bool everything() const { return whole; }
    int marked() const { return int(marks.size()); }
    // Two copies of a song in a playlist are two songs. Those that the source does not tell apart
    // go together.
    Q_INVOKABLE bool has(const QVariantMap &song) const;
    // Takes one more song, or leaves it out again.
    Q_INVOKABLE void toggle(const QVariantMap &song);
    // Takes every song from the latest one that the user pointed at to this one. Another range from
    // there takes the place of this one.
    Q_INVOKABLE void extend(const QVariantMap &song);
    // Ends the selection. The next range starts from this song.
    Q_INVOKABLE void start(const QVariantMap &song);
    // Takes the songs of the list, and with `more` those that it has not loaded yet.
    Q_INVOKABLE void all(bool more = false);
    Q_INVOKABLE void clear();
    // The songs left out when everything is picked, and a way back to them.
    Q_INVOKABLE QStringList leftOut() const;
    Q_INVOKABLE void leaveOut(const QStringList &songs);
    // The picked songs that the list has, in its order. The first ones may be enough.
    Q_INVOKABLE QVariantList songs(int most = -1) const;
    // Only their keys, of all of them or of those that can play.
    Q_INVOKABLE QStringList keys(bool playable = false) const;
    // Their playing time in seconds. Zero when one of them does not tell its own.
    Q_INVOKABLE int duration() const;
  signals:
    void changed();

  private:
    void follow();
    void touch();
    int rowOf(const QString &name) const;

    Catalog &list;
    QSet<QString> marks;
    // The marks without the latest range.
    QSet<QString> kept;
    // The song that a range starts from.
    QString anchor;
    bool whole = false;
    int serial = 0;
};
