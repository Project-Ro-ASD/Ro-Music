// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.roasd.RoMusic

Rectangle {
    id: root
    required property var player
    required property var queueModel
    required property color foregroundColor
    required property color mutedColor
    required property color accentColor
    required property bool open
    property int motionDuration: 180
    property real resizeStartWidth: width
    property bool reordering: false

    signal closeRequested()
    signal saveRequested()
    signal resizeRequested(real width)
    signal resizeFinished()
    signal collapseRequested()

    width: 356
    radius: Theme.radiusLarge
    // Popup-like surface: View set background, no border or hand-drawn shadow (Ro-Theme 04).
    Kirigami.Theme.colorSet: Kirigami.Theme.View
    Kirigami.Theme.inherit: false
    color: Kirigami.Theme.backgroundColor

    Rectangle {
        anchors.left: parent.left
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        width: 10
        z: 5
        color: queueResize.active ? Qt.alpha(root.accentColor, 0.24) : "transparent"
        HoverHandler { cursorShape: Qt.SizeHorCursor }
        DragHandler {
            id: queueResize
            target: null
            xAxis.enabled: true
            yAxis.enabled: false
            onActiveChanged: {
                if (active) {
                    root.resizeStartWidth = root.width
                } else if (root.resizeStartWidth - activeTranslation.x < 240) {
                    root.collapseRequested()
                } else {
                    root.resizeFinished()
                }
            }
            onActiveTranslationChanged: root.resizeRequested(
                Math.max(220, Math.min(620, root.resizeStartWidth - activeTranslation.x)))
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: Theme.space4
        spacing: Theme.space3

        RowLayout {
            Layout.fillWidth: true
            Text {
                Layout.fillWidth: true
                text: qsTr("Kuyruk")
                color: root.foregroundColor
                font.pointSize: Theme.typeTitle
                font.bold: true
            }
            RoIconButton {
                iconName: "document-save"
                diameter: 38
                foregroundColor: root.foregroundColor
                accentColor: root.accentColor
                enabled: root.queueModel.count > 0
                Accessible.name: qsTr("Kuyruğu çalma listesi olarak kaydet")
                Controls.ToolTip.visible: hovered
                Controls.ToolTip.text: Accessible.name
                onClicked: root.saveRequested()
            }
            RoIconButton {
                iconName: "edit-clear-all"
                diameter: 38
                foregroundColor: root.foregroundColor
                accentColor: root.accentColor
                enabled: root.queueModel.currentIndex + 1 < root.queueModel.count
                Accessible.name: qsTr("Çalan parçadan sonrakileri temizle")
                Controls.ToolTip.visible: hovered
                Controls.ToolTip.text: Accessible.name
                onClicked: root.player.clearQueue()
            }
            RoIconButton {
                iconName: "window-close"
                diameter: 38
                foregroundColor: root.foregroundColor
                accentColor: root.accentColor
                Accessible.name: qsTr("Kuyruğu kapat")
                onClicked: root.closeRequested()
            }
        }

        Text {
            Layout.fillWidth: true
            text: qsTr("Temizleme işlemi çalan parçayı korur; yalnızca sonraki parçaları kaldırır.")
            color: root.mutedColor
            font.pointSize: Theme.typeCaption
            wrapMode: Text.Wrap
        }

        ListView {
            id: queueList
            Layout.fillWidth: true
            Layout.fillHeight: true
            model: root.open || root.opacity > 0 ? root.queueModel : null
            spacing: Theme.space2
            clip: true
            reuseItems: true
            interactive: !root.reordering
            Controls.ScrollBar.vertical: Controls.ScrollBar { }
            activeFocusOnTab: true
            Component.onCompleted: currentIndex = root.queueModel.currentIndex
            Connections {
                target: root.queueModel
                enabled: root.open
                function onCurrentIndexChanged() {
                    queueList.currentIndex = root.queueModel.currentIndex
                    if (queueList.currentIndex >= 0)
                        queueList.positionViewAtIndex(queueList.currentIndex, ListView.Contain)
                }
            }
            Keys.onReturnPressed: event => {
                if (currentIndex >= 0) {
                    root.player.playIndex(currentIndex)
                    event.accepted = true
                }
            }
            delegate: Rectangle {
                id: queueRow
                required property int index
                required property string title
                required property string artist
                required property url coverUrl
                required property bool isCurrent
                property int dragStartIndex: -1
                property real dragDistance: 0
                width: ListView.view.width
                height: 68
                z: dragStartIndex >= 0 ? 2 : 0
                radius: Theme.radiusMedium
                color: isCurrent
                       ? Qt.alpha(root.accentColor, 0.15)
                       : (rowHover.hovered ? Qt.alpha(Theme.text, 0.085) : Qt.alpha(Theme.text, 0.04))

                transform: Translate { y: queueRow.dragDistance }

                RowLayout {
                    anchors.fill: parent
                    anchors.margins: Theme.space2
                    spacing: Theme.space2
                    Item {
                        id: reorderHandle
                        Layout.preferredWidth: 30
                        Layout.preferredHeight: 42
                        activeFocusOnTab: true
                        Accessible.role: Accessible.Button
                        Accessible.name: qsTr("Sürükleyerek sırala")

                        Kirigami.Icon {
                            anchors.centerIn: parent
                            width: 20
                            height: 20
                            source: "transform-move"
                            color: reorderDrag.active || reorderHover.hovered
                                   ? root.accentColor : root.mutedColor
                        }
                        HoverHandler {
                            id: reorderHover
                            cursorShape: Qt.OpenHandCursor
                        }
                        DragHandler {
                            id: reorderDrag
                            target: null
                            xAxis.enabled: false
                            yAxis.enabled: true
                            onActiveTranslationChanged: queueRow.dragDistance = activeTranslation.y
                            onActiveChanged: {
                                if (active) {
                                    queueRow.dragStartIndex = queueRow.index
                                    queueRow.dragDistance = 0
                                    root.reordering = true
                                    return
                                }
                                if (queueRow.dragStartIndex < 0)
                                    return
                                const rowExtent = queueRow.height + queueList.spacing
                                const center = queueRow.y + queueRow.height / 2 + queueRow.dragDistance
                                const targetIndex = Math.max(0, Math.min(root.queueModel.count - 1,
                                                                         Math.floor(center / rowExtent)))
                                const sourceIndex = queueRow.dragStartIndex
                                queueRow.dragStartIndex = -1
                                queueRow.dragDistance = 0
                                root.reordering = false
                                if (targetIndex !== sourceIndex)
                                    root.player.moveQueueIndex(sourceIndex, targetIndex)
                            }
                        }
                        Keys.onUpPressed: event => {
                            if (queueRow.index > 0) {
                                root.player.moveQueueIndex(queueRow.index, queueRow.index - 1)
                                event.accepted = true
                            }
                        }
                        Keys.onDownPressed: event => {
                            if (queueRow.index + 1 < root.queueModel.count) {
                                root.player.moveQueueIndex(queueRow.index, queueRow.index + 1)
                                event.accepted = true
                            }
                        }
                    }
                    CoverArt {
                        Layout.preferredWidth: 50
                        Layout.preferredHeight: 50
                        source: queueRow.coverUrl
                        accentColor: root.accentColor
                        imageBudget: 128
                        radius: Theme.radiusSmall
                    }
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 1
                        Text { Layout.fillWidth: true; text: queueRow.title; color: root.foregroundColor; font.bold: queueRow.isCurrent; elide: Text.ElideRight }
                        Text { Layout.fillWidth: true; text: queueRow.artist; color: root.mutedColor; font.pointSize: Theme.typeCaption; elide: Text.ElideRight }
                    }
                    RoIconButton {
                        iconName: "go-up"
                        diameter: 32
                        foregroundColor: root.mutedColor
                        accentColor: root.accentColor
                        enabled: queueRow.index > 0
                        Accessible.name: qsTr("Yukarı taşı")
                        onClicked: root.player.moveQueueIndex(queueRow.index, queueRow.index - 1)
                    }
                    RoIconButton {
                        iconName: "edit-delete"
                        diameter: 32
                        foregroundColor: root.mutedColor
                        accentColor: root.accentColor
                        Accessible.name: qsTr("Kuyruktan kaldır")
                        onClicked: root.player.removeQueueIndex(queueRow.index)
                    }
                }
                HoverHandler { id: rowHover }
                TapHandler {
                    onTapped: queueList.currentIndex = queueRow.index
                    onDoubleTapped: root.player.playIndex(queueRow.index)
                }
            }
            Text {
                anchors.centerIn: parent
                visible: queueList.count === 0
                text: qsTr("Kuyruk boş")
                color: root.mutedColor
            }
        }
    }
}
