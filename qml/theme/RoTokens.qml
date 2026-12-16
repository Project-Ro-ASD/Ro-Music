// SPDX-FileCopyrightText: Project Ro-ASD
// SPDX-License-Identifier: GPL-3.0-or-later
pragma Singleton
import QtCore
import QtQuick

// Ro tasarım token'ları (QML). ./ro generate tarafından core/tokens'tan ÜRETİLİR, elle düzenlenmez.
// WGT-02: ro-theme paketi bu dosyayı /usr/share/ro-theme/qml/RoTokens.qml olarak kurar. ro-widgets derlenirken
// oradan alır (elle kopyalama yok, TOK-16); widget qmldir: singleton RoTokens 1.0 RoTokens.qml
// PSU-05: aynı içerik org.ro.theme modülünde de kurulur (/usr/share/ro-theme/qml/org/ro/theme/RoTokens.qml);
// paket mimariden bağımsız olduğu için dizin içe aktarımı kullanılır:
//   import "file:///usr/share/ro-theme/qml/org/ro/theme"   ya da QML_IMPORT_PATH=/usr/share/ro-theme/qml ile import org.ro.theme
// Renkler bu dosyada yok: Kirigami.Theme kullan, böylece her renk şemasıyla uyumlu kalır. İkinci renk (arduvaz)
// da sabit değil: secondary()/tinted() Kirigami renklerinden ve vurgudan hesaplar.
// Süreler taban değerdir (ms); Plasma animasyon hızı çarpanını (AnimationDurationFactor) uygulamak widget'ın işidir.
QtObject {
    readonly property real radiusSm: 8
    readonly property real radiusMd: 12
    readonly property real radiusLg: 18
    readonly property real radiusXl: 24
    readonly property real radiusPanel: 18
    readonly property real radiusPopup: 18
    readonly property real radiusWidget: 18
    readonly property real radiusWindow: 12
    readonly property real radiusXs: 4
    readonly property real radiusTitleButton: 6
    readonly property real spaceXs: 4
    readonly property real spaceSm: 8
    readonly property real spaceMd: 12
    readonly property real spaceLg: 16
    readonly property real spaceXl: 24
    readonly property real borderWidth: 1
    readonly property real popupPadding: 12
    readonly property real opacityGlass: 0.85
    readonly property real opacityGlassStrong: 0.92
    readonly property real opacityHover: 0.08
    readonly property real opacityDisabled: 0.42
    readonly property real opacitySolid: 1.0
    readonly property real opacityMixCard: 0.07
    readonly property real opacitySecondaryTint: 0.22
    readonly property real opacityMixPressed: 0.14
    readonly property real opacityListCurrent: 0.15
    readonly property real opacityListSelected: 0.3
    readonly property real opacityListSelectedHover: 0.4
    readonly property real opacityScrollbarLight: 0.85
    readonly property real opacityScrollbarHoverLight: 1.0
    readonly property real opacityScrollbarDark: 0.5
    readonly property real opacityScrollbarHoverDark: 0.9
    readonly property real opacityScrollbarGroove: 0.08
    readonly property real opacityButtonEdge: 0.2
    readonly property real opacityIndicatorEdge: 0.5
    readonly property real opacitySwitchTrackOff: 0.25
    readonly property real opacitySliderGroove: 0.2
    readonly property real opacitySliderHover: 0.12
    readonly property real opacitySeparator: 0.15
    readonly property real opacityTaskNormal: 0.1
    readonly property real opacityTaskNormalLine: 0.3
    readonly property real opacityTaskFocus: 0.3
    readonly property real opacityTaskHover: 0.18
    readonly property real opacityTaskHoverLine: 0.6
    readonly property real opacityTaskMinimized: 0.05
    readonly property real opacityTaskMinimizedLine: 0.15
    readonly property real opacityTaskAttention: 0.3
    readonly property real opacityTaskProgress: 0.35
    readonly property real opacityTabActive: 0.15
    readonly property real opacityFrameEdge: 0.15
    readonly property real opacityListSection: 0.05
    readonly property real opacityWindowShadow: 0.35
    readonly property real opacityPopupShadow: 0.38
    readonly property real motionWindowOpenMs: 185
    readonly property real motionWindowCloseMs: 155
    readonly property real motionWindowMinimizeMs: 170
    readonly property real motionScaleFrom: 0.975
    readonly property real motionSlidePx: 18
    readonly property real motionFastMs: 120

    function _lin(c) { return c <= 0.04045 ? c / 12.92 : Math.pow((c + 0.055) / 1.055, 2.4) }
    function _gam(c) { c = Math.min(1, Math.max(0, c)); return c <= 0.0031308 ? 12.92 * c : 1.055 * Math.pow(c, 1 / 2.4) - 0.055 }
    function _lab(c) {
        const r = _lin(c.r), g = _lin(c.g), b = _lin(c.b)
        const l = Math.cbrt(0.4122214708 * r + 0.5363325363 * g + 0.0514459929 * b)
        const m = Math.cbrt(0.2119034982 * r + 0.6806995451 * g + 0.1073969566 * b)
        const s = Math.cbrt(0.0883024619 * r + 0.2817188376 * g + 0.6299787005 * b)
        return [0.2104542553 * l + 0.7936177850 * m - 0.0040720468 * s,
                1.9779984951 * l - 2.4285922050 * m + 0.4505937099 * s,
                0.0259040371 * l + 0.7827717662 * m - 0.8086757660 * s]
    }
    // Ara renk ayarı: kdeglobals [Ro] SecondaryColor = accent (vurguya uyar, varsayılan) | off (yalnız gri + vurgu)
    // | r,g,b (sabit renk, ör. adaçayı). Ro-Plasma-Setup ve Sistem Ayarları yazar; Ro-Style aynı anahtarı okur.
    // QSettings dosya değişince haber vermediği için 3 saniyede bir yeniden okunur (yalnız değiştiyse ayrıştırır).
    property string secondaryColorSetting: "accent"
    property Settings _secondaryConfig: Settings {
        location: StandardPaths.writableLocation(StandardPaths.GenericConfigLocation) + "/kdeglobals"
        category: "Ro"
    }
    function _readSecondaryColor() {
        _secondaryConfig.sync()
        const value = _secondaryConfig.value("SecondaryColor", "accent")
        // "r,g,b" QSettings'te liste olarak gelir
        const text = Array.isArray(value) ? value.join(",") : String(value)
        if (text !== secondaryColorSetting) {
            secondaryColorSetting = text
        }
    }
    property Timer _secondaryPoll: Timer {
        interval: 3000
        running: true
        repeat: true
        triggeredOnStart: true
        onTriggered: _readSecondaryColor()
    }
    // tonun yönü: vurgu, ayardaki sabit renk ya da (kapalıysa) hiç
    function secondaryTarget(accent) {
        const setting = secondaryColorSetting
        if (setting === "off") {
            return null
        }
        const rgb = setting.split(",")
        if (rgb.length === 3) {
            return Qt.rgba(Number(rgb[0]) / 255, Number(rgb[1]) / 255, Number(rgb[2]) / 255, 1)
        }
        return accent
    }
    // base rengini ara renk yönüne (secondaryTarget: vurgu / sabit renk) amount kadar kaydırır (varsayılan
    // opacitySecondaryTint); ayar kapalıysa base olduğu gibi döner; alfa korunur
    function tinted(base, accent, amount) {
        const f = amount === undefined ? opacitySecondaryTint : amount
        base = Qt.lighter(base, 1.0)  // "#rrggbb" yazısını da renge çevirir
        const target = secondaryTarget(accent)
        if (target === null) {
            return base
        }
        const p = _lab(base), q = _lab(Qt.lighter(target, 1.0))
        const L = p[0], A = p[1] + (q[1] - p[1]) * f, B = p[2] + (q[2] - p[2]) * f
        const l = Math.pow(L + 0.3963377774 * A + 0.2158037573 * B, 3)
        const m = Math.pow(L - 0.1055613458 * A - 0.0638541728 * B, 3)
        const s = Math.pow(L - 0.0894841775 * A - 1.2914855480 * B, 3)
        return Qt.rgba(_gam(4.0767416621 * l - 3.3077115913 * m + 0.2309699292 * s),
                       _gam(-1.2684380046 * l + 2.6097574011 * m - 0.3413193965 * s),
                       _gam(-0.0041960863 * l - 0.7034186147 * m + 1.7076147010 * s), base.a)
    }
    // ikinci renk yüzeyi: zemin ile yazı rengi arasında mix kadar (kart için opacityMixCard), sonra vurguya kaydırılmış
    function secondary(background, text, accent, mix) {
        const k = mix === undefined ? opacityMixCard : mix
        background = Qt.lighter(background, 1.0); text = Qt.lighter(text, 1.0)
        return tinted(Qt.rgba(background.r + (text.r - background.r) * k, background.g + (text.g - background.g) * k,
                              background.b + (text.b - background.b) * k, 1), accent)
    }
}
