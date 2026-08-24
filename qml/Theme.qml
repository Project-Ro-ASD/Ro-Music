// SPDX-License-Identifier: GPL-3.0-or-later
pragma Singleton

import QtQuick

QtObject {
    readonly property color appBackground: "#0d0e13"
    readonly property color panel: "#15171e"
    readonly property color panelRaised: "#1d2029"
    readonly property color surfaceGlass: Qt.rgba(0.11, 0.105, 0.15, 0.74)
    readonly property color surfaceHover: Qt.rgba(1, 1, 1, 0.085)
    readonly property color outlineStrong: Qt.rgba(1, 1, 1, 0.16)
    readonly property color text: "#f5f6fa"
    readonly property color textMuted: "#a8acb8"
    readonly property color divider: Qt.rgba(1, 1, 1, 0.09)
    readonly property color danger: "#ff7d87"

    readonly property int space1: 4
    readonly property int space2: 8
    readonly property int space3: 12
    readonly property int space4: 16
    readonly property int space5: 24
    readonly property int space6: 32

    readonly property int radiusSmall: 8
    readonly property int radiusMedium: 12
    readonly property int radiusLarge: 18
    readonly property int radiusHero: 28

    readonly property int typeCaption: 12
    readonly property int typeBody: 15
    readonly property int typeSubtitle: 17
    readonly property int typeTitle: 23
    readonly property int typeHero: 32
}
