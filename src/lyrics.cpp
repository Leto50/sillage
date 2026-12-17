#include "lyrics.h"
#include <QRegularExpression>
#include <algorithm>
#include <optional>

QVariantMap LyricLine::view() const {
    QVariantList timedWords;
    for (const auto &word : words)
        timedWords.append(
            QVariantMap{{"start", word.start}, {"end", word.end}, {"text", word.text}});
    return {{"start", start}, {"end", end},          {"text", text},
            {"voice", voice}, {"words", timedWords}, {"secondary", secondary},
            {"gap", gap()}};
}

namespace {
struct Stamp {
    qint64 ms = 0;
    int step = 1000;
};

// [mm:ss], [mm:ss.x], [mm:ss.xx], [mm:ss.xxx] and the [mm:ss:xx] variant.
std::optional<Stamp> parseStamp(QStringView value) {
    static const QRegularExpression pattern(R"(^\s*(\d{1,3}):(\d{1,2})(?:[.:](\d{1,3}))?\s*$)");
    const auto match = pattern.matchView(value);
    if (!match.hasMatch())
        return std::nullopt;
    const int seconds = match.capturedView(2).toInt();
    if (seconds >= 60)
        return std::nullopt;
    Stamp stamp{match.capturedView(1).toLongLong() * 60000 + seconds * 1000};
    if (const auto fraction = match.capturedView(3); !fraction.isEmpty()) {
        static constexpr int steps[] = {100, 10, 1};
        stamp.step = steps[fraction.size() - 1];
        stamp.ms += fraction.toInt() * stamp.step;
    }
    return stamp;
}

QStringList normalizedLines(QStringView text) {
    QString copy = text.toString();
    if (copy.startsWith(QChar(0xFEFF)))
        copy.remove(0, 1);
    copy.replace(QLatin1String("\r\n"), QLatin1String("\n"));
    copy.replace(QLatin1Char('\r'), QLatin1Char('\n'));
    return copy.split(QLatin1Char('\n'));
}

// Metadata such as [ar:Artist] or [offset:+250]. Keys never start with a digit, unlike timestamps.
const QRegularExpression &idTag() {
    static const QRegularExpression pattern(R"(^\[(#[^\]]*|([A-Za-z][A-Za-z0-9_]*)\s*:(.*))\]$)");
    return pattern;
}

struct Entry {
    LyricLine line;
    // Word tags before their line start resolve once the line start is known.
    QList<bool> wordsFromLine;
    int order = 0;
};

struct Body {
    QString text, voice;
    QList<LyricWord> words;
    QList<bool> wordsFromLine;
    int step = 0;
};

Body parseBody(QStringView rest) {
    static const QRegularExpression voicePrefix(R"(^\s*(v\d{1,2})\s*:\s*)");
    static const QRegularExpression wordTag(R"(<(\d{1,3}:\d{1,2}(?:[.:]\d{1,3})?)>)");
    Body body;
    if (const auto match = voicePrefix.matchView(rest); match.hasMatch()) {
        body.voice = match.captured(1).toLower();
        rest = rest.sliced(match.capturedLength());
    }
    auto tags = wordTag.globalMatchView(rest);
    if (!tags.hasNext()) {
        body.text = rest.trimmed().toString();
        return body;
    }
    struct Tag {
        Stamp stamp;
        qsizetype begin, end;
    };
    QList<Tag> found;
    while (tags.hasNext()) {
        const auto match = tags.next();
        if (const auto stamp = parseStamp(match.capturedView(1)))
            found.append({*stamp, match.capturedStart(), match.capturedEnd()});
    }
    if (found.isEmpty()) {
        body.text = rest.trimmed().toString();
        return body;
    }
    if (const auto lead = rest.first(found.first().begin); !lead.trimmed().isEmpty()) {
        body.words.append({-1, -1, lead.toString()});
        body.wordsFromLine.append(true);
    }
    for (qsizetype i = 0; i < found.size(); ++i) {
        const auto &tag = found[i];
        body.step = body.step ? qMin(body.step, tag.stamp.step) : tag.stamp.step;
        const auto stop = i + 1 < found.size() ? found[i + 1].begin : rest.size();
        const auto word = rest.sliced(tag.end, stop - tag.end);
        if (!word.trimmed().isEmpty()) {
            body.words.append({tag.stamp.ms, -1, word.toString()});
            body.wordsFromLine.append(false);
        } else if (!body.words.isEmpty() && body.words.last().end < 0) {
            // A tag followed by nothing ends the previous word.
            body.words.last().end = tag.stamp.ms;
        }
    }
    for (const auto &word : std::as_const(body.words))
        body.text += word.text;
    body.text = body.text.trimmed();
    return body;
}

Lyrics plainLyrics(const QStringList &rows, bool skipTags) {
    Lyrics result;
    for (const auto &row : rows) {
        const auto text = row.trimmed();
        if (skipTags && idTag().matchView(text).hasMatch())
            continue;
        // Keep a single blank line between stanzas.
        if (text.isEmpty() && (result.lines.isEmpty() || result.lines.last().text.isEmpty()))
            continue;
        result.lines.append({-1, -1, text});
    }
    while (!result.lines.isEmpty() && result.lines.last().text.isEmpty())
        result.lines.removeLast();
    return result;
}

void assignEnds(QList<LyricLine> &lines, const QList<QList<bool>> &wordsFromLine,
                qint64 durationMs) {
    // Background vocals overlap their lead line, so only lead lines end the previous line.
    QList<qint64> leads;
    for (const auto &line : std::as_const(lines))
        if (!line.secondary)
            leads.append(line.start);
    for (qsizetype i = 0; i < lines.size(); ++i) {
        auto &line = lines[i];
        const auto next = std::upper_bound(leads.cbegin(), leads.cend(), line.start);
        line.end = next != leads.cend() ? *next : durationMs > line.start ? durationMs : -1;
        for (qsizetype w = 0; w < line.words.size(); ++w) {
            auto &word = line.words[w];
            if (wordsFromLine[i].value(w))
                word.start = line.start;
            if (word.end < 0)
                word.end = w + 1 < line.words.size() ? line.words[w + 1].start : line.end;
        }
    }
}
} // namespace

namespace LyricsFormat {
Lyrics fromPlain(QStringView text) {
    return plainLyrics(normalizedLines(text), false);
}

Lyrics fromLrc(QStringView text, qint64 durationMs) {
    const auto rows = normalizedLines(text);
    Lyrics result;
    QList<Entry> entries;
    qint64 offset = 0, length = -1;
    int content = 0, timed = 0, step = 0;
    std::optional<qint64> previous;
    static const QRegularExpression background(R"(^\[bg\s*:(.*)\]$)",
                                               QRegularExpression::CaseInsensitiveOption);
    for (const auto &row : rows) {
        const QStringView line = QStringView(row).trimmed();
        if (line.isEmpty())
            continue;
        QList<Stamp> stamps;
        qsizetype pos = 0;
        while (pos < line.size() && line[pos] == QLatin1Char('[')) {
            const auto close = line.indexOf(QLatin1Char(']'), pos);
            if (close < 0)
                break;
            const auto stamp = parseStamp(line.sliced(pos + 1, close - pos - 1));
            if (!stamp)
                break;
            stamps.append(*stamp);
            pos = close + 1;
            while (pos < line.size() && line[pos].isSpace())
                ++pos;
        }
        if (stamps.isEmpty()) {
            if (const auto bg = background.matchView(line); bg.hasMatch()) {
                auto body = parseBody(bg.capturedView(1));
                if (body.text.isEmpty() || !previous)
                    continue;
                const qint64 start = body.wordsFromLine.value(0, true) || body.words.isEmpty()
                                         ? *previous
                                         : body.words.first().start;
                LyricLine secondary{start, -1, body.text, body.voice, body.words, true};
                entries.append({secondary, body.wordsFromLine, int(entries.size())});
                if (body.step)
                    step = step ? qMin(step, body.step) : body.step;
                continue;
            }
            if (const auto tag = idTag().matchView(line); tag.hasMatch()) {
                const auto key = tag.capturedView(2).toString().toLower();
                const auto value = tag.capturedView(3).trimmed();
                if (key == QLatin1String("offset"))
                    offset = value.toLongLong();
                else if (key == QLatin1String("la") || key == QLatin1String("lang") ||
                         key == QLatin1String("language"))
                    result.language = value.toString();
                else if (key == QLatin1String("length"))
                    if (const auto stamp = parseStamp(value))
                        length = stamp->ms;
                continue;
            }
            // Untimed text inside timed lyrics stays where it was written.
            ++content;
            entries.append({{previous.value_or(0), -1, line.toString()}, {}, int(entries.size())});
            continue;
        }
        ++content;
        ++timed;
        auto body = parseBody(line.sliced(pos));
        if (body.step)
            step = step ? qMin(step, body.step) : body.step;
        for (const auto &stamp : std::as_const(stamps)) {
            step = step ? qMin(step, stamp.step) : stamp.step;
            entries.append({{stamp.ms, -1, body.text, body.voice, body.words},
                            body.wordsFromLine,
                            int(entries.size())});
        }
        previous = stamps.last().ms;
    }
    if (timed == 0 || timed * 2 < content) {
        auto plain = plainLyrics(rows, true);
        plain.language = result.language;
        return plain;
    }
    // A positive LRC offset makes lyrics appear sooner.
    for (auto &entry : entries) {
        const auto shift = [offset](qint64 ms) {
            return ms < 0 ? ms : qMax<qint64>(0, ms - offset);
        };
        entry.line.start = shift(entry.line.start);
        for (auto &word : entry.line.words) {
            word.start = shift(word.start);
            word.end = shift(word.end);
        }
    }
    std::stable_sort(entries.begin(), entries.end(),
                     [](const Entry &a, const Entry &b) { return a.line.start < b.line.start; });
    QList<LyricLine> lines;
    QList<QList<bool>> wordsFromLine;
    for (const auto &entry : std::as_const(entries)) {
        const auto &line = entry.line;
        // Identical lines at one time are duplicates. Consecutive gaps form a single gap.
        bool duplicate = false;
        for (auto l = lines.crbegin(); l != lines.crend() && l->start == line.start; ++l)
            duplicate = duplicate || *l == line;
        if (duplicate || (line.gap() && !lines.isEmpty() && lines.last().gap()))
            continue;
        lines.append(line);
        wordsFromLine.append(entry.wordsFromLine);
    }
    if (std::none_of(lines.cbegin(), lines.cend(), [](const LyricLine &l) { return !l.gap(); }))
        return {};
    const qint64 lastStart = std::ranges::max(lines, {}, [](const LyricLine &l) {
                                 return l.gap() ? -1 : l.start;
                             }).start;
    const bool doubtful =
        durationMs > 0 && (lastStart > durationMs + DurationTolerance ||
                           (length > 0 && qAbs(length - durationMs) > DurationTolerance));
    if (doubtful) {
        Lyrics plain;
        plain.language = result.language;
        plain.timingRejected = true;
        for (const auto &line : std::as_const(lines))
            if (!line.gap())
                plain.lines.append({-1, -1, line.text, line.voice, {}, line.secondary});
        return plain;
    }
    assignEnds(lines, wordsFromLine, durationMs);
    result.lines = std::move(lines);
    result.precision = step;
    result.timing = std::any_of(result.lines.cbegin(), result.lines.cend(),
                                [](const LyricLine &l) { return !l.words.isEmpty(); })
                        ? LyricsTiming::Word
                        : LyricsTiming::Line;
    return result;
}

Lyrics choose(QStringView synced, QStringView plain, qint64 durationMs) {
    auto timed = fromLrc(synced, durationMs);
    if (timed.timing != LyricsTiming::None)
        return timed;
    auto fallback = fromLrc(plain, durationMs);
    if (fallback.timing != LyricsTiming::None)
        return fallback;
    if (fallback.empty())
        return timed;
    fallback.timingRejected = fallback.timingRejected || timed.timingRejected;
    return fallback;
}
} // namespace LyricsFormat
