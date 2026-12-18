#include "credits.h"
#include <QCoreApplication>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <algorithm>
#include <optional>
#include <tuple>

namespace {
constexpr int toleranceMs = 3000;
using Group = SongCredits::Group;

QString label(const char *text) {
    return QCoreApplication::translate("Credits", text);
}

// Titles and names compared without case, width variants, spacing or punctuation.
QString comparable(const QString &text) {
    static const QRegularExpression guests(
        R"(\s*[\(\[]\s*(feat\.?|ft\.?|featuring|with)\s[^\)\]]*[\)\]])",
        QRegularExpression::CaseInsensitiveOption);
    auto plain = text.normalized(QString::NormalizationForm_KC);
    plain.remove(guests);
    QString result;
    for (const auto c : plain.toCaseFolded())
        if (c.isLetterOrNumber() || c.isMark() || c.isSurrogate())
            result.append(c);
    // A title made only of symbols still identifies itself.
    return result.isEmpty() ? plain.trimmed() : result;
}

QString quoted(QString text) {
    text.replace('\\', "\\\\").replace('"', "\\\"");
    return '"' + text + '"';
}

struct Role {
    Group group;
    const char *name;
};
std::optional<Role> roleOf(const QString &type, bool work) {
    static const QHash<QString, Role> recording{
        {"vocal", {Group::Performing, QT_TRANSLATE_NOOP("Credits", "Vocals")}},
        {"instrument", {Group::Performing, QT_TRANSLATE_NOOP("Credits", "Instruments")}},
        {"performer", {Group::Performing, QT_TRANSLATE_NOOP("Credits", "Performer")}},
        {"performing orchestra", {Group::Performing, QT_TRANSLATE_NOOP("Credits", "Orchestra")}},
        {"conductor", {Group::Performing, QT_TRANSLATE_NOOP("Credits", "Conductor")}},
        {"arranger", {Group::Writing, QT_TRANSLATE_NOOP("Credits", "Arranger")}},
        {"instrument arranger", {Group::Writing, QT_TRANSLATE_NOOP("Credits", "Arranger")}},
        {"vocal arranger", {Group::Writing, QT_TRANSLATE_NOOP("Credits", "Vocal arranger")}},
        {"orchestrator", {Group::Writing, QT_TRANSLATE_NOOP("Credits", "Orchestrator")}},
        {"producer", {Group::Production, QT_TRANSLATE_NOOP("Credits", "Producer")}},
        {"mix", {Group::Production, QT_TRANSLATE_NOOP("Credits", "Mixing engineer")}},
        {"mastering", {Group::Production, QT_TRANSLATE_NOOP("Credits", "Mastering engineer")}},
        {"recording", {Group::Production, QT_TRANSLATE_NOOP("Credits", "Recording engineer")}},
        {"engineer", {Group::Production, QT_TRANSLATE_NOOP("Credits", "Engineer")}},
        {"audio", {Group::Production, QT_TRANSLATE_NOOP("Credits", "Audio engineer")}},
        {"sound", {Group::Production, QT_TRANSLATE_NOOP("Credits", "Sound engineer")}},
        {"balance", {Group::Production, QT_TRANSLATE_NOOP("Credits", "Balance engineer")}},
        {"editor", {Group::Production, QT_TRANSLATE_NOOP("Credits", "Editor")}},
        {"programming", {Group::Production, QT_TRANSLATE_NOOP("Credits", "Programming")}},
        {"remixer", {Group::Production, QT_TRANSLATE_NOOP("Credits", "Remixer")}}};
    static const QHash<QString, Role> writing{
        {"composer", {Group::Writing, QT_TRANSLATE_NOOP("Credits", "Composer")}},
        {"lyricist", {Group::Writing, QT_TRANSLATE_NOOP("Credits", "Lyricist")}},
        {"writer", {Group::Writing, QT_TRANSLATE_NOOP("Credits", "Songwriter")}},
        {"librettist", {Group::Writing, QT_TRANSLATE_NOOP("Credits", "Librettist")}}};
    const auto &roles = work ? writing : recording;
    const auto found = roles.constFind(type);
    return found == roles.cend() ? std::nullopt : std::optional(*found);
}

// MusicBrainz qualifies a role with attributes: the instrument, the kind of vocals, or words
// such as "additional" and "executive".
QStringList roleNames(const QString &type, const Role &role, const QJsonArray &attributes) {
    QStringList qualifiers, names;
    for (const auto &value : attributes) {
        const auto text = value.toString();
        static const QStringList modifiers{"additional", "assistant", "associate", "co",
                                           "executive",  "guest",     "solo",      "minor"};
        if (text.isEmpty())
            continue;
        if (modifiers.contains(text))
            qualifiers << text;
        else if (type == "instrument" || type == "vocal")
            names << text;
    }
    if (names.isEmpty())
        names << label(role.name);
    for (auto &name : names) {
        if (!qualifiers.isEmpty())
            name = qualifiers.join(' ') + ' ' + name.toLower();
        name[0] = name[0].toUpper();
    }
    return names;
}

void collect(const QJsonArray &relations, bool work, SongCredits &credits) {
    for (const auto &value : relations) {
        const auto relation = value.toObject();
        const auto type = relation["type"].toString();
        if (relation.contains("work")) {
            collect(relation["work"].toObject()["relations"].toArray(), true, credits);
            continue;
        }
        const auto artist = relation["artist"].toObject();
        const auto id = artist["id"].toString(), name = artist["name"].toString();
        const auto role = roleOf(type, work);
        if (!role || id.isEmpty() || name.isEmpty())
            continue;
        auto person = std::ranges::find_if(credits.people, [&](const auto &known) {
            return known.id == id && known.group == role->group;
        });
        if (person == credits.people.end()) {
            credits.people.append({id, name, role->group, {}});
            person = credits.people.end() - 1;
        }
        for (const auto &title : roleNames(type, *role, relation["attributes"].toArray()))
            if (!person->roles.contains(title))
                person->roles << title;
    }
}
} // namespace

bool MusicBrainz::validId(const QString &id) {
    static const QRegularExpression format(
        R"(\A[0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12}\z)",
        QRegularExpression::CaseInsensitiveOption);
    return format.match(id).hasMatch();
}

QString MusicBrainz::isrc(const QString &text) {
    static const QRegularExpression format(R"(\A[A-Z]{2}[A-Z0-9]{3}[0-9]{7}\z)");
    const auto code = QString(text).remove('-').trimmed().toUpper();
    return format.match(code).hasMatch() ? code : QString();
}

QString MusicBrainz::searchQuery(const SongIdentity &song) {
    // Sources keep "Live" or "Taylor's Version" beside the title, where a search by title would
    // find another recording. Only these versions share the credits of the original.
    static const QRegularExpression original(
        R"(\A\W*((\d{4}|digital|digitally|remaster|remastered|explicit|clean|album|single|original|version)\W*)*\z)",
        QRegularExpression::CaseInsensitiveOption);
    if (song.title.isEmpty() || song.artists.value(0).isEmpty() || song.duration <= 0 ||
        !original.match(song.version).hasMatch())
        return {};
    const qint64 duration = song.duration * 1000LL;
    return QString("recording:%1 AND artistname:%2 AND dur:[%3 TO %4]")
        .arg(quoted(song.title), quoted(song.artists.first()))
        .arg(qMax(0LL, duration - toleranceMs))
        .arg(duration + toleranceMs);
}

QStringList MusicBrainz::candidates(const QByteArray &document, const SongIdentity &song,
                                    bool identified) {
    struct Match {
        QString id;
        bool otherAlbum;
        qint64 distance;
    };
    QList<Match> matches;
    const auto title = comparable(song.title), album = comparable(song.album);
    QStringList artists;
    for (const auto &artist : song.artists)
        artists << comparable(artist);
    for (const auto &value : QJsonDocument::fromJson(document)["recordings"].toArray()) {
        const auto recording = value.toObject();
        const auto id = recording["id"].toString();
        if (!validId(id))
            continue;
        const auto length = recording["length"].toInteger();
        const auto distance =
            length > 0 && song.duration > 0 ? qAbs(length - song.duration * 1000LL) : toleranceMs;
        if (!identified) {
            const auto credited = recording["artist-credit"].toArray();
            const bool sameArtist = std::ranges::any_of(credited, [&](const QJsonValue &credit) {
                return artists.contains(comparable(credit["name"].toString())) ||
                       artists.contains(comparable(credit["artist"]["name"].toString()));
            });
            // A comment marks another version, such as live or karaoke, unless it only tells
            // apart masters of the same performance.
            static const QRegularExpression sameSong(
                R"(\A\s*(explicit|clean|dolby atmos( mix)?)(\s*,\s*(explicit|clean|dolby atmos( mix)?))*\s*\z|\A\z)",
                QRegularExpression::CaseInsensitiveOption);
            if (length <= 0 || distance > toleranceMs || !sameArtist ||
                comparable(recording["title"].toString()) != title ||
                !sameSong.match(recording["disambiguation"].toString()).hasMatch())
                continue;
        }
        const auto releases = recording["releases"].toArray();
        const bool sameAlbum =
            !album.isEmpty() && std::ranges::any_of(releases, [&](const QJsonValue &release) {
                return comparable(release["title"].toString()) == album;
            });
        matches.append({id, !sameAlbum, distance});
    }
    std::ranges::stable_sort(matches, {}, [](const Match &match) {
        return std::tuple(match.otherAlbum, match.distance);
    });
    QStringList ids;
    for (const auto &match : matches)
        ids << match.id;
    return ids;
}

SongCredits MusicBrainz::credits(const QByteArray &document) {
    const auto recording = QJsonDocument::fromJson(document).object();
    SongCredits credits;
    credits.recordingId = recording["id"].toString();
    if (!validId(credits.recordingId))
        return {};
    collect(recording["relations"].toArray(), false, credits);
    std::ranges::stable_sort(credits.people, {}, &SongCredits::Person::group);
    return credits;
}
