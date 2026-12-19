#include "playback.h"
#include <algorithm>
#include <utility>
Playback::Playback(Provider &source)
    : source(source), features(source.capabilities()), scope(source.searchScope()) {
    auto &session = source.sessionState();
    connect(this, &Playback::failure, this, [this](ProviderError e) { emit warning(e.message); });
    connect(&session, &ProviderSession::failure, this, &Playback::failure);
    connect(&session, &ProviderSession::outputRequested, this, &Playback::select);
    connect(&session, &ProviderSession::localStarting, this, &Playback::waitForLocal);
    connect(&session, &ProviderSession::localResolved, this, &Playback::identifyLocal);
    connect(&session, &ProviderSession::localStopped, this, &Playback::cancelLocal);
    connect(&session, &ProviderSession::changed, this, [this] {
        if (!this->source.sessionState().connected()) {
            outputs.clear();
            devices.clear();
            cancelLocal();
            time = {};
            timer.stop();
            listed.clear();
            settled = true;
            unlisted = {};
            updateQueue();
            favorites.clear();
            dislikes.clear();
            if (!resolved.isEmpty()) {
                resolved.clear();
                ++resolvedRevision;
                emit mediaDetailsChanged();
            }
            updateMediaActions();
            emit tick();
        }
        emit changed();
    });
    startup.setSingleShot(true);
    connect(&startup, &QTimer::timeout, this, [this] {
        pendingKey.clear();
        emit changed();
        emit failure(
            {ErrorKind::LocalAudio, "Ce PC reste introuvable. Vérifiez les réglages audio."});
    });
    connect(&source, &Provider::browseFailed, this, &Playback::browseFailed);
    connect(&source, &Provider::results, this, [this](int ticket, QList<Media> items, bool more) {
        QVariantList rows;
        for (const auto &item : items)
            rows << item.view();
        emit results(ticket, rows, more);
    });
    connect(&source, &Provider::libraryChanged, this, &Playback::libraryChanged);
    connect(&source, &Provider::mediaActionsChanged, this, &Playback::updateMediaActions);
    connect(&source, &Provider::preferenceChanged, this,
            [this](Preference kind, const QStringList &keys, bool value) {
                auto &states = kind == Preference::Favorite ? favorites : dislikes;
                for (const auto &key : keys)
                    states.insert(key, value);
                updateMediaActions();
            });
    connect(&source, &Provider::mediaResolved, this, [this](Media item) {
        const auto key = item.key;
        resolved.insert(key, new Media(std::move(item)));
        ++resolvedRevision;
        emit mediaDetailsChanged();
    });
    connect(&source, &Provider::outputs, this, [this](QList<Output> list) {
        if (outputs == list)
            return;
        outputs = std::move(list);
        resolveOutput();
    });
    connect(&source, &Provider::timeline, this, [this](Timeline t) {
        // Elapsed time has its own signal and must not invalidate metadata bindings.
        time.position = t.position;
        const bool stateChanged = time != t;
        const bool moved = time.index != t.index || time.current != t.current;
        time = std::move(t);
        if (moved) {
            // Advance through the known entries at once. After a jump to another queue they
            // describe the old one, so wait for the source to list the new one.
            const auto at = std::ranges::find(listed, time.index, &QueueItem::index);
            settled = at != listed.end() ? at->media.key == time.current.key
                                         : listed.isEmpty() || nextOnly;
            if (settled)
                updateQueue();
        }
        clock.start();
        if (visible && time.state == Transport::Playing) {
            if (!timer.isActive())
                timer.start(1000);
        } else
            timer.stop();
        if (stateChanged)
            emit changed();
        emit tick();
    });
    connect(&source, &Provider::elapsed, this, [this](double s) {
        clock.start();
        time.position = s;
        emit tick();
    });
    connect(&source, &Provider::queued, this, [this](QList<QueueItem> items) {
        listingMore = false;
        nextOnly = !items.isEmpty() && items.first().index > time.index;
        if (settled && items == listed)
            return;
        listed = std::move(items);
        settled = true;
        updateQueue();
    });
    connect(&source, &Provider::unlisted, this, [this](int count, int seconds, bool partial) {
        unlisted = {count, seconds, partial};
        updateExtent();
    });
    connect(&timer, &QTimer::timeout, this, &Playback::tick);
}
void Playback::updateQueue() {
    QVariantList upcoming, rows;
    int current = -1;
    const auto addCurrent = [&](QVariantMap row) {
        row["place"] = "current";
        row["removable"] = false;
        current = int(rows.size());
        rows << row;
    };
    for (const auto &item : std::as_const(listed)) {
        auto row = item.media.view();
        row["index"] = item.index;
        row["number"] = item.number;
        row["output"] = item.output;
        row["queue"] = item.queue;
        row["playable"] = item.playable;
        row["removable"] = item.removable && item.index > time.index && item.occurrence().valid();
        if (!item.id.isEmpty())
            row["id"] = item.id;
        if (item.index == time.index) {
            addCurrent(row);
            continue;
        }
        const bool ahead = item.index > time.index;
        // A source may list only what comes next.
        if (ahead && current < 0 && !time.current.title.isEmpty())
            addCurrent(time.current.view());
        row["place"] = ahead ? "upcoming" : "earlier";
        rows << row;
        if (ahead)
            upcoming << row;
    }
    if (current < 0 && !time.current.title.isEmpty())
        addCurrent(time.current.view());
    queue.replace(upcoming);
    entries.replace(rows);
    // Entries can also move around the same row, as when the list drops its oldest one.
    currentRow = current;
    emit currentEntryChanged();
    updateExtent();
    updateMediaActions();
}
void Playback::updateExtent() {
    Extent total = unlisted;
    for (const auto &item : std::as_const(listed)) {
        if (item.index <= time.index)
            continue;
        ++total.count;
        total.partial |= item.media.duration <= 0;
        if (total.seconds >= 0)
            total.seconds += item.media.duration;
    }
    if (std::exchange(upcoming, total) != total)
        emit upcomingChanged();
}
int Playback::position() const {
    return int(elapsedMs() / 1000);
}
qint64 Playback::elapsedMs() const {
    qint64 value = qRound64(time.position * 1000) +
                   (time.state == Transport::Playing && clock.isValid() ? clock.elapsed() : 0);
    value = qMax<qint64>(0, value);
    return time.current.duration > 0 ? qMin<qint64>(value, time.current.duration * 1000LL) : value;
}
QVariantMap Playback::state() const {
    return {{"current", time.current.view()},
            {"origin", time.origin.view()},
            {"originPlace", time.originPlace},
            {"originSize", time.originSize},
            {"playing", time.state == Transport::Playing},
            {"waiting", waiting()},
            {"pending", !pendingKey.isEmpty()},
            {"local", !localOutputId.isEmpty() && !device.id.isEmpty()},
            {"device", device.name},
            {"id", device.id},
            {"volume", device.volume},
            {"canPause", canPause()},
            {"stopsAfterCurrent",
             device.stopsAfterCurrent ? QVariant(*device.stopsAfterCurrent) : QVariant()},
            {"canStopAfterCurrent", canStopAfterCurrent()},
            {"shuffle", time.shuffle},
            {"repeat", int(time.repeat)}};
}
void Playback::select(QString id) {
    cancelLocal();
    preferred = id;
    resolveOutput();
}
void Playback::waitForLocal() {
    preferred.clear();
    localOutputId.clear();
    startup.start(35000);
    resolveOutput();
    emit changed();
}
void Playback::identifyLocal(QString outputId) {
    localOutputId = outputId;
    resolveOutput();
}
void Playback::cancelLocal() {
    startup.stop();
    pendingKey.clear();
    localOutputId.clear();
    preferred.clear();
    resolveOutput();
    emit changed();
}
void Playback::updateDevices() {
    QVariantList rows;
    for (const auto &d : std::as_const(outputs))
        if (localOutputId.isEmpty() || d.id != device.id)
            rows << QVariantMap{{"id", d.id}, {"name", d.name}};
    devices.replace(rows);
}
void Playback::resolveOutput() {
    Output next;
    const auto &wanted = localOutputId.isEmpty() ? preferred : localOutputId;
    for (const auto &candidate : outputs) {
        if (!wanted.isEmpty() && candidate.id == wanted) {
            next = candidate;
            break;
        }
    }
    const bool different = device.id != next.id;
    const bool unchanged = device == next;
    device = next;
    updateDevices();
    if (unchanged)
        return;
    if (!device.id.isEmpty())
        startup.stop();
    if (different)
        source.select(device.id);
    if (!device.id.isEmpty() && !pendingKey.isEmpty()) {
        const QString key = std::exchange(pendingKey, QString());
        source.play(key, pendingStart, pendingRandom);
    }
    emit changed();
}
bool Playback::require(Feature feature) {
    if (!supports(feature)) {
        emit failure({ErrorKind::Unsupported, "Fonction indisponible pour cette source"});
        return false;
    }
    if (!source.sessionState().connected()) {
        emit failure({ErrorKind::Connection, "Source déconnectée"});
        return false;
    }
    return true;
}
bool Playback::canPlay() const {
    return supports(Feature::Playback) && source.sessionState().connected() &&
           (!needsOutput() || !device.id.isEmpty());
}
void Playback::choose(QString id) {
    if (require(Feature::Outputs) && !id.isEmpty() && (localOutputId.isEmpty() || id != device.id))
        source.sessionState().choose(id);
}
void Playback::useLocal() {
    if (require(Feature::LocalAudio))
        source.sessionState().useLocal();
}
void Playback::play(QString key, QString start, bool random) {
    if (!require(Feature::Playback) || (random && !require(Feature::Shuffling)))
        return;
    if (waiting() && device.id.isEmpty()) {
        pendingKey = key;
        pendingStart = start;
        pendingRandom = random;
        emit changed();
        return;
    }
    if (needsOutput() && device.id.isEmpty()) {
        emit failure({ErrorKind::Playback, "Sélectionnez un lecteur dans les réglages"});
        return;
    }
    if (!key.isEmpty())
        source.play(key, start, random);
}
void Playback::control(Action action, int value) {
    if (!require(Feature::Playback))
        return;
    switch (action) {
    case Action::Volume:
        if (!require(Feature::VolumeControl))
            return;
        if (needsOutput() && device.volume < 0) {
            emit failure({ErrorKind::Unsupported, "Volume indisponible sur ce lecteur"});
            return;
        }
        break;
    case Action::Seek:
        if (!require(Feature::Seeking))
            return;
        break;
    case Action::Shuffle:
        if (!require(Feature::Shuffling))
            return;
        break;
    case Action::RepeatMode:
        if (!require(Feature::Repeating))
            return;
        break;
    case Action::Jump:
        if (!require(Feature::Queue))
            return;
        break;
    default:
        break;
    }
    if (waiting() && !pendingKey.isEmpty() &&
        (action == Action::Toggle || action == Action::Pause || action == Action::Stop)) {
        pendingKey.clear();
        emit changed();
        return;
    }
    if (needsOutput() && device.id.isEmpty()) {
        emit failure({ErrorKind::Playback, "Aucun lecteur sélectionné"});
        return;
    }
    source.control(action, value);
}
void Playback::browse(int ticket, Section category, QString query, QString parent, int offset) {
    if (!require(category == Section::Search ? Feature::Searchable : Feature::Catalog)) {
        emit browseFailed(ticket);
        return;
    }
    source.browse(ticket, category, query, parent, offset);
}
bool Playback::canEnqueue() const {
    return supports(Feature::Queue) && canPlay() && source.canEnqueue();
}
void Playback::enqueue(QString key, bool next) {
    if (!require(Feature::Queue))
        return;
    if (needsOutput() && device.id.isEmpty()) {
        emit failure({ErrorKind::Playback, "Sélectionnez un lecteur"});
        return;
    }
    if (!source.canEnqueue()) {
        emit failure({ErrorKind::Unsupported, tr("Adding to this queue is unavailable.")});
        return;
    }
    if (!key.isEmpty())
        source.enqueue(key, next);
}
void Playback::setVisible(bool shown) {
    visible = shown;
    if (!shown)
        timer.stop();
    else if (time.state == Transport::Playing) {
        timer.start(1000);
        emit tick();
    }
}

void Playback::updateMediaActions() {
    ++revision;
    emit mediaActionsChanged();
}
QVariant Playback::preference(QString key, bool negative) const {
    const auto &states = negative ? dislikes : favorites;
    const auto state = states.constFind(key);
    return state == states.cend() ? QVariant() : QVariant(*state);
}
bool Playback::canSetPreference(QString key, bool negative) const {
    const auto feature = negative ? Feature::NegativePreference : Feature::Favorites;
    const auto kind = negative ? Preference::Disliked : Preference::Favorite;
    return supports(feature) && source.sessionState().connected() &&
           source.canSetPreference(kind, key);
}
void Playback::setPreference(QString key, bool negative, bool value) {
    if (canSetPreference(key, negative))
        source.setPreference(negative ? Preference::Disliked : Preference::Favorite, key, value);
}
bool Playback::canRemoveUpcoming(QString output, QString queueId, QString id) const {
    const QueueOccurrence occurrence{output, queueId, id};
    if (!supports(Feature::QueueRemoval) || !source.sessionState().connected() ||
        !occurrence.valid() || output != device.id)
        return false;
    return std::ranges::any_of(listed, [&](const QueueItem &item) {
        return item.occurrence() == occurrence && item.removable && item.index > time.index;
    });
}
void Playback::removeUpcoming(QString output, QString queueId, QString id) {
    if (canRemoveUpcoming(output, queueId, id))
        source.removeUpcoming({output, queueId, id});
}
bool Playback::canClearUpcoming() const {
    return supports(Feature::QueueClearing) && source.sessionState().connected() &&
           std::ranges::any_of(listed, [&](const QueueItem &item) {
               return item.output == device.id && item.removable && item.index > time.index;
           });
}
void Playback::clearUpcoming() {
    if (canClearUpcoming())
        source.clearUpcoming();
}
bool Playback::canListMore(bool earlier) const {
    if (listingMore || !source.sessionState().connected() || listed.isEmpty())
        return false;
    return earlier ? listed.first().index > 0 && !nextOnly : unlisted.count > 0;
}
void Playback::listMore(bool earlier) {
    constexpr int page = 200;
    if (!canListMore(earlier))
        return;
    const auto [before, after] =
        std::pair{time.index - listed.first().index, listed.last().index - time.index};
    listingMore = true;
    source.listQueue(qMax(0, before) + (earlier ? page : 0), qMax(0, after) + (earlier ? 0 : page));
}
void Playback::listLess() {
    listingMore = false;
    source.listQueue(0, 0);
}
bool Playback::canStopAfterCurrent() const {
    // A live stream has no end to stop at.
    return canPlay() && device.stopsAfterCurrent && time.state != Transport::Stopped &&
           time.current.duration > 0;
}
void Playback::stopAfterCurrent(bool stop) {
    if (canStopAfterCurrent())
        source.stopAfterCurrent(stop);
}
void Playback::playQueued(QString output, QString queueId, QString id, int index) {
    if (!require(Feature::Queue) || !canPlay())
        return;
    const QueueOccurrence occurrence{output, queueId, id};
    if (occurrence.valid() &&
        (output != device.id || !std::ranges::any_of(listed, [&](const QueueItem &item) {
             return item.playable && item.occurrence() == occurrence;
         })))
        return;
    source.playQueued(occurrence, index);
}
void Playback::resolveMedia(QString key, bool relationships) {
    if (!key.isEmpty() && source.sessionState().connected())
        source.resolveMedia(key, relationships);
}
QVariantMap Playback::resolvedMedia(QString key) const {
    const auto item = resolved.object(key);
    return item ? item->view() : QVariantMap();
}
