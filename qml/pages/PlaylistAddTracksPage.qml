// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Basic as Controls
import QtQuick.Layouts
import org.roasd.RoMusic
import "../components"

Item {
    id: root
    required property var libraryController
    required property real playlistId
    required property string playlistName
    required property color foregroundColor
    required property color mutedColor
    required property color accentColor
    property var allTracks: []
    property var filteredTracks: []
    property var selectedIds: ({})
    property string selectedArtist: ""
    property string selectedAlbum: ""
    readonly property int selectedCount: Object.keys(selectedIds).length

    signal backRequested()
    signal tracksAdded()

    function uniqueValues(key, artist) {
        const seen = ({})
        const result = []
        for (const track of allTracks) {
            if (artist.length > 0 && !track.artists.includes(artist))
                continue
            const values = key === "artist" ? track.artists : [track[key] || ""]
            for (const value of values) {
                if (value.length > 0 && !seen[value]) {
                    seen[value] = true
                    result.push(value)
                }
            }
        }
        return result.sort((left, right) => left.localeCompare(right))
    }

    function rebuildFilter() {
        const query = searchField.text.trim().toLocaleLowerCase()
        filteredTracks = allTracks.filter(track => {
            if (selectedArtist.length > 0 && !track.artists.includes(selectedArtist))
                return false
            if (selectedAlbum.length > 0 && track.album !== selectedAlbum)
                return false
            if (query.length === 0)
                return true
            return [track.title, track.artist, track.album].join(" ").toLocaleLowerCase().includes(query)
        })
    }

    function toggleTrack(recordingId, selected) {
        const copy = Object.assign({}, selectedIds)
        if (selected)
            copy[String(recordingId)] = recordingId
        else
            delete copy[String(recordingId)]
        selectedIds = copy
    }

    function addSelected() {
        const ids = Object.values(selectedIds)
        if (ids.length > 0 && libraryController.addRecordingsToPlaylist(playlistId, ids))
            root.tracksAdded()
    }

    function refreshTracks() {
        const refreshedTracks = libraryController.playlistSelectionTracks(playlistId)
        const availableIds = ({})
        for (const track of refreshedTracks) {
            if (!track.alreadyIncluded)
                availableIds[String(track.recordingId)] = true
        }

        const preservedSelection = ({})
        for (const key of Object.keys(selectedIds)) {
            if (availableIds[key])
                preservedSelection[key] = selectedIds[key]
        }

        allTracks = refreshedTracks
        selectedIds = preservedSelection
        const artists = uniqueValues("artist", "")
        if (selectedArtist.length > 0 && !artists.includes(selectedArtist)) {
            selectedArtist = ""
            artistFilter.currentIndex = 0
        } else if (selectedAlbum.length > 0
                   && !uniqueValues("album", selectedArtist).includes(selectedAlbum)) {
            selectedAlbum = ""
            albumFilter.currentIndex = 0
        }
        rebuildFilter()
    }

    Component.onCompleted: refreshTracks()
    Connections {
        target: root.libraryController
        function onCollectionsChanged() {
            root.refreshTracks()
        }
    }
    onSelectedArtistChanged: {
        selectedAlbum = ""
        albumFilter.currentIndex = 0
        rebuildFilter()
    }
    onSelectedAlbumChanged: rebuildFilter()

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: Theme.space5
        spacing: Theme.space3

        RowLayout {
            Layout.fillWidth: true
            RoIconButton {
                iconName: "go-previous"
                foregroundColor: root.foregroundColor
                accentColor: root.accentColor
                Accessible.name: qsTr("Çalma listesine dön")
                onClicked: root.backRequested()
            }
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 2
                Text { text: qsTr("Şarkı ekle"); color: root.foregroundColor; font.pixelSize: Theme.typeHero; font.bold: true }
                Text { text: root.playlistName; color: root.mutedColor; font.pixelSize: Theme.typeBody }
            }
            Rectangle {
                implicitWidth: selectionText.implicitWidth + 24
                implicitHeight: 36
                radius: 18
                color: Qt.rgba(root.accentColor.r, root.accentColor.g, root.accentColor.b, 0.16)
                Text {
                    id: selectionText
                    anchors.centerIn: parent
                    text: qsTr("%1 seçili").arg(root.selectedCount)
                    color: root.accentColor
                    font.pixelSize: Theme.typeCaption
                    font.bold: true
                }
            }
            RoButton {
                text: qsTr("Listeye ekle")
                iconName: "list-add"
                prominent: true
                enabled: root.selectedCount > 0
                foregroundColor: root.foregroundColor
                accentColor: root.accentColor
                onClicked: root.addSelected()
            }
        }

        Rectangle {
            Layout.fillWidth: true
            implicitHeight: 72
            radius: Theme.radiusLarge
            color: Qt.rgba(1, 1, 1, 0.05)
            border.width: 1
            border.color: Theme.divider
            RowLayout {
                anchors.fill: parent
                anchors.margins: Theme.space3
                spacing: Theme.space3
                Controls.TextField {
                    id: searchField
                    Layout.fillWidth: true
                    placeholderText: qsTr("Şarkı, sanatçı veya albüm ara…")
                    color: root.foregroundColor
                    placeholderTextColor: root.mutedColor
                    selectByMouse: true
                    onTextEdited: filterDelay.restart()
                    background: Rectangle {
                        implicitHeight: 44
                        radius: Theme.radiusMedium
                        color: Qt.rgba(1, 1, 1, 0.05)
                        border.width: searchField.activeFocus ? 2 : 1
                        border.color: searchField.activeFocus ? root.accentColor : Theme.divider
                    }
                    Timer { id: filterDelay; interval: 120; onTriggered: root.rebuildFilter() }
                }
                RoComboBox {
                    id: artistFilter
                    Layout.preferredWidth: 210
                    model: [qsTr("Tüm sanatçılar")].concat(root.uniqueValues("artist", ""))
                    foregroundColor: root.foregroundColor
                    mutedColor: root.mutedColor
                    accentColor: root.accentColor
                    Accessible.name: qsTr("Sanatçı filtresi")
                    onActivated: index => root.selectedArtist = index === 0 ? "" : currentText
                }
                RoComboBox {
                    id: albumFilter
                    Layout.preferredWidth: 210
                    model: [qsTr("Tüm albümler")].concat(root.uniqueValues("album", root.selectedArtist))
                    foregroundColor: root.foregroundColor
                    mutedColor: root.mutedColor
                    accentColor: root.accentColor
                    Accessible.name: qsTr("Albüm filtresi")
                    onActivated: index => root.selectedAlbum = index === 0 ? "" : currentText
                }
            }
        }

        Text {
            Layout.fillWidth: true
            text: qsTr("%1 parça gösteriliyor").arg(root.filteredTracks.length)
            color: root.mutedColor
            font.pixelSize: Theme.typeCaption
        }

        ListView {
            id: selectionList
            Layout.fillWidth: true
            Layout.fillHeight: true
            model: root.filteredTracks
            spacing: Theme.space2
            clip: true
            reuseItems: true
            Controls.ScrollBar.vertical: Controls.ScrollBar { }
            delegate: Rectangle {
                id: trackOption
                required property var modelData
                width: ListView.view.width
                height: 70
                radius: Theme.radiusMedium
                color: selectedBox.checked
                       ? Qt.rgba(root.accentColor.r, root.accentColor.g, root.accentColor.b, 0.14)
                       : (trackHover.hovered ? Theme.surfaceHover : Qt.rgba(1, 1, 1, 0.04))
                border.width: selectedBox.checked ? 1 : 0
                border.color: root.accentColor
                RowLayout {
                    id: optionLayout
                    anchors.fill: parent
                    anchors.margins: Theme.space2
                    spacing: Theme.space3
                    Controls.CheckBox {
                        id: selectedBox
                        checked: !!root.selectedIds[String(trackOption.modelData.recordingId)]
                        enabled: !trackOption.modelData.alreadyIncluded
                        Accessible.name: qsTr("%1 parçasını seç").arg(trackOption.modelData.title)
                        onToggled: root.toggleTrack(trackOption.modelData.recordingId, checked)
                    }
                    CoverArt {
                        Layout.preferredWidth: 52
                        Layout.preferredHeight: 52
                        source: trackOption.modelData.coverUrl
                        accentColor: root.accentColor
                        imageBudget: 160
                        radius: Theme.radiusSmall
                    }
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 2
                        Text { Layout.fillWidth: true; text: trackOption.modelData.title; color: trackOption.modelData.alreadyIncluded ? root.mutedColor : root.foregroundColor; font.pixelSize: Theme.typeBody; font.weight: Font.DemiBold; elide: Text.ElideRight }
                        Text { Layout.fillWidth: true; text: [trackOption.modelData.artist, trackOption.modelData.album].filter(value => value.length > 0).join("  ·  "); color: root.mutedColor; font.pixelSize: Theme.typeCaption; elide: Text.ElideRight }
                    }
                    Text {
                        visible: trackOption.modelData.alreadyIncluded
                        text: qsTr("Zaten listede")
                        color: root.mutedColor
                        font.pixelSize: Theme.typeCaption
                    }
                }
                HoverHandler { id: trackHover }
                TapHandler {
                    enabled: !trackOption.modelData.alreadyIncluded
                    onTapped: eventPoint => {
                        const checkboxEdge = optionLayout.x + selectedBox.x + selectedBox.width + Theme.space2
                        if (eventPoint.position.x > checkboxEdge)
                            root.toggleTrack(trackOption.modelData.recordingId, !selectedBox.checked)
                    }
                }
            }
            Text {
                anchors.centerIn: parent
                visible: selectionList.count === 0
                text: qsTr("Bu filtrelerle eşleşen parça bulunamadı.")
                color: root.mutedColor
                font.pixelSize: Theme.typeBody
            }
        }
    }
}
