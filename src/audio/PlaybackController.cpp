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
#include <gst/controller/gstdirectcontrolbinding.h>
#include <gst/controller/gstinterpolationcontrolsource.h>
#include <gst/controller/gsttimedvaluecontrolsource.h>

#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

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
    m_crossfadeChannelPrefix = QStringLiteral("ro-music-%1")
        .arg(reinterpret_cast<quintptr>(this), 0, 16);
    m_replayGainAvailable = elementFactoryAvailable("rgvolume")
        && elementFactoryAvailable("rglimiter");
    m_equalizerAvailable = elementFactoryAvailable("equalizer-10bands")
        && elementFactoryAvailable("volume") && elementFactoryAvailable("rglimiter");
    m_audioRouterAvailable = elementFactoryAvailable("interaudiosink")
        && elementFactoryAvailable("interaudiosrc")
        && elementFactoryAvailable("audiomixer")
        && elementFactoryAvailable("audioresample")
        && elementFactoryAvailable("volume");
    m_crossfadeAvailable = m_audioRouterAvailable;
    m_playbin = gst_element_factory_make("playbin3", "ro-music-player");
    if(m_playbin == nullptr) {
        setError(QStringLiteral("GStreamer playbin3 oluşturulamadı."));
        return;
    }

    if(GstElement *filter = createAudioFilter(ReplayGainOff, m_equalizerAvailable,
                                              m_equalizerEnabled, m_equalizerGains)) {
        g_object_set(m_playbin, "audio-filter", filter, nullptr);
    }
    if(m_audioRouterAvailable) {
        m_outputPipeline = createOutputPipeline({}, &m_outputBus);
        if(m_outputPipeline == nullptr || m_outputBus == nullptr) {
            m_audioRouterAvailable = false;
            m_crossfadeAvailable = false;
        }
    }
    GstElement *sink = m_audioRouterAvailable ? createDeckSink(m_activeDeckSlot)
                                              : createAudioSink({});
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
    if(m_outputPipeline != nullptr) {
        gst_element_set_state(m_outputPipeline, (outputShouldRun() ? GST_STATE_PLAYING : GST_STATE_PAUSED));
    }

    m_busTimer.setInterval(BusIntervalMs);
    m_busTimer.setTimerType(Qt::PreciseTimer);
    connect(&m_busTimer, &QTimer::timeout, this, [this] { processBus(); });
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
    cancelCrossfade();
    if(m_playbin != nullptr) {
        gst_element_set_state(m_playbin, GST_STATE_NULL);
    }
    if(m_bus != nullptr) {
        gst_object_unref(m_bus);
    }
    if(m_playbin != nullptr) {
        gst_object_unref(m_playbin);
    }
    if(m_outputPipeline != nullptr) {
        gst_element_set_state(m_outputPipeline, GST_STATE_NULL);
    }
    if(m_outputBus != nullptr) {
        gst_object_unref(m_outputBus);
    }
    if(m_outputPipeline != nullptr) {
        gst_object_unref(m_outputPipeline);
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
    if(m_crossfadeIncoming != nullptr) {
        g_object_set(m_crossfadeIncoming, "volume", m_volume, nullptr);
    }
    if(m_crossfadeOutgoing != nullptr && m_crossfadeOutgoing != m_playbin) {
        g_object_set(m_crossfadeOutgoing, "volume", m_volume, nullptr);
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

bool PlaybackController::equalizerAvailable() const { return m_equalizerAvailable; }
bool PlaybackController::equalizerEnabled() const { return m_equalizerEnabled; }
int PlaybackController::equalizerPreset() const { return static_cast<int>(m_equalizerPreset); }

QVariantList PlaybackController::equalizerBandGains() const
{
    QVariantList result;
    result.reserve(static_cast<qsizetype>(m_equalizerGains.size()));
    for(const double gain : m_equalizerGains) {
        result.append(gain);
    }
    return result;
}

QString PlaybackController::equalizerDescription() const
{
    if(!m_equalizerAvailable) {
        return QStringLiteral("10 bant equalizer için gerekli GStreamer eklentileri bulunamadı");
    }
    if(!m_equalizerEnabled) {
        return QStringLiteral("Kapalı — bütün frekans bantları 0 dB");
    }
    static const QStringList presetNames{
        QStringLiteral("Düz"), QStringLiteral("Bas güçlendirme"),
        QStringLiteral("Tiz güçlendirme"), QStringLiteral("Vokal"),
        QStringLiteral("Rock"), QStringLiteral("Elektronik"),
        QStringLiteral("Klasik"), QStringLiteral("Özel"),
    };
    const double maximumBoost = *std::max_element(m_equalizerGains.cbegin(),
                                                   m_equalizerGains.cend());
    const QString limiterState = m_replayGainMode == ReplayGainOff
        ? QStringLiteral("otomatik taşma payı") : QStringLiteral("tepe sınırlayıcı açık");
    return QStringLiteral("%1 • otomatik ön kazanç %2 dB • %3")
        .arg(presetNames.at(static_cast<int>(m_equalizerPreset)))
        .arg(-std::max(0.0, maximumBoost), 0, 'f', 1)
        .arg(limiterState);
}

bool PlaybackController::setEqualizerEnabled(bool enabled)
{
    if(enabled && !m_equalizerAvailable) {
        m_audioDiagnosticError = QStringLiteral(
            "Equalizer açılamadı: equalizer-10bands veya rglimiter eklentisi eksik.");
        emit audioDiagnosticsChanged();
        return false;
    }
    if(enabled == m_equalizerEnabled) {
        return true;
    }
    m_equalizerEnabled = enabled;
    if(!applyEqualizerToFilter()) {
        m_equalizerEnabled = !enabled;
        applyEqualizerToFilter();
        m_audioDiagnosticError = QStringLiteral("Equalizer ses hattına uygulanamadı.");
        emit audioDiagnosticsChanged();
        return false;
    }
    m_audioDiagnosticError.clear();
    emit equalizerChanged();
    emit audioDiagnosticsChanged();
    return true;
}

bool PlaybackController::setEqualizerPreset(int preset)
{
    const auto normalized = static_cast<EqualizerPreset>(std::clamp(preset, 0, 7));
    if(normalized != EqualizerCustom) {
        m_equalizerGains = equalizerPresetGains(normalized);
    }
    m_equalizerPreset = normalized;
    if(!applyEqualizerToFilter()) {
        return false;
    }
    emit equalizerChanged();
    emit audioDiagnosticsChanged();
    return true;
}

bool PlaybackController::setEqualizerBandGain(int band, double gainDb)
{
    if(band < 0 || band >= static_cast<int>(m_equalizerGains.size())
       || !std::isfinite(gainDb)) {
        return false;
    }
    m_equalizerGains.at(static_cast<std::size_t>(band)) = std::clamp(gainDb, -12.0, 12.0);
    m_equalizerPreset = EqualizerCustom;
    if(!applyEqualizerToFilter()) {
        return false;
    }
    emit equalizerChanged();
    emit audioDiagnosticsChanged();
    return true;
}

void PlaybackController::setEqualizerSettings(bool enabled, int preset,
                                              const QVariantList &bandGains)
{
    const auto normalizedPreset = static_cast<EqualizerPreset>(std::clamp(preset, 0, 7));
    if(normalizedPreset == EqualizerCustom) {
        for(std::size_t index = 0; index < m_equalizerGains.size(); ++index) {
            const double value = index < static_cast<std::size_t>(bandGains.size())
                ? bandGains.at(static_cast<qsizetype>(index)).toDouble() : 0.0;
            m_equalizerGains.at(index) = std::clamp(value, -12.0, 12.0);
        }
    } else {
        m_equalizerGains = equalizerPresetGains(normalizedPreset);
    }
    m_equalizerPreset = normalizedPreset;
    m_equalizerEnabled = enabled && m_equalizerAvailable;
    applyEqualizerToFilter();
    emit equalizerChanged();
    emit audioDiagnosticsChanged();
}

bool PlaybackController::crossfadeAvailable() const { return m_crossfadeAvailable; }
int PlaybackController::crossfadeMode() const { return static_cast<int>(m_crossfadeMode); }
int PlaybackController::crossfadeDurationSeconds() const { return m_crossfadeDurationSeconds; }
bool PlaybackController::crossfadeActive() const { return m_crossfadeActive; }

quint64 PlaybackController::renderedOutputBufferCount() const
{
    GstElement *sink = nullptr;
    if(m_audioRouterAvailable && m_outputPipeline != nullptr) {
        sink = gst_bin_get_by_name(GST_BIN(m_outputPipeline), "ro-music-audio-sink");
    } else if(m_playbin != nullptr) {
        g_object_get(m_playbin, "audio-sink", &sink, nullptr);
    }
    if(sink == nullptr) {
        return 0;
    }
    guint64 rendered = 0;
    if(g_object_class_find_property(G_OBJECT_GET_CLASS(sink), "stats") != nullptr) {
        GstStructure *stats = nullptr;
        g_object_get(sink, "stats", &stats, nullptr);
        if(stats != nullptr) {
            gst_structure_get_uint64(stats, "rendered", &rendered);
            gst_structure_free(stats);
        }
    }
    gst_object_unref(sink);
    return static_cast<quint64>(rendered);
}

bool PlaybackController::setCrossfadeMode(int mode)
{
    const auto normalized = static_cast<CrossfadeMode>(std::clamp(mode, 0, 3));
    if(normalized != CrossfadeOff && !m_crossfadeAvailable) {
        m_audioDiagnosticError = QStringLiteral(
            "Çapraz geçiş açılamadı: GStreamer volume denetimi bulunamadı.");
        emit audioDiagnosticsChanged();
        return false;
    }
    if(normalized == m_crossfadeMode) {
        return true;
    }
    if(m_crossfadeActive) {
        cancelCrossfade();
    }
    m_crossfadeMode = normalized;
    m_automaticCrossfadeSuppressed = false;
    refreshGaplessCandidate();
    emit crossfadeSettingsChanged();
    return true;
}

void PlaybackController::setCrossfadeDurationSeconds(int seconds)
{
    const int normalized = std::clamp(seconds, 1, 12);
    if(normalized == m_crossfadeDurationSeconds) {
        return;
    }
    m_crossfadeDurationSeconds = normalized;
    emit crossfadeSettingsChanged();
}

void PlaybackController::setCrossfadeSettings(int mode, int durationSeconds)
{
    m_crossfadeDurationSeconds = std::clamp(durationSeconds, 1, 12);
    const auto normalized = static_cast<CrossfadeMode>(std::clamp(mode, 0, 3));
    m_crossfadeMode = normalized != CrossfadeOff && !m_crossfadeAvailable
        ? CrossfadeOff : normalized;
    m_automaticCrossfadeSuppressed = false;
    refreshGaplessCandidate();
    emit crossfadeSettingsChanged();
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
    if(m_crossfadeActive) {
        cancelCrossfade();
    }

    GstElement *filter = createAudioFilter(normalized, m_equalizerAvailable,
                                           m_equalizerEnabled, m_equalizerGains);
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
    if(m_crossfadeIncoming != nullptr) {
        gst_element_set_state(m_crossfadeIncoming, GST_STATE_PLAYING);
    }
    if(m_crossfadeOutgoing != nullptr && m_crossfadeOutgoing != m_playbin) {
        gst_element_set_state(m_crossfadeOutgoing, GST_STATE_PLAYING);
    }
}

void PlaybackController::pause()
{
    if(m_playbin != nullptr) {
        gst_element_set_state(m_playbin, GST_STATE_PAUSED);
    }
    if(m_crossfadeIncoming != nullptr) {
        gst_element_set_state(m_crossfadeIncoming, GST_STATE_PAUSED);
    }
    if(m_crossfadeOutgoing != nullptr && m_crossfadeOutgoing != m_playbin) {
        gst_element_set_state(m_crossfadeOutgoing, GST_STATE_PAUSED);
    }
}

void PlaybackController::playPause()
{
    m_state == State::Playing ? pause() : play();
}

void PlaybackController::stop()
{
    cancelCrossfade();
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
    const bool manualCrossfade = m_crossfadeMode == CrossfadeManual
        || m_crossfadeMode == CrossfadeAutomaticAndManual;
    if(index != m_queue->currentIndex() && manualCrossfade && m_state == State::Playing
       && startCrossfade(index, false)) {
        return;
    }
    playIndexDirect(index);
}

void PlaybackController::playIndexDirect(int index)
{
    if(index < 0 || index >= m_queue->count()) {
        return;
    }
    cancelCrossfade();
    cancelPendingSeek();
    clearGaplessPending();
    m_queue->setCurrentIndex(index);
    updateCurrentTrack();
    m_automaticCrossfadeSuppressed = false;
    m_lastObservedPositionMs = 0;
    loadCurrent(true);
}

int PlaybackController::nextQueueIndex() const
{
    int index = m_queue->currentIndex() + 1;
    if(index >= m_queue->count() && m_repeatMode == RepeatQueue && m_queue->count() > 1) {
        index = 0;
    }
    return index >= 0 && index < m_queue->count() ? index : -1;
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
    if(m_crossfadeActive) {
        cancelCrossfade();
    }
    const qint64 configuredWindow = static_cast<qint64>(m_crossfadeDurationSeconds) * 1000;
    const qint64 automaticWindow = std::min(configuredWindow, m_durationMs / 2);
    m_automaticCrossfadeSuppressed = automaticWindow > 0
        && milliseconds >= m_durationMs - automaticWindow;
    m_lastObservedPositionMs = milliseconds;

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
    const bool automaticCrossfade = self->m_crossfadeMode == CrossfadeAutomatic
        || self->m_crossfadeMode == CrossfadeAutomaticAndManual;
    if(self->m_crossfadeActive || automaticCrossfade || self->m_seekFence.load()
       || self->m_gaplessUri.isEmpty() || self->m_gaplessIndex < 0) {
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

GstElement *PlaybackController::createCrossfadeDeck(const QUrl &url, double initialGain,
                                                    GstBus **busOut)
{
    if(busOut == nullptr || !url.isValid()) {
        return nullptr;
    }
    *busOut = nullptr;
    GstElement *playbin = gst_element_factory_make("playbin3", "ro-music-crossfade-deck");
    if(playbin == nullptr) {
        return nullptr;
    }
    GstElement *filter = createAudioFilter(m_replayGainMode, m_equalizerAvailable,
                                           m_equalizerEnabled, m_equalizerGains,
                                           initialGain);
    GstElement *sink = createDeckSink(1 - m_activeDeckSlot);
    if(filter == nullptr || sink == nullptr) {
        if(filter != nullptr) {
            gst_object_unref(filter);
        }
        if(sink != nullptr) {
            gst_object_unref(sink);
        }
        gst_object_unref(playbin);
        return nullptr;
    }

    const QByteArray encodedUrl = url.toEncoded();
    g_object_set(playbin,
                 "uri", encodedUrl.constData(),
                 "audio-filter", filter,
                 "audio-sink", sink,
                 "volume", m_volume,
                 nullptr);
    g_signal_connect(playbin, "about-to-finish",
                     G_CALLBACK(PlaybackController::aboutToFinish), this);
    *busOut = gst_element_get_bus(playbin);
    if(*busOut == nullptr) {
        gst_object_unref(playbin);
        return nullptr;
    }
    return playbin;
}

bool PlaybackController::setCrossfadeGainImmediate(GstElement *playbin, double gain)
{
    if(playbin == nullptr) {
        return false;
    }
    GstElement *filter = nullptr;
    g_object_get(playbin, "audio-filter", &filter, nullptr);
    if(filter == nullptr || !GST_IS_BIN(filter)) {
        if(filter != nullptr) {
            gst_object_unref(filter);
        }
        return false;
    }
    GstElement *volume = gst_bin_get_by_name(GST_BIN(filter), "ro-music-crossfade-gain");
    gst_object_unref(filter);
    if(volume == nullptr) {
        return false;
    }
    GstControlBinding *binding = gst_object_get_control_binding(GST_OBJECT(volume), "volume");
    if(binding != nullptr) {
        gst_object_remove_control_binding(GST_OBJECT(volume), binding);
        gst_object_unref(binding);
    }
    g_object_set(volume, "volume", std::clamp(gain, 0.0, 1.0), nullptr);
    gst_object_unref(volume);
    return true;
}

bool PlaybackController::scheduleCrossfadeGain(GstElement *playbin, double from, double to,
                                               qint64 durationMs,
                                               bool fromCurrentRunningTime)
{
    if(playbin == nullptr || durationMs <= 0) {
        return false;
    }
    GstElement *filter = nullptr;
    g_object_get(playbin, "audio-filter", &filter, nullptr);
    if(filter == nullptr || !GST_IS_BIN(filter)) {
        if(filter != nullptr) {
            gst_object_unref(filter);
        }
        return false;
    }
    GstElement *volume = gst_bin_get_by_name(GST_BIN(filter), "ro-music-crossfade-gain");
    gst_object_unref(filter);
    if(volume == nullptr) {
        return false;
    }

    GstControlBinding *oldBinding = gst_object_get_control_binding(GST_OBJECT(volume), "volume");
    if(oldBinding != nullptr) {
        gst_object_remove_control_binding(GST_OBJECT(volume), oldBinding);
        gst_object_unref(oldBinding);
    }
    g_object_set(volume, "volume", std::clamp(from, 0.0, 1.0), nullptr);

    GstControlSource *source = gst_interpolation_control_source_new();
    if(source == nullptr) {
        gst_object_unref(volume);
        return false;
    }
    g_object_set(source, "mode", GST_INTERPOLATION_MODE_LINEAR, nullptr);
    GstControlBinding *binding = gst_direct_control_binding_new_absolute(
        GST_OBJECT(volume), "volume", source);
    const GstClockTime start = fromCurrentRunningTime
        ? gst_element_get_current_running_time(playbin) : 0;
    const GstClockTime safeStart = GST_CLOCK_TIME_IS_VALID(start) ? start : 0;
    const bool pointsAdded = gst_timed_value_control_source_set(
        GST_TIMED_VALUE_CONTROL_SOURCE(source), safeStart, std::clamp(from, 0.0, 1.0))
        && gst_timed_value_control_source_set(
            GST_TIMED_VALUE_CONTROL_SOURCE(source),
            safeStart + static_cast<GstClockTime>(durationMs) * GST_MSECOND,
            std::clamp(to, 0.0, 1.0));
    const bool bindingAdded = binding != nullptr
        && gst_object_add_control_binding(GST_OBJECT(volume), binding);
    if(binding != nullptr && !bindingAdded) {
        gst_object_unref(binding);
    }
    gst_object_unref(source);
    gst_object_unref(volume);
    return pointsAdded && bindingAdded;
}

bool PlaybackController::startCrossfade(int targetIndex, bool automatic)
{
    if(m_crossfadeActive || !m_crossfadeAvailable || m_playbin == nullptr
       || targetIndex < 0 || targetIndex >= m_queue->count()
       || targetIndex == m_queue->currentIndex() || m_state != State::Playing) {
        return false;
    }
    const Track *target = m_queue->trackAt(targetIndex);
    if(target == nullptr) {
        return false;
    }

    qint64 effectiveDuration = static_cast<qint64>(m_crossfadeDurationSeconds) * 1000;
    if(target->durationUs > 0) {
        effectiveDuration = std::min(effectiveDuration, target->durationUs / 2000);
    }
    if(automatic && m_durationMs > m_positionMs) {
        effectiveDuration = std::min(effectiveDuration, m_durationMs - m_positionMs);
    }
    effectiveDuration = std::max<qint64>(250, effectiveDuration);

    GstBus *incomingBus = nullptr;
    GstElement *incoming = createCrossfadeDeck(target->url, 0.0, &incomingBus);
    if(incoming == nullptr || incomingBus == nullptr) {
        m_audioDiagnosticError = QStringLiteral(
            "Çapraz geçiş için ikinci ses kolu hazırlanamadı; normal geçiş kullanılacak.");
        emit audioDiagnosticsChanged();
        return false;
    }
    if(!scheduleCrossfadeGain(m_playbin, 1.0, 0.0, effectiveDuration, true)
       || !scheduleCrossfadeGain(incoming, 0.0, 1.0, effectiveDuration, false)) {
        gst_element_set_state(incoming, GST_STATE_NULL);
        gst_object_unref(incomingBus);
        gst_object_unref(incoming);
        setCrossfadeGainImmediate(m_playbin, 1.0);
        m_audioDiagnosticError = QStringLiteral(
            "Çapraz geçiş ses rampaları kurulamadı; normal geçiş kullanılacak.");
        emit audioDiagnosticsChanged();
        return false;
    }

    cancelPendingSeek();
    clearGaplessPending();
    m_seekFence = true;
    m_crossfadeIncoming = incoming;
    m_crossfadeIncomingBus = incomingBus;
    m_crossfadeTargetIndex = targetIndex;
    m_crossfadeEffectiveDurationMs = effectiveDuration;
    m_crossfadePromoted = false;
    m_crossfadeActive = true;
    syncOutputPipelineState();
    if(gst_element_set_state(incoming, GST_STATE_PLAYING) == GST_STATE_CHANGE_FAILURE) {
        cancelCrossfade();
        m_audioDiagnosticError = QStringLiteral(
            "İkinci parça başlatılamadı; mevcut parça kesilmeden devam ediyor.");
        emit audioDiagnosticsChanged();
        return false;
    }
    m_audioDiagnosticError.clear();
    emit audioDiagnosticsChanged();
    emit crossfadeActiveChanged();
    return true;
}

void PlaybackController::promoteCrossfadeIncoming()
{
    if(!m_crossfadeActive || m_crossfadePromoted || m_crossfadeIncoming == nullptr
       || m_crossfadeIncomingBus == nullptr) {
        return;
    }
    m_crossfadeOutgoing = m_playbin;
    m_crossfadeOutgoingBus = m_bus;
    m_playbin = std::exchange(m_crossfadeIncoming, nullptr);
    m_bus = std::exchange(m_crossfadeIncomingBus, nullptr);
    m_activeDeckSlot = 1 - m_activeDeckSlot;
    m_crossfadePromoted = true;
    m_queue->setCurrentIndex(m_crossfadeTargetIndex);
    const Track *track = m_queue->trackAt(m_crossfadeTargetIndex);
    m_durationMs = track != nullptr ? track->durationUs / 1000 : 0;
    updateCurrentTrack();
    updatePosition();
    emit durationChanged();
    refreshGaplessCandidate();
}

void PlaybackController::finishCrossfade()
{
    if(!m_crossfadeActive) {
        return;
    }
    if(!m_crossfadePromoted) {
        promoteCrossfadeIncoming();
    }
    if(m_crossfadeOutgoing != nullptr) {
        gst_element_set_state(m_crossfadeOutgoing, GST_STATE_NULL);
    }
    if(m_crossfadeOutgoingBus != nullptr) {
        gst_object_unref(m_crossfadeOutgoingBus);
    }
    if(m_crossfadeOutgoing != nullptr) {
        gst_object_unref(m_crossfadeOutgoing);
    }
    m_crossfadeOutgoing = nullptr;
    m_crossfadeOutgoingBus = nullptr;
    setCrossfadeGainImmediate(m_playbin, 1.0);
    m_crossfadeActive = false;
    m_crossfadePromoted = false;
    m_crossfadeTargetIndex = -1;
    syncOutputPipelineState();
    m_crossfadeEffectiveDurationMs = 0;
    m_seekFence = false;
    m_automaticCrossfadeSuppressed = false;
    emit crossfadeActiveChanged();
    refreshGaplessCandidate();
}

void PlaybackController::cancelCrossfade()
{
    if(!m_crossfadeActive) {
        return;
    }
    if(m_crossfadePromoted) {
        finishCrossfade();
        return;
    }
    if(m_crossfadeIncoming != nullptr) {
        gst_element_set_state(m_crossfadeIncoming, GST_STATE_NULL);
    }
    if(m_crossfadeIncomingBus != nullptr) {
        gst_object_unref(m_crossfadeIncomingBus);
    }
    if(m_crossfadeIncoming != nullptr) {
        gst_object_unref(m_crossfadeIncoming);
    }
    m_crossfadeIncoming = nullptr;
    m_crossfadeIncomingBus = nullptr;
    setCrossfadeGainImmediate(m_playbin, 1.0);
    m_crossfadeActive = false;
    m_crossfadePromoted = false;
    m_crossfadeTargetIndex = -1;
    syncOutputPipelineState();
    m_crossfadeEffectiveDurationMs = 0;
    m_seekFence = false;
    emit crossfadeActiveChanged();
    refreshGaplessCandidate();
}

void PlaybackController::updateCrossfade()
{
    if(!m_crossfadeActive) {
        return;
    }
    GstElement *incoming = m_crossfadePromoted ? m_playbin : m_crossfadeIncoming;
    if(incoming == nullptr) {
        cancelCrossfade();
        return;
    }
    gint64 incomingPosition = GST_CLOCK_TIME_NONE;
    if(!gst_element_query_position(incoming, GST_FORMAT_TIME, &incomingPosition)
       || incomingPosition < 0) {
        return;
    }
    const qint64 incomingMs = incomingPosition / GST_MSECOND;
    if(!m_crossfadePromoted && incomingMs >= m_crossfadeEffectiveDurationMs / 2) {
        promoteCrossfadeIncoming();
    }
    if(incomingMs >= m_crossfadeEffectiveDurationMs) {
        finishCrossfade();
    }
}

std::array<double, 10> PlaybackController::equalizerPresetGains(EqualizerPreset preset)
{
    switch(preset) {
    case EqualizerBass:
        return {6.0, 5.0, 4.0, 2.0, 0.0, -1.0, -2.0, -2.0, -1.0, 0.0};
    case EqualizerTreble:
        return {-2.0, -2.0, -1.0, 0.0, 1.0, 2.0, 3.0, 4.0, 5.0, 5.0};
    case EqualizerVocal:
        return {-3.0, -2.0, -1.0, 1.0, 3.0, 4.0, 4.0, 2.0, 0.0, -1.0};
    case EqualizerRock:
        return {4.0, 3.0, 2.0, 0.0, -1.0, 1.0, 3.0, 4.0, 4.0, 3.0};
    case EqualizerElectronic:
        return {5.0, 4.0, 2.0, 0.0, -2.0, 1.0, 2.0, 4.0, 5.0, 4.0};
    case EqualizerClassical:
        return {2.0, 1.0, 0.0, 0.0, -1.0, 0.0, 1.0, 2.0, 3.0, 3.0};
    case EqualizerFlat:
    case EqualizerCustom:
        return {};
    }
    return {};
}

bool PlaybackController::applyEqualizerToFilter()
{
    bool applied = applyEqualizerToFilter(m_playbin);
    if(m_crossfadeIncoming != nullptr) {
        applied = applyEqualizerToFilter(m_crossfadeIncoming) && applied;
    }
    if(m_crossfadeOutgoing != nullptr && m_crossfadeOutgoing != m_playbin) {
        applied = applyEqualizerToFilter(m_crossfadeOutgoing) && applied;
    }
    return applied;
}

bool PlaybackController::applyEqualizerToFilter(GstElement *playbin)
{
    if(playbin == nullptr) {
        return false;
    }
    if(!m_equalizerAvailable) {
        return !m_equalizerEnabled;
    }

    GstElement *filter = nullptr;
    g_object_get(playbin, "audio-filter", &filter, nullptr);
    if(filter == nullptr || !GST_IS_BIN(filter)) {
        if(filter != nullptr) {
            gst_object_unref(filter);
        }
        return false;
    }

    GstElement *equalizer = gst_bin_get_by_name(GST_BIN(filter), "ro-music-equalizer");
    GstElement *preamp = gst_bin_get_by_name(GST_BIN(filter), "ro-music-equalizer-preamp");
    GstElement *limiter = gst_bin_get_by_name(GST_BIN(filter), "ro-music-output-limiter");
    if(equalizer == nullptr || preamp == nullptr || limiter == nullptr) {
        for(GstElement *element : {equalizer, preamp, limiter}) {
            if(element != nullptr) {
                gst_object_unref(element);
            }
        }
        gst_object_unref(filter);
        return false;
    }

    double maximumBoost = 0.0;
    for(std::size_t index = 0; index < m_equalizerGains.size(); ++index) {
        const double gain = m_equalizerEnabled ? m_equalizerGains.at(index) : 0.0;
        maximumBoost = std::max(maximumBoost, gain);
        const QByteArray propertyName = QByteArrayLiteral("band") + QByteArray::number(index);
        g_object_set(equalizer, propertyName.constData(), gain, nullptr);
    }
    g_object_set(preamp, "volume", dbToUnit(-maximumBoost), nullptr);
    g_object_set(limiter, "enabled", m_replayGainMode != ReplayGainOff, nullptr);

    gst_object_unref(equalizer);
    gst_object_unref(preamp);
    gst_object_unref(limiter);
    gst_object_unref(filter);
    return true;
}

GstElement *PlaybackController::createAudioFilter(
    ReplayGainMode mode, bool equalizerAvailable, bool equalizerEnabled,
    const std::array<double, 10> &equalizerGains, double crossfadeGain)
{
    GstElement *bin = gst_bin_new("ro-music-analysis");
    GstElement *convertIn = gst_element_factory_make("audioconvert", nullptr);
    const bool needsFloat = mode != ReplayGainOff || equalizerAvailable;
    GstElement *floatCaps = needsFloat ? gst_element_factory_make("capsfilter", nullptr) : nullptr;
    GstElement *gain = mode == ReplayGainOff
        ? nullptr : gst_element_factory_make("rgvolume", "ro-music-replaygain");
    GstElement *preamp = equalizerAvailable
        ? gst_element_factory_make("volume", "ro-music-equalizer-preamp") : nullptr;
    GstElement *equalizer = equalizerAvailable
        ? gst_element_factory_make("equalizer-10bands", "ro-music-equalizer") : nullptr;
    const bool needsLimiter = mode != ReplayGainOff || equalizerAvailable;
    GstElement *limiter = needsLimiter
        ? gst_element_factory_make("rglimiter", "ro-music-output-limiter") : nullptr;
    GstElement *level = gst_element_factory_make("level", "ro-music-level");
    GstElement *spectrum = gst_element_factory_make("spectrum", "ro-music-spectrum");
    GstElement *crossfadeVolume = gst_element_factory_make(
        "volume", "ro-music-crossfade-gain");
    GstElement *convertOut = gst_element_factory_make("audioconvert", nullptr);
    const bool replayGainMissing = mode != ReplayGainOff
        && (floatCaps == nullptr || gain == nullptr || limiter == nullptr);
    const bool equalizerMissing = equalizerAvailable
        && (floatCaps == nullptr || preamp == nullptr || equalizer == nullptr || limiter == nullptr);
    if(bin == nullptr || convertIn == nullptr || level == nullptr || spectrum == nullptr
       || crossfadeVolume == nullptr
       || convertOut == nullptr || replayGainMissing || equalizerMissing) {
        for(GstElement *element : {convertIn, floatCaps, gain, preamp, equalizer,
                                   limiter, level, spectrum, crossfadeVolume, convertOut}) {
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
    g_object_set(crossfadeVolume, "volume", std::clamp(crossfadeGain, 0.0, 1.0), nullptr);
    if(needsFloat) {
        GstCaps *caps = gst_caps_new_simple("audio/x-raw", "format", G_TYPE_STRING, "F32LE", nullptr);
        g_object_set(floatCaps, "caps", caps, nullptr);
        gst_caps_unref(caps);
    }
    if(gain != nullptr) {
        g_object_set(gain,
                     "album-mode", mode == ReplayGainAlbum,
                     "fallback-gain", 0.0,
                     "headroom", 0.0,
                     "pre-amp", 0.0,
                     nullptr);
    }
    double maximumBoost = 0.0;
    if(equalizer != nullptr && preamp != nullptr) {
        for(std::size_t index = 0; index < equalizerGains.size(); ++index) {
            const double bandGain = equalizerEnabled ? equalizerGains.at(index) : 0.0;
            maximumBoost = std::max(maximumBoost, bandGain);
            const QByteArray propertyName = QByteArrayLiteral("band") + QByteArray::number(index);
            g_object_set(equalizer, propertyName.constData(), bandGain, nullptr);
        }
        g_object_set(preamp, "volume", dbToUnit(-maximumBoost), nullptr);
    }
    if(limiter != nullptr) {
        g_object_set(limiter, "enabled", mode != ReplayGainOff, nullptr);
    }

    std::vector<GstElement *> chain{convertIn};
    for(GstElement *element : {floatCaps, gain, preamp, equalizer, limiter}) {
        if(element != nullptr) {
            chain.push_back(element);
        }
    }
    chain.push_back(level);
    chain.push_back(spectrum);
    chain.push_back(crossfadeVolume);
    chain.push_back(convertOut);
    for(GstElement *element : chain) {
        gst_bin_add(GST_BIN(bin), element);
    }
    bool linked = true;
    for(std::size_t index = 1; index < chain.size(); ++index) {
        linked = gst_element_link(chain.at(index - 1), chain.at(index)) && linked;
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

GstElement *PlaybackController::createDeckSink(int slot) const
{
    if(!m_audioRouterAvailable || slot < 0 || slot > 1) {
        return nullptr;
    }
    GstElement *sink = gst_element_factory_make(
        "interaudiosink", slot == 0 ? "ro-music-deck-a-sink" : "ro-music-deck-b-sink");
    if(sink == nullptr) {
        return nullptr;
    }
    const QByteArray channel = QStringLiteral("%1-deck-%2")
        .arg(m_crossfadeChannelPrefix).arg(slot).toUtf8();
    g_object_set(sink,
                 "channel", channel.constData(),
                 "sync", TRUE,
                 nullptr);
    return sink;
}

GstElement *PlaybackController::createOutputPipeline(const QString &deviceId,
                                                     GstBus **busOut) const
{
    if(busOut == nullptr) {
        return nullptr;
    }
    *busOut = nullptr;
    GstElement *pipeline = gst_pipeline_new("ro-music-output-pipeline");
    GstElement *sourceA = gst_element_factory_make("interaudiosrc", "ro-music-deck-a-source");
    GstElement *sourceB = gst_element_factory_make("interaudiosrc", "ro-music-deck-b-source");
    GstElement *queueA = gst_element_factory_make("queue", nullptr);
    GstElement *queueB = gst_element_factory_make("queue", nullptr);
    GstElement *convertA = gst_element_factory_make("audioconvert", nullptr);
    GstElement *convertB = gst_element_factory_make("audioconvert", nullptr);
    GstElement *resampleA = gst_element_factory_make("audioresample", nullptr);
    GstElement *resampleB = gst_element_factory_make("audioresample", nullptr);
    GstElement *capsA = gst_element_factory_make("capsfilter", nullptr);
    GstElement *capsB = gst_element_factory_make("capsfilter", nullptr);
    GstElement *mixer = gst_element_factory_make("audiomixer", "ro-music-crossfade-mixer");
    GstElement *outputConvert = gst_element_factory_make("audioconvert", nullptr);
    GstElement *sink = createAudioSink(deviceId);
    // interaudiosrc is a live, self-timestamping source that is already paced
    // in real time. With sync=true, pipewiresink (PipeWire 1.6) waits on its own
    // pipewireclock, which only advances once samples flow: the stream never
    // starts and the stalled node blocks the whole PipeWire sink for every
    // application. Let the live source pace the output instead.
    if(sink != nullptr && g_object_class_find_property(G_OBJECT_GET_CLASS(sink), "sync") != nullptr) {
        g_object_set(sink, "sync", FALSE, nullptr);
    }
    const std::array<GstElement *, 13> elements{
        sourceA, sourceB, queueA, queueB, convertA, convertB, resampleA, resampleB,
        capsA, capsB, mixer, outputConvert, sink,
    };
    if(pipeline == nullptr
       || std::any_of(elements.cbegin(), elements.cend(), [](GstElement *element) {
              return element == nullptr;
          })) {
        for(GstElement *element : elements) {
            if(element != nullptr) {
                gst_object_unref(element);
            }
        }
        if(pipeline != nullptr) {
            gst_object_unref(pipeline);
        }
        return nullptr;
    }

    const QByteArray channelA = QStringLiteral("%1-deck-0").arg(m_crossfadeChannelPrefix).toUtf8();
    const QByteArray channelB = QStringLiteral("%1-deck-1").arg(m_crossfadeChannelPrefix).toUtf8();
    g_object_set(sourceA, "channel", channelA.constData(), "do-timestamp", TRUE,
                 "automatic-eos", FALSE, nullptr);
    g_object_set(sourceB, "channel", channelB.constData(), "do-timestamp", TRUE,
                 "automatic-eos", FALSE, nullptr);
    g_object_set(mixer, "ignore-inactive-pads", TRUE, nullptr);
    GstCaps *caps = gst_caps_new_simple(
        "audio/x-raw",
        "format", G_TYPE_STRING, "F32LE",
        "rate", G_TYPE_INT, 48000,
        "channels", G_TYPE_INT, 2,
        "layout", G_TYPE_STRING, "interleaved",
        nullptr);
    g_object_set(capsA, "caps", caps, nullptr);
    g_object_set(capsB, "caps", caps, nullptr);
    gst_caps_unref(caps);

    for(GstElement *element : elements) {
        gst_bin_add(GST_BIN(pipeline), element);
    }
    const bool linkedA = gst_element_link_many(
        sourceA, queueA, convertA, resampleA, capsA, mixer, nullptr);
    const bool linkedB = gst_element_link_many(
        sourceB, queueB, convertB, resampleB, capsB, mixer, nullptr);
    const bool linkedOutput = gst_element_link_many(mixer, outputConvert, sink, nullptr);
    if(!linkedA || !linkedB || !linkedOutput) {
        gst_object_unref(pipeline);
        return nullptr;
    }
    *busOut = gst_element_get_bus(pipeline);
    if(*busOut == nullptr) {
        gst_object_unref(pipeline);
        return nullptr;
    }
    return pipeline;
}

void PlaybackController::processOutputBus()
{
    if(m_outputBus == nullptr) {
        return;
    }
    while(GstMessage *message = gst_bus_pop(m_outputBus)) {
        if(GST_MESSAGE_TYPE(message) == GST_MESSAGE_ERROR) {
            GError *error = nullptr;
            gchar *debug = nullptr;
            gst_message_parse_error(message, &error, &debug);
            m_audioDiagnosticError = error != nullptr
                ? QString::fromUtf8(error->message)
                : QStringLiteral("Ses karıştırıcı çıkışında bilinmeyen hata");
            emit audioDiagnosticsChanged();
            setError(m_audioDiagnosticError);
            g_clear_error(&error);
            g_free(debug);
        }
        gst_message_unref(message);
    }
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

    if(m_audioRouterAvailable) {
        GstBus *newBus = nullptr;
        GstElement *newPipeline = createOutputPipeline(deviceId, &newBus);
        if(newPipeline == nullptr || newBus == nullptr) {
            m_audioDiagnosticError = QStringLiteral(
                "PipeWire ses karıştırıcı çıkışı oluşturulamadı.");
            emit audioDiagnosticsChanged();
            return false;
        }
        cancelCrossfade();
        if(gst_element_set_state(newPipeline, (outputShouldRun() ? GST_STATE_PLAYING : GST_STATE_PAUSED))
           == GST_STATE_CHANGE_FAILURE) {
            gst_element_set_state(newPipeline, GST_STATE_NULL);
            gst_object_unref(newBus);
            gst_object_unref(newPipeline);
            m_audioDiagnosticError = QStringLiteral(
                "Yeni PipeWire ses karıştırıcı çıkışı başlatılamadı.");
            emit audioDiagnosticsChanged();
            return false;
        }
        if(m_outputPipeline != nullptr) {
            gst_element_set_state(m_outputPipeline, GST_STATE_NULL);
        }
        if(m_outputBus != nullptr) {
            gst_object_unref(m_outputBus);
        }
        if(m_outputPipeline != nullptr) {
            gst_object_unref(m_outputPipeline);
        }
        m_outputPipeline = newPipeline;
        m_outputBus = newBus;
        m_audioOutputDeviceId = deviceId;
        m_audioDiagnosticError.clear();
        emit audioOutputDeviceChanged();
        emit audioDiagnosticsChanged();
        updateOutputDiagnostics();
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
    processOutputBus();
    processBus(m_bus, false);
    if(m_crossfadeIncomingBus != nullptr && m_crossfadeIncomingBus != m_bus) {
        processBus(m_crossfadeIncomingBus, false);
    }
    if(m_crossfadeOutgoingBus != nullptr && m_crossfadeOutgoingBus != m_bus) {
        processBus(m_crossfadeOutgoingBus, true);
    }
    updatePosition();
    updateCrossfade();
}

void PlaybackController::processBus(GstBus *bus, bool outgoing)
{
    if(bus == nullptr) {
        return;
    }
    bool finishAfterDrain = false;
    bool cancelAfterDrain = false;
    QString incomingError;
    while(GstMessage *message = gst_bus_pop(bus)) {
        const GstMessageType type = GST_MESSAGE_TYPE(message);
        if(outgoing) {
            if(type == GST_MESSAGE_ERROR || type == GST_MESSAGE_EOS) {
                finishAfterDrain = true;
            }
        } else if(bus != m_bus) {
            if(type == GST_MESSAGE_ERROR) {
                GError *error = nullptr;
                gchar *debug = nullptr;
                gst_message_parse_error(message, &error, &debug);
                incomingError = error != nullptr
                    ? QString::fromUtf8(error->message)
                    : QStringLiteral("İkinci ses kolunda bilinmeyen hata");
                cancelAfterDrain = true;
                g_clear_error(&error);
                g_free(debug);
            } else if(type == GST_MESSAGE_EOS) {
                incomingError = QStringLiteral(
                    "Hedef parça geçiş tamamlanmadan sona erdi");
                cancelAfterDrain = true;
            }
        } else if(m_crossfadeActive && !m_crossfadePromoted && type == GST_MESSAGE_EOS) {
            finishAfterDrain = true;
        } else {
            handleMessage(message);
        }
        gst_message_unref(message);
        if(finishAfterDrain || cancelAfterDrain) {
            break;
        }
    }
    if(cancelAfterDrain) {
        cancelCrossfade();
        m_audioDiagnosticError = QStringLiteral(
            "Çapraz geçiş hedefi açılamadı: %1").arg(incomingError);
        emit audioDiagnosticsChanged();
    } else if(finishAfterDrain) {
        if(!m_crossfadePromoted) {
            promoteCrossfadeIncoming();
        }
        finishCrossfade();
    }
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
            playIndexDirect(m_queue->currentIndex());
        } else if(m_queue->currentIndex() + 1 < m_queue->count()) {
            playIndexDirect(m_queue->currentIndex() + 1);
        } else if(m_repeatMode == RepeatQueue && m_queue->count() > 0) {
            playIndexDirect(0);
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
    m_lastObservedPositionMs = 0;
    m_automaticCrossfadeSuppressed = false;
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
    if(m_audioRouterAvailable && m_outputPipeline != nullptr) {
        sink = gst_bin_get_by_name(GST_BIN(m_outputPipeline), "ro-music-audio-sink");
    } else {
        g_object_get(m_playbin, "audio-sink", &sink, nullptr);
    }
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

    const bool automaticEnabled = m_crossfadeMode == CrossfadeAutomatic
        || m_crossfadeMode == CrossfadeAutomaticAndManual;
    if(automaticEnabled && !m_crossfadeActive && !m_automaticCrossfadeSuppressed
       && !m_seekInProgress && m_repeatMode != RepeatTrack && m_state == State::Playing
       && m_durationMs > 500 && nextQueueIndex() >= 0) {
        const qint64 requestedWindow = static_cast<qint64>(m_crossfadeDurationSeconds) * 1000;
        const qint64 effectiveWindow = std::max<qint64>(250,
            std::min(requestedWindow, m_durationMs / 2));
        const qint64 threshold = m_durationMs - effectiveWindow;
        if(m_lastObservedPositionMs < threshold && m_positionMs >= threshold) {
            startCrossfade(nextQueueIndex(), true);
        }
    }
    m_lastObservedPositionMs = m_positionMs;
}

void PlaybackController::stabilizeQueuedTransition()
{
    if(m_crossfadeActive) {
        cancelCrossfade();
    }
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
    syncOutputPipelineState();
    emit stateChanged();
}

bool PlaybackController::outputShouldRun() const
{
    return m_state == State::Playing || m_crossfadeActive;
}

void PlaybackController::syncOutputPipelineState()
{
    if(m_outputPipeline == nullptr) {
        return;
    }
    // Loading keeps the current state so track changes do not bounce the stream.
    if(m_state == State::Loading && !m_crossfadeActive) {
        return;
    }
    gst_element_set_state(m_outputPipeline, (outputShouldRun() ? GST_STATE_PLAYING : GST_STATE_PAUSED));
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
