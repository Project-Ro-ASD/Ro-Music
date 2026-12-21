# SPDX-License-Identifier: GPL-3.0-or-later
cmake_minimum_required(VERSION 3.28)

project(RoMusic VERSION 0.1.2 LANGUAGES CXX)

# Single source of the version: --version, MPRIS and the MusicBrainz User-Agent.
add_compile_definitions(RO_MUSIC_VERSION="${PROJECT_VERSION}")

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Qt6 6.8 REQUIRED COMPONENTS Core Concurrent DBus Gui Network Qml Quick QuickControls2 ShaderTools Test Widgets)
find_package(KF6DBusAddons REQUIRED)
find_package(KF6Kirigami REQUIRED)
find_package(KF6Notifications REQUIRED)
find_package(KF6StatusNotifierItem REQUIRED)
find_package(SQLite3 REQUIRED)
find_package(TagLib REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(GStreamer REQUIRED IMPORTED_TARGET gstreamer-1.0)
pkg_check_modules(GStreamerController REQUIRED IMPORTED_TARGET gstreamer-controller-1.0)

if(NOT TARGET SQLite3::SQLite3)
    add_library(SQLite3::SQLite3 ALIAS SQLite::SQLite3)
endif()

qt_standard_project_setup(REQUIRES 6.8)

set(RO_MUSIC_CORE_SOURCES
    src/AppDisplayName.h
    src/audio/AudioOutputManager.cpp
    src/audio/AudioOutputManager.h
    src/audio/PlaybackController.cpp
    src/audio/PlaybackController.h
    src/integrations/MprisService.cpp
    src/integrations/MprisService.h
    src/integrations/MprisTrackId.cpp
    src/integrations/MprisTrackId.h
    src/integrations/PowerEventMonitor.cpp
    src/integrations/PowerEventMonitor.h
    src/integrations/KdeDesktopIntegration.cpp
    src/integrations/KdeDesktopIntegration.h
    src/library/LibraryDatabase.cpp
    src/library/LibraryDatabase.h
    src/library/CollectionListModel.cpp
    src/library/CollectionListModel.h
    src/library/LibraryController.cpp
    src/library/LibraryController.h
    src/library/LibraryModel.cpp
    src/library/LibraryModel.h
    src/library/LibraryRepository.cpp
    src/library/LibraryRepository.h
    src/library/LibraryScanner.cpp
    src/library/LibraryScanner.h
    src/library/QueueModel.cpp
    src/library/QueueModel.h
    src/library/Track.h
    src/metadata/MetadataReader.cpp
    src/metadata/MetadataReader.h
    src/metadata/MetadataCandidate.h
    src/metadata/MetadataMatcher.cpp
    src/metadata/MetadataMatcher.h
    src/metadata/MusicBrainzProvider.cpp
    src/metadata/MusicBrainzProvider.h
    src/settings/AppSettings.cpp
    src/settings/AppSettings.h
    src/visual/PaletteExtractor.cpp
    src/visual/PaletteExtractor.h
)

qt_add_executable(ro-music
    src/main.cpp
    ${RO_MUSIC_CORE_SOURCES}
)

set_source_files_properties(qml/Theme.qml qml/theme/RoTokens.qml
    PROPERTIES QT_QML_SINGLETON_TYPE TRUE)

qt_add_qml_module(ro-music
    URI org.roasd.RoMusic
    VERSION 1.0
    QML_FILES
        qml/Main.qml
        qml/Theme.qml
        qml/theme/RoTokens.qml
        qml/theme/ThemeRoles.qml
        qml/components/CoverArt.qml
        qml/components/CollectionArtwork.qml
        qml/components/CollectionCard.qml
        qml/components/AnimatedVolumeSlider.qml
        qml/components/MiniPlayer.qml
        qml/components/NavigationSidebar.qml
        qml/components/PlaylistCover.qml
        qml/components/PlaylistMenuPopup.qml
        qml/components/QueueDrawer.qml
        qml/components/RoButton.qml
        qml/components/RoComboBox.qml
        qml/components/RoIconButton.qml
        qml/components/TransportControls.qml
        qml/components/WaveSeek.qml
        qml/dialogs/PlaylistNameDialog.qml
        qml/dialogs/PlaylistCoverDialog.qml
        qml/dialogs/ConfirmActionDialog.qml
        qml/dialogs/MetadataReviewDialog.qml
        qml/pages/LibraryPage.qml
        qml/pages/CollectionDetailPage.qml
        qml/pages/NowPlayingPage.qml
        qml/pages/PlaylistDetailPage.qml
        qml/pages/PlaylistAddTracksPage.qml
        qml/pages/SettingsPage.qml
    RESOURCES
        qml/assets/playlist-covers/vinyl.svg
        qml/assets/playlist-covers/compact-disc.svg
        qml/assets/playlist-covers/cassette.svg
        qml/assets/playlist-covers/music-note.svg
        qml/assets/playlist-covers/guitar.svg
        qml/assets/playlist-covers/piano.svg
        qml/assets/playlist-covers/drums.svg
        qml/assets/playlist-covers/headphones.svg
        qml/assets/playlist-covers/microphone.svg
        qml/assets/playlist-covers/waveform.svg
        qml/assets/playlist-covers/speaker.svg
        qml/assets/playlist-covers/trumpet.svg
)

qt_add_shaders(ro-music ro-music-shaders
    PREFIX "/org/roasd/RoMusic"
    FILES
        shaders/wave.frag
        shaders/wave.vert
)

qt_add_resources(ro-music "ro-music-icons"
    PREFIX "/org/roasd/RoMusic/icons"
    FILES
        packaging/org.roasd.RoMusic.svg
)

target_include_directories(ro-music PRIVATE src)
target_link_libraries(ro-music PRIVATE
    Qt6::Core
    Qt6::Concurrent
    Qt6::DBus
    Qt6::Gui
    Qt6::Network
    Qt6::Qml
    Qt6::Quick
    Qt6::QuickControls2
    Qt6::Widgets
    KF6::DBusAddons
    KF6::Notifications
    KF6::StatusNotifierItem
    KF6Kirigami
    PkgConfig::GStreamer
    PkgConfig::GStreamerController
    SQLite3::SQLite3
    TagLib::tag
)
target_compile_options(ro-music PRIVATE
    $<$<CXX_COMPILER_ID:GNU,Clang>:-Wall -Wextra -Wpedantic -Werror=return-type>
)
set_target_properties(ro-music PROPERTIES
    OUTPUT_NAME ro-music
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
)

include(GNUInstallDirs)
install(TARGETS ro-music RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES packaging/org.roasd.RoMusic.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES packaging/org.roasd.RoMusic.metainfo.xml DESTINATION ${CMAKE_INSTALL_DATADIR}/metainfo)
install(FILES packaging/org.roasd.RoMusic.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
# Hand-tuned small sizes: the logo's double arc merges below 48 px (Ro-Theme 09 · ICO-07).
foreach(icon_size 16 22 32)
    install(FILES packaging/icons/${icon_size}x${icon_size}/org.roasd.RoMusic.svg
            DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/${icon_size}x${icon_size}/apps)
endforeach()
install(FILES packaging/org.roasd.RoMusic.notifyrc DESTINATION ${CMAKE_INSTALL_DATADIR}/knotifications6)

enable_testing()
qt_add_executable(ro-music-palette-test
    tests/PaletteExtractorTest.cpp
    src/visual/PaletteExtractor.cpp
    src/visual/PaletteExtractor.h
)
target_include_directories(ro-music-palette-test PRIVATE src)
target_link_libraries(ro-music-palette-test PRIVATE Qt6::Core Qt6::Gui Qt6::Test)
target_compile_options(ro-music-palette-test PRIVATE
    $<$<CXX_COMPILER_ID:GNU,Clang>:-Wall -Wextra -Wpedantic -Werror=return-type>
)
add_test(NAME ro-music-palette-test COMMAND ro-music-palette-test)

qt_add_executable(ro-music-settings-test
    tests/AppSettingsTest.cpp
    src/settings/AppSettings.cpp
    src/settings/AppSettings.h
)
target_include_directories(ro-music-settings-test PRIVATE src)
target_link_libraries(ro-music-settings-test PRIVATE Qt6::Core Qt6::Test)
target_compile_options(ro-music-settings-test PRIVATE
    $<$<CXX_COMPILER_ID:GNU,Clang>:-Wall -Wextra -Wpedantic -Werror=return-type>
)
add_test(NAME ro-music-settings-test COMMAND ro-music-settings-test)

# Kullanıcıya görünen ad: uygulama içi ad, masaüstü dosyası ve AppStream aynı.
qt_add_executable(ro-music-display-name-test
    tests/AppDisplayNameTest.cpp
    src/AppDisplayName.h
)
target_include_directories(ro-music-display-name-test PRIVATE src)
target_compile_definitions(ro-music-display-name-test PRIVATE
    RO_MUSIC_TEST_DESKTOP_FILE="${CMAKE_CURRENT_SOURCE_DIR}/packaging/org.roasd.RoMusic.desktop"
    RO_MUSIC_TEST_METAINFO_FILE="${CMAKE_CURRENT_SOURCE_DIR}/packaging/org.roasd.RoMusic.metainfo.xml"
)
target_link_libraries(ro-music-display-name-test PRIVATE Qt6::Core Qt6::Test)
target_compile_options(ro-music-display-name-test PRIVATE
    $<$<CXX_COMPILER_ID:GNU,Clang>:-Wall -Wextra -Wpedantic -Werror=return-type>
)
add_test(NAME ro-music-display-name-test COMMAND ro-music-display-name-test)

qt_add_executable(ro-music-mpris-track-id-test
    tests/MprisTrackIdTest.cpp
    src/integrations/MprisTrackId.cpp
    src/integrations/MprisTrackId.h
)
target_include_directories(ro-music-mpris-track-id-test PRIVATE src)
target_link_libraries(ro-music-mpris-track-id-test PRIVATE Qt6::Core Qt6::DBus Qt6::Test)
target_compile_options(ro-music-mpris-track-id-test PRIVATE
    $<$<CXX_COMPILER_ID:GNU,Clang>:-Wall -Wextra -Wpedantic -Werror=return-type>
)
add_test(NAME ro-music-mpris-track-id-test COMMAND ro-music-mpris-track-id-test)

qt_add_executable(ro-music-queue-test
    tests/QueueModelTest.cpp
    src/library/QueueModel.cpp
    src/library/QueueModel.h
    src/library/Track.h
)
target_include_directories(ro-music-queue-test PRIVATE src)
target_link_libraries(ro-music-queue-test PRIVATE Qt6::Core Qt6::Gui Qt6::Test)
target_compile_options(ro-music-queue-test PRIVATE
    $<$<CXX_COMPILER_ID:GNU,Clang>:-Wall -Wextra -Wpedantic -Werror=return-type>
)
add_test(NAME ro-music-queue-test COMMAND ro-music-queue-test)

qt_add_executable(ro-music-library-database-test
    tests/LibraryDatabaseTest.cpp
    src/library/LibraryDatabase.cpp
    src/library/LibraryDatabase.h
)
target_include_directories(ro-music-library-database-test PRIVATE src)
target_link_libraries(ro-music-library-database-test PRIVATE
    Qt6::Core
    Qt6::Test
    SQLite3::SQLite3
)
target_compile_options(ro-music-library-database-test PRIVATE
    $<$<CXX_COMPILER_ID:GNU,Clang>:-Wall -Wextra -Wpedantic -Werror=return-type>
)
add_test(NAME ro-music-library-database-test COMMAND ro-music-library-database-test)

qt_add_executable(ro-music-library-repository-test
    tests/LibraryRepositoryTest.cpp
    src/library/LibraryDatabase.cpp
    src/library/LibraryDatabase.h
    src/library/LibraryRepository.cpp
    src/library/LibraryRepository.h
    src/library/Track.h
)
target_include_directories(ro-music-library-repository-test PRIVATE src)
target_link_libraries(ro-music-library-repository-test PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Test
    SQLite3::SQLite3
)
target_compile_options(ro-music-library-repository-test PRIVATE
    $<$<CXX_COMPILER_ID:GNU,Clang>:-Wall -Wextra -Wpedantic -Werror=return-type>
)
add_test(NAME ro-music-library-repository-test COMMAND ro-music-library-repository-test)

qt_add_executable(ro-music-library-scanner-test
    tests/LibraryScannerTest.cpp
    src/library/LibraryDatabase.cpp
    src/library/LibraryDatabase.h
    src/library/LibraryRepository.cpp
    src/library/LibraryRepository.h
    src/library/LibraryScanner.cpp
    src/library/LibraryScanner.h
    src/library/Track.h
    src/metadata/MetadataReader.cpp
    src/metadata/MetadataReader.h
    src/visual/PaletteExtractor.cpp
    src/visual/PaletteExtractor.h
)
target_include_directories(ro-music-library-scanner-test PRIVATE src)
target_link_libraries(ro-music-library-scanner-test PRIVATE
    Qt6::Concurrent
    Qt6::Core
    Qt6::Gui
    Qt6::Test
    SQLite3::SQLite3
    TagLib::tag
)
target_compile_options(ro-music-library-scanner-test PRIVATE
    $<$<CXX_COMPILER_ID:GNU,Clang>:-Wall -Wextra -Wpedantic -Werror=return-type>
)
add_test(NAME ro-music-library-scanner-test COMMAND ro-music-library-scanner-test)
set_tests_properties(ro-music-library-scanner-test PROPERTIES TIMEOUT 15)

qt_add_executable(ro-music-library-controller-test
    tests/LibraryControllerTest.cpp
    src/audio/PlaybackController.cpp
    src/audio/PlaybackController.h
    src/library/LibraryController.cpp
    src/library/LibraryController.h
    src/library/CollectionListModel.cpp
    src/library/CollectionListModel.h
    src/library/LibraryDatabase.cpp
    src/library/LibraryDatabase.h
    src/library/LibraryModel.cpp
    src/library/LibraryModel.h
    src/library/LibraryRepository.cpp
    src/library/LibraryRepository.h
    src/library/LibraryScanner.cpp
    src/library/LibraryScanner.h
    src/library/QueueModel.cpp
    src/library/QueueModel.h
    src/library/Track.h
    src/metadata/MetadataReader.cpp
    src/metadata/MetadataReader.h
    src/metadata/MetadataCandidate.h
    src/metadata/MetadataMatcher.cpp
    src/metadata/MetadataMatcher.h
    src/metadata/MusicBrainzProvider.cpp
    src/metadata/MusicBrainzProvider.h
    src/visual/PaletteExtractor.cpp
    src/visual/PaletteExtractor.h
)
target_include_directories(ro-music-library-controller-test PRIVATE src)
target_link_libraries(ro-music-library-controller-test PRIVATE
    Qt6::Concurrent
    Qt6::Core
    Qt6::Gui
    Qt6::Network
    Qt6::Test
    PkgConfig::GStreamer
    PkgConfig::GStreamerController
    SQLite3::SQLite3
    TagLib::tag
)
target_compile_options(ro-music-library-controller-test PRIVATE
    $<$<CXX_COMPILER_ID:GNU,Clang>:-Wall -Wextra -Wpedantic -Werror=return-type>
)
add_test(NAME ro-music-library-controller-test COMMAND ro-music-library-controller-test)
set_tests_properties(ro-music-library-controller-test PROPERTIES TIMEOUT 15)

qt_add_executable(ro-music-library-scale-test
    tests/LibraryScaleTest.cpp
    src/library/LibraryDatabase.cpp
    src/library/LibraryDatabase.h
    src/library/LibraryRepository.cpp
    src/library/LibraryRepository.h
    src/library/LibraryModel.cpp
    src/library/LibraryModel.h
    src/library/CollectionListModel.cpp
    src/library/CollectionListModel.h
    src/library/Track.h
)
target_include_directories(ro-music-library-scale-test PRIVATE src)
target_link_libraries(ro-music-library-scale-test PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Test
    SQLite3::SQLite3
)
target_compile_options(ro-music-library-scale-test PRIVATE
    $<$<CXX_COMPILER_ID:GNU,Clang>:-Wall -Wextra -Wpedantic -Werror=return-type>
)
add_test(NAME ro-music-library-scale-test COMMAND ro-music-library-scale-test)
set_tests_properties(ro-music-library-scale-test PROPERTIES TIMEOUT 45)

qt_add_executable(ro-music-playback-test
    tests/PlaybackControllerTest.cpp
    src/audio/PlaybackController.cpp
    src/audio/PlaybackController.h
    src/library/QueueModel.cpp
    src/library/QueueModel.h
    src/library/Track.h
    src/metadata/MetadataReader.cpp
    src/metadata/MetadataReader.h
    src/visual/PaletteExtractor.cpp
    src/visual/PaletteExtractor.h
)
target_include_directories(ro-music-playback-test PRIVATE src)
target_link_libraries(ro-music-playback-test PRIVATE
    Qt6::Concurrent
    Qt6::Core
    Qt6::Gui
    Qt6::Test
    PkgConfig::GStreamer
    PkgConfig::GStreamerController
    TagLib::tag
)
target_compile_options(ro-music-playback-test PRIVATE
    $<$<CXX_COMPILER_ID:GNU,Clang>:-Wall -Wextra -Wpedantic -Werror=return-type>
)
add_test(NAME ro-music-playback-test COMMAND ro-music-playback-test)
set_tests_properties(ro-music-playback-test PROPERTIES TIMEOUT 45)

# D-Bus test: always on a private bus so it never touches the user's session or a running Ro-Music.
find_program(DBUS_RUN_SESSION_EXECUTABLE dbus-run-session)
if(DBUS_RUN_SESSION_EXECUTABLE)
    qt_add_executable(ro-music-mpris-service-test
        tests/MprisServiceTest.cpp
        src/audio/PlaybackController.cpp
        src/audio/PlaybackController.h
        src/integrations/MprisService.cpp
        src/integrations/MprisService.h
        src/integrations/MprisTrackId.cpp
        src/integrations/MprisTrackId.h
        src/library/QueueModel.cpp
        src/library/QueueModel.h
        src/library/Track.h
        src/metadata/MetadataReader.cpp
        src/metadata/MetadataReader.h
        src/visual/PaletteExtractor.cpp
        src/visual/PaletteExtractor.h
    )
    target_include_directories(ro-music-mpris-service-test PRIVATE src)
    target_link_libraries(ro-music-mpris-service-test PRIVATE
        Qt6::Concurrent
        Qt6::Core
        Qt6::DBus
        Qt6::Gui
        Qt6::Test
        PkgConfig::GStreamer
        PkgConfig::GStreamerController
        TagLib::tag
    )
    target_compile_options(ro-music-mpris-service-test PRIVATE
        $<$<CXX_COMPILER_ID:GNU,Clang>:-Wall -Wextra -Wpedantic -Werror=return-type>
    )
    add_test(NAME ro-music-mpris-service-test
        COMMAND ${DBUS_RUN_SESSION_EXECUTABLE} -- $<TARGET_FILE:ro-music-mpris-service-test>
    )
    set_tests_properties(ro-music-mpris-service-test PROPERTIES TIMEOUT 30)
endif()

qt_add_executable(ro-music-metadata-test
    tests/MetadataReaderTest.cpp
    src/library/Track.h
    src/metadata/MetadataReader.cpp
    src/metadata/MetadataReader.h
    src/visual/PaletteExtractor.cpp
    src/visual/PaletteExtractor.h
)
target_include_directories(ro-music-metadata-test PRIVATE src)
target_link_libraries(ro-music-metadata-test PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Test
    PkgConfig::GStreamer
    TagLib::tag
)
target_compile_options(ro-music-metadata-test PRIVATE
    $<$<CXX_COMPILER_ID:GNU,Clang>:-Wall -Wextra -Wpedantic -Werror=return-type>
)
add_test(NAME ro-music-metadata-test COMMAND ro-music-metadata-test)
set_tests_properties(ro-music-metadata-test PROPERTIES TIMEOUT 15)

qt_add_executable(ro-music-musicbrainz-test
    tests/MusicBrainzProviderTest.cpp
    src/metadata/MetadataCandidate.h
    src/metadata/MetadataMatcher.cpp
    src/metadata/MetadataMatcher.h
    src/metadata/MusicBrainzProvider.cpp
    src/metadata/MusicBrainzProvider.h
)
target_include_directories(ro-music-musicbrainz-test PRIVATE src)
target_link_libraries(ro-music-musicbrainz-test PRIVATE
    Qt6::Core
    Qt6::Network
    Qt6::Test
)
target_compile_options(ro-music-musicbrainz-test PRIVATE
    $<$<CXX_COMPILER_ID:GNU,Clang>:-Wall -Wextra -Wpedantic -Werror=return-type>
)
add_test(NAME ro-music-musicbrainz-test COMMAND ro-music-musicbrainz-test)
set_tests_properties(ro-music-musicbrainz-test PROPERTIES TIMEOUT 30)

qt_add_executable(ro-music-metadata-matcher-test
    tests/MetadataMatcherTest.cpp
    src/metadata/MetadataCandidate.h
    src/metadata/MetadataMatcher.cpp
    src/metadata/MetadataMatcher.h
)
target_include_directories(ro-music-metadata-matcher-test PRIVATE src)
target_link_libraries(ro-music-metadata-matcher-test PRIVATE
    Qt6::Core
    Qt6::Test
)
target_compile_options(ro-music-metadata-matcher-test PRIVATE
    $<$<CXX_COMPILER_ID:GNU,Clang>:-Wall -Wextra -Wpedantic -Werror=return-type>
)
add_test(NAME ro-music-metadata-matcher-test COMMAND ro-music-metadata-matcher-test)
set_tests_properties(ro-music-metadata-matcher-test PROPERTIES TIMEOUT 15)

function(add_ro_music_ui_smoke_test test_name scale animation_mode)
    add_test(NAME ${test_name}
        COMMAND ro-music --diagnostics-smoke --animation-mode ${animation_mode}
    )
    if(animation_mode STREQUAL "full")
        set(expected_contract "full-shader-true-continuous-true-centered-true-playcircle-true")
    elseif(animation_mode STREQUAL "reduced")
        set(expected_contract "reduced-shader-true-continuous-false-centered-true-playcircle-true")
    else()
        set(expected_contract "off-shader-false-continuous-false-centered-true-playcircle-true")
    endif()
    set_tests_properties(${test_name} PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software;QT_SCALE_FACTOR=${scale}"
        PASS_REGULAR_EXPRESSION "\"uiContract\":\"${expected_contract}\""
        TIMEOUT 10
    )
endfunction()

add_ro_music_ui_smoke_test(ro-music-ui-scale-100 1 full)
add_ro_music_ui_smoke_test(ro-music-ui-scale-150 1.5 reduced)
add_ro_music_ui_smoke_test(ro-music-ui-scale-200 2 off)

add_test(NAME ro-music-ui-library
    COMMAND ro-music --diagnostics-smoke --diagnostics-page library --animation-mode off
)
set_tests_properties(ro-music-ui-library PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software"
    PASS_REGULAR_EXPRESSION "\"libraryPageVisible\":true"
    TIMEOUT 10
)

add_test(NAME ro-music-ui-settings
    COMMAND ro-music --diagnostics-smoke --diagnostics-page settings --animation-mode off
)
set_tests_properties(ro-music-ui-settings PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software"
    PASS_REGULAR_EXPRESSION "\"settingsPageVisible\":true"
    TIMEOUT 10
)
