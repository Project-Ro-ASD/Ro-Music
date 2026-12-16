// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as Controls

// Round icon-only platform button. Media transport and drawer toggles stand alone,
// which is where Ro-Theme (rehber 03) allows round/pill shapes; the style draws it.
Controls.RoundButton {
    id: control
    property string iconName
    property color foregroundColor
    property color accentColor
    property bool prominent: false
    property int diameter: 42

    implicitWidth: diameter
    implicitHeight: diameter
    padding: Math.round(diameter * 0.22)
    display: Controls.AbstractButton.IconOnly
    text: Accessible.name
    icon.name: iconName
    icon.width: Math.round(diameter * 0.46)
    icon.height: Math.round(diameter * 0.46)
    highlighted: prominent
    flat: !prominent
}
