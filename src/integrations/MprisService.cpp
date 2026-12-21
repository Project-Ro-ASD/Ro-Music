// SPDX-License-Identifier: GPL-3.0-or-later
#include "MprisService.h"

#include "audio/PlaybackController.h"
#include "integrations/MprisTrackId.h"
#include "library/QueueModel.h"

#include <QCoreApplication>
#include <QGuiApplication>
#include <QDBusAbstractAdaptor>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QUrl>

#include <algorithm>

namespace RoMusic {
namespace {

constexpr auto ServiceName = "org.mpris.MediaPlayer2.RoMusic";
constexpr auto ObjectPath = "/org/mpris/MediaPlayer2";
constexpr auto RootInterface = "org.mpris.MediaPlayer2";
constexpr auto PlayerInterface = "org.mpris.MediaPlayer2.Player";

class RootAdaptor final : public QDBusAbstractAdaptor
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.mpris.MediaPlayer2")
    Q_PROPERTY(bool CanQuit READ canQuit CONSTANT)
    Q_PROPERTY(bool CanRaise READ canRaise CONSTANT)
    Q_PROPERTY(bool HasTrackList READ hasTrackList CONSTANT)
    Q_PROPERTY(QString Identity READ identity CONSTANT)
    Q_PROPERTY(QString DesktopEntry READ desktopEntry CONSTANT)
    Q_PROPERTY(QStringList SupportedUriSchemes READ supportedUriSchemes CONSTANT)
    Q_PROPERTY(QStringList SupportedMimeTypes READ supportedMimeTypes CONSTANT)

public:
    explicit RootAdaptor(MprisService *service)
        : QDBusAbstractAdaptor(service)
        , m_service(service)
    {
    }

    bool canQuit() const { return true; }
    bool canRaise() const { return true; }
    bool hasTrackList() const { return false; }
    // Plasma medya denetimlerinde görünen ad: Müzik / Music.
    QString identity() const { return QGuiApplication::applicationDisplayName(); }
    QString desktopEntry() const { return QStringLiteral("org.roasd.RoMusic"); }
    QStringList supportedUriSchemes() const { return {QStringLiteral("file")}; }
    QStringList supportedMimeTypes() const
    {
        return {
            QStringLiteral("audio/mpeg"), QStringLiteral("audio/flac"),
            QStringLiteral("audio/x-wav"), QStringLiteral("audio/ogg"),
            QStringLiteral("audio/opus"), QStringLiteral("audio/mp4"),
        };
    }

public slots:
    void Raise() { emit m_service->raiseRequested(); }
    void Quit() { QCoreApplication::quit(); }

private:
    MprisService *m_service = nullptr;
};

class PlayerAdaptor final : public QDBusAbstractAdaptor
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.mpris.MediaPlayer2.Player")
    Q_PROPERTY(QString PlaybackStatus READ playbackStatus)
    Q_PROPERTY(QString LoopStatus READ loopStatus WRITE setLoopStatus)
    Q_PROPERTY(bool Shuffle READ shuffle WRITE setShuffle)
    Q_PROPERTY(double Rate READ rate WRITE setRate)
    Q_PROPERTY(QVariantMap Metadata READ metadata)
    Q_PROPERTY(double Volume READ volume WRITE setVolume)
    Q_PROPERTY(qlonglong Position READ position)
    Q_PROPERTY(double MinimumRate READ minimumRate CONSTANT)
    Q_PROPERTY(double MaximumRate READ maximumRate CONSTANT)
    Q_PROPERTY(bool CanGoNext READ canGoNext)
    Q_PROPERTY(bool CanGoPrevious READ canGoPrevious)
    Q_PROPERTY(bool CanPlay READ canPlay)
    Q_PROPERTY(bool CanPause READ canPause)
    Q_PROPERTY(bool CanSeek READ canSeek)
    Q_PROPERTY(bool CanControl READ canControl CONSTANT)

public:
    explicit PlayerAdaptor(MprisService *service)
        : QDBusAbstractAdaptor(service)
        , m_service(service)
    {
    }

    QString playbackStatus() const { return m_service->player()->playbackStatus(); }
    QString loopStatus() const
    {
        switch(m_service->player()->repeatMode()) {
        case PlaybackController::RepeatTrack:
            return QStringLiteral("Track");
        case PlaybackController::RepeatQueue:
            return QStringLiteral("Playlist");
        default:
            return QStringLiteral("None");
        }
    }
    void setLoopStatus(const QString &status)
    {
        if(status == QStringLiteral("Track")) {
            m_service->player()->setRepeatMode(PlaybackController::RepeatTrack);
        } else if(status == QStringLiteral("Playlist")) {
            m_service->player()->setRepeatMode(PlaybackController::RepeatQueue);
        } else if(status == QStringLiteral("None")) {
            m_service->player()->setRepeatMode(PlaybackController::RepeatOff);
        }
    }
    bool shuffle() const { return m_service->player()->shuffleEnabled(); }
    void setShuffle(bool enabled) { m_service->player()->setShuffleEnabled(enabled); }
    double rate() const { return 1.0; }
    void setRate(double value) { Q_UNUSED(value) }
    QVariantMap metadata() const { return m_service->metadata(); }
    double volume() const { return m_service->player()->volume(); }
    void setVolume(double value) { m_service->player()->setVolume(value); }
    qlonglong position() const { return m_service->player()->positionMs() * 1000; }
    double minimumRate() const { return 1.0; }
    double maximumRate() const { return 1.0; }
    bool canGoNext() const
    {
        return m_service->player()->canGoNext();
    }
    bool canGoPrevious() const { return m_service->player()->canGoPrevious(); }
    bool canPlay() const { return m_service->player()->queue()->count() > 0; }
    bool canPause() const { return canPlay(); }
    bool canSeek() const { return m_service->player()->durationMs() > 0; }
    bool canControl() const { return true; }

public slots:
    void Next() { m_service->player()->next(); }
    void Previous() { m_service->player()->previous(); }
    void Pause() { m_service->player()->pause(); }
    void PlayPause() { m_service->player()->playPause(); }
    void Stop() { m_service->player()->stop(); }
    void Play() { m_service->player()->play(); }
    void Seek(qlonglong offset)
    {
        const auto decision = decideMprisRelativeSeek(m_service->player()->positionMs(),
                                                      m_service->player()->durationMs(),
                                                      offset);
        if(decision.action == MprisSeekAction::Next) {
            m_service->player()->next();
        } else if(decision.action == MprisSeekAction::Seek) {
            m_service->player()->seekMs(decision.targetMs);
        }
    }
    void SetPosition(const QDBusObjectPath &trackId, qlonglong position)
    {
        const auto decision = decideMprisSetPosition(trackId.path() == m_service->trackObjectPath(),
                                                    m_service->player()->durationMs(),
                                                    position);
        if(decision.action == MprisSeekAction::Seek) {
            m_service->player()->seekMs(decision.targetMs);
        }
    }
    void OpenUri(const QString &uri)
    {
        const QUrl url(uri);
        if(url.isLocalFile()) {
            m_service->player()->openUri(url);
        }
    }

signals:
    void Seeked(qlonglong position);

private:
    MprisService *m_service = nullptr;
};

} // namespace

MprisService::MprisService(PlaybackController *player, QObject *parent)
    : QObject(parent)
    , m_player(player)
{
    new RootAdaptor(this);
    auto *playerAdaptor = new PlayerAdaptor(this);

    auto connection = QDBusConnection::sessionBus();
    m_registered = connection.registerService(QString::fromLatin1(ServiceName))
        && connection.registerObject(QString::fromLatin1(ObjectPath), this, QDBusConnection::ExportAdaptors);

    connect(m_player, &PlaybackController::stateChanged, this, [this] {
        notifyPlayer({{QStringLiteral("PlaybackStatus"), m_player->playbackStatus()}});
    });
    connect(m_player, &PlaybackController::currentTrackChanged, this, [this] {
        notifyPlayer({
            {QStringLiteral("Metadata"), metadata()},
            {QStringLiteral("CanGoNext"), m_player->canGoNext()},
            {QStringLiteral("CanGoPrevious"), m_player->canGoPrevious()},
            {QStringLiteral("CanPlay"), m_player->queue()->count() > 0},
            {QStringLiteral("CanPause"), m_player->queue()->count() > 0},
            {QStringLiteral("CanSeek"), m_player->durationMs() > 0},
        });
    });
    // The library may not know a track's length; GStreamer reports it after playback starts.
    connect(m_player, &PlaybackController::durationChanged, this, [this] {
        notifyPlayer({{QStringLiteral("Metadata"), metadata()},
                      {QStringLiteral("CanSeek"), m_player->durationMs() > 0}});
    });
    connect(m_player, &PlaybackController::volumeChanged, this, [this] {
        notifyPlayer({{QStringLiteral("Volume"), m_player->volume()}});
    });
    connect(m_player, &PlaybackController::shuffleEnabledChanged, this, [this] {
        notifyPlayer({{QStringLiteral("Shuffle"), m_player->shuffleEnabled()}});
    });
    connect(m_player, &PlaybackController::repeatModeChanged, this, [this] {
        QString loopStatus = QStringLiteral("None");
        if(m_player->repeatMode() == PlaybackController::RepeatTrack) {
            loopStatus = QStringLiteral("Track");
        } else if(m_player->repeatMode() == PlaybackController::RepeatQueue) {
            loopStatus = QStringLiteral("Playlist");
        }
        notifyPlayer({{QStringLiteral("LoopStatus"), loopStatus},
                      {QStringLiteral("CanGoNext"), m_player->canGoNext()},
                      {QStringLiteral("CanGoPrevious"), m_player->canGoPrevious()}});
    });
    connect(m_player, &PlaybackController::navigationChanged, this, [this] {
        notifyPlayer({{QStringLiteral("CanGoNext"), m_player->canGoNext()},
                      {QStringLiteral("CanGoPrevious"), m_player->canGoPrevious()}});
    });
    connect(m_player->queue(), &QueueModel::countChanged, this, [this] {
        notifyPlayer({
            {QStringLiteral("CanGoNext"), m_player->canGoNext()},
            {QStringLiteral("CanGoPrevious"), m_player->canGoPrevious()},
            {QStringLiteral("CanPlay"), m_player->queue()->count() > 0},
            {QStringLiteral("CanPause"), m_player->queue()->count() > 0},
        });
    });
    connect(m_player, &PlaybackController::seeked, playerAdaptor, [playerAdaptor](qint64 positionUs) {
        emit playerAdaptor->Seeked(positionUs);
    });
}

MprisService::~MprisService()
{
    auto connection = QDBusConnection::sessionBus();
    connection.unregisterObject(QString::fromLatin1(ObjectPath));
    connection.unregisterService(QString::fromLatin1(ServiceName));
}

bool MprisService::isRegistered() const { return m_registered; }
PlaybackController *MprisService::player() const { return m_player; }

QString MprisService::trackObjectPath() const
{
    return mprisTrackObjectPath(m_player->currentTrackId());
}

QVariantMap MprisService::metadata() const
{
    QVariantMap result;
    result.insert(QStringLiteral("mpris:trackid"), QVariant::fromValue(QDBusObjectPath(trackObjectPath())));
    if(m_player->currentTrackId().isEmpty()) {
        return result;
    }
    if(m_player->durationMs() > 0) {
        result.insert(QStringLiteral("mpris:length"), m_player->durationMs() * 1000);
    }
    result.insert(QStringLiteral("xesam:title"), m_player->title());
    result.insert(QStringLiteral("xesam:artist"), QStringList{m_player->artist()});
    if(!m_player->album().isEmpty()) {
        result.insert(QStringLiteral("xesam:album"), m_player->album());
    }
    if(!m_player->coverUrl().isEmpty()) {
        result.insert(QStringLiteral("mpris:artUrl"), m_player->coverUrl().toString(QUrl::FullyEncoded));
    }
    result.insert(QStringLiteral("xesam:url"), m_player->currentUrl().toString(QUrl::FullyEncoded));
    return result;
}

void MprisService::notifyPlayer(const QVariantMap &changed)
{
    if(!m_registered) {
        return;
    }
    QDBusMessage message = QDBusMessage::createSignal(QString::fromLatin1(ObjectPath),
                                                      QStringLiteral("org.freedesktop.DBus.Properties"),
                                                      QStringLiteral("PropertiesChanged"));
    message.setArguments({QString::fromLatin1(PlayerInterface), changed, QStringList{}});
    QDBusConnection::sessionBus().send(message);
}

} // namespace RoMusic

#include "MprisService.moc"
