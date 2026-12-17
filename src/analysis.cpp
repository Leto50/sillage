#include "analysis.h"
#include <QJsonArray>
#include <QRegularExpression>
#include <algorithm>
#include <cmath>

std::optional<MusicalKey> MusicalKey::parse(QStringView text) {
    static const QRegularExpression pattern(
        R"(^\s*([A-Ga-g])\s*([#♯b♭]?)\s*(major|minor|maj|min|m)?\s*$)",
        QRegularExpression::CaseInsensitiveOption);
    const auto match = pattern.matchView(text);
    if (!match.hasMatch())
        return std::nullopt;
    static const QHash<QChar, int> naturals{{'C', 0}, {'D', 2}, {'E', 4}, {'F', 5},
                                            {'G', 7}, {'A', 9}, {'B', 11}};
    const QChar letter = match.capturedView(1).at(0).toUpper();
    const auto accidental = match.capturedView(2);
    const bool sharp = accidental == u"#" || accidental == u"♯";
    const bool flat = !accidental.isEmpty() && !sharp;
    // "m" alone is minor; case matters only for that shorthand, where "M" would mean major.
    const auto mode = match.capturedView(3);
    KeyMode parsed = KeyMode::Unknown;
    if (mode == u"M" || mode.compare(u"maj", Qt::CaseInsensitive) == 0 ||
        mode.compare(u"major", Qt::CaseInsensitive) == 0)
        parsed = KeyMode::Major;
    else if (!mode.isEmpty())
        parsed = KeyMode::Minor;
    MusicalKey key;
    key.tonic = (naturals[letter] + (sharp ? 1 : 0) + (flat ? 11 : 0)) % 12;
    key.mode = parsed;
    key.spelling = QString(letter) + (sharp  ? QStringLiteral("♯")
                                      : flat ? QStringLiteral("♭")
                                             : "");
    return key;
}

QString MusicalKey::camelot() const {
    if (tonic < 0 || tonic > 11 || mode == KeyMode::Unknown)
        return {};
    // Camelot numbers follow the circle of fifths: C major is 8B and its relative A minor is 8A.
    const int relativeMajor = mode == KeyMode::Major ? tonic : (tonic + 3) % 12;
    const int number = (relativeMajor * 7 + 7) % 12 + 1;
    return QString::number(number) + (mode == KeyMode::Major ? 'B' : 'A');
}

QList<float> Waveform::peaks(int count) const {
    if (count <= 0 || energy.isEmpty())
        return {};
    QList<float> result;
    result.reserve(count);
    const qsizetype size = energy.size();
    for (int i = 0; i < count; ++i) {
        const qsizetype from = i * size / count;
        const qsizetype to = std::max(from + 1, (i + 1) * size / count);
        result.append(*std::max_element(energy.cbegin() + from, energy.cbegin() + to));
    }
    return result;
}

namespace AnalysisFormat {
std::optional<double> bpm(const QJsonValue &value) {
    if (!value.isDouble())
        return std::nullopt;
    const double number = value.toDouble();
    if (!std::isfinite(number) || number < MinBpm || number > MaxBpm)
        return std::nullopt;
    return number;
}

std::optional<QList<float>> envelope(const QJsonValue &value) {
    if (!value.isArray())
        return std::nullopt;
    const auto bins = value.toArray();
    if (bins.size() < MinBins || bins.size() > MaxBins)
        return std::nullopt;
    QList<float> result;
    result.reserve(bins.size());
    for (const auto &bin : bins) {
        const double number = bin.toDouble(-1);
        if (!bin.isDouble() || !std::isfinite(number) || number < 0 || number > 1)
            return std::nullopt;
        result.append(float(number));
    }
    return result;
}

bool aligned(const Waveform &waveform, int durationSeconds) {
    if (waveform.empty() || durationSeconds <= 0)
        return false;
    return waveform.duration <= 0 ||
           std::abs(waveform.duration - durationSeconds * 1000LL) <= DurationTolerance;
}
} // namespace AnalysisFormat
