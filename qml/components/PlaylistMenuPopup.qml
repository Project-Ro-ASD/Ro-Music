// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as Controls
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

        Kirigami.Heading {
            width: parent.width
            leftPadding: Theme.space2
            text: qsTr("Çalma listesine ekle")
            level: 5
            color: Theme.textMuted
        }

        ListView {
            width: parent.width
            height: Math.min(contentHeight, 238)
            model: root.playlists
            clip: true
            reuseItems: true
            Controls.ScrollBar.vertical: Controls.ScrollBar { }
            // Platform list items: Ro-Style draws hover, press and focus.
            delegate: Controls.ItemDelegate {
                id: playlistOption
                required property var modelData
                width: ListView.view.width
                text: modelData.name
                icon.name: "view-media-playlist"
                onClicked: {
                    root.playlistSelected(modelData.id, modelData.name)
                    root.close()
                }
            }
        }

        Kirigami.Separator { width: parent.width }

        Controls.ItemDelegate {
            width: parent.width
            text: qsTr("Yeni liste oluştur…")
            icon.name: "list-add"
            onClicked: {
                root.createRequested()
                root.close()
            }
        }
    }
}
