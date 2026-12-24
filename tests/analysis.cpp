#include "analysisengine.h"
#include "musicassistant.h"
#include <QJsonArray>
#include <QJsonDocument>
#include <QSignalSpy>
#include <QTest>
#include <QWebSocketServer>
#include <cmath>
#include <limits>

// Every envelope and tempo below is synthetic test data.
namespace {
class Session final : public ProviderSession {
  public:
    void restore() override {
        connection = Connection::Ready;
        emit changed();
    }
    void drop() {
        connection = Connection::Offline;
        emit changed();
    }
};

class Source final : public Provider {
  public:
    Session session;
    QSet<Feature> features{Feature::Playback, Feature::Analysis, Feature::Waveform};
    QList<std::pair<int, QString>> analyses, waveforms;
    Identity identity() const override { return {"analysis", "Analysis", {}, {}}; }
    QSet<Feature> capabilities() const override { return features; }
    ProviderSession &sessionState() override { return session; }
    void browse(int, Section, QString, QString, int, Sorting) override {}
    void select(QString) override {}
    void play(QString, QString, bool) override {}
    void enqueue(QString, bool) override {}
    void control(Action, int) override {}
    void requestAnalysis(int ticket, QString key) override { analyses.append({ticket, key}); }
    void requestWaveform(int ticket, QString key) override { waveforms.append({ticket, key}); }
    void track(const QString &key, int duration = 200, const QString &kind = "track") {
        Timeline t;
        t.state = Transport::Playing;
        t.current = {key, "Song", "Artist", "", kind, duration};
        emit timeline(t);
    }
};

TrackAnalysis facts(double bpm, const QString &key) {
    TrackAnalysis analysis;
    analysis.bpm = bpm;
    analysis.key = MusicalKey::parse(key);
    analysis.source = "Test";
    return analysis;
}

Waveform envelope(int bins, qint64 duration) {
    Waveform waveform;
    for (int i = 0; i < bins; ++i)
        waveform.energy.append(float(i % 10) / 10);
    waveform.duration = duration;
    waveform.source = "Test";
    return waveform;
}
} // namespace

class AnalysisTest : public QObject {
    Q_OBJECT
  private slots:
    void initTestCase() { QLocale::setDefault(QLocale::c()); }

    void musicalKey_data() {
        QTest::addColumn<QString>("text");
        QTest::addColumn<int>("tonic");
        QTest::addColumn<int>("mode");
        QTest::addColumn<QString>("spelling");
        QTest::addColumn<QString>("camelot");
        const int major = int(KeyMode::Major), minor = int(KeyMode::Minor),
                  unknown = int(KeyMode::Unknown);
        // The shapes that Music Assistant 2.10.16 builds from its key models.
        QTest::newRow("sharp minor") << "F# minor" << 6 << minor << "F♯" << "11A";
        QTest::newRow("flat major") << "Bb major" << 10 << major << "B♭" << "6B";
        QTest::newRow("capitalized") << "C# Major" << 1 << major << "C♯" << "3B";
        QTest::newRow("natural minor") << "B minor" << 11 << minor << "B" << "10A";
        QTest::newRow("shorthand") << "Am" << 9 << minor << "A" << "8A";
        QTest::newRow("unicode") << "E♭ min" << 3 << minor << "E♭" << "2A";
        QTest::newRow("enharmonic") << "Cb maj" << 11 << major << "C♭" << "1B";
        QTest::newRow("no mode") << "G" << 7 << unknown << "G" << "";
        QTest::newRow("spaces") << "  D   major " << 2 << major << "D" << "10B";
    }
    void musicalKey() {
        QFETCH(QString, text);
        QFETCH(int, tonic);
        QFETCH(int, mode);
        QFETCH(QString, spelling);
        QFETCH(QString, camelot);
        const auto key = MusicalKey::parse(text);
        QVERIFY(key);
        QCOMPARE(key->tonic, tonic);
        QCOMPARE(int(key->mode), mode);
        QCOMPARE(key->spelling, spelling);
        QCOMPARE(key->camelot(), camelot);
    }
    void invalidKeys() {
        for (const auto text : {"", "H minor", "F## minor", "C dorian", "minor", "C major 7"})
            QVERIFY2(!MusicalKey::parse(QString::fromUtf8(text)), text);
    }
    void camelotWheel() {
        // Every position once for each mode, and relative keys share a number.
        QSet<QString> seen;
        for (int tonic = 0; tonic < 12; ++tonic) {
            const MusicalKey major{tonic, KeyMode::Major, {}};
            const MusicalKey relative{(tonic + 9) % 12, KeyMode::Minor, {}};
            QCOMPARE(major.camelot().chopped(1), relative.camelot().chopped(1));
            seen << major.camelot() << relative.camelot();
            // A fifth up is one step clockwise.
            const MusicalKey fifth{(tonic + 7) % 12, KeyMode::Major, {}};
            QCOMPARE(fifth.camelot().chopped(1).toInt(),
                     major.camelot().chopped(1).toInt() % 12 + 1);
        }
        QCOMPARE(seen.size(), 24);
        QCOMPARE((MusicalKey{0, KeyMode::Major, {}}.camelot()), "8B");
        QCOMPARE((MusicalKey{9, KeyMode::Minor, {}}.camelot()), "8A");
        QVERIFY((MusicalKey{-1, KeyMode::Major, {}}.camelot()).isEmpty());
    }
    void tempo() {
        QCOMPARE(AnalysisFormat::bpm(128).value_or(-1), 128.0);
        QCOMPARE(AnalysisFormat::bpm(127.5).value_or(-1), 127.5);
        for (const auto &value :
             {QJsonValue(0), QJsonValue(-120), QJsonValue(1e6), QJsonValue("128"), QJsonValue(),
              QJsonValue(QJsonValue::Undefined),
              QJsonValue(std::numeric_limits<double>::infinity())})
            QVERIFY(!AnalysisFormat::bpm(value));
    }
    void envelopes() {
        QCOMPARE(AnalysisFormat::envelope(QJsonArray{0, 0.5, 1}), (QList<float>{0, 0.5, 1}));
        QVERIFY(!AnalysisFormat::envelope(QJsonArray{}));
        QVERIFY(!AnalysisFormat::envelope(QJsonArray{0.5}));
        QVERIFY(!AnalysisFormat::envelope(QJsonArray{0.5, 1.2}));
        QVERIFY(!AnalysisFormat::envelope(QJsonArray{0.5, -0.1}));
        QVERIFY(!AnalysisFormat::envelope(QJsonArray{0.5, "0.5"}));
        QVERIFY(!AnalysisFormat::envelope(QJsonArray{0.5, QJsonValue()}));
        QVERIFY(!AnalysisFormat::envelope(QJsonValue()));
        QVERIFY(!AnalysisFormat::envelope(QJsonObject{{"rms", QJsonArray{0.5, 0.5}}}));
        QJsonArray large;
        for (int i = 0; i <= AnalysisFormat::MaxBins; ++i)
            large.append(0.5);
        QVERIFY(!AnalysisFormat::envelope(large));
    }
    void peaksAndAlignment() {
        Waveform waveform;
        waveform.energy = {0.1f, 0.9f, 0.2f, 0.3f, 0.8f, 0.0f};
        QCOMPARE(waveform.peaks(3), (QList<float>{0.9f, 0.3f, 0.8f}));
        QCOMPARE(waveform.peaks(1), QList<float>{0.9f});
        QCOMPARE(waveform.peaks(12).size(), 12);
        QVERIFY(waveform.peaks(0).isEmpty());
        waveform.duration = 200000;
        QVERIFY(AnalysisFormat::aligned(waveform, 200));
        QVERIFY(AnalysisFormat::aligned(waveform, 202));
        QVERIFY(!AnalysisFormat::aligned(waveform, 205));
        QVERIFY(!AnalysisFormat::aligned(waveform, 0));
        waveform.duration = 0;
        QVERIFY(AnalysisFormat::aligned(waveform, 90));
        QVERIFY(!AnalysisFormat::aligned(Waveform{}, 90));
    }

    void requestsOnlyWhatIsShown() {
        Source source;
        Playback playback(source);
        AnalysisEngine engine(playback, source);
        source.session.restore();
        source.track("one");
        QVERIFY(source.analyses.isEmpty() && source.waveforms.isEmpty());
        QCOMPARE(engine.status(), AnalysisEngine::Status::Idle);

        // Tempo and key never fetch the envelope that only the waveform bar needs.
        engine.setDetailsEnabled(true);
        QCOMPARE(source.analyses.size(), 1);
        QVERIFY(source.waveforms.isEmpty());
        QCOMPARE(engine.status(), AnalysisEngine::Status::Loading);
        emit source.analysisFound(source.analyses.last().first, facts(127.5, "F# minor"));
        QCOMPARE(engine.status(), AnalysisEngine::Status::Ready);
        QCOMPARE(engine.bpm(), QVariant(127.5));
        QCOMPARE(engine.tempo(), "127.5");
        QCOMPARE(engine.keyName(), "F♯ minor");
        QCOMPARE(engine.camelot(), "11A");
        QCOMPARE(engine.source(), "Test");

        engine.setWaveformEnabled(true);
        QCOMPARE(source.waveforms.size(), 1);
        emit source.waveformFound(source.waveforms.last().first, envelope(1800, 200000));
        QCOMPARE(engine.waveformStatus(), AnalysisEngine::Status::Ready);
        QCOMPARE(engine.peaks(100).size(), 100);
        QCOMPARE(float(engine.peaks(100).first().toDouble()), 0.9f);

        // Enabling again or toggling views does not repeat requests.
        engine.setDetailsEnabled(false);
        engine.setDetailsEnabled(true);
        engine.setWaveformEnabled(false);
        engine.setWaveformEnabled(true);
        QCOMPARE(source.analyses.size(), 1);
        QCOMPARE(source.waveforms.size(), 1);
    }
    void ignoresStaleAnswersAndCaches() {
        Source source;
        Playback playback(source);
        AnalysisEngine engine(playback, source);
        source.session.restore();
        engine.setDetailsEnabled(true);
        engine.setWaveformEnabled(true);
        source.track("one");
        const int oldFacts = source.analyses.last().first;
        const int oldWave = source.waveforms.last().first;
        source.track("two", 180);
        QCOMPARE(source.analyses.last().second, "two");
        emit source.analysisFound(oldFacts, facts(90, "C major"));
        emit source.waveformFound(oldWave, envelope(1800, 200000));
        QCOMPARE(engine.status(), AnalysisEngine::Status::Loading);
        QCOMPARE(engine.waveformStatus(), AnalysisEngine::Status::Loading);
        QVERIFY(engine.bpm().isNull());

        emit source.analysisFound(source.analyses.last().first, facts(140, "A minor"));
        emit source.waveformFound(source.waveforms.last().first, envelope(1800, 180000));
        QCOMPARE(engine.tempo(), "140");
        QCOMPARE(engine.waveformStatus(), AnalysisEngine::Status::Ready);

        // A late answer is kept for its own track, so returning to it uses the cache.
        const auto requests = source.analyses.size();
        source.track("one");
        QCOMPARE(source.analyses.size(), requests);
        QCOMPARE(engine.tempo(), "90");
        QCOMPARE(engine.waveformStatus(), AnalysisEngine::Status::Ready);

        source.track("three");
        emit source.analysisFound(source.analyses.last().first, {});
        QCOMPARE(engine.status(), AnalysisEngine::Status::Unavailable);
        QVERIFY(engine.bpm().isNull() && engine.keyName().isEmpty());
        source.track("two", 180);
        QCOMPARE(source.analyses.size(), requests + 1);
        QCOMPARE(engine.keyName(), "A minor");
        QCOMPARE(engine.waveformStatus(), AnalysisEngine::Status::Ready);

        // An empty answer is asked again when its track returns: it may be analyzed by then.
        source.track("three");
        QCOMPARE(source.analyses.size(), requests + 2);

        // Disconnection forgets everything.
        source.session.drop();
        source.session.restore();
        source.track("two", 180);
        QCOMPARE(engine.status(), AnalysisEngine::Status::Loading);
    }
    void forgetsLateFailuresOfTracksLeft() {
        Source source;
        Playback playback(source);
        AnalysisEngine engine(playback, source);
        source.session.restore();
        engine.setDetailsEnabled(true);
        engine.setWaveformEnabled(true);
        source.track("one");
        const int factsTicket = source.analyses.last().first;
        const int waveTicket = source.waveforms.last().first;
        source.track("two", 180);
        // Answers that arrive once nothing shows "one" any more are not kept against it.
        emit source.analysisFailed(factsTicket);
        emit source.waveformFound(waveTicket, {});
        source.track("one");
        QCOMPARE(source.analyses.last().second, "one");
        QCOMPARE(source.analyses.size(), 3);
        QCOMPARE(source.waveforms.size(), 3);
        QCOMPARE(engine.status(), AnalysisEngine::Status::Loading);
    }
    void gatesUnsupportedAndUnalignedData() {
        Source source;
        source.features = {Feature::Playback};
        Playback playback(source);
        AnalysisEngine engine(playback, source);
        source.session.restore();
        engine.setDetailsEnabled(true);
        engine.setWaveformEnabled(true);
        source.track("one");
        QCOMPARE(engine.status(), AnalysisEngine::Status::Unsupported);
        QCOMPARE(engine.waveformStatus(), AnalysisEngine::Status::Unsupported);
        QVERIFY(source.analyses.isEmpty() && source.waveforms.isEmpty());

        Source full;
        Playback fullPlayback(full);
        AnalysisEngine analysis(fullPlayback, full);
        full.session.restore();
        analysis.setDetailsEnabled(true);
        analysis.setWaveformEnabled(true);
        full.track("stream", 0, "radio");
        QCOMPARE(analysis.status(), AnalysisEngine::Status::Unavailable);
        QVERIFY(full.analyses.isEmpty() && full.waveforms.isEmpty());

        // An envelope of another length belongs to another edition and is not drawn.
        full.track("edit", 200);
        emit full.waveformFound(full.waveforms.last().first, envelope(1800, 240000));
        QCOMPARE(analysis.waveformStatus(), AnalysisEngine::Status::Unavailable);
        QVERIFY(analysis.peaks(10).isEmpty());
        // A late duration that matches makes it usable without another request.
        full.track("edit", 240);
        QCOMPARE(analysis.waveformStatus(), AnalysisEngine::Status::Ready);
        QCOMPARE(full.waveforms.size(), 1);

        full.track("broken");
        emit full.waveformFailed(full.waveforms.last().first);
        emit full.analysisFailed(full.analyses.last().first);
        QCOMPARE(analysis.waveformStatus(), AnalysisEngine::Status::Failed);
        QCOMPARE(analysis.status(), AnalysisEngine::Status::Failed);
        // No automatic retry. Showing a view again asks once more.
        QCOMPARE(full.waveforms.size(), 2);
        analysis.setWaveformEnabled(false);
        analysis.setWaveformEnabled(true);
        QCOMPARE(full.waveforms.size(), 3);
    }
    void demoPreview() {
        Source source;
        Playback playback(source);
        AnalysisEngine engine(playback, source);
        engine.preview("demo", {0.2, 0.8, 0.4}, 180, 96.5, "Bb major", "Synthetic");
        QCOMPARE(engine.tempo(), "96.5");
        QCOMPARE(engine.camelot(), "6B");
        QCOMPARE(engine.waveformStatus(), AnalysisEngine::Status::Ready);
        QCOMPARE(engine.waveformSource(), "Synthetic");
        engine.preview("demo", {0.2, 1.5}, 180, 0, "", "Synthetic");
        QCOMPARE(engine.status(), AnalysisEngine::Status::Unavailable);
        QCOMPARE(engine.waveformStatus(), AnalysisEngine::Status::Unavailable);
        QVERIFY(source.analyses.isEmpty() && source.waveforms.isEmpty());
    }

    void musicAssistantProtocol() {
        QWebSocketServer server("analysis", QWebSocketServer::NonSecureMode);
        QVERIFY(server.listen(QHostAddress::LocalHost));
        MusicAssistant ma;
        Playback playback(ma);
        QVERIFY(playback.supports(Feature::Analysis) && playback.supports(Feature::Waveform));
        const auto mapping = [](const QString &domain, const QString &instance, const QString &id,
                                bool available = true) {
            return QJsonObject{{"item_id", id},
                               {"provider_domain", domain},
                               {"provider_instance", instance},
                               {"available", available}};
        };
        const auto withFormat = [](QJsonObject mapping, const QString &type, int rate, int depth,
                                   int bitRate) {
            mapping["audio_format"] = QJsonObject{{"content_type", type},
                                                  {"sample_rate", rate},
                                                  {"bit_depth", depth},
                                                  {"bit_rate", bitRate}};
            return mapping;
        };
        // Shapes from Music Assistant 2.10.16: audio_metadata is an object or null.
        QHash<QString, QJsonObject> tracks{
            {"library://track/1",
             {{"uri", "library://track/1"},
              {"media_type", "track"},
              {"duration", 200},
              {"audio_metadata",
               QJsonObject{{"bpm", 127.5}, {"musical_key", "F# minor"}, {"loudness", -9}}},
              {"provider_mappings",
               QJsonArray{
                   withFormat(mapping("spotify", "spotify", "sp1"), "ogg", 44100, 16, 320),
                   withFormat(mapping("filesystem_local", "filesystem_local--abc", "files/1.flac"),
                              "flac", 96000, 24, 0),
                   withFormat(mapping("tidal", "tidal--x", "t1", false), "flac", 44100, 16, 0),
                   mapping("my_cloud", "my_cloud--1", "c1")}}}},
            {"library://track/2",
             {{"uri", "library://track/2"},
              {"media_type", "track"},
              {"duration", 180},
              {"audio_metadata", QJsonValue()},
              {"provider_mappings", QJsonArray{mapping("spotify", "spotify", "sp2")}}}},
            {"library://track/3",
             {{"uri", "library://track/3"},
              {"media_type", "track"},
              {"duration", 180},
              {"audio_metadata", QJsonObject{{"bpm", 0}, {"musical_key", "C dorian"}}},
              {"provider_mappings", QJsonArray{mapping("a", "a", "1"), mapping("b", "b", "2"),
                                               mapping("c", "c", "3"), mapping("d", "d", "4")}}}},
            {"library://track/5",
             {{"uri", "library://track/5"},
              {"media_type", "track"},
              {"duration", 60},
              {"provider_mappings", QJsonArray{mapping("c", "c", "3"), mapping("d", "d", "4")}}}},
            {"library://track/6",
             {{"uri", "library://track/6"},
              {"media_type", "track"},
              {"duration", 60},
              {"provider_mappings", QJsonArray{mapping("c", "c", "3")}}}}};
        auto song = tracks["library://track/1"];
        song["version"] = "Live";
        song["metadata"] = QJsonObject{{"release_date", "2024-07-05T00:00:00+00:00"}};
        song["external_ids"] = QJsonArray{QJsonArray{"isrc", "JPABC2402981"},
                                          QJsonArray{"isrc", "JPABC2402980"},
                                          QJsonArray{"barcode", "1"},
                                          QJsonArray{"musicbrainz_recordingid", "recording"}};
        tracks["library://track/1"] = song;
        tracks["library://artist/1"] =
            QJsonObject{{"uri", "library://artist/1"}, {"media_type", "artist"}, {"name", "A"}};
        QStringList reads, waves, albumReads;
        QJsonArray energy;
        for (int i = 0; i < 1800; ++i)
            energy.append(double(i % 100) / 100);
        QWebSocket *socket = nullptr;
        connect(&server, &QWebSocketServer::newConnection, this, [&] {
            socket = server.nextPendingConnection();
            socket->setParent(&server);
            socket->sendTextMessage(QJsonDocument(QJsonObject{{"schema_version", 65}}).toJson());
            connect(socket, &QWebSocket::textMessageReceived, socket, [&](QString message) {
                const auto request = QJsonDocument::fromJson(message.toUtf8()).object();
                const auto cmd = request["command"].toString();
                const auto args = request["args"].toObject();
                QJsonObject response{{"message_id", request["message_id"]}};
                if (cmd == "auth") {
                    response["result"] = QJsonObject{{"user", QJsonObject{{"role", "user"}}}};
                } else if (cmd == "music/item_by_uri") {
                    const auto uri = args["uri"].toString();
                    reads.append(uri);
                    if (tracks.contains(uri)) {
                        response["result"] = tracks[uri];
                    } else {
                        response["error_code"] = 1;
                        response["details"] = "Not found";
                    }
                } else if (cmd == "music/tracks/track_albums") {
                    albumReads.append(args["provider_instance_id_or_domain"].toString() + "/" +
                                      args["item_id"].toString());
                    response["result"] = QJsonArray{QJsonObject{{"uri", "library://album/9"},
                                                                {"media_type", "album"},
                                                                {"name", "Record"}}};
                } else if (cmd == "audio_analysis/wave_form") {
                    const auto id = args["item_id"].toString();
                    waves.append(args["provider_instance_id_or_domain"].toString() + "/" + id);
                    if (id == "files/1.flac" || id == "4")
                        response["result"] = energy;
                    else if (id == "2")
                        response["result"] = QJsonArray{0.5, 2.0};
                    else if (id == "3") {
                        response["error_code"] = 1;
                        response["details"] = "Unknown command";
                    } else
                        response["result"] = QJsonValue();
                } else {
                    response["result"] = QJsonArray{};
                }
                socket->sendTextMessage(QJsonDocument(response).toJson());
            });
        });
        QSignalSpy found(&ma, &Provider::analysisFound), failed(&ma, &Provider::analysisFailed),
            shapes(&ma, &Provider::waveformFound), shapeFailed(&ma, &Provider::waveformFailed),
            failure(&playback, &Playback::failure);
        ma.session.open(QUrl("http://127.0.0.1:" + QString::number(server.serverPort())), "secret");
        QTRY_VERIFY(ma.session.online);
        const auto analysis = [&](int ticket) {
            for (const auto &args : std::as_const(found))
                if (args[0].toInt() == ticket)
                    return args[1].value<TrackAnalysis>();
            return TrackAnalysis{};
        };
        const auto waveform = [&](int ticket) {
            for (const auto &args : std::as_const(shapes))
                if (args[0].toInt() == ticket)
                    return args[1].value<Waveform>();
            return Waveform{};
        };

        // Concurrent reads of one track share a single request.
        ma.requestAnalysis(1, "library://track/1");
        ma.requestWaveform(2, "library://track/1");
        QTRY_COMPARE(found.size(), 1);
        QTRY_COMPARE(shapes.size(), 1);
        QCOMPARE(reads, QStringList{"library://track/1"});
        const auto first = analysis(1);
        QVERIFY(first.bpm && first.key);
        QCOMPARE(*first.bpm, 127.5);
        QCOMPARE(first.key->tonic, 6);
        QCOMPARE(first.key->mode, KeyMode::Minor);
        QCOMPARE(first.source, "Music Assistant");
        QCOMPARE(first.extra.value("loudness").toDouble(), -9.0);
        // The available local file comes first. The library ID is never sent.
        QCOMPARE(waves, QStringList{"filesystem_local--abc/files/1.flac"});
        const auto shape = waveform(2);
        QCOMPARE(shape.energy.size(), 1800);
        QCOMPARE(shape.duration, 200000LL);
        QCOMPARE(shape.edition, "filesystem_local--abc://track/files/1.flac");

        // Null metadata and a null envelope mean an unanalyzed track.
        ma.requestAnalysis(3, "library://track/2");
        ma.requestWaveform(4, "library://track/2");
        QTRY_COMPARE(found.size(), 2);
        QTRY_COMPARE(shapes.size(), 2);
        QVERIFY(analysis(3).empty() && analysis(3).source.isEmpty());
        QVERIFY(waveform(4).empty());

        // Invalid values are not shown but stay available as received. At most three mappings
        // are tried, and an invalid envelope moves on to the next one.
        ma.requestAnalysis(5, "library://track/3");
        QTRY_COMPARE(found.size(), 3);
        QVERIFY(analysis(5).empty());
        QCOMPARE(analysis(5).extra.value("musical_key"), QVariant("C dorian"));
        waves.clear();
        ma.requestWaveform(6, "library://track/3");
        QTRY_COMPARE(shapes.size(), 3);
        QCOMPARE(waves, (QStringList{"a/1", "b/2", "c/3"}));
        // The server answered "not analyzed" for some mappings, so this is no failure.
        QVERIFY(waveform(6).empty());
        QVERIFY(shapeFailed.isEmpty());

        // A rejected mapping does not stop the search: the next one may have an envelope.
        waves.clear();
        ma.requestWaveform(11, "library://track/5");
        QTRY_COMPARE(shapes.size(), 4);
        QCOMPARE(waves, (QStringList{"c/3", "d/4"}));
        QCOMPARE(waveform(11).energy.size(), 1800);

        // Rejections from every mapping are a failure.
        ma.requestWaveform(12, "library://track/6");
        QTRY_COMPARE(shapeFailed.size(), 1);
        QCOMPARE(shapeFailed.first()[0].toInt(), 12);

        // Non-tracks are answered without a request, and a failed read is a failure.
        const auto readCount = reads.size();
        ma.requestAnalysis(7, "library://radio/1");
        ma.requestWaveform(8, "library://album/1");
        QCOMPARE(found.size(), 4);
        QCOMPARE(shapes.size(), 5);
        QCOMPARE(reads.size(), readCount);
        ma.requestAnalysis(9, "library://track/404");
        QTRY_COMPARE(failed.size(), 1);
        // Only the failed catalog read is reported; the rejected envelope stays silent.
        QTRY_COMPARE(failure.size(), 1);

        // Track details list playable editions, available first and then by quality. Music
        // Assistant gives lossy formats a default sample rate, which is not shown.
        QSignalSpy resolved(&ma, &Provider::mediaResolved);
        ma.resolveMedia("library://track/1", true);
        QTRY_COMPARE(resolved.size(), 1);
        const auto editions = resolved.first()[0].value<Media>().sources;
        QCOMPARE(editions.size(), 4);
        QCOMPARE(editions[0].provider, "Local files");
        QVERIFY(editions[0].lossless && editions[0].available && editions[0].local);
        QCOMPARE(editions[0].sampleRate, 96000);
        QCOMPARE(editions[0].bitDepth, 24);
        QCOMPARE(editions[1].provider, "Spotify");
        QCOMPARE(editions[1].format, "ogg");
        QVERIFY(!editions[1].lossless && !editions[1].local);
        QCOMPARE(editions[1].sampleRate, 0);
        QCOMPARE(editions[1].bitRate, 320);
        QCOMPARE(editions[2].provider, "My cloud");
        QVERIFY(editions[2].format.isEmpty());
        QCOMPARE(editions[3].provider, "Tidal");
        QVERIFY(!editions[3].available);

        // The song page also needs the release date and the identifiers of the recording.
        const auto described = resolved.first()[0].value<Media>();
        QCOMPARE(described.releaseDate, "2024-07-05");
        QCOMPARE(described.version, "Live");
        QCOMPARE(described.recordingId, "recording");
        QCOMPARE(described.isrcs, (QStringList{"JPABC2402980", "JPABC2402981"}));
        ma.resolveMedia("library://artist/1", true);
        QTRY_COMPARE(resolved.size(), 2);
        QCOMPARE(resolved.last()[0].value<Media>().kind, "artist");
        QSignalSpy rows(&ma, &Provider::results);
        ma.browse(20, Section::Detail, "", "library://track/1", 0);
        QTRY_COMPARE(rows.size(), 1);
        QCOMPARE(albumReads, QStringList{"library/1"});
        QCOMPARE(rows.first()[1].value<QList<Media>>().value(0).kind, "album");

        // Requests pending at disconnection fail instead of waiting forever.
        ma.requestWaveform(10, "library://track/1");
        ma.session.close();
        QTRY_VERIFY(shapeFailed.size() == 2 || shapes.size() == 6);
    }

    // Reads an analyzed track of an isolated server. Set SILLAGE_TEST_URL, the token on standard
    // input, and SILLAGE_TEST_ANALYZED_TRACK to a track URI that the server has analyzed.
    void liveAnalysis() {
        const auto uri = qEnvironmentVariable("SILLAGE_TEST_ANALYZED_TRACK");
        if (uri.isEmpty())
            QSKIP("Isolated Music Assistant server with an analyzed track required");
        MusicAssistant ma;
        QFile token;
        QVERIFY(token.open(stdin, QIODevice::ReadOnly));
        ma.session.open(QUrl(qEnvironmentVariable("SILLAGE_TEST_URL")),
                        QString::fromUtf8(token.readAll()).trimmed());
        QTRY_VERIFY(ma.session.online);
        QSignalSpy found(&ma, &Provider::analysisFound), shapes(&ma, &Provider::waveformFound);
        ma.requestAnalysis(1, uri);
        ma.requestWaveform(2, uri);
        QTRY_COMPARE_WITH_TIMEOUT(found.size(), 1, 10000);
        QTRY_COMPARE_WITH_TIMEOUT(shapes.size(), 1, 10000);
        const auto analysis = found.first()[1].value<TrackAnalysis>();
        const auto waveform = shapes.first()[1].value<Waveform>();
        qInfo().noquote() << "bpm" << (analysis.bpm ? QString::number(*analysis.bpm) : "none")
                          << "key" << (analysis.key ? analysis.key->spelling : "none") << "camelot"
                          << (analysis.key ? analysis.key->camelot() : "") << "bins"
                          << waveform.energy.size() << "duration" << waveform.duration << "edition"
                          << waveform.edition;
        QVERIFY(!analysis.empty());
        QCOMPARE(waveform.energy.size(), 1800);
        QVERIFY(waveform.duration > 0);
    }
};
QTEST_GUILESS_MAIN(AnalysisTest)
#include "analysis.moc"
