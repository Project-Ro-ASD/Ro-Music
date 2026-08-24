// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Basic as Controls
import QtQuick.Layouts
import org.roasd.RoMusic

RowLayout {
    id: root
    objectName: "transportGroup"
    required property var player
    required property var queueModel
    property color foregroundColor: Theme.text
    property color accentColor: "#78d7ff"
    property int mainButtonSize: 62
    property int sideButtonSize: 44

    spacing: Theme.space3

    RoIconButton {
        iconName: "media-playlist-shuffle"
        diameter: root.sideButtonSize
        foregroundColor: root.player.shuffleEnabled ? root.accentColor : root.foregroundColor
        accentColor: root.accentColor
        enabled: root.queueModel.count > 1
        Accessible.name: root.player.shuffleEnabled ? qsTr("Karıştırmayı kapat") : qsTr("Karıştırmayı aç")
        Controls.ToolTip.visible: hovered
        Controls.ToolTip.text: Accessible.name
        onClicked: root.player.shuffleEnabled = !root.player.shuffleEnabled
    }
    RoIconButton {
        iconName: "media-skip-backward"
        diameter: root.sideButtonSize
        foregroundColor: root.foregroundColor
        accentColor: root.accentColor
        enabled: root.player.canGoPrevious
        Accessible.name: qsTr("Önceki parça")
        onClicked: root.player.previous()
    }
    RoIconButton {
        id: playPauseButton
        iconName: root.player.playbackStatus === "Playing" ? "media-playback-pause" : "media-playback-start"
        diameter: root.mainButtonSize
        foregroundColor: root.foregroundColor
        accentColor: root.accentColor
        prominent: true
        Accessible.name: root.player.playbackStatus === "Playing" ? qsTr("Duraklat") : qsTr("Oynat")
        onClicked: root.player.playPause()
        background.objectName: "playPauseBackground"
    }
    RoIconButton {
        iconName: "media-skip-forward"
        diameter: root.sideButtonSize
        foregroundColor: root.foregroundColor
        accentColor: root.accentColor
        enabled: root.player.canGoNext
        Accessible.name: qsTr("Sonraki parça")
        onClicked: root.player.next()
    }
    RoIconButton {
        iconName: root.player.repeatMode === 1 ? "media-playlist-repeat-song" : "media-playlist-repeat"
        diameter: root.sideButtonSize
        foregroundColor: root.player.repeatMode === 0 ? root.foregroundColor : root.accentColor
        accentColor: root.accentColor
        enabled: root.queueModel.count > 0
        Accessible.name: root.player.repeatMode === 0
                         ? qsTr("Tekrar kapalı; değiştirmek için bas")
                         : (root.player.repeatMode === 1
                            ? qsTr("Parçayı tekrarla; değiştirmek için bas")
                            : qsTr("Kuyruğu tekrarla; değiştirmek için bas"))
        Controls.ToolTip.visible: hovered
        Controls.ToolTip.text: Accessible.name
        onClicked: root.player.cycleRepeatMode()
    }
}
