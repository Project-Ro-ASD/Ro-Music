// SPDX-License-Identifier: GPL-3.0-or-later
#include "PlaybackController.h"

#include "metadata/MetadataReader.h"
#include "visual/PaletteExtractor.h"

#include <QFileInfo>
#include <QFutureWatcher>
#include <QMutexLocker>
#include <QRandomGenerator>
#include <QtConcurrentRun>

#include <gst/gst.h>

#include <algorithm>
#include <cmath>
#include <utility>

namespace RoMusic {
namespace {

constexpr qint64 BusIntervalMs = 40;
constexpr qint64 SeekVerificationTimeoutMs = 2500;
constexpr qint64 SeekToleranceMs = 750;

bool isSupportedPrototypeFile(const QUrl &url)
{
    if(!url.isLocalFile()) {
        return false;
    }
    static const QStringList extensions = {
        QStringLiteral("mp3"), QStringLiteral("flac"), QStringLiteral("wav"),
        QStringLiteral("ogg"), QStringLiteral("opus"), QStringLiteral("m4a"),
        QStringLiteral("aac"),
    };
    return extensions.contains(QFileInfo(url.toLocalFile()).suffix().toLower());
}

double dbToUnit(double db)
{
    if(!std::isfinite(db) || db <= -80.0) {
        return 0.0;
    }
    return std::clamp(std::pow(10.0, db / 20.0), 0.0, 1.0);
}

QString codecFromCaps(const GstStructure *structure)
{
    if(structure == nullptr) {
        return {};
    }
    const QString name = QString::fromUtf8(gst_structure_get_name(structure));
    if(name == QStringLiteral("audio/x-flac")) {
        return QStringLiteral("FLAC");
    }
    if(name == QStringLiteral("audio/x-opus")) {
        return QStringLiteral("Opus");
    }
    if(name == QStringLiteral("audio/x-vorbis")) {
        return QStringLiteral("Vorbis");
    }
    if(name == QStringLiteral("audio/x-wav") || name == QStringLiteral("audio/x-raw")) {
        return QStringLiteral("PCM");
    }
    if(name == QStringLiteral("audio/mpeg")) {
        gint mpegVersion = 0;
        gint layer = 0;
        gst_structure_get_int(structure, "mpegversion", &mpegVersion);
        gst_structure_get_int(structure, "layer", &layer);
        if(mpegVersion == 1 && layer == 3) {
            return QStringLiteral("MP3");
        }
        if(mpegVersion == 4) {
            return QStringLiteral("AAC");
        }
        return QStringLiteral("MPEG Audio");
    }
    return name.startsWith(QStringLiteral("audio/")) ? name.mid(6) : name;
}

bool elementFactoryAvailable(const char *name)
{
    GstElementFactory *factory = gst_element_factory_find(name);
    if(factory == nullptr) {
        return false;
    }
    gst_object_unref(factory);
    return true;
}

} // namespace

PlaybackController::PlaybackController(QueueModel *queue, QObject *parent, const QString &audioSinkFactory)
    : QObject(parent)
    , m_queue(queue)
    , m_audioSinkFactory(audioSinkFactory)
{
    gst_init(nullptr, nullptr);
    m_replayGainAvailable = elementFactoryAvailable("rgvolume")
        && elementFactoryAvailable("rglimiter");
    m_playbin = gst_element_factory_make("playbin3", "ro-music-player");
    if(m_playbin == nullptr) {
        setError(QStringLiteral("GStreamer playbin3 oluşturulamadı."));
        return;
    }

    if(GstElement *filter = createAudioFilter(ReplayGainOff)) {
        g_object_set(m_playbin, "audio-filter", filter, nullptr);
    }
    GstElement *sink = createAudioSink({});
    if(sink == nullptr) {
        gst_object_unref(m_playbin);
        m_playbin = nullptr;
        const QString sinkName = m_audioSinkFactory.isEmpty()
            ? QStringLiteral("pipewiresink") : m_audioSinkFactory;
        setError(QStringLiteral("GStreamer ses çıkışı oluşturulamadı: %1").arg(sinkName));
        return;
    }
    g_object_set(m_playbin, "audio-sink", sink, nullptr);
    g_object_set(m_playbin, "volume", m_volume, nullptr);
    g_signal_connect(m_playbin, "about-to-finish", G_CALLBACK(PlaybackController::aboutToFinish), this);
    m_bus = gst_element_get_bus(m_playbin);

    m_busTimer.setInterval(BusIntervalMs);
    m_busTimer.setTimerType(Qt::PreciseTimer);
    connect(&m_busTimer, &QTimer::timeout, this, &PlaybackController::processBus);
    m_busTimer.start();

    connect(m_queue, &QueueModel::countChanged, this, [this] {
        refreshGaplessCandidate();
        emit navigationChanged();
    });
    connect(m_queue, &QueueModel::currentIndexChanged, this, [this] {
        refreshGaplessCandidate();
        emit navigationChanged();
    });
    connect(m_queue, &QueueModel::orderChanged, this, [this] {
        refreshGaplessCandidate();
        emit navigationChanged();
    });
}

PlaybackController::~PlaybackController()
{
    m_busTimer.stop();
    if(m_playbin != nullptr) {
        gst_element_set_state(m_playbin, GST_STATE_NULL);
    }
    if(m_bus != nullptr) {
        gst_object_unref(m_bus);
    }
    if(m_playbin != nullptr) {
        gst_object_unref(m_playbin);
    }
}

PlaybackController::State PlaybackController::state() const { return m_state; }

QString PlaybackController::playbackStatus() const
{
    switch(m_state) {
    case State::Playing:
        return QStringLiteral("Playing");
    case State::Paused:
        return QStringLiteral("Paused");
    default:
        return QStringLiteral("Stopped");
    }
}

QString PlaybackController::title() const
{
    const Track *track = m_queue->trackAt(m_queue->currentIndex());
    return track ? track->title : QStringLiteral("Bir parça seç");
}

QString PlaybackController::artist() const
{
    const Track *track = m_queue->trackAt(m_queue->currentIndex());
    return track ? track->artist : QStringLiteral("Ro-Music");
}

QString PlaybackController::album() const
{
    const Track *track = m_queue->trackAt(m_queue->currentIndex());
    return track ? track->album : QString();
}

QUrl PlaybackController::coverUrl() const
{
    const Track *track = m_queue->trackAt(m_queue->currentIndex());
    return track ? track->coverUrl : QUrl{};
}

QVariantMap PlaybackController::palette() const
{
    const Track *track = m_queue->trackAt(m_queue->currentIndex());
    return track ? track->palette : PaletteExtractor::fallback();
}

qint64 PlaybackController::positionMs() const { return m_positionMs; }
qint64 PlaybackController::durationMs() const { return m_durationMs; }

double PlaybackController::progress() const
{
    return m_durationMs > 0 ? std::clamp(static_cast<double>(m_positionMs) / m_durationMs, 0.0, 1.0) : 0.0;
}

double PlaybackController::volume() const { return m_volume; }

void PlaybackController::setVolume(double value)
{
    value = std::clamp(value, 0.0, 1.0);
    if(qFuzzyCompare(m_volume, value)) {
        return;
    }
    m_volume = value;
    if(m_playbin != nullptr) {
        g_object_set(m_playbin, "volume", m_volume, nullptr);
    }
    emit volumeChanged();
}

double PlaybackController::amplitude() const { return m_amplitude; }
QString PlaybackController::errorMessage() const { return m_errorMessage; }
bool PlaybackController::loadingFiles() const { return m_pendingFileLoads > 0; }
bool PlaybackController::seekInProgress() const { return m_seekInProgress; }
QString PlaybackController::seekErrorMessage() const { return m_seekErrorMessage; }
bool PlaybackController::gaplessPending() const { return m_gaplessQueued.load(); }
bool PlaybackController::shuffleEnabled() const { return m_shuffleEnabled; }

void PlaybackController::setShuffleEnabled(bool enabled)
{
    if(m_shuffleEnabled == enabled) {
        return;
    }
    stabilizeQueuedTransition();
    m_shuffleEnabled = enabled;
    if(m_shuffleEnabled) {
        reshuffleUpcoming();
    }
    emit shuffleEnabledChanged();
}

int PlaybackController::repeatMode() const { return static_cast<int>(m_repeatMode); }

void PlaybackController::setRepeatMode(int mode)
{
    const RepeatMode normalized = static_cast<RepeatMode>(std::clamp(mode, 0, 2));
    if(m_repeatMode == normalized) {
        return;
    }
    stabilizeQueuedTransition();
    m_repeatMode = normalized;
    refreshGaplessCandidate();
    emit repeatModeChanged();
    emit navigationChanged();
}

bool PlaybackController::canGoNext() const
{
    return m_queue->currentIndex() + 1 < m_queue->count()
        || (m_repeatMode == RepeatQueue && m_queue->count() > 1);
}

bool PlaybackController::canGoPrevious() const
{
    return m_queue->currentIndex() >= 0;
}

QString PlaybackController::currentTrackId() const
{
    const Track *track = m_queue->trackAt(m_queue->currentIndex());
    return track ? track->id : QString();
}

QUrl PlaybackController::currentUrl() const
{
    const Track *track = m_queue->trackAt(m_queue->currentIndex());
    return track ? track->url : QUrl{};
}

QueueModel *PlaybackController::queue() const { return m_queue; }
QString PlaybackController::audioOutputDeviceId() const { return m_audioOutputDeviceId; }

QString PlaybackController::sourceAudioDescription() const
{
    if(currentTrackId().isEmpty()) {
        return QStringLiteral("Henüz bir parça seçilmedi");
    }
    QStringList details;
    if(!m_audioCodec.isEmpty()) {
        details.append(m_audioCodec);
    }
    if(m_audioBitrateKbps > 0) {
        details.append(QStringLiteral("%1 kb/sn").arg(m_audioBitrateKbps));
    }
    if(m_audioSourceRate > 0) {
        details.append(QStringLiteral("%1 kHz").arg(m_audioSourceRate / 1000.0, 0, 'f', 1));
    }
    if(m_audioSourceChannels > 0) {
        details.append(QStringLiteral("%1 kanal").arg(m_audioSourceChannels));
    }
    return details.isEmpty() ? QStringLiteral("Akış bilgisi bekleniyor")
                             : details.join(QStringLiteral(" • "));
}

QString PlaybackController::outputAudioDescription() const
{
    QStringList details;
    if(!m_audioSinkName.isEmpty()) {
        details.append(m_audioSinkName);
    }
    if(!m_audioOutputFormat.isEmpty()) {
        details.append(m_audioOutputFormat);
    }
    if(m_audioOutputRate > 0) {
        details.append(QStringLiteral("%1 kHz").arg(m_audioOutputRate / 1000.0, 0, 'f', 1));
    }
    if(m_audioOutputChannels > 0) {
        details.append(QStringLiteral("%1 kanal").arg(m_audioOutputChannels));
    }
    return details.isEmpty() ? QStringLiteral("Çıkış hattı henüz hazır değil")
                             : details.join(QStringLiteral(" • "));
}

QString PlaybackController::audioDiagnosticError() const { return m_audioDiagnosticError; }

int PlaybackController::replayGainMode() const { return static_cast<int>(m_replayGainMode); }
bool PlaybackController::replayGainAvailable() const { return m_replayGainAvailable; }

QString PlaybackController::replayGainDescription() const
{
    if(!m_replayGainAvailable) {
        return QStringLiteral("ReplayGain/R128 için gerekli GStreamer eklentileri bulunamadı");
    }
    if(m_replayGainMode == ReplayGainOff) {
        return QStringLiteral("Kapalı — dosyanın özgün ses düzeyi korunuyor");
    }
    if(currentTrackId().isEmpty()) {
        return m_replayGainMode == ReplayGainAlbum
            ? QStringLiteral("Albüm modu hazır — bir parça çalındığında etiket okunacak")
            : QStringLiteral("Parça modu hazır — bir parça çalındığında etiket okunacak");
    }

    QString tagSource;
    if(m_replayGainMode == ReplayGainAlbum) {
        if(m_albumR128Tagged) {
            tagSource = QStringLiteral("R128 albüm etiketi");
        } else if(m_albumReplayGainTagged) {
            tagSource = QStringLiteral("ReplayGain/R128 albüm etiketi");
        } else if(m_trackR128Tagged) {
            tagSource = QStringLiteral("Albüm etiketi yok; R128 parça etiketi");
        } else if(m_trackReplayGainTagged) {
            tagSource = QStringLiteral("Albüm etiketi yok; ReplayGain/R128 parça etiketi");
        }
    } else if(m_trackR128Tagged) {
        tagSource = QStringLiteral("R128 parça etiketi");
    } else if(m_trackReplayGainTagged) {
        tagSource = QStringLiteral("ReplayGain/R128 parça etiketi");
    }

    double targetGain = 0.0;
    double resultGain = 0.0;
    GstElement *filter = nullptr;
    g_object_get(m_playbin, "audio-filter", &filter, nullptr);
    if(filter != nullptr && GST_IS_BIN(filter)) {
        GstElement *gain = gst_bin_get_by_name(GST_BIN(filter), "ro-music-replaygain");
        if(gain != nullptr) {
            g_object_get(gain, "target-gain", &targetGain, "result-gain", &resultGain, nullptr);
            gst_object_unref(gain);
        }
    }
    if(filter != nullptr) {
        gst_object_unref(filter);
    }

    if(tagSource.isEmpty() && (std::abs(targetGain) > 0.01 || std::abs(resultGain) > 0.01)) {
        tagSource = m_replayGainMode == ReplayGainAlbum
            ? QStringLiteral("ReplayGain/R128 albüm veya parça etiketi")
            : QStringLiteral("ReplayGain/R128 parça etiketi");
    }
    if(tagSource.isEmpty()) {
        return QStringLiteral("Etiket bulunamadı — 0,0 dB • tepe sınırlayıcı açık");
    }
    return QStringLiteral("%1 • hedef %2 dB • uygulanan %3 dB • tepe sınırlayıcı açık")
        .arg(tagSource)
        .arg(targetGain, 0, 'f', 1)
        .arg(resultGain, 0, 'f', 1);
}

bool PlaybackController::setReplayGainMode(int mode)
{
    const ReplayGainMode normalized = static_cast<ReplayGainMode>(std::clamp(mode, 0, 2));
    if(normalized == m_replayGainMode) {
        return true;
    }
    if(m_playbin == nullptr) {
        return false;
    }
    if(normalized != ReplayGainOff && !m_replayGainAvailable) {
        m_audioDiagnosticError = QStringLiteral(
            "ReplayGain/R128 açılamadı: rgvolume veya rglimiter eklentisi eksik.");
        emit audioDiagnosticsChanged();
        return false;
    }

    GstElement *filter = createAudioFilter(normalized);
    if(filter == nullptr) {
        m_audioDiagnosticError = QStringLiteral("ReplayGain/R128 ses filtresi oluşturulamadı.");
        emit audioDiagnosticsChanged();
        return false;
    }

    const bool hasTrack = m_queue->currentIndex() >= 0;
    const bool resumePlaying = m_state == State::Playing;
    const qint64 restorePosition = m_positionMs;
    cancelPendingSeek();
    clearGaplessPending();
    if(gst_element_set_state(m_playbin, GST_STATE_READY) == GST_STATE_CHANGE_FAILURE) {
        gst_object_unref(filter);
        m_audioDiagnosticError = QStringLiteral("Ses hattı normalizasyon modu için durdurulamadı.");
        emit audioDiagnosticsChanged();
        return false;
    }

    g_object_set(m_playbin, "audio-filter", filter, nullptr);
    m_replayGainMode = normalized;
    m_audioDiagnosticError.clear();
    emit replayGainModeChanged();
    emit audioDiagnosticsChanged();

    if(hasTrack) {
        m_restoreSeekMs = restorePosition > 0 ? restorePosition : -1;
        m_pauseAfterRestoreSeek = !resumePlaying && m_restoreSeekMs >= 0;
        if(m_pauseAfterRestoreSeek) {
            g_object_set(m_playbin, "volume", 0.0, nullptr);
            m_reloadMuted = true;
        }
        loadCurrent(resumePlaying || m_restoreSeekMs >= 0);
    } else {
        setState(State::Idle);
    }
    return true;
}

void PlaybackController::addFiles(const QList<QUrl> &urls, bool playNow)
{
    QList<QUrl> accepted;
    for(const QUrl &url : urls) {
        if(isSupportedPrototypeFile(url)) {
            accepted.append(url);
        }
    }
    if(accepted.isEmpty()) {
        setError(QStringLiteral("Desteklenen yerel bir ses dosyası seçilmedi."));
        return;
    }

    ++m_pendingFileLoads;
    if(m_pendingFileLoads == 1) {
        emit loadingFilesChanged();
    }
    auto *watcher = new QFutureWatcher<QVector<Track>>(this);
    connect(watcher, &QFutureWatcher<QVector<Track>>::finished, this, [this, watcher, playNow] {
        QVector<Track> tracks = watcher->result();
        const int firstNewIndex = m_queue->count();
        const bool hasNewTracks = !tracks.isEmpty();
        m_queue->appendTracks(std::move(tracks));
        watcher->deleteLater();
        --m_pendingFileLoads;
        if(m_pendingFileLoads == 0) {
            emit loadingFilesChanged();
        }
        if(playNow && hasNewTracks) {
            m_queue->setCurrentIndex(firstNewIndex);
            updateCurrentTrack();
            if(m_shuffleEnabled) {
                reshuffleUpcoming();
            }
            loadCurrent(true);
        } else if(m_shuffleEnabled) {
            reshuffleUpcoming();
        }
    });
    watcher->setFuture(QtConcurrent::run([accepted] { return MetadataReader::readAll(accepted); }));
}

void PlaybackController::play()
{
    if(m_playbin == nullptr || m_queue->count() == 0) {
        return;
    }
    if(m_state == State::Error && m_queue->currentIndex() >= 0) {
        updateCurrentTrack();
        loadCurrent(true);
        return;
    }
    if(m_queue->currentIndex() < 0) {
        m_queue->setCurrentIndex(0);
        updateCurrentTrack();
        loadCurrent(true);
        return;
    }
    gst_element_set_state(m_playbin, GST_STATE_PLAYING);
}

void PlaybackController::pause()
{
    if(m_playbin != nullptr) {
        gst_element_set_state(m_playbin, GST_STATE_PAUSED);
    }
}

void PlaybackController::playPause()
{
    m_state == State::Playing ? pause() : play();
}

void PlaybackController::stop()
{
    cancelPendingSeek();
    clearGaplessPending();
    if(m_playbin != nullptr) {
        gst_element_set_state(m_playbin, GST_STATE_READY);
    }
    m_positionMs = 0;
    emit positionChanged();
    setState(State::Stopped);
}

void PlaybackController::next()
{
    int nextIndex = m_queue->currentIndex() + 1;
    if(nextIndex >= m_queue->count() && m_repeatMode == RepeatQueue && m_queue->count() > 0) {
        nextIndex = 0;
    }
    if(nextIndex < m_queue->count()) {
        playIndex(nextIndex);
    }
}

void PlaybackController::previous()
{
    if(m_positionMs > 4000) {
        seekMs(0);
        return;
    }
    const int previousIndex = m_queue->currentIndex() - 1;
    if(previousIndex >= 0) {
        playIndex(previousIndex);
    } else if(m_repeatMode == RepeatQueue && m_queue->count() > 0) {
        playIndex(m_queue->count() - 1);
    } else if(m_queue->currentIndex() >= 0) {
        seekMs(0);
    }
}

void PlaybackController::playIndex(int index)
{
    if(index < 0 || index >= m_queue->count()) {
        return;
    }
    cancelPendingSeek();
    clearGaplessPending();
    m_queue->setCurrentIndex(index);
    updateCurrentTrack();
    loadCurrent(true);
}

void PlaybackController::removeQueueIndex(int index)
{
    if(index < 0 || index >= m_queue->count()) {
        return;
    }
    stabilizeQueuedTransition();
    const bool removingCurrent = index == m_queue->currentIndex();
    const bool resume = m_state == State::Playing;
    if(removingCurrent && m_playbin != nullptr) {
        cancelPendingSeek();
        clearGaplessPending();
        gst_element_set_state(m_playbin, GST_STATE_READY);
    }
    if(!m_queue->removeTrack(index)) {
        return;
    }
    if(m_queue->count() == 0) {
        resetEmptyQueue();
    } else if(removingCurrent) {
        updateCurrentTrack();
        loadCurrent(resume);
    } else {
        refreshGaplessCandidate();
    }
}

void PlaybackController::moveQueueIndex(int from, int to)
{
    stabilizeQueuedTransition();
    if(m_queue->moveTrack(from, to)) {
        refreshGaplessCandidate();
    }
}

void PlaybackController::clearQueue()
{
    if(m_queue->count() == 0) {
        return;
    }
    stabilizeQueuedTransition();
    if(m_queue->clearAfterCurrent()) {
        refreshGaplessCandidate();
    }
}

void PlaybackController::reshuffleUpcoming()
{
    if(!m_shuffleEnabled) {
        return;
    }
    stabilizeQueuedTransition();
    m_queue->shuffleAfterCurrent(QRandomGenerator::global()->generate());
}

void PlaybackController::cycleRepeatMode()
{
    setRepeatMode((repeatMode() + 1) % 3);
}

bool PlaybackController::seekMs(qint64 milliseconds)
{
    if(m_playbin == nullptr || m_durationMs <= 0
       || (m_state != State::Playing && m_state != State::Paused)) {
        m_seekErrorMessage = QStringLiteral("Parça seek için hazır değil.");
        emit seekErrorMessageChanged();
        emit seekFinished(milliseconds, m_positionMs, false);
        return false;
    }
    milliseconds = std::clamp<qint64>(milliseconds, 0, m_durationMs);

    if(m_seekInProgress) {
        m_queuedSeekMs = milliseconds;
        return true;
    }
    m_queuedSeekMs = -1;

    if(!m_seekErrorMessage.isEmpty()) {
        m_seekErrorMessage.clear();
        emit seekErrorMessageChanged();
    }

    m_seekFence = true;
    bool reloadCurrent = false;
    {
        QMutexLocker lock(&m_gaplessMutex);
        reloadCurrent = m_gaplessQueued.exchange(false);
    }
    if(reloadCurrent) {
        emit gaplessPendingChanged(false);
    }

    m_pendingSeekMs = milliseconds;
    m_reloadForSeek = reloadCurrent;
    m_resumeAfterSeek = m_state == State::Playing;
    m_seekInProgress = true;
    m_seekTimer.restart();
    emit seekInProgressChanged();

    m_positionMs = milliseconds;
    emit positionChanged();

    if(reloadCurrent) {
        const Track *track = m_queue->trackAt(m_queue->currentIndex());
        if(track == nullptr) {
            completeSeek(false, m_positionMs, QStringLiteral("Geçerli parça yeniden yüklenemedi."));
            return false;
        }
        gst_element_set_state(m_playbin, GST_STATE_READY);
        const QByteArray uri = track->url.toEncoded();
        g_object_set(m_playbin, "uri", uri.constData(), nullptr);
        g_object_set(m_playbin, "volume", 0.0, nullptr);
        m_reloadMuted = true;
        setState(State::Loading);
        const GstStateChangeReturn result = gst_element_set_state(m_playbin, GST_STATE_PLAYING);
        if(result == GST_STATE_CHANGE_FAILURE) {
            completeSeek(false, 0, QStringLiteral("Gapless hazırlığı seek için sıfırlanamadı."));
            return false;
        }
        if(result == GST_STATE_CHANGE_SUCCESS || result == GST_STATE_CHANGE_NO_PREROLL) {
            continueReloadedSeek();
        }
        return true;
    }

    if(!issuePendingSeek()) {
        completeSeek(false, m_positionMs, QStringLiteral("GStreamer seek isteğini reddetti."));
        return false;
    }
    return true;
}

bool PlaybackController::seekFraction(double fraction)
{
    return seekMs(static_cast<qint64>(std::clamp(fraction, 0.0, 1.0) * m_durationMs));
}

void PlaybackController::openUri(const QUrl &url)
{
    addFiles({url}, true);
}

bool PlaybackController::setAudioOutputDevice(const QString &deviceId)
{
    return applyAudioOutputDevice(deviceId, false);
}

void PlaybackController::handleSystemSleep(bool sleeping)
{
    if(sleeping) {
        m_resumeAfterSystemSleep = m_state == State::Playing;
        if(m_resumeAfterSystemSleep) {
            pause();
        }
        return;
    }

    const bool shouldResume = std::exchange(m_resumeAfterSystemSleep, false);
    if(m_playbin == nullptr || m_queue->currentIndex() < 0) {
        return;
    }
    applyAudioOutputDevice(m_audioOutputDeviceId, true);
    if(shouldResume) {
        QTimer::singleShot(750, this, [this] {
            if(m_state == State::Paused || m_state == State::Stopped) {
                play();
            }
        });
    }
}

void PlaybackController::restoreQueue(QVector<Track> tracks, int currentIndex,
                                      qint64 positionMs, double restoredVolume)
{
    if(tracks.isEmpty()) {
        return;
    }
    m_queue->clear();
    m_queue->appendTracks(std::move(tracks));
    setVolume(restoredVolume);
    if(currentIndex < 0 || currentIndex >= m_queue->count()) {
        currentIndex = 0;
        positionMs = 0;
    }
    m_queue->setCurrentIndex(currentIndex);
    updateCurrentTrack();
    m_restoreSeekMs = positionMs > 0 ? positionMs : -1;
    m_pauseAfterRestoreSeek = m_restoreSeekMs >= 0;
    if(m_pauseAfterRestoreSeek) {
        g_object_set(m_playbin, "volume", 0.0, nullptr);
        m_reloadMuted = true;
    }
    loadCurrent(m_pauseAfterRestoreSeek);
}

void PlaybackController::aboutToFinish(GstElement *playbin, PlaybackController *self)
{
    QMutexLocker lock(&self->m_gaplessMutex);
    if(self->m_seekFence.load() || self->m_gaplessUri.isEmpty() || self->m_gaplessIndex < 0) {
        return;
    }
    g_object_set(playbin, "uri", self->m_gaplessUri.constData(), nullptr);
    if(!self->m_gaplessQueued.exchange(true)) {
        QMetaObject::invokeMethod(self, [self] {
            if(self->m_gaplessQueued.load()) {
                emit self->gaplessPendingChanged(true);
            }
        }, Qt::QueuedConnection);
    }
}

GstElement *PlaybackController::createAudioFilter(ReplayGainMode mode)
{
    GstElement *bin = gst_bin_new("ro-music-analysis");
    GstElement *convertIn = gst_element_factory_make("audioconvert", nullptr);
    GstElement *floatCaps = mode == ReplayGainOff
        ? nullptr : gst_element_factory_make("capsfilter", nullptr);
    GstElement *gain = mode == ReplayGainOff
        ? nullptr : gst_element_factory_make("rgvolume", "ro-music-replaygain");
    GstElement *limiter = mode == ReplayGainOff
        ? nullptr : gst_element_factory_make("rglimiter", "ro-music-replaygain-limiter");
    GstElement *level = gst_element_factory_make("level", "ro-music-level");
    GstElement *spectrum = gst_element_factory_make("spectrum", "ro-music-spectrum");
    GstElement *convertOut = gst_element_factory_make("audioconvert", nullptr);
    const bool replayGainMissing = mode != ReplayGainOff
        && (floatCaps == nullptr || gain == nullptr || limiter == nullptr);
    if(bin == nullptr || convertIn == nullptr || level == nullptr || spectrum == nullptr
       || convertOut == nullptr || replayGainMissing) {
        for(GstElement *element : {convertIn, floatCaps, gain, limiter, level, spectrum, convertOut}) {
            if(element != nullptr) {
                gst_object_unref(element);
            }
        }
        if(bin != nullptr) {
            gst_object_unref(bin);
        }
        return nullptr;
    }

    g_object_set(level, "post-messages", TRUE, "interval", 40 * GST_MSECOND, nullptr);
    g_object_set(spectrum, "post-messages", TRUE, "interval", 80 * GST_MSECOND, "bands", 8, "threshold", -80, nullptr);
    bool linked = false;
    if(mode == ReplayGainOff) {
        gst_bin_add_many(GST_BIN(bin), convertIn, level, spectrum, convertOut, nullptr);
        linked = gst_element_link_many(convertIn, level, spectrum, convertOut, nullptr);
    } else {
        GstCaps *caps = gst_caps_new_simple("audio/x-raw", "format", G_TYPE_STRING, "F32LE", nullptr);
        g_object_set(floatCaps, "caps", caps, nullptr);
        gst_caps_unref(caps);
        g_object_set(gain,
                     "album-mode", mode == ReplayGainAlbum,
                     "fallback-gain", 0.0,
                     "headroom", 0.0,
                     "pre-amp", 0.0,
                     nullptr);
        g_object_set(limiter, "enabled", TRUE, nullptr);
        gst_bin_add_many(GST_BIN(bin), convertIn, floatCaps, gain, limiter,
                         level, spectrum, convertOut, nullptr);
        linked = gst_element_link_many(convertIn, floatCaps, gain, limiter,
                                       level, spectrum, convertOut, nullptr);
    }
    if(!linked) {
        gst_object_unref(bin);
        return nullptr;
    }

    GstPad *sinkPad = gst_element_get_static_pad(convertIn, "sink");
    GstPad *sourcePad = gst_element_get_static_pad(convertOut, "src");
    gst_element_add_pad(bin, gst_ghost_pad_new("sink", sinkPad));
    gst_element_add_pad(bin, gst_ghost_pad_new("src", sourcePad));
    gst_object_unref(sinkPad);
    gst_object_unref(sourcePad);
    return bin;
}

GstElement *PlaybackController::createAudioSink(const QString &deviceId) const
{
    const QString factory = m_audioSinkFactory.isEmpty()
        ? QStringLiteral("pipewiresink") : m_audioSinkFactory;
    const QByteArray factoryName = factory.toUtf8();
    GstElement *sink = gst_element_factory_make(factoryName.constData(), "ro-music-audio-sink");
    if(sink == nullptr) {
        return nullptr;
    }
    if(g_object_class_find_property(G_OBJECT_GET_CLASS(sink), "sync") != nullptr) {
        g_object_set(sink, "sync", TRUE, nullptr);
    }
    if(factory == QStringLiteral("pipewiresink")) {
        g_object_set(sink, "client-name", "Ro-Music", nullptr);
        GstStructure *properties = gst_structure_new(
            "ro-music-stream-properties",
            "application.name", G_TYPE_STRING, "Ro-Music",
            "media.role", G_TYPE_STRING, "Music",
            nullptr);
        g_object_set(sink, "stream-properties", properties, nullptr);
        gst_structure_free(properties);
        if(!deviceId.isEmpty()) {
            const QByteArray target = deviceId.toUtf8();
            g_object_set(sink, "target-object", target.constData(), nullptr);
        }
    }
    return sink;
}

bool PlaybackController::applyAudioOutputDevice(const QString &deviceId, bool forceReload)
{
    if(m_playbin == nullptr) {
        return false;
    }
    if(!m_audioSinkFactory.isEmpty()) {
        return deviceId.isEmpty();
    }
    if(!forceReload && deviceId == m_audioOutputDeviceId) {
        return true;
    }

    GstElement *sink = createAudioSink(deviceId);
    if(sink == nullptr) {
        m_audioDiagnosticError = QStringLiteral("PipeWire ses çıkışı oluşturulamadı.");
        emit audioDiagnosticsChanged();
        return false;
    }

    const bool hasTrack = m_queue->currentIndex() >= 0;
    const bool resumePlaying = m_state == State::Playing;
    const qint64 restorePosition = m_positionMs;
    cancelPendingSeek();
    clearGaplessPending();
    const GstStateChangeReturn stopped = gst_element_set_state(m_playbin, GST_STATE_READY);
    if(stopped == GST_STATE_CHANGE_FAILURE) {
        gst_object_unref(sink);
        m_audioDiagnosticError = QStringLiteral("Ses hattı yeni çıkış için durdurulamadı.");
        emit audioDiagnosticsChanged();
        return false;
    }

    g_object_set(m_playbin, "audio-sink", sink, nullptr);
    m_audioOutputDeviceId = deviceId;
    m_audioDiagnosticError.clear();
    emit audioOutputDeviceChanged();
    emit audioDiagnosticsChanged();

    if(hasTrack) {
        m_restoreSeekMs = restorePosition > 0 ? restorePosition : -1;
        m_pauseAfterRestoreSeek = !resumePlaying && m_restoreSeekMs >= 0;
        if(m_pauseAfterRestoreSeek) {
            g_object_set(m_playbin, "volume", 0.0, nullptr);
            m_reloadMuted = true;
        }
        loadCurrent(resumePlaying || m_restoreSeekMs >= 0);
    } else {
        setState(State::Idle);
        updateOutputDiagnostics();
    }
    return true;
}

void PlaybackController::processBus()
{
    if(m_bus == nullptr) {
        return;
    }
    while(GstMessage *message = gst_bus_pop(m_bus)) {
        handleMessage(message);
        gst_message_unref(message);
    }
    updatePosition();
}

void PlaybackController::handleMessage(GstMessage *message)
{
    switch(GST_MESSAGE_TYPE(message)) {
    case GST_MESSAGE_ERROR: {
        GError *error = nullptr;
        gchar *debug = nullptr;
        gst_message_parse_error(message, &error, &debug);
        cancelPendingSeek();
        clearGaplessPending();
        gst_element_set_state(m_playbin, GST_STATE_READY);
        const QString errorText = error != nullptr
            ? QString::fromUtf8(error->message) : QStringLiteral("Bilinmeyen GStreamer hatası");
        if(m_audioDiagnosticError.isEmpty()) {
            m_audioDiagnosticError = errorText;
            emit audioDiagnosticsChanged();
        }
        setError(errorText);
        g_clear_error(&error);
        g_free(debug);
        break;
    }
    case GST_MESSAGE_STATE_CHANGED:
        if(GST_MESSAGE_SRC(message) == GST_OBJECT(m_playbin)) {
            GstState oldState = GST_STATE_NULL;
            GstState newState = GST_STATE_NULL;
            GstState pending = GST_STATE_VOID_PENDING;
            gst_message_parse_state_changed(message, &oldState, &newState, &pending);
            Q_UNUSED(oldState)
            if(newState == GST_STATE_PLAYING) {
                setState(State::Playing);
                updateOutputDiagnostics();
                if(m_restoreSeekMs >= 0 && !m_seekInProgress) {
                    const qint64 restorePosition = std::exchange(m_restoreSeekMs, -1);
                    const bool pauseAfterRestore = std::exchange(m_pauseAfterRestoreSeek, false);
                    QMetaObject::invokeMethod(this, [this, restorePosition, pauseAfterRestore] {
                        const bool accepted = seekMs(restorePosition);
                        if(accepted && pauseAfterRestore) {
                            m_resumeAfterSeek = false;
                            gst_element_set_state(m_playbin, GST_STATE_PAUSED);
                        } else if(!accepted && pauseAfterRestore) {
                            gst_element_set_state(m_playbin, GST_STATE_PAUSED);
                            if(m_reloadMuted) {
                                g_object_set(m_playbin, "volume", m_volume, nullptr);
                                m_reloadMuted = false;
                            }
                        }
                    }, Qt::QueuedConnection);
                }
                if(pending == GST_STATE_VOID_PENDING) {
                    continueReloadedSeek();
                }
            } else if(newState == GST_STATE_PAUSED) {
                setState(State::Paused);
            } else if(newState <= GST_STATE_READY && m_state != State::Error) {
                setState(State::Stopped);
            }
        }
        break;
    case GST_MESSAGE_ASYNC_DONE:
        continueReloadedSeek();
        updateOutputDiagnostics();
        break;
    case GST_MESSAGE_DURATION_CHANGED:
        updatePosition();
        break;
    case GST_MESSAGE_STREAM_START:
        if(m_gaplessQueued.exchange(false)) {
            emit gaplessPendingChanged(false);
            int expectedIndex = -1;
            {
                QMutexLocker lock(&m_gaplessMutex);
                expectedIndex = m_gaplessIndex;
            }
            advanceGapless(expectedIndex);
        }
        break;
    case GST_MESSAGE_TAG:
    case GST_MESSAGE_STREAMS_SELECTED:
        updateSourceDiagnostics(message);
        break;
    case GST_MESSAGE_CLOCK_LOST:
        if(m_state == State::Playing) {
            gst_element_set_state(m_playbin, GST_STATE_PAUSED);
            gst_element_set_state(m_playbin, GST_STATE_PLAYING);
        }
        break;
    case GST_MESSAGE_EOS:
        if(m_gaplessQueued.load()) {
            break;
        }
        if(m_repeatMode == RepeatTrack && m_queue->currentIndex() >= 0) {
            playIndex(m_queue->currentIndex());
        } else if(m_queue->currentIndex() + 1 < m_queue->count()) {
            next();
        } else if(m_repeatMode == RepeatQueue && m_queue->count() > 0) {
            playIndex(0);
        } else {
            stop();
        }
        break;
    case GST_MESSAGE_ELEMENT: {
        const GstStructure *structure = gst_message_get_structure(message);
        if(structure != nullptr && gst_structure_has_name(structure, "level")) {
            const GValue *values = gst_structure_get_value(structure, "rms");
            if(values != nullptr && GST_VALUE_HOLDS_LIST(values) && gst_value_list_get_size(values) > 0) {
                double total = 0.0;
                const guint channels = gst_value_list_get_size(values);
                for(guint index = 0; index < channels; ++index) {
                    total += dbToUnit(g_value_get_double(gst_value_list_get_value(values, index)));
                }
                setAmplitude(total / channels);
            }
        } else if(structure != nullptr && gst_structure_has_name(structure, "missing-plugin")) {
            const gchar *description = gst_structure_get_string(structure, "description");
            m_audioDiagnosticError = description != nullptr
                ? QStringLiteral("Eksik codec veya GStreamer eklentisi: %1")
                      .arg(QString::fromUtf8(description))
                : QStringLiteral("Bu ses biçimi için gerekli GStreamer codec'i bulunamadı.");
            emit audioDiagnosticsChanged();
        }
        break;
    }
    default:
        break;
    }
}

void PlaybackController::loadCurrent(bool startPlaying)
{
    const Track *track = m_queue->trackAt(m_queue->currentIndex());
    if(track == nullptr || m_playbin == nullptr) {
        return;
    }
    cancelPendingSeek();
    clearGaplessPending();
    gst_element_set_state(m_playbin, GST_STATE_READY);
    const QByteArray uri = track->url.toEncoded();
    g_object_set(m_playbin, "uri", uri.constData(), nullptr);
    m_positionMs = 0;
    m_durationMs = track->durationUs / 1000;
    emit positionChanged();
    emit durationChanged();
    setState(State::Loading);
    refreshGaplessCandidate();
    gst_element_set_state(m_playbin, startPlaying ? GST_STATE_PLAYING : GST_STATE_PAUSED);
}

void PlaybackController::advanceGapless(int expectedIndex)
{
    if(expectedIndex < 0 || expectedIndex >= m_queue->count()) {
        return;
    }
    m_queue->setCurrentIndex(expectedIndex);
    m_positionMs = 0;
    const Track *track = m_queue->trackAt(expectedIndex);
    m_durationMs = track ? track->durationUs / 1000 : 0;
    emit positionChanged();
    emit durationChanged();
    updateCurrentTrack();
    refreshGaplessCandidate();
}

void PlaybackController::refreshGaplessCandidate()
{
    QMutexLocker lock(&m_gaplessMutex);
    int nextIndex = m_queue->currentIndex() + 1;
    if(m_repeatMode == RepeatTrack && m_queue->currentIndex() >= 0) {
        nextIndex = m_queue->currentIndex();
    } else if(nextIndex >= m_queue->count() && m_repeatMode == RepeatQueue
              && m_queue->count() > 0) {
        nextIndex = 0;
    }
    const Track *nextTrack = m_queue->trackAt(nextIndex);
    m_gaplessIndex = nextTrack ? nextIndex : -1;
    m_gaplessUri = nextTrack ? nextTrack->url.toEncoded() : QByteArray{};
}

bool PlaybackController::issuePendingSeek()
{
    if(m_playbin == nullptr || m_pendingSeekMs < 0) {
        return false;
    }

    const gint64 target = m_pendingSeekMs * GST_MSECOND;
    bool accepted = gst_element_seek_simple(
        m_playbin, GST_FORMAT_TIME,
        static_cast<GstSeekFlags>(GST_SEEK_FLAG_FLUSH | GST_SEEK_FLAG_ACCURATE), target);
    if(!accepted) {
        accepted = gst_element_seek_simple(
            m_playbin, GST_FORMAT_TIME,
            static_cast<GstSeekFlags>(GST_SEEK_FLAG_FLUSH | GST_SEEK_FLAG_KEY_UNIT), target);
    }
    if(accepted && m_resumeAfterSeek && m_state != State::Playing) {
        gst_element_set_state(m_playbin, GST_STATE_PLAYING);
    } else if(accepted && !m_resumeAfterSeek && m_state == State::Playing) {
        gst_element_set_state(m_playbin, GST_STATE_PAUSED);
    }
    return accepted;
}

void PlaybackController::continueReloadedSeek()
{
    if(!m_seekInProgress || !m_reloadForSeek || m_reloadSeekScheduled || m_playbin == nullptr) {
        return;
    }
    GstState current = GST_STATE_NULL;
    GstState pending = GST_STATE_VOID_PENDING;
    const GstStateChangeReturn stateResult = gst_element_get_state(m_playbin, &current, &pending, 0);
    if((stateResult != GST_STATE_CHANGE_SUCCESS && stateResult != GST_STATE_CHANGE_NO_PREROLL)
       || current != GST_STATE_PLAYING || pending != GST_STATE_VOID_PENDING) {
        return;
    }

    m_reloadSeekScheduled = true;
    QTimer::singleShot(120, this, [this] {
        m_reloadSeekScheduled = false;
        if(!m_seekInProgress || !m_reloadForSeek) {
            return;
        }
        m_reloadForSeek = false;
        if(!issuePendingSeek()) {
            completeSeek(false, m_positionMs, QStringLiteral("Yeniden yüklenen parçada seek reddedildi."));
        }
    });
}

void PlaybackController::completeSeek(bool success, qint64 actualMs, QString error)
{
    if(!m_seekInProgress) {
        return;
    }
    const qint64 requestedMs = m_pendingSeekMs;
    const qint64 queuedSeekMs = m_queuedSeekMs;
    const bool resumeAfterFailure = !success && m_resumeAfterSeek;
    const bool pauseAfterFailure = !success && !m_resumeAfterSeek;
    m_pendingSeekMs = -1;
    m_queuedSeekMs = -1;
    m_reloadForSeek = false;
    m_reloadSeekScheduled = false;
    m_resumeAfterSeek = false;
    m_seekInProgress = false;
    m_seekFence = false;

    if(m_playbin != nullptr) {
        if(m_reloadMuted) {
            g_object_set(m_playbin, "volume", m_volume, nullptr);
            m_reloadMuted = false;
        }
        if(resumeAfterFailure) {
            gst_element_set_state(m_playbin, GST_STATE_PLAYING);
        } else if(pauseAfterFailure) {
            gst_element_set_state(m_playbin, GST_STATE_PAUSED);
        }
    }

    if(m_positionMs != actualMs) {
        m_positionMs = std::max<qint64>(0, actualMs);
        emit positionChanged();
    }
    if(success) {
        if(!m_seekErrorMessage.isEmpty()) {
            m_seekErrorMessage.clear();
            emit seekErrorMessageChanged();
        }
        emit seeked(m_positionMs * 1000);
    } else {
        m_seekErrorMessage = error.isEmpty() ? QStringLiteral("Seek doğrulanamadı; gerçek konuma dönüldü.") : std::move(error);
        emit seekErrorMessageChanged();
    }
    emit seekInProgressChanged();
    emit seekFinished(requestedMs, m_positionMs, success);
    refreshGaplessCandidate();

    if(queuedSeekMs >= 0) {
        m_queuedSeekMs = queuedSeekMs;
        QTimer::singleShot(0, this, [this, queuedSeekMs] {
            if(!m_seekInProgress && m_queuedSeekMs == queuedSeekMs) {
                m_queuedSeekMs = -1;
                seekMs(queuedSeekMs);
            }
        });
    }
}

void PlaybackController::cancelPendingSeek()
{
    if(!m_seekInProgress) {
        m_queuedSeekMs = -1;
        m_seekFence = false;
        return;
    }
    const qint64 requestedMs = m_pendingSeekMs;
    m_pendingSeekMs = -1;
    m_queuedSeekMs = -1;
    m_reloadForSeek = false;
    m_reloadSeekScheduled = false;
    m_resumeAfterSeek = false;
    m_seekInProgress = false;
    m_seekFence = false;
    if(m_reloadMuted && m_playbin != nullptr) {
        g_object_set(m_playbin, "volume", m_volume, nullptr);
        m_reloadMuted = false;
    }
    emit seekInProgressChanged();
    emit seekFinished(requestedMs, m_positionMs, false);
}

bool PlaybackController::clearGaplessPending()
{
    bool wasPending = false;
    {
        QMutexLocker lock(&m_gaplessMutex);
        wasPending = m_gaplessQueued.exchange(false);
    }
    if(wasPending) {
        emit gaplessPendingChanged(false);
    }
    return wasPending;
}

void PlaybackController::updateCurrentTrack()
{
    clearAudioDiagnostics();
    m_errorMessage.clear();
    emit errorMessageChanged();
    if(!m_seekErrorMessage.isEmpty()) {
        m_seekErrorMessage.clear();
        emit seekErrorMessageChanged();
    }
    emit currentTrackChanged();
}

void PlaybackController::clearAudioDiagnostics()
{
    m_audioCodec.clear();
    m_audioOutputFormat.clear();
    m_audioDiagnosticError.clear();
    m_audioBitrateKbps = 0;
    m_audioSourceRate = 0;
    m_audioSourceChannels = 0;
    m_audioOutputRate = 0;
    m_audioOutputChannels = 0;
    m_trackReplayGainTagged = false;
    m_albumReplayGainTagged = false;
    m_trackR128Tagged = false;
    m_albumR128Tagged = false;
    emit audioDiagnosticsChanged();
}

void PlaybackController::updateSourceDiagnostics(GstMessage *message)
{
    if(GST_MESSAGE_TYPE(message) == GST_MESSAGE_TAG) {
        GstTagList *tags = nullptr;
        gst_message_parse_tag(message, &tags);
        if(tags != nullptr) {
            gchar *codec = nullptr;
            if(gst_tag_list_get_string(tags, GST_TAG_AUDIO_CODEC, &codec)) {
                m_audioCodec = QString::fromUtf8(codec);
                g_free(codec);
            }
            guint bitrate = 0;
            if(gst_tag_list_get_uint(tags, GST_TAG_BITRATE, &bitrate)
               || gst_tag_list_get_uint(tags, GST_TAG_NOMINAL_BITRATE, &bitrate)) {
                m_audioBitrateKbps = static_cast<int>(bitrate / 1000);
            }
            double gain = 0.0;
            m_trackReplayGainTagged = m_trackReplayGainTagged
                || gst_tag_list_get_double(tags, GST_TAG_TRACK_GAIN, &gain);
            m_albumReplayGainTagged = m_albumReplayGainTagged
                || gst_tag_list_get_double(tags, GST_TAG_ALBUM_GAIN, &gain);
            m_trackR128Tagged = m_trackR128Tagged
                || gst_tag_list_get_double(tags, GST_TAG_TRACK_GAIN_R128, &gain);
            m_albumR128Tagged = m_albumR128Tagged
                || gst_tag_list_get_double(tags, GST_TAG_ALBUM_GAIN_R128, &gain);
            gst_tag_list_unref(tags);
        }
    } else if(GST_MESSAGE_TYPE(message) == GST_MESSAGE_STREAMS_SELECTED) {
        const guint streamCount = gst_message_streams_selected_get_size(message);
        for(guint index = 0; index < streamCount; ++index) {
            GstStream *stream = gst_message_streams_selected_get_stream(message, index);
            if(stream == nullptr) {
                continue;
            }
            if((gst_stream_get_stream_type(stream) & GST_STREAM_TYPE_AUDIO) != 0) {
                GstCaps *caps = gst_stream_get_caps(stream);
                if(caps != nullptr && gst_caps_get_size(caps) > 0) {
                    const GstStructure *structure = gst_caps_get_structure(caps, 0);
                    if(m_audioCodec.isEmpty()) {
                        m_audioCodec = codecFromCaps(structure);
                    }
                    gst_structure_get_int(structure, "rate", &m_audioSourceRate);
                    gst_structure_get_int(structure, "channels", &m_audioSourceChannels);
                    gst_caps_unref(caps);
                }
            }
            gst_object_unref(stream);
        }
    }
    emit audioDiagnosticsChanged();
}

void PlaybackController::updateOutputDiagnostics()
{
    if(m_playbin == nullptr) {
        return;
    }
    GstElement *sink = nullptr;
    g_object_get(m_playbin, "audio-sink", &sink, nullptr);
    if(sink == nullptr) {
        return;
    }

    if(GstElementFactory *factory = gst_element_get_factory(sink)) {
        const gchar *factoryName = gst_plugin_feature_get_name(GST_PLUGIN_FEATURE(factory));
        m_audioSinkName = QString::fromUtf8(factoryName != nullptr ? factoryName : "");
        if(m_audioSinkName == QStringLiteral("pipewiresink")) {
            m_audioSinkName = QStringLiteral("PipeWire");
        }
    }
    GstPad *pad = gst_element_get_static_pad(sink, "sink");
    if(pad != nullptr) {
        GstCaps *caps = gst_pad_get_current_caps(pad);
        if(caps != nullptr && gst_caps_get_size(caps) > 0) {
            const GstStructure *structure = gst_caps_get_structure(caps, 0);
            const gchar *format = gst_structure_get_string(structure, "format");
            m_audioOutputFormat = QString::fromUtf8(format != nullptr ? format : "");
            gst_structure_get_int(structure, "rate", &m_audioOutputRate);
            gst_structure_get_int(structure, "channels", &m_audioOutputChannels);
            gst_caps_unref(caps);
        }
        gst_object_unref(pad);
    }
    gst_object_unref(sink);
    emit audioDiagnosticsChanged();
}

void PlaybackController::updatePosition()
{
    if(m_playbin == nullptr || m_queue->currentIndex() < 0) {
        return;
    }
    gint64 position = GST_CLOCK_TIME_NONE;
    gint64 duration = GST_CLOCK_TIME_NONE;
    bool positionChanged = false;
    if(gst_element_query_position(m_playbin, GST_FORMAT_TIME, &position) && position >= 0) {
        const qint64 milliseconds = position / GST_MSECOND;
        if(m_seekInProgress && m_pendingSeekMs >= 0) {
            const bool playbackStateRestored = m_resumeAfterSeek ? m_state == State::Playing
                                                                 : m_state == State::Paused;
            if(qAbs(milliseconds - m_pendingSeekMs) <= SeekToleranceMs && playbackStateRestored) {
                completeSeek(true, milliseconds);
                positionChanged = false;
            } else if(m_seekTimer.hasExpired(SeekVerificationTimeoutMs)) {
                completeSeek(false, milliseconds);
                positionChanged = false;
            }
        } else if(milliseconds != m_positionMs) {
            m_positionMs = milliseconds;
            positionChanged = true;
        }
    }
    if(gst_element_query_duration(m_playbin, GST_FORMAT_TIME, &duration) && duration >= 0) {
        const qint64 milliseconds = duration / GST_MSECOND;
        if(milliseconds != m_durationMs) {
            m_durationMs = milliseconds;
            emit durationChanged();
            positionChanged = true;
        }
    }
    if(positionChanged) {
        emit this->positionChanged();
    }
}

void PlaybackController::stabilizeQueuedTransition()
{
    if(!m_gaplessQueued.load()) {
        return;
    }
    if(m_durationMs > 0 && (m_state == State::Playing || m_state == State::Paused)) {
        seekMs(m_positionMs);
    } else {
        clearGaplessPending();
    }
}

void PlaybackController::resetEmptyQueue()
{
    m_positionMs = 0;
    m_durationMs = 0;
    m_restoreSeekMs = -1;
    emit positionChanged();
    emit durationChanged();
    updateCurrentTrack();
    setState(State::Idle);
    refreshGaplessCandidate();
}

void PlaybackController::setState(State state)
{
    if(m_state == state) {
        return;
    }
    m_state = state;
    if(state != State::Playing) {
        setAmplitude(0.0);
    }
    emit stateChanged();
}

void PlaybackController::setError(QString message)
{
    m_errorMessage = std::move(message);
    emit errorMessageChanged();
    setState(State::Error);
}

void PlaybackController::setAmplitude(double value)
{
    const double smoothed = m_amplitude * 0.78 + std::clamp(value, 0.0, 1.0) * 0.22;
    if(qAbs(smoothed - m_amplitude) < 0.001) {
        return;
    }
    m_amplitude = smoothed;
    emit amplitudeChanged();
}

} // namespace RoMusic
