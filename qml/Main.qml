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
    required property var libraryController
    required property var libraryModel
    property int initialAnimationMode: 0
    property string initialPage: "nowPlaying"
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
    property int transitionDuration: animationMode.currentIndex === 0 ? 420 : (animationMode.currentIndex === 1 ? 120 : 0)
    property bool queueVisible: false
    property string currentPage: initialPage
    property int librarySection: 0
    property int pendingExclusionRootId: -1

    onLibrarySectionChanged: {
        libraryModel.favoritesOnly = librarySection === 4
        if (librarySection !== 0 && librarySection !== 4)
            libraryModel.search = ""
    }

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

    FolderDialog {
        id: libraryFolderDialog
        title: qsTr("Müzik klasörü ekle")
        onAccepted: window.libraryController.addLibraryFolder(selectedFolder)
    }

    FolderDialog {
        id: exclusionFolderDialog
        title: qsTr("Taramadan hariç tutulacak klasörü seç")
        onAccepted: window.libraryController.addExclusion(window.pendingExclusionRootId, selectedFolder)
    }

    Dialog {
        id: playlistDialog
        title: qsTr("Yeni çalma listesi")
        modal: true
        anchors.centerIn: parent
        standardButtons: Dialog.Ok | Dialog.Cancel
        onAccepted: {
            if (playlistName.text.trim().length > 0)
                window.libraryController.createPlaylist(playlistName.text)
            playlistName.text = ""
        }
        TextField {
            id: playlistName
            width: 300
            placeholderText: qsTr("Çalma listesi adı")
        }
    }

    Dialog {
        id: queuePlaylistDialog
        title: qsTr("Kuyruğu çalma listesi olarak kaydet")
        modal: true
        anchors.centerIn: parent
        standardButtons: Dialog.Ok | Dialog.Cancel
        onAccepted: {
            if (queuePlaylistName.text.trim().length > 0)
                window.libraryController.saveQueueAsPlaylist(queuePlaylistName.text)
            queuePlaylistName.text = ""
        }
        TextField {
            id: queuePlaylistName
            width: 300
            placeholderText: qsTr("Çalma listesi adı")
        }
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
                    onClicked: window.currentPage = "nowPlaying"
                }
                SidebarButton {
                    text: qsTr("Kütüphane  ·  %1").arg(window.libraryModel.count)
                    icon.name: "folder-music-symbolic"
                    onClicked: {
                        window.currentPage = "library"
                        window.librarySection = 0
                    }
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
                visible: window.currentPage === "nowPlaying"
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
                    id: seekBar
                    Layout.fillWidth: true
                    Layout.preferredHeight: 58
                    progress: window.player.progress
                    amplitude: window.player.amplitude
                    playing: window.player.playbackStatus === "Playing"
                    activeColor: window.accentColor
                    inactiveColor: Qt.rgba(1, 1, 1, 0.18)
                    animationMode: animationMode.currentIndex
                    onSeekRequested: fraction => window.player.seekFraction(fraction)
                }

                RowLayout {
                    Layout.fillWidth: true
                    Text { text: window.formatTime(seekBar.displayProgress * window.player.durationMs); color: window.mutedColor; font.pixelSize: 12 }
                    Item { Layout.fillWidth: true }
                    Text { text: window.formatTime(window.player.durationMs); color: window.mutedColor; font.pixelSize: 12 }
                }

                Item {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 60

                    Row {
                        id: transportGroup
                        objectName: "transportGroup"
                        anchors.horizontalCenter: parent.horizontalCenter
                        anchors.verticalCenter: parent.verticalCenter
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
                            width: 60; height: 60
                            text: window.player.playbackStatus === "Playing" ? "Ⅱ" : "▶"
                            font.pixelSize: 27
                            Accessible.name: window.player.playbackStatus === "Playing" ? qsTr("Duraklat") : qsTr("Oynat")
                            background: Rectangle {
                                objectName: "playPauseBackground"
                                radius: width / 2
                                color: window.accentColor
                            }
                            contentItem: Item {
                                Text {
                                    anchors.centerIn: parent
                                    anchors.horizontalCenterOffset: window.player.playbackStatus === "Playing" ? 0 : 2
                                    text: playPauseButton.text
                                    color: "#111117"
                                    font: playPauseButton.font
                                }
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
                    }
                    Slider {
                        id: volumeSlider
                        objectName: "volumeSlider"
                        anchors.right: parent.right
                        anchors.verticalCenter: parent.verticalCenter
                        width: 120
                        visible: parent.width >= 440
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
                    visible: window.player.errorMessage.length > 0 || window.player.seekErrorMessage.length > 0
                    text: window.player.errorMessage.length > 0 ? window.player.errorMessage : window.player.seekErrorMessage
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
                width: window.currentPage === "nowPlaying" && window.queueVisible ? 340 : 0
                color: Qt.rgba(0.03, 0.03, 0.045, 0.91)
                border.color: Qt.rgba(1, 1, 1, 0.08)
                clip: true
                Behavior on width { NumberAnimation { duration: Math.min(180, window.transitionDuration); easing.type: Easing.OutCubic } }

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 20
                    RowLayout {
                        Layout.fillWidth: true
                        Label {
                            Layout.fillWidth: true
                            text: qsTr("Kuyruk")
                            color: window.foregroundColor
                            font.pixelSize: 21
                            font.bold: true
                        }
                        ToolButton {
                            text: qsTr("Kaydet")
                            enabled: window.queueModel.count > 0 && window.libraryController.ready
                            onClicked: queuePlaylistDialog.open()
                            ToolTip.visible: hovered
                            ToolTip.text: qsTr("Kuyruğu çalma listesi olarak kaydet")
                        }
                        ToolButton {
                            text: qsTr("Temizle")
                            enabled: window.queueModel.count > 0
                            onClicked: window.player.clearQueue()
                        }
                    }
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
                                ToolButton {
                                    text: "↑"
                                    enabled: queueDelegate.index > 0
                                    onClicked: window.player.moveQueueIndex(queueDelegate.index, queueDelegate.index - 1)
                                    ToolTip.visible: hovered
                                    ToolTip.text: qsTr("Yukarı taşı")
                                }
                                ToolButton {
                                    text: "↓"
                                    enabled: queueDelegate.index + 1 < window.queueModel.count
                                    onClicked: window.player.moveQueueIndex(queueDelegate.index, queueDelegate.index + 1)
                                    ToolTip.visible: hovered
                                    ToolTip.text: qsTr("Aşağı taşı")
                                }
                                ToolButton {
                                    text: "×"
                                    onClicked: window.player.removeQueueIndex(queueDelegate.index)
                                    ToolTip.visible: hovered
                                    ToolTip.text: qsTr("Kuyruktan kaldır")
                                }
                            }
                            TapHandler { onTapped: window.player.playIndex(queueDelegate.index) }
                        }
                    }
                }
            }

            Item {
                id: libraryPage
                objectName: "libraryPage"
                anchors.fill: parent
                visible: window.currentPage === "library"

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 30
                    spacing: 14

                    RowLayout {
                        Layout.fillWidth: true
                        Label {
                            text: qsTr("YEREL KÜTÜPHANE")
                            color: window.foregroundColor
                            font.pixelSize: 22
                            font.bold: true
                            font.letterSpacing: 1.2
                        }
                        Item { Layout.fillWidth: true }
                        BusyIndicator {
                            running: window.libraryController.scanning
                            visible: running
                            implicitWidth: 30
                            implicitHeight: 30
                        }
                        Button {
                            text: qsTr("Yeniden tara")
                            enabled: window.libraryController.ready && !window.libraryController.scanning
                            onClicked: window.libraryController.rescan()
                        }
                        Button {
                            text: qsTr("Klasör ekle")
                            enabled: window.libraryController.ready
                            onClicked: libraryFolderDialog.open()
                        }
                    }

                    Flow {
                        Layout.fillWidth: true
                        spacing: 8
                        Repeater {
                            model: window.libraryController.roots
                            delegate: Rectangle {
                                id: rootChip
                                required property var modelData
                                width: rootContent.implicitWidth + 22
                                height: 36
                                radius: 12
                                color: Qt.rgba(1, 1, 1, 0.06)
                                Row {
                                    id: rootContent
                                    anchors.centerIn: parent
                                    spacing: 8
                                    CheckBox {
                                        text: rootChip.modelData.path
                                        checked: rootChip.modelData.enabled
                                        onToggled: window.libraryController.setRootEnabled(rootChip.modelData.id, checked)
                                    }
                                    ToolButton {
                                        text: qsTr("Hariç tut")
                                        onClicked: {
                                            window.pendingExclusionRootId = rootChip.modelData.id
                                            exclusionFolderDialog.open()
                                        }
                                    }
                                }
                            }
                        }
                    }

                    TextField {
                        id: librarySearch
                        Layout.fillWidth: true
                        visible: window.librarySection === 0 || window.librarySection === 4
                        placeholderText: qsTr("Şarkı, sanatçı, albüm veya tür ara…")
                        leftPadding: 14
                        onTextEdited: searchDelay.restart()
                        Timer {
                            id: searchDelay
                            interval: 180
                            onTriggered: window.libraryModel.search = librarySearch.text
                        }
                    }

                    TabBar {
                        Layout.fillWidth: true
                        currentIndex: window.librarySection
                        onCurrentIndexChanged: window.librarySection = currentIndex
                        TabButton { text: qsTr("Şarkılar") }
                        TabButton { text: qsTr("Albümler") }
                        TabButton { text: qsTr("Sanatçılar") }
                        TabButton { text: qsTr("Türler") }
                        TabButton { text: qsTr("Favoriler") }
                        TabButton { text: qsTr("Listeler") }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        visible: window.librarySection === 0 || window.librarySection === 4
                        Label {
                            text: qsTr("%1 parça").arg(window.libraryModel.count)
                            color: window.mutedColor
                        }
                        Item { Layout.fillWidth: true }
                        ComboBox {
                            model: [qsTr("Başlığa göre"), qsTr("Son çalınan"), qsTr("En çok çalınan")]
                            onCurrentIndexChanged: window.libraryModel.sortMode = currentIndex === 1
                                                       ? "recent" : (currentIndex === 2 ? "mostPlayed" : "title")
                        }
                        Button {
                            text: qsTr("Tümünü oynat")
                            enabled: window.libraryModel.count > 0
                            onClicked: window.libraryController.playAll()
                        }
                    }

                    StackLayout {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        currentIndex: window.librarySection

                        ListView {
                            id: songList
                            model: window.libraryModel
                            clip: true
                            spacing: 6
                            delegate: libraryTrackDelegate
                            Label {
                                anchors.centerIn: parent
                                visible: songList.count === 0
                                text: qsTr("Henüz parça yok. Bir müzik klasörü ekleyerek başlayabilirsin.")
                                color: window.mutedColor
                            }
                        }

                        GridView {
                            model: window.libraryController.albums
                            clip: true
                            cellWidth: 210
                            cellHeight: 96
                            delegate: collectionDelegate
                            property string collectionKind: "album"
                        }

                        GridView {
                            model: window.libraryController.artists
                            clip: true
                            cellWidth: 210
                            cellHeight: 96
                            delegate: collectionDelegate
                            property string collectionKind: "artist"
                        }

                        GridView {
                            model: window.libraryController.genres
                            clip: true
                            cellWidth: 210
                            cellHeight: 96
                            delegate: collectionDelegate
                            property string collectionKind: "genre"
                        }

                        ListView {
                            id: favoriteList
                            model: window.libraryModel
                            clip: true
                            spacing: 6
                            delegate: libraryTrackDelegate
                            Label {
                                anchors.centerIn: parent
                                visible: favoriteList.count === 0
                                text: qsTr("Henüz favori parça yok.")
                                color: window.mutedColor
                            }
                        }

                        GridView {
                            model: window.libraryController.playlists
                            clip: true
                            cellWidth: 230
                            cellHeight: 104
                            delegate: Rectangle {
                                id: playlistCard
                                required property var modelData
                                width: 216
                                height: 90
                                radius: 16
                                color: Qt.rgba(1, 1, 1, 0.065)
                                border.color: Qt.rgba(1, 1, 1, 0.10)
                                Column {
                                    anchors.centerIn: parent
                                    spacing: 6
                                    Text { text: playlistCard.modelData.name; color: window.foregroundColor; font.bold: true; font.pixelSize: 16 }
                                    Text { text: qsTr("%1 parça").arg(playlistCard.modelData.count); color: window.mutedColor }
                                }
                                ToolButton {
                                    anchors.top: parent.top
                                    anchors.right: parent.right
                                    text: "×"
                                    Accessible.name: qsTr("Çalma listesini sil")
                                    onClicked: window.libraryController.deletePlaylist(playlistCard.modelData.id)
                                }
                                TapHandler { onDoubleTapped: window.libraryController.playPlaylist(playlistCard.modelData.id) }
                            }
                            footer: Button {
                                text: qsTr("+ Yeni çalma listesi")
                                onClicked: playlistDialog.open()
                            }
                        }
                    }

                    Label {
                        Layout.fillWidth: true
                        text: window.libraryController.errorMessage.length > 0
                              ? window.libraryController.errorMessage
                              : window.libraryController.statusMessage
                        color: window.libraryController.errorMessage.length > 0 ? "#ff9b9b" : window.mutedColor
                        wrapMode: Text.Wrap
                    }
                }
            }
        }
    }

    Component {
        id: libraryTrackDelegate
        Rectangle {
            id: trackDelegate
            required property int index
            required property string title
            required property string artist
            required property string album
            required property string genre
            required property url coverUrl
            required property bool favorite
            required property double durationMs
            width: ListView.view.width
            height: 68
            radius: 14
            color: trackTap.hovered ? Qt.rgba(1, 1, 1, 0.10) : Qt.rgba(1, 1, 1, 0.045)
            RowLayout {
                anchors.fill: parent
                anchors.margins: 8
                Image {
                    Layout.preferredWidth: 50
                    Layout.preferredHeight: 50
                    source: trackDelegate.coverUrl
                    fillMode: Image.PreserveAspectCrop
                }
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 2
                    Text { Layout.fillWidth: true; text: trackDelegate.title; color: window.foregroundColor; font.bold: true; elide: Text.ElideRight }
                    Text {
                        Layout.fillWidth: true
                        text: [trackDelegate.artist, trackDelegate.album, trackDelegate.genre].filter(value => value.length > 0).join("  ·  ")
                        color: window.mutedColor
                        font.pixelSize: 12
                        elide: Text.ElideRight
                    }
                }
                Text { text: window.formatTime(trackDelegate.durationMs); color: window.mutedColor }
                ToolButton {
                    text: trackDelegate.favorite ? "♥" : "♡"
                    Accessible.name: trackDelegate.favorite ? qsTr("Favoriden çıkar") : qsTr("Favoriye ekle")
                    onClicked: window.libraryController.toggleFavorite(trackDelegate.index)
                }
                ToolButton {
                    text: "+"
                    Accessible.name: qsTr("Kuyruğa ekle")
                    onClicked: window.libraryController.addTrackToQueue(trackDelegate.index)
                }
                ToolButton {
                    text: "⋮"
                    Accessible.name: qsTr("Çalma listesine ekle")
                    onClicked: playlistMenu.open()
                    Menu {
                        id: playlistMenu
                        Repeater {
                            model: window.libraryController.playlists
                            delegate: MenuItem {
                                required property var modelData
                                text: modelData.name
                                onTriggered: window.libraryController.addTrackToPlaylist(
                                                 trackDelegate.index, modelData.id)
                            }
                        }
                        MenuSeparator { visible: window.libraryController.playlists.length > 0 }
                        MenuItem {
                            text: qsTr("Yeni liste oluştur…")
                            onTriggered: playlistDialog.open()
                        }
                    }
                }
            }
            HoverHandler { id: trackTap }
            TapHandler { onDoubleTapped: window.libraryController.playTrack(trackDelegate.index) }
        }
    }

    Component {
        id: collectionDelegate
        Rectangle {
            id: collectionCard
            required property var modelData
            width: 196
            height: 82
            radius: 16
            color: Qt.rgba(1, 1, 1, 0.065)
            border.color: Qt.rgba(1, 1, 1, 0.10)
            Column {
                anchors.centerIn: parent
                width: parent.width - 24
                spacing: 5
                Text { width: parent.width; text: collectionCard.modelData.name; color: window.foregroundColor; font.bold: true; elide: Text.ElideRight }
                Text { text: qsTr("%1 parça").arg(collectionCard.modelData.count); color: window.mutedColor; font.pixelSize: 12 }
            }
            TapHandler {
                onDoubleTapped: window.libraryController.playCollection(
                                     window.librarySection === 1 ? "album"
                                         : (window.librarySection === 2 ? "artist" : "genre"),
                                     collectionCard.modelData.name)
            }
        }
    }

    Shortcut { sequence: "Ctrl+O"; onActivated: fileDialog.open() }
    Shortcut { sequence: "Space"; onActivated: window.player.playPause() }
    Shortcut { sequence: "Ctrl+Right"; onActivated: window.player.next() }
    Shortcut { sequence: "Ctrl+Left"; onActivated: window.player.previous() }
    Shortcut { sequence: "Ctrl+L"; onActivated: { window.currentPage = "library"; librarySearch.forceActiveFocus() } }
}
