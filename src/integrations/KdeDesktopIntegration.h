// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QObject>
#include <QPointer>
#include <QTimer>

class QAction;
class KNotification;
class KStatusNotifierItem;
class QWindow;

namespace RoMusic {

class AppSettings;
class PlaybackController;

class KdeDesktopIntegration final : public QObject
{
    Q_OBJECT

public:
    explicit KdeDesktopIntegration(PlaybackController *player, QWindow *window,
                                   const AppSettings *settings, QObject *parent = nullptr);

signals:
    void raiseRequested();

private:
    void handleCurrentTrackChanged();
    void handleStateChanged();
    void updateTray();
    void sendTrackNotification();

    PlaybackController *m_player = nullptr;
    const AppSettings *m_settings = nullptr;
    QPointer<QWindow> m_window;
    KStatusNotifierItem *m_tray = nullptr;
    QAction *m_showAction = nullptr;
    QAction *m_previousAction = nullptr;
    QAction *m_playPauseAction = nullptr;
    QAction *m_nextAction = nullptr;
    QPointer<KNotification> m_trackNotification;
    QTimer m_pendingNotificationTimer;
    QString m_observedTrackId;
    QString m_lastNotifiedTrackId;
    bool m_notificationPending = false;
};

} // namespace RoMusic
