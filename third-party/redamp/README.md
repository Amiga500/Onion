# RedAmp source
Version 1.5.3

Ambient Radio generates continuous offline sound in ten presets. Open Ambient Radio from Library home. Press A to play a
preset and X to toggle it in Favorites. Use SELECT to add it to the queue. Playback uses the normal volume, EQ, pause and
screen-off controls. The sleep timer fades ambient audio over its last ten seconds.
`ambient.c` is a small synthesizer: 20 additive voices (bell, glass, electric piano, piano, pad,
drone and soft timbres), a per-preset chord progression and scale-walking melody, a 4-line
feedback-delay reverb and a modulated tape echo. Forest Stream combines band-passed flow noise
with dense, rising bubble chirps and three bird motifs. Ocean Tides overlaps randomized waves whose
level and filter cutoff swell, break and recede, with foam fizz and a quiet surf bed. Night Rain
adds hiss, surface patter and raindrop grains. Presets are matched to about -24 dBFS in the
300 Hz-6 kHz speaker band and soft-limited above 0.6. Each playback session uses a fresh random seed. Presets are listed alphabetically. Ambient sessions have no fixed duration and cannot seek. They are excluded from scrobbling
and game music. No network connection or audio files are needed.

Offline scrobble logging is opt-in. The audio output counts submitted PCM frames minus the
estimated DSP tail, independently of seeks; the asynchronous logger reads tags and appends
Audioscrobbler 1.1 rows to data/.scrobbler.log. Invalid clocks produce timestamp zero.
External playlist imports validate off the UI thread and commit only against the captured
queue revision. Interrupted incremental legacy migrations save a separate metadata checkpoint,
never a partially published library. Successful artwork validations are cached by file stamps.
HLS bridge selects only the chosen stream after probing; rebuild the private bridge.

Prefetch the next eligible encoded track near the end of playback; use completed RAM data
or stream immediately when unavailable. Repeat One reuses the current encoded cache.
Completed next-track prefetch data is retained during pause if the target is unchanged;
incomplete reads are cancelled and can be retried after resume.
L1 selects the previous track without restarting the current one; Repeat Off stops at
queue boundaries. Recheck the OS backlight on input to avoid losing the first post-wake key.
Settings > Audio & Equalizer > Pause between tracks (Off by default) offers 0.25, 0.5, 0.75,
1, 1.5, 2, 2.5, 3, 4, 5, 7.5 or 10 seconds after natural track completion, including Repeat One.
Existing whole-second settings are migrated to milliseconds automatically. Manual skips
and direct selection never wait. During a delay, Play/Pause cues the next track paused;
resume plays it immediately. Clearing/changing the queue cancels a pending delay to avoid
starting the wrong entry. Delays use monotonic time and leave the UI responsive. The estimated
remaining DSP or shared-ring audio is accounted for; audible silence remains approximate.

Auto update library (Settings > Library Management, default On) validates both Music and
Media/Music at startup, reusing cached tags for unchanged paths, sizes and timestamps.
Turn it Off to use the cached index until a manual rescan. A missing cache is built once.
The first validation after upgrading from v5 reads metadata once to establish file stamps.

Version 1.5.3 starts MP3 radio after 16 KB (about one second at 128 kbps) instead of 64 KB, for
stations that send no audio in advance. HTTP 5xx answers are retried like timeouts. The bundled
KEXP address is now the station's own 160 kbps AAC stream. Own stations can be added in
`data/my-stations.m3u`, which updates leave alone. RedAmp creates it with instructions at start.
An invalid line in a station list is skipped instead of hiding the whole list.

Version 1.5.2 fixes a crash (double free) when a damaged or mislabelled MP3 or WAV file, or an
unreadable MP3 radio stream, could not be opened. The track is now skipped like other formats.

Version 1.5.1 keeps the last picture on the screen at exit instead of a black one, and the
launcher's picture until the first frame at start. launch.sh runs the crash cleanup only when a
marker was left behind. Artwork loads on a worker thread, so a large cover no longer holds up
keys. A key press redraws once, plus one frame after 0.6 seconds, instead of at 30 FPS for
0.6 seconds. Use `make player`; FFmpeg and wrapper ABI are unchanged.

Version 1.4.0 adds foreground encoded-file caching for native codecs (16 MiB cap, memory
headroom and streaming fallback), opt-in screen-off battery CPU limits with audio-pressure
recovery, automatic screen-off, OS-owned backlight observation, conditional waveform generation,
less frequent screen-off housekeeping and dirty settings writes. Position checkpoints are
five minutes apart; explicit saves remain atomic. Use `make player`; FFmpeg and wrapper ABI
are unchanged. See App/RedAmp/README.md for policy details and limitations.

Version 1.3.2 fixes queue Remove/Move targeting across track changes and Controls help,
invalidates stale library Options after rescans, removes abandoned atomic-write files older
than one hour at startup, and removes the redundant shoulder hint from Library home.

Version 1.3.1 adds Y tap to return to Library home, preserving Y + Up/Down paging and
keyboard actions. Previous track no longer restarts playback after three seconds. Shuffle
retains three passes in RAM and supports bidirectional Repeat All navigation; Repeat Off
remains finite. Includes the original controls PNG and corrected R2 cover regression.
Use `make player`.

Version 1.3.0 moves view navigation to L2/R2, retains L1/R1 track switching and direct seek,
and uses SELECT for Options. Hold Y with Up/Down for paging in lists; sustained Up/Down
accelerates scrolling. Controls help loads a bounded, user-supplied 640 x 480 PNG from
`help/controls.png`, without pausing playback. Playback strip typography has 3 more pixels
of clearance above its progress line. MENU release and SELECT + START still exit. The
v1.2.2 audio pipeline and the existing RedAmp visual style are unchanged. Use `make player`.

Version 1.2.2 separates foreground audio decoding/EQ from output using a 512 ms float PCM
queue, with 8192-frame prefill and condition-variable waits. Volume and balance are applied at
output time; track switches, stop and successful seeks invalidate queued PCM. Pause retains
queued PCM and EOF waits for all PCM to be submitted. The game-music shared ring is unchanged.
The output thread requests higher scheduling priority than the decoder. Audio diagnostics and
an optional existing-limit performance governor are available in Settings. Native codec quality
and the ARM optimization flags are unchanged. Use `make player` and update App assets.

Version 1.2.1 refines Now Playing typography, adds a cached antialiased artwork fallback,
standalone Modern EQ, bolder playback strips, Library Views shortcuts and direct Settings Quit.
Use `make player`.

Version 1.2.0 introduces four destinations, a Modern/Winamp Now Playing appearance,
explicit queue actions, a Library grid, and grouped Settings. `ui_route.inc` holds the
new route renderers and input dispatch; audio and networking remain unchanged.
Use `make player`. The Route B controller regression replaces legacy shortcut tests.

Version 1.1.15 preserves the play queue when A plays an individual Library track. It reuses
an existing entry or appends the selected track, without clearing the rest of the queue.
Y still explicitly plays the collection. Rebuild with `make player`.

Version 1.1.14 replaces the shared text keyboard with QWERTY, Shift, international characters
and symbols. UTF-8 playlist names and Unicode case-insensitive search are supported.

Version 1.1.13 adds indexed Library Search, antialiased favorite hearts, confirmed queue clearing,
and single-file Folder playback with A (Y still plays the folder). Rebuild with `make player`.

Version 1.1.10 adds persistent Allow insecure HTTPS (default Off) for native radio, covers and
private FFmpeg live/HLS streams. It suppresses NTP when enabled and propagates the chosen TLS
policy to nested HLS requests. Rebuild with `make player` and `make ffmpeg-audio`; the latter
updates the cached private FFmpeg source in place. Cover requests are paced at 1.5 seconds and
503/429 retries use 5/15/30-second backoff and Retry-After handling. Long server delays end the
batch without recording a negative-cache miss.

Version 1.1.9 keeps the radio spectrum still and shows Loading radio... until decoded audio
reaches output. Downloaded artwork and missing-cover records use album artist and album title
keys. Generic folder artwork is suppressed in mixed-album directories.

Version 1.1.8 starts a silent shared NTP worker at launch when online with an invalid clock.
Changing stations cancels only the wait, not synchronization. Superseded playback requests no
longer publish errors or completion events. Radio logs HTTP type, bytes and decoder results.

Version 1.1.7 skips clock synchronization without a usable network interface and default route.
Paused radio stations are restored without opening a network connection. Automatic cover
fetching stays quiet on network/time failures. NTP uses silent bounded fallbacks, including a
minimal direct SNTP client if system tools fail, and logs each attempt.

Version 1.1.6 shares bounded automatic NTP synchronization between the radio and cover workers.
HTTPS verification remains enabled. Radio reports detailed errors and stops certificate retries.
Artwork downloads survive navigation, distinguish processed albums from saved images, and report
completion or failure. Manual fetching bypasses earlier negative-cache records. The host suite
simulates NTP fallback/cancellation/deadlines, redirects, cover errors and artwork display after
switching to the Player. No system clock changes are made by host builds or tests.

Version 1.1.5 replaced the fixed UI polling cadence with input/deadline waits and 30 FPS
animations. Static views redraw only on visible changes, and the scaled skin main window is
cached with regional updates. The Player footer includes the hold-X visualizer shortcut.
Stay-awake ownership is stored in /tmp with a two-second retry limit, and cover misses are loaded
once per fetch and compacted. OSS requests six 8 KB fragments; the game-music ring is unchanged.

This directory contains the RedAmp player, codec bridge, audio wrapper, build scripts and
host regression tests. The archive follows the MiniCinema-style `App/` and `src/` layout.

Version 1.1.0 introduced `covers.c` (threaded MusicBrainz/Cover Art Archive fetcher),
a two-slot artwork cache, variable list fonts and progress bars, and a stop-on-first-error
radio handler.
Host cover tests run against local mock endpoints; no production credentials are required.

On a source-only VM, no `App/` tree is required. Running `make` builds the game-audio wrapper,
private ARM dependencies, player and private FFmpeg audio libraries into the source tree.
`make wrapper`, `make player`, `make arm-deps` and `make ffmpeg-audio` work independently.

Use `make host` for desktop tests and `make test` for the regression suite. ARM builds need
MiniCinema's cross-compiler or Zig setup and the FFmpeg 4.4.8 tree at
`/root/workspace/ffmpeg-4.4.8`. See `docs/BUILDING.md`, `docs/ARM_DEPENDENCIES.md` and
`docs/FFMPEG_AUDIO.md`. The host executable is not a Miyoo binary.

The application assets, required font files, default RedOnion skin and licenses are in
`App/RedAmp/` within the complete source archive.

For this update, `make player` rebuilds every modified player component. The v1.1.10 ARM FFmpeg libraries and the corrected game-audio wrapper can stay in place
if already compiled and installed. Real device, TLS and cover-download behavior still need testing.
