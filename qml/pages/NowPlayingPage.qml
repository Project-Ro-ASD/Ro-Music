// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Basic as Controls
import QtQuick.Layouts
import org.roasd.RoMusic
import "../components"

Item {
    id: root
    required property var player
    required property var queueModel
    required property color foregroundColor
    required property color mutedColor
    required property color accentColor
    required property color secondaryAccentColor
    required property int animationMode
    property int visualQuality: 1
    property bool collapseVisible: false

    signal queueRequested()
    signal fullScreenRequested()
    signal collapseRequested()

    function formatTime(milliseconds) {
        if (!isFinite(milliseconds) || milliseconds < 0)
            return "0:00"
        const seconds = Math.floor(milliseconds / 1000)
        return Math.floor(seconds / 60) + ":" + String(seconds % 60).padStart(2, "0")
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.leftMargin: Math.max(28, root.width * 0.055)
        anchors.rightMargin: Math.max(28, root.width * 0.055)
        anchors.topMargin: Theme.space5
        anchors.bottomMargin: Theme.space5
        spacing: Theme.space3

        RowLayout {
            Layout.fillWidth: true
            Text {
                text: qsTr("ŞİMDİ ÇALIYOR")
                color: root.mutedColor
                font.pixelSize: Theme.typeCaption
                font.letterSpacing: 2
                font.bold: true
            }
            Item { Layout.fillWidth: true }
            RoIconButton {
                visible: root.collapseVisible
                iconName: "go-down"
                foregroundColor: root.foregroundColor
                accentColor: root.accentColor
                Accessible.name: qsTr("Önceki ekrana dön ve mini oynatıcıya küçült")
                Controls.ToolTip.visible: hovered
                Controls.ToolTip.text: Accessible.name
                onClicked: root.collapseRequested()
            }
            Controls.BusyIndicator {
                running: root.player.loadingFiles
                visible: running
                Layout.preferredWidth: 30
                Layout.preferredHeight: 30
            }
            RoIconButton {
                iconName: "view-fullscreen"
                foregroundColor: root.foregroundColor
                accentColor: root.accentColor
                Accessible.name: qsTr("Tam ekran")
                onClicked: root.fullScreenRequested()
            }
            RoIconButton {
                iconName: "view-list-details"
                foregroundColor: root.foregroundColor
                accentColor: root.accentColor
                Accessible.name: qsTr("Kuyruğu aç")
                onClicked: root.queueRequested()
            }
        }

        Item { Layout.fillHeight: true }

        GridLayout {
            id: theatreLayout
            Layout.fillWidth: true
            columns: root.width >= 900 ? 2 : 1
            columnSpacing: Math.max(34, root.width * 0.055)
            rowSpacing: Theme.space5

            Item {
                Layout.fillWidth: true
                Layout.preferredWidth: theatreLayout.columns === 2 ? theatreLayout.width * 0.45 : theatreLayout.width
                Layout.preferredHeight: Math.min(390, Math.max(250, root.height * 0.47))
                CoverArt {
                    id: heroCover
                    anchors.centerIn: parent
                    width: Math.min(parent.width, parent.height)
                    height: width
                    source: root.player.coverUrl
                    accentColor: root.accentColor
                    imageBudget: root.visualQuality === 2 ? 384 : 768
                    radius: Theme.radiusHero
                    scale: root.player.playbackStatus === "Playing" && root.animationMode === 0 ? 1.0 : 0.985
                    Behavior on scale {
                        NumberAnimation { duration: root.animationMode === 0 ? 320 : 0; easing.type: Easing.OutCubic }
                    }
                }
            }

            ColumnLayout {
                Layout.fillWidth: true
                Layout.preferredWidth: theatreLayout.columns === 2 ? theatreLayout.width * 0.48 : theatreLayout.width
                Layout.alignment: Qt.AlignVCenter
                spacing: Theme.space3

                Text {
                    Layout.fillWidth: true
                    text: root.player.title || qsTr("Bir parça seç")
                    color: root.foregroundColor
                    font.pixelSize: root.width >= 900 ? Theme.typeHero : Theme.typeTitle
                    font.weight: Font.Bold
                    wrapMode: Text.Wrap
                    maximumLineCount: 2
                    elide: Text.ElideRight
                    horizontalAlignment: root.width >= 900 ? Text.AlignLeft : Text.AlignHCenter
                }
                Text {
                    Layout.fillWidth: true
                    text: [root.player.artist, root.player.album].filter(value => value && value.length > 0).join("  ·  ")
                    color: root.mutedColor
                    font.pixelSize: Theme.typeSubtitle
                    elide: Text.ElideRight
                    horizontalAlignment: root.width >= 900 ? Text.AlignLeft : Text.AlignHCenter
                }

                Item { Layout.preferredHeight: Theme.space2 }

                WaveSeek {
                    id: seekBar
                    Layout.fillWidth: true
                    Layout.preferredHeight: 58
                    progress: root.player.progress
                    amplitude: root.player.amplitude
                    playing: root.player.playbackStatus === "Playing"
                    activeColor: root.accentColor
                    secondaryColor: root.secondaryAccentColor
                    inactiveColor: Qt.rgba(1, 1, 1, 0.18)
                    animationMode: root.animationMode
                    durationMs: root.player.durationMs
                    onSeekRequested: fraction => root.player.seekFraction(fraction)
                }
                RowLayout {
                    Layout.fillWidth: true
                    Text { text: root.formatTime(seekBar.displayProgress * root.player.durationMs); color: root.mutedColor; font.pixelSize: Theme.typeCaption }
                    Item { Layout.fillWidth: true }
                    Text { text: root.formatTime(root.player.durationMs); color: root.mutedColor; font.pixelSize: Theme.typeCaption }
                }

                Item {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 68
                    TransportControls {
                        anchors.centerIn: parent
                        player: root.player
                        queueModel: root.queueModel
                        foregroundColor: root.foregroundColor
                        accentColor: root.accentColor
                    }
                    AnimatedVolumeSlider {
                        id: volumeSlider
                        objectName: "volumeSlider"
                        anchors.right: parent.right
                        anchors.verticalCenter: parent.verticalCenter
                        width: 112
                        visible: parent.width > 520
                        from: 0
                        to: 1
                        value: root.player.volume
                        accentColor: root.accentColor
                        animationMode: root.animationMode
                        Accessible.name: qsTr("Ses düzeyi")
                        onMoved: root.player.volume = value
                    }
                }
            }
        }

        Controls.Label {
            Layout.fillWidth: true
            visible: root.player.errorMessage.length > 0 || root.player.seekErrorMessage.length > 0
            text: root.player.errorMessage.length > 0 ? root.player.errorMessage : root.player.seekErrorMessage
            color: Theme.danger
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.Wrap
        }

        Item { Layout.fillHeight: true }
    }
}
