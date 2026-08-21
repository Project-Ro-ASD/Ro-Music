# Ro-Music Prototype Architecture

```text
QML / Kirigami UI
        |
        v
PlaybackController + QueueModel <---- LibraryController + LibraryModel
        |                 |                  |
        v                 v                  v
GStreamer playbin3    TagLib MetadataReader  LibraryRepository
                            ^                |
                            |                v
                    LibraryScanner ----> SQLite / WAL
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

## Current P1 boundary

P0 passed. P1 now opens the versioned SQLite/WAL database only in normal mode;
diagnostic UI runs never touch the real user database. `LibraryScanner` traverses
roots and reads TagLib metadata in a worker thread, while `LibraryRepository`
owns parameterized SQL and stable recording/file/album/artist-credit identities.
Album artist, track artists and multi-value artist/genre tags remain distinct in
storage. `QFileSystemWatcher` uses the platform inotify backend on Linux, with a
750 ms debounce and 60-second reconciliation scan. Missing files are marked
unavailable instead of deleting favorites, statistics or playlist history.

The QML layer consumes `LibraryModel` and `LibraryController`; it never issues
SQL or file scans. Queue snapshots include direct files outside library roots and
restore paused with current index, position and volume. Online providers and
metadata writes remain separate security gates. The future Plasma media card is
a separate MPRIS client, not a private Ro-Music API.
