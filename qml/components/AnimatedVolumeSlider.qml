// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Basic as Controls

Controls.Slider {
    id: control
    property color accentColor: "#ff748f"
    property color secondaryColor: Qt.lighter(accentColor, 1.35)
    property color inactiveColor: Qt.rgba(1, 1, 1, 0.16)
    property int animationMode: 0
    property bool keyboardAdjusting: false
    readonly property bool lively: pressed || keyboardAdjusting

    implicitWidth: 118
    implicitHeight: 42
    hoverEnabled: true
    onValueChanged: {
        if (activeFocus && !pressed) {
            keyboardAdjusting = true
            keyboardSettle.restart()
        }
    }
    onActiveFocusChanged: {
        if (!activeFocus) {
            keyboardSettle.stop()
            keyboardAdjusting = false
        }
    }
    Timer {
        id: keyboardSettle
        interval: 150
        onTriggered: control.keyboardAdjusting = false
    }

    background: Item {
        x: control.leftPadding
        y: Math.round((control.height - height) / 2)
        width: control.availableWidth
        height: 22

        Rectangle {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            height: 4
            radius: 2
            color: control.inactiveColor
        }
        Rectangle {
            anchors.left: parent.left
            anchors.verticalCenter: parent.verticalCenter
            width: control.visualPosition * parent.width
            height: control.lively ? 7 : 4
            radius: height / 2
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0; color: control.secondaryColor }
                GradientStop { position: 1; color: control.accentColor }
            }
            Behavior on height {
                NumberAnimation { duration: control.animationMode === 2 ? 0 : 120 }
            }
        }
        Row {
            anchors.left: parent.left
            anchors.leftMargin: 6
            anchors.verticalCenter: parent.verticalCenter
            spacing: 3
            visible: control.lively && control.visualPosition > 0.16
            Repeater {
                model: 3
                Rectangle {
                    id: meterBar
                    required property int index
                    width: 2
                    height: 4 + index * 2
                    radius: 1
                    color: Qt.rgba(1, 1, 1, 0.82)
                    SequentialAnimation on scale {
                        running: control.animationMode === 0 && control.lively && control.visible
                        loops: Animation.Infinite
                        onStopped: meterBar.scale = 1
                        PauseAnimation { duration: meterBar.index * 75 }
                        NumberAnimation { to: 1.75; duration: 180; easing.type: Easing.OutCubic }
                        NumberAnimation { to: 0.75; duration: 220; easing.type: Easing.InOutSine }
                        NumberAnimation { to: 1; duration: 160; easing.type: Easing.OutCubic }
                    }
                }
            }
        }
    }

    handle: Item {
        x: control.leftPadding + control.visualPosition * (control.availableWidth - width)
        y: Math.round((control.height - height) / 2)
        width: 24
        height: 24

        Rectangle {
            id: handleHalo
            anchors.centerIn: parent
            width: 24
            height: 24
            radius: 12
            color: control.accentColor
            opacity: control.lively ? 0.26 : 0.10
            SequentialAnimation on scale {
                running: control.animationMode === 0 && control.lively && control.visible
                loops: Animation.Infinite
                onStopped: handleHalo.scale = 1
                NumberAnimation { to: 1.38; duration: 520; easing.type: Easing.InOutSine }
                NumberAnimation { to: 1.0; duration: 520; easing.type: Easing.InOutSine }
            }
        }
        Rectangle {
            anchors.centerIn: parent
            width: control.lively ? 15 : 13
            height: width
            radius: width / 2
            color: control.accentColor
            border.width: 2
            border.color: "white"
            Behavior on width { NumberAnimation { duration: control.animationMode === 2 ? 0 : 100 } }
        }
    }
}
