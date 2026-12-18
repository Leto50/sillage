#include "creditsengine.h"
#include <QNetworkAccessManager>
#include <QSettings>
#include <QUrlQuery>

#ifndef SILLAGE_USER_AGENT
#define SILLAGE_USER_AGENT "Sillage"
#endif

namespace {
constexpr auto setting = "credits/enabled";
constexpr int timeoutMs = 12000, maxAttempts = 4, maxRecordings = 3;
constexpr qint64 maxAnswer = 4 * 1024 * 1024;
constexpr auto relations = "artist-rels+work-rels+work-level-rels";
QString groupName(SongCredits::Group group) {
    switch (group) {
    case SongCredits::Group::Performing:
        return "performing";
    case SongCredits::Group::Writing:
        return "writing";
    default:
        return "production";
    }
}
} // namespace

CreditsEngine::CreditsEngine(QObject *parent) : QObject(parent) {
    on = QSettings().value(setting, true).toBool();
    pause.setSingleShot(true);
    connect(&pause, &QTimer::timeout, this, &CreditsEngine::send);
}

void CreditsEngine::start(QUrl url, int spacingMs) {
    service = std::move(url);
    spacing = spacingMs;
    if (!network)
        network = new QNetworkAccessManager(this);
    load();
}

void CreditsEngine::setEnabled(bool value) {
    if (value == on)
        return;
    on = value;
    QSettings().setValue(setting, value);
    emit enabledChanged();
    load();
}

void CreditsEngine::inspect(QVariantMap entry) {
    SongIdentity next{entry["recordingId"].toString(), entry["title"].toString(),
                      entry["version"].toString(),     entry["album"].toMap()["title"].toString(),
                      entry["isrcs"].toStringList(),   {},
                      entry["duration"].toInt()};
    const auto artists = entry["artists"].toList();
    for (const auto &artist : artists)
        next.artists << artist.toMap()["title"].toString();
    if (next.artists.isEmpty())
        next.artists << entry["artist"].toString();
    const auto media = entry["key"].toString();
    // Identifiers may arrive after the title, and then replace an answer found without them.
    if (media == key && (media.isEmpty() || next == song))
        return;
    key = media;
    song = std::move(next);
    load();
}

QString CreditsEngine::question() const {
    return (QStringList{key, song.recordingId} + song.isrcs).join('\n');
}

void CreditsEngine::retry() {
    if (state == Status::Failed)
        load();
}

void CreditsEngine::preview(QVariantList people) {
    stop();
    key.clear();
    rows = std::move(people);
    page.clear();
    state = rows.isEmpty() ? Status::Idle : Status::Ready;
    emit changed();
}

void CreditsEngine::stop() {
    pause.stop();
    plan.clear();
    attempts = 0;
    if (const auto running = reply.data()) {
        reply.clear();
        running->disconnect(this);
        running->abort();
        running->deleteLater();
    }
}

void CreditsEngine::load() {
    stop();
    if (!on || !network || key.isEmpty()) {
        show({}, Status::Idle);
        return;
    }
    if (const auto known = answers.object(question())) {
        show(*known, known->empty() ? Status::Unavailable : Status::Ready);
        return;
    }
    recognized.clear();
    // Identifiers come first: they name the recording without any guess.
    if (MusicBrainz::validId(song.recordingId))
        plan.append({Step::Recording, song.recordingId});
    for (const auto &text : song.isrcs.first(qMin(song.isrcs.size(), 2)))
        if (const auto code = MusicBrainz::isrc(text); !code.isEmpty())
            plan.append({Step::Isrc, code});
    if (const auto query = MusicBrainz::searchQuery(song); !query.isEmpty())
        plan.append({Step::Search, query});
    show({}, Status::Loading);
    next();
}

void CreditsEngine::next(int minimumDelay) {
    if (plan.isEmpty()) {
        const SongCredits nobody{recognized, {}};
        answers.insert(question(), new SongCredits(nobody));
        show(nobody, Status::Unavailable);
        return;
    }
    const int wait = sinceRequest.isValid() ? int(qMax(0LL, spacing - sinceRequest.elapsed())) : 0;
    pause.start(qMax(wait, minimumDelay));
}

void CreditsEngine::send() {
    const auto &request = plan.first();
    auto url = service;
    QUrlQuery query{{"fmt", "json"}};
    switch (request.step) {
    case Step::Recording:
        url.setPath(url.path() + "/recording/" + request.value);
        query.addQueryItem("inc", relations);
        break;
    case Step::Isrc:
        url.setPath(url.path() + "/isrc/" + request.value);
        query.addQueryItem("inc", "releases");
        break;
    case Step::Search:
        url.setPath(url.path() + "/recording");
        query.addQueryItem("limit", "25");
        query.addQueryItem("query", QString::fromLatin1(QUrl::toPercentEncoding(request.value)));
        break;
    }
    url.setQuery(query);
    QNetworkRequest message(url);
    message.setHeader(QNetworkRequest::UserAgentHeader, SILLAGE_USER_AGENT);
    message.setRawHeader("Accept", "application/json");
    message.setTransferTimeout(timeoutMs);
    sinceRequest.start();
    const auto answer = network->get(message);
    reply = answer;
    connect(answer, &QNetworkReply::downloadProgress, answer, [answer](qint64 received, qint64) {
        if (received > maxAnswer)
            answer->abort();
    });
    connect(answer, &QNetworkReply::finished, this, [this, answer] { receive(answer); });
}

void CreditsEngine::receive(QNetworkReply *answer) {
    answer->deleteLater();
    reply.clear();
    const int code = answer->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const bool unknown = code == 400 || code == 404;
    if (answer->error() != QNetworkReply::NoError && !unknown) {
        // MusicBrainz answers 503 when it is busy or asked too often.
        if (++attempts < maxAttempts) {
            next(spacing * (1 << attempts));
            return;
        }
        stop();
        show({}, Status::Failed);
        return;
    }
    attempts = 0;
    const auto request = plan.takeFirst();
    if (unknown) {
        next();
        return;
    }
    const auto document = answer->readAll();
    if (request.step == Step::Recording) {
        const auto credits = MusicBrainz::credits(document);
        if (credits.empty()) {
            if (recognized.isEmpty())
                recognized = credits.recordingId;
            next();
            return;
        }
        stop();
        answers.insert(question(), new SongCredits(credits));
        show(credits, Status::Ready);
        return;
    }
    // The same song may have several recordings there, and only some carry credits.
    auto ids = MusicBrainz::candidates(document, song, request.step == Step::Isrc);
    ids.removeAll(song.recordingId);
    QList<Request> lookups;
    for (const auto &id : ids.first(qMin(ids.size(), maxRecordings)))
        lookups.append({Step::Recording, id});
    plan = lookups + plan;
    next();
}

void CreditsEngine::show(const SongCredits &credits, Status status) {
    QVariantList people;
    for (const auto &person : credits.people)
        people.append(QVariantMap{
            {"name", person.name}, {"group", groupName(person.group)}, {"roles", person.roles}});
    const auto address = credits.recordingId.isEmpty()
                             ? QString()
                             : "https://musicbrainz.org/recording/" + credits.recordingId;
    if (state == status && rows == people && page == address)
        return;
    state = status;
    rows = people;
    page = address;
    emit changed();
}
