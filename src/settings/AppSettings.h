// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QObject>
#include <QString>

namespace RoMusic {

class AppSettings final : public QObject
{
    Q_OBJECT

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
    Q_INVOKABLE void saveAppearance(int animationMode, int visualQuality);
    Q_INVOKABLE void saveWorkspace(int sidebarWidth, bool sidebarCollapsed, int queueWidth);
    void savePlaybackModes(bool shuffleEnabled, int repeatMode);
    void saveAudioOutputDevice(const QString &deviceId, const QString &deviceName);
    void saveReplayGainMode(int mode);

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
};

} // namespace RoMusic
