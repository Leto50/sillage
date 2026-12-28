#pragma once
#include "fake_provider.h"
#include "settled.h"
#include <QQmlIncubationController>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QSettings>
#include <functional>
#include <memory>

// The whole window with a scripted source and one output, and what a user does in it.
struct Shell {
    std::unique_ptr<FakeProvider> source;
    std::unique_ptr<Interface> ui;
    std::unique_ptr<QQmlApplicationEngine> engine;
    QQuickWindow *window = nullptr;
    QObject *nav = nullptr;
    Output speaker{"speaker", "Speaker", 50, true, {}};
    // Changes what the source can do before the window asks.
    std::function<void(FakeProvider &)> limits;

    // Without a chosen output, the user still has to pick one. The demo has no source.
    void open(const QSize &size = {1440, 900}, bool chosen = true, bool demo = false) {
        source = std::make_unique<FakeProvider>();
        source->defer = source->hasPanels = source->hasSearch = source->selectable = true;
        source->hasLyrics = source->hasVolume = source->hasPlaylists = true;
        source->hasShuffling = source->hasRepeating = true;
        if (limits)
            limits(*source);
        ui = std::make_unique<Interface>(*source);
        ui->system.setPreference("motion", "off");
        engine = std::make_unique<QQmlApplicationEngine>();
        ui->load(*engine, demo);
        QVERIFY(!engine->rootObjects().isEmpty());
        window = qobject_cast<QQuickWindow *>(engine->rootObjects().first());
        QVERIFY(window && resized(window, size) && focused(window));
        nav = window->findChild<QObject *>("navigation");
        QVERIFY(nav);
        if (demo)
            return;
        ui->session.restore();
        emit source->outputs({speaker});
        if (chosen)
            emit source->session.outputRequested("speaker");
    }
    // Delegates belong to the visual tree, not to the object tree.
    QQuickItem *item(const QString &name, QQuickItem *from = nullptr) {
        for (auto *child : (from ? from : window->contentItem())->childItems()) {
            if (!child->isVisible())
                continue;
            if (child->objectName() == name && child->height() > 0)
                return child;
            if (auto *match = item(name, child))
                return match;
        }
        return nullptr;
    }
    static QRectF area(QQuickItem *item) { return item->mapRectToScene(item->boundingRect()); }
    void click(QQuickItem *target, Qt::MouseButton button = Qt::LeftButton) {
        QVERIFY(target);
        clickAt(settled(target).center(), button);
    }
    // The answer to a click comes after everything that it does.
    void clickAt(const QPointF &place, Qt::MouseButton button = Qt::LeftButton) {
        QTest::mouseClick(window, button, Qt::NoModifier, place.toPoint());
        QCoreApplication::processEvents();
    }
    void key(Qt::Key key, Qt::KeyboardModifiers modifiers = {}) {
        QTest::keyClick(window, key, modifiers);
        QCoreApplication::processEvents();
    }
    // The key is still down, so the desktop repeats it.
    void hold(Qt::Key key, Qt::KeyboardModifiers modifiers = {}) {
        for (const bool press : {false, true})
            QTest::simulateEvent(window, press, key, modifiers, {}, true);
        QCoreApplication::processEvents();
    }
    bool menuOpen() const { return window->property("menuOpen").toBool(); }
    void visit(const QString &page, const QVariantMap &detail = {}) {
        QTRY_COMPARE(engine->incubationController()->incubatingObjectCount(), 0);
        QVERIFY(QMetaObject::invokeMethod(nav, "visit", Q_ARG(QVariant, page),
                                          Q_ARG(QVariant, detail), Q_ARG(QVariant, "")));
    }
    // Opens the songs of an album, with one of them playing.
    void album(int count = 8) {
        const Media record{"record", "Record", "Artist", "", "album"};
        QList<Media> songs;
        for (int i = 0; i < count; ++i)
            songs.append({"song-" + QString::number(i), "Song", "Artist", "", "track", 60});
        visit("detail", record.view());
        QTRY_VERIFY(source->history.contains(Section::Detail));
        source->answer(Section::Detail, songs);
        Timeline now;
        now.state = Transport::Playing;
        now.current = songs.first();
        now.current.artists = {{"artist", "Artist", "artist"}};
        now.origin = record;
        emit source->timeline(now);
        QTRY_VERIFY(item("mediaRow"));
    }
    // Presses Tab until this control has the outline.
    bool reach(const QString &name) {
        for (int press = 0; press < 60; ++press) {
            key(Qt::Key_Tab);
            auto *focus = window->activeFocusItem();
            if (focus && focus->objectName() == name)
                return focus->property("visualFocus").toBool();
        }
        return false;
    }
    int toggles() const { return int(source->actions.count(Action::Toggle)); }
    // Nothing keeps the focus, so nothing has an outline and Space plays or pauses.
    bool free() {
        auto *focus = window->activeFocusItem();
        if (focus != window->contentItem() && focus != window->findChild<QQuickItem *>("stage"))
            return false;
        const int before = toggles();
        key(Qt::Key_Space);
        return toggles() == before + 1;
    }

    // Rows for what has to work with and without motion.
    static void motions() {
        QTest::addColumn<QString>("motion");
        QTest::newRow("still") << "off";
        QTest::newRow("moving") << "full";
    }
    static void prepare(const QString &name) {
        QCoreApplication::setOrganizationName("SillageTests");
        QCoreApplication::setApplicationName(name);
        QQuickStyle::setStyle("Basic");
        qmlRegisterUncreatableType<Provider>("Sillage", 1, 0, "Source", "Enumerations");
    }
    void close() {
        engine.reset();
        ui.reset();
        source.reset();
        window = nullptr;
        QSettings().clear();
    }
};
