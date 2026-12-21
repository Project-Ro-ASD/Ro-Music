%global debug_package %{nil}

Name:           ro-music
Version:        0.1.3
Release:        1%{?dist}
Summary:        Local music player for KDE Plasma and Ro-ASD
License:        GPL-3.0-or-later
URL:            https://github.com/Project-Ro-ASD/Ro-Music
Source0:        %{name}-%{version}.tar.gz

BuildRequires:  cmake >= 3.28
BuildRequires:  ninja-build
BuildRequires:  gcc-c++
BuildRequires:  pkgconfig
BuildRequires:  qt6-qtbase-devel
BuildRequires:  qt6-qtdeclarative-devel
BuildRequires:  qt6-qtshadertools-devel
BuildRequires:  kf6-kdbusaddons-devel
BuildRequires:  kf6-kirigami-devel
BuildRequires:  kf6-knotifications-devel
BuildRequires:  kf6-kstatusnotifieritem-devel
BuildRequires:  gstreamer1-devel
BuildRequires:  gstreamer1-plugins-base-devel
BuildRequires:  taglib-devel
BuildRequires:  sqlite-devel
BuildRequires:  desktop-file-utils
BuildRequires:  appstream
# %%check: playback tests decode real fixtures and drive the crossfade router.
BuildRequires:  gstreamer1-plugins-base
BuildRequires:  gstreamer1-plugins-good
BuildRequires:  gstreamer1-plugins-bad-free
# dbus-run-session: the MPRIS test runs on a private bus.
BuildRequires:  dbus-daemon
BuildRequires:  qt6-qtbase-gui
BuildRequires:  kf6-kirigami

# QML modules and GStreamer elements are loaded at run time, so RPM cannot detect them.
Requires:       qt6-qtdeclarative%{?_isa}
Requires:       kf6-kirigami%{?_isa}
# playbin3, audioconvert/-resample, volume, audiomixer, Opus/Vorbis decoders
Requires:       gstreamer1-plugins-base%{?_isa}
# equalizer-10bands, rgvolume/rglimiter, level/spectrum, FLAC/MP3 decoders
Requires:       gstreamer1-plugins-good%{?_isa}
# interaudiosink/-src: the two-deck crossfade router
Requires:       gstreamer1-plugins-bad-free%{?_isa}
# pipewiresink: the audio output
Requires:       pipewire-gstreamer%{?_isa}
Requires:       hicolor-icon-theme
# Extra decoders (AAC and others) when the user installs them.
Suggests:       gstreamer1-plugin-libav

%description
Ro-Music is the music player of Ro-ASD. It plays local files through
GStreamer and PipeWire with gapless playback, ReplayGain, a safe 10-band
equalizer and optional crossfade, keeps a fast SQLite library of the user's
folders and integrates with KDE Plasma through MPRIS, the system tray and
notifications. Online MusicBrainz suggestions run only on request and never
modify music files.

%prep
%autosetup

%build
%cmake -GNinja -DCMAKE_BUILD_TYPE=Release
%cmake_build

%install
%cmake_install

%check
desktop-file-validate %{buildroot}%{_datadir}/applications/org.roasd.RoMusic.desktop
appstreamcli validate --no-net %{buildroot}%{_metainfodir}/org.roasd.RoMusic.metainfo.xml
test "$(QT_QPA_PLATFORM=offscreen %{buildroot}%{_bindir}/ro-music --version)" = "Ro-Music %{version}"
# Tests use a throwaway home and runtime folder, never the builder's; audio goes to fakesink.
export HOME="$PWD/check-home" XDG_DATA_HOME="$PWD/check-home/.local/share" \
       XDG_CONFIG_HOME="$PWD/check-home/.config" XDG_CACHE_HOME="$PWD/check-home/.cache" \
       XDG_RUNTIME_DIR="$PWD/check-runtime" TMPDIR="$PWD/check-tmp" QT_QPA_PLATFORM=offscreen
mkdir -p -m 700 "$XDG_DATA_HOME" "$XDG_CONFIG_HOME" "$XDG_CACHE_HOME" "$XDG_RUNTIME_DIR" "$TMPDIR"
# Serial run: playback timing tests are sensitive to parallel load.
ctest --test-dir %{__cmake_builddir} --output-on-failure --timeout 300 -j1

%files
%license LICENSE
%doc README.md
%{_bindir}/ro-music
%{_datadir}/applications/org.roasd.RoMusic.desktop
%{_datadir}/icons/hicolor/scalable/apps/org.roasd.RoMusic.svg
%{_datadir}/icons/hicolor/16x16/apps/org.roasd.RoMusic.svg
%{_datadir}/icons/hicolor/22x22/apps/org.roasd.RoMusic.svg
%{_datadir}/icons/hicolor/32x32/apps/org.roasd.RoMusic.svg
%{_datadir}/knotifications6/org.roasd.RoMusic.notifyrc
%{_metainfodir}/org.roasd.RoMusic.metainfo.xml

%changelog
* Tue Dec 22 2026 Project Ro-ASD <noreply@ro-asd.org> - 0.1.3-1
- MPRIS: announce the track length and CanSeek once playback reports them

* Sat Dec 19 2026 Project Ro-ASD <noreply@ro-asd.org> - 0.1.2-1
- Library: album, artist and genre cards open when clicked

* Thu Dec 17 2026 Project Ro-ASD <noreply@ro-asd.org> - 0.1.1-1
- Display name follows the system language: Music / Müzik

* Thu Dec 17 2026 Project Ro-ASD <noreply@ro-asd.org> - 0.1.0-1
- First Ro-ASD package
