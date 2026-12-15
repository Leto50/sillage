#include "interface.h"
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QScopeGuard>
#include <QSettings>
#include <QSignalSpy>
#include <QTest>

class FakeSession final : public ProviderSession {
  public:
    void restore() override {
        connection = Connection::Ready;
        status = "Prêt";
        emit changed();
    }
};

class FakeProvider final : public Provider {
  public:
    FakeSession session;
    QString played;
    QList<Action> actions;
    QList<Section> requests;
    QStringList searched;
    bool defer = false;
    bool hasPanels = false;
    bool hasSearch = false;
    int lastTicket = 0, lastOffset = 0;
    QHash<Section, int> tickets;
    Identity identity() const override { return {"test", "Test", {}, {}}; }
    QSet<Feature> capabilities() const override {
        QSet<Feature> features{Feature::Catalog, Feature::Playback};
        if (hasPanels)
            features.unite({Feature::Queue, Feature::Outputs});
        if (hasSearch)
            features.insert(Feature::Searchable);
        return features;
    }
    ProviderSession &sessionState() override { return session; }
    void browse(int ticket, Section section, QString query, QString, int offset) override {
        requests << section;
        if (section == Section::Search)
            searched << query;
        tickets[section] = ticket;
        lastTicket = ticket;
        lastOffset = offset;
        if (defer)
            return;
        QList<Media> items;
        if (section == Section::Tracks)
            items.append({"opaque", "Titre", "Artiste", "", "track", 45});
        emit results(ticket, items, false);
    }
    void play(QString key, QString, bool) override {
        played = key;
        Timeline t;
        t.state = Transport::Playing;
        t.current = {key, "Titre", "Artiste", "", "track", 45};
        emit timeline(t);
    }
    void select(QString) override { QFAIL("Unexpected output selection"); }
    void enqueue(QString, bool) override { QFAIL("Unexpected queue command"); }
    void control(Action action, int) override { actions << action; }
};

class ProviderTest : public QObject {
    Q_OBJECT
  private slots:
    void initTestCase() {
        QCoreApplication::setOrganizationName("SillageTests");
        QQuickStyle::setStyle("Basic");
        qmlRegisterUncreatableType<Provider>("Sillage", 1, 0, "Source", "Énumérations");
    }
    void backgroundUpdates() {
        FakeProvider source;
        source.defer = true;
        Interface ui(source);
        QQmlApplicationEngine engine;
        ui.load(engine, false);
        QVERIFY(!engine.rootObjects().isEmpty());
        auto root = engine.rootObjects().first();
        auto nav = root->findChild<QObject *>("navigation");
        QVERIFY(nav);
        ui.session.restore();
        auto view = root->findChild<QObject *>("trackPage");
        QVERIFY(view);
        QList<Media> tracks;
        for (int i = 0; i < 80; ++i)
            tracks.append({QString::number(i), "Title", "Artist", "", "track"});
        const QList<Media> albums{{"album", "Album", "", "", "album"}};
        emit source.results(source.tickets[Section::Tracks], tracks, false);
        emit source.results(source.lastTicket, albums, false);
        QTRY_COMPARE(view->property("count").toInt(), 80);
        QTest::qWait(50);
        view->setProperty("currentIndex", 24);
        view->setProperty("contentY", 1200);
        view->setProperty("focus", true);
        QSignalSpy reset(&ui.catalog, &Catalog::modelReset);
        QSignalSpy changed(&ui.tracks, &Catalog::dataChanged);
        for (int i = 0; i < 10; ++i) {
            emit source.elapsed(i);
            emit source.libraryChanged();
        }
        QTRY_COMPARE(source.requests.size(), 6);
        QCOMPARE(ui.catalog.first()["key"].toString(), "album");
        QCOMPARE(ui.tracks.count(), 80);
        const int old = source.lastTicket;
        emit source.results(source.tickets[Section::Tracks], tracks, false);
        emit source.results(old, albums, false);
        QCoreApplication::processEvents();
        QCOMPARE(view->property("contentY").toInt(), 1200);
        QCOMPARE(view->property("currentIndex").toInt(), 24);
        QVERIFY(view->property("focus").toBool());
        QCOMPARE(changed.size(), 0);
        QCOMPARE(reset.size(), 0);
        QVERIFY(QMetaObject::invokeMethod(nav, "refresh"));
        const int refresh = source.lastTicket;
        auto inserted = tracks;
        inserted.prepend({"new", "New", "", "", "track"});
        emit source.results(source.tickets[Section::Tracks], inserted, false);
        emit source.results(refresh, albums, false);
        QTRY_COMPARE(view->property("currentIndex").toInt(), 25);
        QCOMPARE(view->property("contentY").toInt(), 1200);
        QVERIFY(view->property("focus").toBool());
        QVERIFY(QMetaObject::invokeMethod(nav, "refresh"));
        const int stale = source.lastTicket;
        QVERIFY(QMetaObject::invokeMethod(nav, "visit", Q_ARG(QVariant, "tracks"),
                                          Q_ARG(QVariant, QVariantMap{}), Q_ARG(QVariant, "")));
        emit source.results(stale, albums, false);
        QCOMPARE(ui.catalog.count(), 0);
        emit source.results(source.lastTicket, tracks.mid(0, 40), true);
        QVERIFY(QMetaObject::invokeMethod(nav, "fetch"));
        QCOMPARE(source.lastOffset, 40);
        emit source.results(source.lastTicket, tracks.mid(40), false);
        QCOMPARE(ui.catalog.count(), 80);
        auto selected = QPersistentModelIndex(ui.catalog.index(24));
        emit source.libraryChanged();
        QTRY_COMPARE(source.lastOffset, 0);
        const int first = source.lastTicket;
        tracks.removeFirst();
        emit source.results(first, tracks.mid(0, 40), true);
        QCOMPARE(source.lastOffset, 40);
        QCOMPARE(ui.catalog.count(), 80);
        emit source.results(first, albums, false);
        emit source.browseFailed(stale);
        QVERIFY(nav->property("loading").toBool());
        emit source.results(source.lastTicket, tracks.mid(40), false);
        QCOMPARE(ui.catalog.count(), 79);
        QCOMPARE(selected.row(), 23);
        QCOMPARE(reset.size(), 0);
        QCOMPARE(nav->property("page").toString(), "tracks");
        QCOMPARE(root->findChild<QObject *>("trackPage"), view);
        QVERIFY(QMetaObject::invokeMethod(nav, "refresh"));
        const int failed = source.lastTicket;
        emit source.libraryChanged();
        emit source.libraryChanged();
        QCoreApplication::processEvents();
        QCOMPARE(source.lastTicket, failed);
        emit source.browseFailed(failed);
        QTRY_VERIFY(source.lastTicket > failed);
        QCOMPARE(ui.catalog.count(), 79);
        const int disconnected = source.lastTicket;
        ui.session.connection = Connection::Offline;
        emit ui.session.changed();
        ui.session.restore();
        emit source.results(disconnected, tracks, false);
        QCOMPARE(ui.catalog.count(), 0);
        QCOMPARE(nav->property("page").toString(), "home");
    }
    void substitution() {
        FakeProvider source;
        Interface ui(source);
        QQmlApplicationEngine engine;
        ui.load(engine, false);
        QVERIFY(!engine.rootObjects().isEmpty());
        auto nav = engine.rootObjects().first()->findChild<QObject *>("navigation");
        QVERIFY(nav);
        QCOMPARE(nav->property("page").toString(), "settings");
        QVERIFY(source.requests.isEmpty());
        QVERIFY(ui.system.property("settingsPage").toUrl().isEmpty());
        auto &p = ui.playback;
        QSignalSpy failures(&p, &Playback::failure);
        p.play("offline");
        QVERIFY(source.played.isEmpty());
        QCOMPARE(failures.takeFirst()[0].value<ProviderError>().kind, ErrorKind::Connection);
        ui.session.restore();
        QTRY_COMPARE(nav->property("page").toString(), "home");
        QCOMPARE(source.requests.size(), 3);
        QVERIFY(nav->property("canPlay").toBool());
        for (auto flag : {"canQueue", "canOutput", "canLocal", "canShuffle", "canSearch"}) {
            QVERIFY(nav->property(flag).isValid());
            QVERIFY(!nav->property(flag).toBool());
        }
        QVERIFY(QMetaObject::invokeMethod(nav, "cmd", Q_ARG(QVariant, int(Action::Toggle)),
                                          Q_ARG(QVariant, 0)));
        QCOMPARE(source.played, "opaque");
        QVERIFY(p.canPlay());
        QVERIFY(QMetaObject::invokeMethod(nav, "cmd", Q_ARG(QVariant, int(Action::Pause)),
                                          Q_ARG(QVariant, 0)));
        QCOMPARE(source.actions, QList<Action>{Action::Pause});
        p.browse(1, Section::Search, "test", "", 0);
        p.control(Action::Seek, 3);
        p.control(Action::Volume, 2);
        p.control(Action::Jump, 1);
        p.control(Action::RepeatMode, 1);
        p.play("ignored", "", true);
        p.enqueue("ignored", false);
        p.useLocal();
        p.choose("ignored");
        QCOMPARE(failures.size(), 9);
        for (const auto &failure : failures)
            QCOMPARE(failure.first().value<ProviderError>().kind, ErrorKind::Unsupported);
        QCOMPARE(source.requests.size(), 3);
        QCOMPARE(source.actions.size(), 1);
        QCOMPARE(source.played, "opaque");
        ui.session.connection = Connection::Offline;
        emit ui.session.changed();
        QCOMPARE(nav->property("page").toString(), "settings");
        QVERIFY(p.time.current.key.isEmpty());
        QVERIFY(!p.canPlay());
    }
    void liveSearch() {
        FakeProvider source;
        source.hasSearch = true;
        source.defer = true;
        Interface ui(source);
        QQmlApplicationEngine engine;
        ui.load(engine, false);
        QVERIFY(!engine.rootObjects().isEmpty());
        auto window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        window->requestActivate();
        QTRY_VERIFY(window->isActive());
        auto nav = window->findChild<QObject *>("navigation");
        auto field = window->findChild<QQuickItem *>("searchField");
        QVERIFY(nav && field);
        QVERIFY(!field->isVisible());
        ui.session.restore();
        auto view = window->findChild<QQuickItem *>("trackPage");
        QVERIFY(view);

        QTest::keyClick(window, Qt::Key_K, Qt::ControlModifier);
        QTRY_VERIFY(field->hasActiveFocus());
        for (char key : QByteArray("sil"))
            QTest::keyClick(window, key);
        QVERIFY(source.searched.isEmpty());
        QTRY_COMPARE(source.searched, QStringList{"sil"});
        const int first = source.lastTicket;
        QCOMPARE(nav->property("history").toList().size(), 1);
        QVERIFY(field->hasActiveFocus());

        QTest::keyClick(window, 'e');
        emit source.results(first, {{"stale", "Old", "", "", "track"}}, false);
        emit source.browseFailed(first);
        QCOMPARE(ui.catalog.count(), 0);
        QVERIFY(nav->property("loading").toBool());
        QVERIFY(!nav->property("searchFailed").toBool());
        QTRY_COMPARE(source.searched.size(), 2);
        const int second = source.lastTicket;
        QTest::keyClick(window, 'n');
        QTest::keyClick(window, Qt::Key_Return);
        QCOMPARE(source.searched, (QStringList{"sil", "sile", "silen"}));
        const int third = source.lastTicket;
        const QList<Media> matches{{"match", "Silence", "", "", "track"}};
        emit source.results(third, matches, false);
        emit source.results(second, {}, false);
        QCOMPARE(ui.catalog.count(), 1);
        QCOMPARE(ui.catalog.first()["title"].toString(), "Silence");

        // A normalized repeat and Enter both reuse the current results.
        QTest::keyClick(window, Qt::Key_Space);
        QTest::keyClick(window, Qt::Key_Return);
        QTest::qWait(350);
        QCOMPARE(source.searched.size(), 3);
        QVERIFY(field->hasActiveFocus());
        QCOMPARE(window->findChild<QQuickItem *>("trackPage"), view);
        QCOMPARE(nav->property("history").toList().size(), 1);

        QTest::keyClick(window, Qt::Key_Down);
        QVERIFY(view->hasActiveFocus());
        QTest::keyClick(window, Qt::Key_Return);
        QCOMPARE(source.played, "match");
        auto row = view->property("currentItem").value<QQuickItem *>();
        QVERIFY(row);
        source.played.clear();
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                          row->mapToScene({row->width() / 2, row->height() / 2}).toPoint());
        QCOMPARE(source.played, "match");

        QTest::keyClick(window, Qt::Key_K, Qt::ControlModifier);
        QTest::keyClick(window, 'x');
        QCOMPARE(ui.catalog.count(), 1);
        QCOMPARE(nav->property("searchResultsQuery").toString(), "silen");
        QTRY_COMPARE(source.searched.last(), "x");
        emit source.browseFailed(source.lastTicket);
        QVERIFY(nav->property("searchFailed").toBool());
        QVERIFY(!nav->property("loading").toBool());
        QTest::keyClick(window, Qt::Key_Return);
        QCOMPARE(source.searched.size(), 5);
        const int retry = source.lastTicket;

        QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
        QTest::keyClick(window, Qt::Key_Backspace);
        QCOMPARE(ui.catalog.count(), 0);
        QVERIFY(nav->property("query").toString().isEmpty());
        emit source.results(retry, matches, false);
        QCOMPARE(ui.catalog.count(), 0);
        QTest::qWait(350);
        QCOMPARE(source.searched.size(), 5);
        QTest::keyClick(window, Qt::Key_Left, Qt::AltModifier);
        QCOMPARE(nav->property("page").toString(), "home");

        QTest::keyClick(window, Qt::Key_K, Qt::ControlModifier);
        QTest::keyClick(window, 's');
        ui.session.connection = Connection::Offline;
        emit ui.session.changed();
        QVERIFY(!field->isVisible());
        QTest::qWait(350);
        QCOMPARE(source.searched.size(), 5);
        QCOMPARE(nav->property("page").toString(), "settings");
        QVERIFY(field->property("text").toString().isEmpty());
    }
    void demoSearch() {
        FakeProvider source;
        source.hasSearch = true;
        Interface ui(source);
        QQmlApplicationEngine engine;
        ui.load(engine, true);
        QVERIFY(!engine.rootObjects().isEmpty());
        auto window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        window->requestActivate();
        QTRY_VERIFY(window->isActive());
        QTest::keyClick(window, Qt::Key_K, Qt::ControlModifier);
        for (char key : QByteArray("mirage"))
            QTest::keyClick(window, key);
        QTRY_COMPARE(ui.catalog.first()["title"].toString(), "Mirage");
        QCOMPARE(ui.catalog.count(), 1);
        QVERIFY(source.searched.isEmpty());

        auto nav = window->findChild<QObject *>("navigation");
        auto field = window->findChild<QQuickItem *>("searchField");
        QVERIFY(nav && field);
        QTest::keyClick(window, Qt::Key_Left, Qt::AltModifier);
        QCOMPARE(nav->property("page").toString(), "home");
        QVERIFY(field->property("text").toString().isEmpty());
        QVERIFY(QMetaObject::invokeMethod(nav, "back", Q_ARG(QVariant, true)));
        QCOMPARE(field->property("text").toString(), "mirage");
        QCOMPARE(ui.catalog.first()["title"].toString(), "Mirage");
    }
    void rightPanel_data() {
        QTest::addColumn<bool>("animations");
        QTest::newRow("animated") << true;
        QTest::newRow("instant") << false;
    }
    void rightPanel() {
        QFETCH(bool, animations);
        QSettings prefs;
        const auto oldAnimations = prefs.value("appearance/animations");
        const auto oldSidebar = prefs.value("appearance/showSidebar");
        const auto restorePrefs = qScopeGuard([&] {
            prefs.setValue("appearance/animations", oldAnimations.isValid() ? oldAnimations : true);
            prefs.setValue("appearance/showSidebar", oldSidebar.isValid() ? oldSidebar : true);
        });
        prefs.setValue("appearance/animations", animations);
        prefs.setValue("appearance/showSidebar", true);
        prefs.sync();

        FakeProvider source;
        source.defer = true;
        source.hasPanels = true;
        Interface ui(source);
        QQmlApplicationEngine engine;
        ui.load(engine, false);
        QVERIFY(!engine.rootObjects().isEmpty());
        auto window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        auto nav = window->findChild<QObject *>("navigation");
        auto stage = window->findChild<QQuickItem *>("stage");
        auto panel = window->findChild<QQuickItem *>("rightPanel");
        auto sidebar = window->findChild<QQuickItem *>("sidebar");
        auto queue = window->findChild<QQuickItem *>("queueList");
        auto queueButton = window->findChild<QQuickItem *>("toggleQueue");
        auto outputsButton = window->findChild<QQuickItem *>("toggleOutputs");
        auto closeButton = window->findChild<QQuickItem *>("closeRightPanel");
        auto sidebarButton = window->findChild<QQuickItem *>("toggleSidebar");
        QVERIFY(nav && stage && panel && sidebar && queue);
        QVERIFY(queueButton && outputsButton && closeButton && sidebarButton);
        ui.session.restore();

        QList<Media> tracks;
        QList<QueueItem> upcoming;
        for (int i = 0; i < 80; ++i) {
            Media track{QString::number(i), "Titre", "Artiste", "", "track", 45};
            tracks.append(track);
            upcoming.append({track, i, track.key});
        }
        emit source.results(source.tickets[Section::Tracks], tracks, false);
        emit source.results(source.tickets[Section::Albums],
                            {{"featured", "Album à l’affiche", "Artiste", "", "album"},
                             {"another", "Autre album", "Artiste", "", "album"}},
                            false);
        emit source.outputs({{"speaker", "Enceinte"}});
        Timeline playing;
        playing.state = Transport::Playing;
        playing.current = tracks.first();
        emit source.timeline(playing);
        emit source.upcoming(upcoming);
        auto view = window->findChild<QQuickItem *>("trackPage");
        QVERIFY(view);
        auto cover = view->findChild<QQuickItem *>("featuredCover");
        auto details = view->findChild<QQuickItem *>("featuredDetails");
        QVERIFY(cover && details);
        QTRY_COMPARE(view->property("count").toInt(), 80);
        // Let the home view finish its entry transition before setting its position.
        QTRY_VERIFY(view->parentItem()->y() == 0);
        const auto click = [window](QQuickItem *item) {
            QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                              item->mapToScene({item->width() / 2, item->height() / 2}).toPoint());
        };
        const auto stageRight = [stage] { return stage->x() + stage->width(); };
        const auto coverFits = [cover, details] {
            return cover->x() + cover->width() <= details->x() &&
                   cover->y() + cover->height() <= cover->parentItem()->height();
        };
        const qreal gap = window->width() - stageRight();
        QTRY_VERIFY(coverFits());
        window->resize(1121, 720);
        QTRY_COMPARE(stageRight(), 1121 - gap);
        QTRY_VERIFY(coverFits());
        const qreal closedCoverWidth = cover->width();
        view->setProperty("currentIndex", 24);
        view->setProperty("contentY", 1200);
        click(queueButton);
        if (!animations)
            QCOMPARE(panel->width(), 310);
        QTRY_COMPARE(panel->width(), 310);
        QCOMPARE(stageRight(), panel->x() - gap);
        QTRY_VERIFY(coverFits());
        QVERIFY(cover->width() < closedCoverWidth);
        QTRY_COMPARE(queue->property("count").toInt(), 80);
        QCOMPARE(view->property("contentY").toReal(), 1200);
        queue->setProperty("contentY", 220);

        window->resize(1120, 720);
        if (animations)
            QVERIFY(stageRight() < 1120 - gap - 300);
        QTRY_COMPARE(stageRight(), 1120 - gap);
        QTRY_VERIFY(coverFits());
        for (auto button : {queueButton, outputsButton})
            QVERIFY(button->mapToScene({button->width(), 0}).x() < panel->x());
        click(outputsButton);
        QVERIFY(nav->property("outputs").toBool());
        QCOMPARE(panel->width(), 310);
        click(queueButton);
        QVERIFY(!nav->property("outputs").toBool());
        QCOMPARE(queue->property("contentY").toReal(), 220);
        window->resize(1121, 720);
        QTRY_COMPARE(stageRight(), panel->x() - gap);
        QTRY_COMPARE(panel->height(), 720);

        click(sidebarButton);
        QTRY_COMPARE(sidebar->width(), 0);
        window->resize(900, 580);
        QTRY_COMPARE(panel->width(), 279);
        QTRY_COMPARE(stageRight(), 900 - gap);
        click(closeButton);
        QTRY_COMPARE(panel->width(), 0);
        QVERIFY(!panel->isVisible());
        window->resize(1320, 820);
        QTRY_COMPARE(stageRight(), 1320 - gap);
        const auto libraryPosition = view->property("contentY").toReal();

        // Reverse the running transition several times from the same control.
        for (int i = 0; i < 5; ++i)
            click(queueButton);
        QTRY_COMPARE(panel->width(), 310);
        QCOMPARE(stageRight(), panel->x() - gap);
        QCOMPARE(queue->property("contentY").toReal(), 220);
        QCOMPARE(view->property("contentY").toReal(), libraryPosition);
        QCOMPARE(view->property("currentIndex").toInt(), 24);
        QCOMPARE(ui.playback.time, playing);
        QVERIFY(source.actions.isEmpty());
    }
};
QTEST_MAIN(ProviderTest)
#include "provider.moc"
