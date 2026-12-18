#pragma once
#include <QJsonValue>
#include <QList>
#include <QMetaType>
#include <QString>
#include <QVariantMap>
#include <optional>

// Provider-neutral audio analysis of one recording. Every value is optional: a source that has
// not analyzed a track, or has analyzed only part of it, leaves the rest unknown.

// Where a value came from. V1 sources only relay provider results. Tags and local estimates are
// reserved so that later sources never pass their values off as provider analysis.
enum class AnalysisOrigin { Provider, Tags, Estimate };

enum class KeyMode { Unknown, Major, Minor };

struct MusicalKey {
    // Pitch class of the tonic, C = 0 to B = 11.
    int tonic = -1;
    KeyMode mode = KeyMode::Unknown;
    // The tonic as the source spelled it, with ♯ and ♭, such as "F♯" or "B♭".
    QString spelling;
    bool operator==(const MusicalKey &) const = default;
    // Accepts "F# minor", "Bb Major", "Am", "C" and Unicode accidentals. A key without a mode
    // keeps an unknown mode: major is never assumed.
    static std::optional<MusicalKey> parse(QStringView text);
    // Open Key notation is not used. Camelot needs a known mode, otherwise it is empty.
    QString camelot() const;
};

struct TrackAnalysis {
    // Beats per minute, fractional when the source says so. Unknown is empty, never zero.
    std::optional<double> bpm;
    std::optional<MusicalKey> key;
    // Provenance shown to the user, such as the provider that supplied the values.
    QString source;
    AnalysisOrigin origin = AnalysisOrigin::Provider;
    // Source fields that Sillage does not interpret, kept as received.
    QVariantMap extra;
    bool empty() const { return !bpm && !key; }
    bool operator==(const TrackAnalysis &) const = default;
};
Q_DECLARE_METATYPE(TrackAnalysis)

// A precalculated loudness envelope: RMS energy per bin, normalized to 0..1, with the bins evenly
// covering the recording. It is not PCM, a spectrum or beat timing.
struct Waveform {
    QList<float> energy;
    // Length of the recording that the bins cover, in milliseconds. 0 when the source omits it.
    qint64 duration = 0;
    // Opaque identity of the analyzed edition, such as a provider mapping. Empty when unknown.
    QString edition;
    QString source;
    AnalysisOrigin origin = AnalysisOrigin::Provider;
    bool empty() const { return energy.isEmpty(); }
    bool operator==(const Waveform &) const = default;
    // Maximum of each of `count` equal slices, so short peaks stay visible when narrowed.
    QList<float> peaks(int count) const;
};
Q_DECLARE_METATYPE(Waveform)

namespace AnalysisFormat {
// Accepted tempo range. Values outside it are treated as unknown.
constexpr double MinBpm = 1, MaxBpm = 999;
// Accepted envelope sizes. Music Assistant 2.10.16 returns 1800 bins.
constexpr int MinBins = 2, MaxBins = 16384;
// A waveform whose duration differs from the playing item by more than this is another edition.
constexpr qint64 DurationTolerance = 2000;
// A finite JSON number within the accepted range.
std::optional<double> bpm(const QJsonValue &value);
// A JSON array of finite numbers between 0 and 1. Anything else rejects the whole envelope.
std::optional<QList<float>> envelope(const QJsonValue &value);
// Whether a waveform can be drawn against an item of this many seconds.
bool aligned(const Waveform &waveform, int durationSeconds);
} // namespace AnalysisFormat
