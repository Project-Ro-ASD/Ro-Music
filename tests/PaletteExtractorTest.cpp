// SPDX-License-Identifier: GPL-3.0-or-later
#include "visual/PaletteExtractor.h"

#include <QColor>
#include <QImage>
#include <QtTest>

using RoMusic::PaletteExtractor;

class PaletteExtractorTest final : public QObject
{
    Q_OBJECT

private slots:
    void fallbackContainsUsableColors();
    void extractsAccessiblePalette();
    void accentStaysInCoverColorFamily_data();
    void accentStaysInCoverColorFamily();
    void colorfulCenterOutweighsWhiteFrame();
    void transparentImageUsesFallback();
};

namespace {

double hueDistance(const QColor &first, const QColor &second)
{
    const double firstHue = first.toHsv().hsvHueF() * 360.0;
    const double secondHue = second.toHsv().hsvHueF() * 360.0;
    const double direct = qAbs(firstHue - secondHue);
    return std::min(direct, 360.0 - direct);
}

} // namespace

void PaletteExtractorTest::fallbackContainsUsableColors()
{
    const QVariantMap palette = PaletteExtractor::fallback();
    const QStringList required = {
        QStringLiteral("background"),
        QStringLiteral("dominant"),
        QStringLiteral("accent"),
        QStringLiteral("complementaryAccent"),
        QStringLiteral("lightBackground"),
        QStringLiteral("lightAccent"),
        QStringLiteral("lightComplementaryAccent"),
    };

    for(const QString &key : required) {
        QVERIFY2(palette.contains(key), qPrintable(key));
        QVERIFY(palette.value(key).value<QColor>().isValid());
    }
}

void PaletteExtractorTest::extractsAccessiblePalette()
{
    QImage image(96, 96, QImage::Format_RGB32);
    image.fill(QColor(QStringLiteral("#cf3348")));

    const QVariantMap palette = PaletteExtractor::fromImage(image);
    const QColor background = palette.value(QStringLiteral("background")).value<QColor>();
    const QColor accent = palette.value(QStringLiteral("accent")).value<QColor>();

    QVERIFY(background.isValid());
    QVERIFY(accent.isValid());
    QVERIFY(PaletteExtractor::contrastRatio(accent, background) >= 3.2);
}

void PaletteExtractorTest::accentStaysInCoverColorFamily_data()
{
    QTest::addColumn<QColor>("coverColor");
    QTest::newRow("warm-red") << QColor(QStringLiteral("#cf3348"));
    QTest::newRow("orange") << QColor(QStringLiteral("#e57824"));
    QTest::newRow("cool-blue") << QColor(QStringLiteral("#326acb"));
    QTest::newRow("green") << QColor(QStringLiteral("#278b58"));
    QTest::newRow("purple") << QColor(QStringLiteral("#824bc4"));
}

void PaletteExtractorTest::accentStaysInCoverColorFamily()
{
    QFETCH(QColor, coverColor);
    QImage image(96, 96, QImage::Format_RGB32);
    image.fill(coverColor);

    const QVariantMap palette = PaletteExtractor::fromImage(image);
    const QColor background = palette.value(QStringLiteral("background")).value<QColor>();
    const QColor accent = palette.value(QStringLiteral("accent")).value<QColor>();
    const QColor complementary = palette.value(QStringLiteral("complementaryAccent")).value<QColor>();

    QVERIFY2(hueDistance(accent, coverColor) <= 35.0,
             qPrintable(QStringLiteral("accent=%1 cover=%2").arg(accent.name(), coverColor.name())));
    QVERIFY(PaletteExtractor::contrastRatio(accent, background) >= 3.2);
    QVERIFY(PaletteExtractor::contrastRatio(complementary, background) >= 3.2);
    QVERIFY(hueDistance(accent, complementary) >= 90.0);

    // Ro Light variant: pale tint, accents that still read on it and keep the cover hue.
    const QColor lightBackground = palette.value(QStringLiteral("lightBackground")).value<QColor>();
    const QColor lightAccent = palette.value(QStringLiteral("lightAccent")).value<QColor>();
    const QColor lightComplementary = palette.value(QStringLiteral("lightComplementaryAccent")).value<QColor>();
    QVERIFY(lightBackground.lightnessF() > 0.85);
    QVERIFY(PaletteExtractor::contrastRatio(lightAccent, lightBackground) >= 3.2);
    QVERIFY(PaletteExtractor::contrastRatio(lightComplementary, lightBackground) >= 3.2);
    QVERIFY2(hueDistance(lightAccent, coverColor) <= 35.0,
             qPrintable(QStringLiteral("lightAccent=%1 cover=%2").arg(lightAccent.name(), coverColor.name())));
}

void PaletteExtractorTest::colorfulCenterOutweighsWhiteFrame()
{
    QImage image(120, 120, QImage::Format_RGB32);
    image.fill(Qt::white);
    for(int y = 18; y < 102; ++y) {
        for(int x = 18; x < 102; ++x) {
            image.setPixelColor(x, y, QColor(QStringLiteral("#d34232")));
        }
    }

    const QVariantMap palette = PaletteExtractor::fromImage(image);
    const QColor accent = palette.value(QStringLiteral("accent")).value<QColor>();
    QVERIFY(hueDistance(accent, QColor(QStringLiteral("#d34232"))) <= 35.0);
}

void PaletteExtractorTest::transparentImageUsesFallback()
{
    QImage image(32, 32, QImage::Format_ARGB32);
    image.fill(Qt::transparent);

    QCOMPARE(PaletteExtractor::fromImage(image), PaletteExtractor::fallback());
}

QTEST_GUILESS_MAIN(PaletteExtractorTest)

#include "PaletteExtractorTest.moc"
