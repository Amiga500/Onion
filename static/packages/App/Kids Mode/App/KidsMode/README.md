> **RedOnion port.** This is Veuks' Kids Mode
> (https://github.com/Veuks/onion-kids-mode, commit f3629f4), built into
> RedOnion. While Kids Mode is armed, RedOnion shows its launcher in place
> of MainUI and launches the games chosen there itself, as from MainUI. Kids
> Mode's keymon behaviour is part of RedOnion's keymon, so there is no
> separate keymon and no boot hook in `.tmp_update/startup` any more. A small
> script in `.tmp_update/checkoff` saves the play time used at a shutdown.
> Everything below about using Kids Mode still applies.

# Kids Mode for Onion OS

Kids Mode combines games, videos and audio in one simple, protected launcher
for the Miyoo Mini and Miyoo Mini Plus. It is designed for young children:
large artwork, a small set of useful controls, automatic resume, an optional
session timer, and a PIN-protected parent menu.

The existing `v1.0.0` release remains published under the former **Kids Mode
Deluxe** name. Its install archive is still named `KidsMode-Deluxe.zip`.
The current source and all future builds use the Kids Mode name and
folders. Kids Mode is treated as a separate, clean installation; no
settings or playback state are imported automatically from the former app.

Games stay on the lower section and videos stay on the upper section. The two
sections use the active Onion theme and slide smoothly between each other.

## Highlights

- One protected app for favorite games, children's videos and audio.
- Games are taken directly from Onion's Favorites list.
- Videos, audio files and nested folders for movies, series, music or stories
  are supported.
- Automatic resume follows the real shutdown state:
  - shut down while playing and that game or video resumes;
  - shut down from a carousel and the same section and selection return;
  - switching between Games and Videos restores the last selection on each.
- Video progress is saved regularly and completed videos restart from the
  beginning the next time they are opened.
- Every folder level reopens on its own last selected item.
- Optional shared session timer from 5 to 120 minutes, or no timer.
- PIN-protected parent menu with extra time, timer removal, exit, and a
  Games-only or Videos-only lock.
- Onion-style artwork, controls, colors and menus.
- ScreenScraper Mix V1-inspired reflection on video artwork for visual
  consistency with game thumbnails.
- Separate child save profile for games; the parent's saves and states are
  restored when leaving the mode.

## Requirements

- Miyoo Mini or Miyoo Mini Plus.
- Onion OS 4.3 or newer.
- Games and media are optional. Kids Mode can start with an empty library;
  add games to Onion's Favorites and/or media files if you want them to appear.
- Onion's FFplay binary, included with normal Onion installations.

The current version was tested on real Miyoo Mini Plus hardware. Mini and Mini
V4 display sizes are supported in the code, but feedback is welcome.

## Installation

1. Download `Kids-Mode.zip` from a Kids Mode release, or use the
   `Kids-Mode-build` artifact while testing the current source. The
   historical `v1.0.0` release remains available as `KidsMode-Deluxe.zip`.
2. Extract the ZIP.
3. Copy the included `App` and `Media` folders to the root of the SD card,
   merging them with the existing folders. Do not delete other content already
   stored in `Media`. The application path must be:

   ```text
   /mnt/SDCARD/App/KidsMode/
   ```

4. Optionally add the games intended for the child to Onion's Favorites list.
5. Add videos and audio to the included category folders as described in the
   Media section below.
6. Reinsert the SD card, refresh the Apps list or reboot, then open
   **Apps → Kids Mode**.
7. On first launch, choose and confirm a four-digit PIN. Then, on every
   launch, **Start Kids Mode** asks for the profile (Main or Guest) and the
   session timer (or `OFF`); X opens **Controls & tips**. Starting shows a
   reminder of how to leave: hold SELECT + START in the carousel, enter the
   PIN, then choose **Exit Kids Mode**. **Reminder** in the parent menu's
   **Other options** turns that reminder off (and back on); the choice is
   kept.

Kids Mode remains active after a reboot until it is exited through the
parent menu.

PIN, timer state, selections and playback positions are stored under
`Saves/KidsMode`.

### Clean installation and manual file move

Exit the previous mode through its parent menu before replacing it. Back up
the SD card, then remove any former `App/KidsMode`, `App/KidsModeDeluxe` or
`App/SuperKidsMode` folder. Also remove the former `Saves/kidmode` folder:
on the SD card, `kidmode` and `KidsMode` are the same name, so leaving it in
place would reuse the former PIN, timer and state instead of starting clean.

Do **not** remove `Saves/KidsProfile`, `Saves/CurrentProfile`,
`Saves/MainProfile` or `Saves/GuestProfile`. `KidsProfile` contains the
child's game saves and remains separate from the app settings.

Copy the new `App/KidsMode` folder and launch it once. Kids Mode creates a
fresh `Saves/KidsMode` folder, PIN, timer state and playback history. Move
the videos, series folders and `Imgs` folder manually from whichever former
media folder exists:

```text
Media/VideoKidsMode        → Media/KidsMode
Media/SuperKidsMode        → Media/KidsMode
```

Move the **contents**, not the former media folder itself, to avoid creating
`Media/KidsMode/VideoKidsMode` or `Media/KidsMode/SuperKidsMode`. The old
`Saves/VideoCarousel` folder is not used and may be removed after testing.
The historical `v1.0.0` GitHub release itself is not changed.

## Media folders and local artwork

All media belongs under:

```text
/mnt/SDCARD/Media/KidsMode/
```

Supported video formats are MP4, MKV, AVI, MOV, M4V and WebM. Supported audio
formats are MP3, M4A, AAC, FLAC, OGG, OPUS, WAV and WMA. Media can be organised
through multiple folder levels. A folder appears when it contains at least one
supported file, either directly or in one of its subfolders. Entries are sorted
alphabetically.

Each directory can have its own `Imgs` folder. An image uses the same base name
as the media file beside it. Covers must be PNG files: the console's image
library cannot open JPG or JPEG. Any usual size works, a 2000 × 3000 poster too:
Kids Mode makes it smaller, up to 8192 × 8192 pixels. Over 2048 pixels a side,
save it without interlacing. The complete
package includes four ready-to-use category folders and their 256 × 256
artwork. This organisation is recommended:

```text
Media/KidsMode/
├── Imgs/
│   ├── Movies.png
│   ├── Music.png
│   ├── Series.png
│   └── Stories.png
├── Movies/
│   ├── The Lion King.mp4
│   ├── The Visitors.mkv
│   └── Imgs/
│       ├── The Lion King.png
│       └── The Visitors.png
├── Series/
│   └── Ulysses 31/
│       ├── Episode 01.mp4
│       ├── Episode 02.mp4
│       └── Imgs/
│           ├── Ulysses 31.png
│           └── Episode 02.png
├── Music/
│   ├── Song 01.mp3
│   ├── Music video 01.mp4
│   └── Imgs/
│       └── Song 01.png
└── Stories/
    ├── Story 01.mp3
    └── Imgs/
        └── Story 01.png
```

For a folder cover, place an image named after that folder inside its own
`Imgs` directory. For example, `Series/Ulysses 31/Imgs/Ulysses 31.png` is used
for the Ulysses 31 folder in its parent carousel and as fallback artwork for
episodes without their own image. An exact episode image such as
`Imgs/Episode 02.png` takes priority. Folder captions show only the folder
name; movie and episode names remain below the selected image.

Artwork fallback follows the folder hierarchy. If the current folder has no
cover, Kids Mode searches its parent folders up to the category at the media
root. For example, content under `Series/Ulysses 31` can fall back to
`Series/Imgs/Series.png` when `Ulysses 31/Imgs/Ulysses 31.png` does not exist.
At every level, a folder cover may also be stored in its parent's `Imgs`
directory, such as `Media/KidsMode/Imgs/Series.png`; both layouts are inherited.

The same rule can give category folders their own artwork:
`Movies/Imgs/Movies.png`, `Series/Imgs/Series.png` or `Music/Imgs/Music.png`.
Without one, Kids Mode creates an automatic black folder card. The older
shared `Media/KidsMode/Imgs` layout remains accepted as a fallback, but local
`Imgs` folders take priority and prevent identical filenames in different
categories from sharing the wrong image.

Artwork is fitted inside a square without stretching, with black side bars
when necessary. Portrait cinema posters are recommended for movies. If no
image exists, the app creates a black card and wraps its title over up to six
balanced lines before reducing the font size.

Press A to descend into a folder and B to return exactly one level. Every
folder remembers its own last selected video or subfolder, including after a
reboot. Folder nesting is supported up to sixteen levels, which is effectively
unlimited for normal use.

## Carousel controls

| Button | Action |
| --- | --- |
| LEFT / RIGHT | Browse the current section |
| UP | Move from Games to Videos |
| DOWN | Move from Videos to Games |
| A | Launch/resume a game, play/resume a video, or open a folder |
| X | Restart the selected game or video after confirmation |
| B | Return to the previous folder level |
| Hold SELECT + START for 3 seconds | Open the PIN screen and parent menu |
| Hold Y | Show the battery level; with a timer, it alternates with the time left |
| MENU | No action in the carousel |

UP and DOWN are unavailable while a section is locked. DOWN is also disabled
inside any media folder; press B as needed to return to the media root first.

## While playing a game

The game itself keeps its normal controls. A single press of MENU saves and
returns directly to the Kids Mode carousel. RetroArch configuration and
dangerous hotkeys are hidden while the mode is active and restored on exit.

Restarting with X skips Onion's automatic resume state but does not erase
normal in-game save data.

## Media player controls

| Button | Action |
| --- | --- |
| A | Resume playback, or wake the screen during audio playback |
| B | Pause playback |
| MENU + LEFT | Rewind progressively |
| MENU + RIGHT | Fast-forward progressively |
| MENU + DOWN | Rewind 5 minutes (held: 10 minutes at a time) |
| MENU + UP | Fast-forward 5 minutes (held: 10 minutes at a time) |
| MENU + X + Y while paused | Capture the current frame for the carousel |
| Hold Y | Show the battery level; with a timer, it alternates with the time left |
| MENU alone | Save the position and return to the carousel |
| Other buttons | Ignored by the player |

Holding MENU + LEFT or RIGHT repeats the seek and increases each step from
10 seconds to 1 minute after about 1.5 seconds. It remains at one-minute steps
no matter how long the combination is held. MENU + UP or DOWN works the same
way, from 5 minutes to 10 minutes per step. A small white indicator appears at the bottom-left when
rewinding and at the bottom-right when moving forward.

Audio playback shows the selected file's artwork, or the nearest inherited
folder artwork, with a thin progress line and elapsed/remaining time. After
10 seconds without input the display changes to minimum brightness; five
seconds later the backlight turns off while playback and the timer continue.
Press A, B or MENU to restore the display. That first press only wakes it and
does not pause, resume, seek or leave the player.

During video playback, the same progress line appears while paused and while
seeking. It disappears after seeking resumes and immediately when A resumes a
paused video.

Volume and brightness shortcuts remain usable. Releasing MENU after using a
combination does not accidentally leave the video.

To create a carousel image from a video, pause with B and press MENU + X + Y
together (all three, so a capture can't happen by mistake). There is no
on-screen confirmation yet.
Kids Mode saves `Imgs/Video name.bmp` beside that video. A later capture
replaces the BMP. Captured BMP files take priority over supplied PNG
posters; deleting the BMP restores the former poster or inherited folder
cover.

## Parent menu

Hold SELECT + START for about three seconds, enter the four-digit PIN, then
choose (B in the carousel, where there is no folder to go back from, shows
this for a moment):

- **Exit Kids Mode** — restore RedOnion and return to its normal interface.
- **Switch to Main / Guest profile** — play with the other profile's games
  and saves.
- **Add play time** — add 5 to 120 minutes to the current session, or none
  to continue without a time limit.
- **Carousel settings**:
  - **Content access** — Games & Media, Games only or Media only.
  - **Media folders** — show or hide Movies, Music, Cartoons, Series and
    Stories.
- **Other options**:
  - **Save/load states** — let the child use RetroArch's save and load
    state hotkeys, or keep them locked.
  - **Video overlay** — a screen effect over videos: Off (default), LCD grid
    or Scanlines. Not over games or music. The two PNGs are in
    `App/KidsMode/overlays` (copies of MiniCinema's).
  - **Performance mode** — how videos are decoded, as in MiniCinema: Balanced
    (default), Speed for videos whose sound crackles (it may skip frames and
    lower the picture's quality) or Quality for normal decoding.
  - **Reminder** — the message on how to leave Kids Mode, shown before it
    starts: ON (default) or OFF.

SELECT on an item shows a short note about it, as in Tweaks; SELECT, A or B
hides it again.

B leaves the parent menu and goes back to the child interface. X opens
**Controls & tips**: the shortcuts of this README on three pages
(LEFT/RIGHT), with the carousel, the media player, games, where the media go
and how to reset a forgotten PIN. A or B goes back to the menu.

## Timer and resume behavior

The same timer is shared by games, video, audio and both carousels. When it reaches
zero, the running content closes and the child sees **Time's up!** and
**See you next time**. If that screen is left untouched for five minutes, the
device powers off cleanly.

The current floor, folder and selection are saved. Media playback is
checkpointed approximately every five seconds. A file that reaches its natural
end has its saved position cleared automatically.

There is no separate auto-resume option: resume behavior always follows the
real state at shutdown.

## PIN reset and recovery

Nothing on the SD card is permanently locked.

- **Forgotten PIN:** edit `App/KidsMode/kidmode.json`, clear `pin_hash`
  and `pin_salt`, and set `pin_plain` to a new four-digit PIN. Also delete
  `Saves/KidsMode/pin_backup.json` so the previous PIN is not restored.
- **Force exit from a computer:** delete the hidden `/.kidmode` file at the
  root of the SD card, then boot normally. At that boot RedOnion puts back
  what Kids Mode locked: RetroArch's settings, the keymap, the parent's
  saves, states and thumbnails (a message says so).
- **Log file:** `.tmp_update/logs/kidsmode.log` records startup and recovery
  information.
- **Interface failure:** after repeated launcher failures, the safety routine
  returns to normal Onion instead of creating a boot loop.

To uninstall, exit through the parent menu first, then remove
`App/KidsMode`. The optional saved state can also be removed from
`Saves/KidsMode` if it is no longer needed.

## Building from source

Every push starts the GitHub Actions workflow. It cross-compiles
`src/kidsMode`, places `kidui` and `libvcinput.so` inside
`App/KidsMode/bin`, and uploads the green artifact named
`Kids-Mode-build`.

Tagged builds additionally create `Kids-Mode.zip` and attach it to the
GitHub Release.

For a local build, copy `src/kidsMode` into an Onion source tree and use
the Miyoo Mini toolchain:

```sh
git clone https://github.com/OnionUI/Onion
cp -r src/kidsMode Onion/src/
docker run --rm -v "$PWD/Onion":/root/workspace \
  aemiii91/miyoomini-toolchain:latest \
  /bin/bash -c "source /root/.bashrc; cd src/kidsMode && make"
```

## Credits

- Original Kids Mode concept and implementation by Reddit user `u/daverad`.
- Kids Mode games-and-videos version maintained by
  [Veuks](https://github.com/Veuks).
- Built on [Onion OS](https://github.com/OnionUI/Onion) and its native UI
  components.
- Video artwork presentation inspired by ScreenScraper Mix V1.
- Developed through an AI-assisted, iterative hardware-testing workflow.

## License

GPL-3.0, matching Onion OS. See [LICENSE](LICENSE).
