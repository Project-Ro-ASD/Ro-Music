// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Basic as Controls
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
    color: Qt.rgba(0.035, 0.038, 0.052, 0.96)
    border.width: 1
    border.color: Theme.divider

    component NavButton: Controls.Button {
        id: navControl
        required property string iconName
        property bool selected: false
        property string badgeText
        Layout.fillWidth: true
        implicitHeight: 48
        leftPadding: root.compact ? 12 : 14
        rightPadding: 12

        background: Rectangle {
            radius: Theme.radiusMedium
            color: navControl.selected
                   ? Qt.rgba(root.accentColor.r, root.accentColor.g, root.accentColor.b, 0.16)
                   : (navControl.hovered ? Qt.rgba(1, 1, 1, 0.08) : "transparent")
            border.width: navControl.activeFocus ? 2 : 0
            border.color: root.accentColor
        }
        contentItem: RowLayout {
            spacing: Theme.space3
            Kirigami.Icon {
                source: navControl.iconName
                color: navControl.selected ? root.accentColor : root.mutedColor
                Layout.preferredWidth: 21
                Layout.preferredHeight: 21
            }
            Text {
                visible: !root.compact
                Layout.fillWidth: true
                text: navControl.text
                color: navControl.selected ? root.foregroundColor : root.mutedColor
                font.pixelSize: Theme.typeBody
                font.weight: navControl.selected ? Font.DemiBold : Font.Normal
                elide: Text.ElideRight
            }
            Rectangle {
                visible: !root.compact && navControl.badgeText.length > 0
                implicitWidth: badgeLabel.implicitWidth + 12
                implicitHeight: 22
                radius: 11
                color: Qt.rgba(1, 1, 1, 0.075)
                Text {
                    id: badgeLabel
                    anchors.centerIn: parent
                    text: navControl.badgeText
                    color: root.mutedColor
                    font.pixelSize: Theme.typeCaption
                }
            }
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
            Rectangle {
                Layout.preferredWidth: 42
                Layout.preferredHeight: 42
                radius: 14
                color: root.accentColor
                Kirigami.Icon {
                    anchors.centerIn: parent
                    width: 23
                    height: 23
                    source: "media-optical-audio"
                    color: "#101117"
                }
            }
            Text {
                visible: !root.compact
                text: "Ro Music"
                color: root.foregroundColor
                font.pixelSize: Theme.typeTitle
                font.weight: Font.Bold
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
            iconName: "settings-configure"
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
        color: resizeDrag.active ? Qt.rgba(root.accentColor.r, root.accentColor.g, root.accentColor.b, 0.25) : "transparent"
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
