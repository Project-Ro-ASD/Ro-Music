// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Basic as Controls
import org.roasd.RoMusic

Controls.Dialog {
    id: root
    required property color foregroundColor
    property string message: ""
    property int preferredWidth: 460
    property int messageWidth: 390

    modal: true
    focus: true
    width: Math.min(preferredWidth, parent ? parent.width - 48 : preferredWidth)
    height: Math.min(parent ? parent.height - 48 : 240,
                     Math.max(210, messageText.implicitHeight + 150))
    x: parent ? Math.round((parent.width - width) / 2) : 0
    y: parent ? Math.round((parent.height - height) / 2) : 0
    standardButtons: Controls.Dialog.Yes | Controls.Dialog.No

    contentItem: Text {
        id: messageText
        width: Math.min(root.messageWidth, root.availableWidth)
        text: root.message
        color: root.foregroundColor
        font.pixelSize: Theme.typeBody
        wrapMode: Text.Wrap
    }

    background: Rectangle {
        radius: Theme.radiusLarge
        color: "#20232c"
        border.width: 1
        border.color: Theme.divider
    }
}
