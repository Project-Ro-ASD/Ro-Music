// SPDX-License-Identifier: GPL-3.0-or-later
#include "PaletteExtractor.h"

#include <QtMath>

#include <algorithm>
#include <array>
#include <cmath>

namespace RoMusic {
namespace {

struct Oklch {
    double l = 0.0;
    double c = 0.0;
    double h = 0.0;
};

double linear(double value)
{
    value /= 255.0;
    return value <= 0.04045 ? value / 12.92 : std::pow((value + 0.055) / 1.055, 2.4);
}

double gamma(double value)
{
    value = std::clamp(value, 0.0, 1.0);
    return value <= 0.0031308 ? value * 12.92 : 1.055 * std::pow(value, 1.0 / 2.4) - 0.055;
}

Oklch toOklch(const QColor &color)
{
    const double r = linear(color.red());
    const double g = linear(color.green());
    const double b = linear(color.blue());

    const double l = 0.4122214708 * r + 0.5363325363 * g + 0.0514459929 * b;
    const double m = 0.2119034982 * r + 0.6806995451 * g + 0.1073969566 * b;
    const double s = 0.0883024619 * r + 0.2817188376 * g + 0.6299787005 * b;

    const double lRoot = std::cbrt(l);
    const double mRoot = std::cbrt(m);
    const double sRoot = std::cbrt(s);

    const double labL = 0.2104542553 * lRoot + 0.7936177850 * mRoot - 0.0040720468 * sRoot;
    const double labA = 1.9779984951 * lRoot - 2.4285922050 * mRoot + 0.4505937099 * sRoot;
    const double labB = 0.0259040371 * lRoot + 0.7827717662 * mRoot - 0.8086757660 * sRoot;

    Oklch result;
    result.l = labL;
    result.c = std::hypot(labA, labB);
    result.h = qRadiansToDegrees(std::atan2(labB, labA));
    if(result.h < 0.0) {
        result.h += 360.0;
    }
    return result;
}

QColor fromOklch(Oklch color)
{
    const double radians = qDegreesToRadians(color.h);
    const double a = color.c * std::cos(radians);
    const double b = color.c * std::sin(radians);

    const double lRoot = color.l + 0.3963377774 * a + 0.2158037573 * b;
    const double mRoot = color.l - 0.1055613458 * a - 0.0638541728 * b;
    const double sRoot = color.l - 0.0894841775 * a - 1.2914855480 * b;

    const double l = lRoot * lRoot * lRoot;
    const double m = mRoot * mRoot * mRoot;
    const double s = sRoot * sRoot * sRoot;

    const double r = +4.0767416621 * l - 3.3077115913 * m + 0.2309699292 * s;
    const double g = -1.2684380046 * l + 2.6097574011 * m - 0.3413193965 * s;
    const double blue = -0.0041960863 * l - 0.7034186147 * m + 1.7076147010 * s;

    return QColor::fromRgbF(gamma(r), gamma(g), gamma(blue));
}

double luminance(const QColor &color)
{
    return 0.2126 * linear(color.red()) + 0.7152 * linear(color.green()) + 0.0722 * linear(color.blue());
}

QVariantMap makePalette(const QColor &dominant, const Oklch &source)
{
    const Oklch backgroundColor{std::clamp(source.l * 0.28, 0.10, 0.19),
                                std::clamp(source.c * 0.45, 0.025, 0.09),
                                source.h};
    const bool neutralSource = source.c < 0.045;
    Oklch accentColor{0.74, neutralSource ? 0.025 : std::clamp(source.c + 0.045, 0.10, 0.20), source.h};
    Oklch complementaryColor{0.74, neutralSource ? 0.035 : std::clamp(source.c + 0.025, 0.08, 0.17),
                             std::fmod(source.h + 160.0, 360.0)};

    QColor background = fromOklch(backgroundColor);
    QColor accent = fromOklch(accentColor);
    QColor complementaryAccent = fromOklch(complementaryColor);

    for(int attempt = 0; attempt < 5 && PaletteExtractor::contrastRatio(accent, background) < 3.2; ++attempt) {
        accentColor.l = std::min(0.88, accentColor.l + 0.04);
        accentColor.c = std::max(0.10, accentColor.c - 0.01);
        accent = fromOklch(accentColor);
    }
    for(int attempt = 0; attempt < 5 && PaletteExtractor::contrastRatio(complementaryAccent, background) < 3.2; ++attempt) {
        complementaryColor.l = std::min(0.88, complementaryColor.l + 0.04);
        complementaryColor.c = std::max(0.06, complementaryColor.c - 0.01);
        complementaryAccent = fromOklch(complementaryColor);
    }

    // Light-scheme variant (Ro Light): a pale cover tint and accents dark enough to read
    // on it. Text colours are not part of the palette; they come from the colour scheme.
    const Oklch lightBackgroundColor{0.955, std::clamp(source.c * 0.30, 0.012, 0.045), source.h};
    Oklch lightAccentColor{0.52, neutralSource ? 0.025 : std::clamp(source.c + 0.045, 0.10, 0.20), source.h};
    Oklch lightComplementaryColor{0.52, neutralSource ? 0.035 : std::clamp(source.c + 0.025, 0.08, 0.17),
                                  std::fmod(source.h + 160.0, 360.0)};
    const QColor lightBackground = fromOklch(lightBackgroundColor);
    QColor lightAccent = fromOklch(lightAccentColor);
    QColor lightComplementaryAccent = fromOklch(lightComplementaryColor);
    for(int attempt = 0; attempt < 6 && PaletteExtractor::contrastRatio(lightAccent, lightBackground) < 3.2; ++attempt) {
        lightAccentColor.l = std::max(0.30, lightAccentColor.l - 0.04);
        lightAccent = fromOklch(lightAccentColor);
    }
    for(int attempt = 0; attempt < 6
        && PaletteExtractor::contrastRatio(lightComplementaryAccent, lightBackground) < 3.2; ++attempt) {
        lightComplementaryColor.l = std::max(0.30, lightComplementaryColor.l - 0.04);
        lightComplementaryAccent = fromOklch(lightComplementaryColor);
    }

    return {
        {QStringLiteral("background"), background},
        {QStringLiteral("dominant"), dominant},
        {QStringLiteral("accent"), accent},
        {QStringLiteral("complementaryAccent"), complementaryAccent},
        {QStringLiteral("lightBackground"), lightBackground},
        {QStringLiteral("lightAccent"), lightAccent},
        {QStringLiteral("lightComplementaryAccent"), lightComplementaryAccent},
    };
}

} // namespace

QVariantMap PaletteExtractor::fromImage(const QImage &input)
{
    if(input.isNull()) {
        return fallback();
    }

    const QImage image = input.scaled(72, 72, Qt::KeepAspectRatio, Qt::SmoothTransformation).convertToFormat(QImage::Format_RGBA8888);
    struct Bucket {
        double weight = 0.0;
        double l = 0.0;
        double c = 0.0;
        double x = 0.0;
        double y = 0.0;
    };
    std::array<Bucket, 18> buckets{};

    for(int y = 0; y < image.height(); ++y) {
        for(int x = 0; x < image.width(); ++x) {
            const QColor color = QColor::fromRgba(image.pixel(x, y));
            if(color.alpha() < 180) {
                continue;
            }
            const Oklch value = toOklch(color);
            if(value.l < 0.08 || value.l > 0.96) {
                continue;
            }
            const double weight = 0.18 + value.c * 5.5;
            const int bucketIndex = std::clamp(static_cast<int>(value.h / 20.0), 0, 17);
            auto &bucket = buckets[static_cast<std::size_t>(bucketIndex)];
            bucket.weight += weight;
            bucket.l += value.l * weight;
            bucket.c += value.c * weight;
            bucket.x += std::cos(qDegreesToRadians(value.h)) * weight;
            bucket.y += std::sin(qDegreesToRadians(value.h)) * weight;
        }
    }

    const auto selected = std::max_element(buckets.begin(), buckets.end(), [](const Bucket &a, const Bucket &b) {
        return a.weight < b.weight;
    });
    if(selected == buckets.end() || selected->weight <= 0.0) {
        return fallback();
    }

    Oklch source;
    source.l = selected->l / selected->weight;
    source.c = std::clamp(selected->c / selected->weight, 0.03, 0.24);
    source.h = qRadiansToDegrees(std::atan2(selected->y, selected->x));
    if(source.h < 0.0) {
        source.h += 360.0;
    }
    return makePalette(fromOklch(source), source);
}

QVariantMap PaletteExtractor::fallback()
{
    const Oklch source{0.55, 0.12, 285.0};
    return makePalette(fromOklch(source), source);
}

double PaletteExtractor::contrastRatio(const QColor &a, const QColor &b)
{
    const double first = luminance(a);
    const double second = luminance(b);
    return (std::max(first, second) + 0.05) / (std::min(first, second) + 0.05);
}

} // namespace RoMusic
