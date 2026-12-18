#include "shelves.h"

namespace {
// Answers after the caller returns, as a network reply would.
template <typename Signal, typename... Args>
void later(ShelfProducer *producer, Signal signal, Args... args) {
    QMetaObject::invokeMethod(
        producer, [=] { emit(producer->*signal)(args...); }, Qt::QueuedConnection);
}
} // namespace

SourceShelves::SourceShelves(Provider &source, Playback &playback, QObject *parent)
    : ShelfProducer(parent), source(source), playback(playback) {
    connect(&source, &Provider::shelves, this, [this](int ticket, QList<Shelf> shelves) {
        if (pending.remove(ticket))
            emit listed(ticket, shelves);
    });
    connect(&source, &Provider::shelfItems, this, [this](int ticket, QList<Media> items) {
        if (!pending.remove(ticket))
            return;
        QVariantList rows;
        for (const auto &item : items)
            rows << item.view();
        emit loaded(ticket, rows);
    });
    connect(&source, &Provider::shelvesFailed, this, [this](int ticket) {
        if (pending.remove(ticket))
            emit failed(ticket);
    });
}

void SourceShelves::list(int ticket) {
    // Discovery is optional. Without it the source simply contributes no shelves.
    if (!playback.supports(Feature::Discovery)) {
        later(this, &ShelfProducer::listed, ticket, QList<Shelf>{});
        return;
    }
    if (!playback.online()) {
        later(this, &ShelfProducer::failed, ticket);
        return;
    }
    pending.insert(ticket);
    source.requestShelves(ticket);
}

void SourceShelves::load(int ticket, const QString &shelf) {
    if (!playback.supports(Feature::Discovery) || !playback.online()) {
        later(this, &ShelfProducer::failed, ticket);
        return;
    }
    pending.insert(ticket);
    source.requestShelf(ticket, shelf);
}

namespace {
struct LibraryShelf {
    const char *id;
    Section section;
    Shelf::Layout layout;
};
// Library listings are sorted by the source, usually by name. The titles claim nothing more.
constexpr LibraryShelf libraryShelves[] = {
    {"albums", Section::Albums, Shelf::Layout::Row},
    {"artists", Section::Artists, Shelf::Layout::Row},
    {"playlists", Section::Playlists, Shelf::Layout::Row},
    {"tracks", Section::Tracks, Shelf::Layout::List},
};
QString libraryTitle(Section section) {
    switch (section) {
    case Section::Albums:
        return QObject::tr("Albums");
    case Section::Artists:
        return QObject::tr("Artists");
    case Section::Playlists:
        return QObject::tr("Playlists");
    default:
        return QObject::tr("Tracks");
    }
}
} // namespace

LibraryShelves::LibraryShelves(Playback &playback, QObject *parent)
    : ShelfProducer(parent), playback(playback) {
    connect(&playback, &Playback::results, this, [this](int ticket, QVariantList rows, bool) {
        if (pending.remove(ticket))
            emit loaded(ticket, rows);
    });
    connect(&playback, &Playback::browseFailed, this, [this](int ticket) {
        if (pending.remove(ticket))
            emit failed(ticket);
    });
}

void LibraryShelves::list(int ticket) {
    QList<Shelf> shelves;
    if (playback.supports(Feature::Catalog)) {
        for (const auto &shelf : libraryShelves)
            shelves.append({shelf.id,
                            libraryTitle(shelf.section),
                            tr("Your library"),
                            {},
                            shelf.layout,
                            shelf.section});
    }
    later(this, &ShelfProducer::listed, ticket, shelves);
}

void LibraryShelves::load(int ticket, const QString &shelf) {
    for (const auto &entry : libraryShelves) {
        if (shelf == entry.id) {
            pending.insert(ticket);
            playback.browse(ticket, entry.section, "", "", 0);
            return;
        }
    }
    later(this, &ShelfProducer::failed, ticket);
}
