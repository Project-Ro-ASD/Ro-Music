// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Basic as Controls
import org.kde.kirigami as Kirigami
import org.roasd.RoMusic

Controls.Popup {
    id: root
    required property var playlists
    required property color foregroundColor
    required property color mutedColor
    required property color accentColor

    signal playlistSelected(real playlistId, string playlistName)
    signal createRequested()

    width: 248
    height: implicitHeight
    implicitHeight: contentItem.implicitHeight + topPadding + bottomPadding
    padding: Theme.space2
    focus: true
    closePolicy: Controls.Popup.CloseOnEscape | Controls.Popup.CloseOnPressOutside

    contentItem: Column {
        spacing: Theme.space1

        Text {
            width: parent.width
            height: 32
            leftPadding: Theme.space2
            text: qsTr("Çalma listesine ekle")
            color: root.mutedColor
            font.pixelSize: Theme.typeCaption
            font.bold: true
            verticalAlignment: Text.AlignVCenter
        }

        ListView {
            width: parent.width
            height: Math.min(contentHeight, 238)
            model: root.playlists
            spacing: 2
            clip: true
            reuseItems: true
            Controls.ScrollBar.vertical: Controls.ScrollBar { }
            delegate: Controls.ItemDelegate {
                id: playlistOption
                required property var modelData
                width: ListView.view.width
                height: 42
                leftPadding: Theme.space2
                rightPadding: Theme.space2
                onClicked: {
                    root.playlistSelected(modelData.id, modelData.name)
                    root.close()
                }
                contentItem: Row {
                    spacing: Theme.space2
                    Kirigami.Icon {
                        width: 18
                        height: 18
                        anchors.verticalCenter: parent.verticalCenter
                        source: "view-media-playlist"
                        color: root.accentColor
                    }
                    Text {
                        width: parent.width - 26
                        anchors.verticalCenter: parent.verticalCenter
                        text: playlistOption.modelData.name
                        color: root.foregroundColor
                        font.pixelSize: Theme.typeBody
                        elide: Text.ElideRight
                    }
                }
                background: Rectangle {
                    radius: Theme.radiusSmall
                    color: playlistOption.down
                           ? Qt.rgba(root.accentColor.r, root.accentColor.g, root.accentColor.b, 0.23)
                           : (playlistOption.hovered ? Theme.surfaceHover : "transparent")
                    border.width: playlistOption.activeFocus ? 1 : 0
                    border.color: root.accentColor
                }
            }
        }

        Rectangle {
            width: parent.width
            height: 1
            color: Theme.divider
        }

        Controls.ItemDelegate {
            id: createOption
            width: parent.width
            height: 42
            onClicked: {
                root.createRequested()
                root.close()
            }
            contentItem: Row {
                spacing: Theme.space2
                Kirigami.Icon {
                    width: 18
                    height: 18
                    anchors.verticalCenter: parent.verticalCenter
                    source: "list-add"
                    color: root.accentColor
                }
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    text: qsTr("Yeni liste oluştur…")
                    color: root.foregroundColor
                    font.pixelSize: Theme.typeBody
                }
            }
            background: Rectangle {
                radius: Theme.radiusSmall
                color: createOption.hovered ? Theme.surfaceHover : "transparent"
                border.width: createOption.activeFocus ? 1 : 0
                border.color: root.accentColor
            }
        }
    }

    background: Rectangle {
        radius: Theme.radiusLarge
        color: Theme.panelRaised
        border.width: 1
        border.color: Theme.outlineStrong
    }
}
