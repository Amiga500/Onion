# RedAmp
Version 1.5.3

RedAmp is a music player for Miyoo handhelds, designed for RedOnion and compatible OnionOS setups.

RedAmp supports local MP3, FLAC, WAV, Ogg Vorbis, Opus and optional AAC/M4A/ALAC playback. Internet
radio supports MP3, Vorbis, Opus and optional AAC/HLS using private FFmpeg 4.4.8 libraries. It
includes equalizer, visualizers, saved playlists, favorites, artwork and an indexed music library.

## Navigation and controls

RedAmp has four destinations: Library, Now Playing, Queue and Settings. L2/R2 move to the
previous/next destination, with wraparound; the highlighted tab indicates the current view.
Library and Settings keep their position when switching away. New installations open Library with
the Modern appearance. Choose Settings > Display & Skins > Playing appearance to switch to the
classic Winamp window.
The active queue is always a separate screen, independent of the selected appearance.

| Button | Action |
|---|---|
| A | Open or play the selected track; play/pause in Now Playing |
| B | Back or cancel |
| X | Toggle favorite on a track |
| Y (tap) | Return to Library home from a Library list or folder |
| Y + Up/Down | Page up/down in Library and Queue lists |
| SELECT | Contextual Options menu |
| START | Pause/resume |
| L1/R1 | Previous/next track (keyboard: switch page) |
| Left/Right | Navigate Library grid, seek in track lists and Now Playing, or adjust settings |
| L2/R2 | Previous/next view (skin gallery: page up/down) |
| MENU (release) | Exit; recognized screenshot chords do not exit |
| SELECT + START | Exit |

RedAmp follows the shared RedOnion A/B menu preference. When
`/mnt/SDCARD/.tmp_update/config/.swapab` exists and can be opened, A and B exchange actions
throughout RedAmp, including playback controls, dialogs and the keyboard. Button hints follow
the mapping. The flag may be empty; removing it restores the default controls. RedAmp checks
it at startup and when resuming from standby. The control descriptions below use the default mapping.

Hold Up/Down in lists for accelerated scrolling. Dialogs use A/B for confirmation/cancel; the shared
keyboard retains A Type, X Erase, Y Save/Search and L/R Page. In EQ, X opens presets, A toggles
EQ, and B goes back. Open EQ and the full-screen visualizer from Now Playing's SELECT Options menu.
Settings are grouped into Audio & Equalizer, Display & Skins, Album Covers, Internet & Radio,
Power & Standby, Music in Games and Library Management. Controls help opens the shared guide;
Quit RedAmp exits directly.
Modern appearance uses a standalone equalizer; Winamp retains the classic EQ layout.

## Controls help

Open SELECT > Controls help from any main view, or Settings > Controls help. The bundled
`App/RedAmp/help/controls.png` can be replaced with a custom image: exactly 640 x 480,
8-bit RGB or RGBA PNG, non-interlaced, maximum 2 MiB. The image is shown full-screen at native
size. B or SELECT closes it; MENU (release) or SELECT + START exits RedAmp. Playback continues
while help is open. If the file is absent or invalid, an error screen explains the expected
file and format. The bundled guide includes the Y shortcut to return to Library home. With
A/B swapping enabled, RedAmp uses `help/controls-swapped.png` (which can also be customized).
If that image is unavailable, the normal guide displays a notice with the swapped actions.

## System battery indicator

RedAmp creates `/tmp/hasBatteryDisplay` when the foreground player starts, suppressing RedOnion's
blinking low-battery system overlay. It removes the marker when exiting only if RedAmp created it.
A marker created by another process is never deleted by RedAmp. The OS battery-monitoring and
critical shutdown mechanisms remain active; the marker only changes the warning display.

## Music library and Search

Library home has Artists, Albums, Songs, Folders, Playlists, Favorites, Ambient Radio,
Internet Radio and Search.
Use the directional pad to navigate its grid. RedAmp indexes up to 8192 tracks in `Media/Music`
and `Music` and caches tags in `data/library-cache-v7.bin`. It does not follow symlink directories.
Folders can browse elsewhere and open M3U/M3U8/PLS files. B goes back one level; L2/R2 change
views without losing the library position. Choose SELECT > Library views from any library screen
to jump directly to a category. The playing track is marked independently of selection.

Settings > Library Management > **Auto update library** (default On) checks both music
directories at startup for added, removed, renamed and modified tracks. Unchanged files reuse
cached metadata, and the index is not rewritten if nothing changed. Turn this setting off to
use the cached library until a manual rescan. A missing cache is built once. Upgrading from
the v5 or v6 cache requires a one-time metadata refresh for disc numbers and file stamps.
If interrupted or a directory is unreadable, a private checkpoint retains validated metadata
for the next startup without publishing a partial library. Turning automatic updates off still
requires a manual rescan to acquire new metadata.
Albums are ordered by disc and track number; unnumbered tracks follow numbered ones.

Search uses the existing index to match title, artist, album artist, album and filename, with
Unicode case-insensitive partial matching. Matching is accent-sensitive. Use SELECT > Edit search
or A when there are no results. The keyboard offers QWERTY, International and Symbols pages,
Shift, Space, and UTF-8-aware Backspace. Names and queries support up to 40 Unicode characters.

## Play queue, saved playlists and favorites

Imported playlists ignore unreadable or unsupported local files; a playlist with no usable
entries leaves the existing queue intact. External playlist validation runs in a background
worker; a structural queue change during validation cancels the import. Relative local paths
are normalized, and UTF-8 BOMs are accepted. Play all starts at the beginning of the selected collection.

A on an individual track plays an existing queue entry or appends it and plays it. It never
replaces the queue. X toggles a favorite. SELECT opens the Options menu: Play next, Add to queue,
Add to saved playlist, Add all to queue, and Play all (replace queue), as appropriate. Replacing
an existing queue requires confirmation, including opening an external playlist file in Folders.
In shuffle mode, Play next starts a new shuffle sequence with the selected track next; manual
queue moves also rebuild the shuffle order. The Queue screen displays stored order, not the
randomized sequence. START pauses/resumes; shuffle and repeat apply to the active queue.
L1 always selects the previous track when one is available, rather than restarting after three
seconds. With Repeat All, shuffle can continue in either direction and retains up to three
passes in memory. An older pass is generated if you go back beyond retained history. Manual
selection, queue changes and app restart rebuild the sequence; Repeat Off remains finite.

On Queue, SELECT offers Move track, Remove from play queue, Save play queue as playlist, and Clear
play queue. Move track uses Up/Down to choose a destination and A to commit or B to cancel.
Removing the currently playing track stops playback. Clearing the queue requires confirmation.
Neither operation affects saved collections or music files.

Library > Playlists allows creating, opening, renaming and deleting named collections. Use
SELECT Options to add tracks to playlists or remove a selected saved track. Deleting a playlist
requires confirmation. Favorites and saved playlists may contain music, radio stations and Ambient Radio presets. Press X on a track to
toggle its status; a smooth heart marks favorites. Playlists and Favorites are independent of
the active queue. Names must be FAT-safe and unique ignoring case. Saved playlists are stored
in `data/playlists/*.m3u`, Favorites in `data/favorites.m3u`, the queue in `data/playlist.m3u`,
and your radio stations in `data/my-stations.m3u`.
Back up these files to retain collections. Up to 128 playlists and 10,000 tracks per collection
are supported.

## Pause between tracks

Settings > Audio & Equalizer > **Pause between tracks** adds an optional delay after natural
track completion, including Repeat One. Available durations are Off (default), 0.25, 0.5,
0.75, 1, 1.5, 2, 2.5, 3, 4, 5, 7.5 and 10 seconds. Manual skips and direct track selection
never wait.

During a delay, Play/Pause cues the next track in a paused state; resuming plays it immediately.
Changing the queue cancels a pending delay. The UI remains responsive, and the countdown shows
the remaining time. Actual audible silence depends on audio-device buffering. Existing saved
whole-second settings are migrated automatically.

## Offline Last.fm scrobbling

Enable Settings > Audio & Equalizer > **Scrobble logging** (default Off). Starting with the next
local track, RedAmp records qualifying listens in `data/.scrobbler.log` in the Rockbox-compatible
Audioscrobbler 1.1 format. It counts delivered audio, excluding seek jumps and paused time, with
an allowance for estimated device buffering. Tracks must be longer than 30 seconds; listening
for at least half the track or four minutes, whichever is shorter, qualifies. Each qualifying
play is logged once, including repeats. Screen-off playback is supported. Radio, Music in Games
and tracks with unknown duration are not logged. Disabling the setting stops new logging without
deleting the existing history.

The log is local and nothing is sent to Last.fm automatically. Copy the hidden file to your
computer and import it with a Rockbox-compatible tool such as
[rb-scrobbler](https://github.com/Jeselnik/rb-scrobbler). Keep a backup and clear or archive
submitted entries while RedAmp is closed to avoid submitting the same plays twice. Timestamps
are UTC Unix seconds; an invalid system clock is recorded as zero (the Rockbox convention),
not an invented listening date. Correct or assign dates in your importer before submitting
those entries. No API credentials, network connection or Last.fm subscription are used by RedAmp.

## Display and list text size

Settings > Display & Skins provides Modern/Winamp appearance, skin selection, scaling, classic
mini visualizer, time display and Small/Medium/Large list text sizes. Settings > Album Covers
controls artwork separately for Now Playing and Library. The Modern Now Playing view uses
large artwork, title/artist/album information, elapsed time, progress and playback status.
The Winamp appearance preserves the original classic skin window, with track details below it.

## Automatic and player album covers

Settings > Album Covers provides **Download album covers** (default Off), **Save covers in
album folders** (default Off), **Show cover on player** (default On), and
**Show covers in Library** (default On). Turning library covers off widens the list without
affecting downloaded artwork or Player covers. A manual **Fetch missing covers now** command is in
Settings > Library Management (or Library home > SELECT Options). Background fetching starts after
an indexed-library scan when enabled, pauses with the screen off, and does not run during game
music. Fetching continues when browsing or returning to the Player. To stop it, use the library
maintenance menu's **Cancel cover fetch** item. No music files are modified by a cache download.

The footer reports albums checked and images actually saved. A completion message reports saved,
existing and unavailable covers, or a clock, network, server, response or storage error. Details
are recorded in `log.txt`. A manual fetch retries earlier negative-cache entries. RedAmp does not
cache temporary network or server errors as missing artwork. Automatic downloads and radio share
one bounded NTP clock check (see Radio).

RedAmp searches MusicBrainz release groups, requiring score >=90, an artist match (ignoring case
and the prefix "The "), and a matching album title (ignoring case). It then retrieves Cover Art
Archive's `front-500`. Requests are paced at least 1.5 seconds apart. HTTP 503 (busy) and 429
(rate limiting) are retried after 5, 15 and 30 seconds, or longer if the server sends a
`Retry-After` value. If it asks for more than 120 seconds, the batch stops instead of retrying
too early. A persistently busy server is reported separately from missing artwork. The delay
is cancellable. The User-Agent identifies RedAmp, its version and the RedOnion project URL.
Cover images may have sides up to 2048 pixels, with at most 2.56 million pixels and 3 MB of
encoded data. Larger supported covers are downscaled to 256 pixels per side for display. Shared
folder, downloaded and identical embedded artwork is reused across tracks and views. Missing covers are recorded in
`data/covers/missing-v2.txt`
and retried after 30 days; expired and duplicate entries are compacted.

Artwork is keyed by album artist (or track artist if absent) and album title, not directory.
Downloads are saved atomically as `data/covers/album-<hash>.jpg`. When folder saving is enabled,
RedAmp additionally writes `redamp-<hash>.jpg` beside the representative track. A generic folder
image is used only when the directory is not known to contain conflicting albums. Embedded
track artwork takes priority over downloaded art. Tracks without a matching image remain blank.
Existing user folder images are not overwritten. Artwork is refreshed after download completion
without sharing renderer surfaces between threads. The cover worker caches successful image
validations in `data/art-validation-v1.bin` using file sizes and timestamps to avoid decoding
unchanged artwork on later runs. Failed validations are not cached; the private cache may be
deleted to force revalidation.

Modern Now Playing displays artwork at 236x236 when enabled; Winamp mode uses a smaller
cover below the classic skin. A two-slot image cache keeps browsing artwork independent
of the currently playing song. Covers load in the background; the previous one stays until the
new one is ready. When artwork is unavailable, Modern shows a smooth music-note icon.

## Skins

**Ember** is the preferred default if an authentic `Ember.wsz` is installed; otherwise RedOnion is
used. RedOnion is a CC0 Breeze Dark adaptation with burgundy `#86112B`, with brighter red controls
and selected text for contrast against dark backgrounds. The original Breeze Dark skin is preserved
unchanged. Existing saved skin choices are retained. Choose **Smooth scaling** in Settings > Display
& Skins for **Smooth** (bilinear) or **Sharp** (default; classic 2x nearest-neighbor pixels).
Filtering applies only to the Winamp player window, not library text or album artwork. Smooth
scaling may need hardware performance testing on older Mini models. RedAmp places its name on the
main player header at runtime for every installed skin, without changing the original bitmaps.
Original Ember must be obtained separately using `src/tools/fetch_cc0_skins.py`; if absent, the safe
fallback is RedOnion. See `skins/SKIN_CREDITS.md` for exact provenance and optional CC0 skin
installation.

## Radio

Add your own stations to `data/my-stations.m3u`. RedAmp creates this file with instructions the
first time it starts, and updates never change it. Write two lines for each station, then restart
RedAmp:

```
#EXTINF:-1,Station name
https://example.com/stream.mp3
```

Your stations are shown first under Internet Radio, followed by the bundled ones. An address that
is in both lists is shown once, with your name. Invalid lines are skipped and counted in the log.
The bundled `stations.m3u` is replaced by every update, so move any changes you made there to
`data/my-stations.m3u` before updating. You can also open local M3U/PLS files through Folders. When
a stream fails, RedAmp does not cycle through other stations. Temporary connection failures,
temporary server errors (HTTP 5xx) and unexpected stream endings can retry the same station twice,
with delays of two and four seconds. Pausing, changing tracks or sleep-timer expiry cancels pending
retries. Sustained playback of 30 seconds refreshes the retry allowance. Known certificate
verification failures stop retries; the player logs
the detailed reason, response type, byte count and decoder result. Cancelled station opens do not
report errors for newer requests. Redirect and HTTP error bodies are not passed to the audio
decoder. Live MP3, Vorbis and Opus use RedAmp's existing decoders. Seeking is unavailable for
live radio. While opening a station,
the top player display shows `Loading radio...` and the mini spectrum/scope stays still. The normal
display and audio
visualization return after the first decoded audio block is sent to output.

On Miyoo, an invalid clock triggers a silent NTP worker at launch if the network is usable.
Internet radio and missing artwork wait for the shared worker before networking. Changing stations
or cancelling artwork does not cancel clock synchronization.
With no usable IPv4 network interface/default route, RedAmp skips NTP and automatic cover fetches.
A previously paused radio station is restored without opening a connection; press A or START to
play it. A local route does not guarantee Internet access, so automatic cover network/time errors
are logged rather than shown as startup notifications. Manual cover fetching still reports results.

If the clock is implausible, RedAmp tries the system `ntpdate` with two time servers, then BusyBox
`ntpd` even if `ntpdate` was installed but failed. A final direct SNTP fallback to Google Public NTP
IPv4 addresses avoids dependency on the firmware utilities or DNS. The total attempt is bounded to
20 seconds, shared by network workers and followed by a 30-second failure cooldown. The worker
is stopped on application exit.
No persistent service, Wi-Fi activation or timezone changes are made. Each attempt and its result
are recorded in `log.txt`; there are no repeating synchronization popups. NTP/SNTP is
unauthenticated
and may fail if UDP port 123 is blocked. HTTP streams can still play if time sync fails; HTTPS
certificate verification is enabled by default. A manual request may report a network or date error.
AAC/HE-AAC and HLS use the private FFmpeg 4.4.8 library set in `lib/` when installed. Verified
HTTPS requires a trusted CA bundle in `cacert.pem` or an available system trust store. Certificate
verification must also cover HLS segments and AES-128 keys using the private RedAmp FFmpeg patch.
Use the v1.1.10 private FFmpeg libraries to support both HTTPS modes. Radio metadata is displayed
when supplied by the station. The bundled
`stations.m3u` contains 86 station entries. Individual live availability, regional access and codec
negotiation have not been verified on-device.

### Ambient Radio

Open Ambient Radio from Library home to choose one of ten offline presets:

- **Deep Drone**: slowly shifting open fifths with rare high tones.
- **Forest Stream**: a babbling brook of many small bubbles, with occasional birdsong.
- **Glass Lake**: high glassy tones in G lydian with a long reverb.
- **Night Rain**: steady rain with drops and puddle plinks behind soft piano.
- **Ocean Tides**: waves of varying size that build, break and wash back.
- **Quiet Space**: very sparse tones, wide pads and faint shimmering air.
- **Slow Keys**: unhurried piano phrases with a quiet pad.
- **Soft Bells**: bell tones in E major pentatonic over airy pads.
- **Tape Echo**: electric piano through a wobbling ping-pong tape delay.
- **Warm Pads**: lush, slowly changing seventh chords.

Each playback session uses a fresh random seed for timing and phrase variation.

Presets are level-matched and voiced for the built-in speaker; headphones add low-end depth.
Press A to play a preset or X to toggle it in Favorites. Use SELECT to add it to the queue. Ambient Radio generates continuous music
on the device and requires no audio files or network connection.

Volume, EQ, pause/resume and screen-off playback work as usual. The sleep timer fades ambient
audio over its final ten seconds. Ambient sessions have no fixed duration and cannot seek.
They are excluded from scrobble logging and music in games.

### Allow insecure HTTPS (optional)

In Settings > Internet & Radio, select **Allow insecure HTTPS** and press A. Default: Off. This
setting is persistent.
When enabled, RedAmp skips its NTP synchronization and disables HTTPS certificate and hostname
verification for radio and cover requests, including redirects. The updated private FFmpeg bridge
and HLS patch also disable TLS verification for live streams, nested playlists, segments and AES
keys. A trusted CA file is not required in this mode. HTTPS still uses encryption, but does not
authenticate the server: an attacker on the network could intercept or replace audio and artwork.
Only enable this setting if you accept that risk. There is no automatic insecure fallback.
Switching the setting reconnects an actively playing station and cancels a running cover batch;
start a new cover fetch if needed. Local audio is unaffected. With an invalid system date, existing
negative-cache records are not expired and new misses are not persisted until time is valid.

Raw `.aac` files use an ADTS frame-count scan to obtain an accurate duration without trusting
FFmpeg's bitrate-based guess. The background library worker scans whole files and caches validated
results in memory; playback reuses them without rereading each file. For an uncached file over 32
MiB, playback starts without a length rather than blocking for a full-file scan. An unknown or
malformed ADTS header yields unknown length, never FFmpeg's unreliable bitrate guess. The current
library cache supersedes older caches that may contain incorrect duration metadata;
the original audio file is never modified. Accurate FFmpeg AAC duration support requires the
corrected `libredamp_ffaudio.so` introduced in earlier releases.

## Optional music in games

Music in games is disabled until explicitly enabled in Settings > Music in Games. RedAmp itself does
not replace
RedOnion's `miyoo/lib/libpadsp.so`. This feature requires RedOnion's game/menu launcher to source
`redonion-launch-audio.sh` before launching the target process. The settings screen reports
unverified
RedOnion launch integration until a launcher has sourced the hook at least once. A separate **Game
music level** defaults to 70% for mixing headroom; the regular music volume setting is independent.
The feature remains experimental and needs device-specific validation. AAC/HLS playback is not
handed into games.

To recover the original audio library from an older installation which used library replacement, run
`redamp-recover.sh`. Do not delete the app before recovery succeeds. `redamp-uninstall.sh` provides
a convenient recovery entry point.

## Battery and CPU use

On the Miyoo, RedAmp waits for input or the next UI deadline with `poll()`. Animations run at
30 FPS: mini or full-screen visualizers and titles that do not fit. A key press redraws at once,
with one more frame after 0.6 seconds. Otherwise a frame is presented only when something visible
changes, such as a clock tick, progress-bar pixel, pause blink, toast or newly available data. With
the screen off, input still wakes the app immediately, and housekeeping runs about every two
seconds.
Audio completion and error events also wake the UI without waiting for its next deadline.
The scaled main skin window is cached, and only changed areas are rescaled. Host screenshot
tests retain their frame-based input cadence; a separate timed-input test exercises the new loop.

Foreground playback uses a separate audio output worker and a decoded PCM buffer of up to
512 ms to absorb temporary decoder, CPU or SD card delays. Playback starts after a short
prefill (about 171 ms of decoded audio, or the end of a shorter track). The output worker
requests higher scheduling priority than the decoder; background scans and cover fetching
run at lower priority on the Miyoo. Volume and balance are applied at output time. Pause keeps
the decoded buffer; stop, track changes and successful seeks discard it. EQ changes can take
up to the queued audio duration to be heard. The OSS output still requests six 8 KB fragments
(about 256 ms at 48 kHz stereo) and logs the actual driver response. Audio already submitted
to the device may continue briefly after pause or seek, depending on the driver. Output remains
48 kHz stereo; no new compression, limiter or resampling algorithm is used. The game-music
shared ring remains separate.

### Battery optimization

Settings > Power & Standby provides three independent controls:

- **Playback CPU policy**: Normal (default) leaves the system policy alone. Performance
  requests the performance governor during playback, never raising the existing frequency
  limit. Battery saver lowers the maximum frequency only during foreground screen-off
  playback, retaining the current governor. It selects an advertised frequency at or below
  75% of the existing maximum, never below 600 MHz or the existing minimum. If no such
  frequency is available, or the governor is fixed to userspace, it leaves the policy alone.
  Two low-buffer episodes or a starvation event restore Normal until wake or pause. The
  original maximum/governor is restored on wake (Battery saver), pause, stop or exit, with
  ownership checks and crash recovery. External changes to the modified field are preserved.
  No PLL, overclock, minimum-frequency or userspace-speed changes are made.
- **RAM track cache**: Auto (default) caches the current encoded MP3, FLAC, WAV, Ogg Vorbis
  or Opus file in RAM, up to 16 MiB. It requires at least 32 MiB plus twice the file size in
  available memory; if MemAvailable is missing it uses MemFree conservatively. Large files,
  allocation/read failures, low-memory systems, private FFmpeg codecs (AAC/M4A/ALAC), and
  live radio use the existing streaming path. Off disables caching on the next track.
  Caching is foreground-only. During the final 15 seconds of a known-duration track, a
  low-priority worker may prefetch one upcoming encoded file (another 16 MiB maximum,
  subject to the same memory reserve). It cancels if the playback order changes or the
  PCM buffer is low. Automatic transitions and L1/R1 skips use ready data or stream
  without waiting for a full read; direct selection can still cache synchronously.
  Completed prefetch data is retained while paused if the upcoming track remains unchanged;
  unfinished reads are cancelled and can be retried on resume. Repeat One can reuse the current
  encoded bytes. This reduces transition latency but does not guarantee gapless playback.
  No whole decoded PCM allocation is used.
- **Auto screen off**: Off (default), 30 seconds, 1, 3, 5 or 10 minutes. Blanks the app's
  backlight after inactivity while music plays, without pausing playback. This is separate
  from the sleep timer (which pauses audio). The existing wake controls still apply.

The player also observes an OS-owned zero PWM backlight (when exposed through the known
Miyoo sysfs path) without writing or restoring it, and suppresses rendering and waveform
collection while dark. Screen-off housekeeping is approximately every two seconds; input,
audio completion, pressure events and timers can wake it sooner. With an external blank,
the backlight is checked about once per second and again on input to avoid losing the first
post-wake key; keymon remains responsible for waking it.
Other standby implementations may not expose their screen state through that path.

Unchanged settings are no longer rewritten every minute. Changed settings and queue state
are checked every minute, explicit saves remain, and the advancing playback position is
checkpointed every five minutes and at normal exit/pause/track selection. Sudden power loss
can lose more recent position progress. Atomic replacement and fsync remain in use.

If you hear crackling, enable Settings > Audio & Equalizer > **Audio diagnostics** (default Off).
Play the affected track, then quit RedAmp and inspect `log.txt`. The `[audio-diag]` summaries
include decoded queue occupancy (frames), queue starvation events (not confirmed hardware
underruns), saturated/invalid PCM samples, maximum decode and output-write times (microseconds),
and write failures. Counters are cumulative for the session; timing maxima and occupancy
ranges are reset after each summary. DSP negotiation, scheduler results and the CPU governor
are also logged. `MA_AUDIO_DIAG=1` forces diagnostics for development. Logging is periodic, not
per audio block. Hardware output quality and battery impact still require device testing.

The mini spectrum/scope and full-screen visualizer require FFT analysis and frequent redraws,
and are particularly costly. For maximum battery life, turn **Mini visualizer** off in Settings >
Display & Skins, use screen-off playback, lower the backlight, and disable automatic cover downloads
when
unnecessary. Sharp skin rendering is also less CPU-intensive than Smooth. Actual battery savings
have not been measured. `MA_PROFILE=1` logs frame/CPU statistics, total and dark loop counts,
whole-loop CPU time,
cache loads/fallbacks and loaded KiB, settings write count and the audio pressure score.
On kernels exposing `/proc/self/io`, it also reports process-attributed storage reads/writes
for the main-loop interval. These are not measurements of SD-card electrical power or battery
runtime. Battery saver and RAM caching still require comparative tests on physical hardware.

## Screen-off playback

In Settings > Power & Standby, select **Play during standby** and press A. Default: On. This setting
is persistent.

- On: RedAmp uses `/tmp/stay_awake` while playing. With compatible keymon versions, POWER or
  closing the lid turns off the screen while music keeps playing.
- Off: RedAmp uses RedOnion's `/tmp/video_playing` activity marker instead. Compatible keymon
  versions prevent idle sleep during playback but still suspend the player on POWER or lid close.
  Playback resumes on wake. Older OnionOS versions may not recognize this marker.
- RedAmp's own **Turn screen off** option continues playback in either mode.

RedAmp releases only its own marker when paused, stopped or closed, including in its background
music service. Each marker has a separate ownership record in `/tmp`; foreign flags are retried
at most once every two seconds. On SIGCONT the foreground player resets button holds, redraws and
reconnects an active radio station. A paused station stays paused. Whether the detached music
service is suspended as well depends on the installed keymon's process-selection behavior.
Actual POWER, lid and audio-device resume behavior needs verification on the target hardware.

## Building

The source and build scripts are in `src/`; the runtime assets are in `App/RedAmp/`. On the VM,
`make` builds the ARM game-audio wrapper, dependencies, player and private FFmpeg backend, with no
App directory required there. The default FFmpeg source path is `/root/workspace/ffmpeg-4.4.8`. See
`src/docs/BUILDING.md` and `src/docs/FFMPEG_AUDIO.md`. To install, combine the assets with matching
ARM `redamp`, `libpadsp_wrap.so`, `lib/*.so*` and `cacert.pem` from the build output. Don't
distribute host x86 binaries to the Miyoo. For v1.4.5, run `make player` and `make ffbridge`,
then copy `redamp` and `lib/libredamp_ffaudio.so` to the app. The updated bridge discards
unselected audio variants during HLS playback to avoid unnecessary network and TLS work. It also
supplies disc numbers for AAC/M4A/ALAC. Older bridges still play audio but lack newer fixes. The
private FFmpeg libraries, other dependencies and game-wrapper builds can remain.
When upgrading from an earlier release, run `make ffmpeg-audio` as well for the v1.1.10 HTTPS
policy patch and bridge. Older corrected bridges work in verified mode, but explicitly insecure
live FFmpeg playback requires the updated bridge and HLS library.

## AI-assisted development

RedAmp has been developed with AI assistance for implementation, interface changes, debugging and
documentation. Project maintainers direct development and carry out hardware tests. AI-generated
changes can contain mistakes and are subject to the same review as other code. AI assistance does
not change the licenses, copyright notices or credits of upstream work.

## License and credits

RedAmp is based on MiniAmp 0.2.3 by Keith Snyder. The original MIT license and copyright, including
`Copyright (c) 2026 Keith Snyder`, are preserved in `licenses/LICENSE`. RedAmp's modifications are
also distributed under the MIT license where applicable. The original author retains copyright to
the original code; the fork does not transfer it.

The CC0 skins and third-party components have their own notices. License texts for fonts, OpenSSL
and FFmpeg and the third-party notice summary are together in `licenses/`. `skins/SKIN_CREDITS.md`
documents artwork provenance. Redistributing ARM FFmpeg and other libraries also requires the
corresponding source, build information and applicable license obligations. See
`licenses/THIRD_PARTY_NOTICES.md` and `src/docs/FFMPEG_AUDIO.md`.
