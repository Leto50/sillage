#include "lyricsengine.h"
#include <QSignalSpy>
#include <QTest>

// All lyrics below are synthetic test text.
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
    QSet<Feature> features{Feature::Playback, Feature::Lyrics, Feature::Seeking};
    QList<std::pair<int, QString>> requests;
    QList<std::pair<Action, int>> actions;
    Identity identity() const override { return {"lyrics", "Lyrics", {}, {}}; }
    QSet<Feature> capabilities() const override { return features; }
    ProviderSession &sessionState() override { return session; }
    void browse(int, Section, QString, QString, int, Sorting) override {}
    void select(QString) override {}
    void play(QString, QString, bool) override {}
    void enqueue(QString, bool) override {}
    void control(Action action, int value) override { actions.append({action, value}); }
    void requestLyrics(int ticket, QString key) override { requests.append({ticket, key}); }
    void answer(const QString &lrc, qint64 duration = 0) {
        auto lyrics = LyricsFormat::fromLrc(lrc, duration);
        lyrics.source = "Test";
        emit lyricsFound(requests.last().first, lyrics);
    }
    void track(const QString &key, double position, Transport state = Transport::Playing,
               int duration = 200) {
        Timeline t;
        t.state = state;
        t.position = position;
        t.current = {key, "Song", "Artist", "", "track", duration};
        emit timeline(t);
    }
};

QStringList texts(const Lyrics &lyrics) {
    QStringList result;
    for (const auto &line : lyrics.lines)
        result.append(line.text);
    return result;
}
QList<qint64> starts(const Lyrics &lyrics) {
    QList<qint64> result;
    for (const auto &line : lyrics.lines)
        result.append(line.start);
    return result;
}

const QString song = "[00:01.00]one\n[00:03.00]two\n[00:05.00]three\n[00:07.00]four\n";
} // namespace

class LyricsTest : public QObject {
    Q_OBJECT
  private slots:
    void timestamps() {
        const auto lyrics = LyricsFormat::fromLrc(
            u"\uFEFF[ar:Someone]\r\n[ti:Title]\r\n[00:01]a\r\n[00:02.5]b\r[01:03.25]c\n"
            "[1:04:50]d\n[100:00.123]e");
        QCOMPARE(lyrics.timing, LyricsTiming::Line);
        QCOMPARE(texts(lyrics), (QStringList{"a", "b", "c", "d", "e"}));
        QCOMPARE(starts(lyrics), (QList<qint64>{1000, 2500, 63250, 64500, 6000123}));
        QCOMPARE(lyrics.precision, 1);
        QCOMPARE(lyrics.lines[0].end, 2500);
        QCOMPARE(lyrics.lines.last().end, -1);
        QCOMPARE(LyricsFormat::fromLrc(u"[00:01.00]a\n[00:02.00]b").precision, 10);
        QCOMPARE(LyricsFormat::fromLrc(u"[00:01]a\n[00:02]b").precision, 1000);
        // Seconds past 59 are not a timestamp.
        QCOMPARE(LyricsFormat::fromLrc(u"[00:75.00]a").timing, LyricsTiming::None);
    }
    void metadata() {
        const auto lyrics =
            LyricsFormat::fromLrc(u"[la:fr]\n[offset:+500]\n[#note]\n[00:01.00]a\n[00:00.20]b");
        QCOMPARE(lyrics.language, "fr");
        // A positive offset shows lyrics sooner and never before the start.
        QCOMPARE(starts(lyrics), (QList<qint64>{0, 500}));
        QCOMPARE(texts(lyrics), (QStringList{"b", "a"}));
        QCOMPARE(starts(LyricsFormat::fromLrc(u"[offset:-250]\n[00:01.00]a")), QList<qint64>{1250});
    }
    void plain() {
        const auto lyrics =
            LyricsFormat::fromPlain(u"\n\nFirst line\r\nSecond line\n\n\n\nNext stanza\n\n");
        QCOMPARE(lyrics.timing, LyricsTiming::None);
        QCOMPARE(texts(lyrics), (QStringList{"First line", "Second line", "", "Next stanza"}));
        QCOMPARE(lyrics.lines[2].gap(), false);
        // Mostly untimed text is plain, even when it mentions a time.
        const auto mixed = LyricsFormat::fromLrc(u"[ar:Someone]\nIntro\nVerse [2:30]\n[00:01.00]x");
        QCOMPARE(mixed.timing, LyricsTiming::None);
        QCOMPARE(texts(mixed), (QStringList{"Intro", "Verse [2:30]", "[00:01.00]x"}));
        QVERIFY(LyricsFormat::fromLrc(u"").empty());
        QVERIFY(LyricsFormat::fromLrc(u"[ar:Only tags]\n[ti:Nothing]").empty());
        QVERIFY(LyricsFormat::fromLrc(u"[00:01.00]\n[00:02.00]").empty());
    }
    void repeatedAndDuplicate() {
        const auto lyrics = LyricsFormat::fromLrc(
            u"[00:10.00][00:30.00]chorus\n[00:20.00]verse\n[00:20.00]verse\n[00:20.00]echo\n"
            "untimed after verse");
        QCOMPARE(texts(lyrics),
                 (QStringList{"chorus", "verse", "echo", "untimed after verse", "chorus"}));
        QCOMPARE(starts(lyrics), (QList<qint64>{10000, 20000, 20000, 20000, 30000}));
        // Lines that start together end together.
        QCOMPARE(lyrics.lines[1].end, 30000);
        QCOMPARE(lyrics.lines[2].end, 30000);
    }
    void gaps() {
        const auto lyrics = LyricsFormat::fromLrc(
            u"[00:00.00]\n[00:05.00]sung\n[00:09.00]\n[00:10.00]\n[00:20.00]again\n[00:25.00]",
            30000);
        QCOMPARE(texts(lyrics), (QStringList{"", "sung", "", "again", ""}));
        QVERIFY(lyrics.lines[0].gap() && lyrics.lines[2].gap() && lyrics.lines[4].gap());
        QCOMPARE(lyrics.lines[1].end, 9000);
        QCOMPARE(lyrics.lines[2].end, 20000);
        QCOMPARE(lyrics.lines[4].end, 30000);
        QCOMPARE(lyrics.lines[4].view()["gap"].toBool(), true);
    }
    void wordTiming() {
        const auto lyrics = LyricsFormat::fromLrc(
            u"[00:10.00] v2: <00:10.00>Hel<00:10.40>lo <00:11.00>world<00:11.50>\n"
            "[bg: <00:10.80>(ooh)<00:11.20>]\n"
            "[00:12.00]lead <00:12.50>tail\n"
            "[00:14.00]plain line");
        QCOMPARE(lyrics.timing, LyricsTiming::Word);
        QCOMPARE(lyrics.precision, 10);
        QCOMPARE(texts(lyrics), (QStringList{"Hello world", "(ooh)", "lead tail", "plain line"}));
        const auto &first = lyrics.lines[0];
        QCOMPARE(first.voice, "v2");
        QCOMPARE(first.words.size(), 3);
        QCOMPARE(first.words[0].text + first.words[1].text + first.words[2].text, "Hello world");
        QCOMPARE(first.words[1].start, 10400);
        QCOMPARE(first.words[1].end, 11000);
        // The closing tag ends the last word.
        QCOMPARE(first.words[2].end, 11500);
        const auto &background = lyrics.lines[1];
        QVERIFY(background.secondary);
        QCOMPARE(background.start, 10800);
        QCOMPARE(background.words.first().end, 11200);
        // Background vocals do not end their lead line.
        QCOMPARE(first.end, 12000);
        const auto &lead = lyrics.lines[2];
        QCOMPARE(lead.words[0].start, 12000);
        QCOMPARE(lead.words[0].end, 12500);
        QCOMPARE(lead.words[1].end, 14000);
        // Lines without word tags keep line timing only. No word timing is invented.
        QVERIFY(lyrics.lines[3].words.isEmpty());
    }
    void unicode() {
        const QString text =
            QString::fromUtf8("[00:01.00]夜空に 星が\n[00:02.00]שלום עולם\n[00:03.00]Café ✨ 🎶\n"
                              "[00:04.00]e\u0301te\u0301\n[00:05.00]  spaced  out  ");
        const auto lyrics = LyricsFormat::fromLrc(text);
        QCOMPARE(texts(lyrics),
                 (QStringList{QString::fromUtf8("夜空に 星が"), QString::fromUtf8("שלום עולם"),
                              QString::fromUtf8("Café ✨ 🎶"), QString::fromUtf8("e\u0301te\u0301"),
                              "spaced  out"}));
    }
    void durationMatch() {
        const auto doubtful = LyricsFormat::fromLrc(u"[00:10.00]a\n[04:00.00]b", 120000);
        QCOMPARE(doubtful.timing, LyricsTiming::None);
        QVERIFY(doubtful.timingRejected);
        QCOMPARE(texts(doubtful), (QStringList{"a", "b"}));
        const auto length = LyricsFormat::fromLrc(u"[length:03:00]\n[00:10.00]a", 120000);
        QVERIFY(length.timingRejected);
        const auto close = LyricsFormat::fromLrc(u"[length:02:03]\n[02:03.00]a", 120000);
        QCOMPARE(close.timing, LyricsTiming::Line);
        QCOMPARE(close.lines[0].end, -1);
        // Plain text from the same source is preferred over discarded timings.
        const auto chosen = LyricsFormat::choose(u"[04:00.00]b", u"Plain b", 120000);
        QCOMPARE(texts(chosen), QStringList{"Plain b"});
        QVERIFY(chosen.timingRejected);
        // LRC stored in the plain field still counts as timed.
        QCOMPARE(LyricsFormat::choose(u"", u"[00:01.00]x").timing, LyricsTiming::Line);
        QVERIFY(LyricsFormat::choose(u"", u"").empty());
    }

    void requestsAndStaleAnswers() {
        Source source;
        Playback playback(source);
        LyricsEngine lyrics(playback, source);
        source.session.restore();
        source.track("a", 0);
        QCOMPARE(lyrics.status(), LyricsEngine::Status::Idle);
        QVERIFY2(source.requests.isEmpty(), "No request while no view shows lyrics");
        lyrics.setEnabled(true);
        QCOMPARE(source.requests.size(), 1);
        QCOMPARE(lyrics.status(), LyricsEngine::Status::Loading);
        const int stale = source.requests.last().first;
        source.track("b", 0);
        QCOMPARE(source.requests.size(), 2);
        emit source.lyricsFound(stale, LyricsFormat::fromLrc(song));
        QCOMPARE(lyrics.status(), LyricsEngine::Status::Loading);
        QCOMPARE(lyrics.lineModel()->count(), 0);
        source.answer("Plain words");
        QCOMPARE(lyrics.status(), LyricsEngine::Status::Plain);
        QCOMPARE(lyrics.source(), "Test");
        // Returning to a track reuses the cached answer.
        source.track("c", 0);
        source.answer("");
        QCOMPARE(lyrics.status(), LyricsEngine::Status::Unavailable);
        source.track("b", 0);
        QCOMPARE(source.requests.size(), 3);
        QCOMPARE(lyrics.status(), LyricsEngine::Status::Plain);
        // Only answers without timing are refreshed when the source reports a change.
        emit source.lyricsChanged("b");
        QCOMPARE(source.requests.size(), 4);
        source.answer(song);
        QCOMPARE(lyrics.status(), LyricsEngine::Status::Synced);
        emit source.lyricsChanged("b");
        QCOMPARE(source.requests.size(), 4);
        emit source.lyricsChanged("other");
        QCOMPARE(source.requests.size(), 4);
        // Other media kinds have no lyrics request.
        Timeline radio;
        radio.current = {"radio", "Station", "", "", "radio"};
        emit source.timeline(radio);
        QCOMPARE(source.requests.size(), 4);
        QCOMPARE(lyrics.status(), LyricsEngine::Status::Unavailable);
    }
    void sourceChanges() {
        Source source;
        Playback playback(source);
        LyricsEngine lyrics(playback, source);
        lyrics.setEnabled(true);
        source.session.restore();
        source.track("a", 0);
        const int pending = source.requests.last().first;
        source.session.drop();
        QCOMPARE(lyrics.status(), LyricsEngine::Status::Idle);
        emit source.lyricsFound(pending, LyricsFormat::fromLrc(song));
        QCOMPARE(lyrics.status(), LyricsEngine::Status::Idle);
        source.session.restore();
        source.track("a", 0);
        source.answer(song);
        QCOMPARE(lyrics.status(), LyricsEngine::Status::Synced);
        // A disconnection drops the cache, so the next session asks again.
        source.session.drop();
        source.session.restore();
        source.track("a", 0);
        QCOMPARE(lyrics.status(), LyricsEngine::Status::Loading);

        Source silent;
        silent.features.remove(Feature::Lyrics);
        Playback other(silent);
        LyricsEngine unsupported(other, silent);
        unsupported.setEnabled(true);
        silent.session.restore();
        silent.track("a", 0);
        QCOMPARE(unsupported.status(), LyricsEngine::Status::Unsupported);
        QVERIFY(silent.requests.isEmpty());
    }
    void failures() {
        Source source;
        Playback playback(source);
        LyricsEngine lyrics(playback, source);
        lyrics.retryDelay = 20;
        lyrics.setEnabled(true);
        source.session.restore();
        source.track("a", 0);
        emit source.lyricsFailed(source.requests.last().first);
        QCOMPARE(lyrics.status(), LyricsEngine::Status::Failed);
        QTRY_COMPARE(source.requests.size(), 2);
        emit source.lyricsFailed(source.requests.last().first);
        QTest::qWait(60);
        QCOMPARE(source.requests.size(), 2);
        lyrics.retry();
        QCOMPARE(source.requests.size(), 3);
        source.answer(song);
        QCOMPARE(lyrics.status(), LyricsEngine::Status::Synced);
        lyrics.retry();
        QCOMPARE(source.requests.size(), 3);
    }
    void followsTimeline() {
        Source source;
        Playback playback(source);
        LyricsEngine lyrics(playback, source);
        lyrics.setEnabled(true);
        source.session.restore();
        source.track("a", 0.5);
        source.answer(song, 200000);
        QCOMPARE(lyrics.current(), -1);
        QCOMPARE(lyrics.lineModel()->count(), 4);
        // The engine advances on its own between position reports.
        QTRY_COMPARE_WITH_TIMEOUT(lyrics.current(), 0, 1500);
        QVERIFY(lyrics.running());
        emit source.elapsed(4.5);
        QCOMPARE(lyrics.current(), 1);
        QVERIFY(lyrics.remaining() > 400 && lyrics.remaining() <= 500);
        QVERIFY(lyrics.progress() >= 0.75 && lyrics.progress() < 0.8);
        QTRY_COMPARE_WITH_TIMEOUT(lyrics.current(), 2, 1500);
        // A seek reported by the source moves both ways.
        emit source.elapsed(1.2);
        QCOMPARE(lyrics.current(), 0);
        source.track("a", 6.9, Transport::Paused);
        QCOMPARE(lyrics.current(), 2);
        QVERIFY(!lyrics.running());
        QTest::qWait(250);
        QCOMPARE(lyrics.current(), 2);
        source.track("a", 6.9, Transport::Playing);
        QTRY_COMPARE_WITH_TIMEOUT(lyrics.current(), 3, 1000);
        // The last line lasts until the end of the recording.
        QVERIFY(lyrics.remaining() > 190000);
        // Hidden views stop the timer.
        lyrics.setEnabled(false);
        emit source.elapsed(1.0);
        QCOMPARE(lyrics.current(), 3);
        lyrics.setEnabled(true);
        QCOMPARE(lyrics.current(), 0);
    }
    void groupsAndBackground() {
        Source source;
        Playback playback(source);
        LyricsEngine lyrics(playback, source);
        lyrics.setEnabled(true);
        source.session.restore();
        source.track("a", 2.2, Transport::Paused);
        source.answer("[00:01.00]lead\n[bg:<00:02.00>(echo)]\n[00:03.00]one\n[00:03.00]together");
        QCOMPARE(lyrics.current(), 0);
        QCOMPARE(lyrics.currentLast(), 1);
        emit source.elapsed(1.5);
        QCOMPARE(lyrics.currentLast(), 0);
        emit source.elapsed(3.5);
        QCOMPARE(lyrics.current(), 2);
        QCOMPARE(lyrics.currentLast(), 3);
    }
    void offsetAndSeek() {
        Source source;
        Playback playback(source);
        LyricsEngine lyrics(playback, source);
        lyrics.setEnabled(true);
        source.session.restore();
        source.track("a", 3.2, Transport::Paused);
        source.answer("[00:01.00]one\n[00:03.50]two\n[00:03.80]short\n[00:07.00]four");
        QCOMPARE(lyrics.current(), 0);
        QSignalSpy offsets(&lyrics, &LyricsEngine::offsetChanged);
        lyrics.setOffset(-500);
        QCOMPARE(lyrics.current(), 1);
        lyrics.setOffset(50000);
        QCOMPARE(lyrics.offset(), LyricsEngine::OffsetLimit);
        lyrics.setOffset(0);
        QCOMPARE(lyrics.current(), 0);
        lyrics.setOffset(-500);
        QCOMPARE(offsets.size(), 4);
        // The offset belongs to its track and returns with it.
        source.track("b", 0, Transport::Paused);
        QCOMPARE(lyrics.offset(), 0);
        source.answer(song);
        source.track("a", 3.2, Transport::Paused);
        QCOMPARE(lyrics.offset(), -500);

        // Seeks round up to whole seconds unless that would skip the line.
        lyrics.setOffset(0);
        lyrics.seekTo(1);
        lyrics.seekTo(2);
        lyrics.seekTo(0);
        lyrics.setOffset(1000);
        lyrics.seekTo(0);
        lyrics.seekTo(99);
        lyrics.seekTo(-1);
        QCOMPARE(source.actions,
                 (QList<std::pair<Action, int>>{
                     {Action::Seek, 3}, {Action::Seek, 4}, {Action::Seek, 1}, {Action::Seek, 2}}));
        QVERIFY(lyrics.canSeek());

        Source fixed;
        fixed.features.remove(Feature::Seeking);
        Playback other(fixed);
        LyricsEngine noSeek(other, fixed);
        noSeek.setEnabled(true);
        fixed.session.restore();
        fixed.track("a", 0);
        fixed.answer(song);
        QVERIFY(!noSeek.canSeek());
        noSeek.seekTo(1);
        QVERIFY(fixed.actions.isEmpty());
        // Plain lyrics never seek.
        source.track("p", 0);
        source.answer("plain");
        QVERIFY(!lyrics.canSeek());
        lyrics.seekTo(0);
        QCOMPARE(source.actions.size(), 4);
    }
    void preview() {
        Source source;
        Playback playback(source);
        LyricsEngine lyrics(playback, source);
        lyrics.setEnabled(true);
        lyrics.preview("demo", song, 60, 4);
        QCOMPARE(lyrics.status(), LyricsEngine::Status::Synced);
        QCOMPARE(lyrics.current(), 1);
        QVERIFY(!lyrics.running());
        QVERIFY(!lyrics.canSeek());
        QVERIFY(source.requests.isEmpty());
        lyrics.preview("", "", 0, 0);
        QCOMPARE(lyrics.status(), LyricsEngine::Status::Idle);
    }
};
QTEST_GUILESS_MAIN(LyricsTest)
#include "lyrics.moc"
