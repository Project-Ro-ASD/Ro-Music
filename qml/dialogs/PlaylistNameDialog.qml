// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Basic as Controls
import QtQuick.Layouts
import org.roasd.RoMusic

Controls.Dialog {
    id: root
    property alias placeholderText: nameField.placeholderText
    property real recordingId: -1
    property color foregroundColor: Theme.text
    property color mutedColor: Theme.textMuted
    property color accentColor: "#78d7ff"

    signal submitted(string name, real recordingId)

    modal: true
    focus: true
    width: Math.min(420, parent ? parent.width - 48 : 420)
    x: parent ? Math.round((parent.width - width) / 2) : 0
    y: parent ? Math.round((parent.height - height) / 2) : 0
    standardButtons: Controls.Dialog.Ok | Controls.Dialog.Cancel
    closePolicy: Controls.Popup.CloseOnEscape

    onOpened: {
        nameField.text = ""
        nameField.forceActiveFocus()
    }
    onAccepted: {
        const name = nameField.text.trim()
        if (name.length > 0)
            submitted(name, recordingId)
    }

    background: Rectangle {
        radius: Theme.radiusLarge
        color: "#20232c"
        border.width: 1
        border.color: Qt.rgba(1, 1, 1, 0.16)
    }

    contentItem: ColumnLayout {
        spacing: Theme.space3
        Text {
            Layout.fillWidth: true
            visible: root.recordingId > 0
            text: qsTr("Liste oluşturulduğunda seçtiğin parça otomatik olarak eklenecek.")
            color: root.mutedColor
            font.pixelSize: Theme.typeCaption
            wrapMode: Text.Wrap
        }
        Controls.TextField {
            id: nameField
            Layout.fillWidth: true
            implicitWidth: 330
            color: root.foregroundColor
            placeholderTextColor: root.mutedColor
            selectByMouse: true
            onAccepted: root.accept()
            background: Rectangle {
                implicitHeight: 46
                radius: Theme.radiusMedium
                color: Qt.rgba(1, 1, 1, 0.06)
                border.width: nameField.activeFocus ? 2 : 1
                border.color: nameField.activeFocus ? root.accentColor : Qt.rgba(1, 1, 1, 0.12)
            }
        }
    }
}
