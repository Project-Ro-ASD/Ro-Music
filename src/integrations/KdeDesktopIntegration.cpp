// SPDX-License-Identifier: GPL-3.0-or-later
#include "KdeDesktopIntegration.h"

#include "audio/PlaybackController.h"
#include "settings/AppSettings.h"
#include "library/QueueModel.h"

#include <KNotification>
#include <QGuiApplication>
#include <KStatusNotifierItem>

#include <QAction>
#include <QApplication>
#include <QCoreApplication>
#include <QIcon>
#include <QMenu>
#include <QPixmap>
#include <QWindow>

namespace RoMusic {
namespace {

constexpr auto ApplicationIconName = "org.roasd.RoMusic";

QString notificationDetails(const PlaybackController *player)
{
    QStringList details;
    if(!player->artist().isEmpty()) {
        details.append(player->artist());
    }
    if(!player->album().isEmpty()) {
        details.append(player->album());
    }
    return details.isEmpty() ? QStringLiteral("Bilinmeyen sanatçı")
                             : details.join(QStringLiteral(" • "));
}

} // namespace

KdeDesktopIntegration::KdeDesktopIntegration(PlaybackController *player, QWindow *window,
                                             const AppSettings *settings, QObject *parent)
    : QObject(parent)
    , m_player(player)
    , m_settings(settings)
    , m_window(window)
    , m_observedTrackId(player->currentTrackId())
{
    m_pendingNotificationTimer.setSingleShot(true);
    m_pendingNotificationTimer.setInterval(1000);
    connect(&m_pendingNotificationTimer, &QTimer::timeout, this, [this] {
        if(m_player->state() == PlaybackController::State::Paused) {
            m_notificationPending = false;
        }
    });

    m_tray = new KStatusNotifierItem(QStringLiteral("org.roasd.RoMusic"), this);
    m_tray->setCategory(KStatusNotifierItem::ApplicationStatus);
    m_tray->setStatus(KStatusNotifierItem::Active);
    m_tray->setTitle(QGuiApplication::applicationDisplayName());
    m_tray->setAssociatedWindow(window);
    m_tray->setStandardActionsEnabled(false);

    const QIcon themedIcon = QIcon::fromTheme(QString::fromLatin1(ApplicationIconName));
    if(themedIcon.isNull()) {
        m_tray->setIconByPixmap(QApplication::windowIcon());
    } else {
        m_tray->setIconByName(QString::fromLatin1(ApplicationIconName));
    }

    auto *menu = new QMenu;
    m_showAction = menu->addAction(QIcon::fromTheme(QStringLiteral("window")),
                                   QStringLiteral("Pencereyi Göster"));
    menu->addSeparator();
    m_previousAction = menu->addAction(QIcon::fromTheme(QStringLiteral("media-skip-backward")),
                                       QStringLiteral("Önceki"));
    m_playPauseAction = menu->addAction(QIcon::fromTheme(QStringLiteral("media-playback-start")),
                                        QStringLiteral("Oynat"));
    m_nextAction = menu->addAction(QIcon::fromTheme(QStringLiteral("media-skip-forward")),
                                   QStringLiteral("Sonraki"));
    menu->addSeparator();
    auto *quitAction = menu->addAction(QIcon::fromTheme(QStringLiteral("application-exit")),
                                       QStringLiteral("Çık"));
    m_tray->setContextMenu(menu);

    connect(m_showAction, &QAction::triggered, this, &KdeDesktopIntegration::raiseRequested);
    connect(m_previousAction, &QAction::triggered, m_player, &PlaybackController::previous);
    connect(m_playPauseAction, &QAction::triggered, m_player, &PlaybackController::playPause);
    connect(m_nextAction, &QAction::triggered, m_player, &PlaybackController::next);
    connect(quitAction, &QAction::triggered, qApp, &QCoreApplication::quit);
    connect(m_tray, &KStatusNotifierItem::activateRequested, this,
            [this](bool active, const QPoint &) {
        if(active) {
            emit raiseRequested();
        } else if(m_window) {
            m_window->hide();
        }
    });
    connect(m_tray, &KStatusNotifierItem::secondaryActivateRequested, this,
            [this](const QPoint &) {
        if(m_player->queue()->count() > 0) {
            m_player->playPause();
        }
    });

    connect(m_player, &PlaybackController::currentTrackChanged,
            this, &KdeDesktopIntegration::handleCurrentTrackChanged);
    connect(m_player, &PlaybackController::stateChanged,
            this, &KdeDesktopIntegration::handleStateChanged);
    connect(m_player, &PlaybackController::navigationChanged,
            this, &KdeDesktopIntegration::updateTray);
    connect(m_player->queue(), &QueueModel::countChanged,
            this, &KdeDesktopIntegration::updateTray);

    updateTray();
}

void KdeDesktopIntegration::handleCurrentTrackChanged()
{
    const QString trackId = m_player->currentTrackId();
    if(trackId != m_observedTrackId) {
        m_observedTrackId = trackId;
        m_notificationPending = !trackId.isEmpty();
        m_pendingNotificationTimer.stop();
    }
    updateTray();
    if(m_player->state() == PlaybackController::State::Playing) {
        sendTrackNotification();
    }
}

void KdeDesktopIntegration::handleStateChanged()
{
    updateTray();
    if(m_player->state() == PlaybackController::State::Playing) {
        m_pendingNotificationTimer.stop();
        sendTrackNotification();
    } else if(m_player->state() == PlaybackController::State::Paused) {
        if(m_notificationPending) {
            m_pendingNotificationTimer.start();
        }
    } else if(m_player->state() == PlaybackController::State::Idle
              || m_player->state() == PlaybackController::State::Error) {
        m_pendingNotificationTimer.stop();
        m_notificationPending = false;
    }
}

void KdeDesktopIntegration::updateTray()
{
    const bool hasTrack = m_player->queue()->count() > 0;
    const bool playing = m_player->state() == PlaybackController::State::Playing;
    m_previousAction->setEnabled(m_player->canGoPrevious());
    m_nextAction->setEnabled(m_player->canGoNext());
    m_playPauseAction->setEnabled(hasTrack);
    m_playPauseAction->setText(playing ? QStringLiteral("Duraklat") : QStringLiteral("Oynat"));
    m_playPauseAction->setIcon(QIcon::fromTheme(playing ? QStringLiteral("media-playback-pause")
                                                        : QStringLiteral("media-playback-start")));

    const QString title = m_player->currentTrackId().isEmpty()
        ? QGuiApplication::applicationDisplayName() : m_player->title();
    const QString subtitle = m_player->currentTrackId().isEmpty()
        ? QStringLiteral("Çalmaya hazır") : notificationDetails(m_player);
    const QIcon themedIcon = QIcon::fromTheme(QString::fromLatin1(ApplicationIconName));
    if(themedIcon.isNull()) {
        m_tray->setToolTip(QApplication::windowIcon(), title, subtitle);
    } else {
        m_tray->setToolTip(QString::fromLatin1(ApplicationIconName), title, subtitle);
    }
}

void KdeDesktopIntegration::sendTrackNotification()
{
    const QString trackId = m_player->currentTrackId();
    if(!m_notificationPending || trackId.isEmpty() || trackId == m_lastNotifiedTrackId) {
        return;
    }
    m_notificationPending = false;
    m_lastNotifiedTrackId = trackId;
    if(m_trackNotification) {
        m_trackNotification->close();
    }
    // Opt-in only (Settings → Bildirimler, off by default). Even when enabled, Ro-Theme
    // rehber 08: what the user is looking at is not notified, so an active window
    // never gets one.
    if(m_settings == nullptr || !m_settings->trackNotificationsEnabled()
       || QGuiApplication::applicationState() == Qt::ApplicationActive) {
        return;
    }

    auto *notification = new KNotification(
        QStringLiteral("trackChanged"),
        KNotification::CloseOnTimeout,
        this);
    m_trackNotification = notification;
    notification->setComponentName(QStringLiteral("org.roasd.RoMusic"));
    notification->setTitle(m_player->title().isEmpty()
                               ? QStringLiteral("Şimdi çalıyor") : m_player->title());
    notification->setText(notificationDetails(m_player).toHtmlEscaped());
    notification->setUrgency(KNotification::LowUrgency);
    notification->setWindow(m_window);

    QPixmap artwork;
    if(m_player->coverUrl().isLocalFile()) {
        artwork.load(m_player->coverUrl().toLocalFile());
    }
    if(!artwork.isNull()) {
        notification->setPixmap(artwork.scaled(256, 256, Qt::KeepAspectRatio,
                                                Qt::SmoothTransformation));
    } else {
        const QIcon themedIcon = QIcon::fromTheme(QString::fromLatin1(ApplicationIconName));
        if(themedIcon.isNull()) {
            notification->setPixmap(QApplication::windowIcon().pixmap(256, 256));
        } else {
            notification->setIconName(QString::fromLatin1(ApplicationIconName));
        }
    }

    auto *showAction = notification->addDefaultAction(QStringLiteral("Pencereyi Göster"));
    connect(showAction, &KNotificationAction::activated,
            this, &KdeDesktopIntegration::raiseRequested);
    auto *playPauseAction = notification->addAction(QStringLiteral("Duraklat"));
    connect(playPauseAction, &KNotificationAction::activated,
            m_player, &PlaybackController::playPause);
    if(m_player->canGoNext()) {
        auto *nextAction = notification->addAction(QStringLiteral("Sonraki"));
        connect(nextAction, &KNotificationAction::activated,
                m_player, &PlaybackController::next);
    }
    notification->sendEvent();
}

} // namespace RoMusic
