#include "fake_provider.h"
#include "settled.h"
#include <QPointer>
#include <QQmlApplicationEngine>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QSettings>
#include <QSignalSpy>

// Reordering in the side panel and the fullscreen queue, with the pointer, the keyboard and the
// menu.
class QueueUiTests : public QObject {
    Q_OBJECT
    struct Stage {
        FakeProvider source;
        std::unique_ptr<Interface> ui;
        QQmlApplicationEngine engine;
        QQuickWindow *window = nullptr;
        QObject *nav = nullptr;
        QPointer<QQuickItem> list, mover;
        QStringList ids;
        bool immersive = false;

        bool open(bool fullscreen, int count, const QString &motion, QSize size, bool demo = false,
                  bool reorders = true, QVariantMap looks = {}) {
            immersive = fullscreen;
            source.hasPanels = source.selectable = source.hasRemoval = true;
            source.hasReordering = reorders;
            ui = std::make_unique<Interface>(source);
            ui->system.setPreference("motion", motion);
            for (auto look = looks.cbegin(); look != looks.cend(); ++look)
                ui->system.setPreference(look.key(), look.value());
            ui->load(engine, demo);
            if (engine.rootObjects().isEmpty())
                return false;
            window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
            if (!window || !focused(window))
                return false;
            window->resize(size);
            if (!demo) {
                ui->session.restore();
                emit source.outputs({{"speaker", "Speaker", 50, true}});
                emit source.session.outputRequested("speaker");
                for (int at = 0; at < count; ++at)
                    ids << QString::number(at);
                report();
            }
            nav = window->findChild<QObject *>("navigation");
            if (fullscreen) {
                QTest::keyClick(window, Qt::Key_F11);
                if (!QTest::qWaitFor([&] { return child("immersiveQueueButton"); }))
                    return false;
                window->showNormal();
                if (!resized(window, size))
                    return false;
                QMetaObject::invokeMethod(child("immersiveQueueButton"), "clicked");
                if (!QTest::qWaitFor([&] { return child("immersiveQueueList"); }))
                    return false;
            } else {
                QMetaObject::invokeMethod(nav, "showQueue");
            }
            list = child(fullscreen ? "immersiveQueueList" : "queueList");
            mover = child(fullscreen ? "immersiveQueueMover" : "queueMover");
            QTest::mouseMove(window, {5, 5});
            return list && mover && QTest::qWaitFor([&] {
                       return list->width() > 200 && list->height() > 100 && slot(first() + 2);
                   }) &&
                   (QTest::qWait(motion == "off" ? 60 : 900), true);
        }
        QQuickItem *child(const char *name) { return window->findChild<QQuickItem *>(name); }
        // Reports the queue as the source holds it. The first entry plays.
        void report(int current = 0) {
            Timeline playing;
            playing.state = Transport::Playing;
            playing.index = current;
            playing.current = media(current);
            emit source.timeline(playing);
            QList<QueueItem> rows;
            for (int at = 0; at < ids.size(); ++at) {
                QueueItem row{media(at), at, ids[at], "speaker", "q", at > current};
                row.movable = at > current;
                rows << row;
            }
            emit source.queued(rows);
        }
        Media media(int at) const {
            Media track{"track-" + ids[at], "Track " + ids[at], "Artist", "", "track", 100};
            track.artists = {{"artist", "Artist", "artist"}};
            track.album = {"album", "Album", "album"};
            return track;
        }
        // Row of the first upcoming entry in the list of this view.
        int first() const { return immersive ? nav->property("currentEntry").toInt() + 1 : 0; }
        QQuickItem *slot(int at) const {
            QQuickItem *item = nullptr;
            QMetaObject::invokeMethod(list, "itemAtIndex", Q_RETURN_ARG(QQuickItem *, item),
                                      Q_ARG(int, at));
            return item;
        }
        QQuickItem *row(int at) const {
            const auto item = slot(at);
            return item ? item->property("target").value<QQuickItem *>() : nullptr;
        }
        // What a row shows under this name. Links come from a repeater, which does not own them.
        static QQuickItem *part(QQuickItem *row, const QString &name) {
            for (auto *child : row->childItems()) {
                if (!child->isVisible())
                    continue;
                if (child->objectName() == name)
                    return child;
                if (auto *match = part(child, name))
                    return match;
            }
            return nullptr;
        }
        // Where the row is on the screen, with the gap that it makes.
        qreal top(int at) const { return row(at)->mapToItem(list, QPointF()).y(); }
        QPoint spot(int at, qreal x = 0.75) const {
            const auto item = row(at);
            return item->mapToScene({item->width() * x, item->height() / 2}).toPoint();
        }
        QString id(int at) const {
            QString found;
            const auto model = list->property("model");
            if (auto *rows = model.value<Catalog *>())
                return rows->at(at)["id"].toString();
            const auto rows = model.value<QJSValue>();
            return rows.property(at).property("id").toString();
        }
        QStringList order(int count) const {
            QStringList found;
            for (int at = 0; at < count; ++at)
                found << id(first() + at);
            return found;
        }
        bool dragging() const { return mover->property("dragging").toBool(); }
        void press(QPoint at) {
            QTest::mouseMove(window, at);
            QTest::mousePress(window, Qt::LeftButton, Qt::NoModifier, at);
        }
        void slideTo(QPoint from, QPoint to, int steps = 8) {
            for (int step = 1; step <= steps; ++step) {
                QTest::mouseMove(window, from + (to - from) * step / steps);
                QTest::qWait(4);
            }
        }
        void let(QPoint at) { QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier, at); }
    };
    static void views() {
        QTest::addColumn<bool>("fullscreen");
        QTest::addColumn<QString>("motion");
        QTest::addColumn<QSize>("size");
        QTest::newRow("panel") << false << "off" << QSize(1280, 800);
        QTest::newRow("panel with motion") << false << "full" << QSize(1280, 800);
        QTest::newRow("panel over the page") << false << "off" << QSize(900, 600);
        QTest::newRow("fullscreen") << true << "off" << QSize(1280, 800);
        QTest::newRow("fullscreen with motion") << true << "full" << QSize(1280, 800);
        QTest::newRow("fullscreen upright") << true << "off" << QSize(760, 1300);
    }

  private slots:
    void initTestCase() {
        QCoreApplication::setOrganizationName("Sillage");
        QCoreApplication::setApplicationName("queue_ui_test");
        QQuickStyle::setStyle("Basic");
        qmlRegisterUncreatableType<Provider>("Sillage", 1, 0, "Source", "Interface");
    }
    void init() { QSettings().clear(); }
    void cleanupTestCase() { QSettings().clear(); }

    void drag_data() { views(); }
    void drag() {
        QFETCH(bool, fullscreen);
        QFETCH(QString, motion);
        QFETCH(QSize, size);
        Stage s;
        QVERIFY(s.open(fullscreen, 8, motion, size));
        const int a = s.first();
        QCOMPARE(s.order(3), (QStringList{"1", "2", "3"}));
        const auto rests = QList<qreal>{s.top(a), s.top(a + 1), s.top(a + 2)};
        const auto scroll = s.list->property("contentY").toReal();
        const auto from = s.spot(a), to = s.spot(a + 2) + QPoint(0, 4);
        s.press(from);
        s.slideTo(from, to);
        QVERIFY(s.dragging());
        // Both rows make room. The list itself does not change, and nothing is sent.
        const auto height = s.mover->property("rowHeight").toReal();
        QTRY_COMPARE(s.top(a + 1), rests[1] - height);
        QTRY_COMPARE(s.top(a + 2), rests[2] - height);
        QCOMPARE(s.row(a)->opacity(), 0);
        QVERIFY(
            s.child("queueHeld") &&
            s.mover->findChild<QQuickItem *>("queueHeld")->property("item").value<QQuickItem *>());
        QCOMPARE(s.order(3), (QStringList{"1", "2", "3"}));
        QVERIFY(s.source.moves.isEmpty());
        s.let(to);
        QVERIFY(!s.dragging());
        QCOMPARE(s.order(4), (QStringList{"2", "3", "1", "4"}));
        QCOMPARE(s.source.moves, (QList<QueueMove>{{{"speaker", "q", "1"}, "3", "4"}}));
        // Nothing jumps when the list takes over.
        QCOMPARE(s.top(a), rests[0]);
        QCOMPARE(s.top(a + 1), rests[1]);
        QCOMPARE(s.list->property("contentY").toReal(), scroll);
        QTRY_COMPARE(s.row(a + 2)->opacity() > 0.5, true);
        QTRY_COMPARE(s.top(a + 2), rests[2]);
        // The drag never plays, opens or removes anything.
        QVERIFY(s.source.actions.isEmpty() && s.source.played.isEmpty());

        // The source refuses: the rows go back.
        emit s.source.queueMoveFailed(s.source.moving);
        QCOMPARE(s.order(4), (QStringList{"1", "2", "3", "4"}));
        // Up again, dropped on the first place.
        QTest::qWait(motion == "off" ? 50 : 400);
        const auto low = s.spot(a + 2), high = s.spot(a) - QPoint(0, 6);
        s.press(low);
        s.slideTo(low, high);
        s.let(high);
        QCOMPARE(s.order(3), (QStringList{"3", "1", "2"}));
        QCOMPARE(s.source.moves.last(), (QueueMove{{"speaker", "q", "3"}, "0", "1"}));
        // A click still plays.
        emit s.source.queueMoved(s.source.moving);
        QTest::qWait(motion == "off" ? 50 : 400);
        QTest::mouseClick(s.window, Qt::LeftButton, Qt::NoModifier, s.spot(a + 1));
        QCOMPARE(s.source.actions.size(), 1);
    }
    // What a row already offers keeps working where rows can be dragged.
    void clicks_data() {
        QTest::addColumn<bool>("fullscreen");
        QTest::newRow("panel") << false;
        QTest::newRow("fullscreen") << true;
    }
    void clicks() {
        QFETCH(bool, fullscreen);
        Stage s;
        QVERIFY(s.open(fullscreen, 6, "off", {1280, 800}));
        const int a = s.first();
        const auto click = [&](const char *name) {
            QTest::mouseMove(s.window, s.spot(a + 1));
            QTest::qWait(30);
            const auto *part = Stage::part(s.row(a + 1), name);
            if (!part)
                return false;
            const auto at = part->mapToScene({part->width() / 2, part->height() / 2}).toPoint();
            QTest::mouseMove(s.window, at);
            QTest::mouseClick(s.window, Qt::LeftButton, Qt::NoModifier, at);
            return true;
        };
        QTest::mouseClick(s.window, Qt::LeftButton, Qt::NoModifier, s.spot(a + 1));
        QCOMPARE(s.source.actions, (QList<Action>{Action::Jump}));
        // The list scrolls again after a press.
        QVERIFY(s.list->property("interactive").toBool());
        QVERIFY(click("trackPlayShortcut"));
        QCOMPARE(s.source.actions.size(), 2);
        QVERIFY(click("removeUpcoming"));
        QCOMPARE(s.source.removals, (QList<QueueOccurrence>{{"speaker", "q", "2"}}));
        // The handle alone does nothing.
        QVERIFY(click("queueGrip"));
        QCOMPARE(s.source.actions.size(), 2);
        // A drag may start on a link, which does not open then.
        auto *link = Stage::part(s.row(a), "mediaCredit");
        QVERIFY(link);
        const auto from = link->mapToScene({8, link->height() / 2}).toPoint();
        const auto page = s.nav->property("page");
        s.press(from);
        s.slideTo(from, from + QPoint(0, s.mover->property("rowHeight").toInt()));
        QVERIFY(s.dragging());
        s.let(from + QPoint(0, s.mover->property("rowHeight").toInt()));
        QCOMPARE(s.order(3), (QStringList{"2", "1", "3"}));
        QCOMPARE(s.nav->property("page"), page);
        QCOMPARE(s.source.moves.size(), 1);
        QVERIFY(s.list->property("interactive").toBool());
        QVERIFY(click("mediaCredit"));
        QTRY_VERIFY(s.nav->property("page") != page);
        QCOMPARE(s.source.actions.size(), 2);
        QCOMPARE(s.source.moves.size(), 1);
    }
    void cancel_data() {
        QTest::addColumn<QString>("how");
        for (const auto *how : {"escape", "beside", "back", "gone", "playing", "offline", "closed"})
            for (const bool fullscreen : {false, true})
                QTest::addRow("%s %s", how, fullscreen ? "fullscreen" : "panel") << how;
    }
    void cancel() {
        QFETCH(QString, how);
        const bool fullscreen = QString(QTest::currentDataTag()).endsWith("fullscreen");
        Stage s;
        QVERIFY(s.open(fullscreen, 8, "off", {1280, 800}));
        const int a = s.first();
        auto order = s.order(5);
        const auto from = s.spot(a);
        auto to = s.spot(a + 2);
        s.press(from);
        s.slideTo(from, to);
        QVERIFY(s.dragging());
        if (how == "escape") {
            QTest::keyClick(s.window, Qt::Key_Escape);
            QVERIFY(!s.dragging());
            // Escape belongs to the drag. The view stays open.
            QVERIFY(s.list->isVisible());
            QCOMPARE(s.window->property("immersive").toBool(), fullscreen);
        } else if (how == "beside") {
            s.slideTo(to, to = {20, to.y()});
            QVERIFY(s.dragging());
        } else if (how == "back") {
            s.slideTo(to, to = from);
        } else if (how == "gone") {
            s.ids.removeOne("1");
            s.report();
            order = QStringList{"2", "3", "4", "5", "6"};
            QVERIFY(!s.dragging());
        } else if (how == "playing") {
            s.report(1);
            order = QStringList{"2", "3", "4", "5", "6"};
            QVERIFY(!s.dragging());
        } else if (how == "offline") {
            s.source.session.connection = Connection::Offline;
            emit s.source.session.changed();
            QTRY_VERIFY(!s.nav->property("mover").value<QQuickItem *>());
            order.clear();
        } else if (how == "closed") {
            if (fullscreen)
                QTest::keyClick(s.window, Qt::Key_F11);
            else
                s.nav->setProperty("panel", false);
            QTRY_VERIFY(!s.nav->property("mover").value<QQuickItem *>());
        }
        s.let(to);
        QTest::qWait(30);
        QVERIFY(s.source.moves.isEmpty());
        QVERIFY(s.source.actions.isEmpty() && s.source.played.isEmpty());
        if (how == "closed" || order.isEmpty())
            return;
        QCOMPARE(s.order(5), order);
        for (int at = s.first(); at < s.first() + 3; ++at) {
            QVERIFY(s.row(at)->opacity() > 0.5);
            QCOMPARE(s.slot(at)->property("slide").value<QObject *>()->property("y").toReal(), 0);
        }
    }
    void concurrentUpdate() {
        Stage s;
        QVERIFY(s.open(false, 8, "off", {1280, 800}));
        const auto from = s.spot(0), to = s.spot(2);
        s.press(from);
        s.slideTo(from, to);
        // Another client removes an entry above the place, and the current track ends.
        s.ids.removeOne("2");
        s.report();
        QVERIFY(s.dragging());
        QCOMPARE(s.order(3), (QStringList{"1", "3", "4"}));
        s.let(to);
        QCOMPARE(s.order(4), (QStringList{"3", "4", "1", "5"}));
        QCOMPARE(s.source.moves, (QList<QueueMove>{{{"speaker", "q", "1"}, "4", "5"}}));
    }
    void autoscroll_data() {
        QTest::addColumn<bool>("fullscreen");
        QTest::newRow("panel") << false;
        QTest::newRow("fullscreen") << true;
    }
    void autoscroll() {
        QFETCH(bool, fullscreen);
        Stage s;
        QVERIFY(s.open(fullscreen, 60, "off", {1280, 800}));
        const auto start = s.list->property("contentY").toReal();
        const auto from = s.spot(s.first());
        const auto bottom =
            s.list->mapToScene({s.list->width() * 0.75, s.list->height() - 2}).toPoint();
        const auto above = s.list->mapToScene({s.list->width() * 0.75, 2}).toPoint();
        s.press(from);
        s.slideTo(from, bottom);
        // The list goes on while the pointer rests at its edge, far past the original row.
        QTRY_VERIFY_WITH_TIMEOUT(s.mover->property("to").toInt() > 25, 8000);
        QVERIFY(s.dragging());
        QVERIFY(s.source.moves.isEmpty());
        s.slideTo(bottom, s.list->mapToScene(s.list->boundingRect().center()).toPoint());
        const auto held = s.list->property("contentY").toReal();
        QTest::qWait(60);
        QCOMPARE(s.list->property("contentY").toReal(), held);
        const auto middle = s.list->mapToScene(s.list->boundingRect().center()).toPoint();
        const int to = s.mover->property("to").toInt();
        const auto neighbour = s.top(to + 1);
        s.let(middle);
        QCOMPARE(s.id(to), "1");
        QCOMPARE(s.source.moves.size(), 1);
        // The neighbours stay where they are on the screen.
        QCOMPARE(s.top(to + 1), neighbour);
        emit s.source.queueMoved(s.source.moving);
        s.ids.move(1, to + (fullscreen ? 0 : 1));
        s.report();
        QCOMPARE(s.top(to + 1), neighbour);
        // Back to the top, where the list stops at the first upcoming entries.
        const auto again = s.spot(to);
        s.press(again);
        s.slideTo(again, above);
        QTRY_COMPARE_WITH_TIMEOUT(s.mover->property("to").toInt(), s.first(), 8000);
        QTRY_COMPARE(s.list->property("contentY").toReal() - s.list->property("originY").toReal(),
                     start);
        s.let(above);
        QCOMPARE(s.order(3), (QStringList{"1", "2", "3"}));
    }
    void keyboard_data() { views(); }
    void keyboard() {
        QFETCH(bool, fullscreen);
        QFETCH(QString, motion);
        QFETCH(QSize, size);
        Stage s;
        QVERIFY(s.open(fullscreen, 6, motion, size));
        const int a = s.first();
        s.row(a)->forceActiveFocus(Qt::TabFocusReason);
        const auto step = [&](Qt::Key key) { QTest::keyClick(s.window, key, Qt::AltModifier); };
        step(Qt::Key_Down);
        QCOMPARE(s.order(3), (QStringList{"2", "1", "3"}));
        // The focus goes with the entry, so the next step moves it again.
        QCOMPARE(s.window->activeFocusItem(), s.row(a + 1));
        step(Qt::Key_Down);
        step(Qt::Key_Down);
        QCOMPARE(s.order(4), (QStringList{"2", "3", "4", "1"}));
        // One request at a time, then one for the rest of the way.
        QCOMPARE(s.source.moves.size(), 1);
        emit s.source.queueMoved(s.source.moving);
        QCOMPARE(s.source.moves.size(), 2);
        QCOMPARE(s.source.moves.last(), (QueueMove{{"speaker", "q", "1"}, "4", "5"}));
        emit s.source.queueMoved(s.source.moving);
        step(Qt::Key_Up);
        QCOMPARE(s.order(4), (QStringList{"2", "3", "1", "4"}));
        emit s.source.queueMoved(s.source.moving);
        // Nothing moves before the first upcoming entry.
        step(Qt::Key_Up);
        step(Qt::Key_Up);
        step(Qt::Key_Up);
        QCOMPARE(s.order(3), (QStringList{"1", "2", "3"}));
        QTRY_COMPARE(s.slot(a)->property("slide").value<QObject *>()->property("y").toReal(), 0);
        QCOMPARE(s.window->activeFocusItem(), s.row(a));
        QVERIFY(s.source.actions.isEmpty());
    }
    void menu() {
        Stage s;
        QVERIFY(s.open(false, 4, "off", {1280, 800}));
        auto *menu = s.window->findChild<QObject *>("mediaMenu");
        const auto choice = [&](const char *name) { return menu->findChild<QQuickItem *>(name); };
        const auto open = [&](int at) {
            QTest::mouseClick(s.window, Qt::RightButton, Qt::NoModifier, s.spot(at));
            return QTest::qWaitFor([&] { return menu->property("opened").toBool(); });
        };
        QVERIFY(open(0));
        QVERIFY(choice("moveUpChoice")->isVisible() && !choice("moveUpChoice")->isEnabled());
        QVERIFY(choice("moveDownChoice")->isEnabled());
        // The entries take their places with the next frames.
        QTRY_VERIFY(choice("moveDownChoice")->y() > choice("moveUpChoice")->y());
        QTest::qWait(60);
        QTest::mouseClick(s.window, Qt::LeftButton, Qt::NoModifier,
                          choice("moveDownChoice")->mapToScene({20, 8}).toPoint());
        QTRY_COMPARE(s.order(3), (QStringList{"2", "1", "3"}));
        QCOMPARE(s.source.moves, (QList<QueueMove>{{{"speaker", "q", "1"}, "2", "3"}}));
        QTRY_VERIFY(!menu->property("visible").toBool());
        QVERIFY(open(2));
        QVERIFY(choice("moveUpChoice")->isEnabled() && !choice("moveDownChoice")->isEnabled());
        QTest::keyClick(s.window, Qt::Key_Escape);
    }
    void unsupported() {
        Stage s;
        QVERIFY(s.open(false, 5, "off", {1280, 800}, false, false));
        const auto from = s.spot(0), to = s.spot(2);
        QTest::mouseMove(s.window, from);
        QTest::qWait(30);
        auto *grip = s.row(0)->findChild<QQuickItem *>("queueGrip");
        QVERIFY(grip && !grip->isVisible());
        s.press(from);
        s.slideTo(from, to);
        QVERIFY(!s.dragging());
        s.let(to);
        s.row(0)->forceActiveFocus(Qt::TabFocusReason);
        QTest::keyClick(s.window, Qt::Key_Down, Qt::AltModifier);
        QCOMPARE(s.order(3), (QStringList{"1", "2", "3"}));
        QVERIFY(s.source.moves.isEmpty());
        // Without a handle, this was a flick.
        QTRY_VERIFY(!s.list->property("moving").toBool());
        QTest::mouseClick(s.window, Qt::RightButton, Qt::NoModifier, s.spot(0));
        auto *menu = s.window->findChild<QObject *>("mediaMenu");
        QTRY_VERIFY(menu->property("opened").toBool());
        QVERIFY(!menu->findChild<QQuickItem *>("moveDownChoice")->isVisible());
    }
    void affordance() {
        Stage s;
        QVERIFY(s.open(false, 5, "off", {1280, 800}));
        auto *row = s.row(1);
        auto *grip = row->findChild<QQuickItem *>("queueGrip");
        QVERIFY(grip && !grip->isVisible());
        const auto title = row->findChild<QQuickItem *>("trackTitle")->mapToScene({});
        QTest::mouseMove(s.window, s.spot(1));
        QTRY_VERIFY(grip->isVisible());
        QCOMPARE(row->findChild<QQuickItem *>("trackTitle")->mapToScene({}), title);
        const auto at = grip->mapToScene(grip->boundingRect().center()).toPoint();
        QTest::mouseMove(s.window, at);
        QTRY_COMPARE(s.window->cursor().shape(), Qt::OpenHandCursor);
        QVERIFY(grip->isVisible());
        // A click on the handle is not a click on the track.
        QTest::mouseClick(s.window, Qt::LeftButton, Qt::NoModifier, at);
        QVERIFY(s.source.actions.isEmpty());
        // A drag may start on the handle, a link or a button of the row.
        auto *link = Stage::part(row, "mediaCredit");
        QVERIFY(link);
        for (const auto from : {at, link->mapToScene({3, 3}).toPoint()}) {
            s.press(from);
            s.slideTo(from, from + QPoint(0, 70));
            QVERIFY(s.dragging());
            QTest::keyClick(s.window, Qt::Key_Escape);
            s.let(from + QPoint(0, 70));
            QTest::qWait(20);
        }
        QVERIFY(s.source.actions.isEmpty() && s.source.moves.isEmpty());
        QCOMPARE(s.nav->property("page").toString(), "home");
    }
    void demo_data() {
        QTest::addColumn<bool>("fullscreen");
        QTest::newRow("panel") << false;
        QTest::newRow("fullscreen") << true;
    }
    void demo() {
        QFETCH(bool, fullscreen);
        Stage s;
        QVERIFY(s.open(fullscreen, 0, "full", {1280, 800}, true));
        const int a = s.first();
        const auto before = s.order(4);
        const auto now = s.nav->property("now").toMap()["key"];
        const auto scroll = s.list->property("contentY").toReal();
        const auto from = s.spot(a), to = s.spot(a + 2);
        s.press(from);
        s.slideTo(from, to);
        QVERIFY(s.dragging());
        s.let(to);
        QCOMPARE(s.order(4), (QStringList{before[1], before[2], before[0], before[3]}));
        QTest::qWait(500);
        QCOMPARE(s.list->property("contentY").toReal(), scroll);
        s.row(a + 2)->forceActiveFocus(Qt::TabFocusReason);
        QTest::keyClick(s.window, Qt::Key_Up, Qt::AltModifier);
        QTest::keyClick(s.window, Qt::Key_Up, Qt::AltModifier);
        QCOMPARE(s.order(4), before);
        QCOMPARE(s.nav->property("now").toMap()["key"], now);
    }
};
QTEST_MAIN(QueueUiTests)
#include "queue_ui.moc"
