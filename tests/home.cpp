#include "fake_provider.h"
#include <QAbstractItemModelTester>
#include <QJsonDocument>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QScopeGuard>
#include <QSettings>
#include <QSignalSpy>
#include <QTest>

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
        return QString(item->metaObject()->className()).startsWith("AlbumCard") &&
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
        QSettings prefs;
        const auto old = prefs.value("appearance/preferences");
        const auto restore = qScopeGuard([&] {
            if (old.isValid())
                prefs.setValue("appearance/preferences", old);
            else
                prefs.remove("appearance/preferences");
        });
        QVariantMap appearance{{"playerStyle", style}, {"density", density}, {"motion", "off"}};
        prefs.setValue("appearance/preferences", QJsonDocument::fromVariant(appearance).toJson());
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
        auto captions = findItems(
            stations, [](QQuickItem *item) { return item->objectName() == "shelfCaption"; });
        QCOMPARE(captions.size(), 1);
        QCOMPARE(captions.first()->property("text").toString(), "Live  ·  Service");
        auto *rail = stations->property("rail").value<QQuickItem *>();
        QVERIFY(rail);
        const auto next = findItems(
            stations, [](QQuickItem *item) { return item->objectName() == "shelfNext"; });
        QCOMPARE(next.size(), 1);
        click(window, next.first());
        QTRY_COMPARE(rail->property("currentIndex").toInt(), 1);
        QTRY_COMPARE(rail->property("contentX").toReal() - rail->property("originX").toReal(),
                     rail->width());
        QTRY_COMPARE(page->property("spotlight").toMap()["key"].toString(), "radio-1");
        rail->setProperty("currentIndex", 0);
        QTRY_VERIFY(rail->property("atXBeginning").toBool());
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
        const qreal position = page->property("contentY").toReal();
        QVERIFY(position > page->property("originY").toReal());
        QQuickItem *albumCard = nullptr;
        QTRY_VERIFY((albumCard = card(page, "album-1")));
        click(window, albumCard);
        QCOMPARE(nav->property("page").toString(), "detail");
        QCOMPARE(nav->property("detail").toMap()["key"].toString(), "album-1");
        QVERIFY(QMetaObject::invokeMethod(nav, "back", Q_ARG(QVariant, false)));
        QTRY_VERIFY((page = window->findChild<QQuickItem *>("homePage")));
        // Shelves stay in the composer between visits, so the position returns before the
        // new listing arrives.
        QTRY_COMPARE(page->property("contentY").toReal(), position);
        QCOMPARE(source.shelfListings.size(), 2);
        QVERIFY(card(page, "album-1"));
        QCOMPARE(source.played, "station-1");

        // Library shelves link to their full listing.
        QQuickItem *albums = nullptr;
        QVERIFY(
            QMetaObject::invokeMethod(page, "positionViewAtIndex", Q_ARG(int, 4), Q_ARG(int, 0)));
        QTRY_VERIFY((albums = shelfItem(page, "library/albums")));
        auto more =
            findItems(albums, [](QQuickItem *item) { return item->objectName() == "shelfMore"; });
        QCOMPARE(more.size(), 1);
        click(window, more.first());
        QCOMPARE(nav->property("page").toString(), "albums");
    }

    // Library changes refresh the page in place without moving the reader.
    void backgroundRefresh() {
        QSettings prefs;
        const auto old = prefs.value("appearance/preferences");
        const auto restore = qScopeGuard([&] {
            if (old.isValid())
                prefs.setValue("appearance/preferences", old);
            else
                prefs.remove("appearance/preferences");
        });
        prefs.setValue("appearance/preferences",
                       QJsonDocument::fromVariant(QVariantMap{{"motion", "off"}}).toJson());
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
