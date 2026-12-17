#include "fake_provider.h"
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QScopeGuard>
#include <QSettings>
#include <QTest>

// Every envelope and tempo below is synthetic test data.
namespace {
Waveform envelope(qint64 duration) {
    Waveform waveform;
    for (int i = 0; i < 1800; ++i)
        waveform.energy.append(float(i % 50) / 50);
    waveform.duration = duration;
    waveform.source = "Test";
    return waveform;
}
Timeline playing(const QString &key, int duration, double position) {
    Timeline t;
    t.state = Transport::Paused;
    t.position = position;
    t.current = {key, "Titre", "Artiste", "", "track", duration};
    return t;
}
} // namespace

class AnalysisUiTest : public QObject {
    Q_OBJECT
    void isolateSettings() {
        QCoreApplication::setApplicationName("analysis_ui_test");
        QSettings().clear();
    }

  private slots:
    void initTestCase() {
        QCoreApplication::setOrganizationName("SillageTests");
        QQuickStyle::setStyle("Basic");
        qmlRegisterUncreatableType<Provider>("Sillage", 1, 0, "Source", "Énumérations");
    }
    void cleanup() { QSettings().clear(); }

    void waveformProgress_data() {
        QTest::addColumn<QString>("style");
        QTest::addColumn<QString>("density");
        QTest::newRow("floating") << QString("floating") << QString("standard");
        QTest::newRow("fixed compact") << QString("fixed") << QString("compact");
    }
    void waveformProgress() {
        QFETCH(QString, style);
        QFETCH(QString, density);
        isolateSettings();
        FakeProvider source;
        source.defer = true;
        source.hasSeeking = source.hasWaveform = source.hasAnalysis = true;
        Interface ui(source);
        ui.system.setPreference("playerStyle", style);
        ui.system.setPreference("density", density);
        QQmlApplicationEngine engine;
        ui.load(engine, false);
        QVERIFY(!engine.rootObjects().isEmpty());
        auto window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window && QTest::qWaitForWindowExposed(window));
        ui.session.restore();
        auto slider = window->findChild<QQuickItem *>("progressSlider");
        QVERIFY(slider);
        emit source.timeline(playing("one", 200, 40));
        QTRY_COMPARE(slider->property("to").toInt(), 200);

        // The standard bar never asks for an envelope, and tempo is hidden without the panel.
        QCoreApplication::processEvents();
        QVERIFY(source.waveformTickets.isEmpty());
        QVERIFY(source.analysisTickets.isEmpty());
        QVERIFY(!slider->property("waveform").toBool());

        ui.system.setPreference("progressStyle", "waveform");
        QTRY_COMPARE(source.waveformTickets.size(), 1);
        QVERIFY2(!slider->property("waveform").toBool(), "The bar stays until data arrives");
        emit source.waveformFound(source.waveformTickets.last(), envelope(200000));
        QTRY_VERIFY(slider->property("waveform").toBool());
        const int bars = slider->property("envelopeSlots").toInt();
        QVERIFY(bars > 50);
        QCOMPARE(slider->property("envelope").toList().size(), bars);
        QVERIFY(slider->property("enabled").toBool());

        // Keyboard steps seek immediately, five seconds at a time.
        slider->forceActiveFocus(Qt::TabFocusReason);
        QTest::keyClick(window, Qt::Key_Right);
        QCOMPARE(source.actions, QList<Action>{Action::Seek});
        QCOMPARE(source.values.last(), 45);

        // A click seeks to the pointer, as with the standard bar.
        const QPoint middle =
            slider->mapToScene({slider->width() / 2, slider->height() / 2}).toPoint();
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, middle);
        QCOMPARE(source.actions.size(), 2);
        QVERIFY(qAbs(source.values.last() - 100) <= 2);

        // A new track falls back to the bar until its own envelope arrives; late answers for
        // the previous track are ignored.
        const int old = source.waveformTickets.last();
        emit source.timeline(playing("two", 150, 0));
        QTRY_VERIFY(!slider->property("waveform").toBool());
        QCOMPARE(source.waveformTickets.size(), 2);
        emit source.waveformFound(old, envelope(200000));
        QCoreApplication::processEvents();
        QVERIFY(!slider->property("waveform").toBool());
        // An envelope for another length is not drawn against this track.
        emit source.waveformFound(source.waveformTickets.last(), envelope(200000));
        QCoreApplication::processEvents();
        QVERIFY(!slider->property("waveform").toBool());

        // Back to the standard style without new requests.
        emit source.timeline(playing("one", 200, 10));
        QTRY_VERIFY(slider->property("waveform").toBool());
        ui.system.setPreference("progressStyle", "bar");
        QTRY_VERIFY(!slider->property("waveform").toBool());
        QCOMPARE(source.waveformTickets.size(), 2);
    }

    void musicalFacts() {
        isolateSettings();
        FakeProvider source;
        source.defer = true;
        source.hasPanels = source.hasAnalysis = source.hasWaveform = true;
        Interface ui(source);
        QQmlApplicationEngine engine;
        ui.load(engine, false);
        QVERIFY(!engine.rootObjects().isEmpty());
        auto window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window && QTest::qWaitForWindowExposed(window));
        ui.session.restore();
        auto nav = window->findChild<QObject *>("navigation");
        auto panel = window->findChild<QQuickItem *>("rightPanel");
        auto summary = window->findChild<QQuickItem *>("musicalSummary");
        auto note = window->findChild<QQuickItem *>("musicalNote");
        QVERIFY(nav && panel && summary && note);
        emit source.timeline(playing("one", 200, 0));
        QCoreApplication::processEvents();
        QVERIFY(source.analysisTickets.isEmpty());

        QVERIFY(QMetaObject::invokeMethod(nav, "showPanel", Q_ARG(QVariant, false)));
        QTRY_COMPARE(panel->width(), 310);
        QCOMPARE(source.analysisTickets.size(), 1);
        QVERIFY(source.waveformTickets.isEmpty());
        TrackAnalysis facts;
        facts.bpm = 127.5;
        facts.key = MusicalKey::parse(u"F# minor");
        facts.source = "Test";
        emit source.analysisFound(source.analysisTickets.last(), facts);
        QTRY_VERIFY(summary->isVisible());
        const auto text = summary->property("text").toString();
        QVERIFY2(text.contains("BPM") && text.contains("F♯ minor") && text.contains("11A"),
                 qPrintable(text));
        QCOMPARE(note->property("text").toString(), "Analysis from Test");

        // Unanalyzed tracks say so instead of showing zero or a guessed key.
        emit source.timeline(playing("two", 180, 0));
        QTRY_COMPARE(source.analysisTickets.size(), 2);
        emit source.analysisFound(source.analysisTickets.last(), {});
        QTRY_VERIFY(!summary->isVisible());
        QVERIFY(note->isVisible());
        QVERIFY(!note->property("text").toString().contains("BPM"));
    }
};
QTEST_MAIN(AnalysisUiTest)
#include "analysis_ui.moc"
