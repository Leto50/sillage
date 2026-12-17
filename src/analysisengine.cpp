#include "analysisengine.h"
#include <QLocale>
#include <cmath>

AnalysisEngine::AnalysisEngine(Playback &playback, Provider &provider)
    : playback(playback), provider(provider),
      analysisSupported(playback.supports(Feature::Analysis)),
      waveformSupported(playback.supports(Feature::Waveform)) {
    connect(&playback, &Playback::changed, this, &AnalysisEngine::follow);
    connect(&provider, &Provider::analysisFound, this, [this](int id, const TrackAnalysis &found) {
        if (id != details.pending)
            return;
        details.pending = -1;
        analyses.insert(key, new TrackAnalysis(found));
        showDetails(found, found.empty() ? Status::Unavailable : Status::Ready);
    });
    connect(&provider, &Provider::analysisFailed, this, [this](int id) {
        if (id != details.pending)
            return;
        details.pending = -1;
        showDetails({}, Status::Failed);
    });
    connect(&provider, &Provider::waveformFound, this, [this](int id, const Waveform &found) {
        if (id != wave.pending)
            return;
        wave.pending = -1;
        waveforms.insert(key, new Waveform(found));
        loadWaveform();
    });
    connect(&provider, &Provider::waveformFailed, this, [this](int id) {
        if (id != wave.pending)
            return;
        wave.pending = -1;
        showWaveform({}, Status::Failed);
    });
    connect(&provider.sessionState(), &ProviderSession::changed, this, [this] {
        if (this->playback.online())
            return;
        analyses.clear();
        waveforms.clear();
        details.pending = wave.pending = -1;
        if (details.state == Status::Loading)
            showDetails({}, Status::Idle);
        if (wave.state == Status::Loading)
            showWaveform({}, Status::Idle);
    });
}

void AnalysisEngine::setDetailsEnabled(bool value) {
    if (wantDetails == value)
        return;
    wantDetails = value;
    emit enabledChanged();
    if (wantDetails && previewKey.isEmpty() && details.pending < 0 &&
        (details.state == Status::Idle || details.state == Status::Failed))
        loadDetails();
}

void AnalysisEngine::setWaveformEnabled(bool value) {
    if (wantWaveform == value)
        return;
    wantWaveform = value;
    emit enabledChanged();
    if (wantWaveform && previewKey.isEmpty() && wave.pending < 0 &&
        (wave.state == Status::Idle || wave.state == Status::Failed))
        loadWaveform();
}

QString AnalysisEngine::tempo() const {
    if (!facts.bpm)
        return {};
    const double value = *facts.bpm;
    const bool whole = std::abs(value - std::round(value)) < 0.05;
    return QLocale().toString(value, 'f', whole ? 0 : 1);
}

QString AnalysisEngine::keyName() const {
    if (!facts.key)
        return {};
    switch (facts.key->mode) {
    case KeyMode::Major:
        return tr("%1 major").arg(facts.key->spelling);
    case KeyMode::Minor:
        return tr("%1 minor").arg(facts.key->spelling);
    default:
        return facts.key->spelling;
    }
}

QVariantList AnalysisEngine::peaks(int count) const {
    QVariantList result;
    if (wave.state != Status::Ready)
        return result;
    for (const float value : shape.peaks(qBound(0, count, AnalysisFormat::MaxBins)))
        result.append(double(value));
    return result;
}

void AnalysisEngine::follow() {
    if (!previewKey.isEmpty())
        return;
    const auto &now = playback.time.current;
    if (now.key == key) {
        // A late duration can confirm or reject the alignment of a waveform already loaded.
        if (now.duration != duration) {
            duration = now.duration;
            if (waveforms.contains(key))
                loadWaveform();
        }
        return;
    }
    // A new track or source invalidates any request in flight.
    forget(key);
    key = now.key;
    duration = now.duration;
    details.pending = wave.pending = -1;
    loadDetails();
    loadWaveform();
}

void AnalysisEngine::forget(const QString &previous) {
    if (const auto *entry = analyses.object(previous); entry && entry->empty())
        analyses.remove(previous);
    if (const auto *entry = waveforms.object(previous); entry && entry->empty())
        waveforms.remove(previous);
}

std::optional<AnalysisEngine::Status> AnalysisEngine::blocked(bool supported) const {
    if (key.isEmpty())
        return Status::Idle;
    if (!supported)
        return Status::Unsupported;
    if (playback.time.current.kind != QLatin1String("track"))
        return Status::Unavailable;
    return std::nullopt;
}

void AnalysisEngine::loadDetails() {
    if (const auto reason = blocked(analysisSupported))
        return showDetails({}, *reason);
    if (const auto *entry = analyses.object(key))
        return showDetails(*entry, entry->empty() ? Status::Unavailable : Status::Ready);
    if (!wantDetails || !playback.online())
        return showDetails({}, Status::Idle);
    showDetails({}, Status::Loading);
    details.pending = ++ticket;
    provider.requestAnalysis(details.pending, key);
}

void AnalysisEngine::loadWaveform() {
    if (const auto reason = blocked(waveformSupported))
        return showWaveform({}, *reason);
    if (const auto *entry = waveforms.object(key)) {
        // An envelope of another edition or length would place the progress wrongly.
        const bool usable = AnalysisFormat::aligned(*entry, duration);
        return showWaveform(usable ? *entry : Waveform{},
                            usable ? Status::Ready : Status::Unavailable);
    }
    if (!wantWaveform || !playback.online())
        return showWaveform({}, Status::Idle);
    showWaveform({}, Status::Loading);
    wave.pending = ++ticket;
    provider.requestWaveform(wave.pending, key);
}

void AnalysisEngine::showDetails(const TrackAnalysis &analysis, Status state) {
    if (analysis == facts && state == details.state)
        return;
    facts = analysis;
    details.state = state;
    emit changed();
}

void AnalysisEngine::showWaveform(const Waveform &waveform, Status state) {
    if (waveform == shape && state == wave.state)
        return;
    shape = waveform;
    wave.state = state;
    ++revision;
    emit waveformChanged();
}

void AnalysisEngine::preview(QString demoKey, QVariantList energy, int durationSeconds, double bpm,
                             QString musicalKey, QString label) {
    if (demoKey.isEmpty()) {
        previewKey.clear();
        key.clear();
        follow();
        return;
    }
    previewKey = key = demoKey;
    duration = durationSeconds;
    details.pending = wave.pending = -1;
    TrackAnalysis analysis;
    analysis.bpm = AnalysisFormat::bpm(QJsonValue(bpm));
    analysis.key = MusicalKey::parse(musicalKey);
    analysis.source = label;
    showDetails(analysis, analysis.empty() ? Status::Unavailable : Status::Ready);
    Waveform waveform;
    waveform.energy =
        AnalysisFormat::envelope(QJsonValue::fromVariant(energy)).value_or(QList<float>{});
    waveform.duration = durationSeconds * 1000LL;
    waveform.source = label;
    const bool usable = AnalysisFormat::aligned(waveform, durationSeconds);
    showWaveform(usable ? waveform : Waveform{}, usable ? Status::Ready : Status::Unavailable);
}
