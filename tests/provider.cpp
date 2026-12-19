#include "fake_provider.h"
#include "theme.h"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QQmlProperty>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QSaveFile>
#include <QScopeGuard>
#include <QSettings>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

class ProviderTest : public QObject {
    Q_OBJECT

    static bool saveTheme(const QString &path, const QByteArray &contents) {
        QSaveFile file(path);
        return file.open(QIODevice::WriteOnly) && file.write(contents) == contents.size() &&
               file.commit();
    }
    // The text item of a lyric line.
    static QQuickItem *lyricText(QQuickItem *line) {
        for (auto child : line ? line->childItems() : QList<QQuickItem *>())
            if (child->property("lineCount").isValid())
                return child;
        return nullptr;
    }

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
        auto *content = root->findChild<QObject *>("pageContent");
        QVERIFY(content);
        QList<Media> tracks;
        for (int i = 0; i < 80; ++i)
            tracks.append({QString::number(i), "Title", "Artist", "", "track"});
        const QList<Media> albums{{"album", "Album", "", "", "album"}};
        // Home shelves have their own suite. This one covers paginated library pages.
        QVERIFY(QMetaObject::invokeMethod(nav, "visit", Q_ARG(QVariant, "tracks"),
                                          Q_ARG(QVariant, QVariantMap{}), Q_ARG(QVariant, "")));
        QPointer<QQuickItem> view = content->property("item").value<QQuickItem *>();
        QVERIFY(view);
        QSignalSpy reset(&ui.catalog, &Catalog::modelReset);
        const int stale = source.lastTicket;
        QVERIFY(QMetaObject::invokeMethod(nav, "refresh"));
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
        QCOMPARE(content->property("item").value<QQuickItem *>(), view.data());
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
        // The sidebar playlists, then the four library shelves.
        QTRY_COMPARE(source.requests.size(), 5);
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
        QCOMPARE(source.requests.size(), 5);
        QCOMPARE(source.actions.size(), 1);
        QCOMPARE(source.played, "opaque");
        ui.session.connection = Connection::Offline;
        emit ui.session.changed();
        QCOMPARE(nav->property("page").toString(), "settings");
        QVERIFY(p.time.current.key.isEmpty());
        QVERIFY(!p.canPlay());
    }
    void themeValidation() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const auto path = directory.filePath("theme.json");
        for (auto file : {"../themes/lagune.json", "../themes/papier.json"}) {
            const auto example = QFINDTESTDATA(file);
            QVERIFY(!example.isEmpty());
            const auto parsed = Theme::read(example);
            QVERIFY2(parsed.diagnostics.isEmpty(), qPrintable(parsed.diagnostics.join(' ')));
        }
        const auto defaults = Theme::read(path);
        QVERIFY(defaults.diagnostics.isEmpty());
        QCOMPARE(defaults.values.value("background").value<QColor>(), QColor("#000000"));
        QCOMPARE(defaults.values.value("accent").value<QColor>(), QColor("#fea82f"));
        QCOMPARE(defaults.values.value("focus").value<QColor>(), QColor("#63a6ff"));

        QVERIFY(saveTheme(path, R"({
            "background":"#80123456","duration":0,"radius":0,"size":18,
            "showSidebar":false,"showPlayer":false,"showVolume":false,
            "sidebarPosition":"right","accent":"#72e0ce"
        })"));
        const auto legacy = Theme::read(path);
        QCOMPARE(legacy.diagnostics.size(), 7);
        QCOMPARE(legacy.values["background"], defaults.values["background"]);
        QCOMPARE(legacy.values["sidebarPosition"].toString(), "right");
        QCOMPARE(legacy.values["accent"].value<QColor>(), QColor("#72e0ce"));
        for (auto key : {"duration", "size", "radius", "showSidebar", "showPlayer", "showVolume"})
            QVERIFY(!legacy.values.contains(key));

        QVERIFY(saveTheme(path, R"({
            "version":2,"accent":"blue","text":"black","focus":"transparent","surface":"white",
            "secondary":"black","blur":"true","playerPosition":"corner","font":"No such font 25",
            "unknown":true,"speed":"fast","motion":"reduced","showBackdrop":false
        })"));
        const auto invalid = Theme::read(path);
        QVERIFY(!invalid.diagnostics.isEmpty());
        for (auto key :
             {"text", "surface", "secondary", "accent", "focus", "blur", "playerPosition", "font"})
            QCOMPARE(invalid.values.value(key), defaults.values.value(key));
        QCOMPARE(invalid.values["speed"].toString(), "fast");
        QCOMPARE(invalid.values["motion"].toString(), "reduced");
        QVERIFY(!invalid.values["showBackdrop"].toBool());

        for (const QByteArray contents :
             {QByteArray(R"({"version":3,"accent":"blue"})"), QByteArray(R"({"version":"1"})"),
              QByteArray("{"), QByteArray("[]"), QByteArray("{}").leftJustified(65537)}) {
            QVERIFY(saveTheme(path, contents));
            const auto rejected = Theme::read(path);
            QCOMPARE(rejected.diagnostics.size(), 1);
            QCOMPARE(rejected.values, Theme::read("", {{"mode", "custom"}}).values);
        }
    }
    void liveTheme() {
        QTemporaryDir config;
        QVERIFY(config.isValid());
        const auto previousConfig = qgetenv("XDG_CONFIG_HOME");
        const auto previousAppName = QCoreApplication::applicationName();
        const auto restoreConfig = qScopeGuard([&] {
            QCoreApplication::setApplicationName(previousAppName);
            if (previousConfig.isNull())
                qunsetenv("XDG_CONFIG_HOME");
            else
                qputenv("XDG_CONFIG_HOME", previousConfig);
        });
        qputenv("XDG_CONFIG_HOME", QFile::encodeName(config.path()));
        QCoreApplication::setApplicationName("provider_theme_test");

        FakeProvider source;
        source.defer = true;
        source.hasSearch = true;
        source.hasPanels = true;
        Interface ui(source);
        auto &system = ui.system;
        QVERIFY(system.appearancePath().startsWith(config.path() + "/"));
        QQmlApplicationEngine engine;
        ui.load(engine, false);
        QVERIFY(!engine.rootObjects().isEmpty());
        auto window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        auto nav = window->findChild<QObject *>("navigation");
        auto field = window->findChild<QQuickItem *>("searchField");
        auto stage = window->findChild<QQuickItem *>("stage");
        auto sidebar = window->findChild<QQuickItem *>("sidebar");
        auto dock = window->findChild<QQuickItem *>("playerDock");
        auto panel = window->findChild<QQuickItem *>("rightPanel");
        auto content = window->findChild<QQuickItem *>("pageContent");
        QVERIFY(nav && field && stage && sidebar && dock && panel && content);

        ui.session.restore();
        QVERIFY(QMetaObject::invokeMethod(nav, "visit", Q_ARG(QVariant, "search"),
                                          Q_ARG(QVariant, QVariantMap{}), Q_ARG(QVariant, "jazz")));
        QVERIFY(QMetaObject::invokeMethod(nav, "showCategory", Q_ARG(QVariant, "track")));
        QPointer<QQuickItem> view = content->property("item").value<QQuickItem *>();
        QVERIFY(view);
        QList<Media> matches;
        for (int i = 0; i < 80; ++i)
            matches.append({QString::number(i), "Title", "Artist", "", "track", 45});
        emit source.results(source.lastTicket, matches, false);
        source.play(matches.at(24).key, "", false);
        const auto playing = ui.playback.time;
        const auto requests = source.requests;
        const auto history = nav->property("history").toList();
        QTRY_COMPARE(view->property("count").toInt(), 80);
        // Let the landing reset run before positioning the populated search results.
        QCoreApplication::processEvents();
        QTRY_COMPARE(content->opacity(), 1);
        view->setProperty("currentIndex", 24);
        auto row = view->property("currentItem").value<QQuickItem *>();
        QVERIFY(row);
        view->setProperty("contentY", row->y() + 8);
        QVERIFY(QMetaObject::invokeMethod(view.data(), "forceLayout"));
        QTRY_COMPARE(view->property("contentY").toReal(), row->y() + 8);

        QSignalSpy changed(&system, &System::themeChanged);
        const auto path = system.appearancePath();
        QVERIFY(QDir().mkpath(QFileInfo(path).absolutePath()));
        QVERIFY(saveTheme(path, R"({
            "version":1,"background":"#112233","density":"compact","sidebarWidth":232,
            "sidebarPosition":"right","playerPosition":"top","motion":"off"
        })"));
        QTRY_COMPARE(changed.size(), 1);
        QTRY_COMPARE(stage->property("color").value<QColor>(), QColor("#112233"));
        QCOMPARE(stage->x(), 0);
        QCOMPARE(sidebar->width(), 196);
        QCOMPARE(sidebar->x() + sidebar->width(), window->width());
        QVERIFY(dock->y() < stage->height() / 2);
        QCOMPARE(content->property("item").value<QQuickItem *>(), view.data());
        QCOMPARE(view->property("currentIndex").toInt(), 24);
        QTRY_COMPARE(view->property("contentY").toReal(), row->y() + 8);
        QCOMPARE(nav->property("page").toString(), "search");
        QCOMPARE(nav->property("query").toString(), "jazz");
        QCOMPARE(field->property("text").toString(), "jazz");
        QCOMPARE(nav->property("history").toList(), history);
        QCOMPARE(source.requests, requests);
        QCOMPARE(ui.playback.time, playing);
        QVERIFY(source.actions.isEmpty());

        QVERIFY(QMetaObject::invokeMethod(nav, "showPanel", Q_ARG(QVariant, false)));
        QCOMPARE(panel->width(), 310);
        QVERIFY(QMetaObject::invokeMethod(nav, "visit", Q_ARG(QVariant, "settings"),
                                          Q_ARG(QVariant, QVariantMap{}), Q_ARG(QVariant, "")));
        QCOMPARE(content->opacity(), 1);
        QVERIFY(saveTheme(path, R"({
            "version":1,"duration":0,"showPlayer":false,"showSidebar":false,"size":99
        })"));
        QTRY_COMPARE(changed.size(), 2);
        QVERIFY(dock->isVisible());
        QCOMPARE(sidebar->width(), 214);
        auto diagnostics = window->findChild<QQuickItem *>("themeDiagnostics");
        QVERIFY(diagnostics && diagnostics->isVisible());
        QVERIFY(diagnostics->property("text").toString().contains("size"));
        QCOMPARE(ui.playback.time, playing);
        QFile edited(path);
        QVERIFY(edited.open(QIODevice::WriteOnly | QIODevice::Truncate));
        QVERIFY(edited.write(R"({"version":2,"motion":"off","playerStyle":"fixed"})") > 0);
        edited.close();
        QTRY_COMPARE(changed.size(), 3);
        QCOMPARE(dock->width(), window->width());
        QVERIFY(system.appearanceDiagnostics().isEmpty());
        QVERIFY(QFile::remove(path));
        QTRY_COMPARE(changed.size(), 4);
        QVERIFY(dock->isVisible());
        QCOMPARE(stage->property("color").value<QColor>(), QColor("#000000"));

        QVERIFY(QMetaObject::invokeMethod(nav, "visit", Q_ARG(QVariant, "albums"),
                                          Q_ARG(QVariant, QVariantMap{}), Q_ARG(QVariant, "")));
        auto grid = window->findChild<QQuickItem *>("libraryGrid");
        QVERIFY(grid);
        auto albums = matches;
        for (auto &album : albums)
            album.kind = "album";
        emit source.results(source.lastTicket, albums, false);
        QTRY_COMPARE(grid->property("count").toInt(), 80);
        QCoreApplication::processEvents();
        grid->setProperty("currentIndex", 30);
        auto card = grid->property("currentItem").value<QQuickItem *>();
        QVERIFY(card);
        grid->setProperty("contentY", card->y() + 8);
        QVERIFY(QMetaObject::invokeMethod(grid, "forceLayout"));
        int firstVisible = -1;
        QVERIFY(QMetaObject::invokeMethod(grid, "indexAt", Q_RETURN_ARG(int, firstVisible),
                                          Q_ARG(qreal, 1),
                                          Q_ARG(qreal, grid->property("contentY").toReal())));
        QVERIFY(firstVisible >= 0);
        const auto cellWidth = grid->property("cellWidth").toReal();
        QVERIFY(saveTheme(path, R"({"version":2,"motion":"off","density":"compact"})"));
        QTRY_COMPARE(changed.size(), 5);
        QVERIFY(grid->property("cellWidth").toReal() < cellWidth);
        QCOMPARE(grid->property("currentIndex").toInt(), 30);
        QQuickItem *firstCard = nullptr;
        QVERIFY(QMetaObject::invokeMethod(
            grid, "itemAtIndex", Q_RETURN_ARG(QQuickItem *, firstCard), Q_ARG(int, firstVisible)));
        QVERIFY(firstCard);
        QTRY_VERIFY_WITH_TIMEOUT(qAbs(grid->property("contentY").toReal() - firstCard->y() - 8) < 1,
                                 1000);
        QCOMPARE(ui.playback.time, playing);
    }
    void layoutPreferences() {
        const auto previous = QCoreApplication::applicationName();
        QCoreApplication::setApplicationName("layout_preferences_test");
        QSettings prefs;
        prefs.clear();
        const auto restore = qScopeGuard([&] {
            prefs.clear();
            QCoreApplication::setApplicationName(previous);
        });
        prefs.setValue("appearance/showSidebar", false);
        prefs.setValue("appearance/compact", true);
        prefs.setValue("appearance/animations", false);
        prefs.setValue("appearance/accent", "#72e0ce");
        FakeProvider source;
        source.hasPanels = source.hasSearch = true;
        Interface ui(source);
        auto &system = ui.system;
        QCOMPARE(system.appearance()["density"].toString(), "compact");
        QCOMPARE(system.appearance()["motion"].toString(), "off");
        QCOMPARE(system.appearance()["accent"].value<QColor>(), QColor("#72e0ce"));
        QQmlApplicationEngine engine;
        ui.load(engine, false);
        QVERIFY(!engine.rootObjects().isEmpty());
        auto window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window && QTest::qWaitForWindowExposed(window));
        ui.session.restore();
        auto nav = window->findChild<QObject *>("navigation");
        auto dock = window->findChild<QQuickItem *>("playerDock");
        auto side = window->findChild<QQuickItem *>("sidebar");
        auto stage = window->findChild<QQuickItem *>("stage");
        auto panel = window->findChild<QQuickItem *>("rightPanel");
        auto field = window->findChild<QQuickItem *>("searchField");
        auto volume = window->findChild<QQuickItem *>("volumeSlider");
        QVERIFY(nav && dock && side && stage && panel && field && volume);
        field->forceActiveFocus();
        const auto bounds = [](QQuickItem *item) {
            return item->mapRectToScene(item->boundingRect());
        };
        for (int mask = 0; mask < 16; ++mask) {
            bool fixed = mask & 1, top = mask & 2, right = mask & 4, compact = mask & 8;
            system.setPreference("playerStyle", fixed ? "fixed" : "floating");
            system.setPreference("playerPosition", top ? "top" : "bottom");
            system.setPreference("sidebarPosition", right ? "right" : "left");
            system.setPreference("density", compact ? "compact" : "standard");
            for (auto size : {QSize(900, 580), QSize(1121, 720), QSize(1320, 820)}) {
                window->resize(size);
                for (int state = 0; state < 3; ++state) {
                    nav->setProperty("outputs", state == 2);
                    nav->setProperty("panel", state != 0);
                    QCoreApplication::processEvents();
                    QVERIFY(field->hasActiveFocus() && field->isVisible());
                    QVERIFY(side->width() > 0 && dock->isVisible() && volume->isVisible());
                    QCOMPARE(side->x() > 0, right);
                    QCOMPARE(dock->y() < window->height() / 2, top);
                    QCOMPARE(dock->width() == window->width(), fixed);
                    QCOMPARE(panel->isVisible(), state != 0);
                    QVERIFY(!bounds(side).intersects(bounds(dock)));
                    QVERIFY(!state || !bounds(panel).intersects(bounds(dock)));
                    QVERIFY(fixed ? !bounds(stage).intersects(bounds(dock))
                                  : bounds(stage).contains(bounds(dock)));
                    QTRY_VERIFY_WITH_TIMEOUT(bounds(dock).contains(bounds(volume)), 250);
                }
            }
        }
        auto effect = window->findChild<QQuickItem *>("backdropEffect");
        auto artwork = window->findChild<QQuickItem *>("backdrop");
        QVERIFY(artwork && effect);
        system.setPreference("blur", false);
        QVERIFY(!effect->property("active").toBool());
        QVERIFY(system.appearance()["showBackdrop"].toBool());
        system.setPreference("showBackdrop", false);
        QVERIFY(artwork->property("source").toUrl().isEmpty());
        System restored(source);
        QCOMPARE(restored.appearance(), system.appearance());
        QVERIFY(!restored.appearance()["blur"].toBool());
        QVERIFY(!prefs.contains("appearance/showSidebar"));
        QVERIFY(QMetaObject::invokeMethod(nav, "visit", Q_ARG(QVariant, "settings"),
                                          Q_ARG(QVariant, QVariantMap{}), Q_ARG(QVariant, "")));
        // The settings page shown before the connection may still wait for its deletion.
        QTRY_COMPARE(window->findChildren<QQuickItem *>("preferencesPage").size(), 1);
        auto page = window->findChild<QQuickItem *>("preferencesPage");
        auto reset = window->findChild<QQuickItem *>("resetAppearance");
        auto input = window->findChild<QQuickItem *>("input-accent");
        auto apply = window->findChild<QQuickItem *>("apply-accent");
        QVERIFY(page && reset && input && apply);
        input->setProperty("text", "#ffaaee");
        QVERIFY(QMetaObject::invokeMethod(apply, "clicked"));
        QCOMPARE(system.appearance()["accent"].value<QColor>(), QColor("#ffaaee"));
        QVERIFY(QMetaObject::invokeMethod(reset, "clicked"));
        QCOMPARE(window->findChild<QQuickItem *>("preferencesPage"), page);
        QCOMPARE(system.appearance(), Theme::read("").values);
        System fresh(source);
        QCOMPARE(fresh.appearance(), Theme::read("").values);
    }
    void discordSettings() {
        const auto previous = QCoreApplication::applicationName();
        QCoreApplication::setApplicationName("discord_settings_test");
        QSettings prefs;
        prefs.clear();
        const auto restore = qScopeGuard([&] {
            prefs.clear();
            QCoreApplication::setApplicationName(previous);
        });
        FakeProvider source;
        // Never started, so the test cannot reach the desktop's Discord client.
        Interface ui(source);
        QQmlApplicationEngine engine;
        ui.load(engine, false);
        QVERIFY(!engine.rootObjects().isEmpty());
        auto window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window && QTest::qWaitForWindowExposed(window));
        const std::function<QQuickItem *(QQuickItem *, const QString &)> find =
            [&](QQuickItem *item, const QString &name) -> QQuickItem * {
            if (item->objectName() == name)
                return item;
            for (auto *child : item->childItems())
                if (auto *match = find(child, name))
                    return match;
            return nullptr;
        };
        const auto item = [&](const char *name) { return find(window->contentItem(), name); };
        const auto click = [&](const char *name) {
            auto *button = item(name);
            return button && QMetaObject::invokeMethod(button, "clicked");
        };
        QTRY_VERIFY(item("discordStatus"));
        QVERIFY(item("discordStatus")->property("text").toString().contains("Disabled"));
        QVERIFY(click("enabled-true"));
        QVERIFY(ui.discord.settings()["enabled"].toBool());
        QVERIFY(item("enabled-true")->property("active").toBool());
        QVERIFY(click("album-false"));
        QVERIFY(!ui.discord.settings()["album"].toBool());
        QVERIFY(click("discord-preset-1"));
        QCOMPARE(ui.discord.settings()["details"].toString(), "{artist} - {title}");
        auto *input = item("discord-input-details");
        QVERIFY(input);
        QCOMPARE(input->property("text").toString(), "{artist} - {title}");
        input->setProperty("text", "{nothing}");
        QVERIFY(click("discord-apply-details"));
        QCOMPARE(ui.discord.settings()["details"].toString(), "{artist} - {title}");
        input->setProperty("text", "Now: {title}");
        QVERIFY(click("discord-apply-details"));
        QCOMPARE(item("discordPreviewDetails")->property("text").toString(), "Now: Song title");
        QVERIFY(click("discordReset"));
        QCOMPARE(input->property("text").toString(), "{title}");
        QVERIFY(item("album-true")->property("active").toBool());
        QVERIFY(ui.discord.settings()["enabled"].toBool());
    }
    void mediaNavigation_data() {
        QTest::addColumn<QString>("style");
        QTest::addColumn<QString>("density");
        QTest::addColumn<QSize>("size");
        QTest::newRow("floating-wide")
            << QString("floating") << QString("standard") << QSize(1320, 820);
        QTest::newRow("fixed-compact") << QString("fixed") << QString("compact") << QSize(900, 600);
    }
    void mediaNavigation() {
        QFETCH(QString, style);
        QFETCH(QString, density);
        QFETCH(QSize, size);
        QSettings prefs;
        const auto old = prefs.value("appearance/preferences");
        const auto restore = qScopeGuard([&] {
            if (old.isValid())
                prefs.setValue("appearance/preferences", old);
            else
                prefs.remove("appearance/preferences");
        });
        QVariantMap appearance{{"playerStyle", style}, {"density", density}, {"motion", "off"}};
        prefs.setValue("appearance/preferences", QJsonDocument::fromVariant(appearance).toJson());
        FakeProvider source;
        source.defer = true;
        source.hasSearch = true;
        Interface ui(source);
        QQmlApplicationEngine engine;
        ui.load(engine, false);
        QVERIFY(!engine.rootObjects().isEmpty());
        auto window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window);
        window->resize(size);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        auto nav = window->findChild<QObject *>("navigation");
        QVERIFY(nav);
        ui.session.restore();
        Media track{"opaque-track", "Title", "Same, Same", "", "track", 45};
        track.artists = {{"opaque-one", "Same", "artist"}, {"opaque-two", "Same", "artist"}};
        track.album = {"opaque-album", "Album", "album"};

        auto homeTrack = track;
        homeTrack.title = "Home-only track";
        const Media album{"opaque-album", "Album", "", "", "album"};
        const Media playlist{"opaque-playlist", "Favorite Songs", "", "", "playlist"};
        // Two shelves load at a time. The artist shelf stays pending.
        QTRY_VERIFY(source.history.contains(Section::Albums));
        source.answer(Section::Albums, {album});
        QTRY_COMPARE(source.history.value(Section::Playlists).size(), 2);
        source.answer(Section::Playlists, {playlist});
        // Shelves load once their delegate exists. A short window must scroll to the last one.
        auto *home = window->findChild<QQuickItem *>("homePage");
        QVERIFY(home);
        QVERIFY(QMetaObject::invokeMethod(home, "positionViewAtEnd"));
        QTRY_VERIFY(source.history.contains(Section::Tracks));
        source.answer(Section::Tracks, {homeTrack});
        auto *content = window->findChild<QObject *>("pageContent");
        QVERIFY(content);
        const auto trackTitle = [&] {
            auto *page = content->property("item").value<QQuickItem *>();
            auto *row = page ? page->property("currentItem").value<QQuickItem *>() : nullptr;
            auto *label = row ? row->findChild<QQuickItem *>("trackTitle") : nullptr;
            return label ? label->property("text").toString() : QString();
        };
        const auto homeTrackTitle = [&] {
            auto *page = content->property("item").value<QQuickItem *>();
            const auto find = [](auto &&self, QQuickItem *item) -> QQuickItem * {
                for (auto *child : item->childItems()) {
                    if (child->isVisible() && child->objectName() == "trackTitle")
                        return child;
                    if (auto *found = self(self, child))
                        return found;
                }
                return nullptr;
            };
            auto *label = page ? find(find, page) : nullptr;
            return label ? label->property("text").toString() : QString();
        };
        QTRY_COMPARE(homeTrackTitle(), "Home-only track");
        auto *playlistList = window->findChild<QQuickItem *>("sidebarPlaylistList");
        QVERIFY(playlistList);
        QCOMPARE(ui.playlists.count(), 1);
        QQuickItem *playlistRow = nullptr;
        QTRY_VERIFY((playlistRow = playlistList->property("currentItem").value<QQuickItem *>()));
        const auto *cover = playlistRow->findChild<QQuickItem *>("sidebarPlaylistCover");
        const auto *title = playlistRow->findChild<QQuickItem *>("sidebarPlaylistTitle");
        QVERIFY(cover && title);
        const auto playlistCenter = QPointF(playlistRow->width() / 2, playlistRow->height() / 2);
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                          playlistRow->mapToScene(playlistCenter).toPoint());
        QCOMPARE(nav->property("detail").toMap()["key"].toString(), playlist.key);
        QVERIFY(playlistRow->property("selected").toBool());
        const auto verticallyCentered = [&](const QQuickItem *item) {
            const auto bounds = item->mapRectToItem(playlistRow, item->boundingRect());
            return bounds.top() >= 0 && bounds.bottom() <= playlistRow->height() &&
                   qAbs(bounds.center().y() - playlistCenter.y()) <= 1;
        };
        QVERIFY(verticallyCentered(cover));
        QVERIFY(verticallyCentered(title));
        emit source.results(source.tickets[Section::Detail], {track}, false);
        QTRY_COMPARE(trackTitle(), "Title");
        QVERIFY(source.played.isEmpty());

        QVERIFY(QMetaObject::invokeMethod(nav, "visit", Q_ARG(QVariant, "search"),
                                          Q_ARG(QVariant, QVariantMap{}), Q_ARG(QVariant, "Same")));
        QVERIFY(QMetaObject::invokeMethod(nav, "showCategory", Q_ARG(QVariant, "track")));
        emit source.results(source.tickets[Section::Search], {track}, false);
        QTest::qWait(35);
        auto view = content->property("item").value<QQuickItem *>();
        QVERIFY(view);
        QTRY_COMPARE(view->property("count").toInt(), 1);
        const auto findVisible = [](QQuickItem *root, const QString &name) {
            QList<QQuickItem *> items;
            const auto collect = [&](auto &&self, QQuickItem *item) -> void {
                for (auto *child : item->childItems()) {
                    if (child->isVisible() && child->objectName() == name)
                        items.append(child);
                    self(self, child);
                }
            };
            collect(collect, root);
            return items;
        };
        const auto firstRow = [&]() -> QQuickItem * {
            // ListView keeps recycled delegates culled but "visible", with no index.
            for (auto *item : findVisible(view, "mediaRow"))
                if (item->property("index").toInt() >= 0)
                    return item;
            return nullptr;
        };
        QQuickItem *row = nullptr;
        QTRY_VERIFY((row = firstRow()));
        QTRY_COMPARE(findVisible(row, "mediaCredit").size(), 3);
        auto links = findVisible(row, "mediaCredit");
        for (auto *link : links) {
            auto *label = link->property("contentItem").value<QQuickItem *>();
            QVERIFY(label);
            QVERIFY(!label->property("truncated").toBool());
        }
        const auto click = [window](QQuickItem *item, Qt::MouseButton button = Qt::LeftButton) {
            QTest::mouseClick(window, button, Qt::NoModifier,
                              item->mapToScene({item->width() / 2, item->height() / 2}).toPoint());
        };
        QTest::mouseMove(
            window,
            links[1]->mapToScene({links[1]->width() / 2, links[1]->height() / 2}).toPoint());
        QTRY_COMPARE_WITH_TIMEOUT(window->cursor().shape(), Qt::PointingHandCursor, 500);
        click(links[1]);
        QCOMPARE(nav->property("detail").toMap()["key"].toString(), "opaque-two");
        QVERIFY(source.played.isEmpty());
        const Media artistAlbum{"opaque-album", "Artist album", "", "", "album"};
        emit source.results(source.tickets[Section::Detail], {track, artistAlbum}, false);
        QTRY_COMPARE(ui.catalog.count(), 1);
        QCOMPARE(ui.catalog.first()["title"].toString(), "Title");
        QTRY_COMPARE(ui.rail.count(), 1);
        QCOMPARE(ui.rail.first()["title"].toString(), "Artist album");
        QVERIFY(QMetaObject::invokeMethod(nav, "back", Q_ARG(QVariant, false)));
        emit source.results(source.tickets[Section::Search], {track}, false);
        QTest::qWait(35);
        QTRY_VERIFY((row = firstRow()));
        QTRY_COMPARE(findVisible(row, "mediaCredit").size(), 3);
        links = findVisible(row, "mediaCredit");
        links[0]->forceActiveFocus();
        QTest::keyClick(window, Qt::Key_Return);
        QCOMPARE(nav->property("detail").toMap()["key"].toString(), "opaque-one");
        QVERIFY(source.played.isEmpty());
        QVERIFY(QMetaObject::invokeMethod(nav, "back", Q_ARG(QVariant, false)));
        emit source.results(source.tickets[Section::Search], {track}, false);
        QTest::qWait(35);
        QTRY_VERIFY((row = firstRow()));
        links = findVisible(row, "mediaCredit");
        QCOMPARE(links.size(), 3);
        click(links[2]);
        QCOMPARE(nav->property("detail").toMap()["key"].toString(), "opaque-album");
        QVERIFY(source.played.isEmpty());
        QVERIFY(QMetaObject::invokeMethod(nav, "back", Q_ARG(QVariant, false)));
        emit source.results(source.tickets[Section::Search], {track}, false);
        QTest::qWait(35);
        QTRY_VERIFY((row = firstRow()));
        links = findVisible(row, "mediaCredit");
        QCOMPARE(links.size(), 3);
        auto *artistLink = links.first();
        const auto artistPoint =
            artistLink->mapToScene({artistLink->width() / 2, artistLink->height() / 2}).toPoint();
        const QPoint outsideRow(window->width() / 2, 20);
        QTest::mouseMove(window, outsideRow);
        QVERIFY(QMetaObject::invokeMethod(view, "focusSearchResults"));
        QTest::keyClick(window, Qt::Key_F10, Qt::ShiftModifier);
        auto menu = window->findChild<QObject *>("mediaMenu");
        QVERIFY(menu);
        QTRY_VERIFY(menu->property("opened").toBool());
        QVERIFY(source.played.isEmpty());
        QTest::mouseMove(window, artistPoint);
        QVERIFY(!artistLink->property("hovered").toBool());
        QCOMPARE(window->cursor().shape(), Qt::ArrowCursor);
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!menu->property("visible").toBool());
        QTRY_VERIFY((row = view->property("currentItem").value<QQuickItem *>()));
        QCOMPARE(window->activeFocusItem(), row);
        QTest::mouseMove(window, outsideRow);
        QTest::mouseMove(window, artistPoint);
        QTRY_VERIFY_WITH_TIMEOUT(artistLink->property("hovered").toBool(), 500);
        auto play = row->findChild<QQuickItem *>("trackPlayShortcut");
        QVERIFY(play);
        QTest::mouseMove(window, outsideRow);
        QTRY_VERIFY(play->isVisible());
        QTest::keyClick(window, Qt::Key_Tab);
        QTRY_VERIFY(play->hasActiveFocus());
        QTest::keyClick(window, Qt::Key_Space);
        QCOMPARE(source.played, "opaque-track");
        Timeline playing;
        playing.state = Transport::Playing;
        playing.current = track;
        emit source.timeline(playing);
        auto dock = window->findChild<QQuickItem *>("playerDock");
        QVERIFY(dock);
        QTRY_COMPARE(findVisible(dock, "mediaCredit").size(), 3);
        click(findVisible(dock, "mediaCredit")[2]);
        QCOMPARE(nav->property("detail").toMap()["key"].toString(), "opaque-album");
        QCOMPARE(source.actions.size(), 0);
        QCOMPARE(ui.playback.time.state, Transport::Playing);
    }
    void queueMediaActions_data() { mediaNavigation_data(); }
    void queueMediaActions() {
        QFETCH(QString, style);
        QFETCH(QString, density);
        QFETCH(QSize, size);
        QSettings prefs;
        const auto old = prefs.value("appearance/preferences");
        const auto restore = qScopeGuard([&] {
            if (old.isValid())
                prefs.setValue("appearance/preferences", old);
            else
                prefs.remove("appearance/preferences");
        });
        QVariantMap appearance{{"playerStyle", style}, {"density", density}, {"motion", "off"}};
        prefs.setValue("appearance/preferences", QJsonDocument::fromVariant(appearance).toJson());
        FakeProvider source;
        source.hasPanels = true;
        Interface ui(source);
        QQmlApplicationEngine engine;
        ui.load(engine, true);
        QVERIFY(!engine.rootObjects().isEmpty());
        auto window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window);
        window->resize(size);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        auto nav = window->findChild<QObject *>("navigation");
        auto queue = window->findChild<QQuickItem *>("queueList");
        auto menu = window->findChild<QObject *>("mediaMenu");
        auto panel = window->findChild<QQuickItem *>("rightPanel");
        QVERIFY(nav && queue && menu && panel);
        QVERIFY(QMetaObject::invokeMethod(nav, "showPanel", Q_ARG(QVariant, false)));
        QTRY_VERIFY(queue->isVisible());
        QTRY_COMPARE(panel->property("reveal").toReal(), 1);
        const auto count = queue->property("count").toInt();
        QVERIFY(count > 2);
        QQuickItem *row = nullptr;
        QTRY_VERIFY((row = queue->property("currentItem").value<QQuickItem *>()));
        const auto point = [](QQuickItem *item) {
            return item->mapToScene({item->width() / 2, item->height() / 2}).toPoint();
        };
        auto shortcut = row->findChild<QQuickItem *>("removeUpcoming");
        QVERIFY(shortcut);
        QTest::mouseMove(window, {window->width() / 2, 20});
        QTRY_VERIFY(!shortcut->isVisible());
        auto *badge = shortcut->findChild<QQuickItem *>("removeBadge");
        auto *glyph = shortcut->findChild<QQuickItem *>("removeGlyph");
        QVERIFY(badge && glyph);
        QCOMPARE(glyph->mapToItem(badge, QPointF(glyph->width() / 2, glyph->height() / 2)),
                 QPointF(badge->width() / 2, badge->height() / 2));
        const auto current = nav->property("now").toMap()["key"];
        const auto atRest = row->mapToScene({0, 0});
        QTest::mouseMove(window, point(shortcut));
        QTRY_VERIFY(shortcut->isVisible());
        QTRY_COMPARE_WITH_TIMEOUT(window->cursor().shape(), Qt::PointingHandCursor, 500);
        QCOMPARE(row->mapToScene({0, 0}), atRest);
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, point(shortcut));
        QTRY_COMPARE(queue->property("count").toInt(), count - 1);
        QTest::qWait(35);
        QCOMPARE(nav->property("now").toMap()["key"], current);

        QTRY_VERIFY((row = queue->property("currentItem").value<QQuickItem *>()));
        QTest::mouseClick(window, Qt::RightButton, Qt::NoModifier, point(row));
        QTRY_VERIFY(menu->property("opened").toBool());
        QVERIFY(menu->property("activeFocus").toBool());
        QTRY_COMPARE_WITH_TIMEOUT(menu->property("currentIndex").toInt(), 0, 1000);
        QTest::keyClick(window, Qt::Key_Down);
        QCOMPARE(menu->property("currentIndex").toInt(), 1);
        QTest::keyClick(window, Qt::Key_Up);
        QCOMPARE(menu->property("currentIndex").toInt(), 0);
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!menu->property("visible").toBool());
        QVERIFY(nav->property("panel").toBool());

        auto overflow = row->findChild<QQuickItem *>("mediaOverflow");
        QVERIFY(overflow);
        QCOMPARE(overflow->property("text").toString(), "⋯");
        QTest::mouseMove(window, point(overflow));
        QTRY_VERIFY(overflow->isVisible());
        QTRY_COMPARE_WITH_TIMEOUT(window->cursor().shape(), Qt::PointingHandCursor, 500);
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, point(overflow));
        QTRY_VERIFY(menu->property("opened").toBool());
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, point(overflow));
        QTRY_VERIFY_WITH_TIMEOUT(!menu->property("visible").toBool(), 1000);

        // A click on a playback target outside the modal menu is dismissal only.
        QTest::mouseMove(window, point(row));
        QTest::mouseClick(window, Qt::RightButton, Qt::NoModifier, point(row));
        QTRY_VERIFY(menu->property("opened").toBool());
        const auto rowOutsideMenu = row->mapToScene({row->width() / 2, 4}).toPoint();
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, rowOutsideMenu);
        QTRY_VERIFY(!menu->property("visible").toBool());
        QCOMPARE(nav->property("now").toMap()["key"], current);

        const QPoint outsideMenu(window->width() / 2, 20);
        QTest::mouseMove(window, outsideMenu);
        QTest::mouseMove(window, point(overflow));
        QTRY_VERIFY(overflow->isVisible());
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, point(overflow));
        QTRY_VERIFY(menu->property("opened").toBool());
        QTest::mouseMove(window, outsideMenu);
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, outsideMenu);
        QTRY_VERIFY(!menu->property("visible").toBool());
        QTRY_VERIFY(!overflow->isVisible());
        QTest::mouseMove(window, point(overflow));
        QTRY_VERIFY(overflow->isVisible());
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, point(overflow));
        QTRY_VERIFY(menu->property("opened").toBool());
        auto favorite = menu->findChild<QQuickItem *>("favoriteChoice");
        auto remove = menu->findChild<QQuickItem *>("removeChoice");
        QVERIFY(favorite && remove);
        QVERIFY(favorite->isEnabled() && remove->isEnabled());
        QVERIFY(menu->property("activeFocus").toBool());
        for (int step = 0; step < 3; ++step)
            QTest::keyClick(window, Qt::Key_Down);
        QTRY_VERIFY(favorite->hasActiveFocus());
        QSignalSpy activation(favorite, SIGNAL(triggered()));
        const auto target = menu->property("item").value<QJSValue>().property("id").toString();
        QVERIFY(!target.isEmpty());
        QTest::keyClick(window, Qt::Key_Return);
        QCOMPARE(activation.size(), 1);
        QTRY_VERIFY(!menu->property("visible").toBool());
        QCOMPARE(favorite->property("text").toString(), "Remove from favorites");
        QCOMPARE(overflow->property("text").toString(), "⋯");
        auto favoriteShortcut = row->findChild<QQuickItem *>("favoriteShortcut");
        QVERIFY(favoriteShortcut && !favoriteShortcut->isVisible());

        QTest::mouseMove(window, point(row));
        QTest::mouseClick(window, Qt::RightButton, Qt::NoModifier, point(row));
        QTRY_VERIFY(menu->property("opened").toBool());
        QCOMPARE(menu->property("item").value<QJSValue>().property("id").toString(), target);
        QCOMPARE(favorite->property("text").toString(), "Remove from favorites");
        QTest::mouseMove(window, outsideMenu);
        // A popup clamped at the window edge may initially highlight the row under the pointer.
        for (int step = 0;
             step < menu->property("count").toInt() && menu->property("currentIndex").toInt() > 0;
             ++step)
            QTest::keyClick(window, Qt::Key_Up);
        QCOMPARE(menu->property("currentIndex").toInt(), 0);
        for (int step = 0; step < 4; ++step)
            QTest::keyClick(window, Qt::Key_Down);
        QVERIFY(remove->hasActiveFocus());
        QTest::keyClick(window, Qt::Key_Enter);
        QTRY_COMPARE(queue->property("count").toInt(), count - 2);
        QCOMPARE(nav->property("now").toMap()["key"], current);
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
        // An album page has the largest cover beside its details.
        QVERIFY(QMetaObject::invokeMethod(
            nav, "visit", Q_ARG(QVariant, "detail"),
            Q_ARG(QVariant,
                  QVariantMap(
                      {{"key", "featured"}, {"title", "Album à l’affiche"}, {"kind", "album"}})),
            Q_ARG(QVariant, "")));
        emit source.results(source.tickets[Section::Detail], tracks, false);
        emit source.outputs({{"speaker", "Enceinte"}});
        Timeline playing;
        playing.state = Transport::Playing;
        playing.current = tracks.first();
        emit source.timeline(playing);
        emit source.queued(upcoming);
        auto view = window->findChild<QQuickItem *>("trackPage");
        QVERIFY(view);
        auto cover = view->findChild<QQuickItem *>("featuredCover");
        auto details = view->findChild<QQuickItem *>("featuredDetails");
        QVERIFY(cover && details);
        QTRY_COMPARE(view->property("count").toInt(), 80);
        // Let the album view finish its entry transition before setting its position.
        auto *content = view->parentItem();
        QTRY_COMPARE(content->mapToItem(stage, QPointF()).y(), content->y());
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
    void sidebarResize_data() {
        QTest::addColumn<QString>("position");
        QTest::newRow("left") << "left";
        QTest::newRow("right") << "right";
    }
    void sidebarResize() {
        QFETCH(QString, position);
        const auto previous = QCoreApplication::applicationName();
        QCoreApplication::setApplicationName("sidebar_resize_test");
        QSettings prefs;
        prefs.clear();
        const auto restore = qScopeGuard([&] {
            prefs.clear();
            QCoreApplication::setApplicationName(previous);
        });
        FakeProvider source;
        source.hasPanels = source.hasSearch = true;
        Interface ui(source);
        ui.system.setPreference("sidebarPosition", position);
        QQmlApplicationEngine engine;
        ui.load(engine, false);
        QVERIFY(!engine.rootObjects().isEmpty());
        auto window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window && QTest::qWaitForWindowExposed(window));
        window->resize(1320, 820);
        ui.session.restore();
        auto side = window->findChild<QQuickItem *>("sidebar");
        auto handle = window->findChild<QQuickItem *>("sidebarResizer");
        auto stage = window->findChild<QQuickItem *>("stage");
        auto panel = window->findChild<QQuickItem *>("rightPanel");
        QVERIFY(side && handle && stage && panel);
        const int minimum = side->property("minimumWidth").toInt();
        QTRY_COMPARE(side->width(), minimum);
        const int maximum = qRound(panel->property("fullWidth").toReal());
        QCOMPARE(side->property("maximumWidth").toInt(), maximum);
        QVERIFY(maximum > minimum + 60);
        // Positive distances widen navigation whichever side it is on.
        const int outward = position == "right" ? -1 : 1;
        const auto drag = [&](int distance) {
            const QPoint start =
                handle->mapToScene({handle->width() / 2, handle->height() / 2}).toPoint();
            QTest::mousePress(window, Qt::LeftButton, Qt::NoModifier, start);
            for (int step = 1; step <= 4; ++step)
                QTest::mouseMove(window, start + QPoint(outward * distance * step / 4, 0));
            QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier,
                                start + QPoint(outward * distance, 0));
        };
        const auto checkLayout = [&] {
            const auto sideBounds = side->mapRectToScene(side->boundingRect());
            const auto stageBounds = stage->mapRectToScene(stage->boundingRect());
            return position == "right" ? stageBounds.right() <= sideBounds.left()
                                       : stageBounds.left() >= sideBounds.right();
        };

        drag(40);
        QTRY_COMPARE(side->width(), minimum + 40);
        QCOMPARE(ui.system.navigationWidth(), minimum + 40);
        QCOMPARE(prefs.value("appearance/sidebarWidth").toInt(), minimum + 40);
        QVERIFY(checkLayout());

        drag(300);
        QTRY_COMPARE(side->width(), maximum);
        QCOMPARE(ui.system.navigationWidth(), maximum);
        QVERIFY(checkLayout());

        drag(-300);
        QTRY_COMPARE(side->width(), minimum);
        QCOMPARE(ui.system.navigationWidth(), 0);
        QVERIFY(!prefs.contains("appearance/sidebarWidth"));

        // Double-click restores the default width.
        drag(50);
        QTRY_COMPARE(side->width(), minimum + 50);
        QTest::mouseDClick(
            window, Qt::LeftButton, Qt::NoModifier,
            handle->mapToScene({handle->width() / 2, handle->height() / 2}).toPoint());
        QTRY_COMPARE(side->width(), minimum);
        QCOMPARE(ui.system.navigationWidth(), 0);

        // A narrower window clamps the stored width without forgetting it.
        ui.system.setSidebarWidth(minimum + 80);
        QTRY_COMPARE(side->width(), minimum + 80);
        window->resize(900, 600);
        QTRY_COMPARE(side->width(), side->property("maximumWidth").toInt());
        QVERIFY(side->width() < minimum + 80);
        window->resize(1320, 820);
        QTRY_COMPARE(side->width(), minimum + 80);

        // Restore defaults also resets navigation.
        ui.system.resetAppearance(false);
        QTRY_COMPARE(side->width(), minimum);
        QVERIFY(!prefs.contains("appearance/sidebarWidth"));
    }
    void immersivePlayer_data() {
        QTest::addColumn<QString>("style");
        QTest::newRow("floating") << QString("floating");
        QTest::newRow("fixed") << QString("fixed");
    }
    void immersivePlayer() {
        QFETCH(QString, style);
        const auto previous = QCoreApplication::applicationName();
        QCoreApplication::setApplicationName("immersive_player_test");
        QSettings prefs;
        prefs.clear();
        const auto restore = qScopeGuard([&] {
            prefs.clear();
            QCoreApplication::setApplicationName(previous);
        });
        FakeProvider source;
        source.hasLyrics = source.hasSeeking = true;
        Interface ui(source);
        ui.system.setPreference("playerStyle", style);
        ui.system.setPreference("motion", "off");
        QQmlApplicationEngine engine;
        ui.load(engine, false);
        QVERIFY(!engine.rootObjects().isEmpty());
        auto window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window && QTest::qWaitForWindowExposed(window));
        if (style == "fixed") {
            window->showMaximized();
            QTest::qWait(50);
        }
        ui.session.restore();
        auto nav = window->findChild<QObject *>("navigation");
        auto enter = window->findChild<QQuickItem *>("enterImmersive");
        auto dock = window->findChild<QQuickItem *>("playerDock");
        QVERIFY(enter && nav && dock);
        const auto click = [window](QQuickItem *item) {
            QVERIFY(item && item->isVisible());
            QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                              item->mapToScene(item->boundingRect().center()).toPoint());
        };
        Timeline paused;
        paused.state = Transport::Paused;
        paused.position = 2.5;
        paused.current = {"A", "A", "Artist", "qrc:/assets/art/7.jpg", "track", 120};
        paused.current.album = {"opaque-album", "Album", "album"};
        emit source.timeline(paused);
        emit source.queued({{paused.current, 1, "next"}});
        const auto page = nav->property("page");
        const auto state = window->visibility();
        enter->forceActiveFocus(Qt::TabFocusReason);
        click(enter);
        QTRY_COMPARE(window->visibility(), QWindow::FullScreen);
        QPointer<QQuickItem> scene = window->findChild<QQuickItem *>("immersivePlayer");
        QVERIFY(scene && !dock->isVisible());
        QCOMPARE(source.lyricTickets.size(), 1);
        auto list = scene->findChild<QQuickItem *>("immersiveLines");
        auto artwork = scene->findChild<QQuickItem *>("immersiveArtwork");
        QVERIFY(list && artwork);
        QVERIFY(!list->isVisible());
        QTRY_VERIFY(artwork->property("hasArt").toBool());
        QCOMPARE(artwork->property("phase").toReal(), 0.0);
        auto idle = scene->findChild<QObject *>("immersiveIdle");
        auto controls = scene->findChild<QQuickItem *>("immersiveControls");
        QVERIFY(idle && controls);
        QTest::mouseMove(window, {80, 80});
        idle->setProperty("interval", 60);
        QTRY_VERIFY(!controls->isVisible());
        idle->setProperty("interval", 3500);
        QTest::mouseMove(window, {105, 90});
        QTRY_VERIFY(controls->isVisible());
        auto progress = controls->findChild<QQuickItem *>("progressSlider");
        QVERIFY(progress && progress->isEnabled());
        auto volume = controls->findChild<QQuickItem *>("volumeSlider");
        QVERIFY(volume && !volume->isVisible());
        QTest::keyClick(window, Qt::Key_Tab);
        QVERIFY(window->activeFocusItem() && scene->isAncestorOf(window->activeFocusItem()));
        auto card = scene->findChild<QQuickItem *>("immersiveCard");
        auto menu = window->findChild<QObject *>("mediaMenu");
        QVERIFY(card && menu);
        auto overflow = card->findChild<QQuickItem *>("mediaOverflow");
        QVERIFY(overflow);
        overflow->forceActiveFocus(Qt::TabFocusReason);
        QTest::keyClick(window, Qt::Key_F10, Qt::ShiftModifier);
        QTRY_VERIFY(menu->property("opened").toBool());
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!menu->property("visible").toBool());
        QCOMPARE(window->visibility(), QWindow::FullScreen);
        const auto words = LyricsFormat::fromLrc(
            u"[00:01]<00:01>First <00:03>& <test>\n[00:05]Second\n[00:08]\n[00:10]Last", 120000);
        emit source.lyricsFound(source.lyricTickets.last(), words);
        QTRY_VERIFY(list->isVisible());
        QQuickItem *line = nullptr;
        QTRY_VERIFY(QMetaObject::invokeMethod(list, "itemAtIndex", Q_RETURN_ARG(QQuickItem *, line),
                                              Q_ARG(int, 0)) &&
                    line);
        QTRY_COMPARE(line->property("through").toInt(), 0);
        emit source.elapsed(3.2);
        QTRY_COMPARE(line->property("through").toInt(), 1);
        ui.lyrics.setOffset(500);
        QTRY_COMPARE(line->property("through").toInt(), 0);
        // The words answer the pointer until it rests.
        QQuickItem *second = nullptr;
        QVERIFY(QMetaObject::invokeMethod(list, "itemAtIndex", Q_RETURN_ARG(QQuickItem *, second),
                                          Q_ARG(int, 1)) &&
                second);
        QTest::mouseMove(window, second->mapToScene(second->boundingRect().center()).toPoint());
        QTRY_VERIFY(second->property("lit").toBool());
        idle->setProperty("interval", 60);
        QTRY_VERIFY(!second->property("lit").toBool());
        idle->setProperty("interval", 3500);
        // Scaled native glyphs are jagged, so the sung line is drawn at its own size and the
        // ones that stand back with full motion are smooth textures.
        const auto sungText = lyricText(line);
        const auto restingText = lyricText(second);
        QVERIFY(sungText && restingText);
        const auto layered = [](QQuickItem *text) {
            return QQmlProperty::read(text, "layer.enabled").toBool();
        };
        for (auto text : {sungText, restingText}) {
            QCOMPARE(text->property("renderType").toInt(), 1); // Text.NativeRendering
            QCOMPARE(text->scale(), 1.0);
            QVERIFY(!layered(text));
        }
        ui.system.setPreference("motion", "full");
        QTRY_COMPARE(restingText->scale(), 0.91);
        QVERIFY(layered(restingText));
        QVERIFY(QQmlProperty::read(restingText, "layer.smooth").toBool());
        QCOMPARE(sungText->scale(), 1.0);
        QVERIFY(!layered(sungText));
        // The padding keeps overhanging letters inside the texture without moving the words.
        for (auto text : {sungText, restingText}) {
            const auto padding = text->property("leftPadding").toReal();
            QVERIFY(padding > 0);
            QCOMPARE(text->x() + padding * text->scale(), line->property("indent").toReal());
        }
        ui.system.setPreference("motion", "off");
        QTRY_COMPARE(restingText->scale(), 1.0);
        list->forceActiveFocus(Qt::TabFocusReason);
        QTest::keyClick(window, Qt::Key_Down);
        QTest::keyClick(window, Qt::Key_Down);
        QTest::keyClick(window, Qt::Key_Return);
        QCOMPARE(source.actions, QList<Action>{Action::Seek});
        QCOMPARE(source.values.last(), 6);
        click(scene->findChild<QQuickItem *>("immersiveFocusButton"));
        QVERIFY(scene->property("focused").toBool());
        QTest::keyClick(window, Qt::Key_L, Qt::ControlModifier);
        QTRY_VERIFY(!list->isVisible() && !ui.lyrics.enabled());
        QTest::keyClick(window, Qt::Key_L, Qt::ControlModifier);
        QTRY_VERIFY(list->isVisible() && ui.lyrics.enabled());
        QCOMPARE(source.lyricTickets.size(), 1);

        // The scene starts from the artwork of the lists, then shows a copy for its own size.
        // A missing copy leaves the first one in place.
        source.largeArt = {{"qrc:/assets/art/2.jpg", "qrc:/assets/art/3.jpg"},
                           {"qrc:/assets/art/4.jpg", "qrc:/missing.jpg"}};
        const auto front = [&](const char *name) {
            return artwork->property("front").value<QObject *>()->property(name);
        };
        const auto shown = [&] { return front("shown").toUrl(); };
        QTest::ignoreMessage(QtWarningMsg, QRegularExpression("Cannot open: qrc:/missing.jpg"));
        const auto show = [&](const QString &key) {
            paused.current.key = key;
            paused.current.art = "qrc:/assets/art/" + key + ".jpg";
            emit source.timeline(paused);
            emit source.lyricsFound(source.lyricTickets.last(), words);
        };
        show("2");
        QTRY_COMPARE(shown(), QUrl("qrc:/assets/art/3.jpg"));
        show("4");
        // The status 3 is Image.Error.
        QTRY_COMPARE(front("detail").toInt(), 3);
        QVERIFY(front("ready").toBool());
        QCOMPARE(shown(), QUrl("qrc:/assets/art/4.jpg"));
        // The artwork stays while it moves to the centre of the screen and back.
        for (const bool split : {false, true}) {
            QTest::keyClick(window, Qt::Key_L, Qt::ControlModifier);
            QCOMPARE(artwork->property("split").toBool(), split);
            QVERIFY(front("ready").toBool());
        }

        // A fast skip must not associate a late answer or the old artwork with C.
        paused.current.key = "B";
        paused.current.art = "qrc:/assets/art/1.jpg";
        emit source.timeline(paused);
        const auto late = source.lyricTickets.last();
        paused.current.key = "C";
        paused.current.art.clear();
        emit source.timeline(paused);
        emit source.lyricsFound(late, words);
        QVERIFY(!list->isVisible());
        emit source.lyricsFound(source.lyricTickets.last(),
                                LyricsFormat::fromPlain(u"Plain words"));
        QTRY_VERIFY(list->isVisible());
        QTRY_VERIFY(!artwork->property("hasArt").toBool());
        QVERIFY(!ui.lyrics.canSeek());
        list->forceActiveFocus();
        QTest::keyClick(window, Qt::Key_Down);
        QTest::keyClick(window, Qt::Key_Return);
        QCOMPARE(source.actions.size(), 1);
        paused.current.key = "D";
        emit source.timeline(paused);
        emit source.lyricsFound(source.lyricTickets.last(), {});
        QVERIFY(!scene->property("split").toBool());
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_COMPARE(window->visibility(), state);
        QTRY_VERIFY(!scene);
        QVERIFY(dock->isVisible() && !ui.lyrics.enabled());
        QCOMPARE(window->activeFocusItem(), enter);
        QCOMPARE(nav->property("page"), page);
        QCOMPARE(ui.playback.queueModel()->count(), 1);
        QCOMPARE(ui.playback.time.state, Transport::Paused);
        QCOMPARE(source.actions.size(), 1);

        QTest::keyClick(window, Qt::Key_F11);
        QTRY_COMPARE(window->visibility(), QWindow::FullScreen);
        scene = window->findChild<QQuickItem *>("immersivePlayer");
        window->hide();
        QTRY_VERIFY(!ui.lyrics.enabled() && !scene);
        window->showFullScreen();
        QTRY_VERIFY(ui.lyrics.enabled());
        QVERIFY(QTest::qWaitForWindowExposed(window));
        if (style == "fixed") {
            card = window->findChild<QQuickItem *>("immersiveCard");
            QVERIFY(card);
            QTRY_VERIFY(card->findChild<QQuickItem *>("mediaCredit"));
            click(card->findChild<QQuickItem *>("mediaCredit"));
            QTRY_COMPARE(nav->property("detail").toMap()["key"].toString(), "opaque-album");
        } else {
            click(window->findChild<QQuickItem *>("exitImmersive"));
        }
        QTRY_COMPARE(window->visibility(), state);
    }
    void immersiveQueue() {
        const auto previous = QCoreApplication::applicationName();
        QCoreApplication::setApplicationName("immersive_queue_test");
        QSettings prefs;
        prefs.clear();
        const auto restore = qScopeGuard([&] {
            prefs.clear();
            QCoreApplication::setApplicationName(previous);
        });
        FakeProvider source;
        source.hasPanels = source.selectable = true;
        Interface ui(source);
        ui.system.setPreference("motion", "off");
        ui.system.setPreference("mode", "light");
        QQmlApplicationEngine engine;
        ui.load(engine, false);
        QVERIFY(!engine.rootObjects().isEmpty());
        auto window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window && QTest::qWaitForWindowExposed(window));
        ui.session.restore();
        emit source.outputs({{"speaker", "Speaker", 50, true}});
        emit source.session.outputRequested("speaker");
        Timeline playing;
        playing.state = Transport::Playing;
        playing.current = {"A", "A", "Artist", "qrc:/assets/art/7.jpg", "track", 120};
        playing.current.album = {"album", "Album", "album"};
        playing.index = 1;
        emit source.timeline(playing);
        const Media earlier{"E", "Earlier", "Artist", "", "track", 90};
        emit source.queued({{earlier, 0, "earlier"},
                            {playing.current, 1, "current"},
                            {playing.current, 2, "next"}});
        const auto click = [window](QQuickItem *item) {
            QVERIFY(item && item->isVisible());
            QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                              item->mapToScene(item->boundingRect().center()).toPoint());
        };
        auto nav = window->findChild<QObject *>("navigation");
        auto panel = window->findChild<QQuickItem *>("rightPanel");
        QVERIFY(nav && panel);
        QVERIFY(QMetaObject::invokeMethod(nav, "showPanel", Q_ARG(QVariant, false)));
        QTRY_COMPARE(panel->width(), 310);
        QQuickItem *current = nullptr;
        for (auto row : panel->findChildren<QQuickItem *>("mediaRow"))
            if (row->property("current").toBool())
                current = row;
        QVERIFY(current);
        QTRY_VERIFY(current->width() > 0);
        // The credits are links, so press the artwork.
        QTest::mouseClick(
            window, Qt::LeftButton, Qt::NoModifier,
            current->mapToScene({current->height() / 2, current->height() / 2}).toPoint());
        QTRY_COMPARE(source.actions, QList<Action>{Action::Toggle});

        const QQmlProperty ink(window, "palette.toolTipText");
        const auto normal = ink.read().value<QColor>();
        QVERIFY(normal.isValid() && normal != QColor(Qt::white));
        QTest::keyClick(window, Qt::Key_F11);
        QTRY_VERIFY(window->findChild<QQuickItem *>("immersivePlayer"));
        auto scene = window->findChild<QQuickItem *>("immersivePlayer");
        click(scene->findChild<QQuickItem *>("immersiveQueueButton"));
        QTRY_VERIFY(scene->findChild<QQuickItem *>("immersiveQueue"));
        auto queue = scene->findChild<QQuickItem *>("immersiveQueue");
        // The scene shows what played and what plays, not only what comes next.
        QTRY_COMPARE(queue->property("count").toInt(), 3);
        QQuickItem *rows[3] = {};
        for (int at = 0; at < 3; ++at) {
            QQuickItem *slot = nullptr;
            QTRY_VERIFY(QMetaObject::invokeMethod(queue, "itemAtIndex",
                                                  Q_RETURN_ARG(QQuickItem *, slot),
                                                  Q_ARG(int, at)) &&
                        slot);
            rows[at] = slot->findChild<QQuickItem *>("mediaRow");
            QVERIFY(rows[at]);
            QCOMPARE(rows[at]->property("current").toBool(), at == 1);
        }
        QVERIFY(rows[0]->opacity() < rows[1]->opacity());
        // Light themes keep light ink over the dark scene.
        auto title = rows[1]->findChild<QQuickItem *>("trackTitle");
        QVERIFY(title);
        QCOMPARE(title->property("color").value<QColor>(), QColor(Qt::white));
        const auto press = [&](QQuickItem *row) {
            QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                              row->mapToScene({row->width() * 0.6, row->height() / 2}).toPoint());
        };
        press(rows[1]);
        QCOMPARE(source.actions.last(), Action::Toggle);
        press(rows[0]);
        QCOMPARE(source.actions.last(), Action::Jump);
        QCOMPARE(source.values.last(), 0);
        // The list advances with the track, before the source lists the queue again.
        playing.index = 2;
        emit source.timeline(playing);
        QTRY_VERIFY(rows[2]->property("current").toBool());
        QVERIFY(!rows[1]->property("current").toBool());

        // A long list keeps the current entry in place, but holds still while the pointer moves
        // over it. It catches up once the pointer leaves.
        QList<QueueItem> listed;
        for (int at = 0; at < 60; ++at) {
            const auto key = QString::number(at);
            listed << QueueItem{{key, key, "Artist", "", "track", 90}, at, key};
        }
        const auto play = [&](int at) {
            playing.index = at;
            playing.current = listed[at].media;
            emit source.timeline(playing);
        };
        const auto top = [&] {
            QQuickItem *slot = nullptr;
            QMetaObject::invokeMethod(queue, "itemAtIndex", Q_RETURN_ARG(QQuickItem *, slot),
                                      Q_ARG(int, playing.index));
            return slot ? slot->y() - queue->property("contentY").toReal() : -1.0;
        };
        const auto lead = queue->property("lead").toReal();
        const auto outside = QPoint(40, 40);
        const auto inside = queue->mapToScene(queue->boundingRect().center()).toPoint();
        QTest::mouseMove(window, outside);
        play(20);
        emit source.queued(listed);
        QTRY_COMPARE(top(), lead);
        QTest::mouseMove(window, inside);
        QTRY_VERIFY(queue->property("browsing").toBool());
        const auto still = queue->property("contentY").toReal();
        play(22);
        QTest::qWait(50);
        QCOMPARE(queue->property("contentY").toReal(), still);
        QTest::mouseMove(window, outside);
        QTRY_COMPARE(top(), lead);
        // The wheel counts too, even under a pointer that had come to rest.
        auto idle = scene->findChild<QObject *>("immersiveIdle");
        QVERIFY(idle);
        QTest::mouseMove(window, inside + QPoint(0, 9));
        QTRY_VERIFY(queue->property("browsing").toBool());
        idle->setProperty("interval", 60);
        QTRY_VERIFY(!queue->property("browsing").toBool());
        idle->setProperty("interval", 3500);
        for (int step = 0; step < 3; ++step) {
            QTest::wheelEvent(window, inside, {0, -240});
            QTest::qWait(20);
        }
        QTRY_VERIFY(queue->property("browsing").toBool());
        QTRY_VERIFY(top() < lead);

        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!window->property("immersive").toBool());
        QTRY_COMPARE(ink.read().value<QColor>(), normal);
    }
    void lyricsPanel_data() {
        QTest::addColumn<QString>("style");
        QTest::newRow("floating") << QString("floating");
        QTest::newRow("fixed") << QString("fixed");
    }
    void lyricsPanel() {
        QFETCH(QString, style);
        // Keep the style preference out of the settings used by other tests.
        const auto previous = QCoreApplication::applicationName();
        QCoreApplication::setApplicationName("lyrics_panel_test");
        QSettings prefs;
        prefs.clear();
        const auto restore = qScopeGuard([&] {
            prefs.clear();
            QCoreApplication::setApplicationName(previous);
        });
        FakeProvider source;
        source.defer = true;
        source.hasLyrics = source.hasSeeking = true;
        Interface ui(source);
        ui.system.setPreference("playerStyle", style);
        QQmlApplicationEngine engine;
        ui.load(engine, false);
        QVERIFY(!engine.rootObjects().isEmpty());
        auto window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window && QTest::qWaitForWindowExposed(window));
        ui.session.restore();
        auto nav = window->findChild<QObject *>("navigation");
        auto panel = window->findChild<QQuickItem *>("rightPanel");
        auto dock = window->findChild<QQuickItem *>("playerDock");
        auto stage = window->findChild<QQuickItem *>("stage");
        auto dockButton = window->findChild<QQuickItem *>("dockLyrics");
        auto topButton = window->findChild<QQuickItem *>("toggleLyrics");
        auto list = window->findChild<QQuickItem *>("lyricsList");
        auto state = window->findChild<QQuickItem *>("lyricsState");
        auto retry = window->findChild<QQuickItem *>("lyricsRetry");
        auto follow = window->findChild<QQuickItem *>("lyricsFollow");
        auto later = window->findChild<QQuickItem *>("lyricsLater");
        auto reset = window->findChild<QQuickItem *>("lyricsResetTiming");
        auto close = window->findChild<QQuickItem *>("closeRightPanel");
        QVERIFY(nav && panel && dock && stage && dockButton && topButton && list && state);
        QVERIFY(retry && follow && later && reset && close);
        const auto click = [window](QQuickItem *item) {
            QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                              item->mapToScene({item->width() / 2, item->height() / 2}).toPoint());
        };
        const auto bounds = [](QQuickItem *item) {
            return item->mapRectToScene(item->boundingRect());
        };
        Timeline paused;
        paused.state = Transport::Paused;
        paused.position = 0.5;
        paused.current = {"song", "Titre", "Artiste", "", "track", 120};
        emit source.timeline(paused);
        const auto page = nav->property("page");
        QTRY_VERIFY(dockButton->isVisible() && topButton->isVisible());
        QVERIFY2(source.lyricTickets.isEmpty(), "Lyrics load only while shown");

        click(dockButton);
        QTRY_COMPARE(panel->width(), 310);
        QVERIFY(ui.lyrics.enabled());
        QCOMPARE(source.lyricTickets.size(), 1);
        QVERIFY(state->isVisible() && !list->isVisible());
        emit source.lyricsFailed(source.lyricTickets.last());
        QTRY_VERIFY(retry->isVisible());
        click(retry);
        QCOMPARE(source.lyricTickets.size(), 2);
        QString lrc;
        for (int i = 0; i < 40; ++i)
            lrc += QString("[%1:%2.00]Synthetic line %3%4\n")
                       .arg(i * 2 / 60 + 0, 2, 10, QChar('0'))
                       .arg((1 + i * 2) % 60, 2, 10, QChar('0'))
                       .arg(i)
                       .arg(i == 9 ? " is long enough to wrap" : "");
        emit source.lyricsFound(source.lyricTickets.last(), LyricsFormat::fromLrc(lrc, 120000));
        QTRY_COMPARE(list->property("count").toInt(), 40);
        QVERIFY(list->isVisible() && !state->isVisible());
        QVERIFY(!bounds(panel).intersects(bounds(dock)));
        QVERIFY(style == "fixed" ? !bounds(stage).intersects(bounds(dock))
                                 : bounds(stage).contains(bounds(dock)));

        const auto line = [list](int index) {
            QQuickItem *item = nullptr;
            QMetaObject::invokeMethod(list, "itemAtIndex", Q_RETURN_ARG(QQuickItem *, item),
                                      Q_ARG(int, index));
            return item;
        };
        QTRY_VERIFY(line(3));
        QTRY_VERIFY(line(9));
        const auto restingHeight = line(9)->height();
        click(line(3));
        QCOMPARE(source.actions, QList<Action>{Action::Seek});
        QCOMPARE(source.values.last(), 7);

        // Dragging the lyrics scrolls them without seeking and stops following.
        const QPoint from = list->mapToScene({list->width() / 2, list->height() * 0.8}).toPoint();
        QTest::mousePress(window, Qt::LeftButton, Qt::NoModifier, from);
        for (int dy = 10; dy <= 200; dy += 10)
            QTest::mouseMove(window, from - QPoint(0, dy));
        QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier, from - QPoint(0, 200));
        QTRY_VERIFY(list->property("contentY").toReal() > 0);
        QCOMPARE(source.actions.size(), 1);
        emit source.elapsed(20.5);
        QTRY_VERIFY(follow->isVisible());
        click(follow);
        QTRY_VERIFY(!follow->isVisible());

        // Lines use native glyphs, because the default renderer keeps a large glyph for every
        // character shown. They must not stay transformed. The sung line is larger, but it must
        // neither move the others nor reach past the list, which would cut its last letters.
        const auto words = [&line](int index) { return lyricText(line(index)); };
        const auto typeSize = [](QQuickItem *text) {
            return text->property("font").value<QFont>().pixelSize();
        };
        QTRY_VERIFY(words(9) && words(10));
        QTRY_COMPARE(typeSize(words(9)), typeSize(words(10)) + 1);
        for (const int index : {9, 10}) {
            QCOMPARE(words(index)->property("renderType").toInt(), 1); // Text.NativeRendering
            QTRY_COMPARE(words(index)->scale(), 1.0);
        }
        QVERIFY(words(9)->property("lineCount").toInt() > 1);
        QCOMPARE(line(9)->height(), restingHeight);
        QVERIFY(line(9)->height() > line(10)->height());
        // The bounding rectangle of a Text ignores its padding.
        const auto drawn =
            words(9)->boundingRect().translated(words(9)->property("leftPadding").toReal(), 0);
        QVERIFY(words(9)->mapRectToItem(list, drawn).right() <= list->width());

        // The keyboard cursor starts on the current line (line 9 at 20.5 s).
        list->forceActiveFocus();
        QTest::keyClick(window, Qt::Key_Down);
        QTest::keyClick(window, Qt::Key_Down);
        QVERIFY(follow->isVisible());
        QTest::keyClick(window, Qt::Key_Return);
        QCOMPARE(source.actions.size(), 2);
        QCOMPARE(source.values.last(), 21);

        click(later);
        QCOMPARE(ui.lyrics.offset(), 250);
        click(reset);
        QCOMPARE(ui.lyrics.offset(), 0);

        click(close);
        QTRY_COMPARE(panel->width(), 0);
        QVERIFY(!ui.lyrics.enabled());
        QTest::keyClick(window, Qt::Key_L, Qt::ControlModifier);
        QTRY_COMPARE(panel->width(), 310);
        QVERIFY(nav->property("lyricsPanel").toBool());
        click(topButton);
        QTRY_COMPARE(panel->width(), 0);
        QCOMPARE(source.lyricTickets.size(), 2);
        QCOMPARE(nav->property("page"), page);
        QCOMPARE(ui.playback.time.state, Transport::Paused);
        QCOMPARE(source.actions, (QList<Action>{Action::Seek, Action::Seek}));
    }
};
QTEST_MAIN(ProviderTest)
#include "provider.moc"
