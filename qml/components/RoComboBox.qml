// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Basic as Controls
import org.kde.kirigami as Kirigami
import org.roasd.RoMusic

Controls.ComboBox {
    id: control
    property color foregroundColor: Theme.text
    property color mutedColor: Theme.textMuted
    property color accentColor: "#78d7ff"

    implicitHeight: 42
    leftPadding: 13
    rightPadding: 38

    delegate: Controls.ItemDelegate {
        id: option
        required property var modelData
        required property int index
        width: ListView.view ? ListView.view.width : control.width
        implicitHeight: 40
        highlighted: control.highlightedIndex === index
        contentItem: Text {
            text: control.textRole.length > 0 ? option.modelData[control.textRole] : option.modelData
            color: control.foregroundColor
            font.pixelSize: Theme.typeBody
            verticalAlignment: Text.AlignVCenter
            elide: Text.ElideRight
        }
        background: Rectangle {
            radius: Theme.radiusSmall
            color: option.highlighted ? Qt.rgba(control.accentColor.r, control.accentColor.g, control.accentColor.b, 0.17)
                                      : (option.hovered ? Qt.rgba(1, 1, 1, 0.08) : "transparent")
        }
    }

    indicator: Kirigami.Icon {
        x: control.width - width - 12
        y: Math.round((control.height - height) / 2)
        width: 18
        height: 18
        source: "go-down"
        color: control.mutedColor
    }

    contentItem: Text {
        leftPadding: 0
        rightPadding: 0
        text: control.displayText
        color: control.foregroundColor
        font.pixelSize: Theme.typeBody
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }

    background: Rectangle {
        radius: Theme.radiusMedium
        color: control.down ? Qt.rgba(1, 1, 1, 0.13) : Qt.rgba(1, 1, 1, 0.065)
        border.width: control.activeFocus ? 2 : 1
        border.color: control.activeFocus ? control.accentColor : Theme.divider
    }

    popup: Controls.Popup {
        y: control.height + 5
        width: control.width
        implicitHeight: Math.min(contentItem.implicitHeight + 12, 280)
        padding: 6
        contentItem: ListView {
            clip: true
            implicitHeight: contentHeight
            model: control.popup.visible ? control.delegateModel : null
            currentIndex: control.highlightedIndex
            Controls.ScrollIndicator.vertical: Controls.ScrollIndicator { }
        }
        background: Rectangle {
            radius: Theme.radiusMedium
            color: Theme.panelRaised
            border.width: 1
            border.color: Theme.divider
        }
    }
}
