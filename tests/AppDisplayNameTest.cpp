// SPDX-License-Identifier: GPL-3.0-or-later
// Kullanıcıya görünen ad (Ro-ASD uygulama adlandırma v1): uygulama içi ad, masaüstü
// dosyası ve AppStream aynı adı söylemeli; kimlik ve eski marka araması korunmalı.
#include "AppDisplayName.h"

#include <QFile>
#include <QMap>
#include <QtTest>

namespace AppDisplayName = RoMusic::AppDisplayName;

namespace {

QString readFile(const char *path)
{
    QFile file(QString::fromUtf8(path));
    if(!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return {};
    }
    return QString::fromUtf8(file.readAll());
}

QMap<QString, QString> desktopEntry(const QString &text)
{
    QMap<QString, QString> values;
    bool inMain = false;
    for(const QString &raw : text.split(QLatin1Char('\n'))) {
        const QString line = raw.trimmed();
        if(line.startsWith(QLatin1Char('['))) {
            inMain = line == QLatin1String("[Desktop Entry]");
            continue;
        }
        if(!inMain || line.isEmpty() || line.startsWith(QLatin1Char('#'))) {
            continue;
        }
        const qsizetype eq = line.indexOf(QLatin1Char('='));
        if(eq > 0) {
            values.insert(line.left(eq), line.mid(eq + 1));
        }
    }
    return values;
}

} // namespace

class AppDisplayNameTest final : public QObject
{
    Q_OBJECT

private slots:
    void followsUiLanguage_data();
    void followsUiLanguage();
    void systemLocale();
    void desktopFileMatches();
    void metainfoMatches();
};

void AppDisplayNameTest::followsUiLanguage_data()
{
    QTest::addColumn<QStringList>("languages");
    QTest::addColumn<QString>("expected");
    QTest::newRow("tr-TR") << QStringList{"tr-TR", "tr"} << QStringLiteral("Müzik");
    QTest::newRow("tr_TR") << QStringList{"tr_TR"} << QStringLiteral("Müzik");
    QTest::newRow("en-US") << QStringList{"en-US", "en"} << QStringLiteral("Music");
    QTest::newRow("de: no German name, English") << QStringList{"de-DE", "de"} << QStringLiteral("Music");
    QTest::newRow("de then tr") << QStringList{"de-DE", "de", "tr"} << QStringLiteral("Müzik");
    QTest::newRow("en then tr") << QStringList{"en-GB", "tr"} << QStringLiteral("Music");
    QTest::newRow("empty") << QStringList{} << QStringLiteral("Music");
}

void AppDisplayNameTest::followsUiLanguage()
{
    QFETCH(QStringList, languages);
    QFETCH(QString, expected);
    QCOMPARE(AppDisplayName::forUiLanguages(languages), expected);
}

void AppDisplayNameTest::systemLocale()
{
    QCOMPARE(AppDisplayName::forUiLanguages(QLocale(QStringLiteral("tr_TR")).uiLanguages()),
             QStringLiteral("Müzik"));
    QCOMPARE(AppDisplayName::forUiLanguages(QLocale(QStringLiteral("en_US")).uiLanguages()),
             QStringLiteral("Music"));
}

void AppDisplayNameTest::desktopFileMatches()
{
    const QString text = readFile(RO_MUSIC_TEST_DESKTOP_FILE);
    QVERIFY(!text.isEmpty());
    const auto entry = desktopEntry(text);
    QCOMPARE(entry.value(QStringLiteral("Name")), AppDisplayName::english());
    QCOMPARE(entry.value(QStringLiteral("Name[tr]")), AppDisplayName::turkish());
    // Eski marka adı aramada bulunur; Türkçe oturum kendi Keywords[tr]'sini okur.
    for(const QString &key : {QStringLiteral("Keywords"), QStringLiteral("Keywords[tr]")}) {
        const QStringList keywords = entry.value(key).split(QLatin1Char(';'), Qt::SkipEmptyParts);
        QVERIFY2(keywords.contains(QStringLiteral("Ro-Music")), qPrintable(key));
        QVERIFY2(keywords.contains(QStringLiteral("RoMusic")), qPrintable(key));
    }
    // Kimlik değişmez.
    QCOMPARE(entry.value(QStringLiteral("Exec")), QStringLiteral("ro-music %U"));
    QCOMPARE(entry.value(QStringLiteral("Icon")), QStringLiteral("org.roasd.RoMusic"));
    QCOMPARE(entry.value(QStringLiteral("StartupWMClass")), QStringLiteral("org.roasd.RoMusic"));
}

void AppDisplayNameTest::metainfoMatches()
{
    const QString text = readFile(RO_MUSIC_TEST_METAINFO_FILE);
    QVERIFY(!text.isEmpty());
    QVERIFY(text.contains(QStringLiteral("<id>org.roasd.RoMusic</id>")));
    QVERIFY(text.contains(QStringLiteral("<name>") + AppDisplayName::english() + QStringLiteral("</name>")));
    QVERIFY(text.contains(QStringLiteral("<name xml:lang=\"tr\">") + AppDisplayName::turkish()
                          + QStringLiteral("</name>")));
    QVERIFY(text.contains(QStringLiteral("<dbus type=\"user\">org.mpris.MediaPlayer2.RoMusic</dbus>")));
}

QTEST_APPLESS_MAIN(AppDisplayNameTest)
#include "AppDisplayNameTest.moc"
