// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QMetaType>
#include <QString>
#include <QStringList>
#include <QUrl>
#include <QVariantMap>

namespace RoMusic {

struct Track
{
    QString id;
    QUrl url;
    QString title;
    QString artist;
    QString album;
    qint64 durationUs = 0;
    QUrl coverUrl;
    QVariantMap palette;
    QString genre;
    qint64 mediaFileId = -1;
    QStringList artists;
    QString albumArtist;
    QStringList genres;
};

} // namespace RoMusic

Q_DECLARE_METATYPE(RoMusic::Track)
