// SPDX-License-Identifier: GPL-3.0-or-later
#include "MprisTrackId.h"

#include <QCryptographicHash>

namespace RoMusic {

QString mprisTrackObjectPath(const QString &trackId)
{
    if(trackId.isEmpty()) {
        return QStringLiteral("/org/mpris/MediaPlayer2/TrackList/NoTrack");
    }

    const QByteArray digest = QCryptographicHash::hash(trackId.toUtf8(), QCryptographicHash::Sha256).toHex();
    return QStringLiteral("/org/roasd/RoMusic/track/t") + QString::fromLatin1(digest);
}

} // namespace RoMusic
