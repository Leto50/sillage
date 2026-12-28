#include "fake_provider.h"
#include "settled.h"
#include <QAccessible>
#include <QQmlIncubationController>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QSettings>
#include <QSignalSpy>
#include <memory>

// What the pages of Music Assistant read and ask, without a server or a keyring.
class Server final : public ProviderSession {
    Q_OBJECT
    Q_PROPERTY(QString address MEMBER address NOTIFY changed)
    Q_PROPERTY(QString audioUrl MEMBER audioUrl NOTIFY changed)
    Q_PROPERTY(QString pairingCode MEMBER pairingCode NOTIFY changed)
    Q_PROPERTY(bool pairing MEMBER pairing NOTIFY changed)
    Q_PROPERTY(bool trusted MEMBER trusted NOTIFY changed)
    Q_PROPERTY(bool stuck READ stuck NOTIFY changed)
  public:
    QString address, audioUrl = "ws://server:8927/sendspin", pairingCode;
    bool pairing = false, trusted = false, playing = false, saved = false, refuses = false;
    QStringList tokens, asked;
    void restore() override {}
    bool configured() const override { return !address.isEmpty(); }
    bool local() const override { return playing; }
    bool stuck() const { return connection == Connection::Attention; }
    void become(Connection state, const QString &text = {}) {
        connection = state;
        status = text;
        emit changed();
    }
    Q_INVOKABLE bool login(QString server, QString token, bool save) {
        if (!server.startsWith("http") || token.isEmpty())
            return false;
        address = server;
        tokens << token;
        saved = save;
        become(Connection::Connecting, "Connecting");
        return true;
    }
    Q_INVOKABLE void logout() {
        address.clear();
        become(Connection::Offline, "Offline");
    }
    Q_INVOKABLE void toggleLocal(QString url) {
        asked << url;
        playing = playing != !refuses;
        emit changed();
    }
    Q_INVOKABLE void forgetCertificate() {
        trusted = false;
        emit changed();
    }
};
struct Source : FakeProvider {
    Server server;
    Source() { hasPanels = selectable = true; }
    ProviderSession &sessionState() override { return server; }
    Identity identity() const override {
        return {"test",
                "Test",
                QUrl("qrc:/ui/MusicAssistantSettings.qml"),
                {},
                QUrl("qrc:/ui/MusicAssistantLogin.qml")};
    }
};
struct App {
    Source source;
    std::unique_ptr<Interface> ui;
    QQmlApplicationEngine engine;
    QQuickWindow *window = nullptr;
    QObject *nav = nullptr;

    // Without an address, the source starts as on a first launch.
    bool start(const QString &address, const QSize &size = {1440, 900}, bool demo = false) {
        source.server.address = address;
        ui = std::make_unique<Interface>(source);
        ui->load(engine, demo);
        if (engine.rootObjects().isEmpty())
            return false;
        window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        if (!window)
            return false;
        window->resize(size);
        nav = window->findChild<QObject *>("navigation");
        return nav && QTest::qWaitForWindowExposed(window);
    }
    bool demo(const QSize &size = {1440, 900}) {
        return start("", size, true) && visit("settings");
    }
    // Qt prepares the next rows of a list in the background, and reports those that never get used.
    bool settle() {
        return QTest::qWaitFor(
            [this] { return engine.incubationController()->incubatingObjectCount() == 0; });
    }
    bool visit(const char *page) {
        return settle() &&
               QMetaObject::invokeMethod(nav, "visit", Q_ARG(QVariant, page),
                                         Q_ARG(QVariant, QVariantMap{}), Q_ARG(QVariant, ""));
    }
    bool back() {
        return settle() && QMetaObject::invokeMethod(nav, "back", Q_ARG(QVariant, false));
    }
    QString page() const { return nav->property("page").toString(); }
    QVariant theme(const char *key) const { return ui->system.appearance()[key]; }
    // Everything visible in this part of the window, popups included.
    QList<QQuickItem *> shown(QQuickItem *from = nullptr) const {
        QList<QQuickItem *> items;
        for (auto *item : (from ? from : window->contentItem())->childItems())
            if (item->isVisible())
                items << item << shown(item);
        return items;
    }
    QQuickItem *item(const QString &name) const {
        for (auto *item : shown())
            if (item->objectName() == name && item->height() > 0)
                return item;
        return nullptr;
    }
    // The choice of a group that is on.
    QString current(const QString &prefix) const {
        QStringList names;
        for (auto *item : shown())
            if (item->objectName().startsWith(prefix) && item->property("active").toBool())
                names << item->objectName().mid(prefix.size());
        return names.join(' ');
    }
    static QRectF area(QQuickItem *item) { return item->mapRectToScene(item->boundingRect()); }
    // Clicks where the item is, once it stands clear of the toolbar and of the player.
    bool click(const QString &name) {
        auto *target = item(name);
        if (!target)
            return false;
        settled(target);
        if (auto *view = item("preferencesPage"); view && view->isAncestorOf(target)) {
            const auto place = view->mapRectFromScene(area(target));
            if (place.top() < 90 || place.bottom() > view->height() - 130)
                view->setProperty("contentY", view->property("contentY").toReal() +
                                                  place.center().y() - view->height() / 2);
        }
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, area(target).center().toPoint());
        return true;
    }
    void press(const QString &name, Qt::Key key) {
        auto *target = item(name);
        QVERIFY(target);
        target->forceActiveFocus(Qt::TabFocusReason);
        QTest::keyClick(window, key);
    }
    void type(const QString &name, const QByteArray &text) {
        auto *field = item(name);
        QVERIFY(field);
        field->forceActiveFocus();
        QTest::keySequence(window, QKeySequence::SelectAll);
        for (const char letter : text)
            QTest::keyClick(window, letter);
    }
};

class SettingsTest final : public QObject {
    Q_OBJECT
  private slots:
    void initTestCase() {
        QCoreApplication::setOrganizationName("Sillage");
        QCoreApplication::setApplicationName("SettingsTest");
        QQuickStyle::setStyle("Basic");
        qmlRegisterUncreatableType<Provider>("Sillage", 1, 0, "Source", "Enumerations");
    }
    void init() {
        QSettings().clear();
        QSettings().setValue("appearance/animations", false);
    }
    void cleanupTestCase() { QSettings().clear(); }

    void tabs() {
        App app;
        QVERIFY(app.start("https://music.example", {900, 580}));
        app.source.server.become(Connection::Ready, "Connected");
        QVERIFY(app.visit("settings"));
        QTRY_VERIFY(app.item("mode-dark"));
        QCOMPARE(app.current("settings-"), "look");
        auto *page = app.item("preferencesPage");
        page->setProperty("contentY", 500);
        app.press("settings-layout", Qt::Key_Return);
        QTRY_VERIFY(app.item("density-compact"));
        QVERIFY(!app.item("mode-dark"));
        QCOMPARE(page->property("contentY").toReal(), 0.);
        QTRY_VERIFY(page->property("contentHeight").toReal() > page->height() + 200);
        page->setProperty("contentY", 200);

        // Another page opens a tab of its own. Going back finds the tab and the place of the first.
        QVERIFY(app.visit("albums"));
        QVERIFY(app.click("dockOutputs"));
        QTRY_VERIFY(app.item("outputSettings"));
        QVERIFY(app.click("outputSettings"));
        QTRY_COMPARE(app.page(), "settings");
        QTRY_VERIFY(app.item("sourceSettings"));
        QCOMPARE(app.current("settings-"), "source");
        QVERIFY(app.back() && app.back());
        QTRY_VERIFY(app.item("density-compact"));
        QCOMPARE(app.current("settings-"), "layout");
        QTRY_COMPARE(app.item("preferencesPage")->property("contentY").toReal(), 200.);
    }
    void pictures() {
        App app;
        QVERIFY(app.demo());
        QTRY_VERIFY(app.item("mode-dark"));
        QCOMPARE(app.current("mode-"), "dark");
        QVERIFY(app.click("mode-light"));
        QCOMPARE(app.theme("mode").toString(), "light");
        QCOMPARE(app.current("mode-"), "light");
        app.press("columnStyle-solid", Qt::Key_Return);
        QCOMPARE(app.current("columnStyle-"), "solid");

        QVERIFY(app.click("settings-layout"));
        QTRY_VERIFY(app.item("player-floating-bottom"));
        QCOMPARE(app.current("player-"), "floating-bottom");
        QVERIFY(app.click("player-fixed-top"));
        QCOMPARE(app.theme("playerStyle").toString(), "fixed");
        QCOMPARE(app.theme("playerPosition").toString(), "top");
        QCOMPARE(app.current("player-"), "fixed-top");
        QCOMPARE(app.item("playerDock")->y(), 0.);
        // Space presses a choice here. Elsewhere it plays and pauses.
        app.press("density-compact", Qt::Key_Space);
        QCOMPARE(app.theme("density").toString(), "compact");
        QVERIFY(app.click("progressStyle-waveform"));
        QCOMPARE(app.theme("progressStyle").toString(), "waveform");
    }
    void switches() {
        App app;
        QVERIFY(app.demo());
        QTRY_VERIFY(app.item("toggle-columnTint"));
        const auto on = [&](const char *name) { return app.item(name)->property("on").toBool(); };
        QVERIFY(on("toggle-columnTint"));
        QVERIFY(app.click("toggle-columnTint"));
        QCOMPARE(app.theme("columnTint").toString(), "theme");
        QVERIFY(!on("toggle-columnTint"));
        app.press("toggle-blur", Qt::Key_Return);
        QVERIFY(!app.theme("blur").toBool());
        // Without colours from the music, the columns have nothing to follow.
        QVERIFY(app.click("toggle-showBackdrop"));
        QVERIFY(!app.item("toggle-columnTint"));
        // The speed makes no sense without movement.
        QVERIFY(!app.item("speed-fast"));
        QVERIFY(app.click("motion-reduced"));
        QTRY_VERIFY(app.item("speed-fast"));
        QCOMPARE(app.current("motion-"), "reduced");

        QVERIFY(app.click("settings-services"));
        QTRY_VERIFY(app.item("toggle-credits"));
        const bool before = app.ui->credits.property("enabled").toBool();
        QVERIFY(app.click("toggle-credits"));
        QCOMPARE(app.ui->credits.property("enabled").toBool(), !before);
        QCOMPARE(on("toggle-credits"), !before);
    }
    // A button that has done its work goes away, and does not keep the keyboard.
    void buttonsThatGoAway() {
        App app;
        QVERIFY(app.demo());
        app.ui->system.setPreference("glassMode", "animated");
        QTRY_VERIFY(app.item("keepGlass"));
        const auto *next = app.item("keepGlass")->nextItemInFocusChain();
        app.press("keepGlass", Qt::Key_Return);
        QTRY_VERIFY(!app.item("keepGlass"));
        QVERIFY(app.window->activeFocusItem()->isVisible());
        QTest::keyClick(app.window, Qt::Key_Tab);
        QCOMPARE(app.window->activeFocusItem(), next);

        QVERIFY(app.click("settings-services"));
        app.ui->discord.set("enabled", true);
        app.ui->discord.set("details", "by {artist}");
        QTRY_VERIFY(app.item("discord-input-details"));
        app.type("discord-input-details", "{title}!");
        app.press("discord-apply-details", Qt::Key_Return);
        QTRY_VERIFY(!app.item("discord-apply-details"));
        QVERIFY(app.window->activeFocusItem()->isVisible());
    }
    // A screen reader hears whether a choice is on, the note beside it and the name of its group,
    // also when it starts after the window.
    void heard() {
        App app;
        QVERIFY(app.demo());
        QTRY_VERIFY(app.item("mode-dark"));
        QAccessible::setActive(true);
        const auto silence = qScopeGuard([] { QAccessible::setActive(false); });
        const auto told = [&](const QString &name) {
            return QAccessible::queryAccessibleInterface(app.item(name));
        };
        const auto is = [&](const QString &name, bool on) {
            const auto state = told(name)->state();
            return state.checkable && state.checked == on;
        };
        const auto note = [&](const QString &name) {
            return told(name)->text(QAccessible::Description);
        };
        // Before Qt 6.10, what is made later does not know here that it is active.
        const auto chosen = [&](const QString &name) {
            return QAccessible::isActive() ? is(name, true)
                                           : app.item(name)->property("checked").toBool();
        };
        QVERIFY(is("settings-look", true) && is("settings-layout", false));
        QVERIFY(is("mode-dark", true) && is("mode-light", false));
        QVERIFY(app.click("accent-#76abff"));
        QVERIFY(is("accent-#76abff", true) && is("accent-#ff7297", false));
        // The choice that is on stays on.
        for (const auto *name : {"settings-look", "mode-dark", "accent-#76abff"}) {
            QVERIFY(app.click(name));
            QVERIFY2(is(name, true), name);
        }
        QVERIFY(app.click("mode-light"));
        QVERIFY(is("mode-dark", false) && is("mode-light", true));
        QVERIFY(is("toggle-blur", true));
        // One press is told once.
        QSignalSpy changes(app.item("toggle-blur"), SIGNAL(checkedChanged()));
        app.press("toggle-blur", Qt::Key_Space);
        QCoreApplication::processEvents();
        QVERIFY(is("toggle-blur", false));
        QCOMPARE(changes.size(), 1);
        // A screen reader can press it by itself.
        told("toggle-blur")
            ->actionInterface()
            ->doAction(QAccessibleActionInterface::toggleAction());
        QVERIFY(app.theme("blur").toBool() && is("toggle-blur", true));
        // It also hears a change that comes from elsewhere.
        app.ui->system.setPreference("blur", false);
        QVERIFY(is("toggle-blur", false));

        QVERIFY(app.click("settings-services"));
        QTRY_VERIFY(app.item("discord-enabled"));
        QVERIFY(is("discord-enabled", false));
        QCOMPARE(note("discord-enabled"), "Nothing is sent to Discord.");
        app.press("discord-enabled", Qt::Key_Return);
        QVERIFY(is("discord-enabled", true));
        QCOMPARE(note("discord-enabled"), "Inactive in demo mode.");
        QVERIFY(is("discord-title", true));
        QCOMPARE(told("discord-title")->parent()->role(), QAccessible::Grouping);
        QCOMPARE(told("discord-title")->parent()->text(QAccessible::Name), "Discord");
        told("discord-title")
            ->actionInterface()
            ->doAction(QAccessibleActionInterface::toggleAction());
        QCOMPARE(app.ui->discord.settings()["title"].toBool(), false);
        QVERIFY(is("discord-title", false));
        app.ui->discord.set("title", true);
        QVERIFY(is("discord-title", true));
        QVERIFY(note("discord-artwork-track").contains("public address"));
        told("discord-artwork-none")
            ->actionInterface()
            ->doAction(QAccessibleActionInterface::toggleAction());
        QVERIFY(is("discord-artwork-none", true) && is("discord-artwork-track", false));
        QCOMPARE(note("discord-artwork-track"), "");

        QVERIFY(app.click("discordWording"));
        QTRY_VERIFY(app.item("discord-preset-0"));
        QVERIFY(chosen("discord-preset-0"));
        QVERIFY(!told("discord-preset-1")->state().checked);
        QVERIFY(app.click("discord-preset-0"));
        QTRY_VERIFY(!app.item("discord-preset-0"));
        QVERIFY(app.click("discordWording"));
        QTRY_VERIFY(app.item("discord-preset-0"));
        QVERIFY(chosen("discord-preset-0"));
        QVERIFY(app.click("discord-preset--1"));
        QTRY_VERIFY(app.item("discord-input-details"));
        app.type("discord-input-details", "{year}");
        QCOMPARE(note("discord-input-details"), "");
        QTest::keyClick(app.window, Qt::Key_Return);
        QVERIFY(note("discord-input-details").startsWith("Only {title}"));
    }
    void themeValues() {
        App app;
        QVERIFY(app.demo());
        QTRY_VERIFY(app.item("themeValues"));
        QVERIFY(!app.item("input-accent"));
        QVERIFY(app.click("themeValues"));
        QTRY_VERIFY(app.item("input-accent"));
        const auto standard = app.theme("accent").toString();
        // A field without a value of its own shows the one of the theme and offers nothing.
        QCOMPARE(app.item("input-accent")->property("placeholderText").toString(), standard);
        QVERIFY(!app.item("apply-accent"));
        app.type("input-accent", "#ff7297");
        QVERIFY(app.item("apply-accent"));
        QTest::keyClick(app.window, Qt::Key_Return);
        QCOMPARE(app.theme("accent").value<QColor>(), QColor("#ff7297"));
        QCOMPARE(app.item("input-accent")->property("text").toString(), "");
        // It can go back to the theme from there, even after a restart.
        QVERIFY(System(app.source).property("overrides").toStringList().contains("accent"));
        QVERIFY(app.click("apply-accent"));
        QCOMPARE(app.theme("accent").toString(), standard);
        QVERIFY(!app.item("apply-accent"));

        // A value that cannot be used says so next to the fields, and can be taken back.
        QVERIFY(!app.item("themeDiagnostics"));
        app.type("input-background", "#10");
        QTest::keyClick(app.window, Qt::Key_Return);
        QTRY_VERIFY(app.item("themeDiagnostics"));
        QVERIFY(app.item("themeDiagnostics")->property("text").toString().contains("background"));
        QVERIFY(app.click("apply-background"));
        QVERIFY(!app.item("themeDiagnostics"));

        QVERIFY(app.click("accent-#76abff"));
        QCOMPARE(app.current("accent-"), "#76abff");
        QVERIFY(app.click("themeAccent"));
        QCOMPARE(app.theme("accent").toString(), standard);
    }
    // The tab that explains a problem of the theme needs no message. Every other page does.
    void themeAlert() {
        App app;
        QVERIFY(app.demo());
        QTRY_VERIFY(app.item("mode-dark"));
        QSignalSpy alerts(app.nav, SIGNAL(alert(QString)));
        app.ui->system.setPreference("background", "#10");
        QVERIFY(!app.ui->system.appearanceDiagnostics().isEmpty());
        QCOMPARE(alerts.size(), 0);
        app.ui->system.setPreference("background", "");
        QVERIFY(app.click("settings-layout"));
        app.ui->system.setPreference("background", "#10");
        QCOMPARE(alerts.size(), 1);
    }

    void readable_data() {
        QTest::addColumn<QSize>("size");
        QTest::addColumn<bool>("compact");
        QTest::addColumn<bool>("demo");
        QTest::newRow("smallest window") << QSize(900, 580) << false << true;
        QTest::newRow("half a screen") << QSize(939, 1004) << true << true;
        QTest::newRow("half a screen, connected") << QSize(939, 1004) << true << false;
        QTest::newRow("wide") << QSize(1892, 1004) << false << true;
    }
    // Every word can be read whole, and nothing leaves the page.
    void readable() {
        QFETCH(QSize, size);
        QFETCH(bool, compact);
        QFETCH(bool, demo);
        App app;
        QVERIFY(app.start("https://music.example", size, demo));
        app.ui->system.setPreference("density", compact ? "compact" : "standard");
        app.ui->system.setPreference("glassMode", "random");
        app.ui->system.setPreference("motion", "reduced");
        app.ui->discord.set("enabled", true);
        app.ui->discord.set("details", "{title} by {artist}");
        app.source.server.trusted = app.source.server.pairing = true;
        app.source.server.pairingCode = "402915";
        app.source.server.become(Connection::Ready);
        QVERIFY(app.visit("settings"));
        for (const auto *tab : {"look", "layout", "source", "services"}) {
            QTRY_VERIFY(app.item(QString("settings-") + tab));
            QVERIFY(app.click(QString("settings-") + tab));
            if (auto *fold = app.item("themeValues"))
                QVERIFY(QMetaObject::invokeMethod(fold, "clicked"));
            QTest::qWait(50);
            auto *page = app.item("preferencesPage");
            const auto edge = App::area(page).right() - 20;
            int words = 0;
            for (auto *item : app.shown(page)) {
                if (!item->property("elide").isValid() ||
                    item->property("text").toString().isEmpty())
                    continue;
                ++words;
                const auto text = item->property("text").toString();
                QVERIFY2(!item->property("truncated").toBool(), qPrintable(tab + (": " + text)));
                QVERIFY2(App::area(item).right() <= edge, qPrintable(tab + (": " + text)));
            }
            QVERIFY(words > 6);
        }
    }

    void welcome() {
        App app;
        QVERIFY(app.start(""));
        QTRY_VERIFY(app.item("welcomePage"));
        QTRY_VERIFY(app.item("serverAddress"));
        QVERIFY(!app.item("preferencesPage"));
        QVERIFY(!app.item("playerDock"));
        QVERIFY(!app.item("cancelConnection"));

        // An address that cannot work keeps the token, which is long to find again.
        app.type("serverAddress", "music.example");
        app.type("serverToken", "secret");
        QTest::keyClick(app.window, Qt::Key_Return);
        QVERIFY(app.source.server.tokens.isEmpty());
        QCOMPARE(app.item("serverToken")->property("text").toString(), "secret");
        // Only an address in clear text needs the warning.
        const auto warned = [&] { return app.item("clearTextWarning")->opacity() > 0; };
        QVERIFY(!warned());
        app.type("serverAddress", "http://music.example");
        QVERIFY(warned());
        app.type("serverAddress", "https://music.example");
        QVERIFY(!warned());
        QVERIFY(app.click("keepToken"));
        QVERIFY(app.click("connect"));
        QCOMPARE(app.source.server.tokens, QStringList{"secret"});
        QVERIFY(!app.source.server.saved);
        QCOMPARE(app.item("serverToken")->property("text").toString(), "");

        // A refused token leaves the form, with the reason.
        app.source.server.become(Connection::Attention, "Token refused");
        QVERIFY(app.item("welcomePage"));
        QCOMPARE(app.item("connectionStatus")->property("text").toString(), "Token refused");
        app.source.server.become(Connection::Ready, "Connected");
        QTRY_COMPARE(app.page(), "home");
        QVERIFY(app.item("playerDock"));
        QVERIFY(app.visit("settings"));
        QTRY_VERIFY(app.item("preferencesPage"));
        QCOMPARE(app.current("settings-"), "look");

        // Without a server, everything starts again.
        app.source.server.logout();
        QTRY_VERIFY(app.item("welcomePage"));
    }
    void lostSource() {
        App app;
        QVERIFY(app.start("https://music.example"));
        // A known server is on its way, so nothing asks for it.
        QTRY_VERIFY(app.item("preferencesPage"));
        QCOMPARE(app.current("settings-"), "source");
        QVERIFY(!app.item("welcomePage"));
        app.source.server.become(Connection::Ready, "Connected");
        QTRY_COMPARE(app.page(), "home");
        app.source.server.become(Connection::Offline, "Offline");
        QTRY_COMPARE(app.page(), "settings");
        QTRY_VERIFY(app.item("sourceStatus"));
        QCOMPARE(app.item("sourceStatus")->property("text").toString(), "Offline");
        QCOMPARE(app.current("settings-"), "source");
        app.source.server.become(Connection::Ready, "Connected");
        QTRY_COMPARE(app.page(), "home");
        QVERIFY(app.visit("settings"));
        QTRY_VERIFY(app.item("mode-dark"));
    }
    void serverPage() {
        App app;
        QVERIFY(app.start("https://music.example"));
        auto &server = app.source.server;
        server.become(Connection::Ready, "Connected");
        QVERIFY(app.visit("settings"));
        QTRY_VERIFY(app.item("settings-source"));
        QVERIFY(app.click("settings-source"));
        QTRY_VERIFY(app.item("editConnection"));
        QVERIFY(!app.item("serverAddress") && !app.item("forgetCertificate"));

        // The form replaces the actions, and can be left as it was.
        QVERIFY(app.click("editConnection"));
        QTRY_VERIFY(app.item("serverAddress"));
        QCOMPARE(app.item("serverAddress")->property("text").toString(), "https://music.example");
        QVERIFY(!app.item("editConnection") && !app.item("forgetServer"));
        QVERIFY(app.click("cancelConnection"));
        QTRY_VERIFY(app.item("editConnection"));
        QVERIFY(server.tokens.isEmpty());

        // A server that refuses the token shows the form by itself. Nothing else can go on.
        QVERIFY(app.visit("settings"));
        server.become(Connection::Attention, "Token refused");
        QTRY_VERIFY(app.item("serverToken"));
        QVERIFY(!app.item("cancelConnection"));
        QVERIFY(app.item("forgetServer"));
        app.type("serverToken", "other");
        QVERIFY(app.click("connect"));
        QCOMPARE(server.tokens, QStringList{"other"});
        QTRY_VERIFY(app.item("editConnection"));

        server.trusted = true;
        server.become(Connection::Ready, "Connected");
        QTRY_COMPARE(app.page(), "home");
        QVERIFY(app.visit("settings"));
        QVERIFY(app.click("settings-source"));
        QTRY_VERIFY(app.item("forgetCertificate"));
        QVERIFY(app.click("forgetCertificate"));
        QVERIFY(!app.item("forgetCertificate"));
    }
    void listening() {
        App app;
        QVERIFY(app.start("https://music.example"));
        auto &server = app.source.server;
        QTRY_VERIFY(app.item("listenHere"));
        QVERIFY(!app.item("listenHere")->isEnabled());
        server.become(Connection::Ready, "Connected");
        QVERIFY(app.visit("settings"));
        QTRY_VERIFY(app.item("settings-source"));
        QVERIFY(app.click("settings-source"));
        QTRY_VERIFY(app.item("sendspinAddress"));
        // A switch that the source refuses is still off, for a screen reader too.
        QAccessible::setActive(true);
        const auto silence = qScopeGuard([] { QAccessible::setActive(false); });
        const auto checked = [&] {
            auto *told = QAccessible::queryAccessibleInterface(app.item("listenHere"));
            return bool(told->state().checked);
        };
        server.refuses = true;
        QVERIFY(app.click("listenHere"));
        QCoreApplication::processEvents();
        QVERIFY(!checked());
        server.refuses = false;
        server.asked.clear();
        app.type("sendspinAddress", "ws://other:8927/sendspin");
        QVERIFY(app.click("listenHere"));
        QVERIFY(checked());
        QCOMPARE(server.asked, QStringList{"ws://other:8927/sendspin"});
        QVERIFY(app.item("listenHere")->property("on").toBool());
        // The player already read the address.
        QVERIFY(app.item("sendspinAddress")->property("readOnly").toBool());
        QVERIFY(!app.item("pairingCode"));
        server.pairing = true;
        emit server.changed();
        QTRY_VERIFY(app.item("pairingCode"));
        server.pairingCode = "402915";
        emit server.changed();
        QCOMPARE(app.item("pairingCode")->property("text").toString(), "402 915");

        emit app.source.outputs({{"kitchen", "Kitchen", 40}});
        QVERIFY(app.click("dockOutputs"));
        QTRY_VERIFY(app.item("output"));
        QVERIFY(app.click("output"));
        QTRY_VERIFY(!app.item("output"));
    }
};
QTEST_MAIN(SettingsTest)
#include "settings.moc"
