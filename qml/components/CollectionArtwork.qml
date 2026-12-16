// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound

import QtQuick
import org.roasd.RoMusic

Item {
    id: root
    required property string kind
    required property string name
    required property color accentColor
    property real cornerRadius: Theme.radiusMedium

    // Kapağı olmayan koleksiyonlar için üretilen süs kapak görselinin içerik renkleri:
    // arayüz rengi değil, görselin kendisi (Ro-Theme rehber 01, "gerçek renk" istisnası).
    readonly property var palettes: [
        ["#24183f", "#bd85ff", "#70d9ff"], // ro-tema: izin süs kapak görselinin içerik rengi
        ["#3c182d", "#ff7898", "#ffc26b"], // ro-tema: izin süs kapak görselinin içerik rengi
        ["#132f3d", "#62ddff", "#70f0c1"], // ro-tema: izin süs kapak görselinin içerik rengi
        ["#352117", "#ffb45f", "#ff718f"], // ro-tema: izin süs kapak görselinin içerik rengi
        ["#202a4a", "#83a7ff", "#d48cff"], // ro-tema: izin süs kapak görselinin içerik rengi
        ["#15372f", "#72efbd", "#d5ef72"], // ro-tema: izin süs kapak görselinin içerik rengi
        ["#411c3f", "#fa79d3", "#9d87ff"], // ro-tema: izin süs kapak görselinin içerik rengi
        ["#30233d", "#c89cff", "#ff91a8"] // ro-tema: izin süs kapak görselinin içerik rengi
    ]
    readonly property int variant: stableVariant(name)
    readonly property var selectedPalette: palettes[variant]
    readonly property color backgroundColor: selectedPalette[0]
    readonly property color primaryColor: selectedPalette[1]
    readonly property color secondaryColor: selectedPalette[2]

    function stableVariant(value) {
        let hash = 17
        for (let index = 0; index < value.length; ++index)
            hash = (hash * 31 + value.charCodeAt(index)) & 0x7fffffff
        return hash % palettes.length
    }

    Rectangle {
        anchors.fill: parent
        radius: root.cornerRadius
        color: root.backgroundColor
        clip: true

        Rectangle {
            width: parent.width * 0.78
            height: width
            radius: width / 2
            x: -width * 0.36
            y: -height * 0.42
            color: Qt.alpha(root.primaryColor, 0.17)
        }
        Rectangle {
            width: parent.width * 0.66
            height: width
            radius: width / 2
            anchors.right: parent.right
            anchors.rightMargin: -width * 0.31
            anchors.bottom: parent.bottom
            anchors.bottomMargin: -height * 0.32
            color: Qt.alpha(root.secondaryColor, 0.14)
        }

        Loader {
            anchors.fill: parent
            sourceComponent: root.kind === "artist" ? artistArtwork
                             : (root.kind === "album" ? albumArtwork : genreArtwork)
        }
    }

    Component {
        id: artistArtwork
        Item {
            Rectangle {
                width: Math.min(parent.width, parent.height) * 0.58
                height: width
                radius: width / 2
                anchors.horizontalCenter: parent.horizontalCenter
                anchors.top: parent.top
                anchors.topMargin: parent.height * 0.12
                color: Qt.alpha(root.secondaryColor, 0.26)
            }
            Rectangle {
                width: parent.width * 0.50
                height: parent.height * 0.43
                radius: width / 2
                anchors.horizontalCenter: parent.horizontalCenter
                anchors.bottom: parent.bottom
                anchors.bottomMargin: -height * 0.16
                color: root.primaryColor
            }
            Rectangle {
                width: parent.width * 0.31
                height: width * 1.08
                radius: width / 2
                anchors.horizontalCenter: parent.horizontalCenter
                anchors.top: parent.top
                anchors.topMargin: parent.height * 0.24
                color: Qt.lighter(root.primaryColor, 1.36)
            }
            Rectangle {
                width: parent.width * (0.34 + (root.variant % 3) * 0.035)
                height: width * (0.56 + (root.variant % 2) * 0.10)
                radius: width / 2
                anchors.horizontalCenter: parent.horizontalCenter
                anchors.top: parent.top
                anchors.topMargin: parent.height * 0.18
                color: Qt.darker(root.backgroundColor, 1.35)
            }
            Rectangle {
                width: parent.width * 0.27
                height: width * 0.96
                radius: width / 2
                anchors.horizontalCenter: parent.horizontalCenter
                anchors.top: parent.top
                anchors.topMargin: parent.height * 0.27
                color: Qt.lighter(root.primaryColor, 1.36)
            }
            Rectangle {
                width: parent.width * 0.10
                height: 3
                radius: height / 2
                anchors.horizontalCenter: parent.horizontalCenter
                anchors.top: parent.top
                anchors.topMargin: parent.height * 0.45
                color: Qt.alpha(root.backgroundColor, 0.62)
            }
        }
    }

    Component {
        id: albumArtwork
        Item {
            Rectangle {
                width: Math.min(parent.width, parent.height) * 0.72
                height: width
                radius: width / 2
                anchors.centerIn: parent
                color: "#0b0c12" // ro-tema: izin plak görselinin siyah yüzeyi (içerik)
                border.width: 2
                border.color: Qt.alpha(root.secondaryColor, 0.58)

                Repeater {
                    model: 3
                    Rectangle {
                        required property int index
                        anchors.centerIn: parent
                        width: parent.width * (0.82 - index * 0.17)
                        height: width
                        radius: width / 2
                        color: "transparent"
                        // Vinyl grooves: part of the artwork, tinted by its palette.
                        border.width: 1
                        border.color: Qt.alpha(root.secondaryColor, 0.22)
                    }
                }
                Rectangle {
                    anchors.centerIn: parent
                    width: parent.width * 0.34
                    height: width
                    radius: width / 2
                    color: root.primaryColor
                    border.width: 5
                    border.color: root.secondaryColor
                }
                Rectangle {
                    anchors.centerIn: parent
                    width: 9
                    height: width
                    radius: width / 2
                    color: root.backgroundColor
                }
                Rectangle {
                    width: parent.width * 0.12
                    height: parent.height * 0.72
                    radius: width / 2
                    anchors.centerIn: parent
                    rotation: -42
                    color: Qt.alpha(Theme.text, 0.14)
                }
            }
        }
    }

    Component {
        id: genreArtwork
        Item {
            Rectangle {
                width: Math.min(parent.width, parent.height) * 0.66
                height: width
                radius: width / 2
                anchors.centerIn: parent
                color: Qt.alpha(root.primaryColor, 0.12)
                border.width: 2
                border.color: Qt.alpha(root.secondaryColor, 0.32)
            }
            Row {
                anchors.centerIn: parent
                spacing: Math.max(4, parent.width * 0.025)
                Repeater {
                    model: 7
                    Rectangle {
                        required property int index
                        width: Math.max(7, root.width * 0.055)
                        height: root.height * (0.20 + ((index * 5 + root.variant * 3) % 8) * 0.045)
                        radius: width / 2
                        anchors.verticalCenter: parent.verticalCenter
                        color: index % 2 === 0 ? root.primaryColor : root.secondaryColor
                    }
                }
            }
        }
    }
}
