#include "playback.h"
#include <utility>
Playback::Playback(Provider &source) : source(source) {
    startup.setSingleShot(true);
    connect(&startup, &QTimer::timeout, this, [this] {
        pendingKey.clear();
        emit changed();
        emit warning("Ce PC reste introuvable. Vérifiez l’adresse Sendspin dans les réglages.");
    });
    connect(&source, &Provider::failure, this, &Playback::warning);
    connect(&source, &Provider::results, this, &Playback::results);
    connect(&source, &Provider::libraryChanged, this, &Playback::libraryChanged);
    connect(&source, &Provider::outputs, this, [this](QList<Output> list) {
        outputs = list;
        devices.clear();
        for (auto &d : list)
            devices << QVariantMap{{"id", d.id}, {"name", d.name}};
        emit devicesChanged();
        resolveOutput();
    });
    connect(&source, &Provider::timeline, this, [this](Timeline t) {
        time = t;
        clock.start();
        if (visible && time.state == "playing") {
            if (!timer.isActive())
                timer.start(1000);
        } else
            timer.stop();
        emit changed();
        emit tick();
    });
    connect(&source, &Provider::elapsed, this, [this](int s) {
        clock.start();
        time.position = s;
        emit tick();
    });
    connect(&source, &Provider::upcoming, this, [this](QVariantList rows) {
        queue = rows;
        emit queueChanged();
    });
    connect(&timer, &QTimer::timeout, this, &Playback::tick);
}
int Playback::position() const {
    int value = time.position + (time.state == "playing" ? int(clock.elapsed() / 1000) : 0);
    return time.current.duration > 0 ? qMin(value, time.current.duration) : value;
}
QVariantMap Playback::state() const {
    return {{"current", time.current.view()},
            {"playing", time.state == "playing"},
            {"waiting", waiting()},
            {"pending", !pendingKey.isEmpty()},
            {"local", !localEndpoint.isEmpty() && !device.id.isEmpty()},
            {"device", device.name},
            {"id", device.id},
            {"volume", device.volume},
            {"shuffle", time.shuffle},
            {"repeat", time.repeat}};
}
void Playback::select(QString id) {
    cancelLocal();
    preferred = id;
    resolveOutput();
}
void Playback::waitForLocal() {
    preferred.clear();
    localEndpoint.clear();
    startup.start(35000);
    resolveOutput();
    emit changed();
}
void Playback::identifyLocal(QString endpoint) {
    if (endpoint.isEmpty())
        return;
    localEndpoint = endpoint;
    resolveOutput();
}
void Playback::cancelLocal() {
    startup.stop();
    pendingKey.clear();
    localEndpoint.clear();
    preferred.clear();
    resolveOutput();
    emit changed();
}
void Playback::resolveOutput() {
    Output next{"", "", -1, {}};
    for (const auto &candidate : outputs) {
        if (!localEndpoint.isEmpty()) {
            if (candidate.id != localEndpoint && !candidate.endpoints.contains(localEndpoint))
                continue;
        } else if (preferred.isEmpty() || candidate.id != preferred)
            continue;
        next = candidate;
        break;
    }
    const bool different = device.id != next.id;
    if (!different && device.volume == next.volume && device.name == next.name)
        return;
    device = next;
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
void Playback::play(QString key, QString start, bool random) {
    if (waiting() && device.id.isEmpty()) {
        pendingKey = key;
        pendingStart = start;
        pendingRandom = random;
        emit changed();
        return;
    }
    if (device.id.isEmpty()) {
        emit warning("Sélectionnez un lecteur dans les réglages");
        return;
    }
    if (!key.isEmpty())
        source.play(key, start, random);
}
void Playback::control(QString action, int value) {
    if (waiting() && !pendingKey.isEmpty() &&
        (action == "play_pause" || action == "pause" || action == "stop")) {
        pendingKey.clear();
        emit changed();
        return;
    }
    if (device.id.isEmpty()) {
        emit warning("Aucun lecteur sélectionné");
        return;
    }
    source.control(action, value);
}
void Playback::browse(int ticket, QString category, QString query, QString parent, int offset) {
    source.browse(ticket, category, query, parent, offset);
}
void Playback::enqueue(QString key, bool next) {
    if (device.id.isEmpty()) {
        emit warning("Sélectionnez un lecteur");
        return;
    }
    if (!key.isEmpty())
        source.enqueue(key, next);
}
void Playback::setVisible(bool shown) {
    visible = shown;
    if (!shown)
        timer.stop();
    else if (time.state == "playing") {
        timer.start(1000);
        emit tick();
    }
}
