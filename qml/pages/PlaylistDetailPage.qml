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
    required property string coverKey
    required property color foregroundColor
    required property color mutedColor
    required property color accentColor
    property var trackItems: []

    signal backRequested()
    signal coverRequested(real playlistId, string coverKey)
    signal addTracksRequested(real playlistId, string playlistName)

    function reload() {
        trackItems = libraryController.playlistTracks(playlistId)
    }

    function formatTime(milliseconds) {
        if (!isFinite(milliseconds) || milliseconds < 0)
            return "0:00"
        const seconds = Math.floor(milliseconds / 1000)
        return Math.floor(seconds / 60) + ":" + String(seconds % 60).padStart(2, "0")
    }

    Component.onCompleted: reload()
    Connections {
        target: root.libraryController
        function onCollectionsChanged() { root.reload() }
    }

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
                Accessible.name: qsTr("Çalma listelerine dön")
                onClicked: root.backRequested()
            }
            PlaylistCover {
                Layout.preferredWidth: 92
                Layout.preferredHeight: 92
                coverKey: root.coverKey
                cornerRadius: Theme.radiusMedium
            }
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 2
                Text {
                    Layout.fillWidth: true
                    text: root.playlistName
                    color: root.foregroundColor
                    font.pixelSize: Theme.typeHero
                    font.bold: true
                    elide: Text.ElideRight
                }
                Text {
                    text: qsTr("%1 parça").arg(root.trackItems.length)
                    color: root.mutedColor
                    font.pixelSize: Theme.typeBody
                }
            }
            RoButton {
                text: root.width < 980 ? "" : qsTr("Kapağı değiştir")
                iconName: "insert-image"
                quiet: true
                foregroundColor: root.foregroundColor
                accentColor: root.accentColor
                onClicked: root.coverRequested(root.playlistId, root.coverKey)
            }
            RoButton {
                text: root.width < 860 ? "" : qsTr("Şarkı ekle")
                iconName: "list-add"
                foregroundColor: root.foregroundColor
                accentColor: root.accentColor
                onClicked: root.addTracksRequested(root.playlistId, root.playlistName)
            }
            RoButton {
                text: root.width < 760 ? "" : qsTr("Karıştır")
                iconName: "media-playlist-shuffle"
                foregroundColor: root.foregroundColor
                accentColor: root.accentColor
                enabled: root.trackItems.length > 0
                onClicked: root.libraryController.shufflePlaylist(root.playlistId)
            }
            RoButton {
                text: qsTr("Baştan oynat")
                iconName: "media-playback-start"
                foregroundColor: root.foregroundColor
                accentColor: root.accentColor
                prominent: true
                enabled: root.trackItems.length > 0
                onClicked: root.libraryController.playPlaylist(root.playlistId)
            }
        }

        Rectangle {
            Layout.fillWidth: true
            implicitHeight: 38
            radius: Theme.radiusSmall
            color: Qt.rgba(1, 1, 1, 0.035)
            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 76
                anchors.rightMargin: 20
                Text { Layout.fillWidth: true; text: qsTr("PARÇA"); color: root.mutedColor; font.pixelSize: Theme.typeCaption; font.bold: true }
                Text { Layout.preferredWidth: 170; text: qsTr("ALBÜM"); color: root.mutedColor; font.pixelSize: Theme.typeCaption; font.bold: true }
                Item { Layout.preferredWidth: 150 }
            }
        }

        ListView {
            id: playlistList
            Layout.fillWidth: true
            Layout.fillHeight: true
            model: root.trackItems
            clip: true
            spacing: Theme.space2
            reuseItems: true
            Controls.ScrollBar.vertical: Controls.ScrollBar { }
            currentIndex: -1
            keyNavigationEnabled: true
            activeFocusOnTab: true
            Keys.onReturnPressed: event => {
                if (currentIndex >= 0) {
                    root.libraryController.playPlaylistTrack(
                        root.playlistId, root.trackItems[currentIndex].position)
                    event.accepted = true
                }
            }
            delegate: Rectangle {
                id: trackRow
                required property int index
                required property var modelData
                width: ListView.view.width
                height: 72
                radius: Theme.radiusMedium
                color: playlistList.currentIndex === index
                       ? Qt.rgba(root.accentColor.r, root.accentColor.g, root.accentColor.b, 0.14)
                       : (trackHover.hovered ? Qt.rgba(1, 1, 1, 0.09) : Qt.rgba(1, 1, 1, 0.045))

                RowLayout {
                    anchors.fill: parent
                    anchors.margins: Theme.space2
                    spacing: Theme.space3
                    CoverArt {
                        Layout.preferredWidth: 54
                        Layout.preferredHeight: 54
                        source: trackRow.modelData.coverUrl
                        accentColor: root.accentColor
                        imageBudget: 160
                        radius: Theme.radiusSmall
                    }
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 2
                        Text { Layout.fillWidth: true; text: trackRow.modelData.title; color: root.foregroundColor; font.pixelSize: Theme.typeBody; font.weight: Font.DemiBold; elide: Text.ElideRight }
                        Text { Layout.fillWidth: true; text: trackRow.modelData.artist; color: root.mutedColor; font.pixelSize: Theme.typeCaption; elide: Text.ElideRight }
                    }
                    Text {
                        Layout.preferredWidth: 170
                        text: trackRow.modelData.album
                        color: root.mutedColor
                        font.pixelSize: Theme.typeCaption
                        elide: Text.ElideRight
                    }
                    Text { text: root.formatTime(trackRow.modelData.durationMs); color: root.mutedColor; font.pixelSize: Theme.typeCaption }
                    RoIconButton {
                        iconName: trackRow.modelData.favorite ? "rating" : "rating-unrated"
                        diameter: 36
                        foregroundColor: trackRow.modelData.favorite ? root.accentColor : root.mutedColor
                        accentColor: root.accentColor
                        Accessible.name: trackRow.modelData.favorite ? qsTr("Favoriden çıkar") : qsTr("Favoriye ekle")
                        onClicked: root.libraryController.togglePlaylistTrackFavorite(
                            root.playlistId, trackRow.modelData.position)
                    }
                    RoIconButton {
                        iconName: "edit-delete"
                        diameter: 36
                        foregroundColor: root.mutedColor
                        accentColor: root.accentColor
                        Accessible.name: qsTr("Çalma listesinden kaldır")
                        onClicked: root.libraryController.removePlaylistTrack(
                            root.playlistId, trackRow.modelData.position)
                    }
                    RoIconButton {
                        iconName: "media-playback-start"
                        diameter: 38
                        prominent: true
                        foregroundColor: root.foregroundColor
                        accentColor: root.accentColor
                        Accessible.name: qsTr("Bu parçadan oynat")
                        onClicked: root.libraryController.playPlaylistTrack(
                            root.playlistId, trackRow.modelData.position)
                    }
                }
                HoverHandler { id: trackHover }
                TapHandler {
                    onTapped: playlistList.currentIndex = trackRow.index
                    onDoubleTapped: root.libraryController.playPlaylistTrack(
                        root.playlistId, trackRow.modelData.position)
                }
            }

            Text {
                anchors.centerIn: parent
                visible: playlistList.count === 0
                width: Math.min(430, parent.width - 40)
                text: qsTr("Bu çalma listesi henüz boş. Yukarıdaki Şarkı ekle düğmesiyle birden fazla parça seçebilirsin.")
                color: root.mutedColor
                font.pixelSize: Theme.typeBody
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.Wrap
            }
        }
    }
}
