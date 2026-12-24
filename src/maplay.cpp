#include "mauri.h"
#include "musicassistant.h"
#include <QJsonArray>
#include <utility>

// What the user chooses to play, and which collection the server then says it plays.

namespace {
const QString playMedia = "player_queues/play_media";
// The server looks up every song of a request before it answers, and a music service lets it ask
// only a few times per second. The other commands of the player wait meanwhile, so a list joins the
// queue in small parts.
constexpr int songsAtOnce = 10;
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
                    [=, this, target = queue, output = player, choice = ++choices](QJsonValue) {
                        if (!alone) {
                            nameNext(rest.key, choice);
                            return;
                        }
                        // An output in a group plays the queue of that group. When it was chosen
                        // just before the song, the server has named that queue in the meantime.
                        addSongs({output == player ? queue : target, keys, choice, {}, rest});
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
                        if (!first.isEmpty() && kept && wanted(list))
                            addPart({list.queue, list.keys, list.choice, first, list.rest});
                    });
}

void MusicAssistant::addPart(const SongList &list) {
    // The rest of a playlist comes after the last song, all at once.
    const bool ending = list.keys.isEmpty();
    // The server leaves out the songs that it cannot find. A part without any other one fails, and
    // the next part may still have some.
    const auto next = [this, list, ending] {
        // The user emptied the queue while this part was on its way.
        if (list.choice == choices && list.choice == emptied && list.queue == queue)
            emptyAgain();
        else
            addSongs({list.queue, list.keys.mid(songsAtOnce), list.choice, list.first,
                      ending ? Rest{} : list.rest});
    };
    const auto part = list.keys.first(qMin(songsAtOnce, int(list.keys.size())));
    auto args =
        ending ? restArgs(list.rest) : QJsonObject{{"media", QJsonArray::fromStringList(part)}};
    args["queue_id"] = list.queue;
    args["option"] = "add";
    session.request(playMedia, args, [next](QJsonValue) { next(); }, next, true);
}

bool MusicAssistant::wanted(const SongList &list) const {
    return list.choice == choices && list.choice != emptied;
}

void MusicAssistant::enqueue(QString key, bool next) {
    findWhole(key, [this, key, next](const WholeAlbum &album) {
        session.request(playMedia, {{"queue_id", queue},
                                    {"media", album.key.isEmpty() ? key : album.key},
                                    {"option", next ? "next" : "add"}});
    });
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
