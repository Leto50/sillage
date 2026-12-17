#pragma once
#include "playback.h"
#include <QCache>

// Tempo, key and energy envelope of the current track, shared by every view. It asks the source
// only while a view shows them, once per track, and ignores answers for earlier tracks.
class AnalysisEngine : public QObject {
    Q_OBJECT
    // A view shows tempo and key.
    Q_PROPERTY(
        bool detailsEnabled READ detailsEnabled WRITE setDetailsEnabled NOTIFY enabledChanged)
    // The waveform progress bar is selected and visible.
    Q_PROPERTY(
        bool waveformEnabled READ waveformEnabled WRITE setWaveformEnabled NOTIFY enabledChanged)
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

    AnalysisEngine(Playback &playback, Provider &provider);
    bool detailsEnabled() const { return wantDetails; }
    void setDetailsEnabled(bool value);
    bool waveformEnabled() const { return wantWaveform; }
    void setWaveformEnabled(bool value);
    Status status() const { return details.state; }
    QVariant bpm() const { return facts.bpm ? QVariant(*facts.bpm) : QVariant(); }
    // Tempo in the user's locale, with one decimal only when the source gave a fraction.
    QString tempo() const;
    QString keyName() const;
    QString camelot() const { return facts.key ? facts.key->camelot() : QString(); }
    QString source() const { return facts.source; }
    Status waveformStatus() const { return wave.state; }
    QString waveformSource() const { return shape.source; }
    int waveformRevision() const { return revision; }
    const TrackAnalysis &analysis() const { return facts; }
    const Waveform &waveform() const { return shape; }

    // Energy of `count` equal slices of the track, between 0 and 1. Empty unless Ready.
    Q_INVOKABLE QVariantList peaks(int count) const;
    // Demo mode has no provider. It shows fixed values that the caller labels as synthetic.
    Q_INVOKABLE void preview(QString key, QVariantList energy, int durationSeconds, double bpm,
                             QString musicalKey, QString label);

  signals:
    void enabledChanged();
    void changed();
    void waveformChanged();

  private:
    struct Channel {
        Status state = Status::Idle;
        int pending = -1;
    };
    Playback &playback;
    Provider &provider;
    const bool analysisSupported, waveformSupported;
    // Results for recent tracks. An empty result is kept only while its track stays current, so
    // that a track analyzed in the meantime is asked again the next time it plays.
    QCache<QString, TrackAnalysis> analyses{64};
    QCache<QString, Waveform> waveforms{12};
    Channel details, wave;
    TrackAnalysis facts;
    Waveform shape;
    QString key, previewKey;
    int duration = 0, ticket = 0, revision = 0;
    bool wantDetails = false, wantWaveform = false;
    void follow();
    void forget(const QString &previous);
    void loadDetails();
    void loadWaveform();
    void showDetails(const TrackAnalysis &analysis, Status state);
    void showWaveform(const Waveform &waveform, Status state);
    // Why nothing can be requested for the current item, or nothing when a request may follow.
    std::optional<Status> blocked(bool supported) const;
};
