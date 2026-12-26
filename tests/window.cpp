#include "shell.h"
#include <QPointer>
#include <QQmlComponent>
#include <algorithm>

// The window around the pages: the place of the player, what each page says, and the large picture.
class WindowTest : public QObject, private Shell {
    Q_OBJECT

    // Opens the page of a song from this album.
    bool song(const QString &record) {
        Media song{"song on " + record, "Song", "Someone", "", "track", 192};
        song.artists = {{"artist", "Someone Else", "artist"}};
        song.album = {"album", record, "album"};
        song.year = 2024;
        return QMetaObject::invokeMethod(nav, "showTrack", Q_ARG(QVariant, song.view())) &&
               QTest::qWaitFor([&] {
                   auto *link =
                       item("songAlbum") ? item("mediaCredit", item("songAlbum")) : nullptr;
                   return link && link->property("text").toString() == record;
               });
    }

  private slots:
    void initTestCase() { prepare("window_test"); }
    void init() { QSettings().clear(); }
    void cleanup() { close(); }

    // The player has the width that both columns leave it, whether they are open or not, and stays
    // in the middle of the page.
    void playerWidth_data() {
        QTest::addColumn<QSize>("size");
        QTest::addColumn<QString>("place");
        for (const auto *place : {"left", "right"})
            for (const auto &[name, size] : {std::pair{"whole screen", QSize(1892, 1004)},
                                             {"both columns beside the page", QSize(1121, 720)},
                                             {"half a screen", QSize(939, 1004)},
                                             {"smallest", QSize(900, 580)}})
                QTest::addRow("%s, navigation on the %s", name, place) << size << QString(place);
    }
    void playerWidth() {
        QFETCH(QSize, size);
        QFETCH(QString, place);
        open(size);
        ui->system.setPreference("sidebarPosition", place);
        auto *dock = item("playerDock"), *stage = item("stage"), *side = item("sidebar");
        auto *panel = window->findChild<QQuickItem *>("rightPanel");
        QVERIFY(dock && stage && side && panel);
        const auto open = [&](bool left, bool right) {
            if ((side->width() > 0) != left)
                click(item("toggleSidebar"));
            nav->setProperty("panel", right);
            return QTest::qWaitFor(
                [&] { return (side->width() > 0) == left && (panel->width() > 0) == right; });
        };
        for (const auto &[density, margin] : {std::pair{"standard", 36}, {"compact", 24}}) {
            ui->system.setPreference("density", density);
            QVERIFY(open(true, true));
            const auto width = settled(dock).width();
            // It is as wide as the covers of the page.
            QCOMPARE(settled(stage).width() - width, 2 * margin);
            const auto centred = [&] {
                const auto page = area(stage), player = settled(dock);
                return page.contains(player) && qAbs(page.center().x() - player.center().x()) <= 1;
            };
            QVERIFY(centred());
            for (const auto &[left, right] :
                 {std::pair(true, false), {false, false}, {false, true}}) {
                QVERIFY(open(left, right));
                QVERIFY(centred());
                QCOMPARE(dock->width(), width);
            }
            // Only the width of a column changes it, even that of a closed one.
            const int usual = side->property("minimumWidth").toInt();
            ui->system.setSidebarWidth(usual + 30);
            QTRY_COMPARE(dock->width(), width - 30);
            QVERIFY(open(true, false));
            QCOMPARE(dock->width(), width - 30);
            QVERIFY(centred());
            ui->system.setSidebarWidth(0);
            QTRY_COMPARE(dock->width(), width);
        }
    }

    // A message is in the middle of the page and covers none of the buttons at its top. It leaves
    // by itself, and neither the pointer nor the keyboard sees it.
    void message_data() {
        QTest::addColumn<QSize>("size");
        QTest::addColumn<QString>("place");
        QTest::addColumn<QString>("player");
        QTest::newRow("whole screen") << QSize(1892, 1004) << "left" << "bottom";
        QTest::newRow("both columns beside the page") << QSize(1121, 720) << "right" << "top";
        QTest::newRow("half a screen") << QSize(939, 1004) << "left" << "top";
        QTest::newRow("smallest") << QSize(900, 580) << "right" << "bottom";
    }
    void message() {
        QFETCH(QSize, size);
        QFETCH(QString, place);
        QFETCH(QString, player);
        open(size);
        ui->system.setPreference("sidebarPosition", place);
        ui->system.setPreference("playerPosition", player);
        auto *notice = window->findChild<QQuickItem *>("notice");
        auto *words = window->findChild<QQuickItem *>("noticeText");
        auto *patience = window->findChild<QObject *>("noticePatience");
        QVERIFY(notice && words && patience);
        QVERIFY(!notice->isVisible());
        const QString brief = "Link copied",
                      full = "The selection ended before all tracks were loaded. Nothing was "
                             "changed.",
                      lines = "A\nserver\nanswers\nthis";
        const auto tell = [&](const QString &text) {
            QMetaObject::invokeMethod(nav, "alert", Q_ARG(QString, text));
        };
        QQuickItem *frost = nullptr;
        for (auto *part : notice->childItems().value(0)->childItems())
            frost = part->property("reach").isValid() ? part : frost;
        QVERIFY(frost);
        // Every message, wherever the buttons are.
        const auto look = [&](const QRectF &page, const QString &where) {
            for (const auto &text : {brief, full, lines}) {
                tell(text);
                QVERIFY(notice->isVisible());
                const auto found = settled(notice);
                const auto told = QString("%1, %2: %3, %4 to %5, %6")
                                      .arg(where, text)
                                      .arg(found.left())
                                      .arg(found.top())
                                      .arg(found.right())
                                      .arg(found.bottom())
                                      .toUtf8();
                QVERIFY2(page.contains(found), told);
                QVERIFY2(qAbs(found.center().x() - page.center().x()) <= 1, told);
                QCOMPARE(words->property("text").toString(), text);
                QVERIFY2(!words->property("truncated").toBool(), told);
                QVERIFY2(found.contains(area(words)), told);
                // Its glass shows what it covers.
                QCOMPARE(frost->property("area").toRectF(), found.translated(-page.topLeft()));
                double row = 0;
                for (const auto *name :
                     {"toggleSidebar", "goBack", "goForward", "refreshPage", "openListSearch",
                      "listSearchField", "closeListSearch", "toggleQueue", "toggleLyrics",
                      "immersiveTime", "exitImmersive", "panelSurface", "playerDock"})
                    if (auto *button = item(name)) {
                        const auto taken = area(button);
                        QVERIFY2(!taken.intersects(found), told + " on " + name);
                        row = row ? row : taken.center().y();
                    }
                QVERIFY(row > 0);
                // A page that has room for it keeps it in line with the buttons.
                if (text == brief && where != "field" && page.width() > 600)
                    QVERIFY2(qAbs(found.center().y() - row) <= 1, told);
            }
        };
        auto *panel = window->findChild<QQuickItem *>("rightPanel");
        for (const QString where : {"home", "playlist", "field"}) {
            if (where == "playlist") {
                visit("detail", Media{"mix", "Mix", "Owner", "", "playlist"}.view());
                QTRY_VERIFY(source->history.contains(Section::Detail));
                source->answer(Section::Detail, {{"song", "Song", "Artist", "", "track", 60}});
                QTRY_VERIFY(item("openListSearch"));
            } else if (where == "field") {
                click(item("openListSearch"));
            }
            for (const bool queue : {true, false}) {
                nav->setProperty("panel", queue);
                QTRY_COMPARE(panel->width() > 0, queue);
                auto page = settled(item("stage"));
                if (queue)
                    page.setRight(qMin(page.right(), settled(panel).left()));
                look(page, where);
                if (QTest::currentTestFailed())
                    return;
            }
        }
        // The page behind it has the pointer and the click, and the field gives the keyboard back.
        QQmlComponent component(engine.get());
        component.setData("import QtQuick; MouseArea { anchors.fill: parent; hoverEnabled: true; "
                          "property int clicks: 0; onClicked: ++clicks }",
                          {});
        std::unique_ptr<QQuickItem> behind(qobject_cast<QQuickItem *>(component.create()));
        QVERIFY(behind);
        behind->setParentItem(item("stage"));
        QVERIFY(!free());
        const auto middle = area(notice).center();
        QTest::mouseMove(window, middle.toPoint());
        QTRY_VERIFY(behind->property("containsMouse").toBool());
        clickAt(middle);
        QCOMPARE(behind->property("clicks").toInt(), 1);
        QVERIFY(notice->isVisible() && free());
        behind.reset();
        Timeline now;
        now.state = Transport::Playing;
        now.current = {"song", "Song", "Artist", "", "track", 60};
        emit source->timeline(now);
        window->setProperty("immersive", true);
        QTRY_VERIFY(item("exitImmersive") && item("immersiveTime"));
        look({{}, window->size()}, "fullscreen");
        // One that is only just too long for the row stays under it when the controls hide.
        auto text = full;
        const double row = area(item("immersiveTime")).bottom();
        for (tell(text); settled(notice).top() < row; tell(text))
            text += " Nothing was changed.";
        const auto before = area(notice);
        window->findChild<QObject *>("immersivePlayer")->setProperty("awake", false);
        QTRY_VERIFY(!item("immersiveTime"));
        QCOMPARE(settled(notice), before);
        window->setProperty("immersive", false);
        QTRY_VERIFY(item("stage"));
        QTRY_VERIFY(qAbs(area(notice).center().x() - area(item("stage")).center().x()) <= 1);
        // The next message has its own time.
        patience->setProperty("interval", 400);
        QTest::qWait(250);
        tell(brief);
        QTest::qWait(250);
        QVERIFY(notice->isVisible());
        QTRY_VERIFY(!notice->isVisible());
    }

    // Half a screen leaves the title of the song some room, and every icon of the player stands on
    // whole pixels.
    void playerControls_data() {
        QTest::addColumn<QString>("style");
        QTest::addColumn<QString>("density");
        for (const auto *style : {"floating", "fixed"})
            for (const auto *density : {"standard", "compact"})
                QTest::addRow("%s, %s", style, density) << QString(style) << QString(density);
    }
    void playerControls() {
        QFETCH(QString, style);
        QFETCH(QString, density);
        open({939, 1004});
        ui->system.setPreference("playerStyle", style);
        ui->system.setPreference("density", density);
        album();
        auto *dock = item("playerDock");
        QTRY_VERIFY(dock && item("dockTitle"));
        QTRY_VERIFY(item("dockTitle")->parentItem()->width() >= 110);
        const int gap = density == "compact" ? 6 : 9;
        for (const auto width : {939, 940, 1892, 1893}) {
            QVERIFY(resized(window, {width, 1004}));
            for (const auto *name :
                 {"dockSong", "dockOutputs", "enterImmersive", "mediaOverflow"}) {
                auto *control = item(name, dock);
                QVERIFY2(control, name);
                const auto place = settled(control).topLeft();
                QVERIFY2(
                    place == QPointF(place.toPoint()),
                    qPrintable(QString("%1 at %2, %3").arg(name).arg(place.x()).arg(place.y())));
            }
            // The slider ends within the last pixel of its group.
            const double room =
                area(item("dockOutputs", dock)).left() - area(item("volumeSlider", dock)).right();
            QVERIFY2(room >= gap && room < gap + 1, qPrintable(QString::number(room)));
        }
    }

    // Names stay whole in a small window. A long word gets smaller before it breaks, and the
    // artists of a song take a line of their own when the album needs the room too.
    void wholeNames_data() {
        QTest::addColumn<QSize>("size");
        QTest::addColumn<bool>("queue");
        QTest::newRow("half a screen") << QSize(939, 1004) << false;
        QTest::newRow("half a screen with the queue") << QSize(939, 1004) << true;
        QTest::newRow("low window with the queue") << QSize(1200, 690) << true;
        QTest::newRow("whole screen") << QSize(1892, 1004) << false;
    }
    void wholeNames() {
        QFETCH(QSize, size);
        QFETCH(bool, queue);
        open(size);
        nav->setProperty("panel", queue);
        visit("playlists");
        QTRY_VERIFY(source->history.contains(Section::Playlists));
        source->answer(Section::Playlists,
                       {{"one", "Électronique douce", "Someone", "", "playlist"},
                        {"two", "Rock", "Someone", "", "playlist"}});
        QTRY_VERIFY(item("playlistName"));
        auto *name = item("playlistName");
        const int lines = name->property("lineCount").toInt();
        // Breaking only between words changes nothing.
        name->setProperty("wrapMode", 1);
        QTRY_VERIFY(name->property("contentWidth").toReal() <= name->width() + 1);
        QCOMPARE(name->property("lineCount").toInt(), lines);

        QVERIFY(song("The Name of a Record"));
        for (const auto *fact : {"songArtists", "songAlbum"}) {
            QTRY_VERIFY2(item(fact) && item("mediaCredit", item(fact)), fact);
            auto *words =
                item("mediaCredit", item(fact))->property("contentItem").value<QQuickItem *>();
            QTRY_VERIFY2(!words->property("truncated").toBool(), fact);
        }
        auto *artists = item("songArtists"), *year = item("songYear"), *length = item("songLength");
        QVERIFY(artists && year && length);
        const auto facts = area(artists->parentItem());
        for (auto *fact : {artists, item("songAlbum"), year, length})
            QVERIFY(settled(fact).right() <= facts.right() + 1);
        // A large window keeps them all on one line.
        if (size.width() == 1892)
            QCOMPARE(settled(artists).top(), settled(item("songAlbum")).top());
    }

    // A wider page never puts the facts of a song on more lines than a narrower one, and they keep
    // their lines while the page hides behind the fullscreen player.
    void factLines() {
        open({1200, 800});
        QString record = "Record";
        double room = 0;
        // At some of these lengths, the facts fit on one line only with less space between them.
        for (int step = 0; step < 30; ++step, record += "s") {
            QVERIFY(song(record));
            QTRY_VERIFY(item("songAlbum")->property("natural").toReal() > room);
            room = item("songAlbum")->property("natural").toReal();
            auto *facts = item("songArtists")->parentItem();
            bool narrow = true;
            for (int width = 200; width <= 900; width += 5) {
                facts->setWidth(width);
                QVERIFY2(narrow || !facts->property("narrow").toBool(),
                         qPrintable(QString("%1 at %2").arg(record).arg(width)));
                narrow = facts->property("narrow").toBool();
            }
            QVERIFY(!narrow);
            facts->setWidth(200);
            QVERIFY(facts->property("narrow").toBool());
            auto *page = item("pageContent");
            page->setVisible(false);
            QVERIFY(facts->property("narrow").toBool());
            page->setVisible(true);
        }
    }

    // A column that opens or closes gives the covers of a page another size. They stay in sight
    // meanwhile, instead of loading again.
    void coversStay_data() {
        QTest::addColumn<QString>("page");
        for (const auto *page : {"home", "albums", "artists", "playlists", "detail"})
            QTest::newRow(page) << page;
    }
    void coversStay() {
        QFETCH(QString, page);
        open({1892, 1004});
        ui->system.setPreference("density", "standard");
        ui->system.setSidebarWidth(244);
        QList<Media> rows;
        const QHash<QString, std::pair<QString, Section>> listed{
            {"albums", {"album", Section::Albums}},
            {"artists", {"artist", Section::Artists}},
            {"playlists", {"playlist", Section::Playlists}}};
        for (int i = 0; i < 12; ++i)
            rows.append({QString::number(i), "Title", "Artist",
                         QString("qrc:/assets/art/%1.jpg").arg(i % 6),
                         listed.value(page, {"album", {}}).first});
        const auto art = rows.first().view();
        QVERIFY(QMetaObject::invokeMethod(nav, "visit", Q_ARG(QVariant, page),
                                          Q_ARG(QVariant, page == "detail" ? art : QVariantMap{}),
                                          Q_ARG(QVariant, "")));
        const auto section = page == "home"     ? Section::Albums
                             : page == "detail" ? Section::Detail
                                                : listed.value(page).second;
        QTRY_VERIFY(source->history.contains(section));
        source->answer(section, page == "detail" ? QList<Media>{} : rows);

        // A row that leaves the window can take its pictures away. The one of a playlist is hidden
        // where a shader draws it.
        QList<QPointer<QQuickItem>> pictures;
        const auto find = [&](auto &&self, QQuickItem *from) -> void {
            for (auto *child : from->isVisible() ? from->childItems() : QList<QQuickItem *>()) {
                const auto url = child->property("source").toUrl().toString();
                if (url.startsWith("qrc:/assets/art/") && child->property("asynchronous").isValid())
                    pictures << child;
                self(self, child);
            }
        };
        const auto shown = [&] {
            return std::ranges::all_of(pictures, [](const QPointer<QQuickItem> &picture) {
                return !picture ||
                       (picture->property("status").toInt() == 1 && picture->opacity() == 1);
            });
        };
        QTRY_VERIFY((pictures.clear(), find(find, item("stage")), !pictures.isEmpty()) && shown());

        ui->system.setPreference("motion", "full");
        auto *panel = window->findChild<QQuickItem *>("rightPanel");
        int frames = 0, gaps = 0;
        const auto watch = connect(window, &QQuickWindow::afterAnimating, window, [&] {
            ++frames;
            gaps += !shown();
        });
        for (const bool open : {true, false}) {
            nav->setProperty("panel", open);
            QTRY_COMPARE(panel->property("reveal").toReal(), open ? 1. : 0.);
            QTest::qWait(60);
        }
        disconnect(watch);
        QVERIFY(frames > 5);
        QCOMPARE(gaps, 0);
    }

    // The title leads to the page of the song from the fullscreen player too, and leaves it.
    void fullscreenTitle() {
        open();
        album();
        window->setProperty("immersive", true);
        QTRY_VERIFY(item("immersiveTitle"));
        auto *title = item("immersiveTitle");
        click(title);
        QTRY_VERIFY(!window->property("immersive").toBool());
        QCOMPARE(nav->property("page").toString(), "track");
        QCOMPARE(nav->property("detail").toMap()["key"].toString(), "song-0");
        QCOMPARE(toggles(), 0);
    }

    // A station has no end, so its player does not tell one.
    void stationLength() {
        open();
        QTRY_VERIFY(item("remainingTime"));
        Timeline now;
        now.state = Transport::Playing;
        now.current = {"song", "Song", "Artist", "", "track", 60};
        emit source->timeline(now);
        QTRY_COMPARE(item("remainingTime")->property("text").toString(), "−1:00");
        now.current = {"radio", "Radio", "", "", "station"};
        emit source->timeline(now);
        QTRY_COMPARE(item("remainingTime")->property("text").toString(), "");
    }

    // The home page says once that it is empty, or that nothing came.
    void homeInOneLine() {
        open();
        const auto says = [this](const char *name = "homeStatus") {
            auto *words = item(name);
            return words ? words->property("text").toString() : QString();
        };
        const QList<Section> sections{Section::Albums, Section::Artists, Section::Playlists,
                                      Section::Tracks};
        const auto asked = [&] {
            return std::ranges::all_of(
                sections, [&](Section section) { return source->history.contains(section); });
        };
        const auto fail = [&] {
            for (auto section : sections)
                for (int ticket : source->history.take(section))
                    emit source->browseFailed(ticket);
        };
        QTRY_VERIFY(asked());
        for (auto section : sections)
            source->answer(section, {});
        QTRY_VERIFY(says().startsWith("Nothing to show yet."));
        QVERIFY(!item("homeShelf"));
        QVERIFY(!item("homeRetry"));

        // Sections that showed nothing reload quietly, then all of them fail.
        emit source->libraryChanged();
        QTRY_VERIFY(asked());
        // The first failure is not the last word.
        for (int ticket : source->history.take(Section::Albums))
            emit source->browseFailed(ticket);
        QVERIFY(!item("homeRetry"));
        fail();
        QTRY_COMPARE(says("homeRetry"), "The source did not answer.");
        QVERIFY(says().isEmpty());
        QVERIFY(!item("homeShelf"));

        // A new attempt says that it goes on, and may fail as well.
        for (int attempt = 0; attempt < 2; ++attempt) {
            click(item("retry"));
            QTRY_VERIFY(asked());
            QCOMPARE(says(), "Loading…");
            QVERIFY(!item("homeRetry"));
            QVERIFY(!item("homeShelf"));
            if (!attempt) {
                fail();
                QTRY_COMPARE(says("homeRetry"), "The source did not answer.");
            }
        }
        // As soon as something comes, each section speaks for itself.
        source->answer(Section::Albums, {{"record", "Record", "Artist", "", "album"}});
        QTRY_VERIFY(item("homeShelf"));
        QVERIFY(says().isEmpty());
        fail();
        QTRY_VERIFY(item("retry"));
        QVERIFY(!item("homeRetry"));
    }

    // An empty album or playlist has nothing to play. Until its songs are known, the source
    // decides.
    void emptyList_data() {
        QTest::addColumn<QString>("kind");
        QTest::newRow("album") << "album";
        QTest::newRow("playlist") << "playlist";
    }
    void emptyList() {
        QFETCH(QString, kind);
        open();
        const Media list{"list", "List", "", "", kind};
        const auto offered = [this] {
            auto *play = item("playEntity"), *shuffle = item("shuffleEntity");
            return play && shuffle && play->isEnabled() && shuffle->isEnabled();
        };
        visit("detail", list.view());
        QTRY_VERIFY(source->history.contains(Section::Detail));
        QTRY_VERIFY(offered());
        source->answer(Section::Detail, {});
        QTRY_VERIFY(item("playEntity") && !item("playEntity")->isEnabled());
        QVERIFY(item("shuffleEntity") && !item("shuffleEntity")->isEnabled());
        click(item("playEntity"));
        click(item("shuffleEntity"));
        QCOMPARE(source->plays, 0);

        visit("albums");
        visit("detail", list.view());
        QTRY_VERIFY(source->history.contains(Section::Detail));
        emit source->browseFailed(source->history.take(Section::Detail).last());
        QTRY_VERIFY(nav->property("failed").toBool());
        QTRY_VERIFY(offered());

        visit("albums");
        visit("detail", list.view());
        QTRY_VERIFY(source->history.contains(Section::Detail));
        source->answer(Section::Detail, {{"song", "Song", "Artist", "", "track", 60}});
        QTRY_VERIFY(offered());
        click(item("playEntity"));
        QCOMPARE(source->played, "list");
    }

    // A page stays at its top while its header finds its height, and when a column takes some room.
    void restsAtTheTop_data() {
        QTest::addColumn<int>("songs");
        QTest::newRow("shorter than the window") << 6;
        // The view then moves the page by itself, but not far enough.
        QTest::newRow("a little longer") << 9;
        QTest::newRow("much longer") << 40;
    }
    void restsAtTheTop() {
        QFETCH(int, songs);
        open({939, 1004});
        album(songs);
        auto *page = item("trackPage");
        QVERIFY(page);
        const auto resting = [&] {
            return page->property("contentY") == page->property("originY");
        };
        QTRY_VERIFY(resting());
        const auto header = [&] { return page->property("headerItem").value<QQuickItem *>(); };
        const auto height = header()->height();
        for (bool panel : {true, false}) {
            nav->setProperty("panel", panel);
            QTRY_COMPARE(header()->height() < height, panel);
            QTRY_VERIFY(resting());
        }
    }

    // More covers come while there are still some to look at.
    void longLibrary_data() {
        QTest::addColumn<QString>("page");
        for (const auto *page : {"albums", "artists", "playlists"})
            QTest::newRow(page) << page;
    }
    void longLibrary() {
        QFETCH(QString, page);
        open({900, 580});
        const QHash<QString, std::pair<QString, Section>> listed{
            {"albums", {"album", Section::Albums}},
            {"artists", {"artist", Section::Artists}},
            {"playlists", {"playlist", Section::Playlists}}};
        const auto [kind, section] = listed.value(page);
        const auto more = [&, kind = kind](int from, int count) {
            QList<Media> rows;
            for (int i = from; i < from + count; ++i)
                rows.append({QString::number(i), "Title", "Artist", "", kind});
            return rows;
        };
        visit(page);
        QTRY_VERIFY(source->history.contains(section));
        source->answer(section, more(0, 90), true);
        source->history.clear();
        QTRY_VERIFY(item("libraryGrid"));
        auto *grid = item("libraryGrid");
        QTRY_COMPARE(grid->property("count").toInt(), 90);
        const auto left = [&] {
            return grid->property("originY").toReal() + grid->property("contentHeight").toReal() -
                   grid->property("contentY").toReal() - grid->height();
        };
        // Opening the page asks for nothing more, nor does its middle.
        QTest::qWait(40);
        QVERIFY(source->history.value(section).isEmpty());
        const auto scroll = [&](qreal screens) {
            grid->setProperty("contentY", grid->property("contentY").toReal() + left() -
                                              screens * grid->height());
        };
        scroll(2.5);
        QTest::qWait(40);
        QVERIFY(source->history.value(section).isEmpty());
        scroll(1.5);
        QTRY_VERIFY(source->history.contains(section));
        QCOMPARE(source->lastOffset, 90);
        QVERIFY(left() > grid->height());
        source->answer(section, more(90, 10), false);
        QTRY_COMPARE(grid->property("count").toInt(), 100);
        scroll(0);
        QTest::qWait(40);
        QVERIFY(source->history.value(section).isEmpty());
    }

    // The cover at the top of a page grows to the size of the window, and goes back to its place.
    void coverZoom_data() {
        QTest::addColumn<QString>("motion");
        for (const auto *motion : {"full", "reduced", "off"})
            QTest::newRow(motion) << motion;
    }
    void coverZoom() {
        QFETCH(QString, motion);
        // The large picture has more pixels than those of the page.
        open({900, 640});
        ui->system.setPreference("motion", motion);
        ui->system.setPreference("speed", "fast");
        auto *zoom = window->findChild<QObject *>("coverZoom");
        QVERIFY(zoom);
        const auto opened = [&] { return zoom->property("opened").toBool(); };
        const auto closed = [&] { return !zoom->property("visible").toBool(); };
        const QString art = "qrc:/assets/art/4.jpg";
        source->largeArt[art] = "qrc:/assets/art/5.jpg";
        visit("detail", Media{"record", "Record", "Artist", art, "album"}.view());
        QTRY_VERIFY(item("featuredCover") && item("featuredCover")->isEnabled());
        auto *cover = item("featuredCover");
        // The page has come to rest.
        QTRY_COMPARE(item("pageContent")->opacity(), 1.0);
        const auto place = settled(cover);

        click(cover);
        QTRY_VERIFY(opened());
        QTRY_VERIFY(item("zoomedDetail"));
        QCOMPARE(item("zoomedCover")->property("art").toString(), art);
        QCOMPARE(item("zoomedDetail")->property("art").toString(), source->largeArt[art]);
        const auto large = settled(item("zoomedCover"));
        QVERIFY(large.width() > 2 * place.width());
        QVERIFY(QRectF({0, 0}, window->size()).contains(large));
        QCOMPARE(large.center().toPoint(), QRectF({0, 0}, window->size()).center().toPoint());
        QVERIFY(!item("zoomedCover")->property("round").toBool());
        // The window waits, but the music does not.
        key(Qt::Key_K, Qt::ControlModifier);
        key(Qt::Key_F11);
        QVERIFY(!window->property("immersive").toBool());
        QCOMPARE(toggles(), 0);
        key(Qt::Key_Space);
        QCOMPARE(toggles(), 1);
        QVERIFY(opened());

        // A click anywhere sends it back.
        clickAt({20, 20});
        QTRY_VERIFY(closed());
        QVERIFY(!item("zoomedCover"));
        QCOMPARE(settled(cover), place);
        QVERIFY(free());

        click(cover);
        QTRY_VERIFY(opened());
        key(Qt::Key_Escape);
        QTRY_VERIFY(closed());
        QVERIFY(free());
        QCOMPARE(nav->property("page").toString(), "detail");

        // The keyboard finds its place again.
        QVERIFY(reach("featuredCover"));
        for (const auto [opens, closes] : {std::pair(Qt::Key_Return, Qt::Key_Escape),
                                           std::pair(Qt::Key_Space, Qt::Key_Return)}) {
            key(opens);
            QTRY_VERIFY(opened());
            const int before = toggles();
            hold(opens);
            QVERIFY(opened());
            QCOMPARE(toggles(), before);
            QTest::keyPress(window, closes);
            QTRY_VERIFY(closed());
            QTRY_COMPARE(window->activeFocusItem(), cover);
            hold(Qt::Key_Return);
            QVERIFY(closed());
            QTest::keyRelease(window, closes);
            QVERIFY(cover->property("visualFocus").toBool());
        }
        // The pointer takes over from the keyboard.
        key(Qt::Key_Return);
        QTRY_VERIFY(opened());
        clickAt({20, 20});
        QTRY_VERIFY(closed());
        QVERIFY(free());

        // Closed on its way, it turns back from where it is.
        const auto progress = [&] { return zoom->property("progress").toReal(); };
        click(cover);
        QVERIFY(QTest::qWaitFor([&] { return progress() > 0; }));
        qreal last = progress();
        bool shrinks = true;
        const auto watch = connect(window, &QQuickWindow::afterAnimating, window, [&] {
            shrinks &= progress() <= last;
            last = progress();
        });
        QVERIFY(QMetaObject::invokeMethod(zoom, "close"));
        QTRY_VERIFY(closed());
        disconnect(watch);
        QVERIFY(shrinks);

        // Another page takes the large picture away.
        click(cover);
        QTRY_VERIFY(opened());
        visit("albums");
        QTRY_VERIFY(closed());
    }

    // The picture of an artist stays round. A page without a picture has nothing to show.
    void coverZoomKinds() {
        open();
        auto *zoom = window->findChild<QObject *>("coverZoom");
        QVERIFY(zoom);
        visit("detail", Media{"artist", "Artist", "", "qrc:/assets/art/2.jpg", "artist"}.view());
        QTRY_VERIFY(source->history.contains(Section::Detail));
        source->answer(Section::Detail, {{"song", "Song", "Artist", "", "track", 60}});
        QTRY_VERIFY(item("featuredCover") && item("featuredCover")->isEnabled());
        click(item("featuredCover"));
        QTRY_VERIFY(item("zoomedCover"));
        QVERIFY(item("zoomedCover")->property("round").toBool());
        key(Qt::Key_Escape);
        QTRY_VERIFY(!zoom->property("visible").toBool());

        visit("detail", Media{"bare", "Bare", "Artist", "", "album"}.view());
        QTRY_VERIFY(item("featuredCover"));
        QVERIFY(!item("featuredCover")->isEnabled());
        click(item("featuredCover"));
        QVERIFY(!zoom->property("visible").toBool());
        QVERIFY(!reach("featuredCover"));
    }
};

QTEST_MAIN(WindowTest)
#include "window.moc"
