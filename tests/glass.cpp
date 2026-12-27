#include "contrast.h"
#include "shell.h"
#include <QQmlExpression>
#include <QQmlProperty>
#include <QQuickItemGrabResult>
#include <QTcpServer>
#include <QTcpSocket>

// Several items try to show the same missing picture, and each of them says that it cannot.
class Quiet {
    inline static QtMessageHandler previous = nullptr;
    static void filter(QtMsgType type, const QMessageLogContext &context, const QString &text) {
        if (!text.contains("Cannot open: qrc:/missing.jpg"))
            previous(type, context, text);
    }

  public:
    Quiet() { previous = qInstallMessageHandler(filter); }
    ~Quiet() { qInstallMessageHandler(previous); }
    Q_DISABLE_COPY_MOVE(Quiet)
};

// A server that sends its picture only once it is told to.
class SlowServer : public QTcpServer {
  public:
    explicit SlowServer(const QString &file) {
        QFile picture(file);
        if (!picture.open(QIODevice::ReadOnly) || !listen(QHostAddress::LocalHost))
            qFatal("No picture or no port for the test server");
        const auto bytes = picture.readAll();
        answer = "HTTP/1.1 200 OK\r\nContent-Type: image/jpeg\r\nConnection: close\r\n"
                 "Content-Length: " +
                 QByteArray::number(bytes.size()) + "\r\n\r\n" + bytes;
        connect(this, &QTcpServer::newConnection, this, [this] {
            auto *socket = nextPendingConnection();
            connect(socket, &QTcpSocket::readyRead, this, [this, socket] {
                socket->readAll();
                waiting << socket;
                if (open)
                    send();
            });
        });
    }
    QString address() const {
        return "http://127.0.0.1:" + QString::number(serverPort()) + "/cover.jpg";
    }
    bool asked() const { return !waiting.isEmpty(); }
    void letGo() {
        open = true;
        send();
    }

  private:
    void send() {
        for (auto *socket : std::exchange(waiting, {})) {
            socket->write(answer);
            socket->disconnectFromHost();
        }
    }
    QByteArray answer;
    QList<QTcpSocket *> waiting;
    bool open = false;
};

// The glass of a page: where its colours come from, its margins, and the buttons that lie on it.
class GlassTest : public QObject, private Shell {
    Q_OBJECT

    const QString sunset = "qrc:/assets/art/0.jpg", daylight = "qrc:/assets/art/2.jpg",
                  petals = "qrc:/assets/art/3.jpg";

    // What `touching` or `strays` looked at.
    int seen = 0;

    QQuickItem *pane() { return window->findChild<QQuickItem *>("pageGlass"); }
    QColor role(const char *name) {
        return pane()->property("colors").value<QObject *>()->property(name).value<QColor>();
    }
    // The cover that colours the page once it is entirely there, or nothing for the theme.
    QString colours() {
        auto *front = pane()->property("front").value<QQuickItem *>();
        return pane()->property("hasPalette").toBool() && front->opacity() == 1
                   ? front->property("art").toString()
                   : QString();
    }
    // For how long a page waits for its own cover, or for the next song.
    QObject *patience() { return window->findChild<QObject *>("coverPatience"); }
    void patience(int interval) { patience()->setProperty("interval", interval); }
    QQuickItem *layer(const char *name) { return pane()->property(name).value<QQuickItem *>(); }
    void play(const QString &art, Transport state = Transport::Playing, const QString &key = {}) {
        Timeline now;
        now.state = state;
        now.current = {key.isEmpty() ? "song of " + art : key, "Song", "Artist", art, "track", 60};
        emit source->timeline(now);
    }
    void stop() { emit source->timeline({}); }
    void showAlbum(const QString &art) {
        visit("detail",
              {{"key", "album of " + art}, {"kind", "album"}, {"title", "Album"}, {"art", art}});
    }
    void prefer(const QVariantMap &choices) {
        for (const auto &[name, value] : choices.asKeyValueRange())
            ui->system.setPreference(name, value);
    }
    static double apart(const QColor &a, const QColor &b) {
        return std::hypot(a.red() - b.red(), a.green() - b.green(), a.blue() - b.blue());
    }

    // The texts and the icons that have an ink of the theme, on a page that has its own.
    QStringList strays(QQuickItem *from, const QList<QColor> &theme) {
        QStringList found;
        for (auto *child : from->childItems()) {
            if (!child->isVisible() || child->opacity() == 0)
                continue;
            const auto glyph = child->property("glyph").toString(),
                       text = child->inherits("QQuickText") ? child->property("text").toString()
                                                            : QString();
            const auto ink = !glyph.isEmpty()  ? QQmlProperty::read(child, "icon.color")
                             : !text.isEmpty() ? child->property("color")
                                               : QVariant();
            seen += ink.isValid();
            if (ink.isValid() && theme.contains(ink.value<QColor>()))
                found << child->objectName() + " " + glyph + text;
            found << strays(child, theme);
        }
        return found;
    }

    // What an item writes.
    static QList<QQuickItem *> words(QQuickItem *from) {
        QList<QQuickItem *> found;
        for (auto *child : from->childItems()) {
            if (!child->isVisible())
                continue;
            if (child->inherits("QQuickText") && !child->property("text").toString().isEmpty())
                found << child;
            found << words(child);
        }
        return found;
    }

    // What the pointer lights up, for the buttons that have such a surface.
    static QQuickItem *surface(QQuickItem *button) {
        return button->property("air").isValid()
                   ? button->property("background").value<QQuickItem *>()
                   : nullptr;
    }
    // The picture of a cover comes after its card.
    static bool painted(QQuickItem *from) {
        const auto *picture = from->property("picture").value<QQuickItem *>();
        return picture ? picture->property("status").toInt() == 1 && picture->opacity() == 1
                       : std::ranges::any_of(from->childItems(), painted);
    }
    // The card of this name.
    QQuickItem *titled(const QString &kind, const QString &title, QQuickItem *from = nullptr) {
        for (auto *child : (from ? from : item("pageContent"))->childItems()) {
            if (child->isVisible() && child->objectName() == kind &&
                child->property("entry").toMap()["title"] == title)
                return child;
            if (auto *match = titled(kind, title, child))
                return match;
        }
        return nullptr;
    }
    // One capsule holds the choices of a setting on purpose.
    static bool linked(QQuickItem *button) {
        for (auto *at = button; at; at = at->parentItem())
            if (at->property("choices").isValid())
                return true;
        return false;
    }
    void collect(QQuickItem *from, QList<QQuickItem *> &found) {
        for (auto *child : from->childItems()) {
            if (!child->isVisible() || child->opacity() == 0)
                continue;
            if (surface(child) && !linked(child))
                found << child;
            collect(child, found);
        }
    }
    // The icon of the main button fills it, and nothing marks this button at rest.
    static bool main(QQuickItem *button) {
        return button->property("size").toInt() >= int(button->width()) - 1;
    }
    // The first two neighbours on one line of this part of the window that come closer than this.
    QString touching(const QString &part, double distance) {
        QList<QQuickItem *> buttons;
        collect(item(part), buttons);
        seen += int(buttons.size());
        for (auto *left : std::as_const(buttons))
            for (auto *right : std::as_const(buttons)) {
                const auto a = area(surface(left)), b = area(surface(right));
                const double shared = std::min(a.bottom(), b.bottom()) - std::max(a.top(), b.top());
                if (left == right || a.center().x() > b.center().x() ||
                    shared < std::min(a.height(), b.height()) / 2)
                    continue;
                if (b.left() - a.right() < (main(left) || main(right) ? 2 : distance) - 0.01)
                    return QString("%1 and %2 in %3: %4")
                        .arg(left->objectName() + left->property("hint").toString(),
                             right->objectName() + right->property("hint").toString(), part)
                        .arg(b.left() - a.right());
            }
        return {};
    }

  private slots:
    void initTestCase() { prepare("glass_test"); }
    void init() {
        QSettings().clear();
        seen = 0;
    }
    void cleanup() { close(); }

    // A page without a picture of its own has the colours of the song in the player.
    void coloursOfTheMusic() {
        open();
        visit("home");
        patience(60000);
        QCOMPARE(colours(), QString());
        play(sunset);
        QTRY_COMPARE(colours(), sunset);
        QSignalSpy lost(pane(), SIGNAL(hasPaletteChanged()));
        QSignalSpy faded(pane(), SIGNAL(frontChanged()));
        for (const auto *page : {"albums", "artists", "playlists", "tracks", "settings", "home"}) {
            visit(page);
            QCoreApplication::processEvents();
            QCOMPARE(colours(), sunset);
        }
        // A pause changes nothing, nor does another song of the same album.
        play(sunset, Transport::Paused);
        play(sunset, Transport::Playing, "another");
        QCoreApplication::processEvents();
        QCOMPARE(colours(), sunset);
        QVERIFY(faded.isEmpty());
        play(daylight);
        QTRY_COMPARE(colours(), daylight);
        QCOMPARE(faded.size(), 1);
        // The player is empty for a moment between two songs of some sources.
        stop();
        QCoreApplication::processEvents();
        QCOMPARE(colours(), daylight);
        play(petals);
        QTRY_COMPARE(colours(), petals);
        QVERIFY(lost.isEmpty());

        // Without music, or for a song without a picture, the theme comes back.
        patience(1);
        stop();
        QTRY_VERIFY(!lost.isEmpty());
        QTRY_COMPARE(colours(), QString());
        play(petals);
        QTRY_COMPARE(colours(), petals);
        play({});
        QTRY_VERIFY(!pane()->property("hasPalette").toBool());
    }

    // The page of an album, an artist, a playlist or a song keeps the colours of its own picture.
    void coloursOfThePage() {
        open();
        patience(60000);
        play(sunset);
        visit("albums");
        QTRY_COMPARE(colours(), sunset);
        QSignalSpy lost(pane(), SIGNAL(hasPaletteChanged()));
        showAlbum(daylight);
        QTRY_COMPARE(colours(), daylight);
        play(petals);
        QCoreApplication::processEvents();
        QCOMPARE(colours(), daylight);
        visit("albums");
        QTRY_COMPARE(colours(), petals);
        // This page does not know its picture yet, so it waits before it changes.
        showAlbum({});
        QCoreApplication::processEvents();
        QCOMPARE(colours(), petals);
        showAlbum(sunset);
        QTRY_COMPARE(colours(), sunset);
        showAlbum({});
        QCoreApplication::processEvents();
        QCOMPARE(colours(), sunset);
        // It has none in the end.
        patience(1);
        showAlbum(daylight);
        QTRY_COMPARE(colours(), daylight);
        showAlbum({});
        QTRY_COMPARE(colours(), petals);
        // Neither does this one, which cannot be read.
        const Quiet unreadable;
        showAlbum("qrc:/missing.jpg");
        QTRY_COMPARE(colours(), petals);
        QVERIFY(lost.isEmpty());

        // Without music, a page with a picture is the only one that has colours.
        stop();
        QTRY_VERIFY(!pane()->property("hasPalette").toBool());
        showAlbum(daylight);
        QTRY_COMPARE(colours(), daylight);
        visit("home");
        QTRY_VERIFY(!pane()->property("hasPalette").toBool());
    }

    // Another song may start while the colours of the last one still fade in. The bare theme does
    // not show between them.
    void coloursOfQuickSkips() {
        open();
        ui->system.setPreference("motion", "full");
        visit("home");
        play(sunset);
        QTRY_COMPARE(colours(), sunset);
        bool bare = false, skipped = false;
        const auto watch = [&] {
            bare |= layer("front")->opacity() < 1 && layer("back")->opacity() < 1;
            if (!skipped && layer("front")->property("art") == daylight &&
                layer("front")->opacity() > 0.5) {
                skipped = true;
                play(petals);
            }
        };
        QObject until;
        for (const auto *name : {"front", "back"})
            connect(layer(name), &QQuickItem::opacityChanged, &until, watch);
        play(daylight);
        QTRY_COMPARE(colours(), petals);
        QVERIFY(skipped);
        QVERIFY(!bare);
    }

    // A server may take its time for the picture of a song.
    void coloursOfASlowServer() {
        SlowServer server(":/assets/art/2.jpg");
        open();
        visit("home");
        play(sunset);
        QTRY_COMPARE(colours(), sunset);
        play(server.address());
        QTRY_VERIFY(server.asked());
        QVERIFY(pane()->property("hasPalette").toBool());
        QCOMPARE(layer("back")->property("art").toString(), sunset);
        // The colours of the song before do not stay for as long as that.
        window->findChild<QObject *>("coverLimit")->setProperty("interval", 1);
        QTRY_VERIFY(!pane()->property("hasPalette").toBool());
        QTRY_COMPARE(layer("back")->opacity(), 0);
        server.letGo();
        QTRY_COMPARE(colours(), server.address());
    }

    // The picture of the song cannot be read, or the user wants the colours of the theme.
    void coloursOfTheTheme() {
        open();
        visit("home");
        play(sunset);
        QTRY_COMPARE(colours(), sunset);
        ui->system.setPreference("showBackdrop", false);
        QTRY_VERIFY(!pane()->property("hasPalette").toBool());
        // Nothing has loaded this picture yet.
        const QString fresh = "qrc:/assets/art/5.jpg";
        showAlbum(fresh);
        QTRY_COMPARE(layer("back")->property("art").toString(), QString());
        QCOMPARE(colours(), QString());
        // The colours of the song do not come first when they return, long after the page opened.
        patience(1);
        QTRY_VERIFY(!patience()->property("running").toBool());
        patience(60000);
        QSignalSpy front(layer("front"), SIGNAL(artChanged())),
            back(layer("back"), SIGNAL(artChanged()));
        ui->system.setPreference("showBackdrop", true);
        QTRY_COMPARE(colours(), fresh);
        QCOMPARE(front.size() + back.size(), 1);
        visit("home");
        QTRY_COMPARE(colours(), sunset);
        const Quiet unreadable;
        play("qrc:/missing.jpg");
        QTRY_VERIFY(!pane()->property("hasPalette").toBool());
        play(daylight);
        QTRY_COMPARE(colours(), daylight);
    }

    // The texts of these pages have the inks of the glass, which stay readable over any cover.
    void inks() {
        if (qgetenv("QT_QUICK_BACKEND") == "software")
            QSKIP("Page glass requires a shader backend. Run this slot in a desktop session.");
        open({1440, 900}, true, true);
        for (const auto *mode : {"dark", "light"}) {
            ui->system.setPreference("mode", mode);
            visit("home");
            QTRY_VERIFY(pane()->property("ready").toBool());
            for (const auto &[name, ink] : {std::pair{"shelfTitle", "text"},
                                            {"shelfCaption", "dim"},
                                            {"shelfMore", "mark"}}) {
                QTRY_VERIFY(item(name));
                const auto *part = name == QLatin1String("shelfMore") ? "tint" : "color";
                QCOMPARE(item(name)->property(part).value<QColor>(), role(ink));
            }
            // No part of a page keeps those of the theme. A light one shares its darkest ink.
            QQmlExpression shared(qmlContext(window), window, "T");
            const auto *theme = shared.evaluate().value<QObject *>();
            QVERIFY(theme);
            QList<QColor> own;
            for (const auto *ink : {"text", "dim", "accent"})
                if (const auto color = theme->property(ink).value<QColor>(); color != role(ink))
                    own << color;
            QVERIFY(own.size() >= 2);
            const auto check = [&](const QString &page) {
                QTRY_COMPARE(engine->incubationController()->incubatingObjectCount(), 0);
                settled(item("stage"));
                seen = 0;
                const auto found = strays(item("pageContent"), own);
                QVERIFY2(found.isEmpty(), qPrintable(page + ": " + found.join(", ")));
                QVERIFY2(seen >= 5, qPrintable(page));
            };
            for (const auto *page : {"home", "albums", "artists", "playlists", "tracks"}) {
                visit(page);
                check(page);
            }
            visit("settings");
            for (const auto *tab : {"look", "layout", "source", "services"}) {
                QTRY_VERIFY(item(QString("settings-") + tab));
                click(item(QString("settings-") + tab));
                check(tab);
            }
            for (const auto *query : {"a", "nothing like it"}) {
                QVERIFY(QMetaObject::invokeMethod(nav, "visit", Q_ARG(QVariant, "search"),
                                                  Q_ARG(QVariant, QVariantMap()),
                                                  Q_ARG(QVariant, query)));
                check(query);
            }
        }
    }

    void margins_data() {
        QTest::addColumn<QString>("density");
        QTest::newRow("standard") << "standard";
        QTest::newRow("compact") << "compact";
    }
    // Without the column beside it, the page keeps the same distance to both edges of the window.
    void margins() {
        QFETCH(QString, density);
        open({1440, 900}, true, true);
        prefer({{"density", density}});
        const auto page = [this] { return settled(item("stage")); };
        auto *column = window->findChild<QQuickItem *>("sidebar");
        // The frame of the window shows beside the page, except where it meets navigation.
        const double frame = 1440 - page().right();
        QVERIFY(frame > 0);
        QCOMPARE(page().left(), area(column).right());
        click(item("toggleSidebar"));
        QTRY_COMPARE(page().left(), frame);
        QCOMPARE(1440 - page().right(), frame);
        // The queue takes the place of the frame on its side, and leaves the other one alone.
        QVERIFY(QMetaObject::invokeMethod(nav, "showQueue"));
        QTRY_VERIFY(page().right() < 1440 - 200);
        QCOMPARE(page().left(), frame);
        QVERIFY(resized(window, {900, 580}));
        QTRY_COMPARE(900 - page().right(), frame);
        QCOMPARE(page().left(), frame);
        click(item("toggleSidebar"));
        QTRY_COMPARE(page().left(), area(column).right());
        QCOMPARE(900 - page().right(), frame);
    }

    void neighbours_data() {
        QTest::addColumn<QSize>("size");
        QTest::addColumn<QString>("density");
        QTest::addColumn<QString>("style");
        for (const auto &size : {QSize(900, 580), QSize(939, 1004), QSize(1440, 900)})
            for (const auto *density : {"standard", "compact"})
                for (const auto *style : {"floating", "fixed"})
                    QTest::addRow("%d, %s, %s", size.width(), density, style)
                        << size << density << style;
    }
    // Two buttons never touch, even when the pointer lights one of them.
    void neighbours() {
        QFETCH(QSize, size);
        QFETCH(QString, density);
        QFETCH(QString, style);
        open(size, true, true);
        prefer({{"density", density}, {"playerStyle", style}});
        const double least = density == "compact" ? 3 : 4;
        QVERIFY(QMetaObject::invokeMethod(nav, "showQueue"));
        for (const auto *page : {"home", "playlists", "tracks", "settings"}) {
            visit(page);
            settled(item("stage"));
            for (const auto *part : {"pageToolbar", "playerDock", "pageContent", "rightPanel"}) {
                QTRY_VERIFY2(item(part), part);
                QTRY_COMPARE(touching(part, least), QString());
            }
        }
        key(Qt::Key_F11);
        QTRY_VERIFY(item("immersivePlayer"));
        settled(item("immersiveCard"));
        QCOMPARE(touching("immersivePlayer", least), QString());
        QVERIFY(seen > 60);
    }

    // The pointer lays one thin veil over a button. The glass below stays visible.
    void veil() {
        open({1440, 900}, true, true);
        for (const auto *mode : {"dark", "light"}) {
            ui->system.setPreference("mode", mode);
            visit("home");
            QTRY_VERIFY(item("shelfTitle"));
            for (const auto *name : {"toggleSidebar", "refreshPage", "toggleQueue", "dockFavorite",
                                     "enterImmersive"}) {
                auto *button = item(name);
                QVERIFY2(button, name);
                const auto face = [&] {
                    return surface(button)->property("color").value<QColor>();
                };
                QTest::mouseMove(window, QPoint(700, 60));
                QTRY_COMPARE(face().alphaF(), 0);
                QTest::mouseMove(window, settled(button).center().toPoint());
                QTRY_VERIFY(button->property("hovered").toBool());
                QTRY_COMPARE(qRound(face().alphaF() * 100), 10);
                const auto ink = button->property("colors").value<QObject *>()->property("text");
                QCOMPARE(face().rgb() & 0xffffff, ink.value<QColor>().rgb() & 0xffffff);
                // It is round, and as tall as it is wide.
                QCOMPARE(surface(button)->width(), surface(button)->height());
                QVERIFY(surface(button)->property("radius").toDouble() >=
                        surface(button)->width() / 2);
            }
        }
    }

    // A button with a fill of its own keeps it under the veil.
    void veilOverAFill() {
        open({1440, 900}, true, true);
        visit("home");
        QTRY_VERIFY(item("stationCard"));
        const auto color = [&](QQuickItem *button) {
            return surface(button)->property("color").value<QColor>();
        };
        auto *play = item("playShortcut", item("stationCard"));
        QVERIFY(play);
        const auto rest = color(play);
        QCOMPARE(rest.alphaF(), 1);
        QTest::mouseMove(window, settled(play).center().toPoint());
        QTRY_VERIFY(play->property("hovered").toBool());
        QTRY_VERIFY(color(play) != rest);
        QCOMPARE(color(play).alphaF(), 1);
        QVERIFY(color(play).lightnessF() > 0.8 && color(play).lightnessF() < rest.lightnessF());
    }

    // What a button does shows on a small pane of the glass of the menus. The pane stays in the
    // window, and leaves the button and the glass around it in sight. It keeps the picture of what
    // lay behind it when it came.
    void tooltip() {
        open({900, 580}, true, true);
        visit("home");
        QTRY_VERIFY(item("shelfTitle"));
        const auto *tip = QQmlProperty::read(item("stage"), "ToolTip.toolTip", qmlContext(window))
                              .value<QObject *>();
        auto *pane = tip->property("background").value<QQuickItem *>();
        QVERIFY(pane && pane->property("rise").isValid() && pane->property("rise").toDouble() < 1);
        for (const auto *name :
             {"toggleSidebar", "toggleQueue", "dockFavorite", "enterImmersive"}) {
            auto *button = item(name);
            QVERIFY2(button, name);
            const auto place = settled(button);
            QTest::mouseMove(window, place.center().toPoint());
            QTRY_COMPARE(tip->property("text"), button->property("hint"));
            QTRY_VERIFY(tip->property("opened").toBool());
            const auto box = settled(pane);
            QVERIFY2(QRectF({}, window->size()).contains(box), name);
            QVERIFY2(!box.intersects(place.marginsAdded({6, 6, 6, 6})), name);
            QVERIFY2(box.width() > box.height() && box.height() > 20, name);
            const auto shot = [&] { return window->grabWindow().copy(box.toAlignedRect()); };
            const auto kept = shot();
            pane->setProperty("live", true);
            drawn(window);
            QVERIFY2(!kept.isNull() && shot() == kept, name);
            pane->setProperty("live", false);
            QTest::mouseMove(window, QPoint(560, 60));
            QTRY_VERIFY(!tip->property("visible").toBool());
        }
        // It leaves at once, or the one of the next button would come without a delay.
        prefer({{"motion", "full"}});
        QTest::mouseMove(window, settled(item("toggleQueue")).center().toPoint());
        QTRY_VERIFY(tip->property("opened").toBool());
        QTest::mouseMove(window, QPoint(560, 60));
        QVERIFY(!tip->property("visible").toBool());
    }

    // A button over a cover is a lens. It shows the cover, blurred, and only under the pointer.
    void lens() {
        if (qgetenv("QT_QUICK_BACKEND") == "software")
            QSKIP("The lens requires a shader backend. Run this slot in a desktop session.");
        open({1440, 900}, true, true);
        visit("albums");
        // Its play button lies over an orange edge on cream.
        QQuickItem *card = nullptr;
        QTRY_VERIFY(card = titled("albumCard", "Rituel"));
        const auto middle = settled(card).center().toPoint();
        QTest::mouseMove(window, QPoint(700, 40));
        QTRY_VERIFY(!item("playShortcut", card));
        const auto shot = [&] {
            const auto grab = card->grabToImage();
            return grab && QTest::qWaitFor([&] { return !grab->image().isNull(); }) ? grab->image()
                                                                                    : QImage();
        };
        QTRY_VERIFY(painted(card));
        const auto bare = shot();
        QTest::mouseMove(window, middle);
        QTRY_VERIFY(item("playShortcut", card));
        auto *button = item("playShortcut", card);
        QVERIFY(button->property("clear").toBool());
        settled(button);
        const auto dressed = shot();
        QVERIFY(!bare.isNull() && !dressed.isNull());
        const auto place = button->mapRectToItem(card, button->boundingRect());
        // A ring of pixels between the icon and the rim: their mean colour, and the sharpest edge
        // between two of them.
        struct Ring {
            QColor mean;
            double edge = 0;
        };
        const auto ring = [&](const QImage &image) {
            QList<QColor> pixels;
            for (int degree = 0; degree < 360; degree += 5) {
                const double angle = qDegreesToRadians(double(degree));
                pixels << image.pixelColor(
                    (place.center() +
                     0.36 * place.width() * QPointF(std::cos(angle), std::sin(angle)))
                        .toPoint());
            }
            Ring found;
            double sum[3] = {};
            for (qsizetype at = 0; at < pixels.size(); ++at) {
                const auto &pixel = pixels[at];
                sum[0] += pixel.red(), sum[1] += pixel.green(), sum[2] += pixel.blue();
                found.edge =
                    std::max(found.edge, apart(pixel, pixels[at ? at - 1 : pixels.size() - 1]));
            }
            const double count = double(pixels.size());
            found.mean =
                QColor(qRound(sum[0] / count), qRound(sum[1] / count), qRound(sum[2] / count));
            return found;
        };
        const auto before = ring(bare), after = ring(dressed);
        const auto seen = QString("%1, %2 and %3, %4")
                              .arg(before.mean.name())
                              .arg(before.edge)
                              .arg(after.mean.name())
                              .arg(after.edge);
        // The glass darkens the picture and softens it, and keeps its colour.
        QVERIFY2(apart(before.mean, after.mean) > 30, qPrintable(seen));
        QVERIFY2(after.mean.hslSaturationF() > 0.3, qPrintable(seen));
        QVERIFY2(after.edge < before.edge / 2, qPrintable(seen));
    }

    // The player shows what passes behind it, in both themes. Without blur it is opaque.
    void player_data() {
        QTest::addColumn<QString>("mode");
        QTest::newRow("dark") << "dark";
        QTest::newRow("light") << "light";
    }
    void player() {
        QFETCH(QString, mode);
        if (qgetenv("QT_QUICK_BACKEND") == "software")
            QSKIP("The glass requires a shader backend. Run this slot in a desktop session.");
        open();
        play(sunset);
        prefer({{"mode", mode}, {"blur", true}});
        QQmlComponent plain(engine.get());
        plain.setData("import QtQuick\nRectangle { anchors.fill: parent; z: 100\n"
                      "property alias split: half.visible\n"
                      "property alias leftColor: half.color\n"
                      "Rectangle { id: half; visible: false; color: \"black\"\n"
                      "width: parent.width / 2; height: parent.height } }",
                      QUrl());
        const std::unique_ptr<QObject> sheet(plain.createWithInitialProperties(
            {{"parent", QVariant::fromValue(item("pageContent"))}}));
        QVERIFY2(sheet, qPrintable(plain.errorString()));
        auto *controls = item("playerControls");
        const auto middle = settled(controls).center();
        controls->setOpacity(0);
        const auto over = [&](const char *behind) {
            sheet->setProperty("color", QColor(behind));
            QTest::qWait(120);
            return window->grabWindow();
        };
        const auto shade = [&](const char *behind, int aside = 0) {
            const auto image = over(behind);
            const auto at = (middle + QPointF(aside, 0)) * image.devicePixelRatio();
            return image.pixelColor(at.toPoint()).lightness();
        };
        QVERIFY(shade("white") > shade("black") + 8);
        // What shows in it lies right behind it.
        sheet->setProperty("split", true);
        QVERIFY(shade("white", 150) > shade("white", -150) + 8);
        if (mode == "light") {
            // Two neighbouring covers must keep their colours through the player. A nearly
            // opaque white card can still pass the black and white checks above.
            sheet->setProperty("leftColor", QColor("#c45132"));
            const auto glass = over("#185699");
            const auto colour = [&](int x) {
                const auto point = (middle + QPointF(x, 0)) * glass.devicePixelRatio();
                return glass.pixelColor(point.toPoint());
            };
            const auto warm = colour(-32), cool = colour(32);
            QVERIFY2(warm.red() - warm.blue() > 55, qPrintable(warm.name()));
            QVERIFY2(cool.blue() - cool.red() > 55, qPrintable(cool.name()));
            // The join between them is blurred, with no sharp edge behind the controls.
            for (int x = -32; x < 32; ++x)
                QVERIFY(apart(colour(x), colour(x + 1)) < 24);
        }
        sheet->setProperty("split", false);
        QCOMPARE(item("playerLens") != nullptr, mode == "light");
        // Dark words need a pale glass, whatever the page shows.
        if (mode == "light") {
            const auto written = words(controls);
            QVERIFY(!written.isEmpty());
            for (const auto *behind : {"white", "black", "yellow", "red", "blue", "#808080"}) {
                const auto image = over(behind);
                for (auto *text : written)
                    QVERIFY2(contrast::lowest(image, settled(text),
                                              text->property("color").value<QColor>()) >= 4.5,
                             qPrintable(text->property("text").toString() + " over " + behind));
            }
        }
        prefer({{"blur", false}});
        QVERIFY(!item("playerLens"));
        QCOMPARE(shade("white"), shade("black"));
    }
};

QTEST_MAIN(GlassTest)
#include "glass.moc"
