# MiniCinema

**Version: 1.3.2**

**Created by Rob and Veuks.**

MiniCinema is a modern video player for RedOnion, based on FFplay/FFmpeg 4.4.8 and Veuks' KidsPlay
improvements. It targets Miyoo Mini, Mini Plus and Mini Flip.

MiniCinema uses a lightweight framebuffer browser and a separately compiled video playback engine.
The original Onion video player is not modified.

## Supported features

### Video and audio formats

MiniCinema plays a wide range of video files, with MP4 and MKV recommended for everyday use.

- **Video files:** MP4, MKV, AVI, MOV, M4V, WebM, MPG/MPEG, WMV, FLV, TS, 3GP and OGV.
- **Video codecs:** H.264 (AVC), H.265 (HEVC), MPEG-1/2/4, H.263, VP8, VP9, Theora,
  Motion JPEG and selected Windows Media and legacy codecs.
- **Audio codecs:** AAC, MP3, MP2, AC-3, E-AC-3, DTS, Opus, Vorbis, FLAC, ALAC, WMA,
  AMR (3GP), PCM and selected ADPCM formats.
- **Subtitles:** External SRT files, including language-tagged files, and embedded text
  subtitles. ASS lines shown at the same time are stacked, and drawings are left out. Bitmap
  subtitles and advanced ASS styling are not supported.
- **Unsupported video codecs**, such as AV1, are not started: the browser names the codec instead.

Compatibility depends on the combination of container, codecs and encoding settings.
Not every file using a supported extension will play smoothly.

### Playback quality and performance

- Optimized video playback for the Miyoo Mini, Mini Plus and Mini Flip, with improved audio
  buffering and CPU scheduling to improve playback at stock CPU frequencies.
- Three performance modes: Quality for normal decoding, Balanced (default) for efficient
  playback, and Speed for demanding videos, with possible reductions in image quality and
  motion smoothness.
- Three scaling options: Bicubic, Bilinear (default) and Fast Bilinear.
- Four display modes: Fit, Fill, Stretch and Original.
- Optional experimental CPU boost for demanding files, disabled by default.

**For the best experience:** Use MP4 with H.264 video at up to 640x480 (640x360 for widescreen),
the original constant frame rate and AAC stereo audio. Higher-resolution videos and more
complex codecs can be considerably harder to decode. See the Recommended video format section
for encoding settings and conversion guides.

### Core playback features

- Automatically resume videos from where you left off, with a short rewind for context.
- Quick and accelerated seeking, chapter navigation and a selectable chapter list.
- Six playback modes: single video, play in order, repeat video, repeat directory, shuffle
  and shuffle repeat. Automatic transitions include a cancelable five-second countdown.
- Previous/next video shortcuts, restart, pause and single-frame stepping.
- Adjustable playback information display and direct-file launch from external launchers.

### Audio and subtitles

- Switch between available audio and subtitle tracks during playback.
- Set preferred audio and subtitle languages for automatic track selection.
- Adjust audio and subtitle timing to correct synchronization.
- Customize subtitle size, position, visibility and font.
- Optional Dialogue boost to make quiet speech easier to hear and soften loud effects.

### Video library and previews

- Fast folder-based browser with a customizable video directory.
- Sort videos by name or modification date, with quick letter, date and page navigation.
- View playback progress, completed videos, failed videos and folder video counts.
- Optional PNG artwork previews (up to 4096x4096 and 8 MiB), with manual or automatic
  capture from the video itself.
- Remember the last browsed folder, selected item and scroll position.
- Restart or delete videos and remove empty folders, with confirmation.

### Controls and customization

- Configurable playback shortcuts, including shoulder buttons and a customizable X button.
- Full A/B swap using RedOnion's shared menu preference, with matching button hints.
- Optional transparent PNG screen overlays and bezels.
- Support for an in-app Controls Help image in both the browser and player.

### Power and battery

- Pause and resume around supported device standby and wake operations.
- Adjustable automatic screen dimming while paused.
- Sleep timer with timed and end-of-video options.
- On-demand battery display and optional low-battery warnings.
- Experimental playback resume after a controlled shutdown.

### Advanced features

- Live playback statistics, including codec, resolution, frame rate, dropped frames,
  audio/video synchronization and CPU usage.
- Optional diagnostic logging for troubleshooting.

## Controls and shortcuts

### Playback controls

| Button | Action |
| --- | --- |
| A | Resume if paused; reveal progress while playing (optional pause shortcut) |
| B | Pause; next B exits if enabled, otherwise show progress while paused |
| POWER (short) | Pause and blank; resume on wake if previously playing |
| LEFT / RIGHT | Seek back/forward 10 seconds; hold to seek repeatedly, then faster |
| UP / DOWN | Tap for +/-5 minutes; hold for repeated +/-10-minute jumps |
| L1 / R1 | Optional previous / next chapter (disabled by default) |
| L2 / R2 | Optional previous / next video (disabled by default) |
| Hold Y | Show battery level while held; release to hide immediately |
| START (release) | Cycle Fit, Fill, Stretch and Original, if shortcut enabled (default On) |
| SELECT (release) | Open or close the playback options menu |
| MENU (one tap) | Return to the MiniCinema browser |
| MENU (double tap) | Exit MiniCinema to RedOnion MainUI |
| START+SELECT | Immediate exit to RedOnion MainUI |
| X | Configurable action, default Off; see Settings > Controls |

### Browser controls

| Button | Action |
| --- | --- |
| UP / DOWN | Previous / next entry; wraps between first and last |
| A | Open folder or play selected video (resume if possible) |
| X | Browser Actions: restart, delete or sort videos |
| SELECT | Open browser Settings menu |
| START | Toggle video PNG previews on/off (saved globally) |
| B | Parent folder; at browser root, stay in MiniCinema |
| L2 / R2 | Previous / next page (8 entries; always available in browser) |
| L1 / R1 | Previous / next letter or modification-day group (always available) |
| Hold UP + L2 | First item |
| Hold DOWN + R2 | Last item |
| Hold Y | Show battery level while held; release to hide immediately |
| MENU (release) or START+SELECT | Return to RedOnion MainUI |

### Shared A/B preference

MiniCinema follows RedOnion's shared menu setting at `/mnt/SDCARD/.tmp_update/config/.swapab`.
If the flag can be opened for reading, B confirms and A goes back or cancels in the video browser,
settings, folder picker, confirmation dialogs, player menus and continuation countdown.
An empty flag is valid. Its contents are ignored, including a value of 0. Remove it to restore
the normal mapping. The browser and player read the flag each time they start, including when
returning from playback to the browser. No separate MiniCinema setting is needed.

MiniCinema also swaps the two buttons throughout playback, including pause/resume, the progress
display, the optional second-press exit and wake controls. Generated hints and Controls setting
labels follow the flag.

| Action | Normal | Swapped |
| --- | --- | --- |
| Open, select or confirm in menus | A | B |
| Back or cancel in menus | B | A |
| Resume, show progress or optional pause shortcut | A | B |
| Pause or second-press exit (if enabled) | B | A |
| Wake and resume from a dimmed or blanked screen | A | B |

Throughout this README, A and B refer to the normal mapping. When swapping is enabled, exchange
A and B in all control descriptions. The setting names
`a_pause_shortcut` and `b_second_press_exit` are unchanged for compatibility. Their actions
follow the swapped buttons. Other buttons are unchanged.

### Playback shortcuts and seeking

MENU double-tap is recognized within 320 ms. Holding MENU does not exit. A single tap
returns to the browser. MENU combined with RedOnion's system brightness shortcut does not exit
MiniCinema; brightness remains controlled by RedOnion keymon. MENU+POWER (screenshot) and
START or SELECT with L2/R2 (sound boost, brightness) are also left to RedOnion, in the browser
and in the player. In the browser, MENU exits when it is released and only if no other button
was pressed with it. Explicit MENU and START+SELECT exits
start a three-second teardown watchdog after saving the checkpoint and exit marker. B returns to the
browser on the next B press while paused if `b_second_press_exit=1` (the default),
regardless of the delay between presses. With this shortcut disabled, B shows progress
while paused instead of exiting. A always resumes a paused video.
By default, pressing A during playback only reveals progress. Enable its optional shortcut to
pause with A and resume with another A. START aspect cycling can also be disabled; the aspect
option remains available in the playback menu. START+SELECT still exits with either setting.

UP jumps forward five minutes and DOWN jumps back five minutes. Holding for 650 ms repeats
10-minute jumps approximately every 700 ms until released. Shoulder buttons do not perform
time-based seeking. If enabled chapter controls find no chapters, L1/R1 show a short message.

### Configurable shortcuts

Both shoulder pairs are always available in the browser for letter-group and page navigation.
Only their **playback** actions are disabled by default. Enable them in browser Settings >
Controls, or edit these shared preferences in `App/MiniCinema/data/player-settings.conf`:

```ini
shoulder_l1_r1=1
shoulder_l2_r2=1
start_aspect_shortcut=1
a_pause_shortcut=0
b_second_press_exit=1
x_button_action=0
```

Use `0` to disable the associated shoulder pair while playing video; missing or invalid values
also disable it in playback. Browser letter-group and page navigation remain available. Set
`b_second_press_exit=0` to disable second-B exit while paused. In playback,
L1/R1 skip chapters and L2/R2 change videos when enabled.
`start_aspect_shortcut=0` disables the START aspect toggle, while `a_pause_shortcut=1` lets A
pause and resume playback. Their default values are 1 and 0, respectively. In Controls,
`x_button_action` has these choices: Off (0), Audio track (1), Subtitles (2), Screen overlay
On/Off (3), Mute (4), Cycle overlays (5), Live stats (6), Close OSD (7), Restart video (8),
Next video (9), Next chapter (10), Exit player (11), Next frame (12), Take preview (13).

Cycle overlays includes Off as a choice; Screen overlay (3) only toggles the selected image.
Restart video asks for confirmation. Next frame works only when paused. Take preview deliberately
replaces an existing preview without confirmation and saves a clean frame without subtitles or OSD.
Exit player returns to the MiniCinema browser when launched normally, or exits the application
when launched directly. Close OSD hides temporary playback information without disabling
subtitles or the held-Y battery indicator. X always opens Actions in the browser.

### Controls Help

Both the browser Settings root and the player Playback Options main menu have a **Controls help**
entry. They automatically select the image matching the shared A/B preference.

| A/B mapping | Image path |
| --- | --- |
| Normal | `App/MiniCinema/help/controls.png` |
| Swapped | `App/MiniCinema/help/controls-swapped.png` |

Both images must be 640x480, 8-bit, non-interlaced RGB/RGBA PNG files up to 2 MB. Supply your own
artwork for each mapping. The source package does not include default images or artwork exports.
If the selected image is missing or unsupported, MiniCinema displays an unavailable message
rather than showing artwork for the wrong button mapping.

B (A when swapped) or SELECT closes help and returns to the previous menu. Other buttons are
ignored except POWER, which retains its normal sleep behavior. The player pauses while help is
open and resumes only if the video was already playing. The image never appears in previews.

## Installation

Install MiniCinema under `App/MiniCinema/` on the SD card. Normal app use needs both the
`minicinema` browser and the `minicinema-player` playback engine, along with the compatible runtime
libraries expected under `App/MiniCinema/libs/`. Direct-file playback skips the browser.

The default video directory is `/mnt/SDCARD/Media/Videos/`. Choose another SD-card directory
in Settings > Browser & previews > Video directory. The launcher requires RedOnion's existing
`fbmode` utility. It does not install or replace system libraries.

To play a file directly (for example, from a RedOnion Emu launcher), pass its path to the app:

```sh
/mnt/SDCARD/App/MiniCinema/launch.sh "/mnt/SDCARD/Media/Videos/Movie.mp4"
```

This mode does not open or require the browser executable. Normal app launches without a file
argument still open the MiniCinema browser. Playlist navigation needs a playlist from the browser.

## Playback settings

### Playback mode

Choose in browser Settings > Playback or the player's SELECT menu. LEFT/RIGHT or A changes
and saves the mode; changes during playback apply at natural EOF.

| Mode | Behavior |
| --- | --- |
| Single video (default) | Return after the selected video finishes |
| Play in order | Continue in sorted order until the last video |
| Repeat video | Restart the current video from the beginning |
| Repeat directory | Play in sorted order and wrap from the last video to the first |
| Shuffle | Play unvisited videos in random order, then stop |
| Shuffle repeat | Start a new shuffled cycle when all videos have been visited |

Shuffle counts the initially selected video and any manually visited videos in the current
session. A new shuffle-repeat cycle avoids immediately repeating the last video when possible.
Manual Previous/Next always use the sorted directory order. The five-second countdown shows
which video will play next; B cancels. All automatic modes respect the End of video sleep timer.
Other sleep timer durations continue across the whole playback session. Direct-file launches
reuse the saved playlist only when it contains the requested video; otherwise only Single video
and Repeat video are available. Sorting another directory or deleting unrelated files preserves
the saved playback playlist.
The setting `playback_mode` uses IDs 0 through 5 in the order above. Old `auto_next=0` or `1`
preferences map to Single video or Play in order unless a valid `playback_mode` is already set.

### Playback options (SELECT)

Playback Options has three pages: the main menu, Subtitles, and Video Actions. Use UP/DOWN to
navigate, A or RIGHT to open a section, and LEFT/RIGHT to adjust applicable values. SELECT closes
all pages. B returns from a section to Playback Options, or closes the main menu. The bottom
playback OSD stays hidden while the menu is open, including during adjustments. RedOnion, not
MiniCinema, draws the system volume OSD through keymon; changing that bar's colors requires a
RedOnion keymon change.

The main page contains Audio Track (only for multiple tracks), Audio Delay, Subtitles (only when
supported text subtitles exist), Aspect Ratio (current video only), Playback mode, Screen overlay,
Controls Help and Video Actions.
The Subtitles page contains On/Off, subtitle track, delay (0.1-second steps, up to 15 seconds each
way), size and position. Video Actions contains Previous Video, Next Video, Restart and Capture
Preview and session-only Live stats. A Chapter list appears when chapter metadata exists and
opens on the current chapter. Chapter titles use UTF-8-safe shortening; available font glyphs
may vary by device.
Restart and Replace preview ask for A to confirm or B to cancel. Changing Aspect Ratio
in the player never changes the browser's saved default. Undefined audio-language metadata (`und`)
is not displayed. The menu does not include a Video Information screen.

### Progress display (OSD)

Rewind notices appear on the left and forward notices on the right. The progress bar has a small
position marker for videos with a known duration. If duration is unknown, the OSD shows
elapsed time and `--:--` instead of remaining time, without a percentage marker.
The player clears the display to black as soon as its SDL renderer starts,
before media loading. The startup progress OSD is Off by default. Browser Settings can turn it
On to display immediately after the first video frame; initial timing values may be inaccurate
until synchronization settles. Pressing A or seeking still brings up the OSD when requested.

`startup_osd_immediate=0` (default) disables the automatic startup progress OSD entirely.
Set `startup_osd_immediate=1` to display it immediately after the first video frame; its initial
timing values may be inaccurate. This setting does not affect manually requested progress OSD.
Set OSD duration to 1, 2, 3, 5, 8 or 10 seconds (default: 2 seconds).
The OSD duration also controls the separate low-battery warning. It does not time-limit subtitles,
open menus, or the battery icon shown while holding Y.

### Display and aspect ratio

Seek and chapter notices appear in the upper right, away from the bottom progress bar. START cycles
four fixed 640x480 outputs: Fit preserves aspect with borders, Fill crops, Stretch fills without
preserving aspect, and Original centers the original pixels (cropping large sources). The browser
Settings menu chooses the default mode for new videos (Fit when unset). START only changes the
current video's mode. Changing modes rebuilds a video-filter graph, so a brief hiccup is possible.
RedOnion's `fbmode` performs display ownership changes; the launcher does not modify the system
video player or shared libraries.

## Browser Settings (SELECT)

SELECT opens Settings. Choose a section with UP/DOWN and A or RIGHT. Inside each section,
UP/DOWN selects an option and LEFT/RIGHT changes its value; A also adjusts. B goes back to the
section list, then closes the menu. SELECT also closes the menu.

| Section | Settings |
| --- | --- |
| Playback | Resume, playback mode, scaler, performance, CPU boost, aspect, OSD, overlay |
| Controls | Shoulder buttons, A/B/START shortcuts, X button action |
| Audio | Audio delay, preferred language, Dialogue boost |
| Subtitles | Default visibility, delay, size, position, preferred language |
| Browser & previews | Show previews, automatic capture, video directory |
| Power & Battery | Pause auto dim, low-battery notice, sleep timer |
| Controls help | Show the shared controls image |

Shared preferences are saved in `App/MiniCinema/data/player-settings.conf`. Missing settings use
the defaults. Changes in Browser Settings apply to subsequent videos. Scaler and default aspect
changes take effect on the next video. The default aspect is Fit (0), Fill (1), Stretch (2) or
Original (3), editable only from browser Settings. The current video's aspect, subtitle visibility
and selected audio/subtitle tracks do not replace the global defaults. Track choices are not saved.
Audio and subtitle timing, subtitle size and position, playback mode, browser previews, shortcut
preferences, resume and automatic capture settings are saved globally.

## Video library

### Video directory

The default is `/mnt/SDCARD/Media/Videos/`. To change it, open Settings > Browser & previews >
Video directory. The folder picker starts at the SD-card root.

- A opens a folder; X uses the current folder.
- B goes back, or cancels at the SD-card root; SELECT cancels.
- Y restores the default directory.

The chosen directory is saved as `video_root` in `data/player-settings.conf`. Paths must be real
SD-card directories without symlink components, and at most 750 bytes long. Hidden folders are
not shown. If the saved root is unavailable, the browser uses the default without erasing the
preference. B cannot navigate above the active root, and the root cannot be deleted. Changing
root preserves the last-played video, playlist, resume/history data and direct-file/boot resume.

### Sorting and file management

X opens Actions for the highlighted video: Restart video, Delete video and Sort videos.
Restart and permanent deletion each require a separate A confirmation; B cancels. Deletion
removes the video, its resume/END/BAD records and unshared preview PNG. External subtitles
are not deleted. For a selected folder, X offers Delete folder and Sort videos. Folder deletion
requires confirmation. An empty, non-symlink `Imgs` preview directory is removed first; all other
contents, including hidden files, subtitles and non-empty subfolders, prevent folder deletion.
The media root and symlinks are protected. Sorting remains available even when the list is
empty. Choose Name (A-Z, default), Name (Z-A),
Date (newest first) or Date (oldest first).
Date sorting uses filesystem modification time, not embedded video metadata; shoulder jumps
use UTC modification-day groups. Folders stay first in natural A-Z order in every mode.
The global sort preference is saved; manual previous/next and ordered playback follow the list.

### Browser navigation and status

The bottom-right counter shows the selected video's number within the folder (for example,
`3/12`), or the number of videos directly in a selected folder (`(n)`). Subfolders are not
counted. Folder counts are cached in RAM without writing to SD.

The browser remembers the current folder, highlighted item and scroll position on normal exit,
even if no video was played. State is saved separately from playback history and the playlist.
In the default A-Z sort order, `Episode 2` comes before `Episode 10`. Latin-1 filenames (including
å, ä, ö, Å, Ä and Ö) render with embedded DejaVu Sans glyphs; other scripts have limited coverage.

With resume enabled, the browser displays progress when duration is known, `END` for completed
videos and `BAD` for failed videos. Resume entries without a known duration show a red dot
instead of a percentage. These indicators do not require probing or decoding videos while browsing.

## Video previews

MiniCinema supports custom PNG cover art and video thumbnails in the file browser. Use START to
show or hide the preview panel. When hidden, filenames use the full list width and the browser
does not read preview images from the SD card. This preference is saved globally.

### Supported image formats and limitations

| Property | Requirement or limit |
| --- | --- |
| File format | PNG (.png) only |
| Bit depth | 8-bit PNG |
| Color types | RGB, RGBA, grayscale (with or without alpha), indexed color |
| Interlacing | Non-interlaced only |
| Maximum dimensions | 4096 x 4096 pixels |
| Maximum file size | 8 MiB (8,388,608 bytes) |
| Display area | Up to 186 x 237 pixels, preserving aspect ratio |
| Recommended landscape image | 320 x 240 pixels |
| Recommended portrait image | 240 x 320 pixels |
| Captured preview size | 320 x 240 pixels, RGB PNG |
| In-memory cache | 50 most recently accessed preview paths |

**Not supported:** JPEG/JPG, WebP, BMP, GIF, interlaced PNG, or PNG with bit depths other than 8.
Images exceeding the size or dimension limits are unsupported. Missing or unsupported artwork
shows a placeholder instead.

**Tip:** Use small PNGs close to the display size. Large images take longer to load the first time
and provide no visible benefit beyond the preview panel's resolution.

### Adding your own artwork

Create an `Imgs` folder alongside your video files. Use the same filename as the video, replacing
its extension with `.png`. Both portrait and landscape artwork are supported.

```text
Media/Videos/Movies/
    Movie One.mp4
    Movie Two.mkv
    Imgs/
        Movie One.png
        Movie Two.png
```

### Manual preview capture

During playback, open SELECT > Video Actions > Capture preview. If artwork already exists, the
option changes to Replace preview and asks for confirmation. Capture saves a clean frame without
subtitles, screen overlays or OSD. The configurable X button action Take preview can also capture
an image, but deliberately replaces existing artwork without confirmation.

Captured previews are saved as lossless 320x240 RGB PNG files in the same `Imgs/` folder. A capture
may cause a brief one-time playback interruption, particularly on a slow SD card.

### Automatic preview capture

`auto_preview_seconds=-1` (or a missing entry) disables automatic screenshots. Set it to a number
from `0` to `3600` to capture a clean frame after that many seconds of video playback, but only
when starting from the beginning and no matching PNG preview exists. Existing artwork is never
replaced. In Browser Settings, A from Off or 0 selects 5s; RIGHT progresses Off, 0, 5s, 10s,
and so on. LEFT from 0 returns to Off. Preview capture works independently of the preview panel.

### Preview cache and storage

The browser caches the 50 most recently accessed preview paths in RAM, including missing or
invalid images. Revisiting a cached item avoids reading, decoding and scaling it again.
During rapid scrolling, uncached previews are loaded after navigation settles, while cached
previews remain available immediately.
Only display-sized pixels are cached (about 8.41 MiB of pixel storage in total). The PNG decoder
samples scanlines directly without allocating a full-resolution decoded image buffer.

The cache survives folder navigation, menus and preview toggling, but is cleared when the browser
process restarts (including after playback). If artwork is changed externally while the browser
is open, reopen the browser to refresh it. The cache uses least-recently-used eviction and does
not write cache files to SD or check file modification times.

Automatic capture uses PNG Sub filtering and zlib level 1; manual capture uses level 3. Stored
DEFLATE blocks are used if zlib is unavailable. Captures are saved to a temporary `.png.tmp` file
and renamed atomically to protect existing previews from interrupted writes.

## Audio

### Audio tracks and synchronization

`audio_delay_ms` ranges from -2000 to +2000 in 100 ms steps. Positive delays make audio play later
relative to video; negative delays make it earlier. This adjusts FFplay's audio clock for video
synchronization, not the underlying audio samples. Verify lip sync and seeking on hardware.

Audio decoders request stereo output where supported, avoiding unnecessary multichannel
conversion on the Miyoo. Select Audio Track in the player menu when multiple tracks exist.
Undefined audio-language metadata (`und`) is not displayed.

### Dialogue boost

`night_mode=1` enables Dialogue boost, using a light compressor and gain to make quieter speech
more audible and soften sudden loud effects. On supported 5.1 streams it also weights the centre
(dialogue) channel in the stereo downmix, keeping all six decoded channels until the filter.
Default `night_mode=0` uses ordinary audio handling. This feature changes the sound and should
be tested with actual speakers and headphones; it is not loudness normalization.

### Preferred languages

The Audio and Subtitles Settings sections offer preferred stream language: Auto (default),
English, Spanish, French, German, Arabic, Chinese, Danish, Dutch, Finnish, Italian,
Japanese, Norwegian, Polish, Portuguese, Swedish or Turkish. When a language is absent,
FFplay falls back to its regular best-stream choice rather than disabling audio or subtitles.
The preferences are saved as `preferred_audio_language` and `preferred_subtitle_language` using
three-letter tags such as `eng`, `swe`, `nld`, `nor`, `dan`, `fin`, `zho`, `por`, `ara`, `tur`
and `pol`. Common alternate two-letter codes are recognized in language-tagged SRT filenames.
They apply to initial track selection; you can still change supported tracks in the player menu.

## Subtitles

### Supported subtitle formats

- External SRT in UTF-8 (preferred) or Windows-1252.
- Embedded text subtitles, such as MKV SubRip or MP4 mov_text.
- Bitmap subtitles (PGS, DVD/VobSub, DVB) and advanced ASS positioning/styling are not supported.

### Adding external subtitles

For an external SRT, use the video basename with `.srt` or a language suffix such as `.sv.srt`,
`.swe.srt`, `.en.srt` or `.eng.srt`. MiniCinema tries the preferred subtitle language first,
then the plain `.srt`, then another matching language-suffixed file. Longer names such as
`.pt-BR.srt` or `.en.sdh.srt` count as their language; `.forced` files are not preferred. A file
that belongs to another video in the folder is skipped: `Rocky.II.srt` is not used for
`Rocky.mp4` when `Rocky.II.mp4` exists. Windows-1252 is used only
when the file fails UTF-8 validation.

```text
Media/Videos/Movies/
    Movie One.mp4
    Movie One.srt
    Movie One.sv.srt
    Movie One.en.srt
```

External SRT takes precedence unless an embedded track is explicitly selected. When no external
SRT is loaded, supported embedded text tracks can be displayed. Preferred subtitle language is
set in Browser Settings > Subtitles; see Preferred languages for the available choices.

### Display and synchronization

Subtitles default to On for new videos, unless disabled in Browser Settings > Subtitles. Use
SELECT > Subtitles during playback to switch tracks, toggle visibility, change size or position,
and adjust subtitle delay in 100 ms steps up to 15 seconds in either direction. Visibility and
track changes are specific to the current video; size, position and timing are saved globally.
Positive delay shows subtitles later; negative delay shows them earlier. External SRT timestamps
are relative to the beginning of the video, including recordings with a non-zero start timestamp.

Subtitle cues use regular-weight system fonts with a dark backing panel. Long lines wrap by
measured pixel width without splitting UTF-8 characters, up to six displayed lines. Common SRT
timestamps, UTF-8 BOM, CRLF and files without blank lines between cues are supported. Numeric-only
dialogue is preserved. If text does not appear, enable RedOnion logging and check
`reports/last-play.log`.

### Custom subtitle font

A custom subtitle font is manual-only; add it to `data/player-settings.conf` if needed:

```ini
subtitle_font=/mnt/SDCARD/Fonts/MyFont.ttf
```

`subtitle_font` is optional. Invalid or missing fonts fall back to the default subtitle font. Only
subtitles use this custom font; the player OSD remains on its normal font and both menus keep the
embedded DejaVu font.

## Resume and playback history

When resume is enabled, periodic checkpoints are written every 15 seconds.
Pausing and exiting also save a checkpoint once the playback clock is valid. Seeking saves the
new position once the seek succeeds and the playback clock is valid. Resume positions are
relative to the beginning of the video, including recordings with non-zero start timestamps.
Seekable videos without a known duration can also retain a resume position. Each new
player launch that restores a saved position starts three seconds earlier, including after a full
shutdown or reopening from MainUI. Seeking to an earlier keyframe may increase the actual rewind.
Normal pause/resume and sleep/wake do not apply this rewind.

Resume is enabled by default. Set `remember_resume=0` to start every video from the beginning
without writing periodic position files or updating playback progress. Existing saved positions and
completed marks are retained on
SD, but hidden while this setting is off. The separate `BAD` status is still displayed.
`remember_resume=1` restores normal resume and progress behavior.

Change Remember resume in Browser Settings > Playback, or edit `remember_resume` manually in
`App/MiniCinema/data/player-settings.conf`.

A video that reaches its natural end after decoding video frames has its resume point cleared and
is marked `END`. A player failure or exit without a decoded video frame is marked `BAD`. Retrying
successfully clears `BAD`. Seeking near the end does not mark a video complete or trigger
continuation. Restarting or seeking away from the end allows normal completion and automatic
continuation again. Returning manually to the browser preserves resume progress. Replaying a
completed video and leaving partway through clears its previous `END` mark and shows the new
position.

History indexes and checkpoints are updated using temporary files to preserve the previous
contents if a write fails, for example when the SD card runs out of space.

## Performance and CPU settings

### Stock-frequency playback

Even with CPU boost Off, playback temporarily selects the performance governor when the
current governor is ondemand, conservative, schedutil or interactive. This uses the existing
CPU frequency limit, not an overclock. It can reduce audio crackling caused by CPU scheduling
and slow frequency ramp-up, at the cost of higher battery usage. The previous governor is
restored after the playback chain. Existing fixed governors and frequency limits are preserved.
The audio decoder uses a larger decoded sample queue and requests higher thread priority.
The negotiated SDL audio configuration is included in diagnostic logs.

### Video scaler

Choose Bicubic, Bilinear (default) or Fast Bilinear under Browser Settings > Playback. The scaler
controls both resizing and color conversion for the Miyoo renderer. Bicubic provides sharper
scaling at higher CPU cost; Fast Bilinear trades some sharpness for speed. The actual difference
depends on the source video and device.

Manual settings: `video_scaler=bicubic`, `bilinear` or `fast_bilinear`. The player requests BGRA
output directly, matching the Miyoo's ARGB8888 texture path; no separate color-conversion setting
is needed.

### Decoder performance modes

Performance mode is available under Browser Settings > Playback and is saved globally as
`performance_mode=quality`, `balanced` (default) or `speed`. The selected mode is evaluated
separately for each video's codec and resolution. It changes decoder settings, not the scaler or
source file:

| Decoder optimization | Balanced | Speed |
| --- | --- | --- |
| Skip loop filtering | Non-reference frames up to 720p; all above 720p | All |
| Fast decoding flag | All resolutions | All resolutions |
| Half-resolution decode | Above SD if width > 640 and codec supports it | Width/codec limit |
| Skip non-reference frames | No | Yes |

Here, "above SD" means more than 854 x 480 pixels; "above 720p" means more than 1280 x 720.
Half-resolution decoding uses the decoder's supported lowres level, never exceeding its limit;
H.264, HEVC and VP9 generally do not support it in this FFmpeg build. On supported older codecs,
it can reduce clarity, even in Speed, so it is never applied to sources 640 pixels wide or less.
Speed can reduce image quality and motion smoothness (particularly with B-frames). Balanced makes
less aggressive trade-offs without intentionally skipping frames. Quality disables the additional
decoder optimizations; actual results depend on the codec, video and device.

### CPU boost (experimental)

CPU boost (Browser Settings > Playback) is Off by default (`cpu_boost=0`). Set it to
1400, 1600 or 1800 MHz (`cpu_boost=1400`, `1600` or `1800`) to request a temporary overclock
during playback. Enabling boost or increasing the frequency requires confirmation in the app.
Lowering the frequency or turning boost off does not require confirmation.

**WARNING:** Overclocking may cause system instability, crashes, increased heat, higher battery
consumption and potential data loss. Stable frequencies vary between individual devices.
Start at 1400 MHz and increase only if needed. **1800 MHz is supported only by some Miyoo Mini
Plus units; do not use 1800 MHz on any other Miyoo model.** Even on the Mini Plus it is not
guaranteed to be stable. CPU boost is experimental; enable it at your own risk.

It uses RedOnion's `cpuclock` utility only with a recognized stock 1200 MHz CPU policy and a
supported governor.
A pre-existing overclock, fixed underclock, unknown reading or unavailable utility is left alone.
The boost stays active across automatic and manual playlist transitions. On return to the browser
or app exit, the launcher restores the stock clock and original governor only if the boosted
state is still present. Dynamic governors resume normal frequency selection. If another process
changes the clock or governor, MiniCinema leaves the changed state alone. There is no shared
clock ownership API: identical external settings cannot be distinguished from the app's own,
and an uncatchable kill or a failed clock utility can prevent immediate restoration.
Clock commands have a three-second timeout when a compatible `timeout` utility is available;
otherwise overclocking is skipped. A timeout cannot recover a device that has frozen.
A partially applied, unverified boost is recovered only under a recognized stock policy.
A temporary ownership record allows a later launch to retry recovery if the state still matches.
With system logging enabled, the launcher records the requested, previous and readback clocks.

## Power and battery

### Standby and wake

While video is playing, MiniCinema creates `/tmp/video_playing` to report playback activity to
RedOnion keymon. On versions of keymon that support this flag, it prevents idle sleep while still
allowing real suspend on POWER or when the Mini Flip lid closes. The flag is released on pause
or exit; a pre-existing flag belonging to another application is left untouched. Older keymon
versions that do not recognize `video_playing` may still apply their normal idle sleep timeout.

A short POWER press is monitored through `/dev/input/event0`. MiniCinema presents a black texture,
pauses and checkpoints without showing the pause/progress OSD. RedOnion keymon remains responsible
for the actual backlight and sleep transition. On wake, SIGCONT restores the video presentation
and resumes playback if MiniCinema paused a playing video for POWER sleep. Lid sleep can suspend
the player directly without a POWER event; a playing video is expected to continue on wake,
while an already paused video remains paused. Queued POWER events are drained on SIGCONT, with
only a brief debounce for duplicates. Standby dismisses open menus, Help and temporary OSDs,
resets held controls, and redraws a clean video frame on wake. Configured screen overlays,
subtitles and enabled Live stats remain active. For configurations without SIGSTOP, the POWER,
clock and backlight fallbacks remain. Another player key can recover a missed wake; that key is
consumed to avoid unintended seeks or exits. Hardware testing is needed on each Miyoo model.

Paused playback wakes the UI at roughly 50 ms intervals to reduce unnecessary work.

### Automatic dimming

While normally paused, the backlight dims to duty cycle 3 after the chosen pause dim interval
(default 30 seconds), then switches off 15 seconds later. Settings > Power & Battery offers
Off, 15, 30, 60, 90 and 120 seconds; Off disables both automatic steps. A while auto-dimmed wakes
and resumes immediately unless a menu is open. Other keys restore brightness without acting;
their releases are also consumed. The automatic pause dimmer does not run during POWER-initiated
sleep, where keymon controls the display. Playback, menu interaction, changes to system brightness,
or leaving the player cancel normal pause dimming.
The launcher uses `/tmp/minicinema_backlight` as a crash-recovery safety net. Device-specific PWM
paths and power events need checking on the Mini, Mini Plus and Mini Flip before public release.

### Sleep timer

Choose Off (default), 15, 30, 60 or 90 minutes, or End of video in Settings > Power & Battery.
A timed sleep timer pauses playback, saves the position and turns off the backlight. A wakes and
resumes; other controls wake the screen without resuming.

The timer continues across automatically chained videos and fires once per session, even if pause
auto dim is Off. It uses kernel uptime, including standby, so clock synchronization cannot affect
it. Timed expiry closes menus and Help and blanks the display, but does not suspend the OS.
End of video returns to the browser (or exits direct playback) instead of automatic continuation.

### Resume after shutdown (experimental)

On a controlled power shutdown, MiniCinema attempts to restore the original Onion launch command
and record whether it was showing a video or the browser. The next boot should return to that
view; videos reload their saved checkpoint when `remember_resume=1`. This uses Onion's
`cmd_to_run.sh` and `/tmp/.offOrder` behavior and remains **experimental on RedOnion**. Holding
MENU at boot and disabling Onion's auto-resume still take precedence. Normal exits do not create
a boot-resume marker, and a consumed marker is deleted immediately to avoid restart loops.

### Battery indicator and warnings

The battery indicator reads RedOnion's `/tmp/percBat` first (0-100), then
`/sys/class/power_supply/*/capacity` from a battery-type power supply. While charging,
RedOnion gives no percentage and the indicator shows a full icon with `CHG`. Unknown appears as `--%`.
The indicator is temporary in playback and browser modes. While MiniCinema runs, the launcher
creates `/tmp/hasBatteryDisplay` if absent to suppress RedOnion's separate low-battery icon. It
removes that flag on exit only if MiniCinema created it. A forced kill may leave the flag until
reboot; remove it manually only if no application is using it. Settings > Power & Battery also
provides a low-battery notice with Off (default), 5%, 10% and 15% thresholds. When enabled,
MiniCinema checks the battery every 30 seconds while playing and shows a red LOW battery icon
and percentage once per player session. Its display time uses Playback > OSD duration
(default 2 seconds). It does not pause playback.

Hold Y to display the battery level. The icon and percentage (or LOW notice) are centered
together in the dark panel.

## Screen overlays

Screen overlays are optional user-provided PNGs in `App/MiniCinema/overlays/`, exactly 640x480.
With RGBA transparency, a bezel can cover the borders of Fit mode without obscuring the picture.
Select Screen overlay under Settings > Playback or in the player's Playback Options. Both show
longer filenames and save to the same global setting. The player can switch overlays immediately
without restarting playback. The overlay is drawn above video but below subtitles and menus,
and it does not appear in captured previews.
Transparent areas are skipped, and fully opaque areas are copied efficiently. A full-screen
semi-transparent overlay can cost significant CPU time, especially in Speed mode with demanding
videos. Overlays remain available in all performance modes. X can toggle the selected overlay or
cycle through Off and all overlay files when configured.
Both overlay shortcuts work while playing or paused.

## Recommended video format

MiniCinema currently uses **software decoding** on the Miyoo. A 1920x1080 H.264 High Profile video
can lag badly even when displayed at 640x360: the full 1080p frame must still be decoded. Preparing
a compact file beforehand is more reliable than trying to play demanding sources.

Recommended final settings:

| Setting | Recommendation |
| --- | --- |
| Container | MP4 |
| Video | H.264/x264, 8-bit, 4:2:0 (yuv420p) |
| Resolution | 640x480 maximum; 640x360 for widescreen |
| Pixel aspect ratio | Square pixels (anamorphic disabled) |
| Aspect ratio | Preserve source; add black borders if needed, never stretch |
| Frame rate | Source rate, constant, usually 24/25/30 fps; do not convert to 60 fps |
| Quality | RF/CRF 20; x264 Medium; Main Profile, Level 3.1 |
| Color | Limited range; preserve the source's appropriate color space |
| Audio | AAC stereo, 48 kHz, 256 kb/s |
| Loudness target | -14 LUFS integrated, -3 dBTP true peak, LRA 7 LU |

For potentially troublesome sources, H.264 Baseline Profile can be easier to decode than Main, with
some compression penalty. 640x480 is the upper-bound recommendation, not a promise that every
codec, bitrate or unusual encode will play smoothly.

### HandBrake + Shutter Encoder workflow

Both tools are free. Encode the picture with HandBrake at RF 20, preset Medium, H.264 Main/3.1,
constant source frame rate, 8-bit 4:2:0. Disable anamorphic. To create a fixed 640x480 frame, use
sizing and border padding to preserve the picture's aspect ratio. Avoid filters except where needed
for interlaced sources. Use the source's correct color space (often BT.709 for HD).

If possible, create a **lossless FLAC 16-bit stereo, 48 kHz** intermediate audio track with 0 dB
gain and DRC disabled, downmixing 5.1 audio only when necessary. Many applications do not support
FLAC in MP4, so **MKV is the safer intermediate container**. It will be remuxed as MP4 with AAC in
the final step. If HandBrake cannot offer the intermediate format, use the FFmpeg commands below or
encode AAC directly; a lossless intermediate is an optional quality measure.

In Shutter Encoder, normalize to -14 LUFS, -3 dBTP true peak and LRA 7 LU, outputting AAC stereo at
256 kb/s and 48 kHz. Use an appropriate loudness-analysis workflow for precise results; lossy AAC
encoding can change the measured true peak slightly. For forced subtitles, burning only the forced
track into the picture is the most universally reliable option.

### FFmpeg: quick one-step MP4 conversion

Run these commands on a computer with a full FFmpeg build, **not on the Miyoo**. This command
preserves the picture inside a fixed 640x480 frame, normalizes volume in one pass, and outputs
H.264/AAC. One-pass `loudnorm` is convenient but not as precise as two-pass measurement.

```sh
ffmpeg -i "input.mp4" \
  -vf "scale=640:480:force_original_aspect_ratio=decrease:flags=lanczos,\
pad=640:480:(ow-iw)/2:(oh-ih)/2:color=black,setsar=1,format=yuv420p" \
  -c:v libx264 -preset medium -crf 20 -profile:v main -level 3.1 \
  -fps_mode cfr -color_range tv \
  -af "loudnorm=I=-14:TP=-3:LRA=7" \
  -c:a aac -b:a 256k -ar 48000 -ac 2 \
  -movflags +faststart "output-mini.mp4"
```

The above filter is shown split across shell lines using a backslash. If your shell does not
support that form, put the complete `-vf` filter on one line. `-fps_mode cfr` normally retains the
nominal input frame rate; for unusual variable-frame-rate sources, explicitly specify the original
intended rate (for example `-r 25` for 25 fps footage).

### FFmpeg: lossless intermediate, then AAC normalization

For a workflow closer to HandBrake + Shutter Encoder, make an intermediate MKV with FLAC audio:

```sh
ffmpeg -i "input.mp4" \
  -vf "scale=640:480:force_original_aspect_ratio=decrease,\
pad=640:480:(ow-iw)/2:(oh-ih)/2,setsar=1,format=yuv420p" \
  -c:v libx264 -preset medium -crf 20 -profile:v main -level 3.1 \
  -fps_mode cfr -c:a flac -sample_fmt s16 -ar 48000 -ac 2 "intermediate.mkv"
```

Normalize once, encode to AAC and copy the already compressed H.264 video without re-encoding:

```sh
ffmpeg -i "intermediate.mkv" -c:v copy \
  -af "loudnorm=I=-14:TP=-3:LRA=7" \
  -c:a aac -b:a 256k -ar 48000 -ac 2 \
  -movflags +faststart "output-mini.mp4"
```

For exact loudness targets, use two-pass `loudnorm`: first measure with `print_format=json`, then
pass the reported `measured_I`, `measured_TP`, `measured_LRA` and `measured_thresh` back to the
second pass together with `linear=true`. Check the final AAC file using a loudness meter.

## Diagnostics

### Live stats

Open SELECT > Video Actions > Live stats, or assign Live stats to the X button. The session-only
panel shows codec, resolution, FPS, decoder performance mode, scaler, dropped frames, drops per
second, audio/video difference, buffer levels, CPU usage/frequency and active overlay. Stats are
sampled twice per second only while the panel is enabled.

The CPU clock normally uses the kernel reading. Under the userspace governor, hardware readback
from `cpuclock` is attempted every five seconds. The kernel reading is shown until a result
arrives. Failed hardware readback adds `?` after the fallback frequency.

### Runtime files and logging

- `App/MiniCinema/data/`: browser state, playlist, global `player-settings.conf`, and optional
  controlled-shutdown `boot_resume` / `cmd_to_run.saved` files.
- `App/MiniCinema/resume/`: saved positions, percentage index and completed-video list.
- `App/MiniCinema/reports/last-play.log`: current diagnostic session, when logging is enabled.
- `App/MiniCinema/reports/last-play.prev.log`: previous diagnostic session, when enabled.
- `App/MiniCinema/libs/`: compatible private SDL2 and playback runtime libraries.

Diagnostics are written only while `/mnt/SDCARD/.tmp_update/config/.logging` exists. Without
that flag, MiniCinema leaves existing reports untouched and sends diagnostics to `/dev/null`.
When enabled, `last-play.log` becomes `last-play.prev.log` before a new log is created, keeping
one prior session. Logging is optional and playback does not depend on it.

The launcher creates `data/` and `resume/` if absent, and `reports/` when logging is enabled.
It requests a 640x480, two-page framebuffer handoff through RedOnion `fbmode`.
RedOnion's runtime is responsible
for restoring the native MainUI display mode after the app exits, including on 752x560 panels.

## Build the modified player on your Linux VM

Source/build files are in `src/`. MiniCinema requires FFmpeg 4.4.8, Zig 0.14.1 and a
compatible Miyoo SDL2 port. The Zig wrappers use an `arm-linux-gnueabihf.2.28` target to pin the
glibc ABI. The default Zig executable is `/root/workspace/zig-0.14.1/zig` in the persistent
VM/container workspace.

The runtime `libSDL2-2.0.so.0` used with MiniCinema is an SDL **2.0.20** Miyoo rebuild supplied
through **Veuks' Kids Mode**. Its source lineage is Rparadise-Team's fork of Steward-Fu's port:

- FFmpeg: https://ffmpeg.org/releases/ffmpeg-4.4.8.tar.xz
- Miyoo SDL2 fork: https://github.com/Rparadise-Team/sdl2_miyoo_new
- Original Miyoo SDL2 port: https://github.com/steward-fu/sdl2
- Kids Mode: https://github.com/Veuks/onion-kids-mode

The identified SDL2 rebuild uses Zig 0.14's Clang/LLD (LLVM 19.1.7), the Miyoo Mini MI_GFX video
renderer and **OSS `/dev/dsp` audio**, which follows RedOnion's `libpadsp`/audio-server path rather
than direct MI_AO output. Its renderer supports 640x480 RGB565/ARGB8888 textures. The exact SDL2
source commit and original build recipe are not documented; this package does not rebuild SDL2.

If needed, install the download tools before obtaining Zig 0.14.1 in the Linux build environment:

```sh
apt-get update
apt-get install -y curl xz-utils ca-certificates
```

Place Zig 0.14.1 in `/root/workspace/zig-0.14.1/`, using a persistent workspace mount to keep it
across container recreation. From the MiniCinema source directory containing `Makefile`, run:

```sh
make all
make check
```

`make all` builds the browser, then the FFmpeg player.

The build script has default locations for FFmpeg, SDL2 and Zig; set `FFMPEG_SRC`, `SDL2_ROOT` and
`ZIG_BIN` to override them on another Linux environment. `SDL2_ROOT` supplies the development
headers and SDL_image/SDL_ttf libraries; `SDL2_LIB_DIR` overrides which SDL2 shared library is
used for linking. Without that override, the script searches the local SDL2 tree and may select a
different Steward-Fu prebuilt with direct MI_AO audio. For consistent OSS audio behavior, link
against the same compatible SDL2 rebuild that will be installed in MiniCinema's private `libs/`.
The `minicinema` browser and `minicinema-player` playback engine are produced in `src/`; install
both under `App/MiniCinema/`.
`libminivsync.so` is no longer used since 1.3.1, and an old copy in `App/MiniCinema/libs/` can be
deleted. It waited for the screen refresh before each page flip, which already waits, and so dropped
frames. `make vsync` still builds it for tests. The build script restores the original FFmpeg
`fftools/ffplay.c` and the temporary include files on completion. MiniCinema does not install
binaries or replace global RedOnion libraries.

## AI-assisted development

MiniCinema has been developed with AI assistance for implementation, interface changes, debugging
and documentation. Project maintainers direct development and carry out hardware tests.
AI-generated changes can contain mistakes and are subject to the same review as other code. AI
assistance does not change the licenses, copyright notices or credits of upstream work.

## License and credits

**MiniCinema creators: Rob and Veuks.**

MiniCinema builds on work by **Veuks**, creator of Kids Mode and KidsPlay, including its playback
improvements and display synchronization. Thank you to Veuks for publishing the source:
https://github.com/Veuks/onion-kids-mode. That project distributes a GPL-3.0 license. MiniCinema's
new browser and subtitle components also identify themselves as GPL-3.0-or-later. See `LICENSE` for
the GPL version 3 text. These terms do not supersede licenses on third-party components.

The player is a modified **FFplay** derived from **FFmpeg**, originally written by Fabrice Bellard
and maintained by the FFmpeg contributors. The FFplay source preserves its LGPL-2.1-or-later
notice. MiniCinema builds against FFmpeg 4.4.8, with libraries linked statically into
`minicinema-player`. The included build script does not enable FFmpeg's optional GPL or nonfree
components. The `libx264` encoder used in the conversion examples is a *desktop encoding tool*; it
is not an external library linked into MiniCinema's playback engine.

The SDL2 runtime used with MiniCinema is the SDL **2.0.20** Miyoo rebuild distributed with
Veuks' Kids Mode, from https://github.com/Rparadise-Team/sdl2_miyoo_new (a fork of Steward-Fu's
https://github.com/steward-fu/sdl2). Its audio backend is OSS `/dev/dsp`, not Steward-Fu's MI_AO
backend. The SDL2 zlib notice is supplied in `SDL2-license.txt`. Retain the notices applicable to
the actual SDL2 build, its port changes, and any separately distributed SDL_image/SDL_ttf and
FreeType libraries; the fork's own repository also contains licensing information.

MiniCinema's embedded, pre-rasterized DejaVu Sans glyphs use the DejaVu/Bitstream Vera font terms;
see `DejaVu-font-notice.txt`. The player also uses font files provided by the installed system. See
`FFmpeg-LGPL-2.1.txt` and `SDL2-license.txt` for the corresponding supplied notices.

### Source availability and redistribution

When distributing a compiled MiniCinema player, also provide the corresponding MiniCinema source,
the exact FFmpeg source version, the changes to FFplay and the build instructions/configuration.
Because the FFmpeg libraries are **statically linked**, check the LGPL requirements for providing
relinkable application objects or another compliant means of rebuilding and relinking with a
modified LGPL library. Merely including the LGPL text, or linking to an upstream download, is not
by itself a complete compliance strategy. The official FFmpeg checklist is at
https://ffmpeg.org/legal.html.

The SDL2 port and any redistributed runtime libraries also need their corresponding license notices
and, where applicable, source/relinking materials. In particular, prebuilt graphics and firmware
libraries (including SwiftShader/EGL/GLES and SigmaStar `libmi_*` components) must be checked
individually for provenance and redistribution rights. MiniCinema's source licenses alone do not
authorize redistribution of vendor binaries. An installation using libraries already supplied by
the device is different from packaging those binaries for redistribution.

This section summarizes upstream license information and practical distribution considerations; it
is not legal advice. Contributors and redistributors should review the actual licenses of the
specific source revisions and binaries they provide.
