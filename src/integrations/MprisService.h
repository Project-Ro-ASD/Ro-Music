// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QObject>
#include <QVariantMap>

#include <algorithm>
#include <limits>

namespace RoMusic {

class PlaybackController;

enum class MprisSeekAction {
    Ignore,
    Seek,
    Next,
};

struct MprisSeekDecision {
    MprisSeekAction action = MprisSeekAction::Ignore;
    qint64 targetMs = 0;
};

// An exact end-position seek can immediately turn into a GStreamer EOS event.
// Keep absolute MPRIS scrubbing just inside the playable range instead.
inline constexpr qint64 MprisSetPositionEndGuardMs = 250;

inline qint64 mprisMicrosecondsForMilliseconds(qint64 milliseconds)
{
    if(milliseconds <= 0) {
        return 0;
    }

    constexpr qint64 Scale = 1000;
    constexpr qint64 Maximum = std::numeric_limits<qint64>::max();
    return milliseconds > Maximum / Scale ? Maximum : milliseconds * Scale;
}

inline MprisSeekDecision decideMprisSetPosition(bool currentTrackMatches,
                                                qint64 durationMs,
                                                qint64 positionUs)
{
    if(!currentTrackMatches || durationMs <= 0 || positionUs < 0) {
        return {};
    }

    const qint64 durationUs = mprisMicrosecondsForMilliseconds(durationMs);
    if(positionUs > durationUs) {
        return {};
    }

    const qint64 lastStablePositionMs = std::max<qint64>(0, durationMs - MprisSetPositionEndGuardMs);
    return {
        MprisSeekAction::Seek,
        std::min(positionUs / 1000, lastStablePositionMs),
    };
}

inline MprisSeekDecision decideMprisRelativeSeek(qint64 currentPositionMs,
                                                 qint64 durationMs,
                                                 qint64 offsetUs)
{
    if(durationMs <= 0 || offsetUs == 0) {
        return {};
    }

    const qint64 boundedCurrentMs = std::clamp<qint64>(currentPositionMs, 0, durationMs);
    const qint64 currentUs = mprisMicrosecondsForMilliseconds(boundedCurrentMs);
    const qint64 durationUs = mprisMicrosecondsForMilliseconds(durationMs);

    if(offsetUs > 0) {
        if(offsetUs >= durationUs - currentUs) {
            return {MprisSeekAction::Next, 0};
        }
    } else if(offsetUs <= -currentUs) {
        return {MprisSeekAction::Seek, 0};
    }

    return {MprisSeekAction::Seek, (currentUs + offsetUs) / 1000};
}

class MprisService final : public QObject
{
    Q_OBJECT

public:
    explicit MprisService(PlaybackController *player, QObject *parent = nullptr);
    ~MprisService() override;

    bool isRegistered() const;
    PlaybackController *player() const;
    QVariantMap metadata() const;
    QString trackObjectPath() const;

    void notifyPlayer(const QVariantMap &changed);

signals:
    void raiseRequested();

private:
    PlaybackController *m_player = nullptr;
    bool m_registered = false;
};

} // namespace RoMusic
