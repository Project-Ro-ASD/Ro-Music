// SPDX-License-Identifier: GPL-3.0-or-later
#include "PlaybackController.h"

#include "metadata/MetadataReader.h"
#include "visual/PaletteExtractor.h"

#include <QFileInfo>
#include <QFutureWatcher>
#include <QMutexLocker>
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

} // namespace

PlaybackController::PlaybackController(QueueModel *queue, QObject *parent, const QString &audioSinkFactory)
    : QObject(parent)
    , m_queue(queue)
{
    gst_init(nullptr, nullptr);
    m_playbin = gst_element_factory_make("playbin3", "ro-music-player");
    if(m_playbin == nullptr) {
        setError(QStringLiteral("GStreamer playbin3 oluşturulamadı."));
        return;
    }

    if(GstElement *filter = createAnalysisFilter()) {
        g_object_set(m_playbin, "audio-filter", filter, nullptr);
    }
    if(!audioSinkFactory.isEmpty()) {
        const QByteArray factoryName = audioSinkFactory.toUtf8();
        GstElement *sink = gst_element_factory_make(factoryName.constData(), "ro-music-audio-sink");
        if(sink == nullptr) {
            gst_object_unref(m_playbin);
            m_playbin = nullptr;
            setError(QStringLiteral("GStreamer ses çıkışı oluşturulamadı: %1").arg(audioSinkFactory));
            return;
        } else {
            if(g_object_class_find_property(G_OBJECT_GET_CLASS(sink), "sync") != nullptr) {
                g_object_set(sink, "sync", TRUE, nullptr);
            }
            g_object_set(m_playbin, "audio-sink", sink, nullptr);
        }
    }
    g_object_set(m_playbin, "volume", m_volume, nullptr);
    g_signal_connect(m_playbin, "about-to-finish", G_CALLBACK(PlaybackController::aboutToFinish), this);
    m_bus = gst_element_get_bus(m_playbin);

    m_busTimer.setInterval(BusIntervalMs);
    m_busTimer.setTimerType(Qt::PreciseTimer);
    connect(&m_busTimer, &QTimer::timeout, this, &PlaybackController::processBus);
    m_busTimer.start();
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
        refreshGaplessCandidate();
        if(playNow && hasNewTracks) {
            m_queue->setCurrentIndex(firstNewIndex);
            updateCurrentTrack();
            loadCurrent(true);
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
    const int nextIndex = m_queue->currentIndex() + 1;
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
    if(m_queue->moveTrack(from, to)) {
        refreshGaplessCandidate();
    }
}

void PlaybackController::clearQueue()
{
    if(m_queue->count() == 0) {
        return;
    }
    cancelPendingSeek();
    clearGaplessPending();
    if(m_playbin != nullptr) {
        gst_element_set_state(m_playbin, GST_STATE_READY);
    }
    m_queue->clear();
    resetEmptyQueue();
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
    m_restoreSeekMs = std::max<qint64>(0, positionMs);
    loadCurrent(false);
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

GstElement *PlaybackController::createAnalysisFilter()
{
    GstElement *bin = gst_bin_new("ro-music-analysis");
    GstElement *convertIn = gst_element_factory_make("audioconvert", nullptr);
    GstElement *level = gst_element_factory_make("level", "ro-music-level");
    GstElement *spectrum = gst_element_factory_make("spectrum", "ro-music-spectrum");
    GstElement *convertOut = gst_element_factory_make("audioconvert", nullptr);
    if(bin == nullptr || convertIn == nullptr || level == nullptr || spectrum == nullptr || convertOut == nullptr) {
        for(GstElement *element : {convertIn, level, spectrum, convertOut}) {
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
    gst_bin_add_many(GST_BIN(bin), convertIn, level, spectrum, convertOut, nullptr);
    if(!gst_element_link_many(convertIn, level, spectrum, convertOut, nullptr)) {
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
        setError(error != nullptr ? QString::fromUtf8(error->message) : QStringLiteral("Bilinmeyen GStreamer hatası"));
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
                if(pending == GST_STATE_VOID_PENDING) {
                    continueReloadedSeek();
                }
            } else if(newState == GST_STATE_PAUSED) {
                setState(State::Paused);
                if(m_restoreSeekMs >= 0) {
                    const qint64 restorePosition = std::exchange(m_restoreSeekMs, -1);
                    if(restorePosition > 0) {
                        QMetaObject::invokeMethod(this, [this, restorePosition] {
                            seekMs(restorePosition);
                        }, Qt::QueuedConnection);
                    }
                }
            } else if(newState <= GST_STATE_READY && m_state != State::Error) {
                setState(State::Stopped);
            }
        }
        break;
    case GST_MESSAGE_ASYNC_DONE:
        continueReloadedSeek();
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
    case GST_MESSAGE_EOS:
        if(m_gaplessQueued.load()) {
            break;
        }
        if(m_queue->currentIndex() + 1 < m_queue->count()) {
            next();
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
    const int nextIndex = m_queue->currentIndex() + 1;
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
    m_errorMessage.clear();
    emit errorMessageChanged();
    if(!m_seekErrorMessage.isEmpty()) {
        m_seekErrorMessage.clear();
        emit seekErrorMessageChanged();
    }
    emit currentTrackChanged();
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
