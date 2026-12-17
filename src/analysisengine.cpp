#include "analysisengine.h"
#include <QLocale>
#include <algorithm>
#include <cmath>

AnalysisStore::AnalysisStore(Playback &playback, Provider &provider)
    : playback(playback), provider(provider), analysisOn(playback.supports(Feature::Analysis)),
      waveformOn(playback.supports(Feature::Waveform)) {
    connect(&provider, &Provider::analysisFound, this, [this](int id, const TrackAnalysis &found) {
        const auto key = pendingDetails.take(id);
        if (key.isNull())
            return;
        // An empty answer is kept only while a view holds its track, like a failure.
        if (!found.empty() || holders.contains(key))
            analyses.insert(key, new TrackAnalysis(found));
        emit updated(key);
    });
    connect(&provider, &Provider::analysisFailed, this, [this](int id) {
        const auto key = pendingDetails.take(id);
        if (key.isNull())
            return;
        if (holders.contains(key))
            detailFailures.insert(key);
        emit updated(key);
    });
    connect(&provider, &Provider::waveformFound, this, [this](int id, const Waveform &found) {
        const auto key = pendingWaveforms.take(id);
        if (key.isNull())
            return;
        if (!found.empty() || holders.contains(key))
            waveforms.insert(key, new Waveform(found));
        emit updated(key);
    });
    connect(&provider, &Provider::waveformFailed, this, [this](int id) {
        const auto key = pendingWaveforms.take(id);
        if (key.isNull())
            return;
        if (holders.contains(key))
            waveformFailures.insert(key);
        emit updated(key);
    });
    connect(&provider.sessionState(), &ProviderSession::changed, this, [this] {
        if (this->playback.online())
            return;
        // Answers to requests sent before the disconnection are ignored.
        analyses.clear();
        waveforms.clear();
        pendingDetails.clear();
        pendingWaveforms.clear();
        detailFailures.clear();
        waveformFailures.clear();
        emit reset();
    });
}

bool AnalysisStore::pending(Kind kind, const QString &key) const {
    const auto &map = kind == Kind::Details ? pendingDetails : pendingWaveforms;
    return std::ranges::find(map, key) != map.cend();
}

bool AnalysisStore::failed(Kind kind, const QString &key) const {
    return (kind == Kind::Details ? detailFailures : waveformFailures).contains(key);
}

bool AnalysisStore::request(Kind kind, const QString &key) {
    const bool cached = kind == Kind::Details ? analyses.contains(key) : waveforms.contains(key);
    if (cached || failed(kind, key) || pending(kind, key))
        return true;
    if (!online())
        return false;
    const int ticket = ++serial;
    if (kind == Kind::Details) {
        pendingDetails.insert(ticket, key);
        provider.requestAnalysis(ticket, key);
    } else {
        pendingWaveforms.insert(ticket, key);
        provider.requestWaveform(ticket, key);
    }
    return true;
}

void AnalysisStore::retry(Kind kind, const QString &key) {
    (kind == Kind::Details ? detailFailures : waveformFailures).remove(key);
}

void AnalysisStore::hold(const QString &key) {
    if (!key.isEmpty())
        ++holders[key];
}

void AnalysisStore::release(const QString &key) {
    auto holder = holders.find(key);
    if (holder == holders.end() || --*holder > 0)
        return;
    holders.erase(holder);
    if (const auto *entry = analyses.object(key); entry && entry->empty())
        analyses.remove(key);
    if (const auto *entry = waveforms.object(key); entry && entry->empty())
        waveforms.remove(key);
    detailFailures.remove(key);
    waveformFailures.remove(key);
}

AnalysisEngine::AnalysisEngine(Playback &playback, Provider &provider)
    : AnalysisEngine(playback, *new AnalysisStore(playback, provider), true) {
    owned.reset(&store);
}

AnalysisEngine::AnalysisEngine(Playback &playback, AnalysisStore &store, bool followPlayback)
    : playback(playback), store(store), following(followPlayback) {
    if (following)
        connect(&playback, &Playback::changed, this, &AnalysisEngine::follow);
    connect(&store, &AnalysisStore::updated, this, [this](const QString &changed) {
        if (changed != key || !previewKey.isEmpty())
            return;
        loadDetails();
        loadWaveform();
    });
    connect(&store, &AnalysisStore::reset, this, [this] {
        if (!previewKey.isEmpty())
            return;
        if (detailState == Status::Loading)
            showDetails({}, Status::Idle);
        if (waveState == Status::Loading)
            showWaveform({}, Status::Idle);
    });
}

void AnalysisEngine::setDetailsEnabled(bool value) {
    if (wantDetails == value)
        return;
    wantDetails = value;
    emit enabledChanged();
    if (!wantDetails || !previewKey.isEmpty())
        return;
    // Showing the view again is the retry after a failure.
    if (detailState == Status::Failed)
        store.retry(AnalysisStore::Kind::Details, key);
    if (detailState == Status::Idle || detailState == Status::Failed)
        loadDetails();
}

void AnalysisEngine::setWaveformEnabled(bool value) {
    if (wantWaveform == value)
        return;
    wantWaveform = value;
    emit enabledChanged();
    if (!wantWaveform || !previewKey.isEmpty())
        return;
    if (waveState == Status::Failed)
        store.retry(AnalysisStore::Kind::Waveform, key);
    if (waveState == Status::Idle || waveState == Status::Failed)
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
    if (waveState != Status::Ready)
        return result;
    for (const float value : shape.peaks(qBound(0, count, AnalysisFormat::MaxBins)))
        result.append(double(value));
    return result;
}

void AnalysisEngine::follow() {
    if (!previewKey.isEmpty())
        return;
    const auto &now = playback.time.current;
    show(now.key, now.kind, now.duration);
}

void AnalysisEngine::inspect(QString next, int durationSeconds) {
    if (following || !previewKey.isEmpty())
        return;
    // Pages open tracks only.
    show(next, next.isEmpty() ? QString() : QStringLiteral("track"), durationSeconds);
}

void AnalysisEngine::show(const QString &next, const QString &nextKind, int seconds) {
    if (next == key) {
        // A late kind or duration can unblock the track or confirm the alignment of a waveform
        // already loaded.
        if (nextKind != kind) {
            kind = nextKind;
            duration = seconds;
            loadDetails();
            loadWaveform();
        } else if (seconds != duration) {
            duration = seconds;
            if (store.waveform(key))
                loadWaveform();
        }
        return;
    }
    store.release(key);
    key = next;
    kind = nextKind;
    duration = seconds;
    store.hold(key);
    emit subjectChanged();
    loadDetails();
    loadWaveform();
}

std::optional<AnalysisEngine::Status> AnalysisEngine::blocked(AnalysisStore::Kind type) const {
    if (key.isEmpty())
        return Status::Idle;
    if (!store.supports(type))
        return Status::Unsupported;
    if (kind != QLatin1String("track"))
        return Status::Unavailable;
    return std::nullopt;
}

void AnalysisEngine::loadDetails() {
    constexpr auto type = AnalysisStore::Kind::Details;
    if (const auto reason = blocked(type))
        return showDetails({}, *reason);
    if (const auto *entry = store.analysis(key))
        return showDetails(*entry, entry->empty() ? Status::Unavailable : Status::Ready);
    if (store.failed(type, key))
        return showDetails({}, Status::Failed);
    if (store.pending(type, key) || (wantDetails && store.request(type, key)))
        return showDetails({}, Status::Loading);
    showDetails({}, Status::Idle);
}

void AnalysisEngine::loadWaveform() {
    constexpr auto type = AnalysisStore::Kind::Waveform;
    if (const auto reason = blocked(type))
        return showWaveform({}, *reason);
    if (const auto *entry = store.waveform(key)) {
        // An envelope of another edition or length would place the progress wrongly.
        const bool usable = AnalysisFormat::aligned(*entry, duration);
        return showWaveform(usable ? *entry : Waveform{},
                            usable ? Status::Ready : Status::Unavailable);
    }
    if (store.failed(type, key))
        return showWaveform({}, Status::Failed);
    if (store.pending(type, key) || (wantWaveform && store.request(type, key)))
        return showWaveform({}, Status::Loading);
    showWaveform({}, Status::Idle);
}

void AnalysisEngine::showDetails(const TrackAnalysis &analysis, Status state) {
    if (analysis == facts && state == detailState)
        return;
    facts = analysis;
    detailState = state;
    emit changed();
}

void AnalysisEngine::showWaveform(const Waveform &waveform, Status state) {
    if (waveform == shape && state == waveState)
        return;
    shape = waveform;
    waveState = state;
    ++revision;
    emit waveformChanged();
}

void AnalysisEngine::preview(QString demoKey, QVariantList energy, int durationSeconds, double bpm,
                             QString musicalKey, QString label) {
    // Provider subjects are held in the store, previews are not.
    if (previewKey.isEmpty())
        store.release(key);
    if (demoKey.isEmpty()) {
        previewKey.clear();
        key.clear();
        emit subjectChanged();
        if (following)
            follow();
        loadDetails();
        loadWaveform();
        return;
    }
    previewKey = key = demoKey;
    kind = QStringLiteral("track");
    duration = durationSeconds;
    emit subjectChanged();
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
