// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "library/QueueModel.h"

#include <QObject>
#include <QElapsedTimer>
#include <QMutex>
#include <QTimer>
#include <QUrl>
#include <QVariantList>
#include <QVariantMap>

#include <array>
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
    Q_PROPERTY(bool equalizerAvailable READ equalizerAvailable CONSTANT)
    Q_PROPERTY(bool equalizerEnabled READ equalizerEnabled NOTIFY equalizerChanged)
    Q_PROPERTY(int equalizerPreset READ equalizerPreset NOTIFY equalizerChanged)
    Q_PROPERTY(QVariantList equalizerBandGains READ equalizerBandGains NOTIFY equalizerChanged)
    Q_PROPERTY(QString equalizerDescription READ equalizerDescription NOTIFY audioDiagnosticsChanged)
    Q_PROPERTY(bool crossfadeAvailable READ crossfadeAvailable CONSTANT)
    Q_PROPERTY(int crossfadeMode READ crossfadeMode NOTIFY crossfadeSettingsChanged)
    Q_PROPERTY(int crossfadeDurationSeconds READ crossfadeDurationSeconds NOTIFY crossfadeSettingsChanged)
    Q_PROPERTY(bool crossfadeActive READ crossfadeActive NOTIFY crossfadeActiveChanged)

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

    enum EqualizerPreset {
        EqualizerFlat = 0,
        EqualizerBass = 1,
        EqualizerTreble = 2,
        EqualizerVocal = 3,
        EqualizerRock = 4,
        EqualizerElectronic = 5,
        EqualizerClassical = 6,
        EqualizerCustom = 7,
    };
    Q_ENUM(EqualizerPreset)

    enum CrossfadeMode {
        CrossfadeOff = 0,
        CrossfadeAutomatic = 1,
        CrossfadeManual = 2,
        CrossfadeAutomaticAndManual = 3,
    };
    Q_ENUM(CrossfadeMode)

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
    bool equalizerAvailable() const;
    bool equalizerEnabled() const;
    int equalizerPreset() const;
    QVariantList equalizerBandGains() const;
    QString equalizerDescription() const;
    Q_INVOKABLE bool setEqualizerEnabled(bool enabled);
    Q_INVOKABLE bool setEqualizerPreset(int preset);
    Q_INVOKABLE bool setEqualizerBandGain(int band, double gainDb);
    void setEqualizerSettings(bool enabled, int preset, const QVariantList &bandGains);
    bool crossfadeAvailable() const;
    int crossfadeMode() const;
    int crossfadeDurationSeconds() const;
    bool crossfadeActive() const;
    // Number of buffers the final audio sink has actually rendered. Used by
    // diagnostics/tests to prove samples reach the output, not just the clock.
    quint64 renderedOutputBufferCount() const;
    Q_INVOKABLE bool setCrossfadeMode(int mode);
    Q_INVOKABLE void setCrossfadeDurationSeconds(int seconds);
    void setCrossfadeSettings(int mode, int durationSeconds);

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
    void equalizerChanged();
    void crossfadeSettingsChanged();
    void crossfadeActiveChanged();
    void seeked(qint64 positionUs);
    void seekFinished(qint64 requestedMs, qint64 actualMs, bool success);
    void raiseRequested();

private:
    static void aboutToFinish(GstElement *playbin, PlaybackController *self);
    static GstElement *createAudioFilter(ReplayGainMode mode, bool equalizerAvailable,
                                         bool equalizerEnabled,
                                         const std::array<double, 10> &equalizerGains,
                                         double crossfadeGain = 1.0);
    static std::array<double, 10> equalizerPresetGains(EqualizerPreset preset);
    bool applyEqualizerToFilter();
    bool applyEqualizerToFilter(GstElement *playbin);
    GstElement *createAudioSink(const QString &deviceId) const;
    GstElement *createDeckSink(int slot) const;
    GstElement *createOutputPipeline(const QString &deviceId, GstBus **busOut) const;
    void processOutputBus();
    GstElement *createCrossfadeDeck(const QUrl &url, double initialGain, GstBus **busOut);
    bool startCrossfade(int targetIndex, bool automatic);
    void updateCrossfade();
    void promoteCrossfadeIncoming();
    void finishCrossfade();
    void cancelCrossfade();
    void processBus(GstBus *bus, bool outgoing);
    bool scheduleCrossfadeGain(GstElement *playbin, double from, double to,
                               qint64 durationMs, bool fromCurrentRunningTime);
    static bool setCrossfadeGainImmediate(GstElement *playbin, double gain);
    int nextQueueIndex() const;
    void playIndexDirect(int index);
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
    // Output router runs only while audio is meant to be heard (playing or crossfading),
    // so an idle player releases the PipeWire stream and Plasma shows no playing badge.
    bool outputShouldRun() const;
    void syncOutputPipelineState();
    void setError(QString message);
    void setAmplitude(double value);
    void clearAudioDiagnostics();
    void updateSourceDiagnostics(GstMessage *message);
    void updateOutputDiagnostics();

    QueueModel *m_queue = nullptr;
    GstElement *m_playbin = nullptr;
    GstBus *m_bus = nullptr;
    GstElement *m_outputPipeline = nullptr;
    GstBus *m_outputBus = nullptr;
    GstElement *m_crossfadeIncoming = nullptr;
    GstBus *m_crossfadeIncomingBus = nullptr;
    GstElement *m_crossfadeOutgoing = nullptr;
    GstBus *m_crossfadeOutgoingBus = nullptr;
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
    QString m_crossfadeChannelPrefix;
    bool m_audioRouterAvailable = false;
    int m_activeDeckSlot = 0;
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
    bool m_equalizerAvailable = false;
    bool m_equalizerEnabled = false;
    EqualizerPreset m_equalizerPreset = EqualizerFlat;
    std::array<double, 10> m_equalizerGains{};
    bool m_trackReplayGainTagged = false;
    bool m_albumReplayGainTagged = false;
    bool m_trackR128Tagged = false;
    bool m_albumR128Tagged = false;
    bool m_crossfadeAvailable = false;
    CrossfadeMode m_crossfadeMode = CrossfadeOff;
    int m_crossfadeDurationSeconds = 5;
    bool m_crossfadeActive = false;
    bool m_crossfadePromoted = false;
    bool m_automaticCrossfadeSuppressed = false;
    int m_crossfadeTargetIndex = -1;
    qint64 m_crossfadeEffectiveDurationMs = 0;
    qint64 m_lastObservedPositionMs = 0;
};

} // namespace RoMusic
