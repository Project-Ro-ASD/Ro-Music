# Ro-Music

Ro-Music is a native, local-first music player for KDE Plasma. The current
`0.0.1-prototype` milestone proves the playback engine, MPRIS contract and the
cover-driven visual language before the library and online metadata systems
are built.

The durable development handoff, current blockers and exact next steps are in
[`docs/CONTINUATION.md`](docs/CONTINUATION.md). Read it before continuing work;
the P0.6 implementation is automated-test and PipeWire green. The same user has
accepted the seek, animation, transport, palette and circular play-button fixes.
P1 local-library implementation is complete at automated-test level and awaits
the real-user acceptance tour recorded in [`docs/P1-VERIFICATION.md`](docs/P1-VERIFICATION.md).

## Current prototype

- C++20, Qt 6, Qt Quick/QML and Kirigami
- GStreamer `playbin3` playback for local files
- persistent/editable queue, play/pause, next/previous, seeking and volume
- read-only TagLib metadata and embedded/sidecar artwork
- SQLite/WAL local library, incremental folder scan, search, favorites and playlists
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

For a bounded UI/performance smoke run, use the diagnostic mode. It selects a
silent fake audio sink, prints one JSON record and exits automatically:

```bash
./build-release/bin/ro-music --diagnostics-smoke \
  --animation-mode full \
  --diagnostics-screenshot /tmp/ro-music.png \
  /path/to/track.flac
```

`--animation-mode` accepts `full`, `reduced` or `off`. The diagnostic record
includes first-frame time, process CPU/RSS, frame-time percentiles, renderer,
device-pixel ratio and seek-wave shader state. These measurements are local
evidence, not portable performance guarantees.

## Project boundary

Ro-Music is incubated independently. It does not yet modify or participate in
the frozen Project-Ro-ASD compose/release path. Distribution integration is a
later, separately gated milestone.

License: GPL-3.0-or-later.
