// SPDX-License-Identifier: GPL-3.0-or-later
#include "AppSettings.h"

#include <QSettings>

#include <algorithm>

namespace RoMusic {

namespace {

QVariantList normalizedEqualizerGains(const QVariantList &values)
{
    QVariantList result;
    result.reserve(10);
    for(int index = 0; index < 10; ++index) {
        const double value = index < values.size() ? values.at(index).toDouble() : 0.0;
        result.append(std::clamp(value, -12.0, 12.0));
    }
    return result;
}

} // namespace

AppSettings::AppSettings(bool persistent, QObject *parent)
    : QObject(parent)
    , m_persistent(persistent)
{
    if(!m_persistent) {
        return;
    }
    QSettings settings;
    m_animationMode = std::clamp(settings.value(QStringLiteral("appearance/animationMode"), 0).toInt(), 0, 2);
    m_visualQuality = std::clamp(settings.value(QStringLiteral("appearance/visualQuality"), 1).toInt(), 0, 2);
    m_sidebarWidth = std::clamp(settings.value(QStringLiteral("workspace/sidebarWidth"), 232).toInt(), 176, 420);
    m_queueWidth = std::clamp(settings.value(QStringLiteral("workspace/queueWidth"), 356).toInt(), 300, 620);
    m_sidebarCollapsed = settings.value(QStringLiteral("workspace/sidebarCollapsed"), false).toBool();
    m_shuffleEnabled = settings.value(QStringLiteral("playback/shuffleEnabled"), false).toBool();
    m_repeatMode = std::clamp(settings.value(QStringLiteral("playback/repeatMode"), 0).toInt(), 0, 2);
    m_audioOutputDeviceId = settings.value(QStringLiteral("audio/outputDeviceId")).toString();
    m_audioOutputDeviceName = settings.value(QStringLiteral("audio/outputDeviceName")).toString();
    m_replayGainMode = std::clamp(settings.value(QStringLiteral("audio/replayGainMode"), 0).toInt(), 0, 2);
    m_equalizerEnabled = settings.value(QStringLiteral("audio/equalizerEnabled"), false).toBool();
    m_equalizerPreset = std::clamp(settings.value(QStringLiteral("audio/equalizerPreset"), 0).toInt(), 0, 7);
    m_equalizerBandGains = normalizedEqualizerGains(
        settings.value(QStringLiteral("audio/equalizerBandGains")).toList());
    m_crossfadeMode = std::clamp(
        settings.value(QStringLiteral("audio/crossfadeMode"), 0).toInt(), 0, 3);
    m_crossfadeDurationSeconds = std::clamp(
        settings.value(QStringLiteral("audio/crossfadeDurationSeconds"), 5).toInt(), 1, 12);
    m_trackNotificationsEnabled =
        settings.value(QStringLiteral("notifications/trackChanged"), false).toBool();
}

int AppSettings::animationMode() const
{
    return m_animationMode;
}

int AppSettings::visualQuality() const
{
    return m_visualQuality;
}

int AppSettings::sidebarWidth() const { return m_sidebarWidth; }
int AppSettings::queueWidth() const { return m_queueWidth; }
bool AppSettings::sidebarCollapsed() const { return m_sidebarCollapsed; }
bool AppSettings::shuffleEnabled() const { return m_shuffleEnabled; }
int AppSettings::repeatMode() const { return m_repeatMode; }
QString AppSettings::audioOutputDeviceId() const { return m_audioOutputDeviceId; }
QString AppSettings::audioOutputDeviceName() const { return m_audioOutputDeviceName; }
int AppSettings::replayGainMode() const { return m_replayGainMode; }
bool AppSettings::equalizerEnabled() const { return m_equalizerEnabled; }
int AppSettings::equalizerPreset() const { return m_equalizerPreset; }
QVariantList AppSettings::equalizerBandGains() const { return m_equalizerBandGains; }
int AppSettings::crossfadeMode() const { return m_crossfadeMode; }
int AppSettings::crossfadeDurationSeconds() const { return m_crossfadeDurationSeconds; }
bool AppSettings::trackNotificationsEnabled() const { return m_trackNotificationsEnabled; }

void AppSettings::setTrackNotificationsEnabled(bool enabled)
{
    if(m_trackNotificationsEnabled == enabled) {
        return;
    }
    m_trackNotificationsEnabled = enabled;
    if(m_persistent) {
        QSettings settings;
        settings.setValue(QStringLiteral("notifications/trackChanged"), enabled);
    }
    emit trackNotificationsEnabledChanged();
}

void AppSettings::saveAppearance(int animationMode, int visualQuality)
{
    m_animationMode = std::clamp(animationMode, 0, 2);
    m_visualQuality = std::clamp(visualQuality, 0, 2);
    if(!m_persistent) {
        return;
    }
    QSettings settings;
    settings.setValue(QStringLiteral("appearance/animationMode"), m_animationMode);
    settings.setValue(QStringLiteral("appearance/visualQuality"), m_visualQuality);
}

void AppSettings::saveWorkspace(int sidebarWidth, bool sidebarCollapsed, int queueWidth)
{
    m_sidebarWidth = std::clamp(sidebarWidth, 176, 420);
    m_queueWidth = std::clamp(queueWidth, 300, 620);
    m_sidebarCollapsed = sidebarCollapsed;
    if(!m_persistent) {
        return;
    }
    QSettings settings;
    settings.setValue(QStringLiteral("workspace/sidebarWidth"), m_sidebarWidth);
    settings.setValue(QStringLiteral("workspace/sidebarCollapsed"), m_sidebarCollapsed);
    settings.setValue(QStringLiteral("workspace/queueWidth"), m_queueWidth);
}

void AppSettings::savePlaybackModes(bool shuffleEnabled, int repeatMode)
{
    m_shuffleEnabled = shuffleEnabled;
    m_repeatMode = std::clamp(repeatMode, 0, 2);
    if(!m_persistent) {
        return;
    }
    QSettings settings;
    settings.setValue(QStringLiteral("playback/shuffleEnabled"), m_shuffleEnabled);
    settings.setValue(QStringLiteral("playback/repeatMode"), m_repeatMode);
}

void AppSettings::saveAudioOutputDevice(const QString &deviceId, const QString &deviceName)
{
    m_audioOutputDeviceId = deviceId;
    m_audioOutputDeviceName = deviceName;
    if(!m_persistent) {
        return;
    }
    QSettings settings;
    settings.setValue(QStringLiteral("audio/outputDeviceId"), m_audioOutputDeviceId);
    settings.setValue(QStringLiteral("audio/outputDeviceName"), m_audioOutputDeviceName);
}

void AppSettings::saveReplayGainMode(int mode)
{
    m_replayGainMode = std::clamp(mode, 0, 2);
    if(!m_persistent) {
        return;
    }
    QSettings settings;
    settings.setValue(QStringLiteral("audio/replayGainMode"), m_replayGainMode);
}

void AppSettings::saveEqualizer(bool enabled, int preset, const QVariantList &bandGains)
{
    m_equalizerEnabled = enabled;
    m_equalizerPreset = std::clamp(preset, 0, 7);
    m_equalizerBandGains = normalizedEqualizerGains(bandGains);
    if(!m_persistent) {
        return;
    }
    QSettings settings;
    settings.setValue(QStringLiteral("audio/equalizerEnabled"), m_equalizerEnabled);
    settings.setValue(QStringLiteral("audio/equalizerPreset"), m_equalizerPreset);
    settings.setValue(QStringLiteral("audio/equalizerBandGains"), m_equalizerBandGains);
}

void AppSettings::saveCrossfade(int mode, int durationSeconds)
{
    m_crossfadeMode = std::clamp(mode, 0, 3);
    m_crossfadeDurationSeconds = std::clamp(durationSeconds, 1, 12);
    if(!m_persistent) {
        return;
    }
    QSettings settings;
    settings.setValue(QStringLiteral("audio/crossfadeMode"), m_crossfadeMode);
    settings.setValue(QStringLiteral("audio/crossfadeDurationSeconds"),
                      m_crossfadeDurationSeconds);
}

} // namespace RoMusic
