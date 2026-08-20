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
    void transparentImageUsesFallback();
};

void PaletteExtractorTest::fallbackContainsUsableColors()
{
    const QVariantMap palette = PaletteExtractor::fallback();
    const QStringList required = {
        QStringLiteral("background"),
        QStringLiteral("foreground"),
        QStringLiteral("mutedForeground"),
        QStringLiteral("dominant"),
        QStringLiteral("accent"),
        QStringLiteral("complementaryAccent"),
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

void PaletteExtractorTest::transparentImageUsesFallback()
{
    QImage image(32, 32, QImage::Format_ARGB32);
    image.fill(Qt::transparent);

    QCOMPARE(PaletteExtractor::fromImage(image), PaletteExtractor::fallback());
}

QTEST_GUILESS_MAIN(PaletteExtractorTest)

#include "PaletteExtractorTest.moc"
