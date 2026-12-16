// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as Controls

// Volume uses the platform slider so Ro-Style draws groove, fill and handle with the
// Ro scheme (Ro-Theme rehber 03: sliders are never hand drawn). The cover-driven
// animation lives in the seek wave, not here. Extra properties are kept for callers.
Controls.Slider {
    id: control
    property color accentColor
    property color secondaryColor
    property color inactiveColor
    property int animationMode: 0

    implicitWidth: 118
}
