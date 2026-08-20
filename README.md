# Ro-Music

Ro-Music is a native, local-first music player for KDE Plasma. The current
`0.0.1-prototype` milestone proves the playback engine, MPRIS contract and the
cover-driven visual language before the library and online metadata systems
are built.

## Current prototype

- C++20, Qt 6, Qt Quick/QML and Kirigami
- GStreamer `playbin3` playback for local files
- queue, play/pause, next/previous, seeking and volume
- read-only TagLib metadata and embedded/sidecar artwork
- cover-derived dynamic palette and audio-reactive seek wave
- MPRIS2 and single-instance D-Bus integration
- no network access and no writes to music files

## Build

On Fedora 44, install the development dependencies:

```bash
sudo dnf install qt6-qtbase-devel qt6-qtdeclarative-devel \
  qt6-qtshadertools-devel kf6-kirigami-devel \
  kf6-kdbusaddons-devel gstreamer1-devel gstreamer1-plugins-good \
  taglib-devel sqlite-devel
```

Then build and test:

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build
ctest --test-dir build --output-on-failure
```

For an optimized build, use `cmake --preset release`,
`cmake --build --preset release` and `ctest --preset release`.

Run with a local track or open files from the UI:

```bash
./build/bin/ro-music /path/to/track.flac
```

## Project boundary

Ro-Music is incubated independently. It does not yet modify or participate in
the frozen Project-Ro-ASD compose/release path. Distribution integration is a
later, separately gated milestone.

License: GPL-3.0-or-later.
