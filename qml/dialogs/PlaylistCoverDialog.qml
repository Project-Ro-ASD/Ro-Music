// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Basic as Controls
import QtQuick.Layouts
import org.roasd.RoMusic
import "../components"

Controls.Dialog {
    id: root
    required property var coverModel
    required property color foregroundColor
    required property color mutedColor
    required property color accentColor
    property real playlistId: -1
    property string selectedKey: ""
    signal coverSelected(real playlistId, string coverKey)

    modal: true
    focus: true
    title: qsTr("Çalma listesi kapağı")
    standardButtons: Controls.Dialog.Cancel
    width: Math.min(620, parent ? parent.width - 48 : 620)
    height: Math.min(560, parent ? parent.height - 48 : 560)
    x: parent ? Math.round((parent.width - width) / 2) : 0
    y: parent ? Math.round((parent.height - height) / 2) : 0

    contentItem: ColumnLayout {
        spacing: Theme.space3
        Text {
            Layout.fillWidth: true
            text: qsTr("Otomatik seçilen kapağı değiştirebilirsin. Tüm seçenekler hafif, vektörel Qt çizimleridir.")
            color: root.mutedColor
            font.pixelSize: Theme.typeBody
            wrapMode: Text.Wrap
        }
        GridView {
            id: coverGrid
            Layout.fillWidth: true
            Layout.fillHeight: true
            model: root.coverModel
            cellWidth: 138
            cellHeight: 154
            clip: true
            delegate: Controls.Button {
                id: coverButton
                required property var modelData
                width: 126
                height: 142
                padding: 8
                Accessible.name: qsTr("%1 kapağını seç").arg(modelData)
                onClicked: {
                    root.selectedKey = modelData
                    root.coverSelected(root.playlistId, modelData)
                    root.close()
                }
                background: Rectangle {
                    radius: Theme.radiusLarge
                    color: coverButton.hovered ? Qt.rgba(1, 1, 1, 0.10) : Qt.rgba(1, 1, 1, 0.045)
                    border.width: root.selectedKey === coverButton.modelData || coverButton.activeFocus ? 2 : 1
                    border.color: root.selectedKey === coverButton.modelData ? root.accentColor : Theme.divider
                }
                contentItem: ColumnLayout {
                    PlaylistCover {
                        Layout.preferredWidth: 108
                        Layout.preferredHeight: 108
                        coverKey: coverButton.modelData
                        cornerRadius: Theme.radiusMedium
                    }
                    Text {
                        Layout.fillWidth: true
                        text: coverButton.modelData.replace("-", " ")
                        color: root.foregroundColor
                        font.pixelSize: Theme.typeCaption
                        horizontalAlignment: Text.AlignHCenter
                        elide: Text.ElideRight
                    }
                }
            }
        }
    }
    background: Rectangle {
        radius: Theme.radiusHero
        color: Theme.panelRaised
        border.width: 1
        border.color: Theme.outlineStrong
    }
}
