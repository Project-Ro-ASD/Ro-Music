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
    required property string collectionKind
    required property string collectionName
    required property color foregroundColor
    required property color mutedColor
    required property color accentColor
    property var trackItems: []

    signal backRequested()

    function kindLabel() {
        return collectionKind === "artist" ? qsTr("SANATÇI")
             : collectionKind === "album" ? qsTr("ALBÜM") : qsTr("TÜR")
    }

    function formatTime(milliseconds) {
        const seconds = Math.max(0, Math.floor(milliseconds / 1000))
        return Math.floor(seconds / 60) + ":" + String(seconds % 60).padStart(2, "0")
    }

    Component.onCompleted: trackItems = libraryController.collectionTracks(collectionKind, collectionName)

    Connections {
        target: root.libraryController
        function onCollectionsChanged() {
            root.trackItems = root.libraryController.collectionTracks(root.collectionKind,
                                                                       root.collectionName)
        }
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
                Accessible.name: qsTr("Kütüphaneye dön")
                onClicked: root.backRequested()
            }
            CollectionArtwork {
                Layout.preferredWidth: 82
                Layout.preferredHeight: 82
                kind: root.collectionKind
                name: root.collectionName
                accentColor: root.accentColor
                cornerRadius: Theme.radiusLarge
            }
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 2
                Text {
                    text: root.kindLabel()
                    color: root.accentColor
                    font.pixelSize: Theme.typeCaption
                    font.bold: true
                    font.letterSpacing: 1.2
                }
                Text {
                    Layout.fillWidth: true
                    text: root.collectionName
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
                text: qsTr("Tümünü oynat")
                iconName: "media-playback-start"
                prominent: true
                enabled: root.trackItems.length > 0
                foregroundColor: root.foregroundColor
                accentColor: root.accentColor
                onClicked: root.libraryController.playCollection(root.collectionKind, root.collectionName)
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
                Text { Layout.preferredWidth: 190; text: qsTr("ALBÜM"); color: root.mutedColor; font.pixelSize: Theme.typeCaption; font.bold: true }
                Item { Layout.preferredWidth: 96 }
            }
        }

        ListView {
            id: trackList
            Layout.fillWidth: true
            Layout.fillHeight: true
            model: root.trackItems
            spacing: Theme.space2
            clip: true
            reuseItems: true
            currentIndex: -1
            activeFocusOnTab: true
            Controls.ScrollBar.vertical: Controls.ScrollBar { }
            Keys.onReturnPressed: event => {
                if (currentIndex >= 0) {
                    const track = root.trackItems[currentIndex]
                    root.libraryController.playCollectionRecording(
                        root.collectionKind, root.collectionName, track.recordingId)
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
                color: trackList.currentIndex === index
                       ? Qt.rgba(root.accentColor.r, root.accentColor.g, root.accentColor.b, 0.15)
                       : (trackHover.hovered ? Theme.surfaceHover : Qt.rgba(1, 1, 1, 0.045))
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
                    Text { Layout.preferredWidth: 190; text: trackRow.modelData.album; color: root.mutedColor; font.pixelSize: Theme.typeCaption; elide: Text.ElideRight }
                    Text { text: root.formatTime(trackRow.modelData.durationMs); color: root.mutedColor; font.pixelSize: Theme.typeCaption }
                    RoIconButton {
                        iconName: "media-playback-start"
                        diameter: 38
                        prominent: true
                        foregroundColor: root.foregroundColor
                        accentColor: root.accentColor
                        Accessible.name: qsTr("Bu parçadan oynat")
                        onClicked: root.libraryController.playCollectionRecording(
                            root.collectionKind, root.collectionName, trackRow.modelData.recordingId)
                    }
                }
                HoverHandler { id: trackHover }
                TapHandler {
                    onTapped: trackList.currentIndex = trackRow.index
                    onDoubleTapped: root.libraryController.playCollectionRecording(
                        root.collectionKind, root.collectionName, trackRow.modelData.recordingId)
                }
            }
        }
    }
}
