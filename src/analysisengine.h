#pragma once
#include "playback.h"
#include <QCache>
#include <QSet>
#include <memory>

// Requests and caches analysis per track for every view of one source. A track is asked once at
// a time, whichever views show it, and answers stay cached for the views that come back to it.
class AnalysisStore : public QObject {
    Q_OBJECT
  public:
    enum class Kind { Details, Waveform };
    AnalysisStore(Playback &playback, Provider &provider);
    bool supports(Kind kind) const { return kind == Kind::Details ? analysisOn : waveformOn; }
    const TrackAnalysis *analysis(const QString &key) const { return analyses.object(key); }
    const Waveform *waveform(const QString &key) const { return waveforms.object(key); }
    bool pending(Kind kind, const QString &key) const;
    bool failed(Kind kind, const QString &key) const;
    // Sends a request unless one is answered, failed or in flight. Returns false when offline.
    bool request(Kind kind, const QString &key);
    // Forgets a failure so that the next request is sent.
    void retry(Kind kind, const QString &key);
    // Views hold the tracks they show. Empty answers and failures of a track that no view holds
    // are forgotten, so a track analyzed in the meantime is asked again when it is shown again.
    void hold(const QString &key);
    void release(const QString &key);
    bool online() const { return playback.online(); }

  signals:
    // An answer, a failure or a reset concerns this track.
    void updated(QString key);
    void reset();

  private:
    Playback &playback;
    Provider &provider;
    const bool analysisOn, waveformOn;
    QCache<QString, TrackAnalysis> analyses{64};
    QCache<QString, Waveform> waveforms{12};
    QHash<int, QString> pendingDetails, pendingWaveforms;
    QSet<QString> detailFailures, waveformFailures;
    QHash<QString, int> holders;
    int serial = 0;
};

// Tempo, key and energy envelope of one track: the current track, or the track that a page
// inspects. It asks the store only while a view shows the values.
class AnalysisEngine : public QObject {
    Q_OBJECT
    // A view shows tempo and key.
    Q_PROPERTY(
        bool detailsEnabled READ detailsEnabled WRITE setDetailsEnabled NOTIFY enabledChanged)
    // A view shows the waveform.
    Q_PROPERTY(
        bool waveformEnabled READ waveformEnabled WRITE setWaveformEnabled NOTIFY enabledChanged)
    Q_PROPERTY(QString key READ subject NOTIFY subjectChanged)
    Q_PROPERTY(Status status READ status NOTIFY changed)
    Q_PROPERTY(QVariant bpm READ bpm NOTIFY changed)
    Q_PROPERTY(QString tempo READ tempo NOTIFY changed)
    Q_PROPERTY(QString keyName READ keyName NOTIFY changed)
    Q_PROPERTY(QString camelot READ camelot NOTIFY changed)
    Q_PROPERTY(QString source READ source NOTIFY changed)
    Q_PROPERTY(Status waveformStatus READ waveformStatus NOTIFY waveformChanged)
    Q_PROPERTY(QString waveformSource READ waveformSource NOTIFY waveformChanged)
    // Changes whenever peaks() would return other values.
    Q_PROPERTY(int waveformRevision READ waveformRevision NOTIFY waveformChanged)
  public:
    enum class Status { Idle, Loading, Unsupported, Unavailable, Ready, Failed };
    Q_ENUM(Status)

    // Follows the current track with a store of its own.
    AnalysisEngine(Playback &playback, Provider &provider);
    // Shares `store`. Without `followPlayback`, the view shows the track given to inspect().
    AnalysisEngine(Playback &playback, AnalysisStore &store, bool followPlayback);
    bool detailsEnabled() const { return wantDetails; }
    void setDetailsEnabled(bool value);
    bool waveformEnabled() const { return wantWaveform; }
    void setWaveformEnabled(bool value);
    QString subject() const { return key; }
    Status status() const { return detailState; }
    QVariant bpm() const { return facts.bpm ? QVariant(*facts.bpm) : QVariant(); }
    // Tempo in the user's locale, with one decimal only when the source gave a fraction.
    QString tempo() const;
    QString keyName() const;
    QString camelot() const { return facts.key ? facts.key->camelot() : QString(); }
    QString source() const { return facts.source; }
    Status waveformStatus() const { return waveState; }
    QString waveformSource() const { return shape.source; }
    int waveformRevision() const { return revision; }
    const TrackAnalysis &analysis() const { return facts; }
    const Waveform &waveform() const { return shape; }

    // Shows this track instead of following playback. An empty key clears the view.
    Q_INVOKABLE void inspect(QString key, int durationSeconds);
    // Energy of `count` equal slices of the track, between 0 and 1. Empty unless Ready.
    Q_INVOKABLE QVariantList peaks(int count) const;
    // Demo mode has no provider. It shows fixed values that the caller labels as synthetic.
    Q_INVOKABLE void preview(QString key, QVariantList energy, int durationSeconds, double bpm,
                             QString musicalKey, QString label);

  signals:
    void enabledChanged();
    void subjectChanged();
    void changed();
    void waveformChanged();

  private:
    Playback &playback;
    std::unique_ptr<AnalysisStore> owned;
    AnalysisStore &store;
    const bool following;
    Status detailState = Status::Idle, waveState = Status::Idle;
    TrackAnalysis facts;
    Waveform shape;
    QString key, kind, previewKey;
    int duration = 0, revision = 0;
    bool wantDetails = false, wantWaveform = false;
    void follow();
    void show(const QString &next, const QString &nextKind, int seconds);
    void loadDetails();
    void loadWaveform();
    void showDetails(const TrackAnalysis &analysis, Status state);
    void showWaveform(const Waveform &waveform, Status state);
    // Why nothing can be requested for this item, or nothing when a request may follow.
    std::optional<Status> blocked(AnalysisStore::Kind type) const;
};
