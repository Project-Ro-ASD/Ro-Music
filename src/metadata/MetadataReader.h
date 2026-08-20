// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "library/Track.h"

#include <QUrl>
#include <QVector>

namespace RoMusic {

class MetadataReader
{
public:
    static Track read(const QUrl &url);
    static QVector<Track> readAll(const QList<QUrl> &urls);
};

} // namespace RoMusic
