// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "library/QueueModel.h"

#include <QObject>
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

public:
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
    QString currentTrackId() const;
    QUrl currentUrl() const;
    QueueModel *queue() const;

    Q_INVOKABLE void addFiles(const QList<QUrl> &urls, bool playNow = true);
    Q_INVOKABLE void play();
    Q_INVOKABLE void pause();
    Q_INVOKABLE void playPause();
    Q_INVOKABLE void stop();
    Q_INVOKABLE void next();
    Q_INVOKABLE void previous();
    Q_INVOKABLE void playIndex(int index);
    Q_INVOKABLE void seekMs(qint64 milliseconds);
    Q_INVOKABLE void seekFraction(double fraction);
    Q_INVOKABLE void openUri(const QUrl &url);

signals:
    void stateChanged();
    void currentTrackChanged();
    void positionChanged();
    void durationChanged();
    void volumeChanged();
    void amplitudeChanged();
    void errorMessageChanged();
    void loadingFilesChanged();
    void seeked(qint64 positionUs);
    void raiseRequested();

private:
    static void aboutToFinish(GstElement *playbin, PlaybackController *self);
    static GstElement *createAnalysisFilter();
    void processBus();
    void handleMessage(GstMessage *message);
    void loadCurrent(bool startPlaying);
    void advanceGapless(int expectedIndex);
    void refreshGaplessCandidate();
    void updateCurrentTrack();
    void updatePosition();
    void setState(State state);
    void setError(QString message);
    void setAmplitude(double value);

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
    int m_pendingFileLoads = 0;
    QMutex m_gaplessMutex;
    QByteArray m_gaplessUri;
    int m_gaplessIndex = -1;
    std::atomic_bool m_gaplessQueued = false;
};

} // namespace RoMusic
