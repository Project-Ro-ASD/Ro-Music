// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Dialogs
import QtQuick.Effects
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.roasd.RoMusic
import "components"
import "dialogs"
import "pages"

Kirigami.ApplicationWindow {
    id: window
    required property var player
    required property var queueModel
    required property var libraryController
    required property var libraryModel
    required property var appSettings
    required property var audioOutputs
    property int initialAnimationMode: 0
    property int initialVisualQuality: 1
    property int initialSidebarWidth: 232
    property int initialQueueWidth: 356
    property bool initialSidebarCollapsed: false
    property string initialPage: "nowPlaying"

    width: 1240
    height: 790
    minimumWidth: 940
    minimumHeight: 640
    visible: true
    title: player.title ? player.title + " — " + Application.displayName
                        : Application.displayName
    color: Theme.appBackground

    // Cover-driven window wash: the cover tone is laid over the scheme background, in the
    // dark or light variant that matches the active Ro colour scheme. Without a cover (or
    // with visual quality "Sade") the window is the plain scheme background.
    readonly property var coverPalette: player.palette
    readonly property bool hasCoverPalette: player.coverUrl.toString().length > 0
    property color backgroundColor: visualQuality === 2 || !hasCoverPalette
        ? Theme.appBackground
        : Theme.mix(Theme.appBackground,
                    Theme.dark ? coverPalette["background"] : coverPalette["lightBackground"], 0.85)
    property color foregroundColor: Theme.text
    property color mutedColor: Theme.textMuted
    // UI accent follows the system (selection, controls); the cover accent only colours
    // the Now Playing seek wave and its companions.
    property color accentColor: Theme.highlight
    property color coverAccent: !hasCoverPalette ? Theme.highlight
        : (Theme.dark ? coverPalette["accent"] : coverPalette["lightAccent"])
    property color secondaryAccentColor: !hasCoverPalette ? Theme.highlight
        : (Theme.dark ? coverPalette["complementaryAccent"] : coverPalette["lightComplementaryAccent"])
    property int animationMode: initialAnimationMode
    property int visualQuality: initialVisualQuality
    property int motionDuration: animationMode === 0 ? 280 : (animationMode === 1 ? 100 : 0)
    property string currentPage: initialPage
    property string returnPage: "library"
    property bool expandedFromBrowse: false
    property bool queueVisible: false
    property real sidebarWidth: initialSidebarWidth
    property real queueWidth: initialQueueWidth
    property bool sidebarCollapsed: initialSidebarCollapsed
    property int librarySection: 0
    property real pendingExclusionRootId: -1
    property real pendingPlaylistId: -1
    property real pendingRecordingId: -1
    property string pendingPlaylistName: ""
    property real pendingDeletePlaylistId: -1
    property string pendingDeletePlaylistName: ""
    property var pendingCoverTarget: null
    property var pendingDroppedFolders: []
    property var pendingMetadataReview: ({})
    readonly property real sidebarMaximumWidth: Math.max(232, Math.min(420, width - 650))
    readonly property real effectiveQueueWidth: Math.max(300, Math.min(queueWidth, contentArea.width * 0.66))

    function raiseAndActivate() {
        show()
        raise()
        requestActivate()
    }

    function saveWorkspace() {
        appSettings.saveWorkspace(Math.max(176, sidebarWidth), sidebarCollapsed, queueWidth)
    }

    function showNowPlaying(fromMini) {
        if (fromMini === true && currentPage !== "nowPlaying") {
            returnPage = currentPage
            expandedFromBrowse = true
        } else if (fromMini !== true) {
            expandedFromBrowse = false
        }
        currentPage = "nowPlaying"
        queueVisible = false
    }

    function collapseNowPlaying() {
        if (!expandedFromBrowse)
            return
        currentPage = returnPage
        expandedFromBrowse = false
    }

    function showLibraryRoot() {
        currentPage = "library"
        librarySection = 0
        if (libraryStack.depth > 1)
            libraryStack.pop(null, Controls.StackView.Immediate)
    }

    function showPlaylists() {
        currentPage = "playlists"
        librarySection = 5
        if (libraryStack.depth > 1)
            libraryStack.pop(null, Controls.StackView.Immediate)
    }

    function showSettings() {
        currentPage = "settings"
        if (libraryStack.depth > 1)
            libraryStack.pop(null, Controls.StackView.Immediate)
        libraryStack.push(settingsPageComponent, {}, Controls.StackView.Immediate)
    }

    function openPlaylist(playlistId, playlistName, coverKey) {
        currentPage = "playlists"
        if (libraryStack.depth > 1)
            libraryStack.pop(null, Controls.StackView.Immediate)
        libraryStack.push(playlistPageComponent, {
            "playlistId": playlistId,
            "playlistName": playlistName,
            "coverKey": coverKey
        })
    }

    function openCollection(collectionKind, collectionName) {
        currentPage = "library"
        if (libraryStack.depth > 1)
            libraryStack.pop(null, Controls.StackView.Immediate)
        libraryStack.push(collectionPageComponent, {
            "collectionKind": collectionKind,
            "collectionName": collectionName
        })
    }

    function requestPlaylistAddition(recordingId, playlistId, playlistName) {
        if (libraryController.playlistContainsRecording(playlistId, recordingId)) {
            pendingRecordingId = recordingId
            pendingPlaylistId = playlistId
            pendingPlaylistName = playlistName
            duplicateDialog.open()
            return
        }
        libraryController.addRecordingToPlaylist(recordingId, playlistId)
    }

    // Scheme roles for the Theme singleton; must live in the window (see ThemeRoles.qml).
    ThemeRoles {
        id: themeRoles
        Component.onCompleted: Theme.roles = themeRoles
    }

    Component.onCompleted: {
        if (initialPage === "settings")
            Qt.callLater(window.showSettings)
    }

    Behavior on backgroundColor { ColorAnimation { duration: window.motionDuration } }
    Behavior on coverAccent { ColorAnimation { duration: window.motionDuration } }
    Behavior on secondaryAccentColor { ColorAnimation { duration: window.motionDuration } }

    FileDialog {
        id: fileDialog
        title: qsTr("Müzik dosyalarını aç")
        fileMode: FileDialog.OpenFiles
        nameFilters: [qsTr("Ses dosyaları (*.mp3 *.flac *.wav *.ogg *.opus *.m4a *.aac)"), qsTr("Tüm dosyalar (*)")]
        onAccepted: window.player.addFiles(selectedFiles, window.queueModel.count === 0)
    }

    FolderDialog {
        id: libraryFolderDialog
        title: qsTr("Müzik klasörü ekle")
        onAccepted: window.libraryController.addLibraryFolder(selectedFolder)
    }

    FolderDialog {
        id: exclusionFolderDialog
        title: qsTr("Taramaya alınmayacak alt klasörü seç")
        onAccepted: window.libraryController.addExclusion(window.pendingExclusionRootId, selectedFolder)
    }

    PlaylistNameDialog {
        id: playlistDialog
        parent: Controls.Overlay.overlay
        title: recordingId > 0 ? qsTr("Seçili parçayla yeni liste") : qsTr("Yeni çalma listesi")
        placeholderText: qsTr("Çalma listesi adı")
        foregroundColor: window.foregroundColor
        mutedColor: window.mutedColor
        accentColor: window.accentColor
        onSubmitted: (name, selectedRecordingId) => {
            if (selectedRecordingId > 0)
                window.libraryController.createPlaylistWithRecording(name, selectedRecordingId)
            else
                window.libraryController.createPlaylist(name)
        }
    }

    PlaylistCoverDialog {
        id: coverDialog
        parent: Controls.Overlay.overlay
        coverModel: window.libraryController.playlistCovers
        foregroundColor: window.foregroundColor
        mutedColor: window.mutedColor
        accentColor: window.accentColor
        onCoverSelected: (playlistId, coverKey) => {
            if (window.libraryController.setPlaylistCover(playlistId, coverKey)
                    && window.pendingCoverTarget)
                window.pendingCoverTarget["coverKey"] = coverKey
            window.pendingCoverTarget = null
        }
    }

    PlaylistNameDialog {
        id: queuePlaylistDialog
        parent: Controls.Overlay.overlay
        title: qsTr("Kuyruğu çalma listesi olarak kaydet")
        placeholderText: qsTr("Çalma listesi adı")
        foregroundColor: window.foregroundColor
        mutedColor: window.mutedColor
        accentColor: window.accentColor
        onSubmitted: (name, ignoredRecordingId) => window.libraryController.saveQueueAsPlaylist(name)
    }

    ConfirmActionDialog {
        id: duplicateDialog
        parent: Controls.Overlay.overlay
        title: qsTr("Parça zaten listede")
        foregroundColor: window.foregroundColor
        message: qsTr("“%1” bu parçayı zaten içeriyor. Yine de bir kez daha eklemek istiyor musun?")
                 .arg(window.pendingPlaylistName)
        onAccepted: window.libraryController.addRecordingToPlaylist(
                        window.pendingRecordingId, window.pendingPlaylistId)
    }

    ConfirmActionDialog {
        id: deletePlaylistDialog
        parent: Controls.Overlay.overlay
        preferredWidth: 440
        messageWidth: 370
        title: qsTr("Çalma listesini sil")
        foregroundColor: window.foregroundColor
        message: qsTr("“%1” çalma listesi silinsin mi? Müzik dosyaların silinmez.")
                 .arg(window.pendingDeletePlaylistName)
        onAccepted: window.libraryController.deletePlaylist(window.pendingDeletePlaylistId)
    }

    ConfirmActionDialog {
        id: droppedFoldersDialog
        parent: Controls.Overlay.overlay
        preferredWidth: 500
        messageWidth: 420
        title: qsTr("Klasörleri kütüphaneye ekle")
        foregroundColor: window.foregroundColor
        message: qsTr("Bıraktığın %1 klasör kütüphaneye eklenecek ve içindeki müzikler taranacak. Devam edilsin mi?")
                 .arg(window.pendingDroppedFolders.length)
        onAccepted: window.libraryController.addLibraryFolders(window.pendingDroppedFolders)
        onClosed: window.pendingDroppedFolders = []
    }

    Rectangle {
        anchors.fill: parent
        color: window.backgroundColor
    }

    Loader {
        anchors.fill: parent
        active: window.visualQuality === 0 && window.player.coverUrl.toString().length > 0
        sourceComponent: Component {
            Item {
                Image {
                    id: ambientSource
                    anchors.fill: parent
                    source: window.player.coverUrl
                    sourceSize.width: 960
                    sourceSize.height: 960
                    fillMode: Image.PreserveAspectCrop
                    asynchronous: true
                    cache: true
                    visible: false
                }
                MultiEffect {
                    anchors.fill: parent
                    source: ambientSource
                    blurEnabled: true
                    blur: 1.0
                    blurMax: 48
                    saturation: -0.3
                    opacity: 0.32
                }
            }
        }
    }

    Rectangle {
        anchors.fill: parent
        opacity: window.visualQuality === 2 ? 0.98 : 0.72
        // Settles the wash towards the scheme background lower in the window so lists
        // and the mini player keep scheme contrast.
        gradient: Gradient {
            GradientStop { position: 0; color: Qt.alpha(Theme.appBackground, 0.18) }
            GradientStop { position: 0.65; color: Qt.alpha(Theme.appBackground, 0.42) }
            GradientStop { position: 1; color: Qt.alpha(Theme.appBackground, 0.70) }
        }
    }

    RowLayout {
        anchors.fill: parent
        spacing: 0

        NavigationSidebar {
            id: sidebar
            Layout.fillHeight: true
            Layout.preferredWidth: window.sidebarCollapsed ? 0 : Math.min(window.sidebarWidth, window.sidebarMaximumWidth)
            visible: !window.sidebarCollapsed
            compact: width < 196
            currentPage: window.currentPage
            libraryCount: window.libraryModel.count
            foregroundColor: window.foregroundColor
            mutedColor: window.mutedColor
            accentColor: window.accentColor
            maximumResizeWidth: window.sidebarMaximumWidth
            onNowPlayingRequested: window.showNowPlaying(false)
            onLibraryRequested: window.showLibraryRoot()
            onPlaylistsRequested: window.showPlaylists()
            onSettingsRequested: window.showSettings()
            onResizeRequested: width => window.sidebarWidth = Math.min(width, window.sidebarMaximumWidth)
            onResizeFinished: window.saveWorkspace()
            onCollapseRequested: {
                window.sidebarCollapsed = true
                window.saveWorkspace()
            }
        }

        Item {
            id: contentArea
            Layout.fillWidth: true
            Layout.fillHeight: true

            NowPlayingPage {
                id: nowPlayingPage
                anchors.fill: parent
                anchors.rightMargin: 0
                enabled: window.currentPage === "nowPlaying"
                visible: enabled || opacity > 0
                opacity: enabled ? 1 : 0
                player: window.player
                queueModel: window.queueModel
                foregroundColor: window.foregroundColor
                mutedColor: window.mutedColor
                accentColor: window.coverAccent
                secondaryAccentColor: window.secondaryAccentColor
                animationMode: window.animationMode
                visualQuality: window.visualQuality
                collapseVisible: window.expandedFromBrowse
                onCollapseRequested: window.collapseNowPlaying()
                onQueueRequested: window.queueVisible = !window.queueVisible
                onFullScreenRequested: window.visibility === Window.FullScreen ? window.showNormal() : window.showFullScreen()
                Behavior on opacity { NumberAnimation { duration: window.motionDuration } }
            }

            Controls.StackView {
                id: libraryStack
                anchors.fill: parent
                anchors.bottomMargin: window.currentPage !== "nowPlaying" ? 112 : 0
                enabled: window.currentPage !== "nowPlaying"
                visible: enabled || opacity > 0
                opacity: enabled ? 1 : 0
                initialItem: libraryPageComponent
                clip: true

                pushEnter: Transition {
                    NumberAnimation { property: "opacity"; from: 0; to: 1; duration: window.motionDuration }
                    NumberAnimation { property: "x"; from: 24; to: 0; duration: window.motionDuration; easing.type: Easing.OutCubic }
                }
                pushExit: Transition {
                    NumberAnimation { property: "opacity"; from: 1; to: 0; duration: window.motionDuration }
                }
                popEnter: Transition {
                    NumberAnimation { property: "opacity"; from: 0; to: 1; duration: window.motionDuration }
                }
                popExit: Transition {
                    NumberAnimation { property: "opacity"; from: 1; to: 0; duration: window.motionDuration }
                    NumberAnimation { property: "x"; from: 0; to: 24; duration: window.motionDuration; easing.type: Easing.InCubic }
                }
                Behavior on opacity { NumberAnimation { duration: window.motionDuration } }
            }

            MiniPlayer {
                id: miniPlayer
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                anchors.leftMargin: Theme.space4
                anchors.rightMargin: Theme.space4
                anchors.bottomMargin: Theme.space4
                enabled: window.currentPage !== "nowPlaying"
                visible: enabled || opacity > 0
                opacity: enabled ? 1 : 0
                player: window.player
                queueModel: window.queueModel
                foregroundColor: window.foregroundColor
                mutedColor: window.mutedColor
                accentColor: window.coverAccent
                secondaryAccentColor: window.secondaryAccentColor
                surfaceColor: Theme.panel
                motionDuration: window.motionDuration
                animationMode: window.animationMode
                onExpandRequested: window.showNowPlaying(true)
                onQueueRequested: window.queueVisible = !window.queueVisible
            }

            QueueDrawer {
                id: queueDrawer
                anchors.top: parent.top
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                anchors.margins: Theme.space3
                width: window.effectiveQueueWidth
                z: 20
                player: window.player
                queueModel: window.queueModel
                foregroundColor: window.foregroundColor
                mutedColor: window.mutedColor
                accentColor: window.accentColor
                motionDuration: window.motionDuration
                opacity: window.queueVisible ? 1 : 0
                enabled: window.queueVisible
                visible: window.queueVisible || opacity > 0
                open: window.queueVisible
                transform: Translate {
                    x: window.queueVisible ? 0 : queueDrawer.width + 28
                    Behavior on x { NumberAnimation { duration: window.motionDuration; easing.type: Easing.OutCubic } }
                }
                Behavior on opacity { NumberAnimation { duration: window.motionDuration } }
                onCloseRequested: window.queueVisible = false
                onResizeRequested: width => window.queueWidth = Math.min(width, contentArea.width * 0.66)
                onResizeFinished: window.saveWorkspace()
                onCollapseRequested: {
                    window.queueVisible = false
                    window.queueWidth = 356
                    window.saveWorkspace()
                }
                onSaveRequested: {
                    queuePlaylistDialog.recordingId = -1
                    queuePlaylistDialog.open()
                }
            }

            RoIconButton {
                anchors.left: parent.left
                anchors.bottom: parent.bottom
                anchors.margins: Theme.space3
                z: 30
                visible: window.sidebarCollapsed
                iconName: "sidebar-expand-right"
                diameter: 42
                foregroundColor: window.foregroundColor
                accentColor: window.accentColor
                Accessible.name: qsTr("Kenar çubuğunu göster")
                onClicked: {
                    window.sidebarCollapsed = false
                    window.sidebarWidth = Math.max(232, window.sidebarWidth)
                    window.saveWorkspace()
                }
            }

            Item {
                anchors.left: parent.left
                anchors.top: parent.top
                anchors.bottom: parent.bottom
                width: 12
                z: 29
                visible: window.sidebarCollapsed
                property real dragOrigin: 0
                DragHandler {
                    target: null
                    xAxis.enabled: true
                    yAxis.enabled: false
                    onActiveChanged: {
                        if (!active && activeTranslation.x > 52) {
                            window.sidebarCollapsed = false
                            window.sidebarWidth = 232
                            window.saveWorkspace()
                        }
                    }
                }
                HoverHandler { cursorShape: Qt.SizeHorCursor }
            }
        }
    }

    Component {
        id: libraryPageComponent
        LibraryPage {
            libraryController: window.libraryController
            libraryModel: window.libraryModel
            foregroundColor: window.foregroundColor
            mutedColor: window.mutedColor
            accentColor: window.accentColor
            section: window.librarySection
            onSectionRequested: section => {
                window.librarySection = section
                if (window.currentPage === "library" || window.currentPage === "playlists")
                    window.currentPage = section === 5 ? "playlists" : "library"
            }
            onPlaylistOpened: (playlistId, playlistName, coverKey) => window.openPlaylist(playlistId, playlistName, coverKey)
            onCollectionOpened: (collectionKind, collectionName) =>
                window.openCollection(collectionKind, collectionName)
            onPlaylistCoverRequested: (playlistId, coverKey) => {
                window.pendingCoverTarget = null
                coverDialog.playlistId = playlistId
                coverDialog.selectedKey = coverKey
                coverDialog.open()
            }
            onPlaylistCreateRequested: recordingId => {
                playlistDialog.recordingId = recordingId
                playlistDialog.open()
            }
            onPlaylistAddRequested: (recordingId, playlistId, playlistName) =>
                window.requestPlaylistAddition(recordingId, playlistId, playlistName)
            onPlaylistDeleteRequested: (playlistId, playlistName) => {
                window.pendingDeletePlaylistId = playlistId
                window.pendingDeletePlaylistName = playlistName
                deletePlaylistDialog.open()
            }
            onMetadataRequested: (recordingId, title, artist, album, durationMs) => {
                window.pendingMetadataReview = {
                    "recordingId": recordingId,
                    "title": title,
                    "artist": artist,
                    "album": album,
                    "durationMs": durationMs
                }
                metadataReviewLoader.active = true
            }
        }
    }

    Component {
        id: playlistPageComponent
        PlaylistDetailPage {
            libraryController: window.libraryController
            foregroundColor: window.foregroundColor
            mutedColor: window.mutedColor
            accentColor: window.accentColor
            onBackRequested: libraryStack.pop()
            onCoverRequested: (playlistId, coverKey) => {
                window.pendingCoverTarget = libraryStack.currentItem
                coverDialog.playlistId = playlistId
                coverDialog.selectedKey = coverKey
                coverDialog.open()
            }
            onAddTracksRequested: (playlistId, playlistName) => {
                libraryStack.push(playlistAddTracksPageComponent, {
                    "playlistId": playlistId,
                    "playlistName": playlistName
                })
            }
        }
    }

    Component {
        id: collectionPageComponent
        CollectionDetailPage {
            libraryController: window.libraryController
            foregroundColor: window.foregroundColor
            mutedColor: window.mutedColor
            accentColor: window.accentColor
            onBackRequested: libraryStack.pop()
        }
    }

    Component {
        id: playlistAddTracksPageComponent
        PlaylistAddTracksPage {
            libraryController: window.libraryController
            foregroundColor: window.foregroundColor
            mutedColor: window.mutedColor
            accentColor: window.accentColor
            onBackRequested: libraryStack.pop()
            onTracksAdded: libraryStack.pop()
        }
    }

    Component {
        id: settingsPageComponent
        SettingsPage {
            libraryController: window.libraryController
            appSettings: window.appSettings
            player: window.player
            audioOutputs: window.audioOutputs
            foregroundColor: window.foregroundColor
            mutedColor: window.mutedColor
            accentColor: window.accentColor
            animationMode: window.animationMode
            visualQuality: window.visualQuality
            onAddFolderRequested: libraryFolderDialog.open()
            onOpenFilesRequested: fileDialog.open()
            onExclusionRequested: rootId => {
                window.pendingExclusionRootId = rootId
                exclusionFolderDialog.open()
            }
            onAnimationModeRequested: mode => {
                window.animationMode = mode
                window.appSettings.saveAppearance(window.animationMode, window.visualQuality)
            }
            onVisualQualityRequested: quality => {
                window.visualQuality = quality
                window.appSettings.saveAppearance(window.animationMode, window.visualQuality)
            }
        }
    }

    Loader {
        id: metadataReviewLoader
        active: false
        sourceComponent: Component {
            Item {
                Component.onCompleted: metadataReviewDialog.open()
                MetadataReviewDialog {
                    id: metadataReviewDialog
                    parent: Controls.Overlay.overlay
                    libraryController: window.libraryController
                    foregroundColor: window.foregroundColor
                    mutedColor: window.mutedColor
                    accentColor: window.accentColor
                    recordingId: window.pendingMetadataReview.recordingId || -1
                    currentTitle: window.pendingMetadataReview.title || ""
                    currentArtist: window.pendingMetadataReview.artist || ""
                    currentAlbum: window.pendingMetadataReview.album || ""
                    currentDurationMs: window.pendingMetadataReview.durationMs || 0
                    onClosed: {
                        window.pendingMetadataReview = ({})
                        metadataReviewLoader.active = false
                    }
                }
            }
        }
    }

    DropArea {
        id: localMediaDropArea
        anchors.fill: parent
        z: 200
        onDropped: drop => {
            const classified = window.libraryController.classifyLocalDrop(drop.urls)
            const files = classified.files || []
            const folders = classified.folders || []
            if (files.length > 0)
                window.player.addFiles(files, window.queueModel.count === 0)
            if (folders.length > 0) {
                window.pendingDroppedFolders = folders
                droppedFoldersDialog.open()
            }
            if (files.length > 0 || folders.length > 0)
                drop.acceptProposedAction()
        }
    }

    Rectangle {
        anchors.fill: parent
        anchors.margins: Theme.space3
        z: 201
        visible: localMediaDropArea.containsDrag
        radius: Theme.radiusLarge
        color: Qt.alpha(window.accentColor, 0.20)
        border.width: 2
        border.color: window.accentColor

        Column {
            anchors.centerIn: parent
            spacing: Theme.space3

            Kirigami.Icon {
                anchors.horizontalCenter: parent.horizontalCenter
                width: 64
                height: 64
                source: "folder-music-symbolic"
                color: window.foregroundColor
            }
            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                text: qsTr("Müzik dosyalarını veya klasörlerini buraya bırak")
                color: window.foregroundColor
                font.pointSize: Theme.typeSubtitle
                font.bold: true
            }
            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                text: qsTr("Dosyalar kuyruğa eklenir; klasörler için önce onay istenir.")
                color: window.mutedColor
                font.pointSize: Theme.typeBody
            }
        }
    }

    Shortcut { sequence: "Ctrl+O"; onActivated: fileDialog.open() }
    Shortcut { sequence: "Space"; onActivated: window.player.playPause() }
    Shortcut { sequence: "Ctrl+Right"; onActivated: window.player.next() }
    Shortcut { sequence: "Ctrl+Left"; onActivated: window.player.previous() }
    Shortcut { sequence: "Ctrl+L"; onActivated: window.showLibraryRoot() }
    Shortcut { sequence: "Ctrl+Up"; onActivated: window.showNowPlaying(false) }
    Shortcut { sequence: "Escape"; enabled: window.queueVisible; onActivated: window.queueVisible = false }
}
