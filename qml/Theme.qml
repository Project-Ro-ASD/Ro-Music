// SPDX-License-Identifier: GPL-3.0-or-later
pragma Singleton

import QtQuick
import org.kde.kirigami as Kirigami
import org.roasd.RoMusic

// Ro-Theme bridge. Colours come from the active KDE colour scheme (Ro Light/Ro Dark or
// whatever the user picked) through Kirigami.Theme roles read by a ThemeRoles item that
// Main.qml places in the window; shapes and spacing come from RoTokens, type sizes from
// the system font. Nothing here is a fixed colour: surfaces without a scheme role are
// background + text mixes (Ro-Theme 02 · COL-33). The only cover-driven colours (window
// wash and seek wave) live in Main.qml.
QtObject {
    id: theme

    property ThemeRoles roles: null

    // Straight sRGB interpolation ("zemin + metin × oran", Ro-Theme 02 · COL-33).
    // Kirigami.ColorUtils.linearInterpolation shifts the hue of saturated colours
    // (a dark red cover tone came out navy), so the cover wash cannot use it.
    function mix(from, to, amount) {
        const t = Math.max(0, Math.min(1, amount))
        return Qt.rgba(from.r + (to.r - from.r) * t,
                       from.g + (to.g - from.g) * t,
                       from.b + (to.b - from.b) * t,
                       from.a + (to.a - from.a) * t)
    }

    readonly property bool ready: roles !== null
    readonly property color appBackground: ready ? roles.windowBackground : "transparent"
    readonly property color text: ready ? roles.windowText : "transparent"
    readonly property bool dark: ready && Kirigami.ColorUtils.brightnessForColor(roles.windowBackground)
                                          === Kirigami.ColorUtils.Dark
    // Ro secondary text: background/text mix that lands on the scheme's inactive text.
    readonly property color textMuted: ready ? mix(roles.viewBackground, roles.viewText, 0.72) : "transparent"
    readonly property color panel: ready ? mix(roles.viewBackground, roles.viewText, RoTokens.opacityMixCard)
                                         : "transparent"
    readonly property color panelRaised: ready ? mix(roles.viewBackground, roles.viewText, 0.12) : "transparent"
    readonly property color surfaceGlass: Qt.alpha(panel, RoTokens.opacityGlass)
    readonly property color surfaceHover: Qt.alpha(text, RoTokens.opacityHover)
    readonly property color outlineStrong: Qt.alpha(text, RoTokens.opacityButtonEdge)
    readonly property color divider: Qt.alpha(text, RoTokens.opacitySeparator)
    readonly property color danger: ready ? roles.negativeText : "transparent"
    readonly property color highlight: ready ? roles.highlight : "transparent"
    readonly property color highlightedText: ready ? roles.highlightedText : "transparent"
    readonly property color focusColor: ready ? roles.focusRing : "transparent"

    readonly property int space1: RoTokens.spaceXs
    readonly property int space2: RoTokens.spaceSm
    readonly property int space3: RoTokens.spaceMd
    readonly property int space4: RoTokens.spaceLg
    readonly property int space5: RoTokens.spaceXl
    readonly property int space6: RoTokens.spaceXl + RoTokens.spaceSm

    readonly property int radiusSmall: RoTokens.radiusSm
    readonly property int radiusMedium: RoTokens.radiusMd
    readonly property int radiusLarge: RoTokens.radiusLg
    readonly property int radiusHero: RoTokens.radiusXl

    // Point sizes derived from the user's general font (Ro-Theme 02: never fixed px).
    readonly property real typeBody: ready ? roles.defaultFont.pointSize : 10
    readonly property real typeCaption: ready ? Math.max(roles.smallFont.pointSize, typeBody * 0.85) : 9
    readonly property real typeSubtitle: typeBody * 1.15
    readonly property real typeTitle: typeBody * 1.55
    readonly property real typeHero: typeBody * 2.15
}
