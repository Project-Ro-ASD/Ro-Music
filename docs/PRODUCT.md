# Ro-Music Product Contract

## Identity

- Product and future repository: `Ro-Music`
- Executable and RPM: `ro-music`
- Desktop application ID: `org.roasd.RoMusic`
- MPRIS service: `org.mpris.MediaPlayer2.RoMusic`
- Primary target: Fedora 44, KDE Plasma 6, Wayland, x86_64

## Product principles

1. Local-first: playback never requires the network.
2. User-owned files: the prototype and local-library alpha are read-only.
3. KDE-native behavior: use standard MPRIS and D-Bus contracts.
4. Ro visual identity: custom cover-driven surfaces on native Qt technology.
5. Progressive disclosure: simple defaults with separately gated expert audio.
6. Honest capability: a format or audio mode is supported only after evidence.

## P0 success criteria

- MP3 and FLAC local playback with queue transitions.
- Responsive play, pause, seek, next, previous and volume controls.
- Plasma-visible MPRIS metadata and transport controls.
- Embedded or sidecar cover art, dynamic palette and reduced-motion fallback.
- Audio-reactive wave without blocking playback or the UI thread.
- No network requests, database, metadata writes or Ro-ASD integration.

The One UI screenshots under `local-references/` are untracked inspiration.
They are not product assets and must never be packaged or redistributed.
