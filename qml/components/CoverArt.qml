// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound

import QtQuick
import org.kde.kirigami as Kirigami
import org.roasd.RoMusic

Rectangle {
    id: root
    property url source
    property color accentColor: Theme.highlight
    property int imageBudget: 512
    readonly property int requestedImageSize: Math.min(imageBudget, Math.max(64, width * 1.5))

    radius: Theme.radiusLarge
    clip: true
    color: Theme.panel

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
        color: Qt.alpha(root.accentColor, 0.10)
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
