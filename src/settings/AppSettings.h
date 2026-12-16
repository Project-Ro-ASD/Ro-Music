// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QObject>
#include <QString>
#include <QVariantList>

namespace RoMusic {

class AppSettings final : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool trackNotificationsEnabled READ trackNotificationsEnabled
                   WRITE setTrackNotificationsEnabled NOTIFY trackNotificationsEnabledChanged)

public:
    explicit AppSettings(bool persistent, QObject *parent = nullptr);

    int animationMode() const;
    int visualQuality() const;
    int sidebarWidth() const;
    int queueWidth() const;
    bool sidebarCollapsed() const;
    bool shuffleEnabled() const;
    int repeatMode() const;
    QString audioOutputDeviceId() const;
    QString audioOutputDeviceName() const;
    int replayGainMode() const;
    bool equalizerEnabled() const;
    int equalizerPreset() const;
    QVariantList equalizerBandGains() const;
    int crossfadeMode() const;
    int crossfadeDurationSeconds() const;
    // Track-change notifications are opt-in: off unless the user turns them on.
    bool trackNotificationsEnabled() const;
    void setTrackNotificationsEnabled(bool enabled);
    Q_INVOKABLE void saveAppearance(int animationMode, int visualQuality);
    Q_INVOKABLE void saveWorkspace(int sidebarWidth, bool sidebarCollapsed, int queueWidth);
    void savePlaybackModes(bool shuffleEnabled, int repeatMode);
    void saveAudioOutputDevice(const QString &deviceId, const QString &deviceName);
    void saveReplayGainMode(int mode);
    void saveEqualizer(bool enabled, int preset, const QVariantList &bandGains);
    void saveCrossfade(int mode, int durationSeconds);

signals:
    void trackNotificationsEnabledChanged();

private:
    bool m_persistent = true;
    int m_animationMode = 0;
    int m_visualQuality = 1;
    int m_sidebarWidth = 232;
    int m_queueWidth = 356;
    bool m_sidebarCollapsed = false;
    bool m_shuffleEnabled = false;
    int m_repeatMode = 0;
    QString m_audioOutputDeviceId;
    QString m_audioOutputDeviceName;
    int m_replayGainMode = 0;
    bool m_equalizerEnabled = false;
    int m_equalizerPreset = 0;
    QVariantList m_equalizerBandGains;
    int m_crossfadeMode = 0;
    int m_crossfadeDurationSeconds = 5;
    bool m_trackNotificationsEnabled = false;
};

} // namespace RoMusic
