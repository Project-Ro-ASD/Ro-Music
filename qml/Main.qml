// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Effects
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import "components"

Kirigami.ApplicationWindow {
    id: window
    required property var player
    required property var queueModel
    property int initialAnimationMode: 0
    width: 1180
    height: 760
    minimumWidth: 900
    minimumHeight: 620
    visible: true
    title: player.title + " — Ro-Music"
    color: "#101015"

    property color backgroundColor: player.palette["background"] || "#17131f"
    property color foregroundColor: player.palette["foreground"] || "#f8f8fb"
    property color mutedColor: player.palette["mutedForeground"] || "#b9bac5"
    property color accentColor: player.palette["accent"] || "#67d5ff"
    property bool reducedMotion: animationMode.currentIndex !== 0
    property int transitionDuration: animationMode.currentIndex === 0 ? 420 : (animationMode.currentIndex === 1 ? 120 : 0)
    property bool queueVisible: false

    function formatTime(milliseconds) {
        if (!isFinite(milliseconds) || milliseconds < 0)
            return "0:00"
        const seconds = Math.floor(milliseconds / 1000)
        return Math.floor(seconds / 60) + ":" + String(seconds % 60).padStart(2, "0")
    }

    function raiseAndActivate() {
        show()
        raise()
        requestActivate()
    }

    component SidebarButton: Button {
        id: sidebarControl
        Layout.fillWidth: true
        implicitHeight: 44
        leftPadding: 14
        rightPadding: 14
        background: Rectangle {
            radius: 13
            color: !sidebarControl.enabled ? Qt.rgba(1, 1, 1, 0.025)
                                           : (sidebarControl.down ? Qt.rgba(window.accentColor.r, window.accentColor.g, window.accentColor.b, 0.24)
                                                                  : (sidebarControl.hovered ? Qt.rgba(1, 1, 1, 0.10) : Qt.rgba(1, 1, 1, 0.055)))
            border.color: Qt.rgba(1, 1, 1, sidebarControl.activeFocus ? 0.34 : 0.08)
        }
        contentItem: Text {
            text: sidebarControl.text
            color: sidebarControl.enabled ? window.foregroundColor : Qt.rgba(1, 1, 1, 0.34)
            font: sidebarControl.font
            horizontalAlignment: Text.AlignLeft
            verticalAlignment: Text.AlignVCenter
            elide: Text.ElideRight
        }
    }

    component TransportButton: RoundButton {
        id: transportControl
        implicitWidth: 48
        implicitHeight: 48
        background: Rectangle {
            radius: width / 2
            color: transportControl.down ? Qt.rgba(1, 1, 1, 0.20)
                                         : (transportControl.hovered ? Qt.rgba(1, 1, 1, 0.13) : Qt.rgba(1, 1, 1, 0.075))
            border.color: Qt.rgba(1, 1, 1, transportControl.activeFocus ? 0.45 : 0.10)
        }
        contentItem: Text {
            text: transportControl.text
            color: transportControl.enabled ? window.foregroundColor : Qt.rgba(1, 1, 1, 0.28)
            font: transportControl.font
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
        }
    }

    Behavior on backgroundColor { ColorAnimation { duration: window.transitionDuration } }
    Behavior on accentColor { ColorAnimation { duration: window.transitionDuration } }

    FileDialog {
        id: fileDialog
        title: qsTr("Müzik dosyalarını aç")
        fileMode: FileDialog.OpenFiles
        nameFilters: [qsTr("Ses dosyaları (*.mp3 *.flac *.wav *.ogg *.opus *.m4a *.aac)"), qsTr("Tüm dosyalar (*)")]
        onAccepted: window.player.addFiles(selectedFiles, window.queueModel.count === 0)
    }

    Image {
        id: backgroundSource
        anchors.fill: parent
        source: window.player.coverUrl
        fillMode: Image.PreserveAspectCrop
        visible: false
        asynchronous: true
        cache: true
    }

    MultiEffect {
        anchors.fill: parent
        source: backgroundSource
        blurEnabled: true
        blur: 1.0
        blurMax: 64
        saturation: -0.25
        opacity: window.player.coverUrl.toString().length > 0 ? 0.40 : 0
    }

    Rectangle {
        anchors.fill: parent
        color: window.backgroundColor
        opacity: window.player.coverUrl.toString().length > 0 ? 0.70 : 1
    }

    Rectangle {
        anchors.fill: parent
        gradient: Gradient {
            GradientStop { position: 0.0; color: Qt.rgba(0, 0, 0, 0.05) }
            GradientStop { position: 0.7; color: Qt.rgba(0, 0, 0, 0.38) }
            GradientStop { position: 1.0; color: Qt.rgba(0, 0, 0, 0.72) }
        }
    }

    RowLayout {
        anchors.fill: parent
        spacing: 0

        Rectangle {
            Layout.fillHeight: true
            Layout.preferredWidth: 230
            color: Qt.rgba(0.035, 0.035, 0.055, 0.78)
            border.color: Qt.rgba(1, 1, 1, 0.07)

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 22
                spacing: 12

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 12
                    Rectangle {
                        Layout.preferredWidth: 38
                        Layout.preferredHeight: 38
                        radius: 13
                        color: window.accentColor
                        Text { anchors.centerIn: parent; text: "♫"; color: "#101015"; font.pixelSize: 21; font.bold: true }
                    }
                    Text {
                        text: "Ro-Music"
                        color: window.foregroundColor
                        font.pixelSize: 21
                        font.bold: true
                    }
                }

                Item { Layout.preferredHeight: 14 }

                SidebarButton {
                    text: qsTr("Şimdi Çalıyor")
                    icon.name: "media-playback-start"
                    enabled: false
                }
                SidebarButton {
                    text: qsTr("Dosya Aç")
                    icon.name: "document-open"
                    onClicked: fileDialog.open()
                }
                SidebarButton {
                    text: qsTr("Kuyruk  ·  %1").arg(window.queueModel.count)
                    icon.name: "view-list-details"
                    onClicked: window.queueVisible = !window.queueVisible
                }

                Item { Layout.fillHeight: true }

                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 70
                    radius: 18
                    color: Qt.rgba(1, 1, 1, 0.045)
                    border.color: Qt.rgba(1, 1, 1, 0.06)
                    Column {
                        anchors.centerIn: parent
                        spacing: 4
                        Text { text: qsTr("Streaming"); color: window.mutedColor; font.bold: true }
                        Text { text: qsTr("Coming Soon · tarih yok"); color: Qt.rgba(1, 1, 1, 0.34); font.pixelSize: 11 }
                    }
                }

                ComboBox {
                    id: animationMode
                    Layout.fillWidth: true
                    model: [qsTr("Tam animasyon"), qsTr("Azaltılmış"), qsTr("Kapalı")]
                    currentIndex: window.initialAnimationMode
                    Accessible.name: qsTr("Animasyon modu")
                    leftPadding: 12
                    rightPadding: 32
                    contentItem: Text {
                        text: animationMode.displayText
                        color: window.foregroundColor
                        verticalAlignment: Text.AlignVCenter
                        elide: Text.ElideRight
                    }
                    indicator: Text {
                        x: animationMode.width - width - 12
                        anchors.verticalCenter: parent.verticalCenter
                        text: "⌄"
                        color: window.mutedColor
                        font.pixelSize: 16
                    }
                    background: Rectangle {
                        radius: 12
                        color: Qt.rgba(1, 1, 1, 0.06)
                        border.color: Qt.rgba(1, 1, 1, animationMode.activeFocus ? 0.34 : 0.09)
                    }
                }
            }
        }

        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true

            ColumnLayout {
                anchors.fill: parent
                anchors.leftMargin: 54
                anchors.rightMargin: window.queueVisible ? 380 : 54
                anchors.topMargin: 22
                anchors.bottomMargin: 22
                spacing: 10

                RowLayout {
                    Layout.fillWidth: true
                    Label {
                        text: qsTr("NOW PLAYING")
                        color: window.mutedColor
                        font.pixelSize: 12
                        font.letterSpacing: 2.2
                        font.bold: true
                    }
                    Item { Layout.fillWidth: true }
                    BusyIndicator { running: window.player.loadingFiles; visible: running; implicitWidth: 30; implicitHeight: 30 }
                    ToolButton {
                        id: fullScreenButton
                        text: "⛶"
                        font.pixelSize: 20
                        Accessible.name: qsTr("Tam ekran")
                        onClicked: window.visibility === Window.FullScreen ? window.showNormal() : window.showFullScreen()
                        background: Rectangle { color: "transparent" }
                        contentItem: Text {
                            text: fullScreenButton.text
                            color: window.foregroundColor
                            font: fullScreenButton.font
                            horizontalAlignment: Text.AlignHCenter
                            verticalAlignment: Text.AlignVCenter
                        }
                    }
                }

                Item { Layout.fillHeight: true }

                Rectangle {
                    Layout.alignment: Qt.AlignHCenter
                    Layout.preferredWidth: Math.min(330, Math.max(220, window.height * 0.38))
                    Layout.preferredHeight: width
                    radius: 34
                    color: Qt.rgba(1, 1, 1, 0.055)
                    border.color: Qt.rgba(1, 1, 1, 0.09)
                    clip: true

                    Image {
                        anchors.fill: parent
                        source: window.player.coverUrl
                        fillMode: Image.PreserveAspectCrop
                        asynchronous: true
                        visible: status === Image.Ready
                    }
                    Column {
                        anchors.centerIn: parent
                        spacing: 12
                        visible: window.player.coverUrl.toString().length === 0
                        Text { anchors.horizontalCenter: parent.horizontalCenter; text: "♫"; color: window.accentColor; font.pixelSize: 92 }
                        Text { text: qsTr("Kapak bulunamadı"); color: window.mutedColor }
                    }
                }

                Item { Layout.preferredHeight: 8 }

                Text {
                    Layout.fillWidth: true
                    text: window.player.title
                    color: window.foregroundColor
                    font.pixelSize: 26
                    font.bold: true
                    horizontalAlignment: Text.AlignHCenter
                    elide: Text.ElideRight
                }
                Text {
                    Layout.fillWidth: true
                    text: window.player.album.length > 0 ? window.player.artist + "  ·  " + window.player.album : window.player.artist
                    color: window.mutedColor
                    font.pixelSize: 16
                    horizontalAlignment: Text.AlignHCenter
                    elide: Text.ElideRight
                }

                WaveSeek {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 58
                    progress: window.player.progress
                    amplitude: window.player.amplitude
                    playing: window.player.playbackStatus === "Playing"
                    activeColor: window.accentColor
                    inactiveColor: Qt.rgba(1, 1, 1, 0.18)
                    reducedMotion: animationMode.currentIndex !== 0
                    onSeekRequested: fraction => window.player.seekFraction(fraction)
                }

                RowLayout {
                    Layout.fillWidth: true
                    Text { text: window.formatTime(window.player.positionMs); color: window.mutedColor; font.pixelSize: 12 }
                    Item { Layout.fillWidth: true }
                    Text { text: window.formatTime(window.player.durationMs); color: window.mutedColor; font.pixelSize: 12 }
                }

                RowLayout {
                    Layout.alignment: Qt.AlignHCenter
                    spacing: 18
                    TransportButton {
                        text: "⏮"
                        font.pixelSize: 21
                        enabled: window.queueModel.currentIndex > 0 || window.player.positionMs > 4000
                        Accessible.name: qsTr("Önceki")
                        onClicked: window.player.previous()
                    }
                    RoundButton {
                        id: playPauseButton
                        Layout.preferredWidth: 60; Layout.preferredHeight: 60
                        text: window.player.playbackStatus === "Playing" ? "Ⅱ" : "▶"
                        font.pixelSize: 27
                        Accessible.name: window.player.playbackStatus === "Playing" ? qsTr("Duraklat") : qsTr("Oynat")
                        background: Rectangle { radius: 25; color: window.accentColor }
                        contentItem: Text {
                            text: playPauseButton.text
                            color: "#111117"
                            font: playPauseButton.font
                            horizontalAlignment: Text.AlignHCenter
                            verticalAlignment: Text.AlignVCenter
                        }
                        onClicked: window.player.playPause()
                    }
                    TransportButton {
                        text: "⏭"
                        font.pixelSize: 21
                        enabled: window.queueModel.currentIndex + 1 < window.queueModel.count
                        Accessible.name: qsTr("Sonraki")
                        onClicked: window.player.next()
                    }
                    Slider {
                        id: volumeSlider
                        Layout.preferredWidth: 120
                        from: 0; to: 1; value: window.player.volume
                        Accessible.name: qsTr("Ses")
                        onMoved: window.player.volume = value
                        background: Rectangle {
                            x: volumeSlider.leftPadding
                            y: volumeSlider.topPadding + volumeSlider.availableHeight / 2 - height / 2
                            width: volumeSlider.availableWidth
                            height: 4
                            radius: 2
                            color: Qt.rgba(1, 1, 1, 0.18)
                            Rectangle {
                                width: volumeSlider.visualPosition * parent.width
                                height: parent.height
                                radius: parent.radius
                                color: window.accentColor
                            }
                        }
                        handle: Rectangle {
                            x: volumeSlider.leftPadding + volumeSlider.visualPosition * (volumeSlider.availableWidth - width)
                            y: volumeSlider.topPadding + volumeSlider.availableHeight / 2 - height / 2
                            implicitWidth: 16
                            implicitHeight: 16
                            radius: 8
                            color: window.foregroundColor
                            border.color: window.accentColor
                            border.width: 2
                        }
                    }
                }

                Label {
                    Layout.fillWidth: true
                    visible: window.player.errorMessage.length > 0
                    text: window.player.errorMessage
                    color: "#ff9b9b"
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.Wrap
                }

                Item { Layout.fillHeight: true }
            }

            Rectangle {
                anchors.top: parent.top
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                width: window.queueVisible ? 340 : 0
                color: Qt.rgba(0.03, 0.03, 0.045, 0.91)
                border.color: Qt.rgba(1, 1, 1, 0.08)
                clip: true
                Behavior on width { NumberAnimation { duration: Math.min(180, window.transitionDuration); easing.type: Easing.OutCubic } }

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 20
                    Label { text: qsTr("Kuyruk"); color: window.foregroundColor; font.pixelSize: 21; font.bold: true }
                    ListView {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        model: window.queueModel
                        spacing: 8
                        clip: true
                        delegate: Rectangle {
                            id: queueDelegate
                            required property int index
                            required property string title
                            required property string artist
                            required property url coverUrl
                            required property bool isCurrent
                            width: ListView.view.width
                            height: 66
                            radius: 16
                            color: queueDelegate.isCurrent ? Qt.rgba(window.accentColor.r, window.accentColor.g, window.accentColor.b, 0.18) : Qt.rgba(1, 1, 1, 0.035)
                            RowLayout {
                                anchors.fill: parent
                                anchors.margins: 8
                                Image { Layout.preferredWidth: 48; Layout.preferredHeight: 48; source: queueDelegate.coverUrl; fillMode: Image.PreserveAspectCrop }
                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 2
                                    Text { Layout.fillWidth: true; text: queueDelegate.title; color: window.foregroundColor; elide: Text.ElideRight; font.bold: queueDelegate.isCurrent }
                                    Text { Layout.fillWidth: true; text: queueDelegate.artist; color: window.mutedColor; elide: Text.ElideRight; font.pixelSize: 12 }
                                }
                            }
                            TapHandler { onTapped: window.player.playIndex(queueDelegate.index) }
                        }
                    }
                }
            }
        }
    }

    Shortcut { sequence: "Ctrl+O"; onActivated: fileDialog.open() }
    Shortcut { sequence: "Space"; onActivated: window.player.playPause() }
    Shortcut { sequence: "Ctrl+Right"; onActivated: window.player.next() }
    Shortcut { sequence: "Ctrl+Left"; onActivated: window.player.previous() }
}
