// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound

import QtQuick
import org.roasd.RoMusic

Item {
    id: root
    property string coverKey: "vinyl"
    property real cornerRadius: Theme.radiusLarge

    readonly property string safeCoverKey: ["vinyl", "compact-disc", "cassette", "music-note",
                                             "guitar", "piano", "drums", "headphones", "microphone",
                                             "waveform", "speaker", "trumpet"].includes(coverKey)
                                            ? coverKey : "vinyl"

    Image {
        anchors.fill: parent
        source: Qt.resolvedUrl("../assets/playlist-covers/" + root.safeCoverKey + ".svg")
        sourceSize.width: Math.max(128, Math.round(root.width * Screen.devicePixelRatio))
        sourceSize.height: Math.max(128, Math.round(root.height * Screen.devicePixelRatio))
        asynchronous: true
        fillMode: Image.PreserveAspectFit
        smooth: true
    }
}
