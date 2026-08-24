// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Basic as Controls
import org.kde.kirigami as Kirigami
import org.roasd.RoMusic

Controls.Button {
    id: control
    property string iconName
    property color foregroundColor: Theme.text
    property color accentColor: "#78d7ff"
    property bool prominent: false
    property int diameter: 42

    implicitWidth: diameter
    implicitHeight: diameter
    padding: 9

    background: Rectangle {
        radius: width / 2
        color: control.prominent
               ? control.accentColor
               : (control.down ? Qt.rgba(1, 1, 1, 0.16)
                               : (control.hovered ? Qt.rgba(1, 1, 1, 0.11) : Qt.rgba(1, 1, 1, 0.055)))
        border.width: control.activeFocus ? 2 : 1
        border.color: control.activeFocus ? control.accentColor : Qt.rgba(1, 1, 1, 0.08)
    }

    contentItem: Kirigami.Icon {
        source: control.iconName
        color: control.prominent ? "#101117" : control.foregroundColor
        opacity: control.enabled ? 1 : 0.34
    }
}
