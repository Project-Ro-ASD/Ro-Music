// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "library/QueueModel.h"

#include <QObject>
#include <QElapsedTimer>
#include <QMutex>
#include <QTimer>
#include <QUrl>
#include <QVariantMap>

#include <atomic>

typedef struct _GstElement GstElement;
typedef struct _GstBus GstBus;
typedef struct _GstMessage GstMessage;

namespace RoMusic {

class PlaybackController final : public QObject
{
    Q_OBJECT
    Q_PROPERTY(State state READ state NOTIFY stateChanged)
    Q_PROPERTY(QString playbackStatus READ playbackStatus NOTIFY stateChanged)
    Q_PROPERTY(QString title READ title NOTIFY currentTrackChanged)
    Q_PROPERTY(QString artist READ artist NOTIFY currentTrackChanged)
    Q_PROPERTY(QString album READ album NOTIFY currentTrackChanged)
    Q_PROPERTY(QUrl coverUrl READ coverUrl NOTIFY currentTrackChanged)
    Q_PROPERTY(QVariantMap palette READ palette NOTIFY currentTrackChanged)
    Q_PROPERTY(qint64 positionMs READ positionMs NOTIFY positionChanged)
    Q_PROPERTY(qint64 durationMs READ durationMs NOTIFY durationChanged)
    Q_PROPERTY(double progress READ progress NOTIFY positionChanged)
    Q_PROPERTY(double volume READ volume WRITE setVolume NOTIFY volumeChanged)
    Q_PROPERTY(double amplitude READ amplitude NOTIFY amplitudeChanged)
    Q_PROPERTY(QString errorMessage READ errorMessage NOTIFY errorMessageChanged)
    Q_PROPERTY(bool loadingFiles READ loadingFiles NOTIFY loadingFilesChanged)
    Q_PROPERTY(bool seekInProgress READ seekInProgress NOTIFY seekInProgressChanged)
    Q_PROPERTY(QString seekErrorMessage READ seekErrorMessage NOTIFY seekErrorMessageChanged)
    Q_PROPERTY(bool gaplessPending READ gaplessPending NOTIFY gaplessPendingChanged)
    Q_PROPERTY(bool shuffleEnabled READ shuffleEnabled WRITE setShuffleEnabled NOTIFY shuffleEnabledChanged)
    Q_PROPERTY(int repeatMode READ repeatMode WRITE setRepeatMode NOTIFY repeatModeChanged)
    Q_PROPERTY(bool canGoNext READ canGoNext NOTIFY navigationChanged)
    Q_PROPERTY(bool canGoPrevious READ canGoPrevious NOTIFY navigationChanged)
    Q_PROPERTY(QString audioOutputDeviceId READ audioOutputDeviceId NOTIFY audioOutputDeviceChanged)
    Q_PROPERTY(QString sourceAudioDescription READ sourceAudioDescription NOTIFY audioDiagnosticsChanged)
    Q_PROPERTY(QString outputAudioDescription READ outputAudioDescription NOTIFY audioDiagnosticsChanged)
    Q_PROPERTY(QString audioDiagnosticError READ audioDiagnosticError NOTIFY audioDiagnosticsChanged)
    Q_PROPERTY(int replayGainMode READ replayGainMode NOTIFY replayGainModeChanged)
    Q_PROPERTY(bool replayGainAvailable READ replayGainAvailable CONSTANT)
    Q_PROPERTY(QString replayGainDescription READ replayGainDescription NOTIFY audioDiagnosticsChanged)

public:
    enum RepeatMode {
        RepeatOff = 0,
        RepeatTrack = 1,
        RepeatQueue = 2,
    };
    Q_ENUM(RepeatMode)

    enum ReplayGainMode {
        ReplayGainOff = 0,
        ReplayGainTrack = 1,
        ReplayGainAlbum = 2,
    };
    Q_ENUM(ReplayGainMode)

    enum class State {
        Idle,
        Loading,
        Playing,
        Paused,
        Stopped,
        Error,
    };
    Q_ENUM(State)

    explicit PlaybackController(QueueModel *queue, QObject *parent = nullptr, const QString &audioSinkFactory = {});
    ~PlaybackController() override;

    State state() const;
    QString playbackStatus() const;
    QString title() const;
    QString artist() const;
    QString album() const;
    QUrl coverUrl() const;
    QVariantMap palette() const;
    qint64 positionMs() const;
    qint64 durationMs() const;
    double progress() const;
    double volume() const;
    void setVolume(double value);
    double amplitude() const;
    QString errorMessage() const;
    bool loadingFiles() const;
    bool seekInProgress() const;
    QString seekErrorMessage() const;
    bool gaplessPending() const;
    bool shuffleEnabled() const;
    void setShuffleEnabled(bool enabled);
    int repeatMode() const;
    void setRepeatMode(int mode);
    bool canGoNext() const;
    bool canGoPrevious() const;
    QString currentTrackId() const;
    QUrl currentUrl() const;
    QueueModel *queue() const;
    QString audioOutputDeviceId() const;
    QString sourceAudioDescription() const;
    QString outputAudioDescription() const;
    QString audioDiagnosticError() const;
    int replayGainMode() const;
    bool replayGainAvailable() const;
    QString replayGainDescription() const;
    Q_INVOKABLE bool setReplayGainMode(int mode);

    Q_INVOKABLE void addFiles(const QList<QUrl> &urls, bool playNow = true);
    Q_INVOKABLE void play();
    Q_INVOKABLE void pause();
    Q_INVOKABLE void playPause();
    Q_INVOKABLE void stop();
    Q_INVOKABLE void next();
    Q_INVOKABLE void previous();
    Q_INVOKABLE void playIndex(int index);
    Q_INVOKABLE void removeQueueIndex(int index);
    Q_INVOKABLE void moveQueueIndex(int from, int to);
    Q_INVOKABLE void clearQueue();
    Q_INVOKABLE void reshuffleUpcoming();
    Q_INVOKABLE void cycleRepeatMode();
    Q_INVOKABLE bool seekMs(qint64 milliseconds);
    Q_INVOKABLE bool seekFraction(double fraction);
    Q_INVOKABLE void openUri(const QUrl &url);
    Q_INVOKABLE bool setAudioOutputDevice(const QString &deviceId);
    Q_INVOKABLE void handleSystemSleep(bool sleeping);
    void restoreQueue(QVector<Track> tracks, int currentIndex, qint64 positionMs, double volume);

signals:
    void stateChanged();
    void currentTrackChanged();
    void positionChanged();
    void durationChanged();
    void volumeChanged();
    void amplitudeChanged();
    void errorMessageChanged();
    void loadingFilesChanged();
    void seekInProgressChanged();
    void seekErrorMessageChanged();
    void gaplessPendingChanged(bool pending);
    void shuffleEnabledChanged();
    void repeatModeChanged();
    void navigationChanged();
    void audioOutputDeviceChanged();
    void audioDiagnosticsChanged();
    void replayGainModeChanged();
    void seeked(qint64 positionUs);
    void seekFinished(qint64 requestedMs, qint64 actualMs, bool success);
    void raiseRequested();

private:
    static void aboutToFinish(GstElement *playbin, PlaybackController *self);
    static GstElement *createAudioFilter(ReplayGainMode mode);
    GstElement *createAudioSink(const QString &deviceId) const;
    bool applyAudioOutputDevice(const QString &deviceId, bool forceReload);
    void processBus();
    void handleMessage(GstMessage *message);
    void loadCurrent(bool startPlaying);
    void advanceGapless(int expectedIndex);
    void refreshGaplessCandidate();
    bool issuePendingSeek();
    void continueReloadedSeek();
    void completeSeek(bool success, qint64 actualMs, QString error = {});
    void cancelPendingSeek();
    bool clearGaplessPending();
    void updateCurrentTrack();
    void updatePosition();
    void stabilizeQueuedTransition();
    void resetEmptyQueue();
    void setState(State state);
    void setError(QString message);
    void setAmplitude(double value);
    void clearAudioDiagnostics();
    void updateSourceDiagnostics(GstMessage *message);
    void updateOutputDiagnostics();

    QueueModel *m_queue = nullptr;
    GstElement *m_playbin = nullptr;
    GstBus *m_bus = nullptr;
    QTimer m_busTimer;
    qint64 m_positionMs = 0;
    qint64 m_durationMs = 0;
    double m_volume = 0.82;
    double m_amplitude = 0.0;
    State m_state = State::Idle;
    QString m_errorMessage;
    QString m_seekErrorMessage;
    int m_pendingFileLoads = 0;
    QMutex m_gaplessMutex;
    QByteArray m_gaplessUri;
    int m_gaplessIndex = -1;
    std::atomic_bool m_gaplessQueued = false;
    std::atomic_bool m_seekFence = false;
    bool m_seekInProgress = false;
    bool m_reloadForSeek = false;
    bool m_reloadSeekScheduled = false;
    bool m_reloadMuted = false;
    bool m_resumeAfterSeek = false;
    qint64 m_pendingSeekMs = -1;
    qint64 m_queuedSeekMs = -1;
    QElapsedTimer m_seekTimer;
    qint64 m_restoreSeekMs = -1;
    bool m_pauseAfterRestoreSeek = false;
    bool m_shuffleEnabled = false;
    RepeatMode m_repeatMode = RepeatOff;
    QString m_audioSinkFactory;
    QString m_audioOutputDeviceId;
    QString m_audioCodec;
    QString m_audioOutputFormat;
    QString m_audioSinkName;
    QString m_audioDiagnosticError;
    int m_audioBitrateKbps = 0;
    int m_audioSourceRate = 0;
    int m_audioSourceChannels = 0;
    int m_audioOutputRate = 0;
    int m_audioOutputChannels = 0;
    bool m_resumeAfterSystemSleep = false;
    ReplayGainMode m_replayGainMode = ReplayGainOff;
    bool m_replayGainAvailable = false;
    bool m_trackReplayGainTagged = false;
    bool m_albumReplayGainTagged = false;
    bool m_trackR128Tagged = false;
    bool m_albumR128Tagged = false;
};

} // namespace RoMusic
