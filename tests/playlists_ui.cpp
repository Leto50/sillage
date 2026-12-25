#include "contrast.h"
#include "fake_provider.h"
#include <QJsonDocument>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QSettings>
#include <QSignalSpy>
#include <memory>

// The window with a scripted source that offers playlist editing.
struct Capable : FakeProvider {
    Capable() { hasPlaylists = hasPanels = hasSearch = true; }
};
struct Window {
    Capable source;
    Interface ui{source};
    QQmlApplicationEngine engine;
    QQuickWindow *window = nullptr;
    QObject *nav = nullptr, *menu = nullptr;

    void open(const QSize &size, bool demo = false) {
        source.defer = true;
        source.rights["mine"] = {true, true, true};
        source.rights["shared"] = {true, false, false};
        source.rights["fixed"] = {};
        ui.load(engine, demo);
        QVERIFY(!engine.rootObjects().isEmpty());
        window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window);
        window->resize(size);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        if (!demo)
            source.session.restore();
        nav = find<QObject>("navigation");
        menu = find<QObject>("mediaMenu");
        QVERIFY(nav && menu);
    }
    template <typename T = QQuickItem> T *find(const char *name) {
        return window->findChild<T *>(name);
    }
    // Delegates and popup content belong to the visual tree, not to the object tree.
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
    static Media list(const QString &key, const QString &title) {
        return {key, title, "Owner", "", "playlist"};
    }
    static QList<Media> lists() {
        return {list("mine", "Mine"), list("fixed", "Fixed"), list("shared", "Shared")};
    }
    static QList<Media> rows(const QStringList &keys) {
        QList<Media> result;
        for (const auto &key : keys) {
            Media row{key, "Title " + key, "Artist", "", "track", 60};
            row.playlist = "mine";
            row.entry = QString::number(result.size() + 1);
            result << row;
        }
        return result;
    }
    void visit(const QString &page, const QVariantMap &detail = {}) {
        QVERIFY(QMetaObject::invokeMethod(nav, "visit", Q_ARG(QVariant, page),
                                          Q_ARG(QVariant, detail), Q_ARG(QVariant, "")));
    }
    void openPlaylist(const QString &key, const QList<Media> &rows) {
        visit("detail", list(key, key).view());
        QTRY_VERIFY(source.history.contains(Section::Detail));
        source.answer(Section::Detail, rows);
        QTRY_COMPARE(ui.catalog.count(), int(rows.size()));
    }
    void openMenu(const QVariantMap &media, const QVariant &place = {}) {
        QVERIFY(
            QMetaObject::invokeMethod(menu, "showFor", Q_ARG(QVariant, media),
                                      Q_ARG(QVariant, QVariant::fromValue(window->contentItem())),
                                      Q_ARG(QVariant, QPointF(40, 40)), Q_ARG(QVariant, place)));
        QTRY_VERIFY(menu->property("opened").toBool());
    }
    void write(const char *text) {
        for (; *text; ++text)
            QTest::keyClick(window, *text);
    }
    void click(QQuickItem *item) {
        QVERIFY(item);
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                          item->mapToScene({item->width() / 2, item->height() / 2}).toPoint());
    }
    // The entries of the open menu that lead to another page.
    QStringList destinations() {
        QStringList found;
        for (int index = 0; index < menu->property("count").toInt(); ++index) {
            QQuickItem *choice = nullptr;
            QMetaObject::invokeMethod(menu, "itemAt", Q_RETURN_ARG(QQuickItem *, choice),
                                      Q_ARG(int, index));
            if (choice && choice->isVisible() &&
                choice->property("text").toString().startsWith("Go to"))
                found << choice->property("text").toString();
        }
        return found;
    }
    void pick(const QString &choice) {
        QTRY_VERIFY(item(choice));
        // Let the menu place the entries that it shows.
        QTest::qWait(50);
        click(item(choice));
        QTRY_VERIFY(!menu->property("visible").toBool());
    }
    bool opened(const char *dialog) { return find<QObject>(dialog)->property("opened").toBool(); }
    bool closed(const char *dialog) { return !find<QObject>(dialog)->property("visible").toBool(); }
    bool fits(QQuickItem *item) {
        const auto area = item->mapRectToScene({0, 0, item->width(), item->height()});
        return QRectF(0, 0, window->width(), window->height()).contains(area);
    }
};
const QVariantMap track{{"key", "t"}, {"title", "Song"}, {"artist", "Artist"}, {"kind", "track"}};

class PlaylistUiTest : public QObject {
    Q_OBJECT
  private slots:
    void initTestCase() {
        QCoreApplication::setOrganizationName("SillageTests");
        QQuickStyle::setStyle("Basic");
        qmlRegisterUncreatableType<Provider>("Sillage", 1, 0, "Source", "Énumérations");
        QSettings().setValue("appearance/preferences",
                             QJsonDocument(QJsonObject{{"motion", "off"}}).toJson());
    }
    void choosing_data() {
        QTest::addColumn<QSize>("size");
        QTest::newRow("wide") << QSize(1280, 800);
        QTest::newRow("narrow") << QSize(900, 580);
    }
    void choosing() {
        QFETCH(QSize, size);
        Window w;
        w.open(size);
        w.source.history.clear();
        w.openMenu(track);
        w.pick("addToPlaylistChoice");
        QTRY_VERIFY(w.opened("playlistChooser"));
        auto *list = w.item("playlistChoices");
        QVERIFY(list && list->hasActiveFocus());
        QCOMPARE(w.item("playlistChoicesState")->property("text").toString(), "Loading playlists…");
        w.source.answer(Section::Playlists, Window::lists());
        // Read-only playlists are not offered.
        QTRY_COMPARE(w.shown("playlistChoice").size(), 2);
        QVERIFY(!w.item("playlistChoicesState"));
        for (auto *choice : w.shown("playlistChoice"))
            QVERIFY(w.fits(choice));
        QVERIFY(w.source.edits.isEmpty());
        QTest::keyClick(w.window, Qt::Key_Down);
        QTest::keyClick(w.window, Qt::Key_Return);
        QTRY_VERIFY(w.closed("playlistChooser"));
        QCOMPARE(w.source.edits, QStringList{"add shared t"});
        // Nothing was played.
        QVERIFY(w.source.played.isEmpty() && w.source.actions.isEmpty());

        // Cancelling leaves everything as it was.
        w.openMenu(track);
        w.pick("addToPlaylistChoice");
        QTRY_VERIFY(w.opened("playlistChooser"));
        QTest::keyClick(w.window, Qt::Key_Escape);
        QTRY_VERIFY(w.closed("playlistChooser"));
        QCOMPARE(w.source.edits.size(), 1);
    }
    void filtering() {
        Window w;
        w.open({1280, 800});
        QList<Media> many;
        for (int i = 0; i < 40; ++i) {
            const auto key = "p" + QString::number(i);
            w.source.rights[key] = {true, true, true};
            many << Window::list(key, "List " + QString::number(i));
        }
        w.openMenu(track);
        w.pick("addToPlaylistChoice");
        w.source.answer(Section::Playlists, many);
        QTRY_VERIFY(w.item("playlistFilter"));
        w.item("playlistFilter")->forceActiveFocus();
        w.write("37");
        QTRY_COMPARE(w.shown("playlistChoice").size(), 1);
        QTest::keyClick(w.window, Qt::Key_Return);
        QTRY_VERIFY(w.closed("playlistChooser"));
        QCOMPARE(w.source.edits, QStringList{"add p37 t"});
    }
    void newPlaylist_data() { choosing_data(); }
    void newPlaylist() {
        QFETCH(QSize, size);
        Window w;
        w.open(size);
        w.openMenu(track);
        w.pick("addToPlaylistChoice");
        QTRY_VERIFY(w.opened("playlistChooser"));
        // Let the dialog place its lines.
        QTest::qWait(50);
        w.click(w.item("chooseNewPlaylist"));
        QTRY_VERIFY(w.opened("playlistNaming"));
        auto *name = w.item("playlistName");
        auto *accept = w.item("acceptPlaylistName");
        QVERIFY(name && name->hasActiveFocus() && accept && w.fits(accept));
        QTest::keyClick(w.window, Qt::Key_Space);
        QVERIFY(!accept->isEnabled());
        QTest::keyClick(w.window, Qt::Key_Return);
        QVERIFY(w.source.edits.isEmpty() && w.opened("playlistNaming"));
        w.write("Road");
        QTest::keyClick(w.window, Qt::Key_Return);
        QTRY_VERIFY(w.closed("playlistNaming"));
        QCOMPARE(w.source.edits, QStringList{"create Road"});
        w.source.rights["road"] = {true, true, true};
        emit w.source.playlistEdited(w.source.edit, Window::list("road", "Road"), 0);
        QCOMPARE(w.source.edits.last(), "add road t");
        // An empty playlist opens, so that it can be filled.
        emit w.source.playlistEdited(w.source.edit, {}, 1);
        w.visit("playlists");
        // The sidebar has the button beside the playlists. The page has one only without it.
        QTRY_VERIFY(w.item("newPlaylist"));
        QVERIFY(w.fits(w.item("newPlaylist")));
        QVERIFY(!w.item("createPlaylist"));
        w.click(w.item("toggleSidebar"));
        QTRY_VERIFY(w.item("createPlaylist"));
        QTRY_VERIFY(w.fits(w.item("createPlaylist")));
        QVERIFY(!w.item("newPlaylist") || !w.item("newPlaylist")->isEnabled());
        w.click(w.item("createPlaylist"));
        QTRY_VERIFY(w.opened("playlistNaming"));
        w.write("Empty");
        w.click(w.item("acceptPlaylistName"));
        emit w.source.playlistEdited(w.source.edit, Window::list("empty", "Empty"), 0);
        QCOMPARE(w.nav->property("page").toString(), "detail");
        QCOMPARE(w.nav->property("detail").toMap()["key"].toString(), "empty");
    }
    void occurrences() {
        Window w;
        w.open({1280, 800});
        QStringList keys;
        for (int i = 0; i < 60; ++i)
            keys << (i % 2 ? "same" : "k" + QString::number(i));
        w.openPlaylist("mine", Window::rows(keys));
        auto *page = w.item("trackPage");
        QVERIFY(page);
        // A page starts at its top once it is ready.
        QTest::qWait(50);
        page->setProperty("currentIndex", 45);
        QVERIFY(
            QMetaObject::invokeMethod(page, "positionViewAtIndex", Q_ARG(int, 40), Q_ARG(int, 0)));
        const auto position = page->property("contentY").toReal();
        QVERIFY(position > 0);
        QSignalSpy resets(&w.ui.catalog, &Catalog::modelReset);
        // Same track on every other row: the menu names this one.
        auto row = Window::rows(keys)[43].view();
        w.openMenu(row);
        w.pick("removeFromPlaylistChoice");
        QCOMPARE(w.source.edits, QStringList{"remove mine 44 same"});
        QCOMPARE(w.ui.catalog.count(), 60);
        // The rows on screen are outdated until the source answers.
        w.openMenu(row);
        QVERIFY(!w.item("removeFromPlaylistChoice")->isEnabled());
        w.menu->setProperty("visible", false);
        emit w.source.playlistEdited(w.source.edit, {}, 0);
        keys.removeAt(43);
        emit w.source.libraryChanged();
        QTRY_VERIFY(w.source.history.contains(Section::Detail));
        w.source.answer(Section::Detail, Window::rows(keys));
        QTRY_COMPARE(w.ui.catalog.count(), 59);
        QCOMPARE(resets.size(), 0);
        QVERIFY(qAbs(page->property("contentY").toReal() - position) <= 1);
        QTRY_COMPARE(page->property("currentIndex").toInt(), 44);
        QVERIFY(w.source.played.isEmpty() && w.source.actions.isEmpty());
    }
    void readOnly() {
        Window w;
        w.open({1280, 800});
        auto rows = Window::rows({"a"});
        rows[0].playlist = "fixed";
        w.openPlaylist("fixed", rows);
        QTRY_VERIFY(w.item("featuredDetails"));
        const auto tells = [](auto &&self, QQuickItem *item) -> bool {
            return item->isVisible() &&
                   (item->property("text").toString().contains("Read-only") ||
                    std::ranges::any_of(item->childItems(),
                                        [&](QQuickItem *child) { return self(self, child); }));
        };
        QVERIFY(tells(tells, w.item("featuredDetails")));
        w.openMenu(rows[0].view());
        QVERIFY(w.item("addToPlaylistChoice"));
        QVERIFY(!w.item("removeFromPlaylistChoice"));
        w.menu->setProperty("visible", false);
        w.openMenu(Window::list("fixed", "Fixed").view());
        QVERIFY(!w.item("renamePlaylistChoice") && !w.item("deletePlaylistChoice"));
        w.menu->setProperty("visible", false);
        // Rights that arrive or change while the menu is open apply at once.
        w.openMenu(Window::list("shared", "Shared").view());
        QVERIFY(!w.item("deletePlaylistChoice"));
        w.source.rights["shared"].erase = true;
        emit w.source.mediaActionsChanged();
        QTRY_VERIFY(w.item("deletePlaylistChoice"));
    }
    // A click opens the entry itself, so its menu only leads elsewhere.
    void destinations() {
        Window w;
        w.open({1280, 800});
        const QVariantMap artist{{"key", "r"}, {"title", "Artist"}, {"kind", "artist"}};
        const QVariantMap album{
            {"key", "l"}, {"title", "Album"}, {"kind", "album"}, {"artists", QVariantList{artist}}};
        auto song = track;
        song["album"] = album;
        song["artists"] = QVariantList{artist};
        const QList<std::pair<QVariantMap, QStringList>> menus{
            {Window::list("mine", "Mine").view(), {}},
            {artist, {}},
            {album, {"Go to Artist"}},
            {song, {"Go to song", "Go to album", "Go to Artist"}}};
        const auto leads = [&](const QVariantMap &media, const QStringList &expected,
                               const QVariant &place = {}) {
            w.openMenu(media, place);
            QTRY_COMPARE(w.destinations(), expected);
            w.menu->setProperty("visible", false);
        };
        for (const auto &[media, expected] : menus)
            leads(media, expected);

        // Nothing leads to the page that is open already.
        w.visit("detail", album);
        leads(song, {"Go to song", "Go to Artist"});
        // A source may name the album differently, or not at all. The rows of its page belong to
        // it.
        auto other = song;
        other["album"] = QVariantMap{{"key", "l2"}, {"title", "Album"}, {"kind", "album"}};
        leads(other, {"Go to song", "Go to album", "Go to Artist"});
        leads(other, {"Go to song", "Go to Artist"}, QVariantMap{{"page", true}});
        w.visit("detail", artist);
        leads(song, {"Go to song", "Go to album"});
        leads(album, {});
        w.visit("track", song);
        leads(song, {"Go to album", "Go to Artist"});
        w.visit("albums");
        leads(song, {"Go to song", "Go to album", "Go to Artist"});
    }
    void unsupported() {
        Window w;
        w.open({1280, 800});
        w.source.mayCreate = false;
        emit w.source.mediaActionsChanged();
        w.visit("playlists");
        QVERIFY(!w.item("createPlaylist") && !w.item("newPlaylist"));
        FakeProvider plain;
        Interface ui(plain);
        QVERIFY(!ui.editor.canCreate() && !ui.editor.accepts("track"));
    }
    void renaming() {
        Window w;
        w.open({1280, 800});
        w.openPlaylist("mine", Window::rows({"a"}));
        w.openMenu(w.nav->property("detail").toMap());
        w.pick("renamePlaylistChoice");
        QTRY_VERIFY(w.opened("playlistNaming"));
        // The same name changes nothing.
        QVERIFY(!w.item("acceptPlaylistName")->isEnabled());
        w.write("Other");
        QTest::keyClick(w.window, Qt::Key_Return);
        QCOMPARE(w.source.edits, QStringList{"rename mine Other"});
        // The title waits for the source.
        QCOMPARE(w.nav->property("detail").toMap()["title"].toString(), "mine");
        emit w.source.playlistEdited(w.source.edit, Window::list("mine", "Other"), 0);
        QCOMPARE(w.nav->property("detail").toMap()["title"].toString(), "Other");
        // A refusal keeps it.
        w.openMenu(w.nav->property("detail").toMap());
        w.pick("renamePlaylistChoice");
        QTRY_VERIFY(w.opened("playlistNaming"));
        w.write("Third");
        QTest::keyClick(w.window, Qt::Key_Return);
        emit w.source.playlistEditFailed(w.source.edit);
        QCOMPARE(w.nav->property("detail").toMap()["title"].toString(), "Other");
    }
    void deleting_data() { choosing_data(); }
    void deleting() {
        QFETCH(QSize, size);
        Window w;
        w.open(size);
        w.visit("albums");
        w.openPlaylist("mine", Window::rows({"a"}));
        const auto ask = [&] {
            w.openMenu(w.nav->property("detail").toMap());
            w.pick("deletePlaylistChoice");
            QTRY_VERIFY(w.opened("playlistErasing"));
        };
        ask();
        // Enter keeps the playlist.
        QVERIFY(w.item("keepPlaylist")->hasActiveFocus());
        QVERIFY(w.fits(w.item("erasePlaylist")));
        QTest::keyClick(w.window, Qt::Key_Return);
        QTRY_VERIFY(w.closed("playlistErasing"));
        ask();
        QTest::keyClick(w.window, Qt::Key_Escape);
        QTRY_VERIFY(w.closed("playlistErasing"));
        QVERIFY(w.source.edits.isEmpty());
        ask();
        QTest::keyClick(w.window, Qt::Key_Tab);
        QVERIFY(w.item("erasePlaylist")->hasActiveFocus());
        QTest::keyClick(w.window, Qt::Key_Return);
        QCOMPARE(w.source.edits, QStringList{"delete mine"});
        QCOMPARE(w.nav->property("page").toString(), "detail");
        emit w.source.playlistEditFailed(w.source.edit);
        QCOMPARE(w.nav->property("page").toString(), "detail");
        ask();
        w.click(w.item("erasePlaylist"));
        emit w.source.playlistEdited(w.source.edit, {}, 0);
        // Back to where the user came from, and the deleted page is gone from history.
        QCOMPARE(w.nav->property("page").toString(), "albums");
    }
    void dialogsInTheWindow_data() {
        QTest::addColumn<QSize>("size");
        QTest::newRow("smallest") << QSize(900, 580);
        QTest::newRow("largest") << QSize(1892, 1004);
    }
    void dialogsInTheWindow() {
        QFETCH(QSize, size);
        Window w;
        w.open(size);
        auto *dialogs = w.find<QObject>("playlistDialogs");
        QVERIFY(dialogs);
        const auto check = [&](const char *dialog, const QStringList &buttons) {
            QTRY_VERIFY(w.opened(dialog));
            auto *pane = w.find<QObject>(dialog)->property("background").value<QQuickItem *>();
            QVERIFY(pane && w.fits(pane));
            // In the middle, and as wide as the text needs, not as the window allows.
            const auto area = pane->mapRectToScene(pane->boundingRect());
            QVERIFY(qAbs(area.center().x() - w.window->width() / 2.) <= 1);
            QVERIFY(area.width() <= 440);
            qreal line = -1;
            for (const auto &name : buttons) {
                auto *button = w.item(name);
                QVERIFY(button);
                const auto place = button->mapRectToScene(button->boundingRect());
                QVERIFY(area.contains(place));
                QVERIFY(line < 0 || line == place.top());
                line = place.top();
            }
            QTest::keyClick(w.window, Qt::Key_Escape);
            QTRY_VERIFY(w.closed(dialog));
        };
        // More playlists than the window can show.
        QList<Media> many;
        for (int index = 0; index < 60; ++index) {
            const auto key = QString("list%1").arg(index);
            w.source.rights[key] = {true, true, true};
            many << Window::list(key, "Playlist with a long name number " + QString::number(index));
        }
        w.openMenu(track);
        w.pick("addToPlaylistChoice");
        w.source.answer(Section::Playlists, many);
        QTRY_VERIFY(w.item("playlistChoice"));
        // No row has a ring before the arrow keys are used.
        auto *row = w.item("playlistChoice");
        QTRY_VERIFY(row->property("lit").toBool());
        QVERIFY(!row->property("ringed").toBool());
        QTest::keyClick(w.window, Qt::Key_Down);
        QTRY_VERIFY(w.shown("playlistChoice").at(1)->property("ringed").toBool());
        QVERIFY(!row->property("lit").toBool());
        QVERIFY(w.item("chooseNewPlaylist"));
        check("playlistChooser", {"cancelPlaylistChoice"});

        const auto list = Window::list("mine", QString(180, 'w')).view();
        QVERIFY(QMetaObject::invokeMethod(dialogs, "rename", Q_ARG(QVariant, list)));
        check("playlistNaming", {"cancelPlaylistName", "acceptPlaylistName"});
        QVERIFY(QMetaObject::invokeMethod(dialogs, "erase", Q_ARG(QVariant, list)));
        QVERIFY(w.item("erasePlaylist")->property("danger").toBool());
        check("playlistErasing", {"keepPlaylist", "erasePlaylist"});
        QVERIFY(w.source.edits.isEmpty());
    }
    void dialogContrast() {
        // A dialog may open over a bright cover or a dark one, in both themes.
        Window w;
        w.open({1280, 800});
        QQmlComponent plain(&w.engine);
        plain.setData("import QtQuick\nRectangle { anchors.fill: parent; z: 100 }", QUrl());
        auto *page = w.window->property("contentItem").value<QQuickItem *>();
        const std::unique_ptr<QObject> sheet(
            plain.createWithInitialProperties({{"parent", QVariant::fromValue(page)}}));
        QVERIFY2(sheet, qPrintable(plain.errorString()));
        auto *dialogs = w.find<QObject>("playlistDialogs");
        QVERIFY(dialogs &&
                QMetaObject::invokeMethod(dialogs, "create", Q_ARG(QVariant, QVariant())));
        QTRY_VERIFY(w.opened("playlistNaming"));
        auto *naming = w.find<QObject>("playlistNaming");
        auto *pane = naming->property("background").value<QQuickItem *>();
        auto *field = w.item("playlistName");
        QVERIFY(pane && field);
        // The glass above the title, then the ground of the field without its words.
        field->setProperty("placeholderText", "");
        field->setProperty("cursorVisible", false);
        const auto top = pane->mapRectToScene(QRectF(24, 6, pane->width() - 48, 14));
        const auto well = field->mapRectToScene(field->boundingRect()).adjusted(18, 6, -18, -6);
        for (const auto mode : {"dark", "light"}) {
            w.ui.system.setPreference("mode", mode);
            const auto theme = w.ui.system.appearance();
            for (const auto &behind : {"white", "black", "yellow", "red", "blue", "#808080"}) {
                sheet->setProperty("color", QColor(behind));
                QTest::qWait(120);
                const auto image = w.window->grabWindow();
                for (const auto ink : {"text", "secondary"}) {
                    for (const auto &area : {top, well}) {
                        const auto found =
                            contrast::lowest(image, area, theme[ink].value<QColor>());
                        QVERIFY2(found >= 4.5, qPrintable(QString("%1 %2 over %3: %4:1")
                                                              .arg(mode, ink, behind)
                                                              .arg(found, 0, 'f', 2)));
                    }
                }
            }
        }
        w.ui.system.setPreference("mode", "dark");
    }
    void sourceChange() {
        Window w;
        w.open({1280, 800});
        w.openMenu(track);
        w.pick("addToPlaylistChoice");
        QTRY_VERIFY(w.opened("playlistChooser"));
        const int stale = w.source.lastTicket;
        w.source.session.connection = Connection::Offline;
        emit w.source.session.changed();
        QTRY_VERIFY(w.closed("playlistChooser"));
        w.source.session.restore();
        emit w.source.results(stale, Window::lists(), false);
        QCOMPARE(w.ui.editor.choiceModel()->count(), 0);
    }
    void fullscreen() {
        Window w;
        w.open({1280, 800});
        Timeline now;
        now.state = Transport::Playing;
        now.current = {"t", "Song", "Artist", "", "track", 60};
        emit w.source.timeline(now);
        QVERIFY(QMetaObject::invokeMethod(w.window, "enterImmersive"));
        QTRY_VERIFY(w.window->property("immersive").toBool());
        w.openMenu(track);
        w.pick("addToPlaylistChoice");
        QTRY_VERIFY(w.opened("playlistChooser"));
        // Escape closes the dialog, not the fullscreen player.
        QTest::keyClick(w.window, Qt::Key_Escape);
        QTRY_VERIFY(w.closed("playlistChooser"));
        QVERIFY(w.window->property("immersive").toBool());
        QTest::keyClick(w.window, Qt::Key_Escape);
        QTRY_VERIFY(!w.window->property("immersive").toBool());
    }
    void demo() {
        Window w;
        w.open({1280, 800}, true);
        // Let the home page finish before leaving it.
        QTest::qWait(300);
        auto *store = w.nav->property("playlists").value<QObject *>();
        QVERIFY(store);
        QVERIFY(QMetaObject::invokeMethod(store, "create", Q_ARG(QVariant, "Demo"),
                                          Q_ARG(QVariant, QVariantList{})));
        QCOMPARE(w.nav->property("page").toString(), "detail");
        const auto made = w.nav->property("detail").toMap();
        QCOMPARE(made["title"].toString(), "Demo");
        w.openMenu(track);
        w.pick("addToPlaylistChoice");
        QTRY_VERIFY(w.opened("playlistChooser"));
        QTest::keyClick(w.window, Qt::Key_Return);
        QCOMPARE(w.ui.catalog.count(), 1);
        QVERIFY(QMetaObject::invokeMethod(store, "erase", Q_ARG(QVariant, made)));
        QVERIFY(w.nav->property("detail").toMap()["key"] != made["key"]);
        QVERIFY(w.source.edits.isEmpty());
    }
};
QTEST_MAIN(PlaylistUiTest)
#include "playlists_ui.moc"
