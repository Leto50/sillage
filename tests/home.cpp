#include "fake_provider.h"
#include <QAbstractItemModelTester>
#include <QJsonDocument>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QScopeGuard>
#include <QSettings>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <cmath>

namespace {
Shelf shelf(const QString &id, const QString &title, Shelf::Layout layout = {},
            const QString &origin = {}) {
    return {id, title, {}, origin, layout, {}};
}
Media item(const QString &key, const QString &kind, const QString &title = "Title") {
    return {key, title, "", "", kind};
}
// A composer over the fake source, with the producers that the application uses.
struct Rig {
    FakeProvider source;
    std::unique_ptr<Playback> playback;
    std::unique_ptr<SourceShelves> sourceShelves;
    std::unique_ptr<LibraryShelves> libraryShelves;
    std::unique_ptr<Home> home;
    explicit Rig(bool discovery, bool catalog = true) {
        source.hasDiscovery = discovery;
        source.hasCatalog = catalog;
        source.defer = true;
        playback = std::make_unique<Playback>(source);
        sourceShelves = std::make_unique<SourceShelves>(source, *playback);
        libraryShelves = std::make_unique<LibraryShelves>(*playback);
        home = std::make_unique<Home>(
            *playback, source.session,
            QList<ShelfProducer *>{sourceShelves.get(), libraryShelves.get()});
        source.session.restore();
    }
    QVariant role(int row, Home::Role role) const { return home->data(home->index(row), role); }
    QString key(int row) const { return role(row, Home::IdRole).toString(); }
    QString status(int row) const { return role(row, Home::StatusRole).toString(); }
    Catalog *items(int row) const {
        return qobject_cast<Catalog *>(role(row, Home::ItemsRole).value<QObject *>());
    }
    QStringList keys() const {
        QStringList all;
        for (int row = 0; row < home->count(); ++row)
            all << key(row);
        return all;
    }
    // Lists the given source shelves and lets the library answer.
    void list(const QList<Shelf> &shelves) {
        home->refresh();
        QCoreApplication::processEvents();
        QVERIFY(!source.shelfListings.isEmpty());
        emit source.shelves(source.shelfListings.last(), shelves);
    }
    int lastShelfTicket(const QString &id) const {
        for (auto it = source.shelfRequests.crbegin(); it != source.shelfRequests.crend(); ++it)
            if (it->second == id)
                return it->first;
        return -1;
    }
};
const QStringList library{"library/albums", "library/artists", "library/playlists",
                          "library/tracks"};

// Applies appearance settings, and puts the previous ones back at the end of a test.
class Appearance {
    QSettings prefs;
    const QString key = "appearance/preferences";
    const QVariant old = prefs.value(key);

  public:
    explicit Appearance(const QVariantMap &values) {
        prefs.setValue(key, QJsonDocument::fromVariant(values).toJson());
    }
    ~Appearance() { old.isValid() ? prefs.setValue(key, old) : prefs.remove(key); }
    Q_DISABLE_COPY_MOVE(Appearance)
};

QList<QQuickItem *> findItems(QQuickItem *root, const std::function<bool(QQuickItem *)> &match) {
    QList<QQuickItem *> found;
    const auto walk = [&](auto &&self, QQuickItem *item) -> void {
        for (auto *child : item->childItems()) {
            if (child->isVisible() && match(child))
                found.append(child);
            self(self, child);
        }
    };
    walk(walk, root);
    return found;
}
QQuickItem *card(QQuickItem *root, const QString &key) {
    const auto cards = findItems(root, [&](QQuickItem *item) {
        return (QString(item->metaObject()->className()).startsWith("AlbumCard") ||
                item->objectName() == "stationCard") &&
               item->property("entry").toMap().value("key").toString() == key;
    });
    return cards.value(0);
}
QQuickItem *shelfItem(QQuickItem *root, const QString &id) {
    const auto shelves = findItems(root, [&](QQuickItem *item) {
        return item->objectName() == "homeShelf" && item->property("shelfId").toString() == id;
    });
    return shelves.value(0);
}
// A card of the shelf at this position of the page. The list also keeps cards for later reuse.
QQuickItem *cardAt(QQuickWindow *window, int shelf, int index) {
    const auto at = [](QObject *list, int position) {
        QQuickItem *item = nullptr;
        if (list)
            QMetaObject::invokeMethod(list, "itemAtIndex", Q_RETURN_ARG(QQuickItem *, item),
                                      Q_ARG(int, position));
        return item;
    };
    auto *row = at(window->findChild<QQuickItem *>("homePage"), shelf);
    return at(row ? row->property("rail").value<QObject *>() : nullptr, index);
}
void click(QQuickWindow *window, QQuickItem *item) {
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                      item->mapToScene({item->width() / 2, item->height() / 2}).toPoint());
}
} // namespace

class HomeTest : public QObject {
    Q_OBJECT
  private slots:
    void initTestCase() {
        QCoreApplication::setOrganizationName("SillageTests");
        QQuickStyle::setStyle("Basic");
        qmlRegisterUncreatableType<Provider>("Sillage", 1, 0, "Source", "Énumérations");
    }

    void composition() {
        Rig rig(true);
        QAbstractItemModelTester tester(rig.home.get(),
                                        QAbstractItemModelTester::FailureReportingMode::QtTest);
        rig.home->refresh();
        QVERIFY(rig.home->loading());
        QCoreApplication::processEvents();
        // The page waits for every producer, so a fast one never reorders the page later.
        QCOMPARE(rig.home->count(), 0);
        emit rig.source.shelves(rig.source.shelfListings.last(),
                                {shelf("mix", "Mix"),
                                 shelf("mix", "Same ID"),
                                 shelf("", "No ID"),
                                 shelf("untitled", ""),
                                 {"radio", "Stations", "Live", "Service", Shelf::Layout::Row, {}}});
        QVERIFY(!rig.home->loading());
        QVERIFY(!rig.home->incomplete());
        QCOMPARE(rig.keys(), QStringList({"source/mix", "source/radio"}) + library);
        QCOMPARE(rig.role(0, Home::TitleRole).toString(), "Mix");
        QCOMPARE(rig.role(1, Home::SubtitleRole).toString(), "Live");
        QCOMPARE(rig.role(1, Home::OriginRole).toString(), "Service");
        QCOMPARE(rig.role(1, Home::LayoutRole).toString(), "row");
        QCOMPARE(rig.role(0, Home::LayoutRole).toString(), "auto");
        QCOMPARE(rig.role(0, Home::MoreRole).toString(), "");
        QCOMPARE(rig.role(2, Home::MoreRole).toString(), "albums");
        QCOMPARE(rig.role(5, Home::LayoutRole).toString(), "list");
        for (int row = 0; row < rig.home->count(); ++row)
            QCOMPARE(rig.status(row), "idle");
        // Nothing loads until a view asks for it.
        QVERIFY(rig.source.shelfRequests.isEmpty());
        QVERIFY(rig.source.history.isEmpty());

        // The source and the library may use the same shelf ID without colliding.
        rig.list({shelf("albums", "Source albums")});
        QCOMPARE(rig.keys(), QStringList{"source/albums"} + library);
    }

    void stationRowRefresh() {
        Rig rig(true);
        auto station = item("one", "station").view();
        auto stream = item("two", "radio").view();
        const auto publish = [&](const QVariantMap &second) {
            rig.home->preview({QVariantMap{{"id", "misc"},
                                           {"title", "From a source"},
                                           {"items", QVariantList{station, second}}}});
        };
        publish(stream);
        QCOMPARE(rig.role(0, Home::KindRole).toString(), "station");
        auto *items = rig.items(0);
        QSignalSpy reset(rig.home.get(), &Home::modelReset);
        publish(item("two", "album").view());
        QCOMPARE(rig.role(0, Home::KindRole).toString(), "");
        QCOMPARE(rig.items(0), items);
        QCOMPARE(items->at(1)["kind"].toString(), "album");
        publish(stream);
        QCOMPARE(rig.role(0, Home::KindRole).toString(), "station");
        QCOMPARE(reset.size(), 0);
    }

    void boundedLoading() {
        Rig rig(true);
        QList<Shelf> shelves;
        for (int i = 0; i < Home::shelfLimit + 6; ++i)
            shelves.append(shelf("s" + QString::number(i), "Shelf"));
        rig.list(shelves);
        QCOMPARE(rig.home->count(), Home::shelfLimit);
        for (int row = 0; row < rig.home->count(); ++row)
            rig.home->request(row);
        QCoreApplication::processEvents();
        QCOMPARE(rig.source.shelfRequests.size(), Home::concurrentLoads);
        QCOMPARE(rig.status(0), "loading");
        // Requesting again neither duplicates nor reorders the queue.
        rig.home->request(0);
        rig.home->request(7);
        QCoreApplication::processEvents();
        QCOMPARE(rig.source.shelfRequests.size(), Home::concurrentLoads);

        QList<Media> many{item("", "track")};
        for (int i = 0; i < 40; ++i)
            many.append(item("k" + QString::number(i % 30), i % 2 ? "album" : "track"));
        emit rig.source.shelfItems(rig.source.shelfRequests[0].first, many);
        QCOMPARE(rig.status(0), "ready");
        QCOMPARE(rig.items(0)->count(), Home::itemLimit);
        QCOMPARE(rig.items(0)->first()["key"].toString(), "k0");
        emit rig.source.shelfItems(rig.source.shelfRequests[1].first, {});
        QCOMPARE(rig.status(1), "empty");
        QCoreApplication::processEvents();
        // Each answer frees one slot, in page order.
        QCOMPARE(rig.source.shelfRequests.size(), Home::concurrentLoads + 2);
        QCOMPARE(rig.source.shelfRequests.last().second, "s5");
        QCOMPARE(rig.home->first("album")["key"].toString(), "k1");
        QVERIFY(rig.home->first("radio").isEmpty());
    }

    void failures() {
        Rig rig(true);
        rig.home->refresh();
        QCoreApplication::processEvents();
        emit rig.source.shelvesFailed(rig.source.shelfListings.last());
        // The library still fills the page when the source cannot list its shelves.
        QCOMPARE(rig.keys(), library);
        QVERIFY(rig.home->incomplete());

        rig.list({shelf("a", "A"), shelf("b", "B")});
        QVERIFY(!rig.home->incomplete());
        rig.home->request(0);
        rig.home->request(1);
        QCoreApplication::processEvents();
        emit rig.source.shelvesFailed(rig.lastShelfTicket("a"));
        emit rig.source.shelfItems(rig.lastShelfTicket("b"), {item("b1", "album")});
        QCOMPARE(rig.status(0), "failed");
        QCOMPARE(rig.status(1), "ready");
        rig.home->request(0);
        QCOMPARE(rig.status(0), "loading");
        QCoreApplication::processEvents();
        emit rig.source.shelfItems(rig.lastShelfTicket("a"), {item("a1", "album")});
        QCOMPARE(rig.status(0), "ready");

        // A failed listing keeps the shelves already shown, and a failed reload keeps items.
        rig.home->refresh();
        QCoreApplication::processEvents();
        emit rig.source.shelvesFailed(rig.source.shelfListings.last());
        QCOMPARE(rig.keys(), QStringList({"source/a", "source/b"}) + library);
        QVERIFY(rig.home->incomplete());
        QCoreApplication::processEvents();
        emit rig.source.shelvesFailed(rig.lastShelfTicket("b"));
        QCOMPARE(rig.status(1), "ready");
        QCOMPARE(rig.items(1)->first()["key"].toString(), "b1");
    }

    void refreshInPlace() {
        Rig rig(true);
        QAbstractItemModelTester tester(rig.home.get(),
                                        QAbstractItemModelTester::FailureReportingMode::QtTest);
        rig.list({shelf("a", "A"), shelf("b", "B"), shelf("c", "C")});
        for (int row = 0; row < 3; ++row)
            rig.home->request(row);
        QCoreApplication::processEvents();
        emit rig.source.shelfItems(rig.lastShelfTicket("a"), {item("a1", "album")});
        emit rig.source.shelfItems(rig.lastShelfTicket("b"), {item("b1", "album")});
        const QPersistentModelIndex b(rig.home->index(1));
        const QPointer<Catalog> bItems = rig.items(1);
        QSignalSpy reset(rig.home.get(), &Home::modelReset);
        QSignalSpy cleared(bItems.data(), &Catalog::modelReset);
        const int requests = int(rig.source.shelfRequests.size());

        rig.home->refresh();
        QCoreApplication::processEvents();
        // Until the new listing arrives, the page is unchanged.
        QCOMPARE(rig.keys(), QStringList({"source/a", "source/b", "source/c"}) + library);
        emit rig.source.shelves(rig.source.shelfListings.last(),
                                {shelf("c", "C"), shelf("b", "B renamed"), shelf("d", "D")});
        QCOMPARE(rig.keys(), QStringList({"source/c", "source/b", "source/d"}) + library);
        QCOMPARE(b.row(), 1);
        QCOMPARE(rig.items(1), bItems.data());
        QCOMPARE(rig.role(1, Home::TitleRole).toString(), "B renamed");
        QCOMPARE(rig.status(1), "ready");
        QCOMPARE(rig.status(2), "idle");
        QVERIFY(!bItems.isNull());
        QCoreApplication::processEvents();
        // Loaded shelves reload in the background. The pending one is not requested twice.
        QStringList reloaded;
        for (int i = requests; i < rig.source.shelfRequests.size(); ++i)
            reloaded << rig.source.shelfRequests[i].second;
        QCOMPARE(reloaded, QStringList{"b"});
        QCOMPARE(bItems->count(), 1);
        emit rig.source.shelfItems(rig.lastShelfTicket("b"),
                                   {item("b0", "album"), item("b1", "album")});
        QCOMPARE(bItems->count(), 2);
        QCOMPARE(reset.size(), 0);
        QCOMPARE(cleared.size(), 0);
        // The answer to the original request of C still lands.
        emit rig.source.shelfItems(rig.lastShelfTicket("c"), {item("c1", "artist")});
        QCOMPARE(rig.status(0), "ready");
    }

    void staleAnswersAndSourceChanges() {
        Rig rig(true);
        rig.home->refresh();
        QCoreApplication::processEvents();
        const int stale = rig.source.shelfListings.last();
        rig.home->refresh();
        QCoreApplication::processEvents();
        emit rig.source.shelves(stale, {shelf("old", "Old")});
        QCOMPARE(rig.home->count(), 0);
        emit rig.source.shelves(rig.source.shelfListings.last(), {shelf("new", "New")});
        QCOMPARE(rig.keys(), QStringList{"source/new"} + library);

        rig.home->request(0);
        QCoreApplication::processEvents();
        const int pending = rig.lastShelfTicket("new");
        rig.source.session.connection = Connection::Offline;
        emit rig.source.session.changed();
        QCOMPARE(rig.home->count(), 0);
        emit rig.source.shelfItems(pending, {item("late", "track")});
        QCOMPARE(rig.home->count(), 0);
        QVERIFY(rig.home->first("track").isEmpty());

        // Offline, the source cannot list. The library shelves are still described.
        rig.home->refresh();
        QCoreApplication::processEvents();
        QCOMPARE(rig.keys(), library);
        QVERIFY(rig.home->incomplete());
        rig.source.session.restore();
        rig.list({shelf("new", "New")});
        QCOMPARE(rig.keys(), QStringList{"source/new"} + library);
        QVERIFY(!rig.home->incomplete());
    }

    void catalogOnlySource() {
        Rig rig(false);
        rig.source.defer = false;
        rig.home->refresh();
        QCoreApplication::processEvents();
        QVERIFY(rig.source.shelfListings.isEmpty());
        QCOMPARE(rig.keys(), library);
        for (int row = 0; row < rig.home->count(); ++row)
            rig.home->request(row);
        QTRY_COMPARE(rig.status(3), "ready");
        QCOMPARE(rig.status(0), "empty");
        QCOMPARE(rig.home->first("track")["key"].toString(), "opaque");
        QCOMPARE(rig.source.requests, QList<Section>({Section::Albums, Section::Artists,
                                                      Section::Playlists, Section::Tracks}));
    }

    void discoveryWithoutCatalog() {
        Rig rig(true, false);
        rig.list({shelf("mix", "Mix")});
        QCOMPARE(rig.keys(), QStringList{"source/mix"});
    }

    void renderer_data() {
        QTest::addColumn<QString>("style");
        QTest::addColumn<QString>("density");
        QTest::addColumn<QSize>("size");
        QTest::newRow("floating-wide")
            << QString("floating") << QString("standard") << QSize(1320, 820);
        QTest::newRow("fixed-compact") << QString("fixed") << QString("compact") << QSize(900, 600);
    }
    // The same QML renders source shelves of any media kind and the library shelves.
    void renderer() {
        QFETCH(QString, style);
        QFETCH(QString, density);
        QFETCH(QSize, size);
        const Appearance appearance(
            {{"playerStyle", style}, {"density", density}, {"motion", "off"}});
        FakeProvider source;
        source.defer = true;
        source.hasDiscovery = true;
        Interface ui(source);
        QQmlApplicationEngine engine;
        ui.load(engine, false);
        QVERIFY(!engine.rootObjects().isEmpty());
        auto window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window);
        window->resize(size);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        auto nav = window->findChild<QObject *>("navigation");
        QVERIFY(nav);
        ui.session.restore();
        QTRY_COMPARE(source.shelfListings.size(), 1);
        emit source.shelves(source.shelfListings.last(),
                            {{"stations", "Stations", "Live", "Service", Shelf::Layout::Row, {}},
                             shelf("picks", "Picks", Shelf::Layout::Grid),
                             shelf("broken", "Broken"),
                             shelf("nothing", "Nothing")});
        QTRY_COMPARE(ui.home.count(), 8);
        auto *page = window->findChild<QQuickItem *>("homePage");
        QVERIFY(page);
        const auto answer = [&](const QString &id, const QList<Media> &rows) {
            QTRY_VERIFY(std::ranges::any_of(
                source.shelfRequests, [&](const auto &request) { return request.second == id; }));
            for (const auto &[ticket, shelf] : std::as_const(source.shelfRequests))
                if (shelf == id)
                    emit source.shelfItems(ticket, rows);
        };
        auto station = item("station-1", "station", "Night station");
        station.browsable = false;
        station.art = "qrc:/assets/art/3.jpg";
        auto stream = item("radio-1", "radio", "Live stream");
        stream.browsable = false;
        answer("stations", {station, stream});
        answer("picks", {item("album-1", "album", "Album"), item("artist-1", "artist", "Artist")});
        QTRY_VERIFY(std::ranges::any_of(
            source.shelfRequests, [](const auto &request) { return request.second == "broken"; }));
        for (const auto &[ticket, shelf] : std::as_const(source.shelfRequests))
            if (shelf == "broken")
                emit source.shelvesFailed(ticket);
        answer("nothing", {});

        QQuickItem *stations = nullptr;
        QTRY_VERIFY((stations = shelfItem(page, "source/stations")));
        auto backdrop = window->findChild<QQuickItem *>("backdrop");
        QVERIFY(backdrop && backdrop->property("source").toUrl().isEmpty());
        auto captions = findItems(
            stations, [](QQuickItem *item) { return item->objectName() == "shelfCaption"; });
        QCOMPARE(captions.size(), 1);
        QCOMPARE(captions.first()->property("text").toString(), "Live  ·  Service");
        QVERIFY(!shelfItem(page, "source/nothing"));
        QQuickItem *broken = shelfItem(page, "source/broken");
        QVERIFY(broken);
        QVERIFY(
            QMetaObject::invokeMethod(page, "positionViewAtIndex", Q_ARG(int, 2), Q_ARG(int, 0)));
        auto retry =
            findItems(broken, [](QQuickItem *item) { return item->objectName() == "shelfRetry"; });
        QCOMPARE(retry.size(), 1);
        const auto requests = source.shelfRequests.size();
        click(window, retry.first());
        QTRY_COMPARE(source.shelfRequests.size(), requests + 1);
        QCOMPARE(source.shelfRequests.last().second, "broken");
        QVERIFY(findItems(page, [](QQuickItem *item) {
                    return item->objectName() == "shelfGrid";
                }).size() == 1);

        // A station plays. It has no details page and cannot be queued.
        QVERIFY(QMetaObject::invokeMethod(page, "positionViewAtBeginning"));
        QQuickItem *stationCard = nullptr;
        QTRY_VERIFY((stationCard = card(page, "station-1")));
        QCOMPARE(stationCard->objectName(), "stationCard");
        QCOMPARE(stationCard->property("compact").toBool(), density == "compact");
        QTRY_VERIFY(card(page, "radio-1"));
        QCOMPARE(stationCard->width() > card(page, "radio-1")->width(), density != "compact");
        click(window, stationCard);
        QCOMPARE(source.played, "station-1");
        QCOMPARE(nav->property("page").toString(), "home");
        QVariant queueable;
        QVERIFY(QMetaObject::invokeMethod(nav, "canQueueItem", Q_RETURN_ARG(QVariant, queueable),
                                          Q_ARG(QVariant, station.view())));
        QVERIFY(!queueable.toBool());
        QVariant openable;
        const QVariantMap podcast{{"key", "podcast-1"}, {"kind", "podcast"}, {"playable", false}};
        QVERIFY(QMetaObject::invokeMethod(nav, "canOpen", Q_RETURN_ARG(QVariant, openable),
                                          Q_ARG(QVariant, podcast)));
        QVERIFY(!openable.toBool());

        // An album opens its details, and going back restores the scroll position.
        QVERIFY(
            QMetaObject::invokeMethod(page, "positionViewAtIndex", Q_ARG(int, 1), Q_ARG(int, 0)));
        // A loaded station row can have a different height from its placeholder.
        // ListView compensates by moving its origin. Measure the visible offset.
        const auto offset = [&] {
            return page->property("contentY").toReal() - page->property("originY").toReal();
        };
        const qreal position = offset();
        QVERIFY(position > 0);
        QQuickItem *albumCard = nullptr;
        QTRY_VERIFY((albumCard = card(page, "album-1")));
        const auto albumY = albumCard->mapToScene({}).y();
        click(window, albumCard);
        QCOMPARE(nav->property("page").toString(), "detail");
        QCOMPARE(nav->property("detail").toMap()["key"].toString(), "album-1");
        QVERIFY(QMetaObject::invokeMethod(nav, "back", Q_ARG(QVariant, false)));
        QTRY_VERIFY((page = window->findChild<QQuickItem *>("homePage")));
        // Shelves stay in the composer between visits, so the position returns before the
        // new listing arrives.
        QTRY_COMPARE(offset(), position);
        QCOMPARE(source.shelfListings.size(), 2);
        QVERIFY(card(page, "album-1"));
        QTRY_COMPARE(card(page, "album-1")->mapToScene({}).y(), albumY);
        QCOMPARE(source.played, "station-1");

        // Library shelves link to their full listing, unless they already show everything.
        QVERIFY(
            QMetaObject::invokeMethod(page, "positionViewAtIndex", Q_ARG(int, 4), Q_ARG(int, 0)));
        QQuickItem *albums = nullptr, *artists = nullptr;
        QTRY_VERIFY((albums = shelfItem(page, "library/albums")));
        QTRY_VERIFY((artists = shelfItem(page, "library/artists")));
        QList<Media> many;
        for (int i = 0; i < 12; ++i)
            many.append(item("own-" + QString::number(i), "album"));
        QTRY_VERIFY(source.history.contains(Section::Albums));
        source.answer(Section::Albums, many);
        QTRY_VERIFY(source.history.contains(Section::Artists));
        source.answer(Section::Artists, {item("own-artist", "artist")});
        const auto more = [](QQuickItem *shelf) {
            return findItems(shelf,
                             [](QQuickItem *item) { return item->objectName() == "shelfMore"; });
        };
        QTRY_VERIFY(card(page, "own-0") && card(page, "own-artist"));
        QCOMPARE(more(artists).size(), 0);
        QCOMPARE(more(albums).size(), 1);
        // Bring the title of the shelf out from under the toolbar.
        page->setProperty("contentY", page->property("contentY").toReal() - 120);
        QCoreApplication::processEvents();
        click(window, more(albums).first());
        QCOMPARE(nav->property("page").toString(), "albums");
    }

    // The first station of a row is wide, and all of them become strips when space is short.
    void stationSizes() {
        const Appearance appearance({{"motion", "off"}});
        FakeProvider source;
        Interface ui(source);
        QQmlApplicationEngine engine;
        ui.load(engine, true);
        QVERIFY(!engine.rootObjects().isEmpty());
        auto window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window && QTest::qWaitForWindowExposed(window));
        // Rows create their cards in the background. Let them finish before anything changes.
        const auto settle = [] { QTest::qWait(150); };
        settle();
        window->resize(1440, 900);
        QTRY_COMPARE(window->width(), 1440);
        const auto publish = [&](int stations) {
            settle();
            QVariantList first, second;
            for (int i = 0; i < stations; ++i)
                first.append(item("s" + QString::number(i), "station",
                                  i ? "Station" : "A long name that needs several lines to fit")
                                 .view());
            for (int i = 0; i < 12; ++i)
                second.append(item("a" + QString::number(i), "artist").view());
            ui.home.preview({QVariantMap{{"id", "s"}, {"title", "Stations"}, {"items", first}},
                             QVariantMap{{"id", "a"}, {"title", "Artists"}, {"items", second}}});
        };
        auto *page = window->findChild<QQuickItem *>("homePage");
        QVERIFY(page);
        const auto right = [&](int shelf, int index) {
            auto *card = cardAt(window, shelf, index);
            return card ? card->mapRectToItem(page, card->boundingRect()).right() : 0;
        };
        const auto fills = [&](int shelf, int index) {
            return std::abs(right(shelf, index) - page->width() +
                            page->property("rightMargin").toReal()) < 1;
        };

        // Three stations and five covers share the width.
        publish(5);
        QTRY_VERIFY(fills(0, 2));
        QTRY_VERIFY(fills(1, 4));
        auto *lead = cardAt(window, 0, 0);
        QVERIFY(std::abs(lead->width() / cardAt(window, 0, 1)->width() - 2.14) < 0.01);
        QCOMPARE(lead->height(), 246);
        // The long name stays in its column and is not cut.
        const auto names =
            findItems(lead, [](QQuickItem *item) { return item->objectName() == "stationName"; });
        QCOMPARE(names.size(), 1);
        QVERIFY(!names.first()->property("truncated").toBool());
        QVERIFY(names.first()->property("lineCount").toInt() > 1);
        QVERIFY(names.first()->mapRectToItem(lead, names.first()->boundingRect()).right() <
                lead->width() / 2);
        // Two stations fill the width as well.
        publish(2);
        QTRY_VERIFY(fills(0, 1));

        settle();
        window->resize(900, 580);
        QTRY_VERIFY(fills(1, 3));
        QTRY_VERIFY(cardAt(window, 0, 0)->property("compact").toBool());
        QCOMPARE(cardAt(window, 0, 0)->width(), cardAt(window, 0, 1)->width());
        QCOMPARE(cardAt(window, 0, 0)->height(), 55);
        // Beside a wide column and an open panel, a station takes the whole row to show its name.
        settle();
        auto *nav = window->findChild<QObject *>("navigation");
        QVERIFY(nav);
        const auto width = cardAt(window, 0, 0)->width();
        ui.system.setSidebarWidth(280);
        nav->setProperty("panel", true);
        QTRY_VERIFY(fills(0, 0));
        nav->setProperty("panel", false);
        ui.system.setSidebarWidth(0);
        QTRY_COMPARE(cardAt(window, 0, 0)->width(), width);
        settle();
        // The header changes height with the window. The page still starts with its title.
        window->resize(1440, 900);
        QTRY_VERIFY(fills(1, 4));
        QTRY_COMPARE(page->property("contentY"), page->property("originY"));
        settle();
    }

    // White text stays readable on any artwork, in both themes and in every form of the card.
    void stationContrast() {
        if (qgetenv("QT_QUICK_BACKEND") == "software")
            QSKIP("Station cards require a shader backend. Run this slot under Xvfb with OpenGL.");
        QTemporaryDir folder;
        QVERIFY(folder.isValid());
        QStringList covers;
        const auto save = [&](const QString &id, const std::function<QColor(int, int)> &colour) {
            QImage image(256, 256, QImage::Format_ARGB32);
            for (int y = 0; y < image.height(); ++y)
                for (int x = 0; x < image.width(); ++x)
                    image.setPixelColor(x, y, colour(x, y));
            const auto path = folder.filePath(id + ".png");
            QVERIFY(image.save(path));
            covers << QUrl::fromLocalFile(path).toString();
        };
        save("white", [](int, int) { return QColor(Qt::white); });
        save("yellow", [](int, int) { return QColor(Qt::yellow); });
        save("checks",
             [](int x, int y) { return QColor((x / 12 + y / 12) % 2 ? Qt::white : Qt::black); });
        save("clear", [](int, int) { return QColor(Qt::transparent); });
        covers << "qrc:/assets/art/2.jpg" << "qrc:/assets/art/8.jpg";

        const Appearance appearance({{"motion", "off"}});
        FakeProvider source;
        Interface ui(source);
        QQmlApplicationEngine engine;
        ui.load(engine, true);
        QVERIFY(!engine.rootObjects().isEmpty());
        auto window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window && QTest::qWaitForWindowExposed(window));
        QTest::qWait(300);
        // The lowest contrast of a text with what lies behind it, measured without the text.
        const auto channel = [](double value) {
            return value <= 0.04045 ? value / 12.92 : std::pow((value + 0.055) / 1.055, 2.4);
        };
        const auto luminance = [&](double r, double g, double b) {
            return 0.2126 * channel(r) + 0.7152 * channel(g) + 0.0722 * channel(b);
        };
        const auto lowest = [&](const QImage &image, const QRectF &area, double opacity) {
            double worst = 21;
            const qreal scale = image.devicePixelRatio();
            for (int y = qFloor(area.top() * scale); y < area.bottom() * scale; ++y)
                for (int x = qFloor(area.left() * scale); x < area.right() * scale; ++x) {
                    const auto c = image.pixelColor(x, y);
                    const auto ink = [&](double value) { return value + (1 - value) * opacity; };
                    const double behind = luminance(c.redF(), c.greenF(), c.blueF());
                    worst = std::min(
                        worst, (luminance(ink(c.redF()), ink(c.greenF()), ink(c.blueF())) + 0.05) /
                                   (behind + 0.05));
                }
            return worst;
        };
        const auto texts = [](QQuickItem *root, const char *id) {
            return findItems(root, [&](QQuickItem *item) { return item->objectName() == id; });
        };
        int measured = 0;
        for (const auto size : {QSize(1440, 900), QSize(900, 580)}) {
            window->resize(size);
            QTRY_COMPARE(window->size(), size);
            for (const auto mode : {"dark", "light"}) {
                ui.system.setPreference("mode", mode);
                for (const auto &cover : std::as_const(covers)) {
                    QVariantList rows;
                    for (int i = 0; i < 3; ++i) {
                        auto station = item(cover + QString::number(i), "station", "Night station");
                        station.art = cover;
                        rows.append(station.view());
                    }
                    ui.home.preview(
                        {QVariantMap{{"id", "s"}, {"title", "Stations"}, {"items", rows}}});
                    // The effect appears once the artwork is loaded.
                    QHash<QQuickItem *, qreal> inks;
                    for (int i = 0; i < 3; ++i) {
                        const auto key = cover + QString::number(i);
                        QTRY_VERIFY(cardAt(window, 0, i) &&
                                    cardAt(window, 0, i)->property("entry").toMap()["key"] == key);
                        auto *station = cardAt(window, 0, i);
                        QTRY_COMPARE(texts(station, "stationSurface").size(), 1);
                        for (auto *text :
                             texts(station, "stationKind") + texts(station, "stationName")) {
                            inks.insert(text, text->opacity());
                            text->setOpacity(0);
                        }
                    }
                    QTest::qWait(60);
                    QCOMPARE(inks.size(), 6);
                    const auto image = window->grabWindow();
                    for (auto it = inks.cbegin(); it != inks.cend(); ++it) {
                        auto *text = it.key();
                        const bool title = text->objectName() == "stationName";
                        const qreal ink =
                            it.value() * text->property("color").value<QColor>().alphaF();
                        const QRectF box(0, 0, text->property("contentWidth").toReal(),
                                         text->property("contentHeight").toReal());
                        const double contrast = lowest(image, text->mapRectToScene(box), ink);
                        const bool large =
                            title && text->property("font").value<QFont>().pixelSize() >= 19;
                        QVERIFY2(contrast >= (large ? 3.0 : 4.5),
                                 qPrintable(QString("%1 %2 %3: %4:1 behind %5")
                                                .arg(cover.section('/', -1), mode)
                                                .arg(size.width())
                                                .arg(contrast, 0, 'f', 2)
                                                .arg(text->objectName())));
                        ++measured;
                        text->setOpacity(it.value());
                    }
                }
            }
        }
        QCOMPARE(measured, 2 * 2 * 6 * 6);
    }

    // Library changes refresh the page in place without moving the reader.
    void backgroundRefresh() {
        const Appearance appearance({{"motion", "off"}});
        FakeProvider source;
        source.defer = true;
        source.hasDiscovery = true;
        Interface ui(source);
        QQmlApplicationEngine engine;
        ui.load(engine, false);
        auto window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        ui.session.restore();
        QList<Shelf> shelves;
        for (int i = 0; i < 6; ++i)
            shelves.append(shelf("s" + QString::number(i), "Shelf " + QString::number(i)));
        QTRY_COMPARE(source.shelfListings.size(), 1);
        emit source.shelves(source.shelfListings.last(), shelves);
        QList<Media> albums;
        for (int i = 0; i < 8; ++i)
            albums.append(item("album-" + QString::number(i), "album"));
        // Library shelves answer empty and disappear. Source shelves get albums.
        const auto answerAll = [&] {
            for (int round = 0; round < 6; ++round) {
                QTest::qWait(20);
                for (const auto &[ticket, shelf] : std::exchange(source.shelfRequests, {}))
                    emit source.shelfItems(ticket, albums);
                for (auto section : {Section::Albums, Section::Artists, Section::Tracks})
                    source.answer(section, {});
                source.answer(Section::Playlists, {});
            }
        };
        auto *page = window->findChild<QQuickItem *>("homePage");
        QVERIFY(page);
        QTRY_VERIFY(!source.shelfRequests.isEmpty());
        answerAll();
        QTRY_COMPARE(ui.home.data(ui.home.index(1), Home::StatusRole).toString(), "ready");
        page->setProperty("contentY", page->property("originY").toReal() + 400);
        QCoreApplication::processEvents();
        const auto position = page->property("contentY").toReal();
        QSignalSpy reset(&ui.home, &Home::modelReset);
        emit source.libraryChanged();
        QTRY_COMPARE(source.shelfListings.size(), 2);
        emit source.shelves(source.shelfListings.last(), shelves);
        QTRY_VERIFY(!source.shelfRequests.isEmpty());
        answerAll();
        QCoreApplication::processEvents();
        QCOMPARE(window->findChild<QQuickItem *>("homePage"), page);
        QCOMPARE(page->property("contentY").toReal(), position);
        QCOMPARE(reset.size(), 0);
    }

    // A source with its own shelves but no library still opens on the home page.
    void discoveryOnlyApp() {
        FakeProvider source;
        source.defer = true;
        source.hasDiscovery = true;
        source.hasCatalog = false;
        Interface ui(source);
        QQmlApplicationEngine engine;
        ui.load(engine, false);
        QVERIFY(!engine.rootObjects().isEmpty());
        auto window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window);
        window->resize(1320, 820);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        auto nav = window->findChild<QObject *>("navigation");
        QVERIFY(nav);
        ui.session.restore();
        QTRY_COMPARE(nav->property("page").toString(), QString("home"));
        QVERIFY(nav->property("canHome").toBool());
        QVERIFY(!nav->property("canBrowse").toBool());
        QTRY_COMPARE(source.shelfListings.size(), 1);
        emit source.shelves(source.shelfListings.last(), {shelf("mix", "Mix", Shelf::Layout::Row)});
        QTRY_COMPARE(ui.home.count(), 1);
        QTRY_COMPARE(source.shelfRequests.size(), 1);
        auto album = item("album-1", "album", "Album");
        album.browsable = true;
        emit source.shelfItems(source.shelfRequests.last().first, {album});
        QTRY_VERIFY(card(window->contentItem(), "album-1"));
        // Without a catalog the album has no detail page to open.
        QVariant browsable;
        QVERIFY(QMetaObject::invokeMethod(nav, "browsable", Q_RETURN_ARG(QVariant, browsable),
                                          Q_ARG(QVariant, album.view())));
        QVERIFY(!browsable.toBool());
        QCOMPARE(source.requests.size(), 0);
    }
};

QTEST_MAIN(HomeTest)
#include "home.moc"
