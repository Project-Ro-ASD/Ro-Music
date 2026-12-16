// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound

import QtQuick
import org.kde.kirigami as Kirigami
import org.roasd.RoMusic

Rectangle {
    id: root
    property url source
    property color accentColor: "#78d7ff"
    property int imageBudget: 512
    readonly property int requestedImageSize: Math.min(imageBudget, Math.max(64, width * 1.5))

    radius: Theme.radiusLarge
    clip: true
    color: Qt.rgba(1, 1, 1, 0.055)
    border.width: 1
    border.color: Qt.rgba(1, 1, 1, 0.09)

    Image {
        id: coverImage
        anchors.fill: parent
        source: root.source
        sourceSize: Qt.size(root.requestedImageSize, root.requestedImageSize)
        fillMode: Image.PreserveAspectCrop
        asynchronous: true
        cache: true
        visible: status === Image.Ready
    }

    Rectangle {
        anchors.fill: parent
        visible: !coverImage.visible
        color: Qt.rgba(root.accentColor.r, root.accentColor.g, root.accentColor.b, 0.10)
        Kirigami.Icon {
            anchors.centerIn: parent
            width: Math.min(parent.width, parent.height) * 0.34
            height: width
            source: "media-optical-audio"
            color: root.accentColor
            opacity: 0.78
        }
    }
}
