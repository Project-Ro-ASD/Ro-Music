// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Basic as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.roasd.RoMusic
import "../components"

Item {
    id: root
    objectName: "libraryPage"
    required property var libraryController
    required property var libraryModel
    required property color foregroundColor
    required property color mutedColor
    required property color accentColor
    property int section: 0
    property real playlistMenuRecordingId: -1

    signal playlistOpened(real playlistId, string playlistName, string coverKey)
    signal collectionOpened(string collectionKind, string collectionName)
    signal sectionRequested(int section)
    signal playlistCoverRequested(real playlistId, string coverKey)
    signal playlistCreateRequested(real recordingId)
    signal playlistAddRequested(real recordingId, real playlistId, string playlistName)
    signal playlistDeleteRequested(real playlistId, string playlistName)
    signal metadataRequested(real recordingId, string title, string artist,
                             string album, double durationMs)

    onSectionChanged: {
        libraryModel.favoritesOnly = section === 4
        if (section !== 0 && section !== 4) {
            libraryModel.search = ""
            librarySearch.text = ""
        } else {
            libraryModel.search = librarySearch.text
        }
    }

    function formatTime(milliseconds) {
        if (!isFinite(milliseconds) || milliseconds < 0)
            return "0:00"
        const seconds = Math.floor(milliseconds / 1000)
        return Math.floor(seconds / 60) + ":" + String(seconds % 60).padStart(2, "0")
    }

    function openPlaylistMenu(button, recordingId) {
        const popupPoint = button.mapToItem(root, button.width, button.height + Theme.space1)
        playlistMenuRecordingId = recordingId
        sharedPlaylistMenu.x = Math.max(Theme.space2,
                                        Math.min(popupPoint.x - sharedPlaylistMenu.width,
                                                 root.width - sharedPlaylistMenu.width - Theme.space2))
        sharedPlaylistMenu.y = Math.max(Theme.space2,
                                        Math.min(popupPoint.y,
                                                 root.height - sharedPlaylistMenu.height - Theme.space2))
        sharedPlaylistMenu.open()
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: Theme.space5
        spacing: Theme.space3

        RowLayout {
            Layout.fillWidth: true
            Text {
                text: qsTr("Kütüphane")
                color: root.foregroundColor
                font.pixelSize: Theme.typeHero
                font.bold: true
            }
            Item { Layout.fillWidth: true }
            Text {
                visible: root.libraryController.scanning
                text: qsTr("Kütüphane taranıyor…")
                color: root.mutedColor
                font.pixelSize: Theme.typeBody
            }
            Controls.BusyIndicator { running: root.libraryController.scanning; visible: running; Layout.preferredWidth: 30; Layout.preferredHeight: 30 }
        }

        Controls.TextField {
            id: librarySearch
            Layout.fillWidth: true
            visible: root.section === 0 || root.section === 4
            placeholderText: qsTr("Şarkı, sanatçı, albüm veya tür ara…")
            selectByMouse: true
            leftPadding: 16
            rightPadding: 16
            color: root.foregroundColor
            placeholderTextColor: root.mutedColor
            onTextEdited: searchDelay.restart()
            background: Rectangle {
                implicitHeight: 46
                radius: Theme.radiusMedium
                color: Qt.rgba(1, 1, 1, 0.055)
                border.width: librarySearch.activeFocus ? 2 : 1
                border.color: librarySearch.activeFocus ? root.accentColor : Theme.divider
            }
            Timer {
                id: searchDelay
                interval: 180
                onTriggered: root.libraryModel.search = librarySearch.text
            }
        }

        Rectangle {
            Layout.fillWidth: true
            implicitHeight: 64
            radius: Theme.radiusLarge
            color: Qt.rgba(0.035, 0.038, 0.055, 0.58)
            border.width: 1
            border.color: Theme.divider
            RowLayout {
                anchors.fill: parent
                anchors.margins: Theme.space2
                spacing: Theme.space1
                Repeater {
                    model: [
                        { label: qsTr("Şarkılar"), icon: "audio-x-generic" },
                        { label: qsTr("Albümler"), icon: "media-optical-audio" },
                        { label: qsTr("Sanatçılar"), icon: "similarartists-amarok" },
                        { label: qsTr("Türler"), icon: "tag" },
                        { label: qsTr("Favoriler"), icon: "rating" },
                        { label: qsTr("Listeler"), icon: "view-media-playlist" }
                    ]
                    delegate: Controls.Button {
                        id: sectionButton
                        required property int index
                        required property var modelData
                        Layout.fillWidth: true
                        implicitHeight: 46
                        text: modelData.label
                        icon.name: modelData.icon
                        Accessible.name: modelData.label
                        onClicked: root.sectionRequested(index)
                        background: Rectangle {
                            radius: Theme.radiusMedium
                            color: root.section === sectionButton.index
                                   ? Qt.rgba(root.accentColor.r, root.accentColor.g, root.accentColor.b, 0.18)
                                   : (sectionButton.hovered ? Theme.surfaceHover : "transparent")
                            border.width: sectionButton.activeFocus ? 2 : 0
                            border.color: root.accentColor
                            Rectangle {
                                visible: root.section === sectionButton.index
                                anchors.horizontalCenter: parent.horizontalCenter
                                anchors.bottom: parent.bottom
                                anchors.bottomMargin: 4
                                width: Math.min(54, parent.width * 0.46)
                                height: 3
                                radius: 2
                                color: root.accentColor
                            }
                        }
                        contentItem: RowLayout {
                            spacing: Theme.space2
                            Item { Layout.fillWidth: true }
                            Kirigami.Icon { source: sectionButton.modelData.icon; color: root.section === sectionButton.index ? root.accentColor : root.mutedColor; Layout.preferredWidth: 19; Layout.preferredHeight: 19 }
                            Text { text: sectionButton.modelData.label; color: root.section === sectionButton.index ? root.foregroundColor : root.mutedColor; font.pixelSize: Theme.typeBody; font.weight: root.section === sectionButton.index ? Font.DemiBold : Font.Normal }
                            Item { Layout.fillWidth: true }
                        }
                    }
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            visible: root.section === 0 || root.section === 4
            Text {
                text: qsTr("%1 parça").arg(root.libraryModel.count)
                color: root.mutedColor
                font.pixelSize: Theme.typeBody
            }
            Item { Layout.fillWidth: true }
            RoComboBox {
                model: [qsTr("Başlığa göre"), qsTr("Son çalınan"), qsTr("En çok çalınan")]
                foregroundColor: root.foregroundColor
                mutedColor: root.mutedColor
                accentColor: root.accentColor
                Accessible.name: qsTr("Sıralama")
                onActivated: index => root.libraryModel.sortMode = index === 1 ? "recent" : (index === 2 ? "mostPlayed" : "title")
            }
            RoButton {
                text: qsTr("Tümünü oynat")
                iconName: "media-playback-start"
                foregroundColor: root.foregroundColor
                accentColor: root.accentColor
                enabled: root.libraryModel.count > 0
                onClicked: root.libraryController.playAll()
            }
        }

        StackLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            currentIndex: root.section

            ListView {
                id: songList
                model: root.libraryModel
                clip: true
                spacing: Theme.space2
                reuseItems: true
                activeFocusOnTab: true
                currentIndex: -1
                Keys.onReturnPressed: event => {
                    if (currentIndex >= 0) {
                        root.libraryController.playTrack(currentIndex)
                        event.accepted = true
                    }
                }
                delegate: trackDelegateComponent
                Controls.ScrollBar.vertical: Controls.ScrollBar { }
                Text {
                    anchors.centerIn: parent
                    visible: songList.count === 0
                    text: qsTr("Henüz parça yok. Bir müzik klasörü ekleyerek başlayabilirsin.")
                    color: root.mutedColor
                }
            }

            GridView {
                id: albumGrid
                objectName: "album"
                model: root.libraryController.albums
                clip: true
                cellWidth: 230
                cellHeight: 274
                reuseItems: true
                delegate: collectionDelegateComponent
                property string collectionKind: "album"
                activeFocusOnTab: true
                Controls.ScrollBar.vertical: Controls.ScrollBar { }
                Keys.onReturnPressed: event => {
                    if (currentIndex >= 0) {
                        root.collectionOpened(collectionKind,
                                              root.libraryController.albums.get(currentIndex).name)
                        event.accepted = true
                    }
                }
            }
            GridView {
                id: artistGrid
                objectName: "artist"
                model: root.libraryController.artists
                clip: true
                cellWidth: 230
                cellHeight: 274
                reuseItems: true
                delegate: collectionDelegateComponent
                property string collectionKind: "artist"
                activeFocusOnTab: true
                Controls.ScrollBar.vertical: Controls.ScrollBar { }
                Keys.onReturnPressed: event => {
                    if (currentIndex >= 0) {
                        root.collectionOpened(collectionKind,
                                              root.libraryController.artists.get(currentIndex).name)
                        event.accepted = true
                    }
                }
            }
            GridView {
                id: genreGrid
                objectName: "genre"
                model: root.libraryController.genres
                clip: true
                cellWidth: 230
                cellHeight: 274
                reuseItems: true
                delegate: collectionDelegateComponent
                property string collectionKind: "genre"
                activeFocusOnTab: true
                Controls.ScrollBar.vertical: Controls.ScrollBar { }
                Keys.onReturnPressed: event => {
                    if (currentIndex >= 0) {
                        root.collectionOpened(collectionKind,
                                              root.libraryController.genres.get(currentIndex).name)
                        event.accepted = true
                    }
                }
            }

            ListView {
                id: favoriteList
                model: root.libraryModel
                clip: true
                spacing: Theme.space2
                reuseItems: true
                activeFocusOnTab: true
                currentIndex: -1
                Keys.onReturnPressed: event => {
                    if (currentIndex >= 0) {
                        root.libraryController.playTrack(currentIndex)
                        event.accepted = true
                    }
                }
                delegate: trackDelegateComponent
                Controls.ScrollBar.vertical: Controls.ScrollBar { }
                Text {
                    anchors.centerIn: parent
                    visible: favoriteList.count === 0
                    text: qsTr("Henüz favori parça yok.")
                    color: root.mutedColor
                }
            }

            ColumnLayout {
                spacing: Theme.space3
                GridView {
                    id: playlistGrid
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    model: root.libraryController.playlists
                    clip: true
                    cellWidth: 226
                    cellHeight: 310
                    reuseItems: true
                    activeFocusOnTab: true
                    currentIndex: -1
                    Controls.ScrollBar.vertical: Controls.ScrollBar { }
                    Keys.onReturnPressed: event => {
                        if (currentIndex >= 0) {
                            const playlist = model[currentIndex]
                            root.playlistOpened(playlist.id, playlist.name, playlist.coverKey || "vinyl")
                            event.accepted = true
                        }
                    }
                    delegate: Rectangle {
                        id: playlistCard
                        required property int index
                        required property var modelData
                        width: 210
                        height: 294
                        radius: Theme.radiusLarge
                        readonly property bool current: GridView.view.currentIndex === playlistCard.index
                        color: current
                               ? Qt.rgba(root.accentColor.r, root.accentColor.g, root.accentColor.b, 0.17)
                               : (playlistHover.hovered ? Qt.rgba(1, 1, 1, 0.11) : Qt.rgba(1, 1, 1, 0.06))
                        border.width: current ? 2 : 1
                        border.color: current ? root.accentColor : Theme.divider
                        ColumnLayout {
                            anchors.fill: parent
                            anchors.margins: Theme.space4
                            spacing: Theme.space2
                            PlaylistCover {
                                Layout.fillWidth: true
                                Layout.preferredHeight: 164
                                coverKey: playlistCard.modelData.coverKey || "vinyl"
                                cornerRadius: Theme.radiusMedium
                            }
                            Text {
                                Layout.fillWidth: true
                                text: playlistCard.modelData.name
                                color: root.foregroundColor
                                font.pixelSize: Theme.typeSubtitle
                                font.bold: true
                                elide: Text.ElideRight
                            }
                            Text { text: qsTr("%1 parça").arg(playlistCard.modelData.count); color: root.mutedColor; font.pixelSize: Theme.typeCaption }
                            RowLayout {
                                id: playlistActions
                                Layout.fillWidth: true
                                Layout.topMargin: Theme.space1
                                RoButton {
                                    text: qsTr("Aç")
                                    iconName: "go-next"
                                    quiet: true
                                    foregroundColor: root.foregroundColor
                                    accentColor: root.accentColor
                                    onClicked: root.playlistOpened(playlistCard.modelData.id, playlistCard.modelData.name,
                                                                  playlistCard.modelData.coverKey || "vinyl")
                                }
                                Item { Layout.fillWidth: true }
                                RoIconButton {
                                    iconName: "insert-image"
                                    diameter: 32
                                    foregroundColor: root.mutedColor
                                    accentColor: root.accentColor
                                    Accessible.name: qsTr("Kapağı değiştir")
                                    onClicked: root.playlistCoverRequested(
                                        playlistCard.modelData.id, playlistCard.modelData.coverKey || "vinyl")
                                }
                                RoIconButton {
                                    iconName: "edit-delete"
                                    diameter: 32
                                    foregroundColor: root.mutedColor
                                    accentColor: root.accentColor
                                    Accessible.name: qsTr("Çalma listesini sil")
                                    onClicked: root.playlistDeleteRequested(playlistCard.modelData.id, playlistCard.modelData.name)
                                }
                            }
                        }
                        HoverHandler { id: playlistHover }
                        TapHandler {
                            onTapped: eventPoint => {
                                if (eventPoint.position.y < playlistActions.y - Theme.space1) {
                                    GridView.view.currentIndex = playlistCard.index
                                    root.playlistOpened(playlistCard.modelData.id, playlistCard.modelData.name,
                                                        playlistCard.modelData.coverKey || "vinyl")
                                }
                            }
                        }
                    }
                    Text {
                        anchors.centerIn: parent
                        visible: playlistGrid.count === 0
                        text: qsTr("Henüz çalma listesi yok.")
                        color: root.mutedColor
                    }
                }
                RoButton {
                    text: qsTr("Yeni çalma listesi")
                    iconName: "list-add"
                    foregroundColor: root.foregroundColor
                    accentColor: root.accentColor
                    prominent: true
                    onClicked: root.playlistCreateRequested(-1)
                }
            }
        }

        Text {
            Layout.fillWidth: true
            visible: root.libraryController.errorMessage.length > 0
            text: root.libraryController.errorMessage
            color: Theme.danger
            font.pixelSize: Theme.typeCaption
            wrapMode: Text.Wrap
        }
    }

    Component {
        id: trackDelegateComponent
        Rectangle {
            id: trackRow
            required property int index
            required property real recordingId
            required property string title
            required property string artist
            required property string album
            required property string genre
            required property url coverUrl
            required property bool favorite
            required property double durationMs
            width: ListView.view.width
            height: 72
            radius: Theme.radiusMedium
            color: ListView.view.currentIndex === trackRow.index
                   ? Qt.rgba(root.accentColor.r, root.accentColor.g, root.accentColor.b, 0.15)
                   : (trackHover.hovered ? Qt.rgba(1, 1, 1, 0.095) : Qt.rgba(1, 1, 1, 0.045))

            RowLayout {
                anchors.fill: parent
                anchors.margins: Theme.space2
                spacing: Theme.space3
                CoverArt {
                    Layout.preferredWidth: 54
                    Layout.preferredHeight: 54
                    source: trackRow.coverUrl
                    accentColor: root.accentColor
                    imageBudget: 160
                    radius: Theme.radiusSmall
                }
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 2
                    Text { Layout.fillWidth: true; text: trackRow.title; color: root.foregroundColor; font.pixelSize: Theme.typeBody; font.weight: Font.DemiBold; elide: Text.ElideRight }
                    Text {
                        Layout.fillWidth: true
                        text: [trackRow.artist, trackRow.album, trackRow.genre].filter(value => value.length > 0).join("  ·  ")
                        color: root.mutedColor
                        font.pixelSize: Theme.typeCaption
                        elide: Text.ElideRight
                    }
                }
                Text { text: root.formatTime(trackRow.durationMs); color: root.mutedColor; font.pixelSize: Theme.typeCaption }
                RoIconButton {
                    iconName: trackRow.favorite ? "rating" : "rating-unrated"
                    diameter: 36
                    foregroundColor: trackRow.favorite ? root.accentColor : root.mutedColor
                    accentColor: root.accentColor
                    Accessible.name: trackRow.favorite ? qsTr("Favoriden çıkar") : qsTr("Favoriye ekle")
                    onClicked: root.libraryController.toggleFavorite(trackRow.index)
                }
                RoIconButton {
                    iconName: "list-add"
                    diameter: 36
                    foregroundColor: root.mutedColor
                    accentColor: root.accentColor
                    Accessible.name: qsTr("Kuyruğa ekle")
                    onClicked: root.libraryController.addTrackToQueue(trackRow.index)
                }
                RoIconButton {
                    id: playlistMenuButton
                    iconName: "view-more-symbolic"
                    diameter: 36
                    foregroundColor: root.mutedColor
                    accentColor: root.accentColor
                    Accessible.name: qsTr("Çalma listesine ekle")
                    onClicked: root.openPlaylistMenu(playlistMenuButton, trackRow.recordingId)
                }
                RoIconButton {
                    iconName: "edit-find"
                    diameter: 36
                    foregroundColor: root.mutedColor
                    accentColor: root.accentColor
                    Accessible.name: qsTr("Çevrimiçi metadata önerilerini bul")
                    onClicked: root.metadataRequested(
                        trackRow.recordingId, trackRow.title, trackRow.artist,
                        trackRow.album, trackRow.durationMs)
                }
                RoIconButton {
                    iconName: "media-playback-start"
                    diameter: 38
                    prominent: true
                    foregroundColor: root.foregroundColor
                    accentColor: root.accentColor
                    Accessible.name: qsTr("Parçayı oynat")
                    onClicked: root.libraryController.playTrack(trackRow.index)
                }
            }
            HoverHandler { id: trackHover }
            TapHandler {
                onTapped: ListView.view.currentIndex = trackRow.index
                onDoubleTapped: root.libraryController.playTrack(trackRow.index)
            }
        }
    }

    Component {
        id: collectionDelegateComponent
        Item {
            id: collectionDelegate
            required property int index
            required property string name
            required property int trackCount
            width: 214
            height: 258
            CollectionCard {
                id: collectionCard
                anchors.fill: parent
                kind: GridView.view ? GridView.view.objectName : ""
                name: collectionDelegate.name
                trackCount: collectionDelegate.trackCount
                foregroundColor: root.foregroundColor
                mutedColor: root.mutedColor
                accentColor: root.accentColor
                selected: GridView.view
                          ? GridView.view.currentIndex === collectionDelegate.index
                          : false
                onClicked: {
                    if (GridView.view) {
                        GridView.view.currentIndex = collectionDelegate.index
                        root.collectionOpened(collectionCard.kind, collectionCard.name)
                    }
                }
            }
        }
    }

    PlaylistMenuPopup {
        id: sharedPlaylistMenu
        playlists: root.libraryController.playlists
        foregroundColor: root.foregroundColor
        mutedColor: root.mutedColor
        accentColor: root.accentColor
        onPlaylistSelected: (playlistId, playlistName) =>
            root.playlistAddRequested(root.playlistMenuRecordingId, playlistId, playlistName)
        onCreateRequested: root.playlistCreateRequested(root.playlistMenuRecordingId)
        onClosed: root.playlistMenuRecordingId = -1
    }
}
