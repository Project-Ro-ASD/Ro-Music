// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QObject>
#include <QVariantMap>

namespace RoMusic {

class PlaybackController;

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
