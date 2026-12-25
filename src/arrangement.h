#pragma once
#include "provider.h"

// The order and the search of a list that Sillage holds whole.
namespace Arrangement {
// What a list shows about an item.
struct Line {
    QString kind, title, version, artist, album;
    int duration = 0;
};
Line line(const Media &media);
Line line(const QVariant &row);

// The places of the lines in this order. Lines that tie keep the order of the list, and those
// without a name or a time come last, reversed or not.
QList<qsizetype> sorted(const QList<Line> &lines, Sorting sorting);

// The words of a query, and the text of a line that they are looked for in. Both go without case,
// accents and punctuation.
QStringList words(const QString &query);
QString text(const Line &line);
bool holds(const QString &text, const QStringList &words);
} // namespace Arrangement
