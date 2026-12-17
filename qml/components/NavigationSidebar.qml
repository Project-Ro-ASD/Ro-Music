// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.roasd.RoMusic

Rectangle {
    id: root
    required property string currentPage
    required property int libraryCount
    required property color foregroundColor
    required property color mutedColor
    required property color accentColor
    property bool compact: false
    property real minimumResizeWidth: 82
    property real maximumResizeWidth: 420
    property real resizeStartWidth: width

    signal nowPlayingRequested()
    signal libraryRequested()
    signal playlistsRequested()
    signal settingsRequested()
    signal resizeRequested(real width)
    signal resizeFinished()
    signal collapseRequested()

    implicitWidth: compact ? 82 : 218
    Kirigami.Theme.colorSet: Kirigami.Theme.Window
    Kirigami.Theme.inherit: false
    color: Kirigami.Theme.backgroundColor

    Kirigami.Separator {
        anchors.top: parent.top
        anchors.right: parent.right
        anchors.bottom: parent.bottom
    }

    // Platform list item: Ro-Style draws hover, selection and focus with the Ro scheme.
    component NavButton: Controls.ItemDelegate {
        id: navControl
        required property string iconName
        property bool selected: false
        property string badgeText
        Layout.fillWidth: true
        highlighted: selected
        icon.name: iconName
        display: root.compact ? Controls.AbstractButton.IconOnly : Controls.AbstractButton.TextBesideIcon
        font.weight: selected ? Font.DemiBold : Font.Normal

        Controls.Label {
            anchors.right: parent.right
            anchors.rightMargin: Theme.space3
            anchors.verticalCenter: parent.verticalCenter
            visible: !root.compact && navControl.badgeText.length > 0
            text: navControl.badgeText
            color: navControl.highlighted ? Theme.highlightedText : Theme.textMuted
            font.pointSize: Theme.typeCaption
        }
        Controls.ToolTip.visible: root.compact && hovered
        Controls.ToolTip.text: text
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: root.compact ? 14 : 18
        spacing: Theme.space2

        RowLayout {
            Layout.fillWidth: true
            Layout.bottomMargin: Theme.space5
            spacing: Theme.space3
            Kirigami.Icon {
                Layout.preferredWidth: Kirigami.Units.iconSizes.medium
                Layout.preferredHeight: Kirigami.Units.iconSizes.medium
                source: "org.roasd.RoMusic"
                fallback: "media-optical-audio"
            }
            Kirigami.Heading {
                visible: !root.compact
                Layout.fillWidth: true
                text: Application.displayName
                level: 2
                elide: Text.ElideRight
            }
        }

        NavButton {
            text: qsTr("Şimdi Çalıyor")
            iconName: "media-playback-start"
            selected: root.currentPage === "nowPlaying"
            onClicked: root.nowPlayingRequested()
        }
        NavButton {
            text: qsTr("Kütüphane")
            iconName: "folder-music-symbolic"
            badgeText: String(root.libraryCount)
            selected: root.currentPage === "library"
            onClicked: root.libraryRequested()
        }
        NavButton {
            text: qsTr("Çalma Listeleri")
            iconName: "view-media-playlist"
            selected: root.currentPage === "playlists"
            onClicked: root.playlistsRequested()
        }
        NavButton {
            text: qsTr("Ayarlar")
            iconName: "configure"
            selected: root.currentPage === "settings"
            onClicked: root.settingsRequested()
        }

        Item { Layout.fillHeight: true }
    }

    Rectangle {
        id: resizeHandle
        anchors.top: parent.top
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        width: 10
        color: resizeDrag.active ? Qt.alpha(Theme.highlight, 0.25) : "transparent"
        HoverHandler { cursorShape: Qt.SizeHorCursor }
        DragHandler {
            id: resizeDrag
            target: null
            xAxis.enabled: true
            yAxis.enabled: false
            onActiveChanged: {
                if (active) {
                    root.resizeStartWidth = root.width
                } else if (root.resizeStartWidth + activeTranslation.x < 118) {
                    root.collapseRequested()
                } else {
                    root.resizeFinished()
                }
            }
            onActiveTranslationChanged: root.resizeRequested(
                Math.max(root.minimumResizeWidth,
                         Math.min(root.maximumResizeWidth, root.resizeStartWidth + activeTranslation.x)))
        }
    }
}
