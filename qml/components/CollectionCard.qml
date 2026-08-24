// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Basic as Controls
import QtQuick.Layouts
import org.roasd.RoMusic

Controls.AbstractButton {
    id: root
    required property string kind
    required property string name
    required property int trackCount
    required property color foregroundColor
    required property color mutedColor
    required property color accentColor
    property bool selected: false

    width: 214
    height: 258
    hoverEnabled: true
    activeFocusOnTab: false
    Accessible.name: qsTr("%1, %2 parça").arg(name).arg(trackCount)

    background: Rectangle {
        radius: Theme.radiusLarge
        color: root.down
               ? Qt.rgba(root.accentColor.r, root.accentColor.g, root.accentColor.b, 0.22)
               : (root.selected
                  ? Qt.rgba(root.accentColor.r, root.accentColor.g, root.accentColor.b, 0.16)
                  : (root.hovered ? Qt.rgba(1, 1, 1, 0.105) : Qt.rgba(1, 1, 1, 0.055)))
        border.width: root.activeFocus || root.selected ? 2 : 1
        border.color: root.activeFocus || root.selected ? root.accentColor : Theme.divider
    }

    contentItem: ColumnLayout {
        spacing: Theme.space2

        CollectionArtwork {
            Layout.fillWidth: true
            Layout.preferredHeight: 178
            kind: root.kind
            name: root.name
            accentColor: root.accentColor
            cornerRadius: Theme.radiusMedium
        }
        Text {
            Layout.fillWidth: true
            text: root.name
            color: root.foregroundColor
            font.pixelSize: Theme.typeSubtitle
            font.bold: true
            elide: Text.ElideRight
        }
        Text {
            text: qsTr("%1 parça").arg(root.trackCount)
            color: root.mutedColor
            font.pixelSize: Theme.typeCaption
        }
    }

    leftPadding: Theme.space3
    rightPadding: Theme.space3
    topPadding: Theme.space3
    bottomPadding: Theme.space3
    HoverHandler { cursorShape: Qt.PointingHandCursor }
}
