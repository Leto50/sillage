#include "contrast.h"
#include "fake_provider.h"
#include "settled.h"
#include <QQmlIncubationController>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QRegularExpression>
#include <QSettings>
#include <QTemporaryDir>
#include <QTest>
#include <functional>
#include <memory>

// The pages of the library, with a scripted source.
class PagesTest : public QObject {
    Q_OBJECT

    std::unique_ptr<FakeProvider> source;
    std::unique_ptr<Interface> ui;
    std::unique_ptr<QQmlApplicationEngine> engine;
    QQuickWindow *window = nullptr;
    QObject *nav = nullptr;

    void open(const QSize &size = {1440, 900}, bool demo = false) {
        source = std::make_unique<FakeProvider>();
        source->defer = source->hasPanels = source->hasSearch = source->hasPlaylists = true;
        ui = std::make_unique<Interface>(*source);
        ui->system.setPreference("motion", "off");
        engine = std::make_unique<QQmlApplicationEngine>();
        ui->load(*engine, demo);
        QVERIFY(!engine->rootObjects().isEmpty());
        window = qobject_cast<QQuickWindow *>(engine->rootObjects().first());
        QVERIFY(window);
        window->resize(size);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        nav = window->findChild<QObject *>("navigation");
        QVERIFY(nav);
        if (!demo)
            ui->session.restore();
    }
    // Delegates belong to the visual tree, not to the object tree.
    QList<QQuickItem *> shown(const QString &name, QQuickItem *from = nullptr) {
        QList<QQuickItem *> items;
        for (auto *item : (from ? from : window->contentItem())->childItems()) {
            if (item->objectName() == name && item->isVisible() && item->height() > 0)
                items << item;
            items << shown(name, item);
        }
        return items;
    }
    QQuickItem *item(const QString &name, QQuickItem *from = nullptr) {
        return shown(name, from).value(0);
    }
    QQuickItem *page() {
        return window->findChild<QObject *>("pageContent")->property("item").value<QQuickItem *>();
    }
    // Qt prepares the next rows of a list in the background, and reports those that never get used.
    void settle() { QTRY_COMPARE(engine->incubationController()->incubatingObjectCount(), 0); }
    void visit(const QString &name, const QVariantMap &detail = {}) {
        settle();
        QVERIFY(QMetaObject::invokeMethod(nav, "visit", Q_ARG(QVariant, name),
                                          Q_ARG(QVariant, detail), Q_ARG(QVariant, "")));
    }
    void back() {
        settle();
        QVERIFY(QMetaObject::invokeMethod(nav, "back", Q_ARG(QVariant, false)));
    }
    // A button without text, by its icon.
    QQuickItem *button(const QString &glyph, QQuickItem *from) {
        for (auto *child : from->childItems()) {
            if (child->isVisible() && child->property("glyph").toString() == glyph &&
                child->property("hint").isValid())
                return child;
            if (auto *found = button(glyph, child))
                return found;
        }
        return nullptr;
    }
    void click(QQuickItem *target) {
        QVERIFY(target);
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                          settled(target).center().toPoint());
    }
    static QStringList titles(const Catalog &rows) {
        QStringList found;
        for (int row = 0; row < rows.count(); ++row)
            found << rows.at(row)["title"].toString();
        return found;
    }

    static Media artist(const QString &key) { return {key, "Name of " + key, "", "", "artist"}; }
    static Media release(const QString &title, const QString &type, int year,
                         const QString &date = {}) {
        Media album{"album-" + title, title, "Artist", "", "album"};
        album.albumType = type;
        album.year = year;
        album.releaseDate = date;
        return album;
    }
    static QList<Media> songs(int count) {
        QList<Media> rows;
        for (int i = 0; i < count; ++i)
            rows.append({"song-" + QString::number(i), "Song " + QString::number(i), "Artist", "",
                         "track", 60});
        return rows;
    }
    // What the source answers for an artist with everything.
    static QList<Media> discography() {
        return songs(20) + QList<Media>{release("Old", "album", 2001),
                                        release("Undated", "album", 0),
                                        release("New", "album", 2024, "2024-05-01"),
                                        release("Live", "live", 2010),
                                        release("Short", "ep", 2024, "2024-11-02"),
                                        release("Hit", "single", 1999),
                                        release("Rare", "compilation", 2005),
                                        release("Best", "compilation", 2015)};
    }
    void openArtist(const QString &key, const QList<Media> &rows) {
        visit("detail", artist(key).view());
        QTRY_VERIFY(source->history.contains(Section::Detail));
        source->answer(Section::Detail, rows);
        QTRY_COMPARE(page()->objectName(), QString("artistPage"));
        QTRY_VERIFY(!nav->property("loading").toBool());
    }

  private slots:
    void initTestCase() {
        QCoreApplication::setOrganizationName("SillageTests");
        QCoreApplication::setApplicationName("pages_test");
        QQuickStyle::setStyle("Basic");
        qmlRegisterUncreatableType<Provider>("Sillage", 1, 0, "Source", "Enumerations");
    }
    void init() { QSettings().clear(); }
    void cleanup() {
        engine.reset();
        ui.reset();
        source.reset();
        window = nullptr;
        QSettings().clear();
    }

    // The rows of a library page start and end at its margins, in every window and density.
    void libraryWalls() {
        open();
        source->sizes = {{Section::Albums, 240}};
        QList<Media> albums, artists, playlists;
        for (int i = 0; i < 60; ++i) {
            const auto id = QString::number(i);
            albums << release(id, "album", 1960 + i);
            artists << artist(id);
            playlists << Media{"playlist-" + id, "Playlist " + id, "", "", "playlist"};
        }
        const auto edge = [](QQuickItem *wall, const char *name) {
            return wall->property("colors").value<QObject *>()->property(name).toReal();
        };
        // The cells of the first row.
        const auto row = [](QQuickItem *wall) {
            QList<QQuickItem *> cells;
            for (int i = 0; i < 60; ++i) {
                QQuickItem *cell = nullptr;
                QMetaObject::invokeMethod(wall, "itemAtIndex", Q_RETURN_ARG(QQuickItem *, cell),
                                          Q_ARG(int, i));
                if (!cell || (!cells.isEmpty() && cell->y() != cells.first()->y()))
                    break;
                cells << cell;
            }
            return cells;
        };
        struct Wall {
            QString page;
            Section section;
            QList<Media> rows;
            QString tally;
            // In a full window, a half window and the smallest one.
            QList<int> columns;
        };
        const QList<Wall> walls{
            {"albums", Section::Albums, albums, "240 albums", {6, 3, 4}},
            {"artists", Section::Artists, artists, "60 artists", {6, 3, 4}},
            {"playlists", Section::Playlists, playlists, "60 playlists", {4, 2, 2}}};
        const QList<QSize> sizes{{1892, 1004}, {939, 1004}, {900, 580}};
        ui->system.setSidebarWidth(227);
        for (const auto density : {"comfortable", "compact"}) {
            ui->system.setPreference("density", density);
            for (const auto &wall : walls) {
                visit(wall.page);
                source->answer(wall.section, wall.rows);
                QTRY_COMPARE(page()->objectName(), QString("libraryGrid"));
                auto *view = page();
                QTRY_COMPARE(view->property("held").toInt(), 60);
                for (int i = 0; i < sizes.size(); ++i) {
                    window->resize(sizes.at(i));
                    QTRY_COMPARE(window->size(), sizes.at(i));
                    QTRY_COMPARE(row(view).size(), wall.columns.at(i));
                    // How far the first cell and the cover of the last one are from the margins.
                    const auto gaps = [&] {
                        const auto cells = row(view);
                        const qreal margin = edge(view, "margin");
                        const auto left = cells.first()->mapToItem(view, {0, 0}).x();
                        const auto right = cells.last()->mapToItem(view, {0, 0}).x() +
                                           cells.last()->width() - edge(view, "cardSpacing");
                        return std::pair(left - margin, view->width() - margin - right);
                    };
                    QTRY_VERIFY(qAbs(gaps().first) < 0.6 && qAbs(gaps().second) < 0.6);
                }
                QVERIFY(std::ranges::any_of(shown({}, view), [&](QQuickItem *label) {
                    return label->property("text").toString() == wall.tally;
                }));
                settle();
            }
        }
    }

    // The light of a cover follows it, and goes out when the view keeps the cell for another cover.
    void coverLights_data() {
        QTest::addColumn<bool>("reuse");
        QTest::newRow("cells set aside") << true;
        QTest::newRow("cells deleted") << false;
    }
    void coverLights() {
        QFETCH(bool, reuse);
        open();
        if (reuse && !ui->system.gridPools())
            QSKIP("This version of Qt does not tell the cells of a grid that they are set aside.");
        visit("albums");
        QList<Media> albums;
        for (int i = 0; i < 90; ++i)
            albums << release(QString::number(i), "album", 2000);
        source->answer(Section::Albums, albums);
        QTRY_COMPARE(page()->objectName(), QString("libraryGrid"));
        auto *view = page();
        view->setProperty("reuseItems", reuse);
        QTRY_VERIFY(shown("coverLight", view).size() >= 10);
        // Qt keeps more or fewer cells aside from one version to another. The page needs one light
        // behind each cover that it shows, and few others.
        const auto spots = [view](const QList<QQuickItem *> &items) {
            QStringList found;
            for (auto *item : items) {
                const auto area = item->mapRectToItem(view, item->boundingRect());
                if (area.top() > -view->height() / 2 && area.top() < view->height())
                    found
                        << QString("%1 %2").arg(qRound(area.center().x())).arg(qRound(area.top()));
            }
            found.sort();
            return found;
        };
        for (const qreal place : {2600., 900., 3400., 0.}) {
            view->setProperty("contentY", view->property("originY").toReal() + place);
            settled(view);
            QList<QQuickItem *> covers;
            for (auto *cell : view->property("contentItem").value<QQuickItem *>()->childItems())
                if (auto *cover = cell->property("cover").value<QQuickItem *>();
                    cover && !cell->property("pooled").toBool())
                    covers << cover;
            const auto lights = shown("coverLight", view);
            QVERIFY(spots(covers).size() >= 15);
            QCOMPARE(spots(lights), spots(covers));
            QVERIFY(lights.size() < 60);
        }
        // Initials give no light.
        settle();
        visit("artists");
        source->answer(Section::Artists, {artist("one")});
        QTRY_COMPARE(page()->property("held").toInt(), 1);
        QTRY_COMPARE(shown("coverLight", page()).size(), 0);
    }

    void playlistBands() {
        open();
        source->selectable = true;
        emit source->outputs({{"speaker", "Speaker", 50, true}});
        emit source->session.outputRequested("speaker");
        visit("playlists");
        source->answer(Section::Playlists,
                       {{"mine", "Mine", "Someone", "qrc:/assets/art/2.jpg", "playlist"},
                        {"plain", "Plain", "", "", "playlist"}});
        QTRY_COMPARE(shown("playlistCard").size(), 2);
        auto *mine = shown("playlistCard").at(0), *plain = shown("playlistCard").at(1);
        QCOMPARE(item("playlistName", mine)->property("text").toString(), "Mine");
        QCOMPARE(item("playlistOwner", mine)->property("text").toString(), "Someone");
        QCOMPARE(item("playlistOwner", plain)->property("text").toString(), "Playlist");
        // The buttons appear for the pointer and for the keyboard.
        QVERIFY(!button("play", mine));
        QTest::mouseMove(window, mine->mapToScene({40, 20}).toPoint());
        QTRY_VERIFY(button("play", mine));
        click(button("play", mine));
        QCOMPARE(source->played, QString("mine"));
        QCOMPARE(nav->property("page").toString(), "playlists");
        plain->forceActiveFocus(Qt::TabFocusReason);
        QTRY_VERIFY(button("play", plain) && item("mediaOverflow", plain));
        click(item("mediaOverflow", plain));
        auto *menu = window->findChild<QObject *>("mediaMenu");
        QVERIFY(menu);
        QTRY_VERIFY(menu->property("opened").toBool());
        QMetaObject::invokeMethod(menu, "close");
        QTRY_VERIFY(!menu->property("visible").toBool());
        plain->forceActiveFocus(Qt::TabFocusReason);
        QTest::keyClick(window, Qt::Key_Return);
        QTRY_COMPARE(nav->property("page").toString(), "detail");
        QCOMPARE(nav->property("detail").toMap()["key"].toString(), "plain");
    }

    // The name and the owner of a playlist stay readable on any artwork.
    void bandContrast() {
        if (qgetenv("QT_QUICK_BACKEND") == "software")
            QSKIP("The tint requires a shader backend. Run this slot under Xvfb with OpenGL.");
        QTemporaryDir folder;
        const auto covers = contrast::difficultCovers(folder.path());
        QCOMPARE(covers.size(), 6);
        open();
        QList<Media> rows;
        for (const auto &cover : covers)
            rows.append({cover, "A long name on two lines", "Someone with a long name too", cover,
                         "playlist"});
        visit("playlists");
        source->answer(Section::Playlists, rows);
        int measured = 0;
        for (const auto &size : {QSize(1892, 1004), QSize(1440, 900), QSize(900, 580)}) {
            window->resize(size);
            QTRY_COMPARE(window->size(), size);
            for (const auto mode : {"dark", "light"}) {
                ui->system.setPreference("mode", mode);
                QTRY_COMPARE(shown("stationSurface").size(), 6);
                QHash<QQuickItem *, qreal> inks;
                for (auto *text : shown("playlistName") + shown("playlistOwner")) {
                    inks.insert(text, text->opacity());
                    text->setOpacity(0);
                }
                QCOMPARE(inks.size(), 12);
                QTest::qWait(80);
                const auto image = window->grabWindow();
                for (auto it = inks.cbegin(); it != inks.cend(); ++it) {
                    const QRectF box(0, 0, it.key()->property("contentWidth").toReal(),
                                     it.key()->property("contentHeight").toReal());
                    const auto area = it.key()->mapRectToScene(box);
                    it.key()->setOpacity(it.value());
                    // Behind the player, a band shows through the glass.
                    if (area.bottom() > size.height() - 130)
                        continue;
                    const double found = contrast::lowest(image, area, it.value());
                    const bool large = it.key()->objectName() == "playlistName" &&
                                       it.key()->property("font").value<QFont>().pixelSize() >= 19;
                    QVERIFY2(found >= (large ? 3.0 : 4.5),
                             qPrintable(QString("%1 %2 at %3: %4:1")
                                            .arg(it.key()->objectName(), mode)
                                            .arg(size.width())
                                            .arg(found, 0, 'f', 2)));
                    ++measured;
                }
            }
        }
        QVERIFY(measured >= 2 * (12 + 12 + 8));
    }

    void artistReleases() {
        open();
        openArtist("one", discography());
        // Newest first. A release without a date comes last. Shorter releases and compilations have
        // their own shelves.
        QCOMPARE(titles(ui->rail), QStringList({"New", "Live", "Old", "Undated"}));
        QCOMPARE(titles(ui->singles), QStringList({"Short", "Hit"}));
        QCOMPARE(titles(ui->compilations), QStringList({"Best", "Rare"}));
        QCOMPARE(ui->catalog.count(), 20);
        auto *latest = item("latestRelease");
        QVERIFY(latest);
        QCOMPARE(latest->property("entry").toMap()["title"].toString(), "Short");
        QTRY_VERIFY(item("albumShelf") && item("singleShelf") && item("compilationShelf"));
        QCOMPARE(item("compilationShelf")->property("title").toString(), "Compilations");
        QTRY_VERIFY(item("compilationShelf")->y() > item("singleShelf")->y());

        // Nothing has a date, so no release is the latest one. Empty shelves leave no title.
        openArtist("two", songs(2) + QList<Media>{release("Undated", "", 0)});
        QTRY_COMPARE(titles(ui->rail), QStringList({"Undated"}));
        QTRY_VERIFY(!item("latestRelease"));
        QTRY_VERIFY(!item("singleShelf") && !item("compilationShelf"));
        QTRY_VERIFY(!item("peerShelf") && !item("artistStory"));
        QTRY_COMPARE(shown("mediaRow", page()).size(), 2);

        // A source that knows nothing leaves a page with a name and a word about it.
        openArtist("three", {});
        QTRY_VERIFY(item("artistStatus"));
        QTRY_VERIFY(!item("albumShelf") && shown("mediaRow", page()).isEmpty());
    }

    // The pictures decide the shape of the page, so it waits for them, but not for long.
    void artistPictures() {
        open();
        visit("detail", artist("one").view());
        QCOMPARE(page()->property("ready").toBool(), false);
        QVERIFY(!item("featuredDetails"));
        auto described = artist("one");
        described.wideArt = "qrc:/assets/art/3.jpg";
        described.biography = "Words";
        described.formed = 2016;
        emit source->mediaResolved(described);
        QTRY_VERIFY(item("featuredDetails"));
        QVERIFY(page()->property("wide").toBool());
        // The text does not come before the songs above it.
        QVERIFY(!item("artistStory"));
        source->answer(Section::Detail, discography());
        QTRY_VERIFY(item("artistStory"));

        // A photo that cannot be read gives the round header back.
        QTest::ignoreMessage(QtWarningMsg, QRegularExpression("Cannot open: qrc:/missing.jpg"));
        described.key = "two";
        described.wideArt = "qrc:/missing.jpg";
        visit("detail", artist("two").view());
        emit source->mediaResolved(described);
        QTRY_VERIFY(!page()->property("wide").toBool());
        QTRY_VERIFY(item("featuredCover"));
        QCOMPARE(page()->property("backdrop").toString(), described.art);

        // The description does not arrive.
        visit("detail", artist("three").view());
        QCOMPARE(page()->property("ready").toBool(), false);
        QTRY_VERIFY_WITH_TIMEOUT(page()->property("ready").toBool(), 1000);
        QVERIFY(!page()->property("wide").toBool());
    }

    // The colours of a page stay until those of the next one are there.
    void pageColours() {
        open();
        auto *pane = window->findChild<QQuickItem *>("pageGlass");
        auto *patience = window->findChild<QObject *>("coverPatience");
        QVERIFY(pane && patience);
        const auto show = [&](const QString &art) {
            visit("detail",
                  {{"key", "at " + art}, {"kind", "album"}, {"title", "Album"}, {"art", art}});
        };
        const auto front = [pane] { return pane->property("front").value<QQuickItem *>(); };
        const auto coloured = [pane] { return pane->property("hasPalette").toBool(); };
        const auto shown = [&] {
            return front()->opacity() == 1 ? front()->property("art").toString() : QString();
        };
        const QString sunset = "qrc:/assets/art/0.jpg", daylight = "qrc:/assets/art/2.jpg";
        patience->setProperty("interval", 60000);
        show(sunset);
        QTRY_COMPARE(shown(), sunset);
        QVERIFY(coloured());
        QSignalSpy lost(pane, SIGNAL(hasPaletteChanged()));
        show(daylight);
        QTRY_COMPARE(shown(), daylight);
        // This page does not know its cover yet.
        show({});
        QTRY_COMPARE(front()->property("art").toString(), QString());
        QVERIFY(coloured());
        show(sunset);
        QTRY_COMPARE(shown(), sunset);
        QVERIFY(lost.isEmpty());
        // Without one in the end, it takes the colours of the theme.
        patience->setProperty("interval", 1);
        show({});
        QTRY_VERIFY(!coloured());

        // A list has no cover to wait for.
        patience->setProperty("interval", 60000);
        show(sunset);
        QTRY_COMPARE(shown(), sunset);
        visit("albums");
        QTRY_VERIFY(!coloured());
    }

    // The most played songs give their name to the section, and a slow service completes the page.
    void topTracks() {
        open();
        visit("detail", artist("one").view());
        QTRY_VERIFY(source->history.contains(Section::Detail));
        emit source->mediaResolved(artist("one"));
        source->answer(Section::Detail, songs(3), true);
        QTRY_VERIFY(item("songsHead"));
        QCOMPARE(item("songsHead")->property("text").toString(), "Tracks");
        QVERIFY(nav->property("loading").toBool());
        auto rows = discography();
        for (int i = 0; i < 10; ++i)
            rows[i].popular = true;
        source->answer(Section::Detail, rows);
        QTRY_COMPARE(item("songsHead")->property("text").toString(), "Top tracks");
        QVERIFY(!nav->property("loading").toBool());
        QCOMPARE(ui->catalog.count(), 20);
        QCOMPARE(ui->rail.count(), 4);
    }

    // A list may name the playing song by another key than the queue does.
    void playingRow() {
        open();
        visit("tracks");
        QTRY_VERIFY(source->history.contains(Section::Tracks));
        source->answer(Section::Tracks, songs(3));
        QTRY_COMPARE(shown("mediaRow", page()).size(), 3);
        const auto marked = [&] {
            QStringList keys;
            for (auto *row : shown("mediaRow", page()))
                if (row->property("current").toBool())
                    keys << row->property("entry").toMap()["key"].toString();
            return keys;
        };
        Timeline now;
        now.state = Transport::Playing;
        now.current = {"song-2", "Song 2", "Artist", "", "track", 60};
        emit source->timeline(now);
        QTRY_COMPARE(marked(), QStringList{"song-2"});
        now.current = {"library-1", "Song 1", "Artist", "", "track", 60};
        emit source->timeline(now);
        QTRY_COMPARE(marked(), QStringList());
        now.current.aliases = {"copy-1", "song-1"};
        emit source->timeline(now);
        QTRY_COMPARE(marked(), QStringList{"song-1"});
    }

    // Some outputs can only stop. The page of the playing song says so, like the player.
    void outputWithoutPause() {
        open();
        source->selectable = true;
        const auto song = songs(1).first();
        QVERIFY(QMetaObject::invokeMethod(nav, "showTrack", Q_ARG(QVariant, song.view())));
        QTRY_VERIFY(item("playEntity"));
        QCOMPARE(item("playEntity")->property("glyph").toString(), "play");
        emit source->outputs({{"speaker", "Speaker", 50, true}});
        emit source->session.outputRequested("speaker");
        Timeline now;
        now.state = Transport::Playing;
        now.current = song;
        emit source->timeline(now);
        QTRY_COMPARE(item("playEntity")->property("glyph").toString(), "pause");
        QCOMPARE(item("playEntity")->property("text").toString(), "Pause");
        emit source->outputs({{"speaker", "Speaker", 50, false}});
        QTRY_COMPARE(item("playEntity")->property("glyph").toString(), "stop");
        QCOMPARE(item("playEntity")->property("text").toString(), "Stop");
        QVERIFY(button("stop", item("playerDock")));
        QVERIFY(!button("pause", item("playerDock")));
    }

    // Artists stay whole in their order. The one where the room ends is cut, the next ones are out.
    void artistsWithoutRoom() {
        open();
        auto song = songs(1).first();
        song.artists = {{"one", "Maison Nord", "artist"},
                        {"two", "Pacific Club", "artist"},
                        {"three", "Harbour Lights", "artist"}};
        visit("tracks");
        QTRY_VERIFY(source->history.contains(Section::Tracks));
        source->answer(Section::Tracks, {song});
        QTRY_COMPARE(shown("mediaCredit", page()).size(), 3);
        const auto cut = [](QQuickItem *link) {
            return link->property("contentItem")
                .value<QQuickItem *>()
                ->property("truncated")
                .toBool();
        };
        int full = 0, shortened = 0;
        for (int width = 600; width <= 1700; width += 50) {
            window->resize(width, 700);
            settled(item("mediaRow", page()));
            const auto links = shown("mediaCredit", page());
            QCOMPARE(links.size(), 3);
            const auto *line = links.first()->parentItem()->parentItem();
            const auto place = QByteArray::number(width);
            QVERIFY2(links.first()->width() > 0, place);
            for (int at = 0; at < 3; ++at) {
                const auto *slot = links[at]->parentItem();
                // The layout works in whole pixels.
                QVERIFY2(slot->x() + slot->width() <= line->width() + 1, place);
                QCOMPARE(links[at]->isEnabled(), slot->width() > 0);
                if (at > 0 && slot->width() > 0)
                    QVERIFY2(!cut(links[at - 1]), place);
            }
            ++(cut(links.last()) || links.last()->width() <= 0 ? shortened : full);
        }
        QVERIFY(full > 0 && shortened > 0);
    }

    // An open panel leaves little of a small window. Titles stay readable there: the artist goes
    // under them. The buttons stay inside the page, and no separator starts or ends a line of
    // facts.
    void besideAPanel_data() {
        QTest::addColumn<QSize>("size");
        QTest::newRow("half a screen") << QSize(940, 900);
        QTest::newRow("smallest") << QSize(900, 580);
    }
    void besideAPanel() {
        QFETCH(QSize, size);
        open(size);
        auto rows = songs(3);
        for (auto &song : rows) {
            song.artists = {{"one", "Maison Nord", "artist"}};
            song.album = {"album", "Estuary of the northern sea", "album"};
            song.year = 2024;
        }
        Media list{"list", "End of the day", "Music Assistant", "", "playlist"};
        visit("detail", list.view());
        QTRY_VERIFY(source->history.contains(Section::Detail));
        source->answer(Section::Detail, rows);
        QTRY_COMPARE(shown("mediaRow", page()).size(), 3);
        const auto below = [&] {
            auto *row = item("mediaRow", page());
            const auto title = settled(item("trackTitle", row));
            return settled(item("mediaCredit", row)).top() >= title.bottom() - 4;
        };
        QVERIFY(!below());
        QVERIFY(QMetaObject::invokeMethod(nav, "showQueue"));
        QTRY_VERIFY(item("playEntity", page()));
        QTRY_VERIFY(below());
        const auto *places = item("mediaRow", page())->property("columns").value<QObject *>();
        QVERIFY(places->property("titleWidth").toReal() > 130);
        const auto fits = [&] {
            auto *buttons = item("playEntity", page())->parentItem();
            return buttons->childrenRect().right() <= buttons->parentItem()->width() + 1;
        };
        QVERIFY(fits());

        const auto dots = shown("factDot", page());
        QCOMPARE(dots.size(), 2);
        for (const auto *dot : dots) {
            const auto *piece = dot->parentItem();
            const auto pieces = piece->parentItem()->childItems();
            const bool followed = std::ranges::any_of(pieces, [&](const QQuickItem *other) {
                return other->width() > 0 && other->y() == piece->y() && other->x() > piece->x();
            });
            QCOMPARE(dot->opacity(), followed ? 1. : 0.);
        }

        // No page hides anything under the panel.
        const auto *panel = window->findChild<QQuickItem *>("rightPanel");
        const auto clear = [&](QQuickItem *part) {
            return part && part->mapToScene({part->width(), 0}).x() <= panel->mapToScene({}).x();
        };
        for (const auto *name : {"home", "albums", "artists", "tracks", "playlists"}) {
            visit(name);
            QTRY_VERIFY2(clear(page()), name);
        }
        const auto *title = page()->findChild<QQuickItem *>("pageName");
        QVERIFY(title && !title->property("truncated").toBool());
        visit("settings");
        QTRY_VERIFY(clear(item("settingsTabs")));
        emit source->timeline(Timeline{.state = Transport::Playing, .current = rows.first()});
        QVERIFY(QMetaObject::invokeMethod(nav, "showTrack", Q_ARG(QVariant, rows.first().view())));
        for (const auto *name : {"songArtists", "songAlbum", "songYear", "songLength"})
            QTRY_VERIFY2(clear(item(name)), name);
        QTRY_VERIFY(fits());
        // The name of the album is whole there, on two lines if it needs them.
        auto *name =
            item("mediaCredit", item("songAlbum"))->property("contentItem").value<QQuickItem *>();
        QTRY_VERIFY(!name->property("truncated").toBool());
        QVERIFY(QMetaObject::invokeMethod(nav, "submitSearch", Q_ARG(QVariant, "song")));
        QTRY_VERIFY(item("category-playlist"));
        QTRY_VERIFY(clear(item("category-playlist")));
    }

    // A link knows little about its album. The page starts with the picture of the song that led to
    // it, and the source completes the rest.
    void albumFromALink() {
        open();
        auto song = songs(1).first();
        song.art = "qrc:/assets/art/2.jpg";
        song.album = {"linked", "Estuary", "album"};
        visit("tracks");
        QTRY_VERIFY(source->history.contains(Section::Tracks));
        source->answer(Section::Tracks, {song});
        QQuickItem *link = nullptr;
        QTRY_VERIFY([&] {
            for (auto *credit : shown("mediaCredit", page()))
                if (credit->property("label") == "Estuary")
                    link = credit;
            return link;
        }());
        click(link);
        QTRY_COMPARE(nav->property("detail").toMap()["key"].toString(), "linked");
        QTRY_VERIFY(item("featuredCover"));
        const auto cover = [&] {
            for (auto *child : item("featuredCover")->childItems())
                if (child->property("art").isValid())
                    return child->property("art").toString();
            return QString();
        };
        QCOMPARE(cover(), song.art);
        auto record = release("Estuary", "album", 2019);
        record.key = "linked";
        record.art = "qrc:/assets/art/5.jpg";
        record.artists = {{"alma", "Alma", "artist"}};
        emit source->mediaResolved(record);
        QTRY_COMPARE(cover(), record.art);
        const auto facts = [&] {
            QStringList words;
            const std::function<void(QQuickItem *)> read = [&](QQuickItem *from) {
                for (auto *child : from->childItems()) {
                    const auto text = child->property("text").toString();
                    if (child->isVisible() && !text.isEmpty() && !words.contains(text))
                        words << text;
                    read(child);
                }
            };
            read(item("featuredDetails"));
            return words;
        };
        QTRY_VERIFY(facts().contains("Alma") && facts().contains("2019"));
        // What is known shows at once. The whole album takes its place later.
        source->answer(Section::Detail, songs(1), true);
        QTRY_COMPARE(page()->property("count").toInt(), 1);
        source->answer(Section::Detail, songs(12));
        QTRY_COMPARE(page()->property("count").toInt(), 12);
        QVERIFY(!nav->property("loading").toBool());
        // A record without a picture leaves the one of the song.
        record.art.clear();
        emit source->mediaResolved(record);
        QTRY_COMPARE(cover(), song.art);
    }

    void artistParts() {
        open();
        openArtist("one", discography());
        auto *view = page();
        QTRY_COMPARE(shown("mediaRow", view).size(), 8);
        const auto requests = source->requests.size();
        view->setProperty("contentY", 150);
        click(item("seeAll", view));
        QTRY_COMPARE(page()->objectName(), QString("trackPage"));
        QCOMPARE(page()->property("count").toInt(), 20);
        QCOMPARE(nav->property("part").toString(), "tracks");
        // The same answer serves both pages, and going back returns to the same place.
        QCOMPARE(source->requests.size(), requests);
        back();
        QTRY_COMPARE(page()->objectName(), QString("artistPage"));
        QTRY_COMPARE(page()->property("contentY").toInt(), 150);
        QCOMPARE(ui->catalog.count(), 20);

        auto part = nav->property("detail").toMap();
        part["part"] = "singles";
        visit("detail", part);
        QTRY_COMPARE(page()->objectName(), QString("libraryGrid"));
        QTRY_COMPARE(page()->property("count").toInt(), 2);
        part["part"] = "compilations";
        visit("detail", part);
        QTRY_COMPARE(titles(ui->compilations), QStringList({"Best", "Rare"}));
        QTRY_COMPARE(page()->property("model").value<QObject *>(), &ui->compilations);
        back();
        QTRY_COMPARE(nav->property("part").toString(), "singles");
        // Another artist starts from nothing.
        openArtist("two", songs(3));
        QCOMPARE(ui->singles.count() + ui->compilations.count(), 0);
        QCOMPARE(ui->catalog.count(), 3);
        back();
        QTRY_COMPARE(nav->property("part").toString(), "singles");
        source->answer(Section::Detail, discography());
        QTRY_COMPARE(page()->property("count").toInt(), 2);
    }

    void similarArtists() {
        open();
        openArtist("one", discography());
        QCOMPARE(source->similarTo, QStringList({"one"}));
        const int ticket = source->similarTicket;
        emit source->similarFound(ticket, {artist("one"), artist("near"), artist("far")});
        // The artist is not close to themself.
        QTRY_COMPARE(titles(ui->peers), QStringList({"Name of near", "Name of far"}));
        QTRY_VERIFY(item("peerShelf"));
        // A change of the library does not ask again.
        emit source->libraryChanged();
        QTRY_VERIFY(source->history.contains(Section::Detail));
        source->answer(Section::Detail, discography());
        QTRY_VERIFY(!nav->property("loading").toBool());
        QCOMPARE(source->similarTo, QStringList({"one"}));
        QCOMPARE(ui->peers.count(), 2);
        // A late answer does not reach another artist.
        openArtist("two", songs(3));
        emit source->similarFound(ticket, {artist("near")});
        QCOMPARE(ui->peers.count(), 0);
        QCOMPARE(source->similarTo, QStringList({"one", "two"}));
    }

    // What the keyboard reaches comes into view, between the toolbar and the player.
    void artistKeyboard() {
        open({900, 580});
        openArtist("one", discography());
        auto *view = page();
        auto *card = item("latestRelease");
        QVERIFY(card);
        card->forceActiveFocus(Qt::TabFocusReason);
        for (int step = 0; step < 60; ++step) {
            QTest::keyClick(window, Qt::Key_Tab);
            auto *focus = window->activeFocusItem();
            QVERIFY(focus);
            if (!view->isAncestorOf(focus))
                continue;
            const auto top = focus->mapToItem(view, {0, 0}).y();
            QVERIFY2(top >= 0 && top + qMin(focus->height(), 200.) <= view->height(),
                     qPrintable(QString("%1 at %2").arg(focus->objectName()).arg(top)));
        }
    }
};

QTEST_MAIN(PagesTest)
#include "pages.moc"
