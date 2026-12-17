#include "lyricsengine.h"
#include <algorithm>
#include <limits>

LyricsEngine::LyricsEngine(Playback &playback, Provider &provider)
    : playback(playback), provider(provider), supported(playback.supports(Feature::Lyrics)) {
    boundary.setSingleShot(true);
    boundary.setTimerType(Qt::PreciseTimer);
    connect(&boundary, &QTimer::timeout, this, &LyricsEngine::sync);
    retryTimer.setSingleShot(true);
    connect(&retryTimer, &QTimer::timeout, this, [this] {
        if (state == Status::Failed)
            load();
    });
    connect(&playback, &Playback::changed, this, &LyricsEngine::follow);
    connect(&playback, &Playback::tick, this, &LyricsEngine::sync);
    connect(&provider, &Provider::lyricsFound, this, [this](int id, const Lyrics &found) {
        if (id != pending)
            return;
        pending = -1;
        retries = 0;
        cache.insert(key, new Entry{found, shift});
        apply(found, statusFor(found));
    });
    connect(&provider, &Provider::lyricsFailed, this, [this](int id) {
        if (id != pending)
            return;
        pending = -1;
        apply({}, Status::Failed);
        // One automatic retry. Later attempts wait for the user or a track change.
        if (retries++ == 0 && isEnabled)
            retryTimer.start(retryDelay);
    });
    connect(&provider, &Provider::lyricsChanged, this, [this](const QString &changed) {
        const auto *entry = cache.object(changed);
        // Library updates are frequent. Only an answer without timing can improve.
        if (!entry || entry->text.timing != LyricsTiming::None)
            return;
        cache.remove(changed);
        if (changed == key && isEnabled && previewKey.isEmpty())
            load();
    });
    connect(&provider.sessionState(), &ProviderSession::changed, this, [this] {
        if (!this->playback.online()) {
            cache.clear();
            retryTimer.stop();
        }
    });
}

LyricsEngine::Status LyricsEngine::statusFor(const Lyrics &lyrics) {
    return lyrics.empty()                        ? Status::Unavailable
           : lyrics.timing == LyricsTiming::None ? Status::Plain
                                                 : Status::Synced;
}

bool LyricsEngine::canSeek() const {
    return state == Status::Synced && previewKey.isEmpty() && playback.supports(Feature::Seeking) &&
           playback.canPlay();
}

void LyricsEngine::setEnabled(bool value) {
    if (isEnabled == value)
        return;
    isEnabled = value;
    emit enabledChanged();
    if (!isEnabled) {
        boundary.stop();
        retryTimer.stop();
        return;
    }
    if (previewKey.isEmpty() && pending < 0 && (state == Status::Idle || state == Status::Failed))
        load();
    update(true);
}

void LyricsEngine::setOffset(int value) {
    value = std::clamp(value, -OffsetLimit, OffsetLimit);
    if (value == shift)
        return;
    shift = value;
    if (auto *entry = cache.object(key))
        entry->offset = shift;
    emit offsetChanged();
    update(true);
}

void LyricsEngine::follow() {
    if (!previewKey.isEmpty())
        return;
    const bool couldSeek = seekable;
    seekable = canSeek();
    const auto &now = playback.time.current;
    if (now.key == key) {
        if (couldSeek != seekable)
            emit changed();
        return;
    }
    // A new track or source invalidates any request in flight.
    key = now.key;
    pending = -1;
    retries = 0;
    retryTimer.stop();
    const auto *entry = cache.object(key);
    const int restored = entry ? entry->offset : 0;
    if (restored != shift) {
        shift = restored;
        emit offsetChanged();
    }
    load();
}

void LyricsEngine::load() {
    retryTimer.stop();
    const auto &now = playback.time.current;
    if (key.isEmpty())
        return apply({}, Status::Idle);
    if (!supported)
        return apply({}, Status::Unsupported);
    if (now.kind != QLatin1String("track"))
        return apply({}, Status::Unavailable);
    if (const auto *entry = cache.object(key))
        return apply(entry->text, statusFor(entry->text));
    if (!isEnabled || !playback.online())
        return apply({}, Status::Idle);
    apply({}, Status::Loading);
    pending = ++ticket;
    provider.requestLyrics(pending, key);
}

void LyricsEngine::retry() {
    if (!previewKey.isEmpty() || pending >= 0 ||
        (state != Status::Failed && state != Status::Unavailable))
        return;
    retries = 0;
    cache.remove(key);
    load();
}

void LyricsEngine::seekTo(int index) {
    if (!canSeek() || index < 0 || index >= text.lines.size())
        return;
    const auto &line = text.lines[index];
    // Sources seek in whole seconds. Round up so the chosen line is already active, unless that
    // skips the whole line.
    const qint64 target = qMax<qint64>(0, line.start + shift);
    qint64 seconds = (target + 999) / 1000;
    if (line.end > line.start && seconds * 1000 >= line.end + shift)
        seconds = target / 1000;
    playback.control(Action::Seek, int(seconds));
}

void LyricsEngine::preview(QString demoKey, QString lrc, int durationSeconds, int positionSeconds) {
    if (demoKey.isEmpty()) {
        previewKey.clear();
        previewMs = -1;
        key = playback.time.current.key;
        pending = -1;
        load();
        return;
    }
    previewKey = key = demoKey;
    previewMs = qMax(0, positionSeconds) * 1000LL;
    pending = -1;
    if (shift != 0) {
        shift = 0;
        emit offsetChanged();
    }
    auto lyrics = LyricsFormat::fromLrc(lrc, qMax(0, durationSeconds) * 1000LL);
    lyrics.source = tr("Synthetic demo lyrics");
    apply(lyrics, statusFor(lyrics));
}

void LyricsEngine::apply(const Lyrics &lyrics, Status status) {
    text = lyrics;
    starts.clear();
    QVariantList rows;
    for (qsizetype i = 0; i < text.lines.size(); ++i) {
        auto row = text.lines[i].view();
        row["id"] = QString::number(i);
        rows.append(row);
        starts.append(text.lines[i].start);
    }
    model.replace(rows);
    state = status;
    seekable = canSeek();
    emit changed();
    update(true);
}

qint64 LyricsEngine::position() const {
    return previewMs >= 0 ? previewMs : playback.elapsedMs();
}

void LyricsEngine::sync() {
    update(false);
}

void LyricsEngine::update(bool force) {
    boundary.stop();
    if (!isEnabled && !force)
        return;
    const bool timed = state == Status::Synced;
    const qint64 now = timed ? position() - shift : 0;
    const bool run = timed && previewKey.isEmpty() && playback.advancing();
    int lead = -1, through = -1;
    if (timed) {
        through = int(std::upper_bound(starts.cbegin(), starts.cend(), now) - starts.cbegin()) - 1;
        lead = through;
        // Background vocals belong to the lead line before them.
        while (lead > 0 && text.lines[lead].secondary)
            --lead;
        while (lead > 0 && text.lines[lead - 1].start == text.lines[lead].start &&
               !text.lines[lead - 1].secondary)
            --lead;
    }
    double done = 0;
    int remainingMs = -1;
    if (lead >= 0) {
        const auto &line = text.lines[lead];
        if (line.end > line.start) {
            done = std::clamp(double(now - line.start) / double(line.end - line.start), 0.0, 1.0);
            remainingMs =
                int(std::clamp<qint64>(line.end - now, 0, std::numeric_limits<int>::max()));
        }
    }
    const qint64 predicted = anchor + (moving && anchorClock.isValid() ? anchorClock.elapsed() : 0);
    const bool drifted = qAbs(predicted - now) > 250;
    if (force || lead != first || through != last || run != moving || drifted) {
        first = lead;
        last = through;
        fraction = done;
        left = remainingMs;
        moving = run;
        anchor = now;
        anchorClock.start();
        emit progressed();
    }
    if (!run || !isEnabled)
        return;
    const auto next = std::upper_bound(starts.cbegin(), starts.cend(), now);
    if (next != starts.cend())
        boundary.start(int(qMin<qint64>(*next - now, std::numeric_limits<int>::max())));
}
