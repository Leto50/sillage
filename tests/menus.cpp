#include "fake_provider.h"
#include "settled.h"
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QSettings>
#include <QSignalSpy>
#include <memory>

// Remembers where the user wants to listen.
class Place final : public ProviderSession {
  public:
    QStringList chosen;
    // The user chose this computer before, whether it answers or not.
    bool remembered = false;
    bool local() const override { return remembered; }
    void restore() override { become(Connection::Ready); }
    void become(Connection state) {
        connection = state;
        emit changed();
    }
    void useLocal() override {
        chosen << "this computer";
        emit localStarting();
    }
    void choose(QString id) override {
        chosen << id;
        ProviderSession::choose(id);
    }
};
struct Speakers : FakeProvider {
    Place place;
    // Whether this computer can play too.
    bool here = true;
    Speakers() { hasPanels = hasSearch = selectable = true; }
    ProviderSession &sessionState() override { return place; }
    QSet<Feature> capabilities() const override {
        auto all = FakeProvider::capabilities();
        if (here)
            all.insert(Feature::LocalAudio);
        return all;
    }
    void announce(const QStringList &names) {
        QList<Output> list;
        for (const auto &name : names)
            list << Output{name.toLower(), name, 40};
        emit outputs(list);
    }
};
struct App {
    Speakers source;
    std::unique_ptr<Interface> ui;
    QQmlApplicationEngine engine;
    QQuickWindow *window = nullptr;
    QObject *nav = nullptr, *list = nullptr, *menu = nullptr;

    bool start(const QSize &size = {1440, 900}, bool demo = false) {
        source.defer = true;
        ui = std::make_unique<Interface>(source);
        ui->load(engine, demo);
        if (engine.rootObjects().isEmpty())
            return false;
        window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        if (!window)
            return false;
        window->resize(size);
        // A key sent before the compositor activates the window reaches nothing.
        if (!QTest::qWaitForWindowActive(window))
            return false;
        if (!demo)
            source.place.restore();
        nav = window->findChild<QObject *>("navigation");
        list = window->findChild<QObject *>("outputsMenu");
        menu = window->findChild<QObject *>("mediaMenu");
        return nav && list && menu;
    }
    // What is on screen under this name, popups included.
    QList<QQuickItem *> shown(const QString &name, QQuickItem *from = nullptr) {
        QList<QQuickItem *> items;
        for (auto *item : (from ? from : window->contentItem())->childItems()) {
            if (item->objectName() == name && item->isVisible() && item->height() > 0)
                items << item;
            items << shown(name, item);
        }
        return items;
    }
    QQuickItem *item(const QString &name) { return shown(name).value(0); }
    // The outputs that the list offers, from top to bottom.
    QStringList offered() {
        drawn(window);
        QMap<qreal, QString> rows;
        for (const auto &name : {"localOutput", "output", "noOutput"})
            for (auto *row : shown(name))
                rows.insert(area(row).top(), row->property("text").toString());
        return rows.values();
    }
    QQuickItem *output(const QString &name) {
        for (auto *row : shown("output"))
            if (row->property("text").toString() == name)
                return row;
        return nullptr;
    }
    static QRectF area(QQuickItem *item) { return item->mapRectToScene(item->boundingRect()); }
    static QRectF area(QObject *popup) {
        return {popup->property("x").toReal(), popup->property("y").toReal(),
                popup->property("width").toReal(), popup->property("height").toReal()};
    }
    void point(QQuickItem *item) {
        QVERIFY(item);
        QTest::mouseMove(window, settled(item).center().toPoint());
    }
    void click(QQuickItem *item, Qt::MouseButton button = Qt::LeftButton) {
        point(item);
        QTest::mouseClick(window, button, Qt::NoModifier, area(item).center().toPoint());
    }
    void key(Qt::Key key) { QTest::keyClick(window, key); }
    bool open() const { return list->property("opened").toBool(); }
    bool closed() const { return !list->property("visible").toBool(); }
    void play() {
        QVERIFY(QMetaObject::invokeMethod(
            nav, "play", Q_ARG(QVariant, QVariantMap({{"key", "song"}, {"kind", "track"}})),
            Q_ARG(QVariant, false), Q_ARG(QVariant, QVariant())));
    }
};

class MenusTest final : public QObject {
    Q_OBJECT
  private slots:
    void initTestCase() {
        QCoreApplication::setOrganizationName("Sillage");
        QCoreApplication::setApplicationName("MenusTest");
        QQuickStyle::setStyle("Basic");
        qmlRegisterUncreatableType<Provider>("Sillage", 1, 0, "Source", "Enumerations");
        QSettings().setValue("appearance/animations", false);
    }
    void cleanup() {
        QSettings prefs;
        prefs.remove("appearance");
        prefs.setValue("appearance/animations", false);
    }
    void outputsBesideTheButton_data() {
        QTest::addColumn<QSize>("size");
        for (const auto &size : {QSize(900, 580), QSize(1440, 900), QSize(1892, 1004)})
            QTest::addRow("%dx%d", size.width(), size.height()) << size;
    }
    void outputsBesideTheButton() {
        QFETCH(QSize, size);
        App app;
        QVERIFY(app.start(size));
        for (const auto &[style, position] : {std::pair{"floating", "bottom"}, {"fixed", "top"}}) {
            app.ui->system.setPreference("playerStyle", style);
            app.ui->system.setPreference("playerPosition", position);
            // A few outputs, and more of them than the window can hold.
            for (int count : {2, 40}) {
                QStringList names;
                for (int index = 0; index < count; ++index)
                    names << QString("Room %1").arg(index);
                app.source.announce(names);
                QTRY_VERIFY(app.item("dockOutputs"));
                auto *button = app.item("dockOutputs");
                QVERIFY(!button->property("active").toBool());
                app.click(button);
                QTRY_VERIFY(app.open());
                QVERIFY(button->property("active").toBool());

                const auto place = App::area(app.list), from = App::area(button);
                QVERIFY(QRectF({0, 0}, app.window->size()).contains(place));
                QVERIFY(!place.intersects(from));
                QVERIFY(place.left() <= from.left() && place.right() >= from.right());
                QVERIFY(place.height() >= 42 * 4);

                // The button closes it too.
                app.click(button);
                QTRY_VERIFY(app.closed());
                QTest::qWait(40);
                QVERIFY(app.closed());
                QVERIFY(!button->property("active").toBool());
            }
        }
        QVERIFY(app.source.place.chosen.isEmpty());
    }
    void choosingAnOutput() {
        App app;
        QVERIFY(app.start());
        app.source.announce({"Kitchen", "Studio"});
        app.click(app.item("dockOutputs"));
        QTRY_VERIFY(app.open());
        QCOMPARE(app.offered(), QStringList({"This computer", "Kitchen", "Studio"}));
        // Outputs come and go while the list is open.
        app.source.announce({"Kitchen", "Studio", "Bedroom"});
        QTRY_COMPARE(app.offered(), QStringList({"This computer", "Kitchen", "Studio", "Bedroom"}));
        app.source.announce({"Kitchen", "Studio"});
        QTRY_COMPARE(app.offered(), QStringList({"This computer", "Kitchen", "Studio"}));

        app.click(app.output("Studio"));
        QTRY_VERIFY(app.closed());
        QCOMPARE(app.source.place.chosen, QStringList({"studio"}));

        app.click(app.item("dockOutputs"));
        QTRY_VERIFY(app.open());
        QVERIFY(app.output("Studio")->property("on").toBool());
        QVERIFY(!app.output("Kitchen")->property("on").toBool());
        auto *here = app.item("localOutput");
        QVERIFY(!here->property("on").toBool());
        app.click(here);
        QTRY_VERIFY(app.closed());
        QCOMPARE(app.source.place.chosen, QStringList({"studio", "this computer"}));

        app.click(app.item("dockOutputs"));
        QTRY_VERIFY(app.open());
        here = app.item("localOutput");
        QCOMPARE(here->property("note").toString(), "Connecting…");
        emit app.source.place.localResolved("laptop");
        app.source.announce({"Kitchen", "Laptop", "Studio"});
        QTRY_VERIFY(here->property("on").toBool());
        QVERIFY(here->property("note").toString().isEmpty());
        // This computer has its own line.
        QTRY_COMPARE(app.offered(), QStringList({"This computer", "Kitchen", "Studio"}));

        // A lost source has nothing to choose from.
        app.source.place.become(Connection::Offline);
        QTRY_VERIFY(app.closed());
    }
    void outputsWithTheKeyboard() {
        App app;
        QVERIFY(app.start());
        app.source.announce({"Kitchen", "Studio"});
        auto *button = app.item("dockOutputs");
        QVERIFY(button);
        button->forceActiveFocus(Qt::TabFocusReason);
        app.key(Qt::Key_Space);
        QTRY_VERIFY(app.open());
        app.key(Qt::Key_Down);
        QTRY_VERIFY(app.item("localOutput")->property("lit").toBool());
        app.key(Qt::Key_Down);
        QTRY_VERIFY(app.output("Kitchen")->property("lit").toBool());
        QVERIFY(!app.item("localOutput")->property("lit").toBool());
        app.key(Qt::Key_Return);
        QTRY_VERIFY(app.closed());
        QCOMPARE(app.source.place.chosen, QStringList({"kitchen"}));
        QTRY_VERIFY(button->hasActiveFocus());

        app.key(Qt::Key_Return);
        QTRY_VERIFY(app.open());
        app.key(Qt::Key_Escape);
        QTRY_VERIFY(app.closed());
        QTRY_VERIFY(button->hasActiveFocus());
        QCOMPARE(app.source.place.chosen.size(), 1);
    }
    void noOutput() {
        App app;
        app.source.here = false;
        QVERIFY(app.start());
        app.click(app.item("dockOutputs"));
        QTRY_VERIFY(app.open());
        QCOMPARE(app.offered(), QStringList({"No audio output available"}));
        auto *none = app.item("noOutput");
        QVERIFY(!none->isEnabled());
        app.click(none);
        QTest::qWait(40);
        QVERIFY(app.open());
        app.source.announce({"Kitchen"});
        QTRY_COMPARE(app.offered(), QStringList({"Kitchen"}));
        app.click(app.item("outputSettings"));
        QTRY_VERIFY(app.closed());
        QCOMPARE(app.nav->property("page").toString(), "settings");
        // They are among those of the source.
        QTRY_VERIFY(app.item("settings-source"));
        QVERIFY(app.item("settings-source")->property("active").toBool());
    }
    void playingAsksForAnOutput() {
        App app;
        QVERIFY(app.start());
        app.source.announce({"Kitchen"});
        app.play();
        QTRY_VERIFY(app.open());
        QVERIFY(app.source.played.isEmpty());
        QCOMPARE(app.list->property("button").value<QQuickItem *>(), app.item("dockOutputs"));
        // The right panel keeps the queue. It has no list of outputs of its own.
        QVERIFY(!app.nav->property("panel").toBool());
        app.key(Qt::Key_Escape);
        QTRY_VERIFY(app.closed());

        Timeline now;
        now.state = Transport::Playing;
        now.current = {"t", "Song", "Artist", "", "track", 60};
        emit app.source.timeline(now);
        QVERIFY(QMetaObject::invokeMethod(app.window, "enterImmersive"));
        QTRY_VERIFY(app.window->property("immersive").toBool());
        const QRectF screen({0, 0}, app.window->size());
        QTRY_VERIFY(app.item("immersiveOutputs"));
        QTRY_VERIFY(screen.contains(App::area(app.item("immersiveOutputs"))));
        app.play();
        QTRY_VERIFY(app.open());
        QCOMPARE(app.list->property("button").value<QQuickItem *>(), app.item("immersiveOutputs"));
        QVERIFY2(screen.contains(App::area(app.list)),
                 qPrintable(QDebug::toString(App::area(app.list)) + QDebug::toString(screen) +
                            QDebug::toString(App::area(app.item("immersiveOutputs")))));
        QVERIFY(app.source.played.isEmpty());
        app.click(app.output("Kitchen"));
        QTRY_VERIFY(app.closed());
        QCOMPARE(app.source.place.chosen, QStringList({"kitchen"}));
        QVERIFY(app.window->property("immersive").toBool());
        // The song that waited for it plays.
        QCOMPARE(app.source.played, "song");
        QCOMPARE(app.source.plays, 1);

        // The settings are in the window.
        app.click(app.item("immersiveOutputs"));
        QTRY_VERIFY(app.open());
        app.click(app.item("outputSettings"));
        QTRY_VERIFY(!app.window->property("immersive").toBool());
        QCOMPARE(app.nav->property("page").toString(), "settings");
    }
    void onlyTheLastSongWaits_data() {
        QTest::addColumn<bool>("animated");
        QTest::newRow("still") << false;
        QTest::newRow("animated") << true;
    }
    void onlyTheLastSongWaits() {
        QFETCH(bool, animated);
        QSettings().setValue("appearance/animations", animated);
        App app;
        QVERIFY(app.start());
        app.source.announce({"Kitchen", "Studio"});
        // Closing the list without a choice gives the song up.
        app.play();
        QTRY_VERIFY(app.open());
        app.key(Qt::Key_Escape);
        QTRY_VERIFY(app.closed());
        app.click(app.item("dockOutputs"));
        QTRY_VERIFY(app.open());
        app.click(app.output("Kitchen"));
        QTRY_VERIFY(app.closed());
        QCOMPARE(app.source.place.chosen, QStringList({"kitchen"}));
        QCOMPARE(app.source.plays, 0);

        // This computer needs some time to start. The song plays once it is ready.
        app.source.announce({"Studio"});
        app.play();
        QTRY_VERIFY(app.open());
        app.click(app.item("localOutput"));
        QTRY_VERIFY(app.closed());
        QCOMPARE(app.source.place.chosen.last(), "this computer");
        QCOMPARE(app.source.plays, 0);
        QVERIFY(app.ui->playback.state().value("pending").toBool());
        emit app.source.place.localResolved("laptop");
        app.source.announce({"Laptop", "Studio"});
        QCOMPARE(app.source.played, "song");
        QCOMPARE(app.source.plays, 1);

        // It can be chosen again when it did not answer the first time.
        emit app.source.place.localStopped();
        app.source.place.remembered = true;
        app.source.place.become(Connection::Ready);
        app.source.place.chosen.clear();
        app.play();
        QTRY_VERIFY(app.open());
        QCOMPARE(app.item("localOutput")->property("note").toString(), "Unavailable");
        app.click(app.item("localOutput"));
        QTRY_VERIFY(app.closed());
        QCOMPARE(app.source.place.chosen, QStringList{"this computer"});
        QCOMPARE(app.source.plays, 1);
        QVERIFY(app.ui->playback.state().value("pending").toBool());
    }
    // A double click is one choice, although the closing list still takes the second click.
    void doubleClickOnAnOutput() {
        QSettings().setValue("appearance/animations", true);
        App app;
        QVERIFY(app.start());
        app.source.announce({"Kitchen"});
        app.play();
        QTRY_VERIFY(app.open());
        const auto place = settled(app.output("Kitchen")).center().toPoint();
        QTest::mouseMove(app.window, place);
        QTest::mouseDClick(app.window, Qt::LeftButton, Qt::NoModifier, place);
        QTRY_VERIFY(app.closed());
        QCOMPARE(app.source.played, "song");
        QCOMPARE(app.source.plays, 1);
    }
    void demoOutputs() {
        App app;
        QVERIFY(app.start({1440, 900}, true));
        app.click(app.item("dockOutputs"));
        QTRY_VERIFY(app.open());
        // The demo has no audio to set up.
        QVERIFY(!app.item("outputSettings"));
        QVERIFY(app.item("localOutput")->property("on").toBool());
        const auto rows = app.shown("output");
        QVERIFY(rows.size() > 1);
        const auto name = rows.last()->property("text").toString();
        app.click(rows.last());
        QTRY_VERIFY(app.closed());
        app.click(app.item("dockOutputs"));
        QTRY_VERIFY(app.open());
        QVERIFY(app.output(name)->property("on").toBool());
        QVERIFY(!app.item("localOutput")->property("on").toBool());
        QVERIFY(app.source.place.chosen.isEmpty());
    }
    void menuUnderItsSubject() {
        App app;
        QVERIFY(app.start());
        QVERIFY(QMetaObject::invokeMethod(app.nav, "visit", Q_ARG(QVariant, "tracks"),
                                          Q_ARG(QVariant, QVariantMap()), Q_ARG(QVariant, "")));
        QTRY_VERIFY(app.source.history.contains(Section::Tracks));
        QList<Media> songs;
        for (const auto &name : {"One", "Two", "Three"})
            songs << Media{name, name, "Artist", "", "track", 60};
        app.source.answer(Section::Tracks, songs);
        QTRY_COMPARE(app.shown("mediaRow").size(), 3);
        auto *row = app.shown("mediaRow").at(1);
        const auto lit = [&] {
            int found = 0;
            for (int index = 0; index < app.menu->property("count").toInt(); ++index) {
                QQuickItem *choice = nullptr;
                QMetaObject::invokeMethod(app.menu, "itemAt", Q_RETURN_ARG(QQuickItem *, choice),
                                          Q_ARG(int, index));
                found += choice && choice->isVisible() && choice->property("lit").toBool();
            }
            return found;
        };
        // Nothing stands out before the pointer reaches it.
        app.click(row, Qt::RightButton);
        QTRY_VERIFY(app.menu->property("opened").toBool());
        QVERIFY(app.item("menuSubject"));
        QCOMPARE(lit(), 0);
        QTest::keyClick(app.window, Qt::Key_Down);
        QTRY_COMPARE(lit(), 1);
        app.key(Qt::Key_Escape);
        QTRY_VERIFY(!app.menu->property("visible").toBool());

        // The keyboard needs to see where it starts.
        QTest::mouseMove(app.window, {4, 4});
        row->forceActiveFocus(Qt::TabFocusReason);
        app.key(Qt::Key_Menu);
        QTRY_VERIFY(app.menu->property("opened").toBool());
        QTRY_COMPARE(lit(), 1);
    }
};
QTEST_MAIN(MenusTest)
#include "menus.moc"
