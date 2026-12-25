#include "covertones.h"
#include "fake_provider.h"
#include "theme.h"
#include <QQmlProperty>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QSettings>
#include <QTest>
#include <cmath>

namespace {
double luminance(const QColor &color) {
    const auto linear = [](double v) {
        return v <= 0.04045 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4);
    };
    return 0.2126 * linear(color.redF()) + 0.7152 * linear(color.greenF()) +
           0.0722 * linear(color.blueF());
}
double contrast(const QColor &a, const QColor &b) {
    const double x = luminance(a) + 0.05, y = luminance(b) + 0.05;
    return std::max(x, y) / std::min(x, y);
}
// The same colour, give or take rounding and the next step of a gradient.
bool same(const QColor &a, const QColor &b) {
    return std::abs(a.red() - b.red()) <= 3 && std::abs(a.green() - b.green()) <= 3 &&
           std::abs(a.blue() - b.blue()) <= 3;
}
QList<QQuickItem *> findItems(QQuickItem *root, const std::function<bool(QQuickItem *)> &match) {
    QList<QQuickItem *> found;
    for (auto *child : root->childItems()) {
        if (match(child))
            found.append(child);
        found.append(findItems(child, match));
    }
    return found;
}
QRectF bounds(QQuickItem *item) {
    return item->mapRectToScene(QRectF({}, item->size()));
}
// A cover of small tiles that take these colours in turn. One listed twice covers twice as much.
QImage tiles(const QList<QColor> &colors) {
    QImage cover(32, 32, QImage::Format_RGB32);
    for (int y = 0; y < cover.height(); ++y)
        for (int x = 0; x < cover.width(); ++x)
            cover.setPixelColor(x, y, colors[(x / 4 + y / 4) % colors.size()]);
    return cover;
}
// Degrees between a colour and a hue.
int away(const QColor &color, int hue) {
    const int gap = std::abs(color.hsvHue() - hue);
    return std::min(gap, 360 - gap);
}
const QColor violet("#594182"), brown("#7f5645"), blue("#2058d0"), orange("#e08030");
} // namespace

// The columns beside the page: their light, how far it reaches, and the rows of the navigation.
class ColumnsTest : public QObject {
    Q_OBJECT

    std::unique_ptr<FakeProvider> source;
    std::unique_ptr<Interface> ui;
    std::unique_ptr<QQmlApplicationEngine> engine;
    QQuickWindow *window = nullptr;

    template <class T = QQuickItem> T *find(const char *name) const {
        return window->findChild<T *>(name);
    }
    void open(const QVariantMap &preferences) {
        source = std::make_unique<FakeProvider>();
        source->defer = source->hasPanels = source->hasSearch = source->hasPlaylists = true;
        ui = std::make_unique<Interface>(*source);
        ui->system.setPreference("motion", "off");
        for (auto it = preferences.begin(); it != preferences.end(); ++it)
            ui->system.setPreference(it.key(), it.value());
        engine = std::make_unique<QQmlApplicationEngine>();
        ui->load(*engine, false);
        QVERIFY(!engine->rootObjects().isEmpty());
        window = qobject_cast<QQuickWindow *>(engine->rootObjects().first());
        QVERIFY(window && QTest::qWaitForWindowExposed(window));
        ui->session.restore();
    }
    void resize(int width, int height) {
        window->resize(width, height);
        QTRY_COMPARE(window->contentItem()->width(), width);
        QTRY_COMPARE(window->contentItem()->height(), height);
    }
    void list(int playlists) {
        QVariantList rows;
        for (int i = 0; i < playlists; ++i) {
            const auto n = QString::number(i);
            rows.append(Media{"playlist-" + n, "Playlist " + n, "", "", "playlist"}.view());
        }
        ui->playlists.replace(rows);
    }
    QQuickItem *row(int index) const {
        QQuickItem *item = nullptr;
        QMetaObject::invokeMethod(find("sidebarPlaylistList"), "itemAtIndex",
                                  Q_RETURN_ARG(QQuickItem *, item), Q_ARG(int, index));
        return item;
    }

  private slots:
    void initTestCase() {
        QCoreApplication::setOrganizationName("SillageTests");
        QCoreApplication::setApplicationName("columns_test");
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

    void leadingColours_data() {
        QTest::addColumn<QList<QColor>>("colors");
        QTest::addColumn<int>("primary");
        QTest::addColumn<int>("secondary");
        const auto row = [](const char *name, const QList<QColor> &colors, int primary,
                            int secondary) {
            QTest::newRow(name) << colors << primary << secondary;
        };
        row("opposite colours", {brown, violet, violet}, 262, 18);
        row("the largest leads", {blue, blue, orange}, 221, 27);
        row("wherever it is", {orange, blue, blue}, 221, 27);
        row("the warm one leads a tie", {blue, orange}, 27, 221);
        row("in any order", {orange, blue}, 27, 221);
        row("and leads a close call", {violet, brown}, 18, 262);
        row("close shades", {QColor("#d03020"), QColor("#d03020"), orange}, 5, 27);
        row("one hue leads to red", {QColor("#e0b020")}, 45, 25);
        row("one hue leads to blue", {QColor("#20a0c0")}, 192, 212);
        row("and stops there", {QColor("#4020c0")}, 252, 252);
        // Too small to stand for the cover.
        row("a detail", QList<QColor>(20, blue) << orange, 221, 241);
    }
    // A cover gives the colour it shows most, then the next one.
    void leadingColours() {
        QFETCH(QList<QColor>, colors);
        QFETCH(int, primary);
        QFETCH(int, secondary);
        const auto tones = coverTones(tiles(colors));
        QVERIFY(tones);
        const auto found = tones->primary.name() + " " + tones->secondary.name();
        QVERIFY2(away(tones->primary, primary) <= 4, qPrintable(found));
        QVERIFY2(away(tones->secondary, secondary) <= 4, qPrintable(found));
        QCOMPARE(tones->presence, 1.0f);
    }
    // A grey cover stays grey. A spot of colour does not tint the whole window.
    void greyCovers() {
        QImage cover = tiles({Qt::black, QColor("#808080"), Qt::white});
        const auto grey = coverTones(cover);
        QVERIFY(grey);
        QCOMPARE(grey->presence, 0.0f);
        QCOMPARE(grey->primary.hsvSaturation(), 0);
        QCOMPARE(grey->secondary.hsvSaturation(), 0);
        cover.setPixelColor(3, 3, Qt::red);
        QVERIFY(coverTones(cover)->presence < 0.05f);
        cover = QImage(32, 32, QImage::Format_ARGB32);
        cover.fill(Qt::transparent);
        QVERIFY(!coverTones(cover));
        QVERIFY(!coverTones({}));
        const auto theme = Theme::read("").values;
        QCOMPARE(Theme::columnColors(theme, cover), Theme::columnColors(theme, {}));
    }
    // Two opposite colours both show, one at each end of a column, instead of blending into grey.
    void coverColumns() {
        // The hue that a cover adds to a column.
        const auto added = [](const char *mode, const QImage &cover, const char *side,
                              const char *height) {
            const auto tone = [&](int strength) {
                const auto theme = Theme::read("", {{"mode", mode}, {"tintStrength", strength}});
                return Theme::columnColors(theme.values, cover)[side]
                    .toMap()[height]
                    .value<QColor>();
            };
            const auto bare = tone(0), lit = tone(100);
            const int red = lit.red() - bare.red(), green = lit.green() - bare.green(),
                      blue = lit.blue() - bare.blue(), least = std::min({red, green, blue});
            return QColor(red - least, green - least, blue - least);
        };
        for (const auto mode : {"dark", "light"}) {
            const auto check = [&](const char *side, const char *height, int hue) {
                const auto tone = added(mode, tiles({brown, violet}), side, height);
                QVERIFY2(away(tone, hue) <= 25,
                         qPrintable(QString("%1 %2 %3: %4").arg(mode, side, height, tone.name())));
            };
            check("navigation", "top", 18);
            check("navigation", "bottom", 262);
            check("panel", "top", 262);
            check("panel", "bottom", 18);
        }
        // Yellow would turn olive on a dark column.
        const auto yellow = added("dark", tiles({Qt::yellow}), "navigation", "top");
        QVERIFY2(yellow.hsvHue() <= 45, qPrintable(yellow.name()));
    }
    // A cover changes the hue of a column, not how much it shows. Amber gives the default look.
    void discreetCover() {
        for (const auto mode : {"dark", "light"}) {
            const auto theme = Theme::read("", {{"mode", mode}}).values;
            const auto idle = Theme::columnColors(theme, {});
            const auto amber = Theme::columnColors(theme, tiles({QColor("#fea82f")}));
            const auto tone = [](const QVariantMap &colors, const char *side, const char *height) {
                return colors[side].toMap()[height].value<QColor>();
            };
            QVERIFY(same(tone(amber, "navigation", "top"), tone(idle, "navigation", "top")));
            QVERIFY(same(tone(amber, "panel", "bottom"), tone(idle, "panel", "bottom")));
        }
    }
    // The columns follow the playing cover and return to the theme on pause.
    void playingCover() {
        open({});
        resize(1320, 820);
        auto *surface = find("navigationSurface");
        QVERIFY(surface);
        const auto top = [&] { return surface->property("tones").toMap()["top"].value<QColor>(); };
        const auto play = [this](const QString &art, Transport state) {
            Timeline timeline;
            timeline.state = state;
            timeline.current = {art, "Title", "Artist", art, "track", 120};
            emit source->timeline(timeline);
        };
        const auto expected = [this](const QString &art) {
            const auto cover =
                QImage(art.mid(3)).scaled(32, 32, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
            return Theme::columnColors(ui->system.appearance(), cover)["navigation"]
                .toMap()["top"]
                .value<QColor>();
        };
        const auto idle = top();
        for (const QString art : {"qrc:/assets/art/3.jpg", "qrc:/assets/art/1.jpg"}) {
            QVERIFY(!same(expected(art), idle));
            play(art, Transport::Playing);
            QTRY_VERIFY(same(top(), expected(art)));
        }
        play("qrc:/assets/art/1.jpg", Transport::Paused);
        QTRY_COMPARE(top(), idle);
    }

    // Any cover, at full strength, leaves text and focus readable at every height.
    void readableTones() {
        for (const auto mode : {"dark", "light"}) {
            for (const auto style : {"satin", "duo"}) {
                const auto theme =
                    Theme::read("", {{"mode", mode}, {"columnStyle", style}, {"tintStrength", 100}})
                        .values;
                for (const auto &cover :
                     {tiles({Qt::white}), tiles({Qt::black}), tiles({Qt::yellow}),
                      tiles({Qt::cyan}), tiles({Qt::blue}), tiles({Qt::red}),
                      tiles({Qt::yellow, Qt::cyan}), tiles({Qt::green, Qt::white}),
                      tiles({Qt::blue, Qt::black, Qt::red})}) {
                    const auto colors = Theme::columnColors(theme, cover);
                    for (const auto side : {"navigation", "panel"}) {
                        const auto tones = colors[side].toMap();
                        for (const auto height : {"top", "middle", "bottom"}) {
                            const auto tone = tones[height].value<QColor>();
                            for (const auto ink : {"text", "secondary", "accent", "focus"}) {
                                const auto ratio = contrast(theme[ink].value<QColor>(), tone);
                                const double least = ink == QLatin1String("focus") ? 3 : 4.5;
                                QVERIFY2(
                                    ratio >= least,
                                    qPrintable(QString("%1 %2 %3 %4 %5 on %6: %7")
                                                   .arg(mode, style, side, height, ink, tone.name())
                                                   .arg(ratio)));
                            }
                        }
                    }
                }
            }
        }
    }
    void readablePlayer_data() {
        QTest::addColumn<QString>("mode");
        QTest::addColumn<QString>("style");
        QTest::addColumn<QString>("position");
        for (const auto mode : {"dark", "light"})
            for (const auto style : {"satin", "duo"})
                for (const auto position : {"bottom", "top"})
                    QTest::addRow("%s, %s, %s", mode, style, position)
                        << QString(mode) << QString(style) << QString(position);
    }
    // A fixed player lies over the end of both columns and over the window between them. Its light
    // leaves text readable on each, at full strength and with any cover.
    void readablePlayer() {
        QFETCH(QString, mode);
        QFETCH(QString, style);
        QFETCH(QString, position);
        const auto theme = Theme::read("", {{"mode", mode},
                                            {"columnStyle", style},
                                            {"playerPosition", position},
                                            {"tintStrength", 100}})
                               .values;
        const auto over = [](const QColor &light, const QColor &ground) {
            const auto part = [&](float a, float b) { return b + (a - b) * light.alphaF(); };
            return QColor::fromRgbF(part(light.redF(), ground.redF()),
                                    part(light.greenF(), ground.greenF()),
                                    part(light.blueF(), ground.blueF()));
        };
        for (const auto &cover :
             {tiles({Qt::white}), tiles({Qt::black}), tiles({Qt::yellow, Qt::cyan}),
              tiles({Qt::blue, Qt::black, Qt::red}), tiles({violet, brown})}) {
            const auto colors = Theme::columnColors(theme, cover);
            const auto light = colors["player"].toMap();
            for (const auto &ground : {colors["window"], colors["navigation"].toMap()[position],
                                       colors["panel"].toMap()[position]})
                for (const auto side : {"left", "right"})
                    for (const auto ink : {"text", "secondary", "accent", "focus"}) {
                        const auto tone = over(light[side].value<QColor>(), ground.value<QColor>());
                        const auto ratio = contrast(theme[ink].value<QColor>(), tone);
                        QVERIFY2(ratio >= (ink == QLatin1String("focus") ? 3 : 4.5),
                                 qPrintable(QString("%1, %2 on %3: %4")
                                                .arg(side, ink, tone.name())
                                                .arg(ratio)));
                    }
        }
        // The columns of the duo take most of what the text allows, so little light can remain.
        if (style == "duo")
            return;
        // Two opposite colours show, one at each end, and the end with the cover shines more.
        const auto light = Theme::columnColors(theme, tiles({brown, violet}))["player"].toMap();
        const auto left = light["left"].value<QColor>(), right = light["right"].value<QColor>();
        QVERIFY2(away(left, 18) <= 25, qPrintable(left.name(QColor::HexArgb)));
        QVERIFY2(away(right, 262) <= 25, qPrintable(right.name(QColor::HexArgb)));
        QVERIFY(left.alphaF() >= right.alphaF() && right.alphaF() > 0);
    }
    // The selected row of the light theme is filled with the accent, whatever the user picks.
    void readableSelection() {
        for (const auto accent : {"#fea82f", "#823b26", "#932554", "#154487", "#674c00", "#777777",
                                  "#b165a5", "#ffffff", "#000000"}) {
            const auto theme = Theme::read("", {{"mode", "custom"}, {"accent", accent}}).values;
            QVERIFY2(contrast(theme["glassInk"].value<QColor>(),
                              theme["glassAccent"].value<QColor>()) >= 4.5,
                     accent);
        }
    }

    void reach_data() {
        QTest::addColumn<QString>("position");
        QTest::addColumn<QString>("mode");
        for (const auto position : {"left", "right"})
            for (const auto mode : {"dark", "light"})
                QTest::addRow("%s, %s", position, mode) << QString(position) << QString(mode);
    }
    // The tint of a docked column surrounds the corners of the page, then fades above and below it.
    void reach() {
        QFETCH(QString, position);
        QFETCH(QString, mode);
        open({{"sidebarPosition", position},
              {"mode", mode},
              {"columnStyle", "duo"},
              {"tintStrength", 100}});
        resize(1320, 820);
        auto *nav = find<QObject>("navigation");
        auto *side = find("sidebar"), *panel = find("rightPanel"), *stage = find("stage");
        QVERIFY(nav && side && panel && stage);
        const auto at = [this](double x, double y) {
            return window->grabWindow().pixelColor(qRound(x), qRound(y));
        };
        // The corners of the page are painted over a moment after the window appears.
        const auto settle = [] { QTest::qWait(80); };
        settle();
        const int right = position == "right" ? -1 : 1;
        // Positive distances go from a column towards the page.
        const auto beside = [&](double distance, double y) {
            return at((right > 0 ? side->width() : side->x() - 1) + right * distance, y);
        };
        const double middle = stage->x() + stage->width() / 2;
        const double above = 4, below = window->height() - 5;
        const auto tint = beside(-4, above), foot = beside(-4, below);
        QVERIFY(!same(tint, window->color()));
        QVERIFY(!same(foot, window->color()));
        QVERIFY(same(beside(4, above), tint));
        QVERIFY(same(beside(20, above), tint));
        QVERIFY(same(beside(20, below), foot));
        QVERIFY(!same(beside(80, above), tint));
        QVERIFY(same(at(middle, above), window->color()));
        QVERIFY(same(at(middle, below), window->color()));
        // At a fractional display scale, a line would show between two items that only touch.
        QVERIFY(bounds(find("navigationEdge")).intersects(bounds(side)));
        // The tips of the corners show what lies around the page.
        const double top = stage->y() + 1, bottom = stage->y() + stage->height() - 2;
        const double gap = right > 0 ? 0 : side->x() - stage->x() - stage->width();
        QTRY_VERIFY(same(beside(gap + 1, top), beside(-4, top)));
        QTRY_VERIFY(same(beside(gap + 1, bottom), beside(-4, bottom)));

        // A docked panel does the same on its side.
        nav->setProperty("panel", true);
        QTRY_VERIFY(panel->isVisible());
        settle();
        const auto before = [&](double distance, double y) {
            return at(panel->x() - 1 - distance, y);
        };
        QTRY_VERIFY(same(before(4, above), before(-4, above)));
        QVERIFY(!same(before(4, above), window->color()));
        QTRY_VERIFY(same(before(10, top), before(-4, top)));
        QVERIFY(bounds(find("panelEdge")).intersects(bounds(panel)));
        // An overlaid one covers the page and tints nothing beside it.
        resize(1000, 820);
        QTRY_VERIFY(same(before(4, above), window->color()));
        nav->setProperty("panel", false);

        // Nothing remains of a closed column.
        QVERIFY(QMetaObject::invokeMethod(find("toggleSidebar"), "clicked"));
        QTRY_COMPARE(side->width(), 0.0);
        const double edge = right > 0 ? 1 : window->width() - 2;
        QTRY_VERIFY(same(at(edge, above), window->color()));
        QTRY_VERIFY(same(at(right > 0 ? stage->x() + 1 : stage->x() + stage->width() - 2, top),
                         window->color()));
    }
    void fixedPlayer_data() {
        QTest::addColumn<QString>("position");
        QTest::addColumn<QString>("style");
        for (const auto position : {"bottom", "top"})
            for (const auto style : {"duo", "satin", "solid"})
                QTest::addRow("%s, %s", position, style) << QString(position) << QString(style);
    }
    // A fixed player has no surface and no outline. The window has the same colours behind it as
    // around a floating one, at every height, and the page ends where it starts.
    void fixedPlayer() {
        QFETCH(QString, position);
        QFETCH(QString, style);
        open({{"playerPosition", position}, {"columnStyle", style}, {"tintStrength", 100}});
        resize(1320, 820);
        auto *side = find("sidebar"), *panel = find("rightPanel"), *stage = find("stage");
        auto *dock = find("playerDock");
        QVERIFY(side && panel && stage && dock);
        find<QObject>("navigation")->setProperty("panel", true);
        QTRY_VERIFY(panel->isVisible());
        // Only what lies behind them matters.
        find("playerControls")->setVisible(false);
        find("panelContent")->setOpacity(0);
        QTest::qWait(80);
        // Beside what each column shows, on its way to the window, and at the edge of the window.
        const auto colours = [&] {
            const auto shot = window->grabWindow();
            QList<QColor> found;
            for (const double x : {4., side->width() - 3, panel->x() + 6, window->width() - 4.})
                for (int y = 2; y < window->height(); y += 40)
                    found << shot.pixelColor(qRound(x), y);
            return found;
        };
        const auto before = colours();
        ui->system.setPreference("playerStyle", "fixed");
        QTRY_COMPARE(dock->width(), window->width());
        // Its light is another matter.
        if (auto *light = find("dockLight"))
            light->setOpacity(0);
        const double start = position == "top" ? dock->height() : window->height() - dock->height();
        QTRY_COMPARE(position == "top" ? bounds(stage).top() : bounds(stage).bottom(), start);
        QVERIFY(position == "top" ? bounds(side).top() >= start : bounds(side).bottom() <= start);
        QTest::qWait(80);
        const auto after = colours();
        for (int i = 0; i < before.size(); ++i)
            QVERIFY2(same(before[i], after[i]),
                     qPrintable(
                         QString("%1: %2, not %3").arg(i).arg(after[i].name(), before[i].name())));
        // What the queue shows stays clear of the player.
        QVERIFY(!bounds(find("panelContent")).intersects(bounds(dock)));
    }
    void solidColumns() {
        open({{"columnStyle", "solid"}});
        resize(1320, 820);
        const auto rail = ui->system.appearance()["sidebar"].value<QColor>();
        QCOMPARE(window->color(), rail);
        const auto shot = window->grabWindow();
        for (const double x : {100.0, find("sidebar")->width() + 4, window->width() / 2.0})
            QCOMPARE(shot.pixelColor(qRound(x), 4), rail);
    }

    void rows_data() {
        QTest::addColumn<QSize>("size");
        QTest::newRow("smallest window") << QSize(900, 580);
        QTest::newRow("usual window") << QSize(1320, 820);
    }
    // Playlists line up with the menu, and five of them fit in the smallest window.
    void rows() {
        QFETCH(QSize, size);
        open({});
        resize(size.width(), size.height());
        list(5);
        auto *playlists = find("sidebarPlaylistList");
        auto *albums = findItems(window->contentItem(), [](QQuickItem *item) {
                           return item->objectName() == "navigate-albums";
                       }).value(0);
        QVERIFY(playlists && albums);
        QTRY_VERIFY(row(4));
        QVERIFY(playlists->property("contentHeight").toReal() <= playlists->height());
        const auto label = [](QQuickItem *button) {
            const auto texts = findItems(
                button, [](QQuickItem *item) { return item->property("lineCount").isValid(); });
            return texts.value(0);
        };
        QVERIFY(label(albums));
        const auto names = findItems(
            row(0), [](QQuickItem *item) { return item->objectName() == "sidebarPlaylistTitle"; });
        const auto covers = findItems(
            row(0), [](QQuickItem *item) { return item->objectName() == "sidebarPlaylistCover"; });
        QCOMPARE(names.size(), 1);
        QCOMPARE(covers.size(), 1);
        QTRY_COMPARE(bounds(names[0]).left(), bounds(label(albums)).left());
        const auto icon = bounds(albums).left() + albums->property("leftPadding").toReal() +
                          QQmlProperty(albums, "icon.width").read().toReal() / 2;
        QVERIFY(std::abs(bounds(covers[0]).center().x() - icon) <= 1);

        // A row that the edge of the list cuts fades. The others stay whole.
        list(30);
        QTRY_VERIFY(row(int(playlists->height() / row(0)->height())));
        int cut = 0;
        for (int i = 0; row(i); ++i) {
            const auto top = row(i)->y() - playlists->property("contentY").toReal();
            const double shown = std::min(playlists->height() - top, row(i)->height());
            if (shown <= 0)
                break;
            QCOMPARE(row(i)->opacity() < 1, shown < row(i)->height());
            cut += shown < row(i)->height();
        }
        QVERIFY(cut <= 1);
        QVERIFY(QMetaObject::invokeMethod(playlists, "positionViewAtEnd"));
        QTRY_VERIFY(row(29));
        QTRY_COMPARE(row(29)->opacity(), 1.0);

        // The name of the application stays in view, even above a fixed player.
        ui->system.setPreference("playerStyle", "fixed");
        auto *content = find("sidebarContent");
        QVERIFY(content);
        QTRY_VERIFY(playlists->height() > 0);
        QTRY_VERIFY(content->childrenRect().bottom() <= content->height() + 1);
    }
    // The shortcut shows only in a field that is empty and at rest.
    void shortcutHint() {
        open({});
        auto *field = find("searchField"), *hint = find("searchShortcut");
        QVERIFY(field && hint);
        QTRY_VERIFY(hint->isVisible());
        QTRY_VERIFY(bounds(field).contains(bounds(hint)));
        field->forceActiveFocus();
        QVERIFY(!hint->isVisible());
        field->setProperty("text", "Same");
        find("stage")->forceActiveFocus();
        QVERIFY(!hint->isVisible());
        field->setProperty("text", "");
        QVERIFY(hint->isVisible());
    }
};

QTEST_MAIN(ColumnsTest)
#include "columns.moc"
