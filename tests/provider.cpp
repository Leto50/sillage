#include "interface.h"
#include <QQuickStyle>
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
    Identity identity() const override { return {"test", "Test", {}, {}}; }
    QSet<Feature> capabilities() const override { return {Feature::Catalog, Feature::Playback}; }
    ProviderSession &sessionState() override { return session; }
    void browse(int ticket, Section section, QString, QString, int) override {
        requests << section;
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
    void substitution() {
        QCoreApplication::setOrganizationName("SillageTests");
        QQuickStyle::setStyle("Basic");
        qmlRegisterUncreatableType<Provider>("Sillage", 1, 0, "Source", "Énumérations");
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
};
QTEST_MAIN(ProviderTest)
#include "provider.moc"
