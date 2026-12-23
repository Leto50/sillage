#include "contrast.h"
#include "fake_provider.h"
#include <QJsonDocument>
#include <QQmlComponent>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QScopeGuard>
#include <QSettings>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <memory>

namespace {
QList<QQuickItem *> visibleItems(QQuickItem *root, const QString &name) {
    QList<QQuickItem *> found;
    const auto collect = [&](auto &&self, QQuickItem *item) -> void {
        for (auto *child : item->childItems()) {
            if (child->isVisible() && child->objectName() == name)
                found.append(child);
            self(self, child);
        }
    };
    collect(collect, root);
    return found;
}

QList<Media> catalogMatches() {
    Media track{"track-1", "Silence", "Alma", "", "track", 45};
    Media other{"track-2", "Silence bleu", "Alma", "", "track", 50};
    Media artist{"artist-1", "Silence", "", "", "artist"};
    Media album{"album-1", "Silences", "Alma", "", "album", 0, 2024};
    Media playlist{"playlist-1", "Silent nights", "Sillage", "", "playlist"};
    return {album, artist, playlist, track, other};
}

QList<Media> manyTracks(int count) {
    QList<Media> rows;
    for (int i = 0; i < count; ++i)
        rows.append({QString::number(i), "Jazz " + QString::number(i), "Artist", "", "track", 45});
    return rows;
}

// A live window on the Home page of a source that answers only when told to.
struct App {
    FakeProvider source;
    std::unique_ptr<Interface> ui;
    QQmlApplicationEngine engine;
    QQuickWindow *window = nullptr;
    QObject *nav = nullptr, *popup = nullptr;
    QQuickItem *field = nullptr, *content = nullptr;

    bool start(bool demo = false, int cap = 0, bool panels = false) {
        source.hasSearch = source.defer = true;
        source.hasPanels = panels;
        source.searchCap = cap;
        ui = std::make_unique<Interface>(source);
        ui->load(engine, demo);
        if (engine.rootObjects().isEmpty())
            return false;
        window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        if (!window || !QTest::qWaitForWindowExposed(window))
            return false;
        window->requestActivate();
        if (!QTest::qWaitFor([this] { return window->isActive(); }))
            return false;
        nav = window->findChild<QObject *>("navigation");
        popup = window->findChild<QObject *>("searchSuggestions");
        field = window->findChild<QQuickItem *>("searchField");
        content = window->findChild<QQuickItem *>("pageContent");
        if (!demo)
            ui->session.restore();
        return nav && popup && field && content;
    }
    QString page() const { return nav->property("page").toString(); }
    QString category() const { return nav->property("category").toString(); }
    int history() const { return nav->property("history").toList().size(); }
    QQuickItem *view() const { return content->property("item").value<QQuickItem *>(); }
    bool suggesting() const { return field->property("suggesting").toBool(); }
    int highlighted() const { return popup->property("highlighted").toInt(); }
    QList<QQuickItem *> items(const QString &name) const {
        return visibleItems(window->contentItem(), name);
    }
    QString status() const {
        const auto labels = items("suggestionStatus");
        return labels.isEmpty() ? QString() : labels.first()->property("text").toString();
    }
    void type(const QByteArray &text) {
        for (char key : text)
            QTest::keyClick(window, key);
    }
    void key(int code, Qt::KeyboardModifiers modifiers = Qt::NoModifier) {
        QTest::keyClick(window, Qt::Key(code), modifiers);
    }
    void focusSearch() { key(Qt::Key_K, Qt::ControlModifier); }
    void click(QQuickItem *item, Qt::MouseButton button = Qt::LeftButton) {
        const QPointF center(item->width() / 2, item->height() / 2);
        QTest::mouseClick(window, button, Qt::NoModifier, item->mapToScene(center).toPoint());
    }
    bool closed() const {
        return QTest::qWaitFor([this] { return !popup->property("visible").toBool(); });
    }
    void reply(const QList<Media> &rows, bool more = false) {
        emit source.results(source.tickets[Section::Search], rows, more);
    }
};
} // namespace

class SearchTest : public QObject {
    Q_OBJECT

  private slots:
    void initTestCase() {
        QCoreApplication::setOrganizationName("SillageTests");
        QCoreApplication::setApplicationName("search_test");
        QSettings().clear();
        QQuickStyle::setStyle("Basic");
        qmlRegisterUncreatableType<Provider>("Sillage", 1, 0, "Source", "Énumérations");
    }

    void bestMatchPolicy_data() {
        QTest::addColumn<QString>("query");
        QTest::addColumn<QString>("expected");
        QTest::newRow("exact title, artist first") << "silence" << "artist-1";
        QTest::newRow("case, accents and spacing") << "  SÍLENCE " << "artist-1";
        QTest::newRow("exact beats priority") << "silence bleu" << "track-2";
        QTest::newRow("long prefix") << "silent" << "playlist-1";
        QTest::newRow("prefix too short") << "si" << "";
        QTest::newRow("inside a title") << "bleu" << "";
        QTest::newRow("empty") << "" << "";
    }
    void bestMatchPolicy() {
        QFETCH(QString, query);
        QFETCH(QString, expected);
        QQmlEngine engine;
        QQmlComponent component(&engine);
        component.setData("import QtQml\nimport \"qrc:/ui/Search.js\" as Search\n"
                          "QtObject { function key(rows, query) {"
                          " const best = Search.bestMatch(rows, query);"
                          " return best ? best.key : \"\" } }",
                          QUrl("qrc:/ui/test.qml"));
        std::unique_ptr<QObject> script(component.create());
        QVERIFY2(script, qPrintable(component.errorString()));
        QVariantList rows;
        for (const auto &row : catalogMatches())
            rows << row.view();
        QVariant result;
        QVERIFY(QMetaObject::invokeMethod(script.get(), "key", Q_RETURN_ARG(QVariant, result),
                                          Q_ARG(QVariant, rows), Q_ARG(QVariant, query)));
        QCOMPARE(result.toString(), expected);
    }

    void typingKeepsThePage() {
        App app;
        QVERIFY(app.start());
        QVERIFY(QMetaObject::invokeMethod(app.nav, "visit", Q_ARG(QVariant, "tracks"),
                                          Q_ARG(QVariant, QVariantMap{}), Q_ARG(QVariant, "")));
        emit app.source.results(app.source.lastTicket, manyTracks(40), false);
        QTRY_COMPARE(app.view()->property("count").toInt(), 40);
        QTRY_COMPARE(app.content->opacity(), 1);
        QCoreApplication::processEvents();
        QPointer<QQuickItem> view = app.view();
        view->setProperty("contentY", 600);
        const int history = app.history();
        const auto playing = app.ui->playback.time;

        app.focusSearch();
        QVERIFY(!app.suggesting());
        app.type("sil");
        QVERIFY(app.suggesting());
        QVERIFY(app.source.searched.isEmpty());
        QTRY_COMPARE(app.status(), QString("Searching…"));
        QTRY_COMPARE(app.source.searched, QStringList{"sil"});
        app.reply(catalogMatches());
        QTRY_COMPARE(app.items("suggestion").size(), 5);
        QCOMPARE(app.highlighted(), -1);
        QCOMPARE(app.page(), QString("tracks"));
        QCOMPARE(app.view(), view.data());
        QCOMPARE(view->property("contentY").toInt(), 600);
        QCOMPARE(app.history(), history);
        QCOMPARE(app.ui->catalog.count(), 40);
        QCOMPARE(app.ui->playback.time, playing);

        // Retyping a cached query answers without another call.
        app.type("x");
        QCOMPARE(app.items("suggestion").size(), 0);
        app.key(Qt::Key_Backspace);
        QCOMPARE(app.items("suggestion").size(), 5);
        QTest::qWait(350);
        QCOMPARE(app.source.searched, QStringList{"sil"});

        // Clearing closes the selector and cancels the pending draft.
        app.type("e");
        app.key(Qt::Key_A, Qt::ControlModifier);
        app.key(Qt::Key_Backspace);
        QVERIFY(!app.suggesting());
        QTest::qWait(350);
        QCOMPARE(app.source.searched.size(), 1);
        QCOMPARE(app.page(), QString("tracks"));
        QVERIFY(app.source.played.isEmpty());
    }

    void staleRepliesStayHidden() {
        App app;
        QVERIFY(app.start());
        app.focusSearch();
        app.type("sil");
        QTRY_COMPARE(app.source.searched.size(), 1);
        const int first = app.source.lastTicket;
        app.type("e");
        QTRY_COMPARE(app.source.searched.size(), 2);
        const int second = app.source.lastTicket;

        emit app.source.results(first, catalogMatches(), false);
        QCOMPARE(app.items("suggestion").size(), 0);
        QCOMPARE(app.status(), QString("Searching…"));
        emit app.source.results(second, {}, false);
        QCOMPARE(app.status(), QString("No results"));
        emit app.source.browseFailed(first);
        QCOMPARE(app.status(), QString("No results"));

        app.type("n");
        QTRY_COMPARE(app.source.searched.size(), 3);
        emit app.source.browseFailed(app.source.lastTicket);
        QCOMPARE(app.status(), QString("Search failed. Press Enter to retry."));
        app.key(Qt::Key_Return);
        QCOMPARE(app.page(), QString("search"));
        QCOMPARE(app.source.searched.size(), 4);
    }

    void keyboardSelection() {
        App app;
        QVERIFY(app.start());
        app.focusSearch();
        app.type("silence");
        QTRY_COMPARE(app.source.searched.size(), 1);
        app.reply(catalogMatches());
        QTRY_COMPARE(app.items("suggestion").size(), 5);

        app.key(Qt::Key_Up);
        QCOMPARE(app.highlighted(), -1);
        // The hint tells what Enter does now, so it leaves once a suggestion is chosen.
        QCOMPARE(app.items("enterKey").size(), 1);
        app.key(Qt::Key_Down);
        QVERIFY(app.items("enterKey").isEmpty());
        app.key(Qt::Key_Down);
        QCOMPARE(app.highlighted(), 1);
        app.key(Qt::Key_Up);
        QCOMPARE(app.highlighted(), 0);
        QVERIFY(app.source.played.isEmpty());
        QCOMPARE(app.page(), QString("home"));

        // Escape closes only the selector, and Down brings it back without a call.
        app.key(Qt::Key_Escape);
        QVERIFY(!app.suggesting());
        QVERIFY(app.field->hasActiveFocus());
        app.key(Qt::Key_Down);
        QVERIFY(app.suggesting());
        QCOMPARE(app.highlighted(), -1);
        QCOMPARE(app.source.searched.size(), 1);

        // The first suggestion is the exact artist match.
        app.key(Qt::Key_Down);
        app.key(Qt::Key_Return);
        QCOMPARE(app.page(), QString("detail"));
        QCOMPARE(app.nav->property("detail").toMap()["key"].toString(), "artist-1");
        QVERIFY(!app.suggesting());
        QVERIFY(app.field->property("text").toString().isEmpty());
        QVERIFY(app.source.played.isEmpty());

        // A track suggestion plays on its own and leaves the page alone.
        app.focusSearch();
        app.type("silence");
        QTRY_COMPARE(app.items("suggestion").size(), 5);
        app.key(Qt::Key_Down);
        app.key(Qt::Key_Down);
        app.key(Qt::Key_Return);
        QCOMPARE(app.source.played, "track-1");
        QCOMPARE(app.page(), QString("detail"));
        QVERIFY(!app.suggesting());
    }

    void pointerSelectionAndDismissal() {
        App app;
        QVERIFY(app.start(false, 0, true));
        app.focusSearch();
        app.type("silence");
        QTRY_COMPARE(app.source.searched.size(), 1);
        app.reply(catalogMatches());
        QTRY_COMPARE(app.items("suggestion").size(), 5);
        QTRY_VERIFY(app.popup->property("opened").toBool());

        // The outside click both dismisses the selector and reaches its target.
        const auto queue = app.items("toggleQueue");
        QCOMPARE(queue.size(), 1);
        app.click(queue.first());
        QVERIFY(!app.suggesting());
        QVERIFY(app.nav->property("panel").toBool());
        QCOMPARE(app.page(), QString("home"));

        app.click(app.field);
        QVERIFY(app.suggesting());
        QTRY_VERIFY(app.popup->property("opened").toBool());
        const auto rows = app.items("suggestion");
        QCOMPARE(rows.size(), 5);
        app.click(rows.first(), Qt::RightButton);
        auto *menu = app.window->findChild<QObject *>("mediaMenu");
        QTRY_VERIFY(menu->property("opened").toBool());
        QVERIFY(app.source.played.isEmpty());
        QCOMPARE(app.page(), QString("home"));
        app.key(Qt::Key_Escape);
        QTRY_VERIFY(!menu->property("visible").toBool());

        app.focusSearch();
        QTRY_VERIFY(app.popup->property("opened").toBool());
        app.click(app.items("suggestion").first());
        QCOMPARE(app.page(), QString("detail"));
        QVERIFY(!app.suggesting());

        app.focusSearch();
        app.type("silence");
        QTRY_VERIFY(app.popup->property("opened").toBool());
        app.click(app.items("showAllResults").first());
        QCOMPARE(app.page(), QString("search"));
        QCOMPARE(app.nav->property("query").toString(), "silence");

        app.focusSearch();
        QTRY_VERIFY(app.suggesting());
        app.ui->session.connection = Connection::Offline;
        emit app.ui->session.changed();
        QVERIFY(!app.suggesting());
        QVERIFY(!app.field->isVisible());
        QCOMPARE(app.page(), QString("settings"));
    }

    void draftAndCommittedResults() {
        App app;
        QVERIFY(app.start());
        app.focusSearch();
        app.type("silence");
        // Submitting during the debounce sends one request at once.
        app.key(Qt::Key_Return);
        QCOMPARE(app.source.searched, QStringList{"silence"});
        QCOMPARE(app.page(), QString("search"));
        QCOMPARE(app.category(), QString("all"));
        QCOMPARE(app.history(), 1);
        QVERIFY(!app.suggesting());
        app.key(Qt::Key_Return);
        QCOMPARE(app.source.searched.size(), 1);
        app.reply(catalogMatches());
        QTRY_COMPARE(app.ui->catalog.count(), 5);
        QTRY_COMPARE(app.view()->objectName(), QString("searchOverview"));
        QTRY_COMPARE(app.items("topMatch").size(), 1);
        QCOMPARE(app.items("topMatchTitle").first()->property("text").toString(), "Silence");
        QCOMPARE(app.items("mediaRow").size(), 2);
        QCOMPARE(app.items("section-album").size(), 1);
        const auto row = app.items("mediaRow").first();

        app.type(" b");
        QTRY_COMPARE(app.source.searched.last(), "silence b");
        app.reply({catalogMatches().last()});
        QCOMPARE(app.nav->property("query").toString(), "silence");
        QCOMPARE(app.ui->catalog.count(), 5);
        QCOMPARE(app.items("mediaRow").first(), row);
        QCOMPARE(app.history(), 1);

        // Submitting the answered draft reuses its reply.
        const auto calls = app.source.searched.size();
        app.key(Qt::Key_Return);
        QCOMPARE(app.nav->property("query").toString(), "silence b");
        QCOMPARE(app.ui->catalog.count(), 1);
        QCOMPARE(app.source.searched.size(), calls);
        QCOMPARE(app.history(), 2);

        app.key(Qt::Key_Left, Qt::AltModifier);
        QCOMPARE(app.nav->property("query").toString(), "silence");
        QCOMPARE(app.field->property("text").toString(), "silence");
        QCOMPARE(app.ui->catalog.count(), 5);
        QCOMPARE(app.source.searched.size(), calls);
        QVERIFY(app.source.played.isEmpty());

        // With the selector closed, Down enters the results.
        app.key(Qt::Key_Down);
        QTRY_VERIFY(app.items("topMatch").first()->hasActiveFocus());
    }

    // The closest result has a place of its own, and the few songs beside it do not repeat it.
    void closestResultStandsApart() {
        App app;
        QVERIFY(app.start());
        app.window->resize(1440, 900);
        app.focusSearch();
        app.type("silence");
        app.key(Qt::Key_Return);
        app.reply(catalogMatches() + manyTracks(6));
        QTRY_COMPARE(app.items("topMatch").size(), 1);
        QTRY_COMPARE(app.items("mediaRow").size(), 4);
        // The only artist is the closest result, so there is no row of artists.
        QVERIFY(app.items("section-artist").isEmpty());
        QCOMPARE(app.items("section-album").size(), 1);
        const auto place = [&](const QString &name) {
            const auto found = app.items(name);
            return found.isEmpty() ? QRectF()
                                   : found.first()->mapRectToScene(found.first()->boundingRect());
        };
        const auto brief = [&] {
            const auto rows = app.items("mediaRow");
            return !rows.isEmpty() &&
                   rows.first()->property("columns").value<QObject *>()->property("brief").toBool();
        };
        QTRY_VERIFY(place("section-track").left() > place("topMatch").right());
        QVERIFY(place("section-track").top() < place("topMatch").top());
        QVERIFY(brief());

        // One above the other in a small window, and never one over the other.
        app.window->resize(900, 580);
        QTRY_VERIFY(place("section-track").top() >= place("topMatch").bottom());
        QCOMPARE(place("section-track").left(), place("topMatch").left());

        // A song may be the closest result. It leaves the list of songs.
        app.focusSearch();
        app.type("silence bleu");
        app.key(Qt::Key_Return);
        app.reply(catalogMatches());
        QTRY_COMPARE(app.items("topMatchTitle").first()->property("text").toString(),
                     "Silence bleu");
        QTRY_COMPARE(app.items("mediaRow").size(), 1);
        QVERIFY(app.closed());
        app.click(app.items("playEntity").first());
        QCOMPARE(app.source.played, "track-2");
        QCOMPARE(app.page(), QString("search"));

        // Without a close result, the songs have the named columns of a library page.
        app.focusSearch();
        app.type("bleu");
        app.key(Qt::Key_Return);
        app.reply(catalogMatches());
        QTRY_COMPARE(app.items("mediaRow").size(), 2);
        QVERIFY(app.items("topMatch").isEmpty());
        QVERIFY(!brief());
        QCOMPARE(app.items("section-artist").size(), 1);
    }

    void categoriesAndHistory() {
        App app;
        QVERIFY(app.start(false, 25));
        app.window->resize(900, 580);
        app.focusSearch();
        app.type("jazz");
        app.key(Qt::Key_Return);
        auto rows = manyTracks(25);
        rows << Media{"a", "Jazz", "Alma", "", "album"};
        app.reply(rows);
        QTRY_COMPARE(app.items("mediaRow").size(), 4);
        const auto limit = app.items("searchLimit");
        QCOMPARE(limit.size(), 1);
        QVERIFY(limit.first()->property("text").toString().contains("25"));
        const auto more = visibleItems(app.items("section-track").value(0), "seeAll");
        QCOMPARE(more.size(), 1);
        QTRY_COMPARE(app.content->opacity(), 1);

        QVERIFY(app.closed());
        app.click(app.items("category-track").first());
        QCOMPARE(app.category(), QString("track"));
        app.key(Qt::Key_Left, Qt::AltModifier);
        QCOMPARE(app.category(), QString("all"));
        QTRY_COMPARE(app.items("mediaRow").size(), 4);
        QCoreApplication::processEvents();
        app.view()->setProperty("contentY", 90);
        QVERIFY(QMetaObject::invokeMethod(app.nav, "showCategory", Q_ARG(QVariant, "track")));
        QCOMPARE(app.category(), QString("track"));
        QCOMPARE(app.view()->objectName(), QString("trackPage"));
        QTRY_COMPARE(app.view()->property("count").toInt(), 25);
        QCOMPARE(app.history(), 2);
        QCoreApplication::processEvents();
        app.view()->setProperty("currentIndex", 20);
        app.view()->setProperty("contentY", 700);

        QVERIFY(QMetaObject::invokeMethod(app.nav, "showCategory", Q_ARG(QVariant, "album")));
        QCOMPARE(app.view()->objectName(), QString("libraryGrid"));
        QTRY_COMPARE(app.view()->property("count").toInt(), 1);
        QVERIFY(app.items("searchLimit").isEmpty());
        QVERIFY(QMetaObject::invokeMethod(app.nav, "showCategory", Q_ARG(QVariant, "playlist")));
        QCOMPARE(app.items("searchStatus").first()->property("text").toString(),
                 "No results in this category");

        app.key(Qt::Key_Left, Qt::AltModifier);
        app.key(Qt::Key_Left, Qt::AltModifier);
        QCOMPARE(app.category(), QString("track"));
        QTRY_COMPARE(app.view()->property("contentY").toInt(), 700);
        QCOMPARE(app.view()->property("currentIndex").toInt(), 20);
        app.key(Qt::Key_Left, Qt::AltModifier);
        QCOMPARE(app.category(), QString("all"));
        QTRY_COMPARE(app.view()->property("contentY").toInt(), 90);

        // Leaving for a result's detail page and coming back keeps everything.
        QVERIFY(QMetaObject::invokeMethod(app.nav, "showCategory", Q_ARG(QVariant, "album")));
        QTRY_VERIFY(app.view()->property("count").toInt() == 1);
        QCoreApplication::processEvents();
        QVERIFY(QMetaObject::invokeMethod(app.view(), "focusSearchResults"));
        app.key(Qt::Key_Return);
        QCOMPARE(app.page(), QString("detail"));
        app.key(Qt::Key_Left, Qt::AltModifier);
        QCOMPARE(app.page(), QString("search"));
        QCOMPARE(app.category(), QString("album"));
        QCOMPARE(app.nav->property("query").toString(), "jazz");
        QCOMPARE(app.ui->catalog.count(), 1);
        QCOMPARE(app.source.searched.size(), 1);
    }

    void keyboardFocusInResults() {
        App app;
        QVERIFY(app.start());
        app.focusSearch();
        app.type("zz");
        app.key(Qt::Key_Return);
        QList<Media> rows;
        for (const auto *kind : {"artist", "album", "playlist"})
            rows.append({kind, "Some " + QString(kind), "", "", kind});
        app.reply(rows);
        QTRY_COMPARE(app.items("section-playlist").size(), 1);
        QVERIFY(app.closed());

        // Without a best match or tracks, Down reaches the first card.
        app.key(Qt::Key_Down);
        const auto focused = [&] {
            auto *item = app.window->activeFocusItem();
            return item ? item->property("entry").toMap()["key"].toString() : QString();
        };
        QTRY_COMPARE(focused(), "artist");
        for (int i = 0; i < 40 && focused() != "playlist"; ++i)
            app.key(Qt::Key_Tab);
        QCOMPARE(focused(), "playlist");
        auto *card = app.window->activeFocusItem();
        const auto bottom = card->mapRectToScene(card->boundingRect()).bottom();
        QVERIFY(bottom <= app.view()->mapRectToScene(app.view()->boundingRect()).bottom());

        // A filter chosen from the keyboard keeps the focus in the rebuilt view.
        app.view()->setProperty("contentY", 0);
        app.items("category-track").first()->forceActiveFocus(Qt::TabFocusReason);
        app.key(Qt::Key_Return);
        QCOMPARE(app.category(), QString("track"));
        const auto chips = app.items("category-track");
        QCOMPARE(chips.size(), 1);
        QTRY_VERIFY(chips.first()->hasActiveFocus());
    }

    // Pages scroll behind the toolbar and the player, but the keyboard cursor stops short of them.
    void keyboardRowsStayInView() {
        App app;
        QVERIFY(app.start());
        app.focusSearch();
        app.type("jazz");
        app.key(Qt::Key_Return);
        app.reply(manyTracks(40));
        QVERIFY(QMetaObject::invokeMethod(app.nav, "showCategory", Q_ARG(QVariant, "track")));
        QTRY_COMPARE(app.view()->property("count").toInt(), 40);
        QCoreApplication::processEvents();
        QVERIFY(QMetaObject::invokeMethod(app.view(), "focusSearchResults"));
        QTRY_VERIFY(app.view()->hasActiveFocus());
        app.view()->setProperty("highlightMoveDuration", 1);
        const auto bounds = [](QQuickItem *item) {
            return item->mapRectToScene(item->boundingRect());
        };
        auto *toolbar = app.window->findChild<QQuickItem *>("pageToolbar");
        auto *dock = app.window->findChild<QQuickItem *>("playerDock");
        QVERIFY(toolbar && dock);
        // How far the current row reaches past the toolbar or the player.
        const auto hidden = [&] {
            const auto row = bounds(app.view()->property("currentItem").value<QQuickItem *>());
            return std::max(
                {0.0, bounds(toolbar).bottom() - row.top(), row.bottom() - bounds(dock).top()});
        };
        const auto index = [&] { return app.view()->property("currentIndex").toInt(); };
        const auto walk = [&](int key, int steps) {
            const int start = index();
            for (int i = 0; i < steps; ++i)
                app.key(key);
            return index() - start;
        };
        QCOMPARE(walk(Qt::Key_Down, 16), 16);
        QTRY_COMPARE(hidden(), 0);
        QCOMPARE(walk(Qt::Key_Up, 12), -12);
        QTRY_COMPARE(hidden(), 0);
        // The first row brings the filters back above it.
        QCOMPARE(walk(Qt::Key_Up, 4), -4);
        QTRY_COMPARE(hidden(), 0);
        QTRY_COMPARE(app.view()->property("contentY").toReal(),
                     app.view()->property("originY").toReal());
    }

    void newSearchStartsAtTheTop() {
        App app;
        QVERIFY(app.start());
        // Every section, so that the overview is much taller than the window.
        auto rows = manyTracks(5);
        for (const auto *kind : {"artist", "album", "playlist"})
            rows.append({kind, "Some " + QString(kind), "", "", kind});
        const auto offset = [&] { return app.view()->property("contentY").toInt(); };
        app.focusSearch();
        app.type("jazz");
        app.key(Qt::Key_Return);
        app.reply(rows);
        QTRY_COMPARE(app.items("section-playlist").size(), 1);
        QCoreApplication::processEvents();
        app.view()->setProperty("contentY", 400);
        QTRY_VERIFY(app.view()->property("contentHeight").toReal() > app.view()->height() + 400);
        app.focusSearch();
        app.type("blues");
        // Answered as a draft: the new results are published at once on submission.
        QTRY_COMPARE(app.source.searched.size(), 2);
        app.reply(rows);
        app.key(Qt::Key_Return);
        QTRY_COMPARE(offset(), 0);
        app.key(Qt::Key_Left, Qt::AltModifier);
        QTRY_COMPARE(offset(), 400);
    }

    void filterFocusDoesNotResurface() {
        App app;
        QVERIFY(app.start());
        app.focusSearch();
        app.type("zz");
        app.key(Qt::Key_Return);
        app.reply(catalogMatches());
        QVERIFY(QMetaObject::invokeMethod(app.nav, "showCategory", Q_ARG(QVariant, "album")));
        QVERIFY(app.closed());
        // Grid to grid keeps the header, so nothing consumes the pending focus.
        app.items("category-artist").first()->forceActiveFocus(Qt::TabFocusReason);
        app.key(Qt::Key_Return);
        QCOMPARE(app.category(), QString("artist"));
        app.focusSearch();
        app.type("yy");
        app.key(Qt::Key_Return);
        app.reply(catalogMatches());
        QTest::qWait(50);
        QVERIFY(app.field->hasActiveFocus());
    }

    void libraryChangeSendsOneSearch() {
        App app;
        QVERIFY(app.start());
        QVERIFY(QMetaObject::invokeMethod(app.nav, "visit", Q_ARG(QVariant, "albums"),
                                          Q_ARG(QVariant, QVariantMap{}), Q_ARG(QVariant, "")));
        // The library changes while the albums are still loading.
        emit app.source.libraryChanged();
        app.focusSearch();
        app.type("silence");
        app.key(Qt::Key_Return);
        app.reply(catalogMatches());
        QTest::qWait(50);
        QCOMPARE(app.source.searched.size(), 1);

        // Suggestions of a refreshing query stay selectable.
        app.focusSearch();
        QTRY_COMPARE(app.items("suggestion").size(), 5);
        app.key(Qt::Key_Down);
        emit app.source.libraryChanged();
        QTRY_COMPARE(app.source.searched.size(), 2);
        QCOMPARE(app.items("suggestion").size(), 5);
        QCOMPARE(app.highlighted(), 0);
    }

    void failureRetryAndRefresh() {
        App app;
        QVERIFY(app.start());
        app.focusSearch();
        app.type("jazz");
        app.key(Qt::Key_Return);
        emit app.source.browseFailed(app.source.lastTicket);
        QVERIFY(app.nav->property("searchFailed").toBool());
        QTRY_COMPARE(app.items("retrySearch").size(), 1);
        QVERIFY(app.closed());
        app.click(app.items("retrySearch").first());
        QCOMPARE(app.source.searched.size(), 2);
        app.reply(manyTracks(3), true);
        QTRY_COMPARE(app.items("topMatch").size(), 1);
        QTRY_COMPARE(app.items("mediaRow").size(), 2);
        QCOMPARE(app.items("searchLimit").first()->property("text").toString(),
                 "The source has more results than shown.");

        // A library change refreshes the committed results in place.
        const auto row = app.items("mediaRow").first();
        emit app.source.libraryChanged();
        QTRY_COMPARE(app.source.searched.size(), 3);
        QCOMPARE(app.ui->catalog.count(), 3);
        app.reply(manyTracks(3), true);
        QCOMPARE(app.items("mediaRow").first(), row);
        QCOMPARE(app.history(), 1);
    }

    void selectorFitsTheWindow_data() {
        QTest::addColumn<QString>("style");
        QTest::addColumn<QString>("player");
        QTest::addColumn<QString>("sidebar");
        QTest::addColumn<QString>("density");
        for (const auto *style : {"floating", "fixed"})
            for (const auto *player : {"top", "bottom"})
                for (const auto *sidebar : {"left", "right"})
                    for (const auto *density : {"standard", "compact"})
                        QTest::addRow("%s-%s-%s-%s", style, player, sidebar, density)
                            << QString(style) << QString(player) << QString(sidebar)
                            << QString(density);
    }
    void selectorFitsTheWindow() {
        QFETCH(QString, style);
        QFETCH(QString, player);
        QFETCH(QString, sidebar);
        QFETCH(QString, density);
        QSettings prefs;
        const auto restore = qScopeGuard([&] { prefs.remove("appearance/preferences"); });
        const QVariantMap appearance{{"playerStyle", style},
                                     {"playerPosition", player},
                                     {"sidebarPosition", sidebar},
                                     {"density", density},
                                     {"motion", "off"}};
        prefs.setValue("appearance/preferences", QJsonDocument::fromVariant(appearance).toJson());
        App app;
        QVERIFY(app.start(false, 0, true));
        app.focusSearch();
        app.type("silence");
        QTRY_COMPARE(app.source.searched.size(), 1);
        for (const auto size : {QSize(900, 580), QSize(1600, 900)}) {
            app.window->resize(size);
            app.nav->setProperty("panel", true);
            QTRY_COMPARE(app.window->size(), size);
            auto *body = app.popup->property("contentItem").value<QQuickItem *>();
            QVERIFY(body);
            const auto height = body->height();
            app.reply(catalogMatches());
            QTRY_COMPARE(app.items("suggestion").isEmpty(), false);
            QCOMPARE(body->height(), height);
            const auto sceneBounds = [body] { return body->mapRectToScene(body->boundingRect()); };
            QTRY_VERIFY2(QRectF(QPointF(), QSizeF(size)).contains(sceneBounds()),
                         qPrintable(QString("x=%1 y=%2 w=%3 h=%4")
                                        .arg(sceneBounds().x())
                                        .arg(sceneBounds().y())
                                        .arg(sceneBounds().width())
                                        .arg(sceneBounds().height())));
            const auto bounds = sceneBounds();
            QVERIFY(bounds.top() >= app.field->mapRectToScene(app.field->boundingRect()).bottom());
            auto *dock = app.window->findChild<QQuickItem *>("playerDock");
            if (player == "bottom")
                QVERIFY(!bounds.intersects(dock->mapRectToScene(dock->boundingRect())));
            const auto footer = app.items("showAllResults");
            QCOMPARE(footer.size(), 1);
            QVERIFY(
                bounds.contains(footer.first()->mapRectToScene(footer.first()->boundingRect())));
        }
    }

    // The texts of a popup stay readable, whatever lies behind its glass.
    void glassContrast() {
        App app;
        QVERIFY(app.start());
        QQmlComponent plain(&app.engine);
        plain.setData("import QtQuick\nRectangle { anchors.fill: parent; z: 100 }", QUrl());
        auto *page = app.window->property("contentItem").value<QQuickItem *>();
        const std::unique_ptr<QObject> sheet(
            plain.createWithInitialProperties({{"parent", QVariant::fromValue(page)}}));
        QVERIFY2(sheet, qPrintable(plain.errorString()));
        app.focusSearch();
        app.type("silence");
        QTRY_VERIFY(app.popup->property("opened").toBool());
        auto *body = app.popup->property("contentItem").value<QQuickItem *>();
        auto *glass = app.popup->property("background").value<QQuickItem *>();
        QVERIFY(body && glass);
        body->setOpacity(0);
        // Without the line around the glass.
        const auto area = glass->mapRectToScene(glass->boundingRect()).adjusted(6, 6, -6, -6);
        for (const auto mode : {"dark", "light"}) {
            app.ui->system.setPreference("mode", mode);
            const auto theme = app.ui->system.appearance();
            for (const auto &behind : {"white", "black", "yellow", "red", "blue", "#808080"}) {
                sheet->setProperty("color", QColor(behind));
                QTest::qWait(120);
                const auto image = app.window->grabWindow();
                for (const auto ink : {"text", "secondary"}) {
                    const auto found = contrast::lowest(image, area, theme[ink].value<QColor>());
                    QVERIFY2(found >= 4.5, qPrintable(QString("%1 %2 over %3: %4:1")
                                                          .arg(mode, ink, behind)
                                                          .arg(found, 0, 'f', 2)));
                }
            }
        }
    }

    void demoSearch() {
        App app;
        QVERIFY(app.start(true));
        app.focusSearch();
        app.type("mirage");
        QTRY_COMPARE(app.items("suggestion").size(), 1);
        QCOMPARE(app.page(), QString("home"));
        app.key(Qt::Key_Return);
        QCOMPARE(app.page(), QString("search"));
        QCOMPARE(app.ui->catalog.count(), 1);
        QCOMPARE(app.ui->catalog.first()["title"].toString(), "Mirage");
        QVERIFY(app.source.searched.isEmpty());

        app.key(Qt::Key_Left, Qt::AltModifier);
        QCOMPARE(app.page(), QString("home"));
        QVERIFY(app.field->property("text").toString().isEmpty());
        QVERIFY(QMetaObject::invokeMethod(app.nav, "back", Q_ARG(QVariant, true)));
        QCOMPARE(app.field->property("text").toString(), "mirage");
        QCOMPARE(app.ui->catalog.first()["title"].toString(), "Mirage");
    }
};
QTEST_MAIN(SearchTest)
#include "search.moc"
