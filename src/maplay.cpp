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
        naming = Naming{key, origin};
        session.request(
            playMedia, args,
            [this, choice](QJsonValue) {
                if (choice != choices || !naming || player.isEmpty())
                    return;
                naming->started = true;
                sync();
            },
            [this, choice] {
                if (choice == choices)
                    naming.reset();
            });
    });
}

void MusicAssistant::playSongs(QStringList keys) {
    if (keys.isEmpty())
        return;
    naming.reset();
    // The chosen song does not wait for the others.
    const auto first = keys.takeFirst();
    session.request(
        playMedia,
        {{"queue_id", queue}, {"media", first}, {"option", "replace"}, {"shuffle", false}},
        [this, target = queue, keys, choice = ++choices](QJsonValue) {
            addSongs(target, keys, choice);
        });
}

void MusicAssistant::addSongs(const QString &target, const QStringList &keys, int choice) {
    if (keys.isEmpty() || choice != choices || choice == emptied)
        return;
    // The server leaves out the songs that it cannot find. A part without any other one fails, and
    // the next part may still have some.
    const auto next = [this, target, rest = keys.mid(songsAtOnce), choice] {
        addSongs(target, rest, choice);
    };
    session.request(
        playMedia,
        {{"queue_id", target},
         {"media", QJsonArray::fromStringList(keys.first(qMin(songsAtOnce, int(keys.size()))))},
         {"option", "add"}},
        [next](QJsonValue) { next(); }, next, true);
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
    if (naming &&
        (naming->started || (!container.key.isEmpty() && container.key != naming->before)))
        learnName(container.key, std::exchange(naming, {})->key);
    origin = container.key;
    container.aliases = names.values(origin);
}
