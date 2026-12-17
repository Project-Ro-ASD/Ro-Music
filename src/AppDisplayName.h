// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QLocale>
#include <QString>
#include <QStringList>

// Kullanıcıya görünen uygulama adı (Ro-ASD uygulama adlandırma v1): "Ro" takısı yok,
// sistem diline göre işlevsel ad. Masaüstü dosyasındaki Name= / Name[tr]= ve AppStream
// <name> ile aynıdır (tests/AppDisplayNameTest.cpp bunu denetler).
//
// Ürün kimlikleri bu addan bağımsızdır ve değişmez: QCoreApplication::applicationName
// "Ro-Music" (ayar yolu ve --version), ro-music, org.roasd.RoMusic,
// org.mpris.MediaPlayer2.RoMusic.
namespace RoMusic::AppDisplayName {

inline QString turkish() { return QStringLiteral("Müzik"); }
inline QString english() { return QStringLiteral("Music"); }

// Masaüstü dosyası gibi: dil tercih sırasında Türkçe ya da İngilizce'den ilki gelen
// kazanır; ikisi de yoksa İngilizce.
inline QString forUiLanguages(const QStringList &uiLanguages)
{
    for(const QString &tag : uiLanguages) {
        const QString language = tag.section(QLatin1Char('-'), 0, 0)
                                     .section(QLatin1Char('_'), 0, 0).toLower();
        if(language == QLatin1String("tr")) {
            return turkish();
        }
        if(language == QLatin1String("en")) {
            return english();
        }
    }
    return english();
}

inline QString current() { return forUiLanguages(QLocale().uiLanguages()); }

} // namespace RoMusic::AppDisplayName
