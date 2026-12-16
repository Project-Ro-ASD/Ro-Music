// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QList>
#include <QMetaType>
#include <QString>

namespace RoMusic {

struct MetadataCandidate
{
    qint64 id = -1;
    qint64 recordingId = -1;
    QString provider;
    QString providerItemId;
    QString recordingMbid;
    QString releaseMbid;
    QString title;
    QString artist;
    QString album;
    QString versionInfo;
    qint64 durationUs = 0;
    int providerScore = 0;
    qint64 fetchedAt = 0;
};

} // namespace RoMusic

Q_DECLARE_METATYPE(RoMusic::MetadataCandidate)
Q_DECLARE_METATYPE(QList<RoMusic::MetadataCandidate>)
