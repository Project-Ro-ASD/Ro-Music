// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import org.roasd.RoMusic as RoMusic

Item {
    id: root
    objectName: "waveSeek"

    required property real progress
    required property real amplitude
    required property bool playing
    required property color activeColor
    required property color inactiveColor
    required property int animationMode
    property real durationMs: 0
    property color secondaryColor: Qt.lighter(activeColor, 1.35)
    property bool compact: false
    property real phase: 0
    property bool previewing: false
    property real previewProgress: progress
    readonly property real displayProgress: previewing ? previewProgress : progress
    readonly property bool continuousMotionEnabled: animationMode === 0
    readonly property bool shaderVisible: animationMode !== 2
    readonly property string animationSemantic: animationMode === 0 ? "full" : (animationMode === 1 ? "reduced" : "off")
    property real hoverAmount: pointerArea.containsMouse || previewing ? 1 : 0
    signal seekRequested(real fraction)

    implicitHeight: compact ? 38 : 76
    activeFocusOnTab: true
    Accessible.role: Accessible.Slider
    Accessible.name: qsTr("Parça konumu")
    Accessible.description: qsTr("Yüzde %1").arg(Math.round(displayProgress * 100))

    function boundedFraction(xPosition) {
        return Math.max(0, Math.min(1, xPosition / Math.max(1, width)))
    }

    function formattedTime(milliseconds) {
        const seconds = Math.max(0, Math.floor(milliseconds / 1000))
        return Math.floor(seconds / 60) + ":" + String(seconds % 60).padStart(2, "0")
    }

    Rectangle {
        objectName: "simpleSeekBar"
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        height: 3
        radius: height / 2
        color: root.inactiveColor
        Rectangle {
            width: root.displayProgress * parent.width
            height: parent.height
            radius: parent.radius
            color: root.activeColor
        }
    }

    ShaderEffect {
        objectName: "waveShaderEffect"
        anchors.fill: parent
        visible: root.shaderVisible
        property real progress: root.displayProgress
        property real amplitude: root.animationMode === 0 ? root.amplitude : 0.16
        property real phase: root.animationMode === 0 ? root.phase : 0.0
        property real hoverAmount: root.hoverAmount
        property real compactness: root.compact ? 1.0 : 0.0
        property color activeColor: root.activeColor
        property color secondaryColor: root.secondaryColor
        property color inactiveColor: root.inactiveColor
        vertexShader: "qrc:/org/roasd/RoMusic/shaders/wave.vert.qsb"
        fragmentShader: "qrc:/org/roasd/RoMusic/shaders/wave.frag.qsb"
    }

    Item {
        id: thumb
        width: root.compact ? 18 : 24
        height: width
        x: Math.max(0, Math.min(parent.width - width, root.displayProgress * parent.width - width / 2))
        anchors.verticalCenter: parent.verticalCenter
        scale: 1 + root.hoverAmount * 0.18
        Behavior on x { NumberAnimation { duration: root.animationMode === 2 ? 0 : (root.animationMode === 1 ? 50 : 80) } }
        Behavior on scale { NumberAnimation { duration: root.animationMode === 2 ? 0 : (root.animationMode === 1 ? 60 : 120) } }

        Rectangle {
            id: pulseHalo
            anchors.centerIn: parent
            width: parent.width
            height: parent.height
            radius: width / 2
            color: root.activeColor
            opacity: root.animationMode === 2 ? 0.12 : 0.25
            SequentialAnimation on scale {
                running: root.animationMode === 0 && root.playing && root.visible && !root.previewing
                loops: Animation.Infinite
                onStopped: pulseHalo.scale = 1
                NumberAnimation { to: 1.45; duration: 760; easing.type: Easing.InOutSine }
                NumberAnimation { to: 1.0; duration: 760; easing.type: Easing.InOutSine }
            }
        }
        Rectangle {
            anchors.centerIn: parent
            width: root.compact ? 11 : 15
            height: width
            radius: width / 2
            color: root.activeColor
            border.width: 2
            border.color: RoMusic.Theme.appBackground
        }
        Rectangle {
            visible: !root.compact && root.hoverAmount > 0
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.bottom: parent.top
            anchors.bottomMargin: 7
            implicitWidth: timeLabel.implicitWidth + 16
            implicitHeight: 28
            radius: height / 2
            color: RoMusic.Theme.panelRaised
            border.width: 1
            border.color: root.activeColor
            opacity: root.hoverAmount
            scale: 0.88 + root.hoverAmount * 0.12
            Text {
                id: timeLabel
                anchors.centerIn: parent
                text: root.formattedTime(root.displayProgress * root.durationMs)
                color: RoMusic.Theme.text
                font.pointSize: RoMusic.Theme.typeCaption
                font.bold: true
            }
        }
    }

    MouseArea {
        id: pointerArea
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onPressed: mouse => {
            root.previewing = true
            root.previewProgress = root.boundedFraction(mouse.x)
        }
        onPositionChanged: mouse => {
            if (pressed)
                root.previewProgress = root.boundedFraction(mouse.x)
        }
        onReleased: mouse => {
            root.previewProgress = root.boundedFraction(mouse.x)
            root.seekRequested(root.previewProgress)
            root.previewing = false
        }
        onCanceled: root.previewing = false
    }

    Keys.onLeftPressed: root.seekRequested(Math.max(0, root.displayProgress - 0.01))
    Keys.onRightPressed: root.seekRequested(Math.min(1, root.displayProgress + 0.01))

    FrameAnimation {
        objectName: "waveAnimationTimer"
        running: root.continuousMotionEnabled && root.playing && root.visible
        onTriggered: root.phase = (root.phase + frameTime * (0.72 + root.amplitude * 1.35)) % 1000
    }
}
