// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as Controls

// Thin wrapper over the platform button: Ro-Style draws it with the Ro scheme
// (Ro-Theme rehber 03). `prominent` maps to the highlighted (accent) button and
// `quiet` to a flat one. Colour properties are kept for call-site compatibility.
Controls.Button {
    id: control
    property string iconName
    property color foregroundColor
    property color accentColor
    property bool prominent: false
    property bool quiet: false

    icon.name: iconName
    highlighted: prominent
    flat: quiet
}
