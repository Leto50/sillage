#include "mauri.h"
#include "musicassistant.h"
#include <QJsonArray>
#include <utility>

// What the user chooses to play, and which collection the server then says it plays.

namespace {
const QString playMedia = "player_queues/play_media";
// The first version of the server that keeps the songs of a request together when they play next.
// In a shuffled queue, the earlier ones only do it for the first song.
constexpr int keepsTogether = 133;
} // namespace

void MusicAssistant::play(QString key, QString start, bool shuffle) {
    naming.clear();
    // Only the latest choice plays, even if the look up of an earlier one ends after it.
    findWhole(key, [this, key, start, shuffle, choice = ++choices](const WholeAlbum &album) {
        if (choice != choices)
            return;
        // A song that the library does not have is at the service already. The server plays nothing
        // when the album does not have the song to start from.
        const bool owned = parseMediaUri(start).provider == "library";
        const auto place = album.places.value(start, owned ? QString() : start);
        const bool whole = !album.key.isEmpty() && (start.isEmpty() || !place.isEmpty());
        QJsonObject args{{"queue_id", queue},
                         {"media", whole ? album.key : key},
                         {"option", "replace"},
                         {"shuffle", shuffle}};
        if (!start.isEmpty())
            args["start_item"] = whole ? place : start;
        session.request(playMedia, args,
                        [this, key, choice](QJsonValue) { nameNext(key, choice); });
    });
}

// The rest of a playlist, as the server takes it.
QJsonObject MusicAssistant::restArgs(const Rest &rest) const {
    auto args = sortArgs(Section::Detail, rest.sorting);
    args["media"] = rest.key;
    if (!rest.start.isEmpty())
        args["start_item"] = rest.start;
    return args;
}

void MusicAssistant::playSongs(QStringList keys, Rest rest) {
    if (keys.isEmpty() && rest.key.isEmpty())
        return;
    naming.clear();
    // The chosen song does not wait for the others.
    const bool alone = !keys.isEmpty();
    auto args = alone ? QJsonObject{{"media", keys.takeFirst()}} : restArgs(rest);
    args["queue_id"] = queue;
    args["option"] = "replace";
    args["shuffle"] = false;
    session.request(playMedia, args,
                    [=, this, target = queue, output = player, choice = ++choices,
                     clearing = clearings](QJsonValue) {
                        if (!alone) {
                            nameNext(rest.key, choice);
                            return;
                        }
                        // An output in a group plays the queue of that group. When it was chosen
                        // just before the song, the server has named that queue in the meantime.
                        SongList list{output == player ? queue : target, keys, choice, clearing};
                        list.rest = rest;
                        addSongs(list);
                    });
}

// Until the answer to a choice, a report may still tell about what played before it.
void MusicAssistant::nameNext(const QString &key, int choice) {
    if (choice != choices || player.isEmpty())
        return;
    naming = key;
    sync();
}

void MusicAssistant::addSongs(const SongList &list) {
    if ((list.keys.isEmpty() && list.rest.key.isEmpty()) || !wanted(list))
        return;
    session.request("player_queues/items", {{"queue_id", list.queue}, {"offset", 0}, {"limit", 1}},
                    [this, list](QJsonValue entries) {
                        const auto first = entries[0]["queue_item_id"].toString();
                        // Another client may have replaced or emptied the queue since.
                        const bool kept = list.first.isEmpty() || list.first == first;
                        if (first.isEmpty() || !kept || !wanted(list))
                            return;
                        auto same = list;
                        same.first = first;
                        addPart(same);
                    });
}

void MusicAssistant::addPart(const SongList &list) {
    // The rest of a playlist comes after the last song, all at once.
    const bool ending = list.keys.isEmpty();
    const auto size = qMin(qsizetype(list.atOnce), list.keys.size());
    const auto part = list.next ? list.keys.last(size) : list.keys.first(size);
    auto args =
        ending ? restArgs(list.rest) : QJsonObject{{"media", QJsonArray::fromStringList(part)}};
    args["queue_id"] = list.queue;
    args["option"] = list.next ? "next" : "add";
    auto others = list;
    others.keys = list.next ? list.keys.first(list.keys.size() - size) : list.keys.sliced(size);
    if (ending)
        others.rest = {};
    // The server leaves out the songs that it cannot find. A part without any other one fails, and
    // the next part may still have some.
    const auto next = [this, others] {
        // The user emptied the queue while this part was on its way.
        if (others.choice == choices && others.clearing != clearings && others.queue == queue)
            emptyAgain();
        else
            addSongs(others);
    };
    session.request(playMedia, args, [next](QJsonValue) { next(); }, next, true);
}

bool MusicAssistant::wanted(const SongList &list) const {
    return list.choice == choices && list.clearing == clearings;
}

void MusicAssistant::enqueue(QString key, bool next) {
    findWhole(key, [this, key, next](const WholeAlbum &album) {
        session.request(playMedia, {{"queue_id", queue},
                                    {"media", album.key.isEmpty() ? key : album.key},
                                    {"option", next ? "next" : "add"}});
    });
}

void MusicAssistant::enqueueSongs(QStringList keys, bool next) {
    if (keys.isEmpty())
        return;
    SongList list{queue, keys, choices, clearings};
    // In an empty queue, or at the end of one, nothing plays that they could follow.
    list.next = next && standing.size > 0 && !standing.ended;
    if (list.next && standing.shuffled && session.schema < keepsTogether)
        list.atOnce = 1;
    addPart(list);
}

void MusicAssistant::learnName(const QString &address, const QString &key) {
    if (address.isEmpty() || address == key || parseMediaUri(key).kind == "track" ||
        names.contains(address, key))
        return;
    names.insert(address, key);
    if (address == origin && !player.isEmpty())
        sync();
}

void MusicAssistant::nameOrigin(Media &container) {
    origin.clear();
    if (!naming.isEmpty())
        learnName(container.key, std::exchange(naming, {}));
    origin = container.key;
    container.aliases = names.values(origin);
}
