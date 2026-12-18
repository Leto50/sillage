#pragma once
#include <QByteArray>
#include <QList>
#include <QString>
#include <QStringList>

// What a source knows about a song, used to find the same recording in MusicBrainz.
struct SongIdentity {
    QString recordingId, title, version, album;
    QStringList isrcs, artists;
    int duration = 0;
    bool operator==(const SongIdentity &) const = default;
};

// People behind one recording, as MusicBrainz lists them.
struct SongCredits {
    enum class Group { Performing, Writing, Production };
    struct Person {
        QString id, name;
        Group group;
        QStringList roles;
        bool operator==(const Person &) const = default;
    };
    QString recordingId;
    // Performers first, then writers, then production. A person appears once per group.
    QList<Person> people;
    bool empty() const { return people.isEmpty(); }
};

// MusicBrainz documents and queries, without any network access.
namespace MusicBrainz {
bool validId(const QString &id);
// The ISRC in its canonical form, or nothing when it is malformed.
QString isrc(const QString &text);
// Lucene query for recordings of this song, or nothing when a title and artist search could not
// tell one recording from another.
QString searchQuery(const SongIdentity &song);
// Recordings that match the song, best first. With `identified`, the document answers an ISRC and
// is already about the right recording. Otherwise title, artist and duration must all agree.
QStringList candidates(const QByteArray &document, const SongIdentity &song, bool identified);
SongCredits credits(const QByteArray &document);
} // namespace MusicBrainz
