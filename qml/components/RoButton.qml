// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Basic as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.roasd.RoMusic

Controls.Button {
    id: control
    property string iconName
    property color foregroundColor: Theme.text
    property color accentColor: "#78d7ff"
    property bool prominent: false
    property bool quiet: false

    implicitHeight: 42
    leftPadding: 14
    rightPadding: 14
    topPadding: 9
    bottomPadding: 9

    background: Rectangle {
        radius: Theme.radiusMedium
        color: control.prominent ? control.accentColor
               : control.quiet ? (control.hovered ? Qt.rgba(1, 1, 1, 0.08) : "transparent")
               : (control.down ? Qt.rgba(1, 1, 1, 0.15)
                               : (control.hovered ? Qt.rgba(1, 1, 1, 0.11) : Qt.rgba(1, 1, 1, 0.065)))
        border.width: control.quiet && !control.activeFocus ? 0 : 1
        border.color: control.activeFocus ? control.accentColor : Qt.rgba(1, 1, 1, 0.09)
    }

    contentItem: RowLayout {
        spacing: 8
        Kirigami.Icon {
            visible: control.iconName.length > 0
            source: control.iconName
            color: control.prominent ? "#101117" : control.foregroundColor
            Layout.preferredWidth: 18
            Layout.preferredHeight: 18
        }
        Text {
            Layout.fillWidth: true
            text: control.text
            color: control.prominent ? "#101117" : control.foregroundColor
            font.pixelSize: Theme.typeBody
            font.weight: control.prominent ? Font.DemiBold : Font.Medium
            elide: Text.ElideRight
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
        }
    }
}
