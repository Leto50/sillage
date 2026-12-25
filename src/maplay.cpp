#include "mauri.h"
#include "musicassistant.h"
#include <QJsonArray>
#include <algorithm>
#include <utility>

// What the user chooses to play, and which collection the server then says it plays.

namespace {
const QString playMedia = "player_queues/play_media";
// The first version of the server that keeps the songs of a request together when they play next.
// In a shuffled queue, the earlier ones only do it for the first song.
constexpr int keepsTogether = 133;
} // namespace

// A choice takes the place of the whole queue, so what was still to come there does not come.
MusicAssistant::Joining MusicAssistant::choose() {
    joining.removeIf([this](const Joining &list) { return isHere(*list); });
    if (const auto entries = ongoingRemoval()) {
        entries->ids.clear();
        entries->stopReading();
    }
    naming.clear();
    const auto choice = std::make_shared<SongList>(SongList{player, queue});
    choice->replaces = choice->sent = true;
    joining << choice;
    return choice;
}

void MusicAssistant::play(QString key, QString start, bool shuffle) {
    const auto choice = choose();
    findWhole(key, [=, this](const WholeAlbum &album) {
        // Only the latest choice plays, even if the look up of an earlier one ends after it.
        if (!joining.contains(choice))
            return;
        // A song that the library does not have is at the service already. The server plays nothing
        // when the album does not have the song to start from.
        const bool owned = parseMediaUri(start).provider == "library";
        const auto place = album.places.value(start, owned ? QString() : start);
        const bool whole = !album.key.isEmpty() && (start.isEmpty() || !place.isEmpty());
        followOutput(*choice);
        QJsonObject args{{"queue_id", choice->queue},
                         {"media", whole ? album.key : key},
                         {"option", "replace"},
                         {"shuffle", shuffle}};
        if (!start.isEmpty())
            args["start_item"] = whole ? place : start;
        session.request(
            playMedia, args,
            [this, key, choice](QJsonValue) {
                nameNext(key, choice);
                leave(choice);
            },
            [this, choice] { leave(choice); });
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
    const auto list = choose();
    // The chosen song does not wait for the others.
    const bool alone = !keys.isEmpty();
    auto args = alone ? QJsonObject{{"media", keys.takeFirst()}} : restArgs(rest);
    args["queue_id"] = queue;
    args["option"] = "replace";
    args["shuffle"] = false;
    session.request(
        playMedia, args,
        [=, this](QJsonValue) {
            if (alone) {
                followOutput(*list);
                list->keys = keys;
                list->rest = rest;
            } else {
                nameNext(rest.key, list);
            }
            list->replaces = false;
            advance(list);
        },
        [this, list] { leave(list); });
}

// Until the answer to a choice, a report may still tell about what played before it.
void MusicAssistant::nameNext(const QString &key, const Joining &choice) {
    if (player.isEmpty() || choice->output != player || !joining.contains(choice))
        return;
    naming = key;
    sync();
}

void MusicAssistant::enqueue(QString key, bool next) {
    join({player, queue, {key}, next});
}

void MusicAssistant::enqueueSongs(QStringList keys, bool next) {
    if (keys.isEmpty())
        return;
    SongList list{player, queue, keys};
    // In an empty queue, or at the end of one, nothing plays that they could follow.
    const bool chosen = std::ranges::any_of(
        joining, [this](const Joining &other) { return other->replaces && isHere(*other); });
    list.next = next && (chosen || (standing.size > 0 && !standing.ended));
    if (list.next && standing.shuffled && session.schema < keepsTogether)
        list.atOnce = 1;
    join(list);
}

void MusicAssistant::join(const SongList &list) {
    joining << std::make_shared<SongList>(list);
    goOn();
}

// A queue takes one list at a time at each of its places: right after the current entry, and behind
// the others. Nothing joins it before a choice has started, or before it is empty again.
void MusicAssistant::goOn() {
    const auto entries = removal.lock();
    const auto lists = joining;
    for (auto at = lists.cbegin(); at != lists.cend(); ++at) {
        const auto &list = *at;
        const bool waits = std::any_of(lists.cbegin(), at, [&](const Joining &other) {
            return other->shares(*list) &&
                   (other->next == list->next || other->replaces || other->cleared);
        });
        const bool full =
            entries && entries->queue == list->queue && (entries->reading || entries->again);
        if (!list->sent && !waits && !full)
            addSongs(list);
    }
}

void MusicAssistant::addSongs(const Joining &list) {
    list->sent = true;
    if (!list->begun)
        followOutput(*list);
    const auto add = [this, list] {
        if (list->begun) {
            addPart(list);
            return;
        }
        // An album may be somewhere else than where the library has it.
        findWhole(list->keys.first(), [this, list](const WholeAlbum &album) {
            if (!album.key.isEmpty())
                list->keys.first() = album.key;
            addPart(list);
        });
    };
    if (!list->begun && list->first.isEmpty()) {
        add();
        return;
    }
    session.request(
        "player_queues/items", {{"queue_id", list->queue}, {"offset", 0}, {"limit", 1}},
        [this, list, add](QJsonValue entries) {
            const auto first = entries[0]["queue_item_id"].toString();
            // The user wants something else since, or another client replaced or emptied the queue.
            if (list->cleared || !joining.contains(list) || first.isEmpty() ||
                (!list->first.isEmpty() && list->first != first)) {
                leave(list);
                return;
            }
            // The lists that wait behind it are for this same queue.
            for (const auto &other : std::as_const(joining))
                if (other->queue == list->queue)
                    other->first = first;
            add();
        },
        [this, list] { leave(list); });
}

void MusicAssistant::addPart(const Joining &list) {
    // The user wants something else since.
    if (list->cleared || !joining.contains(list)) {
        leave(list);
        return;
    }
    // The rest of a playlist comes after the last song, all at once.
    const bool ending = list->keys.isEmpty();
    const auto size = qMin(qsizetype(list->atOnce), list->keys.size());
    const auto part = list->next ? list->keys.last(size) : list->keys.first(size);
    auto args =
        ending ? restArgs(list->rest) : QJsonObject{{"media", QJsonArray::fromStringList(part)}};
    args["queue_id"] = list->queue;
    args["option"] = list->next ? "next" : "add";
    list->keys = list->next ? list->keys.first(list->keys.size() - size) : list->keys.sliced(size);
    if (ending)
        list->rest = {};
    // The server leaves out the songs that it cannot find. A part without any other one fails, and
    // the next part may still have some.
    const auto next = [this, list] { advance(list); };
    session.request(playMedia, args, [next](QJsonValue) { next(); }, next, true);
}

// The server has answered about a part.
void MusicAssistant::advance(const Joining &list) {
    list->begun = true;
    list->sent = false;
    if (list->over())
        leave(list);
    else
        goOn();
}

// The next list takes its turn.
void MusicAssistant::leave(const Joining &list) {
    if (!joining.removeOne(list))
        return;
    // Its latest songs may have come after the user emptied the queue.
    if (list->cleared && list->queue == queue)
        emptyQueue();
    goOn();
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
