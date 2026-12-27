#include "fake_provider.h"
#include "settled.h"
#include "theme.h"
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QLocale>
#include <QQmlIncubationController>
#include <QQmlProperty>
#include <QQuickItem>
#include <QQuickItemGrabResult>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QSaveFile>
#include <QScopeGuard>
#include <QSettings>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <algorithm>
#include <cmath>

// WCAG relative luminance.
double luminance(const QColor &colour) {
    const auto linear = [](double value) {
        return value <= 0.04045 ? value / 12.92 : std::pow((value + 0.055) / 1.055, 2.4);
    };
    return 0.2126 * linear(colour.redF()) + 0.7152 * linear(colour.greenF()) +
           0.0722 * linear(colour.blueF());
}

double contrast(const QColor &a, const QColor &b) {
    const double x = luminance(a) + 0.05, y = luminance(b) + 0.05;
    return std::max(x, y) / std::min(x, y);
}

class ProviderTest : public QObject {
    Q_OBJECT

    static QQuickItem *control(QQuickItem *root, const QString &name) {
        if (root->objectName() == name)
            return root;
        for (auto *child : root->childItems())
            if (auto *match = control(child, name))
                return match;
        return nullptr;
    }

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
    void libraryTotals() {
        FakeProvider source;
        source.defer = true;
        source.sizes = {{Section::Albums, 340}};
        Interface ui(source);
        QQmlApplicationEngine engine;
        ui.load(engine, false);
        QVERIFY(!engine.rootObjects().isEmpty());
        auto *nav = engine.rootObjects().first()->findChild<QObject *>("navigation");
        QVERIFY(nav);
        ui.session.restore();
        const auto visit = [nav](const char *page) {
            return QMetaObject::invokeMethod(nav, "visit", Q_ARG(QVariant, page),
                                             Q_ARG(QVariant, QVariantMap{}), Q_ARG(QVariant, ""));
        };
        const auto total = [nav] { return nav->property("total").toInt(); };
        const Media one{"a", "A", "", "", "album"}, two{"b", "B", "", "", "album"};
        QVERIFY(visit("albums"));
        QCOMPARE(total(), 340);
        emit source.results(source.lastTicket, {one, two}, true);
        QCOMPARE(total(), 340);
        // A source that cannot count tells its total with the last page of the listing.
        QVERIFY(visit("artists"));
        QCOMPARE(total(), 0);
        emit source.results(source.lastTicket, {one, two}, true);
        QCOMPARE(total(), 0);
        QVERIFY(QMetaObject::invokeMethod(nav, "fetch"));
        emit source.results(source.lastTicket, {{"c", "C", "", "", "artist"}}, false);
        QCOMPARE(total(), 3);
        // An answer for a page that the user left changes nothing.
        emit source.counted(source.lastTicket, 12);
        QCOMPARE(total(), 3);
    }
    void listDuration() {
        Catalog list;
        QSignalSpy changes(&list, &Catalog::durationChanged);
        const auto row = [](const char *key, int seconds) {
            return QVariant(QVariantMap{{"key", key}, {"duration", seconds}});
        };
        list.replace({row("a", 60), row("b", 125)});
        QCOMPARE(list.duration(), 185);
        list.append({row("c", 15)});
        QCOMPARE(list.duration(), 200);
        QCOMPARE(changes.size(), 2);
        // One song without a time leaves the sum unknown.
        list.append({row("d", 0)});
        QCOMPARE(list.duration(), 0);
        list.replace({row("a", 60)});
        QCOMPARE(list.duration(), 60);
        list.clear();
        QCOMPARE(list.duration(), 0);
    }
    void listArtist() {
        Catalog list;
        QSignalSpy changes(&list, &Catalog::artistChanged);
        const auto row = [](const char *key, const char *artist) {
            return QVariant(QVariantMap{{"key", key}, {"artist", artist}});
        };
        list.replace({row("a", "Alma"), row("b", "alma "), row("c", "")});
        QCOMPARE(list.artist(), "Alma");
        list.append({row("d", "Alma, Guest")});
        QCOMPARE(list.artist(), "");
        list.replace({row("a", ""), row("d", "Alma, Guest")});
        QCOMPARE(list.artist(), "Alma, Guest");
        QCOMPARE(changes.size(), 3);
        list.clear();
        QCOMPARE(list.artist(), "");
    }
    void listsWaitForThisComputer() {
        FakeProvider source;
        source.hasPanels = source.selectable = true;
        Playback playback(source);
        source.session.restore();
        QSignalSpy failures(&playback, &Playback::failure);
        playback.playSongs({"a", "b"});
        QCOMPARE(failures.size(), 1);
        QCOMPARE(source.plays, 0);
        emit source.session.localStarting();
        playback.playSongs({"a", "b"});
        QVERIFY(playback.state()["pending"].toBool());
        // The latest choice counts.
        playback.play("album", "song");
        playback.playSongs({"c", "", "d"});
        emit source.session.localResolved("pc");
        emit source.outputs({{"pc", "PC", 50, true}});
        QVERIFY(!playback.state()["pending"].toBool());
        QCOMPARE(source.plays, 1);
        QCOMPARE(source.songs, QStringList({"c", "d"}));
        // Pause forgets a choice that did not start yet.
        emit source.session.localStarting();
        emit source.outputs({});
        playback.playSongs({"e"});
        playback.control(Action::Toggle);
        QVERIFY(!playback.state()["pending"].toBool());
        emit source.session.localResolved("pc");
        emit source.outputs({{"pc", "PC", 50, true}});
        QCOMPARE(source.plays, 1);
        // Nothing to play is no choice.
        playback.playSongs({"", ""});
        playback.play("");
        QCOMPARE(source.plays, 1);
        // Another output takes the choice over, but not one that is gone.
        emit source.session.localStarting();
        emit source.outputs({{"kitchen", "Kitchen", 50, true}});
        playback.playSongs({"f"});
        playback.choose("attic");
        QVERIFY(!playback.state()["pending"].toBool());
        QCOMPARE(source.plays, 1);
        emit source.session.localStarting();
        playback.playSongs({"g"});
        playback.choose("kitchen");
        QVERIFY(!playback.state()["pending"].toBool());
        QCOMPARE(source.plays, 2);
        QCOMPARE(source.songs, QStringList{"g"});
        QCOMPARE(failures.size(), 1);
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
        // The fullscreen scene keeps an accent that is already light and lifts a dark one.
        QCOMPARE(defaults.values.value("litAccent"), defaults.values.value("accent"));
        const auto bright = Theme::read(path, {{"mode", "light"}}).values;
        QVERIFY(defaults.values["pageLuminance"].toDouble() < 0);
        QVERIFY(bright["pageLuminance"].toDouble() > 0);
        const auto custom = Theme::read(path, {{"mode", "light"},
                                               {"background", "#e3f3ff"},
                                               {"secondary", "#303844"},
                                               {"accent", "#302060"}});
        QVERIFY(custom.diagnostics.isEmpty());
        QVERIFY(custom.values["pageLuminance"].toDouble() < bright["pageLuminance"].toDouble());
        const auto dark = bright.value("accent").value<QColor>();
        const auto lit = bright.value("litAccent").value<QColor>();
        QVERIFY(lit.lightnessF() > 0.6 && lit.hslSaturationF() > 0.8);
        QVERIFY(qAbs(lit.hslHueF() - dark.hslHueF()) < 0.02);
        const auto grey = Theme::read(path, {{"mode", "light"}, {"accent", "#404040"}}).values;
        QVERIFY(grey.value("litAccent").value<QColor>().hslSaturationF() < 0.01);

        QVERIFY(saveTheme(path, R"({
            "background":"#80123456","duration":0,"radius":0,"size":18,
            "showSidebar":false,"showPlayer":false,"showVolume":false,
            "sidebarPosition":"right","accent":"#72e0ce"
        })"));
        const auto legacy = Theme::read(path);
        QCOMPARE(legacy.diagnostics.size(), 7);
        QCOMPARE(legacy.values["background"], defaults.values["background"]);
        QCOMPARE(legacy.values["accent"].value<QColor>(), QColor("#72e0ce"));
        for (auto key : {"duration", "size", "radius", "showSidebar", "showPlayer", "showVolume",
                         "sidebarPosition"})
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
    // An earlier version could float the player at the top and put navigation on the right.
    void retiredPlaces() {
        const auto position = [](const QVariantMap &choices) {
            const auto theme = Theme::read("", choices);
            return theme.diagnostics.isEmpty() ? theme.values["playerPosition"].toString()
                                               : theme.diagnostics.join(' ');
        };
        QCOMPARE(position({{"playerPosition", "top"}}), "bottom");
        QCOMPARE(position({{"playerStyle", "floating"}, {"playerPosition", "top"}}), "bottom");
        QCOMPARE(position({{"playerStyle", "fixed"}, {"playerPosition", "top"}}), "top");

        const auto previous = QCoreApplication::applicationName();
        QCoreApplication::setApplicationName("retired_places_test");
        QSettings prefs;
        const auto restore = qScopeGuard([&] {
            prefs.clear();
            QCoreApplication::setApplicationName(previous);
        });
        // The user has nothing to correct, and keeps the other choices.
        prefs.setValue("appearance/preferences",
                       R"({"density":"compact","playerPosition":"top","sidebarPosition":"right"})");
        FakeProvider source;
        System system(source);
        QCOMPARE(system.appearanceDiagnostics(), QStringList());
        QCOMPARE(system.appearance()["density"].toString(), "compact");
        QCOMPARE(system.appearance()["playerPosition"].toString(), "bottom");
    }
    void glassPreferences() {
        const auto defaults = Theme::read("").values;
        QCOMPARE(defaults["columnStyle"].toString(), "satin");
        QCOMPARE(defaults["glassMode"].toString(), "fixed");
        QCOMPARE(defaults["glassSeed"].toInt(), 0);
        QCOMPARE(defaults["reflection"].value<QColor>(), QColor("#2f85fe"));
        QCOMPARE(defaults["reflectionStrength"].toInt(), 8);
        QCOMPARE(defaults["tintStrength"].toInt(), 65);
        const auto invalid = Theme::read("", {{"columnStyle", "frost"},
                                              {"glassMode", "live"},
                                              {"glassSeed", 120000},
                                              {"tintStrength", -1},
                                              {"reflectionStrength", 8.5},
                                              {"reflection", "#00775533"}});
        QCOMPARE(invalid.diagnostics.size(), 6);
        QCOMPARE(invalid.values, defaults);

        QTemporaryDir directory;
        const auto path = directory.filePath("theme.json");
        QVERIFY(saveTheme(path, R"({"version":2,"columnStyle":"duo","glassMode":"random",
              "glassSeed":119999,"reflectionStrength":0,"reflection":"#b165a5","tintStrength":100})"));
        const auto file = Theme::read(path);
        QVERIFY(file.diagnostics.isEmpty());
        QCOMPARE(file.values["columnStyle"].toString(), "duo");
        QCOMPARE(file.values["glassMode"].toString(), "random");
        QCOMPARE(file.values["glassSeed"].toInt(), 119999);
        QCOMPARE(file.values["reflectionStrength"].toInt(), 0);
        QCOMPARE(file.values["reflection"].value<QColor>(), QColor("#b165a5"));
        QCOMPARE(file.values["secondary"], defaults["secondary"]);
        const auto solid = Theme::read(path, {{"columnStyle", "solid"}, {"sidebar", "#101010"}});
        const auto flat = Theme::columnColors(solid.values, {});
        QCOMPARE(flat["window"].value<QColor>(), QColor("#101010"));
        for (const auto side : {"navigation", "panel"})
            for (const auto height : {"top", "middle", "bottom"})
                QCOMPARE(flat[side].toMap()[height].value<QColor>(), QColor("#101010"));
        QVERIFY(Theme::columnColors(file.values, {}) != Theme::columnColors(defaults, {}));
        QImage sample(16, 16, QImage::Format_RGB32);
        sample.fill(Qt::red);
        const auto idle = Theme::columnColors(defaults, {});
        QVERIFY(Theme::columnColors(defaults, sample) != idle);
        for (const auto &overrides :
             {QVariantMap{{"columnTint", "theme"}}, QVariantMap{{"showBackdrop", false}}}) {
            const auto pinned = Theme::read("", overrides);
            QVERIFY(pinned.diagnostics.isEmpty());
            QCOMPARE(Theme::columnColors(pinned.values, sample), idle);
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
        // Where the page comes out from behind the toolbar. The anchor that keeps the rows in place
        // knows it.
        const auto line = [](QQuickItem *page) {
            for (const auto *child : page->children())
                if (const auto inset = child->property("inset"); inset.isValid())
                    return page->property("contentY").toReal() + inset.toReal();
            return qQNaN();
        };
        const auto standard = line(view) - view->property("contentY").toReal();
        QVERIFY(standard > 0);
        view->setProperty("contentY", row->y() + 8 - standard);
        QVERIFY(QMetaObject::invokeMethod(view.data(), "forceLayout"));
        QTRY_COMPARE(line(view), row->y() + 8);

        QSignalSpy changed(&system, &System::themeChanged);
        const auto path = system.appearancePath();
        QVERIFY(QDir().mkpath(QFileInfo(path).absolutePath()));
        QVERIFY(saveTheme(path, R"({
            "version":1,"background":"#112233","density":"compact","sidebarWidth":232,
            "playerStyle":"fixed","playerPosition":"top","motion":"off"
        })"));
        QTRY_COMPARE(changed.size(), 1);
        QTRY_COMPARE(stage->property("color").value<QColor>(), QColor("#112233"));
        QCOMPARE(sidebar->width(), 196);
        QCOMPARE(stage->x(), sidebar->width());
        QCOMPARE(dock->y(), 0);
        QCOMPARE(content->property("item").value<QQuickItem *>(), view.data());
        QCOMPARE(view->property("currentIndex").toInt(), 24);
        QTRY_COMPARE(line(view), row->y() + 8);
        // The toolbar now takes less room, and the row stays in place once everything settles.
        QTest::qWait(50);
        QVERIFY(line(view) - view->property("contentY").toReal() < standard);
        QCOMPARE(line(view), row->y() + 8);
        QCOMPARE(nav->property("page").toString(), "search");
        QCOMPARE(nav->property("query").toString(), "jazz");
        QCOMPARE(field->property("text").toString(), "jazz");
        QCOMPARE(nav->property("history").toList(), history);
        QCOMPARE(source.requests, requests);
        QCOMPARE(ui.playback.time, playing);
        QVERIFY(source.actions.isEmpty());

        QVERIFY(QMetaObject::invokeMethod(nav, "showQueue"));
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
        grid->setProperty("contentY",
                          card->y() + 8 - line(grid) + grid->property("contentY").toReal());
        QVERIFY(QMetaObject::invokeMethod(grid, "forceLayout"));
        int firstVisible = -1;
        QVERIFY(QMetaObject::invokeMethod(grid, "indexAt", Q_RETURN_ARG(int, firstVisible),
                                          Q_ARG(qreal, 1), Q_ARG(qreal, line(grid))));
        QVERIFY(firstVisible >= 0);
        const auto cellWidth = grid->property("cellWidth").toReal();
        QVERIFY(saveTheme(path, R"({"version":2,"motion":"off","density":"compact"})"));
        QTRY_COMPARE(changed.size(), 5);
        QVERIFY(grid->property("cellWidth").toReal() != cellWidth);
        QCOMPARE(grid->property("currentIndex").toInt(), 30);
        QQuickItem *firstCard = nullptr;
        QVERIFY(QMetaObject::invokeMethod(
            grid, "itemAtIndex", Q_RETURN_ARG(QQuickItem *, firstCard), Q_ARG(int, firstVisible)));
        QVERIFY(firstCard);
        QTRY_VERIFY_WITH_TIMEOUT(qAbs(line(grid) - firstCard->y() - 8) < 1, 1000);
        QCOMPARE(ui.playback.time, playing);
    }
    // Pages start below the toolbar, then scroll behind it. Only its buttons are in the way.
    void pageBehindToolbar() {
        const auto previous = QCoreApplication::applicationName();
        QCoreApplication::setApplicationName("page_toolbar_test");
        QSettings prefs;
        prefs.clear();
        const auto restore = qScopeGuard([&] {
            prefs.clear();
            QCoreApplication::setApplicationName(previous);
        });
        FakeProvider source;
        source.defer = true;
        source.hasPanels = true;
        Interface ui(source);
        ui.system.setPreference("motion", "off");
        QQmlApplicationEngine engine;
        ui.load(engine, false);
        QVERIFY(!engine.rootObjects().isEmpty());
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window && QTest::qWaitForWindowExposed(window));
        ui.session.restore();
        auto *nav = window->findChild<QObject *>("navigation");
        auto *stage = window->findChild<QQuickItem *>("stage");
        auto *content = window->findChild<QQuickItem *>("pageContent");
        auto *toolbar = window->findChild<QQuickItem *>("pageToolbar");
        auto *dock = window->findChild<QQuickItem *>("playerDock");
        QVERIFY(nav && stage && content && toolbar && dock);
        const auto bounds = [](QQuickItem *item) {
            return item->mapRectToScene(item->boundingRect());
        };
        const auto visit = [nav](const QString &page, const QVariantMap &subject = {}) {
            return QMetaObject::invokeMethod(nav, "visit", Q_ARG(QVariant, page),
                                             Q_ARG(QVariant, subject), Q_ARG(QVariant, ""));
        };
        const auto view = [content] { return content->property("item").value<QQuickItem *>(); };
        const qreal clear = bounds(toolbar).bottom();
        // The highest text or cover that a page shows, without the room it leaves above.
        const auto highest = [&](QQuickItem *page) {
            qreal top = window->height();
            const auto walk = [&](auto &&self, QQuickItem *item) -> void {
                for (auto *child : item->childItems()) {
                    if (!child->isVisible())
                        continue;
                    if (!child->property("text").toString().isEmpty() ||
                        child->objectName() == "featuredCover" ||
                        child->objectName() == "trackCover")
                        top = std::min(top, bounds(child).top() +
                                                child->property("topPadding").toReal());
                    self(self, child);
                }
            };
            walk(walk, page);
            return top;
        };
        const QVariantMap song{{"key", "song"}, {"kind", "track"}, {"title", "Song"}};
        const QVariantMap album{{"key", "album"}, {"kind", "album"}, {"title", "Album"}};
        const QList<std::pair<QString, QVariantMap>> pages{{"home", {}},      {"albums", {}},
                                                           {"tracks", {}},    {"track", song},
                                                           {"detail", album}, {"settings", {}}};
        QHash<QString, qreal> starts;
        for (const auto &[page, subject] : pages) {
            QVERIFY(visit(page, subject));
            QCOMPARE(nav->property("page").toString(), page);
            QCoreApplication::processEvents();
            QTRY_COMPARE(bounds(view()).top(), bounds(stage).top());
            QTRY_VERIFY2(
                highest(view()) >= clear && highest(view()) < clear + 60,
                qPrintable(page +
                           QString(" starts at %1, below %2").arg(highest(view())).arg(clear)));
            starts.insert(page, highest(view()));
        }
        // The large titles do not move from one page to the next.
        QCOMPARE(starts["albums"], starts["home"]);
        QCOMPARE(starts["settings"], starts["home"]);

        QVERIFY(visit("albums"));
        QList<Media> albums;
        for (int i = 0; i < 60; ++i)
            albums.append({QString::number(i), "Album", "Artist", "", "album"});
        emit source.results(source.lastTicket, albums, false);
        auto *grid = view();
        QTRY_COMPARE(grid->property("count").toInt(), 60);
        QCoreApplication::processEvents();
        // Bring a cover to the very top of the stage, and another one behind the player.
        QQuickItem *cover = nullptr;
        grid->setProperty("contentY", 2 * grid->property("cellHeight").toReal() + 10);
        QVERIFY(QMetaObject::invokeMethod(grid, "forceLayout"));
        QVERIFY(QMetaObject::invokeMethod(grid, "itemAtIndex", Q_RETURN_ARG(QQuickItem *, cover),
                                          Q_ARG(int, 10)));
        QVERIFY(cover && bounds(cover).top() <= bounds(stage).top());
        const auto click = [window](const QPointF &at) {
            QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, at.toPoint());
        };
        auto *forward = control(toolbar, "goForward");
        QVERIFY(forward && !forward->isEnabled());
        click(bounds(forward).center());
        QCOMPARE(nav->property("page").toString(), "albums");
        // The empty margin of the player, in front of the middle of a card.
        const qreal cell = grid->property("cellWidth").toReal();
        const qreal middle =
            (std::floor(grid->mapFromScene(bounds(dock).center()).x() / cell) + 0.5) * cell;
        const QPointF margin(grid->mapToScene({middle, 0}).x(), bounds(dock).bottom() - 4);
        int hidden = -1;
        QVERIFY(QMetaObject::invokeMethod(
            grid, "indexAt", Q_RETURN_ARG(int, hidden), Q_ARG(qreal, middle),
            Q_ARG(qreal, grid->mapFromScene(margin).y() + grid->property("contentY").toReal())));
        QVERIFY(hidden >= 0);
        click(margin);
        QCOMPARE(nav->property("page").toString(), "albums");
        // Between the groups, the page answers as anywhere else. The middle may be between two
        // cards.
        const QPointF open(bounds(stage).center().x() + grid->property("cellWidth").toReal() / 4,
                           bounds(forward).center().y());
        click(open);
        QCOMPARE(nav->property("page").toString(), "detail");

        // A short window has a smaller title. A page that starts with it keeps doing so.
        QVERIFY(visit("albums"));
        emit source.results(source.lastTicket, albums, false);
        grid = view();
        QTRY_COMPARE(grid->property("count").toInt(), 60);
        QCoreApplication::processEvents();
        QTRY_COMPARE(grid->property("contentY"), grid->property("originY"));
        auto *header = grid->property("headerItem").value<QQuickItem *>();
        QVERIFY(header);
        for (const auto next : {QSize(900, 580), window->size()}) {
            const qreal before = header->height();
            window->resize(next);
            QTRY_VERIFY(header->height() != before);
            QTRY_COMPARE(grid->property("contentY"), grid->property("originY"));
        }
    }
    // Only the light player's shadow may extend beyond the rounded outlines.
    void glassOutlines() {
        if (qgetenv("QT_QUICK_BACKEND") == "software")
            QSKIP("Glass requires a shader backend. Run this slot under Xvfb with OpenGL.");
        const auto previous = QCoreApplication::applicationName();
        QCoreApplication::setApplicationName("glass_outlines_test");
        QSettings prefs;
        prefs.clear();
        const auto restore = qScopeGuard([&] {
            prefs.clear();
            QCoreApplication::setApplicationName(previous);
        });
        FakeProvider source;
        source.defer = true;
        source.hasPanels = true;
        Interface ui(source);
        ui.system.setPreference("motion", "off");
        QQmlApplicationEngine engine;
        ui.load(engine, false);
        QVERIFY(!engine.rootObjects().isEmpty());
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window && QTest::qWaitForWindowExposed(window));
        ui.session.restore();
        auto *nav = window->findChild<QObject *>("navigation");
        auto *toolbar = window->findChild<QQuickItem *>("pageToolbar");
        auto *dock = window->findChild<QQuickItem *>("playerDock");
        auto *content = window->findChild<QQuickItem *>("pageContent");
        QVERIFY(nav && toolbar && dock && content);
        QVERIFY(toolbar->property("frosted").toBool());
        QVERIFY(QMetaObject::invokeMethod(nav, "visit", Q_ARG(QVariant, "albums"),
                                          Q_ARG(QVariant, QVariantMap{}), Q_ARG(QVariant, "")));
        QList<Media> albums;
        for (int i = 0; i < 60; ++i)
            albums.append({QString::number(i), "Album", "Artist",
                           QString("qrc:/assets/art/%1.jpg").arg(i % 6), "album"});
        emit source.results(source.lastTicket, albums, false);
        auto *grid = content->property("item").value<QQuickItem *>();
        QTRY_COMPARE(grid->property("count").toInt(), 60);
        QCoreApplication::processEvents();
        // Covers behind the left buttons and behind every corner of the player.
        grid->setProperty("contentY", grid->property("cellHeight").toReal() + 60);
        QTest::qWait(700);

        // The glass looks the same each time it comes back. Compare it without its controls: Qt can
        // smooth the edges of a text in another way the second time. The page behind has some too.
        auto *controls = dock->findChild<QQuickItem *>("playerControls");
        QVERIFY(controls);
        controls->setOpacity(0);
        const auto glass = [&] {
            QTest::qWait(300);
            const auto shot = window->grabWindow();
            const auto area = dock->mapRectToScene(dock->boundingRect());
            const qreal scale = shot.devicePixelRatio();
            return shot.copy(QRectF(area.topLeft() * scale, area.size() * scale).toAlignedRect());
        };
        const auto first = glass();
        const auto changed = [&] {
            const auto now = glass();
            int count = now.size() == first.size() ? 0 : -1;
            for (int y = 0; count >= 0 && y < now.height(); ++y)
                for (int x = 0; x < now.width(); ++x) {
                    const auto a = now.pixelColor(x, y), b = first.pixelColor(x, y);
                    count += std::abs(a.red() - b.red()) > 6 ||
                             std::abs(a.green() - b.green()) > 6 ||
                             std::abs(a.blue() - b.blue()) > 6;
                }
            return count;
        };
        ui.system.setPreference("blur", false);
        QVERIFY(changed() > 10000);
        ui.system.setPreference("blur", true);
        QCOMPARE(changed(), 0);
        ui.system.setPreference("mode", "light");
        QVERIFY(changed() > 10000);
        ui.system.setPreference("mode", "dark");
        QCOMPARE(changed(), 0);
        window->setProperty("immersive", true);
        QTRY_VERIFY(window->findChild<QQuickItem *>("immersivePlayer"));
        QVERIFY(changed() > 10000);
        window->setProperty("immersive", false);
        QCOMPARE(changed(), 0);
        controls->setOpacity(1);

        for (const auto mode : {"dark", "light"}) {
            ui.system.setPreference("mode", mode);
            QTest::qWait(200);
            const auto with = window->grabWindow();
            toolbar->setVisible(false);
            dock->setVisible(false);
            QTest::qWait(100);
            const auto without = window->grabWindow();
            toolbar->setVisible(true);
            dock->setVisible(true);
            QCOMPARE(with.size(), without.size());
            const qreal scale = with.devicePixelRatio();
            const auto row = toolbar->mapRectToScene(toolbar->boundingRect());
            const auto player = dock->mapRectToScene(dock->boundingRect());
            QList<std::pair<QRectF, qreal>> panes{{player, 20}};
            for (auto *group : toolbar->childItems())
                if (group->isVisible() && group->property("glass").toBool())
                    panes.append(
                        {group->mapRectToScene(group->boundingRect()), group->height() / 2});
            // The player, the buttons on the left and the ones that open a column.
            QCOMPARE(panes.size(), 3);
            // Signed distance to a rounded rectangle, positive outside.
            const auto away = [](QPointF at, QRectF box, qreal radius) {
                const qreal x = std::abs(at.x() - box.center().x()) - box.width() / 2 + radius;
                const qreal y = std::abs(at.y() - box.center().y()) - box.height() / 2 + radius;
                return std::hypot(std::max(x, 0.0), std::max(y, 0.0)) +
                       std::min(std::max(x, y), 0.0) - radius;
            };
            // Only the light player casts the two soft shadows of popup.frag. Check the
            // page through them at the corners, with the same tolerance as the toolbar.
            const auto shadowed = [&](QPointF at, QColor page) {
                const auto fall = [&](qreal drop, qreal spread) {
                    constexpr qreal rise = 0.3;
                    const auto distance = away(at - QPointF(0, rise * drop), player, 20);
                    const auto t = std::clamp(0.5 - distance / (2 * rise * spread), 0., 1.);
                    return t * t * (3 - 2 * t);
                };
                const auto alpha = 1 - (1 - 0.2 * fall(20, 54)) * (1 - 0.12 * fall(2, 9));
                const auto blend = [alpha](int channel, int ink) {
                    return qRound(channel + alpha * (ink - channel));
                };
                return QColor(blend(page.red(), 44), blend(page.green(), 35),
                              blend(page.blue(), 35));
            };
            int checked = 0, covered = 0;
            for (const auto &area : {row, player})
                for (int y = qCeil(area.top() * scale); y < area.bottom() * scale; ++y)
                    for (int x = qCeil(area.left() * scale); x < area.right() * scale; ++x) {
                        const QPointF at((x + 0.5) / scale, (y + 0.5) / scale);
                        qreal nearest = 1e6;
                        for (const auto &[box, radius] : panes)
                            nearest = std::min(nearest, away(at, box, radius));
                        const auto a = with.pixelColor(x, y);
                        auto b = without.pixelColor(x, y);
                        if (nearest < 1) {
                            covered += a != b;
                            continue;
                        }
                        if (area == player && mode == QLatin1String("light"))
                            b = shadowed(at, b);
                        ++checked;
                        QVERIFY2(std::abs(a.red() - b.red()) <= 1 &&
                                     std::abs(a.green() - b.green()) <= 1 &&
                                     std::abs(a.blue() - b.blue()) <= 1,
                                 qPrintable(QString("%1: the page changes at %2,%3, %4 px away "
                                                    "from the glass")
                                                .arg(mode)
                                                .arg(x)
                                                .arg(y)
                                                .arg(nearest)));
                    }
            QVERIFY(checked > 10000);
            QVERIFY(covered > 10000);
        }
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
        auto shown = window->findChild<QQuickItem *>("panelContent");
        auto field = window->findChild<QQuickItem *>("searchField");
        auto volume = window->findChild<QQuickItem *>("volumeSlider");
        auto title = window->findChild<QQuickItem *>("dockTitle");
        auto progress = window->findChild<QQuickItem *>("progressSlider");
        QVERIFY(nav && dock && side && stage && panel && shown && field && volume && title &&
                progress);
        QVERIFY(progress->property("anchored").toBool());
        QVERIFY(volume->property("anchored").toBool());
        field->forceActiveFocus();
        const auto bounds = [](QQuickItem *item) {
            return item->mapRectToScene(item->boundingRect());
        };
        for (int mask = 0; mask < 8; ++mask) {
            bool fixed = mask & 1, top = mask & 2, compact = mask & 4;
            system.setPreference("playerStyle", fixed ? "fixed" : "floating");
            system.setPreference("playerPosition", top ? "top" : "bottom");
            system.setPreference("density", compact ? "compact" : "standard");
            for (auto size : {QSize(900, 580), QSize(1121, 720), QSize(1320, 820)}) {
                QVERIFY(resized(window, size));
                for (int state = 0; state < 3; ++state) {
                    nav->setProperty("lyricsPanel", state == 2);
                    nav->setProperty("panel", state != 0);
                    QCoreApplication::processEvents();
                    QVERIFY(field->hasActiveFocus() && field->isVisible());
                    QVERIFY(side->width() > 0 && dock->isVisible() && volume->isVisible());
                    QCOMPARE(dock->y() < window->height() / 2, fixed && top);
                    QCOMPARE(dock->width() == window->width(), fixed);
                    QCOMPARE(panel->isVisible(), state != 0);
                    QVERIFY(!bounds(side).intersects(bounds(dock)));
                    QVERIFY(!state || !bounds(shown).intersects(bounds(dock)));
                    // A small window has it over the page, the others beside it.
                    QVERIFY(!state ||
                            (size.width() > 1120 ? !bounds(stage).intersects(bounds(panel))
                                                 : bounds(stage).contains(bounds(panel))));
                    QVERIFY(fixed ? !bounds(stage).intersects(bounds(dock))
                                  : bounds(stage).contains(bounds(dock)));
                    QTRY_VERIFY_WITH_TIMEOUT(bounds(dock).contains(bounds(volume)), 250);
                    QTRY_VERIFY_WITH_TIMEOUT(title->width() >= 60, 250);
                    QVERIFY(bounds(dock).contains(bounds(title)));
                }
            }
        }
        auto pane = window->findChild<QQuickItem *>("pageGlass");
        const auto artwork = [pane] { return pane->findChild<QQuickItem *>("backdrop"); };
        auto panelSurface = panel->findChild<QQuickItem *>("panelSurface");
        QVERIFY(pane && artwork() && panelSurface);
        const auto columns = system.columnColors({});
        QCOMPARE(window->color(), columns["window"].value<QColor>());
        QCOMPARE(panelSurface->property("tones").toMap(), columns["panel"].toMap());
        QVERIFY(artwork()->property("source").toUrl().isEmpty());
        const auto accent = system.appearance()["accent"].value<QColor>();
        QCOMPARE(pane->property("primary").value<QColor>(), accent);
        const QVariantMap album{{"key", "cover"},
                                {"kind", "album"},
                                {"title", "Album"},
                                {"art", "qrc:/assets/art/0.jpg"}};
        QVERIFY(QMetaObject::invokeMethod(nav, "visit", Q_ARG(QVariant, "detail"),
                                          Q_ARG(QVariant, album), Q_ARG(QVariant, "")));
        QTRY_VERIFY(pane->property("hasPalette").toBool());
        QCOMPARE(artwork()->property("source").toUrl(), QUrl("qrc:/assets/art/0.jpg"));
        QVERIFY(!artwork()->isVisible());
        QCOMPARE(artwork()->property("mipmap"), QVariant(false));
        system.setPreference("blur", false);
        QVERIFY(pane->property("hasPalette").toBool());
        QVERIFY(system.appearance()["showBackdrop"].toBool());
        system.setPreference("showBackdrop", false);
        QTRY_VERIFY(!pane->property("hasPalette").toBool());
        QVERIFY(artwork()->property("source").toUrl().isEmpty());
        QCOMPARE(pane->property("primary").value<QColor>(), accent);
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
    void glassControls() {
        const auto previous = QCoreApplication::applicationName();
        QCoreApplication::setApplicationName("glass_controls_test");
        QSettings prefs;
        prefs.clear();
        const auto restore = qScopeGuard([&] {
            prefs.clear();
            QCoreApplication::setApplicationName(previous);
        });
        FakeProvider source;
        Interface ui(source);
        ui.system.setPreference("motion", "off");
        QQmlApplicationEngine engine;
        ui.load(engine, false);
        QVERIFY(!engine.rootObjects().isEmpty());
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window && QTest::qWaitForWindowExposed(window));
        auto *pane = window->findChild<QQuickItem *>("pageGlass");
        auto *side = window->findChild<QQuickItem *>("navigationSurface");
        auto *panel = window->findChild<QQuickItem *>("panelSurface");
        auto *dock = window->findChild<QQuickItem *>("playerDock");
        QVERIFY(pane && side && panel && dock);
        const auto click = [&](const char *name) {
            auto *button = control(window->contentItem(), name);
            return button && button->isVisible() && QMetaObject::invokeMethod(button, "clicked");
        };
        const auto seed = [pane] { return pane->property("seed").toInt(); };
        QVERIFY(click("settings-look"));
        QCOMPARE(seed(), 0);
        QVERIFY(click("glassMode-random"));
        const int first = seed();
        QVERIFY(click("shuffleGlass"));
        const int picked = seed();
        QVERIFY(first != picked && picked >= 0 && picked < 120000);
        QVERIFY(click("columnStyle-solid"));
        QCOMPARE(ui.system.appearance()["columnStyle"].toString(), "solid");
        // Qt 6.8 finds the script values that hold these colours different even when they match.
        const auto tones = side->property("tones").toMap();
        QVERIFY(!tones.isEmpty());
        QCOMPARE(panel->property("tones").toMap(), tones);
        QVERIFY(!side->property("gradient").value<QJSValue>().isObject());
        QVERIFY(!panel->property("gradient").value<QJSValue>().isObject());
        QVERIFY(click("columnStyle-duo"));
        QVERIFY(side->property("gradient").value<QJSValue>().isObject());
        QVERIFY(panel->property("gradient").value<QJSValue>().isObject());
        QVERIFY(pane->isVisible() && dock->isVisible());
        window->resize(900, 580);
        ui.system.setPreference("mode", "light");
        QCOMPARE(seed(), picked);
        QVERIFY(click("keepGlass"));
        QCOMPARE(seed(), picked);
        QCOMPARE(ui.system.appearance()["glassMode"].toString(), "fixed");
        auto *slider = control(window->contentItem(), "slider-reflectionStrength");
        QVERIFY(slider);
        slider->forceActiveFocus();
        QTest::keyClick(window, Qt::Key_Right);
        QCOMPARE(ui.system.appearance()["reflectionStrength"].toInt(), 9);
        QVERIFY(click("toggle-columnTint"));
        System restored(source);
        QCOMPARE(restored.appearance()["columnTint"].toString(), "theme");
        QCOMPARE(restored.appearance()["glassSeed"].toInt(), picked);
        QCOMPARE(restored.appearance()["columnStyle"].toString(), "duo");
        QCOMPARE(restored.appearance(), ui.system.appearance());
        QVERIFY(click("glassMode-animated"));
        QVERIFY(!pane->property("moving").toBool());
        ui.system.setPreference("motion", "reduced");
        QVERIFY(!pane->property("moving").toBool());
        QCOMPARE(seed(), picked);
        QVERIFY(click("resetAppearance"));
        QCOMPARE(ui.system.appearance(), Theme::read("").values);
    }
    void artworkContrast() {
        // The page behind a cover keeps the side of the theme. Its inks stay readable on the
        // brightest page that a white cover gives, or on the darkest one for a pale theme.
        for (const bool pale : {false, true})
            for (const auto accent : {"", "#fea82f", "#7a5cff", "#823b26", "#ffffff", "#000000"}) {
                QVariantMap picks{{"mode", pale ? "light" : "dark"}};
                if (*accent)
                    picks["accent"] = accent;
                const auto ink = Theme::read("", picks).values["pageInk"].toMap();
                const double bound = ink["pageLuminance"].toDouble();
                QCOMPARE(bound > 0, pale);
                // The page behind a white cover, or behind a black one.
                const QColor hardest = pale ? QColor(153, 152, 151) : QColor(91, 91, 91);
                const auto ratio = [&](const char *role) {
                    return contrast(ink[role].value<QColor>(), hardest);
                };
                QVERIFY2(ratio("text") > 6.5, accent);
                QVERIFY2(ratio("dim") > 4.5, accent);
                QVERIFY2(ratio("mark") > 4.5, accent);
                // The fill of a picked song shows, and leaves its text as readable.
                for (const auto *fill : {"picked", "pickedHot"}) {
                    const auto over = ink[fill].value<QColor>();
                    const auto row = [&](auto channel) {
                        return std::lerp((hardest.*channel)(), (over.*channel)(), over.alphaF());
                    };
                    const auto below = QColor::fromRgbF(row(&QColor::redF), row(&QColor::greenF),
                                                        row(&QColor::blueF));
                    QVERIFY2(contrast(ink["text"].value<QColor>(), below) > 4.49, accent);
                    QVERIFY2(over.alphaF() > 0.12, accent);
                }
            }
        // Ink that lies straight on a picture does not depend on the theme.
        const auto light = Theme::read("", {{"mode", "light"}}).values;
        const auto dark = Theme::read("", {{"mode", "dark"}}).values;
        for (const auto key : {"darkGlass", "lightGlass"}) {
            const auto ink = light[key].toMap();
            const auto other = dark[key].toMap();
            QCOMPARE(ink["pageLuminance"], other["pageLuminance"]);
            QCOMPARE(ink["text"], other["text"]);
            QCOMPARE(ink["dim"], other["dim"]);
        }
        QVERIFY(light["darkGlass"].toMap()["pageLuminance"].toDouble() < 0);
        QVERIFY(light["lightGlass"].toMap()["pageLuminance"].toDouble() > 0);
    }
    void pageGlassRendering() {
        if (qgetenv("QT_QUICK_BACKEND") == "software")
            QSKIP("Page glass requires a shader backend. Run this slot under Xvfb with OpenGL.");

        const auto previous = QCoreApplication::applicationName();
        QCoreApplication::setApplicationName("page_glass_test");
        QSettings prefs;
        prefs.clear();
        const auto restore = qScopeGuard([&] {
            prefs.clear();
            QCoreApplication::setApplicationName(previous);
        });
        FakeProvider source;
        Interface ui(source);
        ui.system.setPreference("mode", "light");
        ui.system.setPreference("motion", "off");
        QQmlApplicationEngine engine;
        ui.load(engine, false);
        QVERIFY(!engine.rootObjects().isEmpty());
        auto window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window && QTest::qWaitForWindowExposed(window));
        ui.session.restore();
        auto nav = window->findChild<QObject *>("navigation");
        auto pane = window->findChild<QQuickItem *>("pageGlass");
        QVERIFY(nav && pane && pane->property("accelerated").toBool());
        const auto colors = [pane] { return pane->property("colors").value<QObject *>(); };
        auto theme = colors();
        QVERIFY(theme);
        const auto seed = [pane] { return pane->property("seed").toInt(); };
        ui.system.setPreference("glassMode", "animated");
        QVERIFY(!pane->property("moving").toBool());
        ui.system.setPreference("motion", "full");
        QTRY_VERIFY(pane->property("moving").toBool());
        QTRY_VERIFY(seed() > 0);
        const int rolling = seed();
        QTRY_VERIFY(seed() != rolling);
        QVERIFY(QMetaObject::invokeMethod(pane, "keep"));
        QVERIFY(!pane->property("moving").toBool());
        QCOMPARE(seed(), ui.system.appearance()["glassSeed"].toInt());
        ui.system.setPreference("motion", "off");
        ui.system.setPreference("glassSeed", 0);
        QCOMPARE(seed(), 0);
        const auto open = [nav](const QString &art) {
            const QVariantMap album{
                {"key", art}, {"kind", "album"}, {"title", "Test"}, {"art", art}};
            return QMetaObject::invokeMethod(nav, "visit", Q_ARG(QVariant, "detail"),
                                             Q_ARG(QVariant, album), Q_ARG(QVariant, ""));
        };
        const QString sunset = "qrc:/assets/art/0.jpg", daylight = "qrc:/assets/art/2.jpg";
        // The page without the text, the cover and the reflective rim.
        const auto shades = [&](const QString &art) {
            QList<QColor> result;
            if (!open(art) || !QTest::qWaitFor([&] {
                    const auto front = pane->property("front").value<QQuickItem *>();
                    return front->property("art").toString() == art && front->opacity() == 1;
                }))
                return result;
            const auto grab = pane->grabToImage(QSize(64, 40));
            if (!grab || !QTest::qWaitFor([&] { return !grab->image().isNull(); }))
                return result;
            const auto image = grab->image();
            for (int y = 4; y < image.height() - 4; ++y)
                for (int x = 4; x < image.width() - 4; ++x)
                    result << image.pixelColor(x, y);
            return result;
        };
        // Any cover leaves a light window light and a dark one dark, and its inks readable. The
        // covers still tell apart: the sunset keeps its reds and a range of shades.
        for (const bool pale : {true, false}) {
            ui.system.setPreference("mode", pale ? "light" : "dark");
            for (const auto &art : {sunset, daylight}) {
                const auto colours = shades(art);
                QVERIFY(!colours.isEmpty());
                QVERIFY(colors() && colors() != theme);
                QCOMPARE(colors()->property("text").value<QColor>().lightnessF() < 0.5, pale);
                QList<int> reds;
                int warm = 0;
                for (const auto &colour : colours) {
                    for (const auto *role : {"text", "dim", "mark"})
                        QVERIFY2(contrast(colors()->property(role).value<QColor>(), colour) > 4.5,
                                 qPrintable(role + colour.name()));
                    reds << colour.red();
                    warm += colour.red() > colour.blue() + (pale ? 15 : 30);
                }
                if (art != sunset)
                    continue;
                QVERIFY(warm > reds.size() / 3);
                std::sort(reds.begin(), reds.end());
                QVERIFY(reds[reds.size() * 9 / 10] - reds[reds.size() / 10] > 15);
            }
        }
        ui.system.setPreference("mode", "light");

        // The rail masks and glass must form one opaque surface. A second
        // alpha ramp on the glass leaves translucent pixels along each arc.
        const auto stage = window->findChild<QQuickItem *>("stage")->grabToImage();
        QVERIFY(stage);
        QTRY_VERIFY(!stage->image().isNull());
        const auto frame = stage->image();
        const int radius = qRound(pane->property("radius").toReal() * frame.devicePixelRatio());
        for (int y = 0; y < radius; ++y)
            for (int x = 0; x < radius; ++x)
                for (int row : {y, frame.height() - 1 - y})
                    for (int column : {x, frame.width() - 1 - x})
                        QCOMPARE(frame.pixelColor(column, row).alpha(), 255);

        ui.system.setPreference("showBackdrop", false);
        QTRY_VERIFY(!pane->property("hasPalette").toBool());
        QCOMPARE(colors(), theme);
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
        const auto item = [&](const char *name) { return control(window->contentItem(), name); };
        const auto click = [&](const char *name) {
            auto *button = item(name);
            return button && QMetaObject::invokeMethod(button, "clicked");
        };
        // Popups are above the page, and their choices are not on it.
        const auto pick = [&](const char *name) {
            auto *list = window->findChild<QObject *>("discordWordings");
            auto *choice = list ? list->findChild<QQuickItem *>(name) : nullptr;
            return click("discordWording") && choice &&
                   QMetaObject::invokeMethod(choice, "triggered") &&
                   QMetaObject::invokeMethod(list, "close");
        };
        QVERIFY(click("settings-services"));
        QTRY_VERIFY(item("discord-enabled"));
        QVERIFY(!item("discord-enabled")->property("on").toBool());
        // Nothing to choose while nothing is shared.
        QVERIFY(!item("discord-album")->isVisible());
        QVERIFY(click("discord-enabled"));
        QVERIFY(ui.discord.settings()["enabled"].toBool());
        QVERIFY(item("discord-enabled")->property("on").toBool());
        QVERIFY(item("discord-album")->isVisible());
        QVERIFY(click("discord-album"));
        QVERIFY(!ui.discord.settings()["album"].toBool());
        QVERIFY(click("discord-artwork-icon") && click("discord-paused-show"));
        QCOMPARE(ui.discord.settings()["artwork"].toString(), "icon");
        QCOMPARE(ui.discord.settings()["paused"].toString(), "show");
        QVERIFY(pick("discord-preset-1"));
        QCOMPARE(ui.discord.settings()["details"].toString(), "{artist} - {title}");
        // The two lines only show for words of one's own. They start with the wording in use.
        auto *input = item("discord-input-details");
        QVERIFY(input && !input->isVisible());
        QVERIFY(pick("discord-preset--1"));
        QVERIFY(input->isVisible());
        QCOMPARE(input->property("text").toString(), "{artist} - {title}");
        input->setProperty("text", "{nothing}");
        QVERIFY(click("discord-apply-details"));
        QCOMPARE(ui.discord.settings()["details"].toString(), "{artist} - {title}");
        QCOMPARE(input->property("text").toString(), "{nothing}");
        input->setProperty("text", "Now: {title}");
        QVERIFY(click("discord-apply-details"));
        QCOMPARE(item("discordPreviewDetails")->property("text").toString(), "Now: Song title");
        QVERIFY(click("discordReset"));
        QCOMPARE(input->property("text").toString(), "{title}");
        QVERIFY(!input->isVisible());
        QVERIFY(item("discord-album")->property("active").toBool());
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
        QTRY_COMPARE(trackTitle(), "Home-only track");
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
            // Coming back from another page builds a new list.
            view = content->property("item").value<QQuickItem *>();
            if (!view)
                return nullptr;
            // ListView keeps recycled delegates culled but "visible", with no index.
            for (auto *item : findVisible(view, "mediaRow"))
                if (item->property("index").toInt() >= 0)
                    return item;
            return nullptr;
        };
        QQuickItem *row = nullptr;
        QTRY_VERIFY((row = firstRow()));
        // Two artists, and the album where the list has room for its column.
        const int credits = size.width() > 1200 ? 3 : 2;
        QTRY_COMPARE(findVisible(row, "mediaCredit").size(), credits);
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
        QTRY_COMPARE(findVisible(row, "mediaCredit").size(), credits);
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
        QCOMPARE(links.size(), credits);
        if (credits == 3) {
            click(links[2]);
            QCOMPARE(nav->property("detail").toMap()["key"].toString(), "opaque-album");
            QVERIFY(source.played.isEmpty());
            QVERIFY(QMetaObject::invokeMethod(nav, "back", Q_ARG(QVariant, false)));
            emit source.results(source.tickets[Section::Search], {track}, false);
            QTest::qWait(35);
            QTRY_VERIFY((row = firstRow()));
            links = findVisible(row, "mediaCredit");
            QCOMPARE(links.size(), credits);
        }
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
        QTRY_VERIFY((row = firstRow()));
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
        // The demo starts with a few favorites.
        nav->property("demoPlayer").value<QObject *>()->setProperty("favorites", QVariantMap{});
        QVERIFY(QMetaObject::invokeMethod(nav, "showQueue"));
        QTRY_VERIFY(queue->isVisible());
        QTRY_COMPARE(panel->property("reveal").toReal(), 1);
        const auto count = queue->property("count").toInt();
        QVERIFY(count > 2);
        const auto topRow = [&] {
            QQuickItem *row = nullptr;
            QMetaObject::invokeMethod(queue, "itemAtIndex", Q_RETURN_ARG(QQuickItem *, row),
                                      Q_ARG(int, 0));
            return row;
        };
        QQuickItem *row = nullptr;
        QTRY_VERIFY((row = topRow()));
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

        QTRY_VERIFY((row = topRow()));
        QTest::mouseClick(window, Qt::RightButton, Qt::NoModifier, point(row));
        QTRY_VERIFY(menu->property("opened").toBool());
        QVERIFY(menu->property("activeFocus").toBool());
        // The song has its name above the choices.
        QTRY_VERIFY_WITH_TIMEOUT(menu->property("currentIndex").toInt() > 0, 1000);
        const int first = menu->property("currentIndex").toInt();
        QQuickItem *choice = nullptr;
        QMetaObject::invokeMethod(menu, "itemAt", Q_RETURN_ARG(QQuickItem *, choice),
                                  Q_ARG(int, first));
        QVERIFY(choice);
        QCOMPARE(choice->property("text").toString(), "Play now");
        QTest::keyClick(window, Qt::Key_Down);
        QCOMPARE(menu->property("currentIndex").toInt(), first + 1);
        QTest::keyClick(window, Qt::Key_Up);
        QCOMPARE(menu->property("currentIndex").toInt(), first);
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!menu->property("visible").toBool());
        QVERIFY(nav->property("panel").toBool());

        auto overflow = row->findChild<QQuickItem *>("mediaOverflow");
        QVERIFY(overflow);
        QCOMPARE(overflow->property("glyph").toString(), "ellipsis");
        QVERIFY(!overflow->property("hint").toString().isEmpty());
        QTest::mouseMove(window, point(overflow));
        QTRY_VERIFY(overflow->isVisible());
        QTRY_COMPARE_WITH_TIMEOUT(window->cursor().shape(), Qt::PointingHandCursor, 500);
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, point(overflow));
        QTRY_VERIFY(menu->property("opened").toBool());
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, point(overflow));
        QTRY_VERIFY_WITH_TIMEOUT(!menu->property("visible").toBool(), 1000);
        QCOMPARE(nav->property("now").toMap()["key"], current);

        // A click on a playback target outside the modal menu is dismissal only.
        QTest::mouseMove(window, point(row));
        QTest::mouseClick(window, Qt::RightButton, Qt::NoModifier, point(row));
        QTRY_VERIFY(menu->property("opened").toBool());
        // The menu never opens under the pointer, where releasing the button would pick an entry.
        const auto menuEnd = menu->property("x").toReal() + menu->property("width").toReal();
        QVERIFY(menuEnd <= point(row).x() + 1);
        QCOMPARE(nav->property("now").toMap()["key"], current);
        const auto rowOutsideMenu = row->mapToScene({row->width() - 4, 4}).toPoint();
        QVERIFY(rowOutsideMenu.x() > menuEnd);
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
        // The menu button has a column of its own, which does not depend on the pointer.
        QTRY_VERIFY(!row->findChild<QQuickItem *>("removeUpcoming")->isVisible());
        QVERIFY(overflow->isVisible());
        QTest::mouseMove(window, point(overflow));
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, point(overflow));
        QTRY_VERIFY(menu->property("opened").toBool());
        auto favorite = menu->findChild<QQuickItem *>("favoriteChoice");
        auto remove = menu->findChild<QQuickItem *>("removeChoice");
        QVERIFY(favorite && remove);
        QVERIFY(favorite->isEnabled() && remove->isEnabled());
        QVERIFY(menu->property("activeFocus").toBool());
        for (int step = 0; step < 4; ++step)
            QTest::keyClick(window, Qt::Key_Down);
        QTRY_VERIFY(favorite->hasActiveFocus());
        QSignalSpy activation(favorite, SIGNAL(triggered()));
        const auto target = menu->property("item").value<QJSValue>().property("id").toString();
        QVERIFY(!target.isEmpty());
        QTest::keyClick(window, Qt::Key_Return);
        QCOMPARE(activation.size(), 1);
        QTRY_VERIFY(!menu->property("visible").toBool());
        QCOMPARE(favorite->property("text").toString(), "Remove from favorites");
        QCOMPARE(overflow->property("glyph").toString(), "ellipsis");
        QVERIFY(!overflow->property("hint").toString().isEmpty());
        // The panel has no column for hearts.
        QVERIFY(!row->findChild<QQuickItem *>("favoriteShortcut"));

        QTest::mouseMove(window, point(row));
        QTest::mouseClick(window, Qt::RightButton, Qt::NoModifier, point(row));
        QTRY_VERIFY(menu->property("opened").toBool());
        QCOMPARE(menu->property("item").value<QJSValue>().property("id").toString(), target);
        QCOMPARE(favorite->property("text").toString(), "Remove from favorites");
        QTest::mouseMove(window, outsideMenu);
        // A popup clamped at the window edge may initially highlight the row under the pointer.
        for (int step = 0; step < menu->property("count").toInt() &&
                           menu->property("currentIndex").toInt() > first;
             ++step)
            QTest::keyClick(window, Qt::Key_Up);
        QCOMPARE(menu->property("currentIndex").toInt(), first);
        for (int step = 0; step < menu->property("count").toInt() && !remove->hasActiveFocus();
             ++step)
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
        auto outputsButton = window->findChild<QQuickItem *>("dockOutputs");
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
                              settled(item).center().toPoint());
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
        // A page that opens returns to its top once more.
        settled(cover);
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
        const auto detailsFit = [details, panel] {
            return details->mapToScene({details->width(), 0}).x() <= panel->x();
        };
        QTRY_VERIFY(detailsFit());
        QTRY_VERIFY(coverFits());
        QVERIFY(queueButton->mapToScene({queueButton->width(), 0}).x() < panel->x());
        // The outputs open in a list of their own. The panel keeps the queue where it was.
        auto outputs = window->findChild<QObject *>("outputsMenu");
        QVERIFY(outputs);
        click(outputsButton);
        QTRY_VERIFY(outputs->property("opened").toBool());
        QCOMPARE(panel->width(), 310);
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!outputs->property("visible").toBool());
        QVERIFY(nav->property("panel").toBool());
        QCOMPARE(queue->property("contentY").toReal(), 220);
        window->resize(1121, 720);
        QTRY_COMPARE(stageRight(), panel->x() - gap);
        QTRY_COMPARE(panel->height(), 720);

        window->resize(900, 580);
        QTRY_COMPARE(panel->width(), 279);
        QTRY_COMPARE(stageRight(), 900 - gap);
        QTRY_VERIFY(coverFits() && detailsFit());
        click(sidebarButton);
        QTRY_COMPARE(sidebar->width(), 0);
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
    void sidebarResize() {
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
        const auto drag = [&](int distance) {
            const QPoint start =
                handle->mapToScene({handle->width() / 2, handle->height() / 2}).toPoint();
            QTest::mousePress(window, Qt::LeftButton, Qt::NoModifier, start);
            for (int step = 1; step <= 4; ++step)
                QTest::mouseMove(window, start + QPoint(distance * step / 4, 0));
            QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier,
                                start + QPoint(distance, 0));
        };
        const auto checkLayout = [&] {
            const auto sideBounds = side->mapRectToScene(side->boundingRect());
            const auto stageBounds = stage->mapRectToScene(stage->boundingRect());
            return stageBounds.left() >= sideBounds.right();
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
        QTest::keyClick(window, Qt::Key_Return);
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
        // The controls and the words stay awake while one of them has the outline.
        QVERIFY(overflow->property("visualFocus").toBool());
        QVERIFY(scene->property("keyboard").toBool());
        scene->forceActiveFocus(Qt::MouseFocusReason);
        QVERIFY(!scene->property("keyboard").toBool());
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
        QVERIFY(enter->property("visualFocus").toBool());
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
            QTRY_COMPARE(window->visibility(), state);
            // The same link leads back to its page, which is already open behind the scene.
            QTest::keyClick(window, Qt::Key_F11);
            QTRY_COMPARE(window->visibility(), QWindow::FullScreen);
            card = window->findChild<QQuickItem *>("immersiveCard");
            QVERIFY(card);
            QTRY_VERIFY(card->findChild<QQuickItem *>("mediaCredit"));
            click(card->findChild<QQuickItem *>("mediaCredit"));
        } else {
            click(window->findChild<QQuickItem *>("exitImmersive"));
        }
        QTRY_COMPARE(window->visibility(), state);
        // The pointer took over from the keyboard, so nothing keeps the outline.
        QTRY_COMPARE(window->activeFocusItem(), window->findChild<QQuickItem *>("stage"));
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
        QVERIFY(window && focused(window));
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
        QVERIFY(QMetaObject::invokeMethod(nav, "showQueue"));
        QTRY_COMPARE(panel->width(), 310);
        auto current = panel->findChild<QQuickItem *>("panelSong");
        QVERIFY(current);
        QTRY_VERIFY(current->isVisible() && current->width() > 0);
        // The credits are links, so press the artwork.
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                          current->mapToScene({20, 20}).toPoint());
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
        auto list = scene->findChild<QQuickItem *>("immersiveQueueList");
        QVERIFY(queue && list);
        // The offscreen display is small. Leave room for every part of a short queue.
        window->showNormal();
        QVERIFY(resized(window, {1280, 800}));
        QTRY_VERIFY(!scene->property("stacked").toBool() && list->height() > 500);
        // The scene opens on what plays. What played before is a scroll or a click away.
        QTRY_COMPARE(list->property("count").toInt(), 3);
        const auto slot = [list](int at) {
            QQuickItem *item = nullptr;
            QMetaObject::invokeMethod(list, "itemAtIndex", Q_RETURN_ARG(QQuickItem *, item),
                                      Q_ARG(int, at));
            return item;
        };
        // Distance from the top of the list to an entry.
        const auto top = [&](int at) {
            const auto row = slot(at) ? slot(at)->findChild<QQuickItem *>("mediaRow") : nullptr;
            return row ? slot(at)->y() + row->y() - list->property("contentY").toReal() : qQNaN();
        };
        QTRY_COMPARE(top(1), 0.);
        // A scroll leads to the earlier entries. Then each part of the queue has a name, and the
        // one of the earlier entries folds them away.
        auto before = scene->findChild<QQuickItem *>("queueEarlier");
        QVERIFY(before);
        const auto outside = QPoint(40, 40);
        const auto inside = list->mapToScene(list->boundingRect().center()).toPoint();
        const auto name = [&](int at) {
            const auto line = slot(at) ? slot(at)->findChild<QQuickItem *>("queueTitle") : nullptr;
            return line && line->isVisible() ? line->property("text").toString() : QString();
        };
        QVERIFY(!before->isVisible());
        QCOMPARE(name(1), "");
        QCOMPARE(name(2), "Up next");
        QTest::wheelEvent(window, inside, {0, 120});
        QTRY_COMPARE(top(0), queue->property("earlierHeight").toReal());
        QVERIFY(!queue->property("following").toBool());
        QTRY_VERIFY(before->isVisible());
        QCOMPARE(name(1), "Continue playing");
        QCOMPARE(name(2), "Up next");
        QQuickItem *rows[3] = {};
        for (int at = 0; at < 3; ++at) {
            QTRY_VERIFY(slot(at));
            rows[at] = slot(at)->findChild<QQuickItem *>("mediaRow");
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
        click(before);
        QTRY_COMPARE(top(1), 0.);
        QVERIFY(queue->property("following").toBool());
        QTRY_VERIFY(!before->isVisible());
        // Neither a fine wheel nor fingers on a touchpad have to insist.
        const auto closed = [&] { return top(1) == 0 && queue->property("following").toBool(); };
        const auto opened = [&] {
            return top(0) == queue->property("earlierHeight").toReal() && before->isVisible();
        };
        QTest::wheelEvent(window, inside, {0, 15});
        QTRY_VERIFY(opened());
        QTest::wheelEvent(window, inside, {0, -15});
        QTRY_VERIFY(closed());
        // Wayland adds pixels to the notches of a mouse.
        QTest::wheelEvent(window, inside, {0, 120}, {0, 15});
        QTRY_VERIFY(opened());
        QTest::wheelEvent(window, inside, {0, -120}, {0, -15});
        QTRY_VERIFY(closed());
        const auto swipe = [&](int pixels) {
            const auto touch = [&](int part, Qt::ScrollPhase phase) {
                QWheelEvent event(inside, window->mapToGlobal(inside), {0, part}, {0, part * 12},
                                  Qt::NoButton, Qt::NoModifier, phase, false,
                                  Qt::MouseEventSynthesizedBySystem);
                QCoreApplication::sendEvent(window, &event);
                QTest::qWait(1);
            };
            const int part = pixels < 0 ? -4 : 4;
            touch(0, Qt::ScrollBegin);
            for (int at = 0; at != pixels; at += part)
                touch(part, Qt::ScrollUpdate);
            // Qt may repeat the end.
            touch(0, Qt::ScrollEnd);
            touch(0, Qt::ScrollEnd);
        };
        swipe(40);
        QTRY_VERIFY(opened());
        swipe(-40);
        QTRY_VERIFY(closed());
        swipe(8);
        QTest::qWait(50);
        QTRY_VERIFY(closed());
        // The list advances with the track, before the source lists the queue again.
        QTest::mouseMove(window, outside);
        playing.index = 2;
        emit source.timeline(playing);
        QTRY_VERIFY(rows[2]->property("current").toBool());
        QVERIFY(!rows[1]->property("current").toBool());
        // Even the last entry gets the top.
        QTRY_COMPARE(top(2), 0.);

        // A long list keeps the current entry in place, but holds still while the pointer moves
        // over it. It catches up once the pointer leaves.
        QList<QueueItem> listed;
        for (int at = 40; at < 100; ++at) {
            const auto key = QString::number(at);
            listed << QueueItem{{key, key, "Artist", "", "track", 90}, at, key};
        }
        const auto play = [&](int at) {
            playing.index = at;
            playing.current = {QString::number(at), QString::number(at), "Artist", "", "track", 90};
            emit source.timeline(playing);
        };
        source.listings.clear();
        play(60);
        emit source.queued(listed);
        emit source.unlisted(300, 27000);
        QTRY_COMPARE(top(20), 0.);
        QTest::mouseMove(window, inside);
        QTRY_VERIFY(queue->property("browsing").toBool());
        const auto still = list->property("contentY").toReal();
        play(62);
        QTest::qWait(50);
        QCOMPARE(list->property("contentY").toReal(), still);
        QTest::mouseMove(window, outside);
        QTRY_COMPARE(top(22), 0.);
        // The keyboard cursor holds it too.
        const auto focused = slot(25)->findChild<QQuickItem *>("mediaRow");
        QVERIFY(focused);
        focused->forceActiveFocus(Qt::TabFocusReason);
        QTRY_VERIFY(queue->property("held").toBool());
        const auto kept = list->property("contentY").toReal();
        play(63);
        QTest::qWait(50);
        QCOMPARE(list->property("contentY").toReal(), kept);
        scene->forceActiveFocus();
        QTRY_COMPARE(top(23), 0.);
        play(62);
        QTRY_COMPARE(top(22), 0.);
        // A list at rest reads nothing more.
        QVERIFY(source.listings.isEmpty());

        // Every notch moves by the same distance.
        QTest::mouseMove(window, inside);
        const auto scroll = [list] { return list->property("contentY").toReal(); };
        const auto step = 2 * queue->property("rowHeight").toReal(), start = scroll();
        QTest::wheelEvent(window, inside, {0, -120});
        QTRY_COMPARE(scroll(), start + step);
        QTest::wheelEvent(window, inside, {0, -240});
        QTRY_COMPARE(scroll(), start + 3 * step);
        QVERIFY(!queue->property("following").toBool());
        // The list stays where the user left it, whatever the pointer and the playback do.
        auto idle = scene->findChild<QObject *>("immersiveIdle");
        QVERIFY(idle);
        QTest::mouseMove(window, outside);
        idle->setProperty("interval", 60);
        QTRY_VERIFY(!scene->property("controls").toBool());
        idle->setProperty("interval", 3500);
        play(63);
        QTest::qWait(50);
        QCOMPARE(scroll(), start + 3 * step);
        // It reads further before its end, then keeps its place while it grows.
        QVERIFY(source.listings.isEmpty());
        for (int turn = 0; turn < 40 && source.listings.isEmpty(); ++turn)
            QTest::wheelEvent(window, inside, {0, -120});
        QTRY_COMPARE(source.listings, (QList<std::pair<int, int>>{{23, 236}}));
        const auto place = scroll();
        for (int at = 100; at < 300; ++at) {
            const auto key = QString::number(at);
            listed << QueueItem{{key, key, "Artist", "", "track", 90}, at, key};
        }
        emit source.queued(listed);
        emit source.unlisted(100, 9000);
        QTRY_COMPARE(list->property("count").toInt(), 260);
        QCOMPARE(scroll(), place);
        QCOMPARE(source.listings.size(), 1);
        // Earlier entries come from above the visible ones, which do not move either.
        for (int turn = 0; turn < 60 && source.listings.size() < 2; ++turn)
            QTest::wheelEvent(window, inside, {0, 120});
        QTRY_COMPARE(source.listings.last(), (std::pair<int, int>{223, 236}));
        int visible = 0;
        while (visible < 60 && !(top(visible) >= 0))
            ++visible;
        const auto above = top(visible);
        for (int at = 39; at >= 0; --at) {
            const auto key = QString::number(at);
            listed.prepend(QueueItem{{key, key, "Artist", "", "track", 90}, at, key});
        }
        emit source.queued(listed);
        QTRY_COMPARE(list->property("count").toInt(), 300);
        QTRY_COMPARE(top(visible + 40), above);
        QTRY_VERIFY(before->isVisible());
        QCOMPARE(before->findChild<QQuickItem *>("queueEarlierCount")->property("text").toString(),
                 "63 tracks");
        // The line of the earlier entries scrolls like the rows below it.
        const auto line = before->mapToScene(before->boundingRect().center()).toPoint();
        const auto from = scroll();
        QTest::wheelEvent(window, line, {0, 120});
        QTRY_COMPARE(scroll(), from - step);
        // The current entry takes its place again once the user scrolls back to it.
        for (int turn = 0; turn < 60 && !queue->property("following").toBool(); ++turn) {
            QTest::wheelEvent(window, inside, {0, -120});
            QTest::qWait(1);
        }
        QVERIFY(queue->property("following").toBool());
        QTRY_COMPARE(top(63), 0.);
        QTRY_VERIFY(!before->isVisible());
        // One notch shows the two previous entries, the next ones go on evenly.
        QTest::wheelEvent(window, inside, {0, 120});
        QTRY_COMPARE(top(61), queue->property("earlierHeight").toReal());
        QVERIFY(!queue->property("following").toBool());
        QTest::wheelEvent(window, inside, {0, -120});
        QTRY_VERIFY(queue->property("following").toBool());
        QTRY_COMPARE(top(63), 0.);
        // The list goes with an entry that the user chose in it.
        const auto rest = scroll();
        QTest::wheelEvent(window, inside, {0, -600});
        QTRY_COMPARE(scroll(), rest + 5 * step);
        int chosen = 64;
        QTRY_VERIFY(slot(74));
        while (!(top(chosen) >= 0))
            ++chosen;
        press(slot(chosen)->findChild<QQuickItem *>("mediaRow"));
        QCOMPARE(source.values.last(), chosen);
        QVERIFY(!queue->property("following").toBool());
        play(chosen);
        QTRY_COMPARE(top(chosen), 0.);
        QVERIFY(queue->property("following").toBool());

        // Qt complains about the rows that it still creates when the scene goes.
        QTRY_COMPARE(engine.incubationController()->incubatingObjectCount(), 0);
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!window->property("immersive").toBool());
        QTRY_COMPARE(ink.read().value<QColor>(), normal);
        QCOMPARE(source.listings.last(), (std::pair<int, int>{0, 0}));
        source.listings.clear();
        // The panel beside the library goes on past the listed entries too.
        auto side = panel->findChild<QQuickItem *>("queueList");
        QVERIFY(side);
        QMetaObject::invokeMethod(side, "positionViewAtEnd");
        QTRY_COMPARE(source.listings,
                     (QList<std::pair<int, int>>{{playing.index, 299 - playing.index + 200}}));
        // It gives them back when it closes.
        QVERIFY(QMetaObject::invokeMethod(nav, "showQueue"));
        QTRY_COMPARE(source.listings.last(), (std::pair<int, int>{0, 0}));
    }
    void queueEditing_data() {
        QTest::addColumn<bool>("removal");
        QTest::addColumn<bool>("clearing");
        QTest::newRow("neither") << false << false;
        QTest::newRow("one by one") << true << false;
        QTest::newRow("all at once") << false << true;
        QTest::newRow("both") << true << true;
    }
    void queueEditing() {
        // Each source says what it can do. Nothing is offered that would have no effect.
        QFETCH(bool, removal);
        QFETCH(bool, clearing);
        FakeProvider source;
        source.hasPanels = source.selectable = true;
        source.hasRemoval = removal;
        source.hasClearing = clearing;
        Playback playback(source);
        source.session.restore();
        emit source.outputs({{"speaker", "Speaker", 50, true, false}});
        emit source.session.outputRequested("speaker");
        Timeline playing;
        playing.state = Transport::Playing;
        playing.current = {"0", "0", "Artist", "", "track", 120};
        playing.index = 0;
        emit source.timeline(playing);
        const auto entry = [](int at, bool removable) {
            const auto key = QString::number(at);
            return QueueItem{
                {key, key, "Artist", "", "track", 120}, at, key, "speaker", "q", removable};
        };
        emit source.queued({entry(0, false), entry(1, true)});
        QCOMPARE(playback.canRemoveUpcoming("speaker", "q", "1"), removal);
        QCOMPARE(playback.canClearUpcoming(), clearing);
        playback.clearUpcoming();
        QCOMPARE(source.clearings, clearing ? 1 : 0);
        // Some queues keep their entries, whatever the source can do.
        emit source.queued({entry(0, false), entry(1, false)});
        QVERIFY(!playback.canClearUpcoming());
        QVERIFY(!playback.canRemoveUpcoming("speaker", "q", "1"));
    }
    void immersiveQueueActions() {
        const auto previous = QCoreApplication::applicationName();
        QCoreApplication::setApplicationName("immersive_queue_actions_test");
        QSettings prefs;
        prefs.clear();
        const auto restore = qScopeGuard([&] {
            prefs.clear();
            QCoreApplication::setApplicationName(previous);
        });
        FakeProvider source;
        source.hasPanels = source.selectable = source.hasClearing = true;
        Interface ui(source);
        ui.system.setPreference("motion", "off");
        QQmlApplicationEngine engine;
        ui.load(engine, false);
        QVERIFY(!engine.rootObjects().isEmpty());
        auto window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window && focused(window));
        ui.session.restore();
        Output speaker{"speaker", "Speaker", 50, true, false};
        emit source.outputs({speaker});
        emit source.session.outputRequested("speaker");
        Timeline playing;
        playing.state = Transport::Playing;
        playing.current = {"A", "A", "Artist", "", "track", 120};
        playing.index = 0;
        emit source.timeline(playing);
        const auto entry = [](int at, int seconds, bool removable) {
            const auto key = QString::number(at);
            return QueueItem{
                {key, key, "Artist", "", "track", seconds}, at, key, "speaker", "q", removable};
        };
        emit source.queued({entry(0, 120, false), entry(1, 3000, true), entry(2, 900, true)});
        QTest::keyClick(window, Qt::Key_F11);
        QTRY_VERIFY(window->findChild<QQuickItem *>("immersivePlayer"));
        auto scene = window->findChild<QQuickItem *>("immersivePlayer");
        // Items of a delegate have no QObject path from the scene.
        const std::function<QQuickItem *(QQuickItem *, const char *)> find =
            [&](QQuickItem *parent, const char *name) -> QQuickItem * {
            for (auto child : parent->childItems()) {
                if (child->objectName() == name && child->isVisible())
                    return child;
                if (auto inner = find(child, name))
                    return inner;
            }
            return nullptr;
        };
        const auto click = [&](const char *name) {
            auto item = find(scene, name);
            QVERIFY2(item, name);
            QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                              item->mapToScene(item->boundingRect().center()).toPoint());
        };
        const auto text = [&](const char *name) {
            const auto item = find(scene, name);
            return item ? item->property("text").toString() : QString();
        };
        // The queue is measured while its time is displayed: the rest of this track and the others.
        QVERIFY(source.measuring);
        const auto ends = [&](int seconds) {
            // The test may cross a minute, or a second where the language displays them.
            QStringList times;
            for (int late = -6; late <= 6; ++late)
                times << "→ " + QLocale().toString(
                                    QDateTime::currentDateTime().addSecs(seconds + late).time(),
                                    QLocale::ShortFormat);
            return times.contains(text("timeEnd"));
        };
        QTRY_COMPARE(text("timeLeft"), "1h 7m");
        QVERIFY2(ends(4020), qPrintable(text("timeEnd")));
        emit source.unlisted(200, -1);
        QTRY_VERIFY(!find(scene, "timeLeft"));
        emit source.unlisted(200, 36000);
        QTRY_COMPARE(text("timeLeft"), "11h 7m");
        // Without every time, there is a minimum and no end.
        emit source.unlisted(200, 36000, true);
        QTRY_COMPARE(text("timeLeft"), "11h 7m+");
        QVERIFY(!find(scene, "timeEnd"));
        emit source.unlisted(0, 0);
        // A repeated queue has no end either.
        playing.repeat = Repeat::All;
        emit source.timeline(playing);
        QTRY_COMPARE(text("timeLeft"), "1h 7m");
        QVERIFY(!find(scene, "timeEnd"));
        playing.repeat = Repeat::Off;
        emit source.timeline(playing);
        QTRY_VERIFY(find(scene, "timeEnd"));
        click("immersiveQueueButton");
        QTRY_COMPARE(text("queuePlace"), "2 tracks");
        QVERIFY(source.numbering);
        QVERIFY(!find(scene, "queueOrigin"));
        // A playlist numbers its tracks, even when the queue holds only its end.
        playing.origin = {"list", "Favourites", "", "", "playlist"};
        playing.originPlace = 119;
        playing.originSize = 121;
        emit source.timeline(playing);
        QTRY_COMPARE(text("queueOrigin"), "Favourites");
        QCOMPARE(text("queuePlace"), "119 of 121");
        QVERIFY(!find(scene, "queueNumber"));
        // The smooth wheel covers the list, but leaves the pointer to its links and buttons.
        for (const char *name : {"queueOrigin", "clearQueue"}) {
            const auto item = find(scene, name);
            QVERIFY2(item, name);
            QTest::mouseMove(window, item->mapToScene(item->boundingRect().center()).toPoint());
            QTRY_COMPARE(window->cursor().shape(), Qt::PointingHandCursor);
            QTest::mouseMove(window, QPoint(5, 5));
            QTRY_COMPARE(window->cursor().shape(), Qt::ArrowCursor);
        }
        auto next = entry(1, 3000, true), last = entry(2, 900, true);
        next.number = 120;
        last.number = 121;
        emit source.queued({entry(0, 120, false), next, last});
        QTRY_COMPARE(text("queueNumber"), "120");
        playing.origin = {};
        playing.originPlace = playing.originSize = 0;
        emit source.timeline(playing);
        QTRY_VERIFY(!find(scene, "queueOrigin") && !find(scene, "queueNumber"));

        // One press is not enough to lose a queue.
        const auto clear = find(scene, "clearQueue"), place = find(scene, "queuePlace");
        QVERIFY(clear && place);
        QCOMPARE(clear->property("hint").toString(), "Clear queue");
        // It ends the line that names the upcoming entries.
        const auto box = clear->mapRectToScene(clear->boundingRect());
        const auto line = place->mapRectToScene(place->boundingRect());
        QVERIFY(box.left() >= line.right() && qAbs(box.center().y() - line.center().y()) < 2);
        // A double click does not confirm what it just asked.
        QTest::mouseDClick(window, Qt::LeftButton, Qt::NoModifier, box.center().toPoint());
        QTRY_COMPARE(text("clearQueue"), "Clear the queue?");
        QCOMPARE(source.clearings, 0);
        // The question takes the place of the details, and the pointer stays on the button.
        QVERIFY(!find(scene, "queuePlace"));
        QTRY_VERIFY(qAbs(clear->mapRectToScene(clear->boundingRect()).right() - box.right()) < 1);
        click("clearQueue");
        QCOMPARE(source.clearings, 1);
        emit source.queued({entry(0, 120, false), entry(1, 600, false)});
        QTRY_COMPARE(text("queuePlace"), "1 track");
        QTRY_COMPARE(text("timeLeft"), "12m");
        QTRY_VERIFY(!find(scene, "clearQueue"));

        QCOMPARE(text("queueTitle"), "Up next");
        click("stopAfterCurrent");
        QCOMPARE(source.stops, QList<bool>{true});
        speaker.stopsAfterCurrent = true;
        emit source.outputs({speaker});
        QTRY_COMPARE(text("queueTitle"), "Stops after this track");
        QCOMPARE(text("timeLeft"), "2m");
        QVERIFY2(ends(120), qPrintable(text("timeEnd")));
        click("stopAfterCurrent");
        QCOMPARE(source.stops, (QList<bool>{true, false}));
        // Nothing to stop after without a playback.
        playing.state = Transport::Stopped;
        emit source.timeline(playing);
        QTRY_VERIFY(!find(scene, "stopAfterCurrent")->isEnabled());
        // An output that cannot stop by itself does not offer it.
        speaker.stopsAfterCurrent.reset();
        emit source.outputs({speaker});
        QTRY_VERIFY(!find(scene, "stopAfterCurrent"));

        QVERIFY(find(scene, "timeLeft"));
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!source.measuring && !source.numbering);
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
        auto shown = window->findChild<QQuickItem *>("panelContent");
        auto dock = window->findChild<QQuickItem *>("playerDock");
        auto stage = window->findChild<QQuickItem *>("stage");
        auto button = window->findChild<QQuickItem *>("toggleLyrics");
        auto list = window->findChild<QQuickItem *>("lyricsList");
        auto state = window->findChild<QQuickItem *>("lyricsState");
        auto retry = window->findChild<QQuickItem *>("lyricsRetry");
        auto follow = window->findChild<QQuickItem *>("lyricsFollow");
        auto later = window->findChild<QQuickItem *>("lyricsLater");
        auto reset = window->findChild<QQuickItem *>("lyricsResetTiming");
        auto close = window->findChild<QQuickItem *>("closeRightPanel");
        QVERIFY(nav && panel && shown && dock && stage && button && list && state);
        QVERIFY(retry && follow && later && reset && close);
        const auto bounds = [](QQuickItem *item) {
            return item->mapRectToScene(item->boundingRect());
        };
        const auto click = [&](QQuickItem *item) {
            QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                              settled(item).center().toPoint());
        };
        Timeline paused;
        paused.state = Transport::Paused;
        paused.position = 0.5;
        paused.current = {"song", "Titre", "Artiste", "", "track", 120};
        emit source.timeline(paused);
        const auto page = nav->property("page");
        QTRY_VERIFY(button->isVisible());
        QVERIFY2(source.lyricTickets.isEmpty(), "Lyrics load only while shown");

        click(button);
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
        QVERIFY(!bounds(shown).intersects(bounds(dock)));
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
        QTRY_VERIFY(typeSize(words(9)) > typeSize(words(10)));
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
        QVERIFY(follow->isVisible());
        QTest::keyClick(window, Qt::Key_Return);
        QCOMPARE(source.actions.size(), 2);
        QCOMPARE(source.values.last(), 21);

        // Only lyrics that were moved can be put back.
        QVERIFY(!reset->isVisible());
        click(later);
        QCOMPARE(ui.lyrics.offset(), 250);
        QTRY_VERIFY(reset->isVisible());
        click(reset);
        QCOMPARE(ui.lyrics.offset(), 0);

        click(close);
        QTRY_COMPARE(panel->width(), 0);
        QVERIFY(!ui.lyrics.enabled());
        QTest::keyClick(window, Qt::Key_L, Qt::ControlModifier);
        QTRY_COMPARE(panel->width(), 310);
        QVERIFY(nav->property("lyricsPanel").toBool());
        click(button);
        QTRY_COMPARE(panel->width(), 0);
        QCOMPARE(source.lyricTickets.size(), 2);
        QCOMPARE(nav->property("page"), page);
        QCOMPARE(ui.playback.time.state, Transport::Paused);
        QCOMPARE(source.actions, (QList<Action>{Action::Seek, Action::Seek}));
    }
};
QTEST_MAIN(ProviderTest)
#include "provider.moc"
