// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick

Item {
    id: root
    objectName: "waveSeek"

    required property real progress
    required property real amplitude
    required property bool playing
    required property color activeColor
    required property color inactiveColor
    required property int animationMode
    property real phase: 0
    property bool previewing: false
    property real previewProgress: progress
    readonly property real displayProgress: previewing ? previewProgress : progress
    readonly property bool continuousMotionEnabled: animationMode === 0
    readonly property bool shaderVisible: animationMode !== 2
    readonly property string animationSemantic: animationMode === 0 ? "full" : (animationMode === 1 ? "reduced" : "off")
    property real hoverAmount: pointerArea.containsMouse || previewing ? 1 : 0
    signal seekRequested(real fraction)

    implicitHeight: 76
    activeFocusOnTab: true
    Accessible.role: Accessible.Slider
    Accessible.name: qsTr("Parça konumu")
    Accessible.description: qsTr("Yüzde %1").arg(Math.round(displayProgress * 100))

    function boundedFraction(xPosition) {
        return Math.max(0, Math.min(1, xPosition / Math.max(1, width)))
    }

    Rectangle {
        objectName: "simpleSeekBar"
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        height: 3
        radius: 1.5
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
        property color activeColor: root.activeColor
        property color inactiveColor: root.inactiveColor
        vertexShader: "qrc:/org/roasd/RoMusic/shaders/wave.vert.qsb"
        fragmentShader: "qrc:/org/roasd/RoMusic/shaders/wave.frag.qsb"
    }

    Rectangle {
        width: 16
        height: 16
        radius: 8
        x: Math.max(0, Math.min(parent.width - width, root.displayProgress * parent.width - width / 2))
        anchors.verticalCenter: parent.verticalCenter
        color: root.activeColor
        border.width: 3
        border.color: "white"
        scale: 1 + root.hoverAmount * 0.18
        Behavior on x { NumberAnimation { duration: root.animationMode === 2 ? 0 : (root.animationMode === 1 ? 50 : 80) } }
        Behavior on scale { NumberAnimation { duration: root.animationMode === 2 ? 0 : (root.animationMode === 1 ? 60 : 120) } }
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

    Timer {
        objectName: "waveAnimationTimer"
        interval: 16
        repeat: true
        running: root.continuousMotionEnabled && root.playing && root.visible
        onTriggered: root.phase = (root.phase + 0.055 + root.amplitude * 0.11) % 1000
    }
}
