#pragma once
#include "catalog.h"
#include "playback.h"
#include <QCache>
#include <QElapsedTimer>
#include <QTimer>

// One lyrics state for every view. It loads lyrics for the current track while a view is
// enabled and follows the playback timeline without a clock of its own.
class LyricsEngine : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool enabled READ enabled WRITE setEnabled NOTIFY enabledChanged)
    Q_PROPERTY(Status status READ status NOTIFY changed)
    Q_PROPERTY(Catalog *lines READ lineModel CONSTANT)
    Q_PROPERTY(bool wordTimed READ wordTimed NOTIFY changed)
    Q_PROPERTY(QString source READ source NOTIFY changed)
    Q_PROPERTY(QString language READ language NOTIFY changed)
    Q_PROPERTY(int precision READ precision NOTIFY changed)
    Q_PROPERTY(bool timingRejected READ timingRejected NOTIFY changed)
    Q_PROPERTY(bool canSeek READ canSeek NOTIFY changed)
    Q_PROPERTY(int offset READ offset WRITE setOffset NOTIFY offsetChanged)
    Q_PROPERTY(int current READ current NOTIFY progressed)
    Q_PROPERTY(int currentLast READ currentLast NOTIFY progressed)
    Q_PROPERTY(double progress READ progress NOTIFY progressed)
    Q_PROPERTY(int remaining READ remaining NOTIFY progressed)
    Q_PROPERTY(bool running READ running NOTIFY progressed)
  public:
    enum class Status { Idle, Loading, Unsupported, Unavailable, Plain, Synced, Failed };
    Q_ENUM(Status)
    static constexpr int OffsetLimit = 10000;
    // Delay before the single automatic retry after a failed request.
    int retryDelay = 10000;

    LyricsEngine(Playback &playback, Provider &provider);
    bool enabled() const { return isEnabled; }
    void setEnabled(bool value);
    Status status() const { return state; }
    Catalog *lineModel() { return &model; }
    bool wordTimed() const { return text.timing == LyricsTiming::Word; }
    QString source() const { return text.source; }
    QString language() const { return text.language; }
    int precision() const { return text.precision; }
    bool timingRejected() const { return text.timingRejected; }
    bool canSeek() const;
    // Milliseconds added to every lyric time for the current track. Positive values delay lyrics.
    int offset() const { return shift; }
    void setOffset(int value);
    // First and last line sung at the estimated position, or -1 before the first line.
    int current() const { return first; }
    int currentLast() const { return last; }
    // Fraction of the current line already sung, measured when the position was last observed.
    double progress() const { return fraction; }
    // Milliseconds from that observation to the end of the current line, or -1 when unknown.
    int remaining() const { return left; }
    bool running() const { return moving; }
    const Lyrics &document() const { return text; }

    // Current position on the lyrics timeline, including the per-track offset.
    Q_INVOKABLE qint64 timeMs() const { return position() - shift; }
    Q_INVOKABLE void seekTo(int line);
    Q_INVOKABLE void retry();
    // Demo mode has no provider. It shows fixed text at a fixed position.
    Q_INVOKABLE void preview(QString key, QString lrc, int durationSeconds, int positionSeconds);
    // Re-evaluates the active line from the playback timeline.
    void sync();

  signals:
    void enabledChanged();
    void changed();
    void offsetChanged();
    void progressed();

  private:
    Playback &playback;
    Provider &provider;
    const bool supported;
    struct Entry {
        Lyrics text;
        int offset = 0;
    };
    // Lyrics and offsets for recent tracks. Failures are not cached.
    QCache<QString, Entry> cache{24};
    Catalog model;
    Lyrics text;
    QString key, previewKey;
    Status state = Status::Idle;
    int ticket = 0, pending = -1, retries = 0, shift = 0;
    int first = -1, last = -1, left = -1;
    double fraction = 0;
    bool isEnabled = false, moving = false, seekable = false;
    qint64 previewMs = -1, anchor = 0;
    QElapsedTimer anchorClock;
    QList<qint64> starts;
    QTimer boundary, retryTimer;
    void follow();
    void load();
    void apply(const Lyrics &lyrics, Status status);
    void update(bool force);
    qint64 position() const;
    static Status statusFor(const Lyrics &lyrics);
};
