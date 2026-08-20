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
    property bool reducedMotion: false
    property real phase: 0
    property real hoverAmount: hoverHandler.hovered || dragHandler.active ? 1 : 0
    signal seekRequested(real fraction)

    implicitHeight: 76
    activeFocusOnTab: true
    Accessible.role: Accessible.Slider
    Accessible.name: qsTr("Parça konumu")
    Accessible.description: qsTr("Yüzde %1").arg(Math.round(progress * 100))

    Rectangle {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        height: 3
        radius: 1.5
        color: root.inactiveColor
        Rectangle {
            width: root.progress * parent.width
            height: parent.height
            radius: parent.radius
            color: root.activeColor
        }
    }

    ShaderEffect {
        objectName: "waveShaderEffect"
        anchors.fill: parent
        visible: !root.reducedMotion
        property real progress: root.progress
        property real amplitude: root.reducedMotion ? 0 : root.amplitude
        property real phase: root.phase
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
        x: Math.max(0, Math.min(parent.width - width, root.progress * parent.width - width / 2))
        anchors.verticalCenter: parent.verticalCenter
        color: root.activeColor
        border.width: 3
        border.color: "white"
        scale: 1 + root.hoverAmount * 0.18
        Behavior on x { NumberAnimation { duration: 80 } }
        Behavior on scale { NumberAnimation { duration: 120 } }
    }

    HoverHandler { id: hoverHandler }
    DragHandler {
        id: dragHandler
        target: null
        xAxis.enabled: true
        yAxis.enabled: false
        onCentroidChanged: root.seekRequested(Math.max(0, Math.min(1, centroid.position.x / root.width)))
    }
    TapHandler {
        onTapped: eventPoint => root.seekRequested(Math.max(0, Math.min(1, eventPoint.position.x / root.width)))
    }

    Keys.onLeftPressed: root.seekRequested(Math.max(0, root.progress - 0.01))
    Keys.onRightPressed: root.seekRequested(Math.min(1, root.progress + 0.01))

    Timer {
        interval: 16
        repeat: true
        running: !root.reducedMotion && root.playing && root.visible
        onTriggered: root.phase = (root.phase + 0.055 + root.amplitude * 0.11) % 1000
    }
}
