// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "metadata/MetadataCandidate.h"

#include <QList>
#include <QString>
#include <QStringList>

namespace RoMusic {

struct MetadataSearchTerms
{
    QString title;
    QString artist;
    QStringList versionHints;

    bool operator==(const MetadataSearchTerms &) const = default;
};

struct MetadataMatchAssessment
{
    int totalScore = 0;
    int titleScore = 0;
    int artistScore = 0;
    int durationScore = 0;
    int versionScore = 0;
    QString confidenceLabel;
};

class MetadataMatcher final
{
public:
    static QList<MetadataSearchTerms> queryPlan(const QString &title,
                                                const QString &artist);
    static MetadataMatchAssessment assess(const QString &localTitle,
                                          const QString &localArtist,
                                          qint64 localDurationUs,
                                          const MetadataCandidate &candidate);
};

} // namespace RoMusic
