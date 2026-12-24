#include "shell.h"
#include <QPointer>
#include <algorithm>

// The window around the pages: the place of the player, what each page says, and the large picture.
class WindowTest : public QObject, private Shell {
    Q_OBJECT

  private slots:
    void initTestCase() { prepare("window_test"); }
    void init() { QSettings().clear(); }
    void cleanup() { close(); }

    // The player has the width that both columns leave it, whether they are open or not, and stays
    // in the middle of the page.
    void playerWidth_data() {
        QTest::addColumn<QSize>("size");
        QTest::newRow("whole screen") << QSize(1892, 1004);
        QTest::newRow("both columns beside the page") << QSize(1121, 720);
        QTest::newRow("half a screen") << QSize(939, 1004);
        QTest::newRow("smallest") << QSize(900, 580);
    }
    void playerWidth() {
        QFETCH(QSize, size);
        open(size);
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
        for (const auto *density : {"standard", "compact"}) {
            ui->system.setPreference("density", density);
            QVERIFY(open(true, true));
            const auto width = settled(dock).width();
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
};

QTEST_MAIN(WindowTest)
#include "window.moc"
