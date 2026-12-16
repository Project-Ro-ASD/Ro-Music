// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import org.kde.kirigami as Kirigami

// Lives inside the window so Kirigami.Theme resolves against the active colour scheme
// (attached theme objects only follow the platform theme for items in a scene).
// Main.qml hands it to the Theme singleton.
Item {
    id: roles
    // Must stay visible and enabled: Kirigami skips hidden items and maps disabled
    // ones to the Disabled colour group. Zero size keeps it out of layout and input.
    width: 0
    height: 0

    Kirigami.Theme.colorSet: Kirigami.Theme.Window
    Kirigami.Theme.inherit: false

    readonly property color windowBackground: Kirigami.Theme.backgroundColor
    readonly property color windowText: Kirigami.Theme.textColor
    readonly property color viewBackground: viewSet.Kirigami.Theme.backgroundColor
    readonly property color viewText: viewSet.Kirigami.Theme.textColor
    readonly property color highlight: Kirigami.Theme.highlightColor
    readonly property color highlightedText: Kirigami.Theme.highlightedTextColor
    readonly property color focusRing: Kirigami.Theme.focusColor
    readonly property color negativeText: Kirigami.Theme.negativeTextColor
    readonly property color disabledText: Kirigami.Theme.disabledTextColor
    readonly property font defaultFont: Kirigami.Theme.defaultFont
    readonly property font smallFont: Kirigami.Theme.smallFont

    Item {
        id: viewSet
        Kirigami.Theme.colorSet: Kirigami.Theme.View
        Kirigami.Theme.inherit: false
    }
}
