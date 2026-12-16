# Ro-Music Prototype Architecture

```text
QML / Kirigami UI
        |
        v
PlaybackController + QueueModel <---- LibraryController + LibraryModel
        |                 |              |              |
        v                 v              v              v
GStreamer playbin3    TagLib         MusicBrainz    LibraryRepository
                      MetadataReader Provider            |
                            ^            |               v
                            |            v           SQLite / WAL
                    LibraryScanner     HTTPS GET
        |
        +---- level/spectrum messages ---> Dynamic Wave

PlaybackController ---> MPRIS2 adaptors ---> Plasma / KDE Connect / playerctl
```

## Boundaries

- QML does not access GStreamer, TagLib or D-Bus directly.
- GStreamer bus polling is non-blocking; callbacks are marshalled to Qt.
- Only local file URLs enter the prototype playback engine.
- Metadata extraction is read-only and runs outside the UI thread.
- MusicBrainz search starts only after an explicit user action. It sends title
  and artist over HTTPS, never a file path, cover, audio data or fingerprint.
- Online candidates and the user's selected candidate live in separate SQLite
  tables. Applying or reverting a suggestion never writes to the music file.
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

## Current P3.1 boundary

`LibraryController` owns the asynchronous `MusicBrainzProvider`. A search is
limited to the selected library recording and can be cancelled. `MetadataMatcher`
produces at most three unique interpretations from local tags and media-style
titles. The provider stops at the first interpretation with candidates, uses a
meaningful application identity, a 15-second transfer timeout and at least 1.1
seconds between request starts. Successful and empty responses are cached for
seven days; a manual refresh is the only way to bypass a fresh cache.

`LibraryRepository` keeps file-derived metadata as the source record and stores
remote candidates, provider identifiers and the user's selection separately.
Library queries resolve the selected candidate with SQL `COALESCE`, so removing
the selection immediately exposes the unchanged local metadata again. P3.1 has
no background lookup, automatic acceptance, MusicBrainz write operation,
fingerprint submission, cover/lyrics fetch or file-tag write path.

Candidate review computes a local confidence score independently of the
MusicBrainz search score: title 40%, artist 25%, duration 25% and version hints
10%. Diacritics are folded only for comparison. Live, acoustic, remix, remaster
and instrumental hints remain separate from the cleaned query title. The user
can edit the outgoing title and artist for an explicit retry; neither operation
changes the file-derived metadata.

## Approved P2.6 audio direction

Normal and gapless playback use a `playbin3` decode deck. P2.6 crossfade adds a
second independently prepared deck when a transition is required. Each deck has
an ordered DSP bin: optional track-specific ReplayGain, automatic EQ headroom,
the same user-selected 10-band equalizer, limiter/analysis and a stream-time
controlled crossfade gain.

Both decks are converted to the same floating-point sample format and sent
through internal inter-audio channels to one synchronized `audiomixer`. The
mixer owns the application's single physical PipeWire output, so a crossfade
does not expose two independent system streams. When crossfade is disabled the
second deck is not prepared and the first deck retains the proven gapless/EOS
behavior. Metadata ownership moves to the incoming deck at the fade midpoint;
pausing freezes the GStreamer-time ramps rather than approximating them with a
QML timer.
