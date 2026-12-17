#pragma once
#include <QList>
#include <QMetaType>
#include <QString>
#include <QVariant>

// Provider-neutral lyrics. Times are milliseconds from the start of the recording and -1 means
// that the source supplied no time.
struct LyricWord {
    qint64 start = -1, end = -1;
    // Words keep their surrounding spaces, so concatenating them reproduces the line.
    QString text;
    bool operator==(const LyricWord &) const = default;
};

struct LyricLine {
    qint64 start = -1, end = -1;
    QString text;
    // Singer tag from enhanced LRC ("v1", "v2"), empty when the source names none.
    QString voice;
    QList<LyricWord> words;
    // Background or secondary vocals sung over the lead line.
    bool secondary = false;
    bool operator==(const LyricLine &) const = default;
    // A timed line without text marks an instrumental passage.
    bool gap() const { return start >= 0 && text.isEmpty(); }
    QVariantMap view() const;
};

enum class LyricsTiming { None, Line, Word };

struct Lyrics {
    LyricsTiming timing = LyricsTiming::None;
    QList<LyricLine> lines;
    // Provenance shown to the user, such as the provider or tag that supplied the text.
    QString source;
    // Language declared by the source. Sillage never guesses or translates it.
    QString language;
    // Smallest time step in the source, in milliseconds (1000, 100, 10 or 1). 0 when untimed.
    int precision = 0;
    // The source had timings, but they did not fit this recording and were discarded.
    bool timingRejected = false;
    bool empty() const { return lines.isEmpty(); }
    bool operator==(const Lyrics &) const = default;
};
Q_DECLARE_METATYPE(Lyrics)

namespace LyricsFormat {
// Timings that end later than the recording by more than this are treated as another version.
constexpr qint64 DurationTolerance = 5000;
// Parses LRC: multiple timestamps per line, [offset:], [la:], enhanced <mm:ss.xx> word tags,
// "v1:" voice prefixes and [bg:] background lines. Text with too few timed lines is plain.
Lyrics fromLrc(QStringView text, qint64 durationMs = 0);
Lyrics fromPlain(QStringView text);
// Prefers timed lyrics from either field and falls back to plain text.
Lyrics choose(QStringView synced, QStringView plain, qint64 durationMs = 0);
} // namespace LyricsFormat
