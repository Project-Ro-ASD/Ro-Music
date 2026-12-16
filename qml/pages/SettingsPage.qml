// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.roasd.RoMusic
import "../components"

Item {
    id: root
    objectName: "settingsPage"
    required property var libraryController
    required property var player
    required property var appSettings
    required property var audioOutputs
    required property color foregroundColor
    required property color mutedColor
    required property color accentColor
    required property int animationMode
    required property int visualQuality

    signal addFolderRequested()
    signal exclusionRequested(real rootId)
    signal openFilesRequested()
    signal animationModeRequested(int mode)
    signal visualQualityRequested(int quality)

    Flickable {
        anchors.fill: parent
        contentWidth: width
        contentHeight: contentColumn.implicitHeight + Theme.space6 * 2
        clip: true
        boundsBehavior: Flickable.StopAtBounds

        ColumnLayout {
            id: contentColumn
            width: Math.min(parent.width - Theme.space6 * 2, 980)
            x: Math.round((parent.width - width) / 2)
            y: Theme.space6
            spacing: Theme.space5

            Text {
                text: qsTr("Ayarlar")
                color: root.foregroundColor
                font.pointSize: Theme.typeHero
                font.bold: true
            }

            Rectangle {
                Layout.fillWidth: true
                implicitHeight: appearanceColumn.implicitHeight + Theme.space5 * 2
                radius: Theme.radiusHero
                color: Theme.surfaceGlass
                ColumnLayout {
                    id: appearanceColumn
                    anchors.fill: parent
                    anchors.margins: Theme.space5
                    spacing: Theme.space3
                    Text { text: qsTr("Görünüm ve hareket"); color: root.foregroundColor; font.pointSize: Theme.typeTitle; font.bold: true }
                    Text {
                        Layout.fillWidth: true
                        text: qsTr("Eski veya düşük güçlü bilgisayarlarda Hafif görünümü ve Hareket kapalı seçeneğini kullanabilirsin.")
                        color: root.mutedColor
                        font.pointSize: Theme.typeBody
                        wrapMode: Text.Wrap
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: Theme.space3
                        Text { Layout.preferredWidth: 170; text: qsTr("Görsel kalite"); color: root.foregroundColor; font.pointSize: Theme.typeBody }
                        RoComboBox {
                            Layout.fillWidth: true
                            model: [qsTr("Sahne"), qsTr("Dengeli"), qsTr("Hafif")]
                            currentIndex: root.visualQuality
                            foregroundColor: root.foregroundColor
                            mutedColor: root.mutedColor
                            accentColor: root.accentColor
                            onActivated: index => root.visualQualityRequested(index)
                        }
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: Theme.space3
                        Text { Layout.preferredWidth: 170; text: qsTr("Animasyon düzeyi"); color: root.foregroundColor; font.pointSize: Theme.typeBody }
                        RoComboBox {
                            Layout.fillWidth: true
                            model: [qsTr("Tam hareket"), qsTr("Azaltılmış"), qsTr("Hareket kapalı")]
                            currentIndex: root.animationMode
                            foregroundColor: root.foregroundColor
                            mutedColor: root.mutedColor
                            accentColor: root.accentColor
                            onActivated: index => root.animationModeRequested(index)
                        }
                    }
                }
            }

            Rectangle {
                Layout.fillWidth: true
                implicitHeight: notificationsColumn.implicitHeight + Theme.space5 * 2
                radius: Theme.radiusHero
                color: Theme.surfaceGlass
                ColumnLayout {
                    id: notificationsColumn
                    anchors.fill: parent
                    anchors.margins: Theme.space5
                    spacing: Theme.space3
                    Text { text: qsTr("Bildirimler"); color: root.foregroundColor; font.pointSize: Theme.typeTitle; font.bold: true }
                    Text {
                        Layout.fillWidth: true
                        text: qsTr("Ro-Music varsayılan olarak bildirim göstermez. Açarsan yalnız pencere arka plandayken parça değişince bildirim gelir.")
                        color: root.mutedColor
                        font.pointSize: Theme.typeBody
                        wrapMode: Text.Wrap
                    }
                    Controls.Switch {
                        id: trackNotificationsSwitch
                        text: qsTr("Parça değişince bildirim göster")
                        checked: root.appSettings.trackNotificationsEnabled
                        onToggled: root.appSettings.trackNotificationsEnabled = checked
                    }
                }
            }

            Rectangle {
                Layout.fillWidth: true
                implicitHeight: libraryColumn.implicitHeight + Theme.space5 * 2
                radius: Theme.radiusHero
                color: Theme.surfaceGlass
                ColumnLayout {
                    id: libraryColumn
                    anchors.fill: parent
                    anchors.margins: Theme.space5
                    spacing: Theme.space3
                    RowLayout {
                        Layout.fillWidth: true
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 2
                            Text { text: qsTr("Müzik kütüphanesi"); color: root.foregroundColor; font.pointSize: Theme.typeTitle; font.bold: true }
                            Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: qsTr("Taranacak klasörleri ve hariç tutulan alt klasörleri burada yönet."); color: root.mutedColor; font.pointSize: Theme.typeBody }
                        }
                        Controls.BusyIndicator { running: root.libraryController.scanning; visible: running; Layout.preferredWidth: 30; Layout.preferredHeight: 30 }
                        RoButton {
                            text: qsTr("Yeniden tara")
                            iconName: "view-refresh"
                            foregroundColor: root.foregroundColor
                            accentColor: root.accentColor
                            enabled: root.libraryController.ready && !root.libraryController.scanning
                            onClicked: root.libraryController.rescan()
                        }
                        RoButton {
                            text: qsTr("Klasör ekle")
                            iconName: "folder-new"
                            prominent: true
                            foregroundColor: root.foregroundColor
                            accentColor: root.accentColor
                            onClicked: root.addFolderRequested()
                        }
                    }
                    Repeater {
                        model: root.libraryController.roots
                        delegate: Rectangle {
                            id: folderRow
                            required property var modelData
                            Layout.fillWidth: true
                            implicitHeight: 66
                            radius: Theme.radiusMedium
                            color: Qt.alpha(Theme.text, 0.045)
                            RowLayout {
                                anchors.fill: parent
                                anchors.margins: Theme.space3
                                spacing: Theme.space3
                                Controls.CheckBox {
                                    checked: folderRow.modelData.enabled
                                    Accessible.name: qsTr("Bu klasörü tara")
                                    onToggled: root.libraryController.setRootEnabled(folderRow.modelData.id, checked)
                                }
                                Kirigami.Icon { source: "folder-music-symbolic"; color: root.mutedColor; Layout.preferredWidth: 24; Layout.preferredHeight: 24 }
                                Text { Layout.fillWidth: true; text: folderRow.modelData.path; color: root.foregroundColor; font.pointSize: Theme.typeBody; elide: Text.ElideMiddle }
                                RoButton {
                                    text: qsTr("Alt klasörü hariç tut…")
                                    iconName: "folder-locked"
                                    quiet: true
                                    foregroundColor: root.mutedColor
                                    accentColor: root.accentColor
                                    Controls.ToolTip.visible: hovered
                                    Controls.ToolTip.text: qsTr("Seçeceğin alt klasör kütüphane taramasına katılmaz; dosyalar silinmez.")
                                    onClicked: root.exclusionRequested(folderRow.modelData.id)
                                }
                            }
                        }
                    }
                    Text {
                        visible: root.libraryController.roots.length === 0
                        text: qsTr("Henüz müzik klasörü eklenmedi.")
                        color: root.mutedColor
                        font.pointSize: Theme.typeBody
                    }
                }
            }

            Rectangle {
                Layout.fillWidth: true
                implicitHeight: audioColumn.implicitHeight + Theme.space5 * 2
                radius: Theme.radiusHero
                color: Theme.surfaceGlass
                ColumnLayout {
                    id: audioColumn
                    anchors.fill: parent
                    anchors.margins: Theme.space5
                    spacing: Theme.space3
                    RowLayout {
                        Layout.fillWidth: true
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 2
                            Text {
                                text: qsTr("Ses çıkışı, ses düzeyi ve tanı")
                                color: root.foregroundColor
                                font.pointSize: Theme.typeTitle
                                font.bold: true
                            }
                            Text {
                                Layout.fillWidth: true
                                text: qsTr("PipeWire çıkışını seç, ReplayGain/R128 ses düzeyi dengelemesini yönet ve gerçek ses zincirini gör.")
                                color: root.mutedColor
                                font.pointSize: Theme.typeBody
                                wrapMode: Text.Wrap
                            }
                        }
                        RoButton {
                            text: qsTr("Yenile")
                            iconName: "view-refresh"
                            quiet: true
                            foregroundColor: root.mutedColor
                            accentColor: root.accentColor
                            onClicked: root.audioOutputs.refresh()
                        }
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: Theme.space3
                        Text {
                            Layout.preferredWidth: 170
                            text: qsTr("Çıkış aygıtı")
                            color: root.foregroundColor
                            font.pointSize: Theme.typeBody
                        }
                        RoComboBox {
                            Layout.fillWidth: true
                            model: root.audioOutputs.devices
                            textRole: "name"
                            currentIndex: root.audioOutputs.selectedDeviceIndex
                            foregroundColor: root.foregroundColor
                            mutedColor: root.mutedColor
                            accentColor: root.accentColor
                            onActivated: index => root.audioOutputs.selectDevice(
                                root.audioOutputs.devices[index]["id"])
                        }
                    }
                    Text {
                        Layout.fillWidth: true
                        visible: root.audioOutputs.statusMessage.length > 0
                        text: root.audioOutputs.statusMessage
                        color: root.audioOutputs.selectedDeviceAvailable ? root.accentColor : Theme.danger
                        font.pointSize: Theme.typeCaption
                        wrapMode: Text.Wrap
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: Theme.space3
                        Text {
                            Layout.preferredWidth: 170
                            text: qsTr("Ses düzeyi dengeleme")
                            color: root.foregroundColor
                            font.pointSize: Theme.typeBody
                        }
                        RoComboBox {
                            Layout.fillWidth: true
                            enabled: root.player.replayGainAvailable
                            model: [qsTr("Kapalı"), qsTr("Parça"), qsTr("Albüm")]
                            currentIndex: root.player.replayGainMode
                            foregroundColor: root.foregroundColor
                            mutedColor: root.mutedColor
                            accentColor: root.accentColor
                            onActivated: index => root.player.setReplayGainMode(index)
                        }
                    }
                    Text {
                        Layout.fillWidth: true
                        text: qsTr("Parça modu her şarkıyı benzer algılanan düzeye getirir. Albüm modu, albüm içindeki bilinçli ses farklarını korur. Etiketsiz dosyalar değiştirilmez.")
                        color: root.mutedColor
                        font.pointSize: Theme.typeCaption
                        wrapMode: Text.Wrap
                    }
                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: crossfadeColumn.implicitHeight + Theme.space4 * 2
                        radius: Theme.radiusMedium
                        color: Qt.alpha(Theme.text, 0.045)

                        ColumnLayout {
                            id: crossfadeColumn
                            anchors.fill: parent
                            anchors.margins: Theme.space4
                            spacing: Theme.space3

                            Text {
                                text: qsTr("Çapraz geçiş")
                                color: root.foregroundColor
                                font.pointSize: Theme.typeSubtitle
                                font.bold: true
                            }
                            Text {
                                Layout.fillWidth: true
                                text: qsTr("Bir parça azalırken sonraki parçayı aynı anda yükseltir. Otomatik mod doğal parça sonunda, manuel mod parça seçimi ve Sonraki/Önceki eyleminde çalışır.")
                                color: root.mutedColor
                                font.pointSize: Theme.typeCaption
                                wrapMode: Text.Wrap
                            }
                            RowLayout {
                                Layout.fillWidth: true
                                spacing: Theme.space3
                                Text {
                                    Layout.preferredWidth: 170
                                    text: qsTr("Çalışma biçimi")
                                    color: root.foregroundColor
                                    font.pointSize: Theme.typeBody
                                }
                                RoComboBox {
                                    Layout.fillWidth: true
                                    enabled: root.player.crossfadeAvailable
                                    model: [qsTr("Kapalı"), qsTr("Yalnız otomatik"),
                                            qsTr("Yalnız manuel"), qsTr("Manuel + otomatik")]
                                    currentIndex: root.player.crossfadeMode
                                    foregroundColor: root.foregroundColor
                                    mutedColor: root.mutedColor
                                    accentColor: root.accentColor
                                    onActivated: index => root.player.setCrossfadeMode(index)
                                }
                            }
                            RowLayout {
                                Layout.fillWidth: true
                                spacing: Theme.space3
                                Text {
                                    Layout.preferredWidth: 170
                                    text: qsTr("Geçiş süresi")
                                    color: root.foregroundColor
                                    font.pointSize: Theme.typeBody
                                }
                                Controls.Slider {
                                    Layout.fillWidth: true
                                    enabled: root.player.crossfadeAvailable
                                             && root.player.crossfadeMode !== 0
                                    from: 1
                                    to: 12
                                    stepSize: 1
                                    value: root.player.crossfadeDurationSeconds
                                    Accessible.name: qsTr("Çapraz geçiş süresi")
                                    onMoved: root.player.setCrossfadeDurationSeconds(
                                        Math.round(value))
                                }
                                Text {
                                    Layout.preferredWidth: 76
                                    horizontalAlignment: Text.AlignRight
                                    text: qsTr("%1 saniye").arg(
                                        root.player.crossfadeDurationSeconds)
                                    color: root.player.crossfadeActive
                                           ? root.accentColor : root.foregroundColor
                                    font.pointSize: Theme.typeBody
                                }
                            }
                        }
                    }
                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: equalizerColumn.implicitHeight + Theme.space4 * 2
                        radius: Theme.radiusMedium
                        color: Qt.alpha(Theme.text, 0.045)

                        ColumnLayout {
                            id: equalizerColumn
                            anchors.fill: parent
                            anchors.margins: Theme.space4
                            spacing: Theme.space3

                            RowLayout {
                                Layout.fillWidth: true
                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 2
                                    Text {
                                        text: qsTr("10 bant equalizer")
                                        color: root.foregroundColor
                                        font.pointSize: Theme.typeSubtitle
                                        font.bold: true
                                    }
                                    Text {
                                        Layout.fillWidth: true
                                        text: qsTr("Frekans bölgelerini ayarla; pozitif kazançta taşmayı azaltmak için ön kazanç otomatik düşürülür.")
                                        color: root.mutedColor
                                        font.pointSize: Theme.typeCaption
                                        wrapMode: Text.Wrap
                                    }
                                }
                                Controls.Switch {
                                    enabled: root.player.equalizerAvailable
                                    checked: root.player.equalizerEnabled
                                    text: checked ? qsTr("Açık") : qsTr("Kapalı")
                                    onToggled: root.player.setEqualizerEnabled(checked)
                                }
                            }

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: Theme.space3
                                Text {
                                    Layout.preferredWidth: 170
                                    text: qsTr("Equalizer profili")
                                    color: root.foregroundColor
                                    font.pointSize: Theme.typeBody
                                }
                                RoComboBox {
                                    Layout.fillWidth: true
                                    enabled: root.player.equalizerAvailable
                                    model: [qsTr("Düz"), qsTr("Bas güçlendirme"),
                                            qsTr("Tiz güçlendirme"), qsTr("Vokal"),
                                            qsTr("Rock"), qsTr("Elektronik"),
                                            qsTr("Klasik"), qsTr("Özel")]
                                    currentIndex: root.player.equalizerPreset
                                    foregroundColor: root.foregroundColor
                                    mutedColor: root.mutedColor
                                    accentColor: root.accentColor
                                    onActivated: index => root.player.setEqualizerPreset(index)
                                }
                            }

                            RowLayout {
                                Layout.fillWidth: true
                                Layout.preferredHeight: 210
                                spacing: Theme.space1

                                Repeater {
                                    model: ["29", "59", "119", "237", "474",
                                            "947", "1.9k", "3.8k", "7.5k", "15k"]
                                    delegate: ColumnLayout {
                                        id: bandColumn
                                        required property int index
                                        required property string modelData
                                        Layout.fillWidth: true
                                        Layout.preferredWidth: 56
                                        spacing: Theme.space1

                                        Text {
                                            Layout.alignment: Qt.AlignHCenter
                                            text: root.player.equalizerBandGains[bandColumn.index].toFixed(1)
                                                  + qsTr(" dB")
                                            color: root.foregroundColor
                                            font.pointSize: Theme.typeCaption
                                        }
                                        Controls.Slider {
                                            id: bandSlider
                                            Layout.alignment: Qt.AlignHCenter
                                            Layout.fillHeight: true
                                            Layout.preferredWidth: 42
                                            orientation: Qt.Vertical
                                            enabled: root.player.equalizerAvailable
                                                     && root.player.equalizerEnabled
                                            from: -12
                                            to: 12
                                            stepSize: 0.5
                                            value: root.player.equalizerBandGains[bandColumn.index]
                                            Accessible.name: qsTr("%1 Hz bandı").arg(bandColumn.modelData)
                                            onMoved: root.player.setEqualizerBandGain(
                                                bandColumn.index, value)
                                        }
                                        Text {
                                            Layout.alignment: Qt.AlignHCenter
                                            text: bandColumn.modelData + qsTr(" Hz")
                                            color: root.mutedColor
                                            font.pointSize: Theme.typeCaption
                                        }
                                    }
                                }
                            }
                        }
                    }
                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: diagnosticColumn.implicitHeight + Theme.space4 * 2
                        radius: Theme.radiusMedium
                        color: Qt.alpha(Theme.text, 0.045)
                        ColumnLayout {
                            id: diagnosticColumn
                            anchors.fill: parent
                            anchors.margins: Theme.space4
                            spacing: Theme.space2
                            Text {
                                text: qsTr("Kaynak ve çözücü")
                                color: root.mutedColor
                                font.pointSize: Theme.typeCaption
                            }
                            Text {
                                Layout.fillWidth: true
                                text: root.player.sourceAudioDescription
                                color: root.foregroundColor
                                font.pointSize: Theme.typeBody
                                wrapMode: Text.Wrap
                            }
                            Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: Theme.divider }
                            Text {
                                text: qsTr("ReplayGain / R128")
                                color: root.mutedColor
                                font.pointSize: Theme.typeCaption
                            }
                            Text {
                                Layout.fillWidth: true
                                text: root.player.replayGainDescription
                                color: root.foregroundColor
                                font.pointSize: Theme.typeBody
                                wrapMode: Text.Wrap
                            }
                            Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: Theme.divider }
                            Text {
                                text: qsTr("Equalizer")
                                color: root.mutedColor
                                font.pointSize: Theme.typeCaption
                            }
                            Text {
                                Layout.fillWidth: true
                                text: root.player.equalizerDescription
                                color: root.foregroundColor
                                font.pointSize: Theme.typeBody
                                wrapMode: Text.Wrap
                            }
                            Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: Theme.divider }
                            Text {
                                text: qsTr("İşlenen PipeWire çıkışı")
                                color: root.mutedColor
                                font.pointSize: Theme.typeCaption
                            }
                            Text {
                                Layout.fillWidth: true
                                text: root.player.outputAudioDescription
                                color: root.foregroundColor
                                font.pointSize: Theme.typeBody
                                wrapMode: Text.Wrap
                            }
                            Text {
                                Layout.fillWidth: true
                                visible: root.player.audioDiagnosticError.length > 0
                                text: root.player.audioDiagnosticError
                                color: Theme.danger
                                font.pointSize: Theme.typeCaption
                                wrapMode: Text.Wrap
                            }
                        }
                    }
                }
            }

            Rectangle {
                Layout.fillWidth: true
                implicitHeight: fileColumn.implicitHeight + Theme.space5 * 2
                radius: Theme.radiusHero
                color: Theme.surfaceGlass
                ColumnLayout {
                    id: fileColumn
                    anchors.fill: parent
                    anchors.margins: Theme.space5
                    spacing: Theme.space3
                    Text { text: qsTr("Tek seferlik dosyalar"); color: root.foregroundColor; font.pointSize: Theme.typeTitle; font.bold: true }
                    Text {
                        Layout.fillWidth: true
                        text: qsTr("Kütüphaneye klasör eklemeden bir veya birden fazla ses dosyasını kuyruğa aç.")
                        color: root.mutedColor
                        font.pointSize: Theme.typeBody
                        wrapMode: Text.Wrap
                    }
                    RoButton {
                        text: qsTr("Müzik dosyası aç…")
                        iconName: "document-open"
                        prominent: true
                        foregroundColor: root.foregroundColor
                        accentColor: root.accentColor
                        onClicked: root.openFilesRequested()
                    }
                }
            }
            Item { Layout.preferredHeight: Theme.space6 }
        }
        Controls.ScrollBar.vertical: Controls.ScrollBar { }
    }
}
