#include "arrangement.h"
#include "mauri.h"
#include "musicassistant.h"
#include <algorithm>
#include <memory>

// The library of the server: its sections page by page, their orders, and what a search finds
// there.

namespace {
// The first version of the server that sorts the songs of a playlist. It also takes an order as a
// field and a direction, where the earlier ones take one name for both.
constexpr int sortsPlaylists = 133;
constexpr int pageSize = 60;
// One page of what a search finds. It holds all of it in most libraries.
constexpr int foundAtOnce = 200;

QString librarySection(Section section) {
    switch (section) {
    case Section::Albums:
        return "albums";
    case Section::Artists:
        return "artists";
    case Section::Tracks:
        return "tracks";
    case Section::Playlists:
        return "playlists";
    default:
        return {};
    }
}
// The server puts what the names hold before what the artists made. The user chose one order.
QList<Media> inOrder(const QList<Media> &rows, Sorting sorting) {
    QList<Arrangement::Line> lines;
    for (const auto &row : rows)
        lines << Arrangement::line(row);
    if (sorting.order == Order::AsListed)
        sorting.order = Order::ByTitle;
    QList<Media> ordered;
    for (const auto place : Arrangement::sorted(lines, sorting))
        ordered << rows[place];
    return ordered;
}
} // namespace

bool MusicAssistant::canFind(Section section) const {
    return !librarySection(section).isEmpty();
}

bool MusicAssistant::canSort(Section section, Order order) const {
    if (section == Section::Detail)
        return session.schema >= sortsPlaylists;
    return section == Section::Tracks && order != Order::ByAlbum;
}

QJsonObject MusicAssistant::sortArgs(Section section, Sorting sorting) const {
    if (sorting.order == Order::AsListed || !canSort(section, sorting.order))
        return {};
    const bool library = section != Section::Detail, fields = session.schema >= sortsPlaylists;
    // The library knows its songs by a name without articles too, and goes by it unless told
    // otherwise.
    const QHash<Order, QString> names{
        {Order::ByTitle, library ? "sort_name" : "name"},
        {Order::ByArtist, fields ? "artist_name" : "track_artist_name"},
        {Order::ByAlbum, "album_name"},
        {Order::ByDuration, "duration"}};
    const auto name = names[sorting.order];
    if (fields)
        return {{"sort_field", name}, {"sort_direction", sorting.reversed ? "desc" : "asc"}};
    return {{"order_by", sorting.reversed ? name + "_desc" : name}};
}

void MusicAssistant::readLibrary(Section section, const QJsonObject &args,
                                 std::function<void(QList<Media>)> done,
                                 std::function<void()> failed) {
    session.request(
        "music/" + librarySection(section) + "/library_items", args,
        [this, done = std::move(done)](QJsonValue data) {
            QList<Media> rows;
            bool news = false;
            for (const QJsonValue item : data.toArray()) {
                news |= playlists.learn(item.toObject());
                rows << media(item.toObject());
            }
            if (news)
                emit mediaActionsChanged();
            done(rows);
        },
        std::move(failed));
}

void MusicAssistant::browseLibrary(int ticket, Section section, const QString &query, int offset,
                                   Sorting sorting) {
    const auto words = Arrangement::words(query);
    const int most = words.isEmpty() ? pageSize : foundAtOnce;
    auto args = sortArgs(section, sorting);
    args["limit"] = most;
    args["offset"] = offset;
    // Around a dash, the server looks for an artist on one side and for a title on the other.
    if (!words.isEmpty())
        args["search"] = query.simplified().replace(" - ", " ");
    const auto publish = [this, ticket](const QList<Media> &rows, bool more) {
        coverAlbums(rows, [this, ticket, more](const QList<Media> &covered) {
            emit results(ticket, covered, more);
        });
    };
    readLibrary(
        section, args,
        [=, this](const QList<Media> &rows) {
            const bool more = rows.size() == most;
            if (words.isEmpty() || more || offset > 0)
                publish(rows, more);
            // Signs part a word for Sillage only: "don´t". The server has looked for it already.
            else if (words.size() == 1 || !query.simplified().contains(' '))
                publish(inOrder(rows, sorting), false);
            else
                findWords(section, args, query, rows, [=](const QList<Media> &found) {
                    publish(inOrder(found, sorting), false);
                });
        },
        [this, ticket] { emit browseFailed(ticket); });
}

// The server looks for a text as it is, in the names or in the names of the artists. The words may
// come in another order, or belong to both. So the longest ones are looked for one by one, and what
// they find has to hold the others.
void MusicAssistant::findWords(Section section, QJsonObject args, const QString &query,
                               const QList<Media> &known, std::function<void(QList<Media>)> done) {
    auto longest = query.simplified().split(' ');
    std::ranges::stable_sort(longest, std::greater{}, &QString::size);
    longest = longest.first(2);
    const auto found = std::make_shared<QList<Media>>(known);
    const auto arrived =
        afterAll(int(longest.size()), [found, done = std::move(done)] { done(*found); });
    for (const auto &word : std::as_const(longest)) {
        args["search"] = word;
        readLibrary(
            section, args,
            [found, arrived, words = Arrangement::words(query)](const QList<Media> &rows) {
                for (const auto &row : rows) {
                    const bool known =
                        std::ranges::find(*found, row.key, &Media::key) != found->cend();
                    if (!known &&
                        Arrangement::holds(Arrangement::text(Arrangement::line(row)), words))
                        *found << row;
                }
                arrived();
            },
            arrived);
    }
}

void MusicAssistant::requestCount(int ticket, Section section) {
    const auto name = librarySection(section);
    if (name.isEmpty())
        return;
    session.request(
        "music/" + name + "/count", {},
        [this, ticket](QJsonValue total) {
            if (total.isDouble())
                emit counted(ticket, total.toInt());
        },
        {}, true);
}
