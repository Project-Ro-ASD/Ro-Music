// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Basic as Controls
import QtQuick.Layouts
import org.roasd.RoMusic
import "../components"

Controls.Dialog {
    id: root
    required property var libraryController
    required property color foregroundColor
    required property color mutedColor
    required property color accentColor
    property real recordingId: -1
    property string currentTitle: ""
    property string currentArtist: ""
    property string currentAlbum: ""
    property real currentDurationMs: 0

    modal: true
    focus: true
    width: Math.min(760, parent ? parent.width - 48 : 760)
    height: Math.min(680, parent ? parent.height - 48 : 680)
    x: parent ? Math.round((parent.width - width) / 2) : 0
    y: parent ? Math.round((parent.height - height) / 2) : 0
    title: qsTr("MusicBrainz metadata önerileri")
    closePolicy: Controls.Popup.CloseOnEscape
    standardButtons: Controls.Dialog.NoButton

    function durationText(differenceMs) {
        if (differenceMs < 0)
            return qsTr("Süre karşılaştırılamadı")
        if (differenceMs < 1000)
            return qsTr("Süre farkı 1 saniyeden az")
        return qsTr("Süre farkı: %1 sn").arg(Math.round(differenceMs / 1000))
    }

    onOpened: {
        queryTitle.text = root.currentTitle
        queryArtist.text = root.currentArtist
        root.libraryController.searchMetadata(root.recordingId, false)
    }
    onClosed: {
        if (root.libraryController.metadataSearching)
            root.libraryController.cancelMetadataSearch()
    }

    background: Rectangle {
        radius: Theme.radiusLarge
        color: "#20232c"
        border.width: 1
        border.color: Theme.divider
    }

    contentItem: ColumnLayout {
        spacing: Theme.space3

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 112
            radius: Theme.radiusMedium
            color: Qt.rgba(1, 1, 1, 0.055)
            border.width: 1
            border.color: Theme.divider

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: Theme.space3
                spacing: Theme.space1
                Text {
                    Layout.fillWidth: true
                    text: qsTr("Uygulamada şu anda görünen metadata")
                    color: root.mutedColor
                    font.pixelSize: Theme.typeCaption
                }
                Text {
                    Layout.fillWidth: true
                    text: root.currentTitle
                    color: root.foregroundColor
                    font.pixelSize: Theme.typeSubtitle
                    font.bold: true
                    elide: Text.ElideRight
                }
                Text {
                    Layout.fillWidth: true
                    text: [root.currentArtist, root.currentAlbum]
                          .filter(value => value.length > 0).join("  ·  ")
                    color: root.mutedColor
                    font.pixelSize: Theme.typeBody
                    elide: Text.ElideRight
                }
            }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 108
            radius: Theme.radiusMedium
            color: Qt.rgba(1, 1, 1, 0.04)
            border.width: 1
            border.color: Theme.divider

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: Theme.space2
                spacing: Theme.space1
                Text {
                    Layout.fillWidth: true
                    text: qsTr("Arama bilgilerini gerektiğinde düzeltebilirsin")
                    color: root.mutedColor
                    font.pixelSize: Theme.typeCaption
                }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: Theme.space2
                    Controls.TextField {
                        id: queryTitle
                        Layout.fillWidth: true
                        placeholderText: qsTr("Arama başlığı")
                        color: root.foregroundColor
                        placeholderTextColor: root.mutedColor
                        selectByMouse: true
                        background: Rectangle {
                            radius: Theme.radiusSmall
                            color: Qt.rgba(1, 1, 1, 0.06)
                            border.width: queryTitle.activeFocus ? 2 : 1
                            border.color: queryTitle.activeFocus
                                          ? root.accentColor : Theme.divider
                        }
                    }
                    Controls.TextField {
                        id: queryArtist
                        Layout.fillWidth: true
                        placeholderText: qsTr("Arama sanatçısı")
                        color: root.foregroundColor
                        placeholderTextColor: root.mutedColor
                        selectByMouse: true
                        background: Rectangle {
                            radius: Theme.radiusSmall
                            color: Qt.rgba(1, 1, 1, 0.06)
                            border.width: queryArtist.activeFocus ? 2 : 1
                            border.color: queryArtist.activeFocus
                                          ? root.accentColor : Theme.divider
                        }
                    }
                    RoButton {
                        text: qsTr("Bu bilgilerle ara")
                        iconName: "edit-find"
                        prominent: true
                        enabled: queryTitle.text.trim().length > 0
                                 && !root.libraryController.metadataSearching
                        foregroundColor: root.foregroundColor
                        accentColor: root.accentColor
                        onClicked: root.libraryController.searchMetadataWithTerms(
                            root.recordingId, queryTitle.text, queryArtist.text)
                    }
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Text {
                Layout.fillWidth: true
                text: root.libraryController.metadataStatusMessage
                color: root.mutedColor
                font.pixelSize: Theme.typeCaption
                wrapMode: Text.Wrap
            }
            Controls.BusyIndicator {
                Layout.preferredWidth: 28
                Layout.preferredHeight: 28
                running: root.libraryController.metadataSearching
                visible: running
            }
            RoButton {
                visible: root.libraryController.metadataSearching
                text: qsTr("İptal")
                quiet: true
                foregroundColor: root.foregroundColor
                accentColor: root.accentColor
                onClicked: root.libraryController.cancelMetadataSearch()
            }
            RoButton {
                visible: !root.libraryController.metadataSearching
                text: qsTr("Yenile")
                iconName: "view-refresh"
                quiet: true
                foregroundColor: root.foregroundColor
                accentColor: root.accentColor
                onClicked: root.libraryController.searchMetadata(root.recordingId, true)
            }
        }

        ListView {
            id: suggestionList
            Layout.fillWidth: true
            Layout.fillHeight: true
            model: root.libraryController.metadataSuggestions
            spacing: Theme.space2
            reuseItems: true
            clip: true
            Controls.ScrollBar.vertical: Controls.ScrollBar { }

            delegate: Rectangle {
                id: suggestionCard
                required property int index
                required property var modelData
                width: ListView.view.width
                height: 166
                radius: Theme.radiusMedium
                color: suggestionCard.modelData.selected
                       ? Qt.rgba(root.accentColor.r, root.accentColor.g,
                                 root.accentColor.b, 0.16)
                       : Qt.rgba(1, 1, 1, 0.05)
                border.width: suggestionCard.modelData.selected ? 2 : 1
                border.color: suggestionCard.modelData.selected
                              ? root.accentColor : Theme.divider

                RowLayout {
                    anchors.fill: parent
                    anchors.margins: Theme.space3
                    spacing: Theme.space3

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: Theme.space1
                        Text {
                            Layout.fillWidth: true
                            text: suggestionCard.modelData.title
                            color: root.foregroundColor
                            font.pixelSize: Theme.typeSubtitle
                            font.bold: true
                            elide: Text.ElideRight
                        }
                        Text {
                            Layout.fillWidth: true
                            text: suggestionCard.modelData.artist || qsTr("Sanatçı belirtilmemiş")
                            color: root.foregroundColor
                            font.pixelSize: Theme.typeBody
                            elide: Text.ElideRight
                        }
                        Text {
                            Layout.fillWidth: true
                            text: suggestionCard.modelData.album || qsTr("Albüm belirtilmemiş")
                            color: root.mutedColor
                            font.pixelSize: Theme.typeCaption
                            elide: Text.ElideRight
                        }
                        Text {
                            Layout.fillWidth: true
                            visible: suggestionCard.modelData.versionInfo.length > 0
                            text: suggestionCard.modelData.versionInfo
                            color: root.mutedColor
                            font.pixelSize: Theme.typeCaption
                            elide: Text.ElideRight
                        }
                        Text {
                            Layout.fillWidth: true
                            text: qsTr("Ro-Music güveni: %1/100 (%2)  ·  MusicBrainz: %3/100  ·  %4")
                                  .arg(suggestionCard.modelData.localScore)
                                  .arg(suggestionCard.modelData.confidenceLabel)
                                  .arg(suggestionCard.modelData.providerScore)
                                  .arg(root.durationText(
                                           suggestionCard.modelData.durationDifferenceMs))
                            color: suggestionCard.modelData.localScore >= 80
                                   ? root.accentColor : root.mutedColor
                            font.pixelSize: Theme.typeCaption
                            elide: Text.ElideRight
                        }
                    }

                    RoButton {
                        text: suggestionCard.modelData.selected
                              ? qsTr("Kullanılıyor") : qsTr("Bu öneriyi kullan")
                        iconName: suggestionCard.modelData.selected
                                  ? "dialog-ok-apply" : "document-save"
                        enabled: !suggestionCard.modelData.selected
                                 && !root.libraryController.metadataSearching
                        prominent: !suggestionCard.modelData.selected
                        foregroundColor: root.foregroundColor
                        accentColor: root.accentColor
                        onClicked: {
                            if (root.libraryController.acceptMetadataSuggestion(
                                    suggestionCard.index))
                                root.close()
                        }
                    }
                }
            }

            Text {
                anchors.centerIn: parent
                width: Math.min(420, parent.width - 32)
                visible: suggestionList.count === 0
                         && !root.libraryController.metadataSearching
                text: qsTr("Bu parça için gösterilecek MusicBrainz önerisi yok.")
                color: root.mutedColor
                font.pixelSize: Theme.typeBody
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.Wrap
            }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 1
            color: Theme.divider
        }

        RowLayout {
            Layout.fillWidth: true
            Text {
                Layout.fillWidth: true
                text: qsTr("Kaynak: MusicBrainz. Müzik dosyan ve etiketlerin değiştirilmez.")
                color: root.mutedColor
                font.pixelSize: Theme.typeCaption
                wrapMode: Text.Wrap
            }
            RoButton {
                text: qsTr("Yerel etikete dön")
                iconName: "edit-undo"
                quiet: true
                foregroundColor: root.foregroundColor
                accentColor: root.accentColor
                onClicked: {
                    if (root.libraryController.clearMetadataSelection(root.recordingId)) {
                        root.close()
                    }
                }
            }
            RoButton {
                text: qsTr("Kapat")
                foregroundColor: root.foregroundColor
                accentColor: root.accentColor
                onClicked: root.close()
            }
        }
    }
}
