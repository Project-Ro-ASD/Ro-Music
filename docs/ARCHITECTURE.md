# Ro-Music Prototype Architecture

```text
QML / Kirigami UI
        |
        v
PlaybackController + QueueModel
        |                 |
        v                 v
GStreamer playbin3    TagLib MetadataReader
        |
        +---- level/spectrum messages ---> Dynamic Wave

PlaybackController ---> MPRIS2 adaptors ---> Plasma / KDE Connect / playerctl
```

## Boundaries

- QML does not access GStreamer, TagLib or D-Bus directly.
- GStreamer bus polling is non-blocking; callbacks are marshalled to Qt.
- Only local file URLs enter the prototype playback engine.
- Metadata extraction is read-only and runs outside the UI thread.
- Cover data is bounded, decoded by Qt and cached under the XDG cache path.
- The wave consumes smoothed summaries, never raw audio samples.

## Later phases

The library adds SQLite and stable entity identities only after P0 passes.
Online providers and metadata writes remain separate security gates. The
future Plasma media card is a separate MPRIS client, not a private Ro-Music API.
