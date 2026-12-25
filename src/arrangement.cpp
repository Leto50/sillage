#include "arrangement.h"
#include <QCollator>
#include <algorithm>
#include <numeric>
#include <vector>

namespace {
// A name without what comes before its first letter or digit: "(I Can't Get No) Satisfaction" goes
// with the I. A name without any stays as it is.
QString bare(const QString &name) {
    qsizetype start = 0;
    while (start < name.size()) {
        const bool pair = name[start].isHighSurrogate() && start + 1 < name.size();
        const char32_t code = pair ? QChar::surrogateToUcs4(name[start], name[start + 1])
                                   : char32_t(name[start].unicode());
        if (QChar::isLetterOrNumber(code))
            return name.sliced(start);
        start += pair ? 2 : 1;
    }
    return name.trimmed();
}
QString name(const Arrangement::Line &line, Order order) {
    if (order == Order::ByArtist)
        return bare(line.artist);
    if (order == Order::ByAlbum)
        return bare(line.album);
    return bare(line.version.isEmpty() ? line.title : line.title + ' ' + line.version);
}
// Letters that no accent makes, as they are typed on most keyboards.
QString plain(QChar letter) {
    static const QHash<QChar, QString> letters{{u'œ', "oe"}, {u'æ', "ae"}, {u'ø', "o"},
                                               {u'đ', "d"},  {u'ð', "d"},  {u'ł', "l"},
                                               {u'ħ', "h"},  {u'ı', "i"},  {u'þ', "th"}};
    return letters.value(letter, letter);
}
QString fold(const QString &text) {
    QString folded;
    folded.reserve(text.size());
    for (const QChar c : text.normalized(QString::NormalizationForm_KD).toCaseFolded()) {
        if (c.isSpace())
            folded += ' ';
        else if (c.isLetterOrNumber() && c.unicode() >= 0x80)
            folded += plain(c);
        else if (c.isLetterOrNumber() || c.isSurrogate())
            folded += c;
    }
    return folded;
}
} // namespace

Arrangement::Line Arrangement::line(const Media &media) {
    return {media.kind,   media.title,       media.version,
            media.artist, media.album.title, media.duration};
}
Arrangement::Line Arrangement::line(const QVariant &row) {
    const auto item = row.toMap();
    const auto word = [&item](const char *field) { return item.value(field).toString(); };
    return {word("kind"),
            word("title"),
            word("version"),
            word("artist"),
            item.value("album").toMap().value("title").toString(),
            item.value("duration").toInt()};
}

QList<qsizetype> Arrangement::sorted(const QList<Line> &lines, Sorting sorting) {
    QList<qsizetype> places(lines.size());
    std::iota(places.begin(), places.end(), 0);
    if (sorting.order == Order::AsListed)
        return places;
    // Sorts the places of the lines that tell something. The others stay behind them.
    const auto sort = [&](auto tells, auto compare) {
        const auto rest = std::ranges::stable_partition(places, tells).begin();
        std::stable_sort(places.begin(), rest, [&](qsizetype a, qsizetype b) {
            return sorting.reversed ? compare(b, a) < 0 : compare(a, b) < 0;
        });
        return places;
    };
    if (sorting.order == Order::ByDuration)
        return sort(
            [&](qsizetype place) { return lines[place].duration > 0; },
            [&](qsizetype a, qsizetype b) { return lines[a].duration - lines[b].duration; });

    QCollator collator;
    // The C locale compares the codes of the letters, and puts É after Z.
    if (collator.locale().language() == QLocale::C)
        collator.setLocale(QLocale(QLocale::English));
    collator.setCaseSensitivity(Qt::CaseInsensitive);
    collator.setNumericMode(true);
    QList<bool> named;
    std::vector<QCollatorSortKey> keys;
    keys.reserve(lines.size());
    for (const auto &line : lines) {
        const auto words = name(line, sorting.order);
        named << !words.isEmpty();
        keys.push_back(collator.sortKey(words));
    }
    return sort([&](qsizetype place) { return named[place]; },
                [&](qsizetype a, qsizetype b) { return keys[a].compare(keys[b]); });
}

QStringList Arrangement::words(const QString &query) {
    return fold(query).split(' ', Qt::SkipEmptyParts);
}
QString Arrangement::text(const Line &line) {
    // The owner of a playlist is not what the user looks for in it.
    const auto artist = line.kind == "playlist" ? QString() : fold(line.artist);
    return QStringList{fold(line.title), fold(line.version), artist, fold(line.album)}.join('\n');
}
bool Arrangement::holds(const QString &text, const QStringList &words) {
    return std::ranges::all_of(words, [&](const QString &word) { return text.contains(word); });
}
