#include "playback.h"
#include <utility>
Playback::Playback(Provider &source) : source(source), features(source.capabilities()) {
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
            queue.clear();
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
        time = std::move(t);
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
    connect(&source, &Provider::elapsed, this, [this](int s) {
        clock.start();
        time.position = s;
        emit tick();
    });
    connect(&source, &Provider::upcoming, this, [this](QList<QueueItem> items) {
        QVariantList rows;
        for (const auto &item : items) {
            auto row = item.media.view();
            row["index"] = item.index;
            if (!item.id.isEmpty())
                row["id"] = item.id;
            rows << row;
        }
        queue.replace(rows);
    });
    connect(&timer, &QTimer::timeout, this, &Playback::tick);
}
int Playback::position() const {
    int value =
        time.position + (time.state == Transport::Playing ? int(clock.elapsed() / 1000) : 0);
    return time.current.duration > 0 ? qMin(value, time.current.duration) : value;
}
QVariantMap Playback::state() const {
    return {{"current", time.current.view()},
            {"playing", time.state == Transport::Playing},
            {"waiting", waiting()},
            {"pending", !pendingKey.isEmpty()},
            {"local", !localOutputId.isEmpty() && !device.id.isEmpty()},
            {"device", device.name},
            {"id", device.id},
            {"volume", device.volume},
            {"canPause", canPause()},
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
void Playback::enqueue(QString key, bool next) {
    if (!require(Feature::Queue))
        return;
    if (needsOutput() && device.id.isEmpty()) {
        emit failure({ErrorKind::Playback, "Sélectionnez un lecteur"});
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
