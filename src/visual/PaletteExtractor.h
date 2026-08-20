// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QColor>
#include <QImage>
#include <QVariantMap>

namespace RoMusic {

class PaletteExtractor
{
public:
    static QVariantMap fromImage(const QImage &image);
    static QVariantMap fallback();
    static double contrastRatio(const QColor &a, const QColor &b);
};

} // namespace RoMusic
