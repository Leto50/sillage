#include "fake_provider.h"
#include <QAccessible>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QScopeGuard>
#include <QSettings>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTest>
#include <algorithm>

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

        // The waveform is the same seek control to a screen reader as the standard bar.
        QAccessible::setActive(true);
        const auto silence = qScopeGuard([] { QAccessible::setActive(false); });
        auto *control = QAccessible::queryAccessibleInterface(slider);
        QVERIFY(control);
        QCOMPARE(control->role(), QAccessible::Slider);
        QCOMPARE(control->text(QAccessible::Name), "Playback position");
        QCOMPARE(control->text(QAccessible::Description), "Loudness waveform from Test");
        auto *range = control->valueInterface();
        QVERIFY(range);
        QCOMPARE(range->minimumValue(), QVariant(0));
        QCOMPARE(range->maximumValue(), QVariant(200));
        QCOMPARE(range->currentValue(), QVariant(40));
        QCOMPARE(range->minimumStepSize(), QVariant(5));

        // Keyboard steps seek immediately, five seconds at a time.
        slider->forceActiveFocus(Qt::TabFocusReason);
        QTest::keyClick(window, Qt::Key_Right);
        QCOMPARE(source.actions, QList<Action>{Action::Seek});
        QCOMPARE(source.values.last(), 45);

        auto *actions = control->actionInterface();
        QVERIFY(actions);
        const auto offered = actions->actionNames();
        QCOMPARE(offered.count(QAccessibleActionInterface::increaseAction()), 1);
        QCOMPARE(offered.count(QAccessibleActionInterface::decreaseAction()), 1);
        actions->doAction(QAccessibleActionInterface::decreaseAction());
        QCOMPARE(source.actions.size(), 2);
        QCOMPARE(source.values.last(), 40);
        actions->doAction(QAccessibleActionInterface::increaseAction());
        QCOMPARE(source.actions, QList<Action>(3, Action::Seek));
        QCOMPARE(source.values.last(), 45);
        QCOMPARE(range->currentValue(), QVariant(45));

        // A click seeks to the pointer, as with the standard bar.
        const QPoint middle =
            slider->mapToScene({slider->width() / 2, slider->height() / 2}).toPoint();
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, middle);
        QCOMPARE(source.actions.size(), 4);
        QVERIFY(qAbs(source.values.last() - 100) <= 2);

        // A new track falls back to the bar until its own envelope arrives; late answers for
        // the previous track are ignored.
        const int old = source.waveformTickets.last();
        emit source.timeline(playing("two", 150, 0));
        QTRY_VERIFY(!slider->property("waveform").toBool());
        QVERIFY(control->text(QAccessible::Description).isEmpty());
        QCOMPARE(range->maximumValue(), QVariant(150));
        QCOMPARE(range->currentValue(), QVariant(0));
        actions->doAction(QAccessibleActionInterface::decreaseAction());
        QCOMPARE(source.actions.size(), 4);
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
        auto summary = window->findChild<QQuickItem *>("musicalFacts");
        auto song = window->findChild<QQuickItem *>("panelSong");
        QVERIFY(nav && panel && summary && song);
        emit source.timeline(playing("one", 200, 0));
        QCoreApplication::processEvents();
        QVERIFY(source.analysisTickets.isEmpty());

        QVERIFY(QMetaObject::invokeMethod(nav, "showQueue"));
        QTRY_COMPARE(panel->width(), 310);
        QCOMPARE(source.analysisTickets.size(), 1);
        QVERIFY(source.waveformTickets.isEmpty());
        // Until it is analyzed, a song shows neither zero nor a guessed key.
        QVERIFY(!summary->isVisible());
        const auto height = song->height();
        TrackAnalysis facts;
        facts.bpm = 127.5;
        facts.key = MusicalKey::parse(u"F# minor");
        facts.source = "Test";
        emit source.analysisFound(source.analysisTickets.last(), facts);
        QTRY_VERIFY(summary->isVisible());
        const auto text = summary->property("text").toString();
        QVERIFY2(text.contains("BPM") && text.contains("F♯ minor") && text.contains("11A"),
                 qPrintable(text));
        QTRY_VERIFY(song->height() > height);
        const auto &extras = summary->children();
        const auto tip = std::ranges::find_if(
            extras, [](auto *extra) { return extra->inherits("QQuickToolTipAttached"); });
        QVERIFY(tip != extras.end());
        QCOMPARE((*tip)->property("text").toString(), "Analysis from Test");

        emit source.timeline(playing("two", 180, 0));
        QTRY_COMPARE(source.analysisTickets.size(), 2);
        emit source.analysisFound(source.analysisTickets.last(), {});
        QTRY_VERIFY(!summary->isVisible());
        QTRY_COMPARE(song->height(), height);
    }
    // The page stays loaded from one song to the next. Each one must wait for its own identifiers.
    void creditsFollowTheSong() {
        isolateSettings();
        QTcpServer server;
        QVERIFY(server.listen(QHostAddress::LocalHost));
        QByteArrayList asked;
        connect(&server, &QTcpServer::newConnection, this, [&] {
            auto socket = server.nextPendingConnection();
            connect(socket, &QTcpSocket::readyRead, &server, [&asked, socket] {
                asked << socket->readAll().split(' ').value(1);
                socket->write("HTTP/1.1 404 Not Found\r\nContent-Length: 2\r\n\r\n{}");
            });
        });
        FakeProvider source;
        source.defer = true;
        Interface ui(source);
        QQmlApplicationEngine engine;
        ui.load(engine, false);
        QVERIFY(!engine.rootObjects().isEmpty());
        auto window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window && QTest::qWaitForWindowExposed(window));
        ui.session.restore();
        ui.credits.start(QUrl("http://127.0.0.1:" + QString::number(server.serverPort()) + "/ws/2"),
                         1);
        auto nav = window->findChild<QObject *>("navigation");
        const auto open = [&](const QString &key, const QString &isrc) {
            const QVariantMap row{
                {"key", key}, {"title", key}, {"kind", "track"}, {"artist", "Artiste"}};
            QVERIFY(QMetaObject::invokeMethod(nav, "showTrack", Q_ARG(QVariant, row)));
            QTest::qWait(60);
            QVERIFY2(asked.isEmpty(), "The identifiers are not known yet");
            Media full{key, key, "Artiste", "", "track", 0};
            full.isrcs = {isrc};
            emit source.mediaResolved(full);
            QTRY_COMPARE(ui.credits.status(), CreditsEngine::Status::Unavailable);
            QCOMPARE(asked.size(), 1);
            QVERIFY(asked.takeFirst().startsWith("/ws/2/isrc/" + isrc.toLatin1()));
            // Only the owner of a file can complete its tags.
            auto note = window->findChild<QQuickItem *>("creditsNote");
            QVERIFY(note && note->isVisible());
            QVERIFY(!note->property("text").toString().contains("Picard"));
            full.sources = {{"Local files", "flac", 44100, 16, 0, true, true, true}};
            emit source.mediaResolved(full);
            QTRY_VERIFY(note->property("text").toString().contains("Picard"));
        };
        open("one", "JPABC2400001");
        open("two", "JPABC2400002");
        // Opening the album of the song does not treat it as a song.
        const QVariantMap album{{"key", "record"}, {"title", "Record"}, {"kind", "album"}};
        QVERIFY(QMetaObject::invokeMethod(nav, "open", Q_ARG(QVariant, album),
                                          Q_ARG(QVariant, QVariant())));
        QTest::qWait(60);
        QVERIFY(asked.isEmpty());
        QCOMPARE(ui.credits.status(), CreditsEngine::Status::Idle);
    }
    // A credit starts with the role and names everyone who had it.
    void creditRoles() {
        isolateSettings();
        FakeProvider source;
        Interface ui(source);
        QQmlApplicationEngine engine;
        ui.load(engine, true);
        QVERIFY(!engine.rootObjects().isEmpty());
        auto window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window);
        window->resize(1440, 900);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        auto nav = window->findChild<QObject *>("navigation");
        QVERIFY(nav);
        const QVariantMap song{
            {"key", "track1"},
            {"title", "Song"},
            {"kind", "track"},
            {"artist", "Ada"},
            {"artists",
             QVariantList{QVariantMap{{"key", "artist1"}, {"title", "Ada"}, {"kind", "artist"}}}}};
        QVERIFY(QMetaObject::invokeMethod(nav, "showTrack", Q_ARG(QVariant, song)));
        const auto person = [](const char *name, const char *group, const QStringList &roles) {
            return QVariantMap{{"name", name}, {"group", group}, {"roles", roles}};
        };
        ui.credits.preview({person("Ada", "performing", {"Lead vocals", "Guitar"}),
                            person("Bea", "performing", {"Guitar"}),
                            person("Ada", "writing", {"Lyricist"}),
                            person("Cleo", "production", {"Producer"})});
        const auto named = [window](const QString &name) {
            QList<QQuickItem *> found, pending{window->contentItem()};
            while (!pending.isEmpty()) {
                auto item = pending.takeFirst();
                if (item->objectName() == name && item->isVisible())
                    found << item;
                pending << item->childItems();
            }
            return found;
        };
        const auto texts = [&](const QString &name) {
            QStringList all;
            for (auto *item : named(name))
                all << item->property("text").toString();
            all.sort();
            return all;
        };
        QTRY_COMPARE(texts("creditRole"),
                     (QStringList{"Guitar", "Lead vocals", "Lyricist", "Producer"}));
        QCOMPARE(texts("personName"), (QStringList{"Bea", "Cleo"}));
        // Only the artists of the song have a page, whatever they did.
        QCOMPARE(texts("personLink"), (QStringList{"Ada", "Ada", "Ada,"}));
        QMetaObject::invokeMethod(named("personLink").first(), "clicked");
        QTRY_COMPARE(nav->property("detail").toMap()["key"].toString(), "artist1");
    }
    void trackPage() {
        isolateSettings();
        FakeProvider source;
        source.defer = true;
        source.hasSeeking = source.hasAnalysis = source.hasWaveform = true;
        Interface ui(source);
        ui.system.setPreference("progressStyle", "waveform");
        QQmlApplicationEngine engine;
        ui.load(engine, false);
        QVERIFY(!engine.rootObjects().isEmpty());
        auto window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window && QTest::qWaitForWindowExposed(window));
        ui.session.restore();
        auto nav = window->findChild<QObject *>("navigation");
        QVERIFY(nav);
        emit source.timeline(playing("one", 200, 40));
        QTRY_COMPARE(source.waveformTickets.size(), 1);

        // Opening another track asks only for that track, completes it from the source and
        // keeps the dock on the current track.
        const QVariantMap row{{"key", "two"},
                              {"title", "Deux"},
                              {"kind", "track"},
                              {"duration", 180},
                              {"artist", "Artiste"}};
        QVERIFY(QMetaObject::invokeMethod(nav, "showTrack", Q_ARG(QVariant, row)));
        QTRY_VERIFY(window->findChild<QQuickItem *>("trackDetail"));
        QCOMPARE(source.resolved, QStringList{"two"});
        QCOMPARE(source.requests.last(), Section::Detail);
        QTRY_COMPARE(source.analysisTickets.size(), 1);
        QCOMPARE(source.waveformTickets.size(), 2);
        QCOMPARE(ui.trackAnalysis.subject(), "two");
        QCOMPARE(ui.analysis.subject(), "one");

        Media full{"two", "Deux", "Artiste", "", "track", 180, 2024};
        full.sources = {{"Local files", "flac", 96000, 24, 0, true, true},
                        {"Stream", "aac", 0, 0, 256, false, false}};
        full.artists = {{"artist-key", "Artiste", "artist"}};
        full.releaseDate = "2024-07-05";
        full.publicLink = "https://open.spotify.com/track/two";
        full.album = {"record", "Album", "album"};
        emit source.mediaResolved(full);
        // Every value of the song has its name.
        auto year = window->findChild<QQuickItem *>("songYear");
        auto length = window->findChild<QQuickItem *>("songLength");
        QVERIFY(year && length);
        QTRY_COMPARE(year->property("text").toString(), "2024");
        QCOMPARE(length->property("text").toString(), "3:00");
        // Albums of the song fill their own rail.
        const int albumsTicket = source.tickets[Section::Detail];
        emit source.results(albumsTicket,
                            {{"album-key", "Disque", "Artiste", "", "album", 0, 2024}}, false);
        auto albums = window->findChild<QQuickItem *>("songAlbums");
        auto share = window->findChild<QQuickItem *>("trackShare");
        auto credits = window->findChild<QQuickItem *>("songCredits");
        QVERIFY(albums && share && credits);
        QTRY_VERIFY(albums->isVisible());
        QTRY_VERIFY(share->isVisible());
        // The artist leads to their page.
        const auto visibleNamed = [](QQuickItem *root, const QString &name) {
            QList<QQuickItem *> pending{root};
            while (!pending.isEmpty()) {
                auto item = pending.takeFirst();
                if (item->objectName() == name && item->isVisible())
                    return item;
                pending << item->childItems();
            }
            return static_cast<QQuickItem *>(nullptr);
        };
        auto artists = window->findChild<QQuickItem *>("songArtists");
        auto album = window->findChild<QQuickItem *>("songAlbum");
        QVERIFY(artists && album);
        QCOMPARE(artists->property("label").toString(), "Artist");
        QCOMPARE(album->property("label").toString(), "Album");
        auto artist = visibleNamed(artists, "mediaCredit");
        auto record = visibleNamed(album, "mediaCredit");
        QVERIFY(artist && record);
        QCOMPARE(artist->property("text").toString(), "Artiste");
        QCOMPARE(record->property("text").toString(), "Album");
        QTRY_VERIFY(artist->width() > 10);
        // A single name has all the room that it needs.
        auto name = artist->property("contentItem").value<QQuickItem *>();
        QVERIFY(name && !name->property("truncated").toBool());
        // The page asks for nothing that it does not show.
        QCOMPARE(source.resolved, QStringList{"two"});
        QVERIFY2(!credits->isVisible(), "Nothing is asked before the engine starts");
        // The answers are still on their way. The place of the waveform waits for them.
        auto wave = window->findChild<QQuickItem *>("songWave");
        QVERIFY(wave);
        QTRY_VERIFY(wave->height() > 0);
        // A library change does not search the services for albums again.
        emit source.libraryChanged();
        QTest::qWait(50);
        QCOMPARE(source.tickets[Section::Detail], albumsTicket);
        TrackAnalysis facts;
        facts.bpm = 98;
        facts.key = MusicalKey::parse(u"Bb major");
        facts.source = "Test";
        emit source.analysisFound(source.analysisTickets.last(), facts);
        emit source.waveformFound(source.waveformTickets.last(), envelope(180000));

        auto tempo = window->findChild<QQuickItem *>("tempoFact");
        auto key = window->findChild<QQuickItem *>("keyFact");
        auto camelot = window->findChild<QQuickItem *>("camelotFact");
        QVERIFY(tempo && key && camelot);
        QTRY_COMPARE(tempo->property("value").toString(), "98 BPM");
        QCOMPARE(key->property("value").toString(), "B♭ major");
        QCOMPARE(camelot->property("value").toString(), "6B");

        // Another track only previews its waveform.
        auto preview = window->findChild<QQuickItem *>("trackWaveformPreview");
        auto seek = window->findChild<QQuickItem *>("trackWaveform");
        QVERIFY(preview && seek);
        QTRY_VERIFY(preview->isVisible());
        QVERIFY(!seek->isVisible());
        QTRY_VERIFY(!preview->property("values").toList().isEmpty());

        // Repeater rows belong to the visual tree only.
        const auto rows = [window] {
            QList<QQuickItem *> found, pending{window->contentItem()};
            while (!pending.isEmpty()) {
                auto item = pending.takeFirst();
                if (item->objectName() == "trackSource" && item->isVisible())
                    found << item;
                pending << item->childItems();
            }
            return found;
        };
        QTRY_COMPARE(rows().size(), 2);
        auto quality = rows().first()->childItems().value(1);
        QVERIFY(quality);
        QCOMPARE(quality->property("text").toString(), "FLAC, 24 bit, 96 kHz");

        // Playing it makes the waveform seekable on the page.
        source.actions.clear();
        emit source.timeline(playing("two", 180, 10));
        QTRY_VERIFY(seek->isVisible());
        QCOMPARE(ui.analysis.subject(), "two");
        // Both views share answers: no new request for the current track.
        QCOMPARE(source.analysisTickets.size(), 1);
        QCOMPARE(source.waveformTickets.size(), 2);
        const QPoint middle = seek->mapToScene({seek->width() / 2, seek->height() / 2}).toPoint();
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, middle);
        QCOMPARE(source.actions, QList<Action>{Action::Seek});
        QVERIFY(qAbs(source.values.last() - 90) <= 2);

        // A song that the source knows nothing about has no waveform, no facts and no sources.
        const QVariantMap bare{{"key", "three"}, {"title", "Trois"}, {"kind", "track"}};
        QVERIFY(QMetaObject::invokeMethod(nav, "showTrack", Q_ARG(QVariant, bare)));
        QTRY_COMPARE(source.waveformTickets.size(), 3);
        emit source.analysisFound(source.analysisTickets.last(), {});
        emit source.waveformFound(source.waveformTickets.last(), {});
        const auto shown = [window](const char *name) {
            auto item = window->findChild<QQuickItem *>(name);
            return item && item->isVisible();
        };
        QTRY_VERIFY(!shown("songWave"));
        QVERIFY(!shown("songEditions") && !shown("songAlbums") && !shown("songAlbum"));
        QVERIFY(!shown("songYear") && !shown("songLength") && !shown("trackShare"));
        QCOMPARE(rows().size(), 0);
        QVERIFY(QMetaObject::invokeMethod(nav, "back", Q_ARG(QVariant, false)));

        // The queue may know the song of the page by another key.
        const auto current = [window] {
            auto page = window->findChild<QQuickItem *>("trackDetail");
            return page && page->property("current").toBool();
        };
        QTRY_VERIFY(current());
        auto elsewhere = playing("library-two", 180, 10);
        emit source.timeline(elsewhere);
        QTRY_VERIFY(!current());
        elsewhere.current.aliases = {"two"};
        emit source.timeline(elsewhere);
        QTRY_VERIFY(current());

        // Leaving the page releases its subject.
        QVERIFY(QMetaObject::invokeMethod(nav, "back", Q_ARG(QVariant, false)));
        QTRY_VERIFY(!window->findChild<QQuickItem *>("trackDetail"));
        QTRY_VERIFY(ui.trackAnalysis.subject().isEmpty());
    }
};
QTEST_MAIN(AnalysisUiTest)
#include "analysis_ui.moc"
