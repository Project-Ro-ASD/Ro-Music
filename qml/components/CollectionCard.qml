// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as Controls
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

    // Ro card (rehber 01 · COL-33): background + text mix, hover/pressed mixes from
    // RoTokens, no border or shadow; selection and keyboard focus use scheme roles.
    background: Rectangle {
        radius: Theme.radiusLarge
        color: root.selected ? Qt.alpha(Theme.highlight, RoTokens.opacityListSelected)
               : Theme.mix(Theme.appBackground, Theme.text,
                           root.down ? RoTokens.opacityMixPressed
                                     : (root.hovered ? RoTokens.opacityHover + RoTokens.opacityMixCard
                                                     : RoTokens.opacityMixCard))
        border.width: root.visualFocus ? 2 : 0
        border.color: Theme.focusColor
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
            font.pointSize: Theme.typeSubtitle
            font.bold: true
            elide: Text.ElideRight
        }
        Text {
            text: qsTr("%1 parça").arg(root.trackCount)
            color: root.mutedColor
            font.pointSize: Theme.typeCaption
        }
    }

    leftPadding: Theme.space3
    rightPadding: Theme.space3
    topPadding: Theme.space3
    bottomPadding: Theme.space3
    HoverHandler { cursorShape: Qt.PointingHandCursor }
}
