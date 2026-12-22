#pragma once
#include "provider.h"
#include <QHash>
#include <QJsonArray>
#include <functional>

// The library and the music services each know a part of the same artist or album. These functions
// make one list of both, where an item of the library stays itself.
struct Listed {
    Media media;
    // Where the item is: in the library and at the services.
    QStringList addresses;
    // A service may list a release twice, with and without explicit words.
    bool isExplicit = false;
};
// Both lists have an item of the same address.
bool meet(const QList<Listed> &one, const QList<Listed> &other);
// Fills what the library does not know about its own item.
void complete(Media &own, const Media &other);
QList<Media> joinReleases(QList<Listed> library, const QList<Listed> &services);
// The most played songs in their order, then the other ones of the library.
QList<Media> joinSongs(const QList<Listed> &ranked, QList<Listed> library);
// A whole album in its own order, then what only the library has. `places` tells where each song
// of the list is at the service.
QList<Media> joinAlbum(const QList<Listed> &whole, QList<Listed> library,
                       QHash<QString, QString> &places);

// The library has this item only under the name that stands for its ID.
bool heldByName(const QJsonValue &item);
// The album of these songs at a music service, from the web addresses of the songs. Only songs of
// `album` count when it is given.
QString albumPlace(const QJsonArray &songs, const QString &album = {});

// Calls `done` once all parts arrived. Each of them calls the returned function.
std::function<void()> afterAll(int parts, std::function<void()> done);
// A page made of several answers. A service may take much longer than the library, so after a short
// wait the page shows what is known, and the last answer completes it.
std::function<void()> assemble(QObject *owner, int parts, std::function<void(bool whole)> publish);
