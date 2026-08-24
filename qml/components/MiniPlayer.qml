// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Basic as Controls
import QtQuick.Layouts
import org.roasd.RoMusic

Rectangle {
    id: root
    required property var player
    required property var queueModel
    required property color foregroundColor
    required property color mutedColor
    required property color accentColor
    required property color secondaryAccentColor
    required property color surfaceColor
    required property int motionDuration
    required property int animationMode

    signal expandRequested()
    signal queueRequested()

    implicitHeight: 96
    radius: Theme.radiusLarge
    color: Qt.rgba(surfaceColor.r, surfaceColor.g, surfaceColor.b, 0.94)
    border.width: 1
    border.color: Qt.rgba(1, 1, 1, 0.12)

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: Theme.space3
        anchors.rightMargin: Theme.space3
        anchors.topMargin: Theme.space2
        anchors.bottomMargin: Theme.space2
        spacing: Theme.space3

        RoIconButton {
            iconName: "go-up"
            diameter: 38
            foregroundColor: root.foregroundColor
            accentColor: root.accentColor
            Accessible.name: qsTr("Şimdi Çalıyor ekranını aç")
            Controls.ToolTip.visible: hovered
            Controls.ToolTip.text: Accessible.name
            onClicked: root.expandRequested()
        }
        CoverArt {
            Layout.preferredWidth: 64
            Layout.preferredHeight: 64
            source: root.player.coverUrl
            accentColor: root.accentColor
            imageBudget: 192
            radius: Theme.radiusMedium
        }
        ColumnLayout {
            Layout.preferredWidth: 220
            Layout.maximumWidth: 320
            spacing: 2
            Text {
                Layout.fillWidth: true
                text: root.player.title || qsTr("Henüz parça seçilmedi")
                color: root.foregroundColor
                font.pixelSize: Theme.typeBody
                font.weight: Font.DemiBold
                elide: Text.ElideRight
            }
            Text {
                Layout.fillWidth: true
                text: root.player.artist
                color: root.mutedColor
                font.pixelSize: Theme.typeCaption
                elide: Text.ElideRight
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            spacing: -2
            TransportControls {
                Layout.alignment: Qt.AlignHCenter
                player: root.player
                queueModel: root.queueModel
                foregroundColor: root.foregroundColor
                accentColor: root.accentColor
                mainButtonSize: 48
                sideButtonSize: 36
            }
            WaveSeek {
                id: progressSlider
                Layout.fillWidth: true
                Layout.preferredHeight: 34
                compact: true
                progress: root.player.progress
                amplitude: root.player.amplitude
                playing: root.player.playbackStatus === "Playing"
                activeColor: root.accentColor
                secondaryColor: root.secondaryAccentColor
                inactiveColor: Qt.rgba(1, 1, 1, 0.16)
                animationMode: root.animationMode
                durationMs: root.player.durationMs
                onSeekRequested: fraction => root.player.seekFraction(fraction)
            }
        }

        RoIconButton {
            iconName: "view-list-details"
            diameter: 38
            foregroundColor: root.foregroundColor
            accentColor: root.accentColor
            Accessible.name: qsTr("Kuyruğu aç")
            Controls.ToolTip.visible: hovered
            Controls.ToolTip.text: Accessible.name
            onClicked: root.queueRequested()
        }
        AnimatedVolumeSlider {
            id: volumeSlider
            objectName: "volumeSlider"
            Layout.preferredWidth: 106
            visible: root.width > 760
            from: 0
            to: 1
            value: root.player.volume
            accentColor: root.accentColor
            animationMode: root.animationMode
            Accessible.name: qsTr("Ses düzeyi")
            onMoved: root.player.volume = value
        }
    }

    transform: Translate {
        y: root.enabled ? 0 : 18
        Behavior on y {
            NumberAnimation { duration: root.motionDuration; easing.type: Easing.OutCubic }
        }
    }
    Behavior on opacity {
        NumberAnimation { duration: root.motionDuration }
    }
}
