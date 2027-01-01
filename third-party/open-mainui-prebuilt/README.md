# Open MainUI, prebuilt

`MainUI` here is robcodedev's binary of **Open MainUI 2.0.0 rc2**
(1/1/2027, md5 0c7aad09..., sha256 53efe13f...), given with its source,
which is not on GitHub yet. 1.2.1, released there on 22/12/2026, is the
same binary as 1.2.1 rc8. 1.2.0 was the v1.2.0 release on GitHub
(robcodedev/onionos-mainui-opensource, commit 5c40a049, sha256
1df01754...; the same binary as rc14). The source in
`third-party/open-mainui` is still 1.1.1, and `src/openMainUI/config.sha256`
(checked only when building from that source) still matches it. Earlier binaries here were
release candidates given before their source was on GitHub (robcodedev,
1/12/2026: "if it works on your device you may use it in public
test/beta").

New in 1.2.0, from robcodedev's notes:

- Themes: support for RedOnion's new UI design; a new keyboard (cursor,
  Select All, Shift and Caps Lock). It reads `skin/icon-SELECT-54.png`
  and `skin/header/search.png`, in Silky RedOnion.
- Settings: the Wi-Fi row shows the address or the connection status, and
  Left/Right turn Wi-Fi off and on there, as on the Wi-Fi page. Settings,
  About and the Wi-Fi page count their rows (3/8).
- Apps: the selected app's long description scrolls, with the settings of
  long ROM-list titles.
- Fixes: neogeo.zip is no longer listed as a game in lists built from the
  folder; turning Wi-Fi on or off says so when it fails (and can be tried
  again); OK and CANCEL centred in confirmations; under the SELECT menu,
  confirmations and messages, the footer bar's see-through corners are
  darkened like the rest of the screen.

New in rc4 (robcodedev, 3/12/2026: "You may add it to test/beta builds"):

- Settings rows in a new order: Brightness, Menu sound, Sleep timer,
  Wi-Fi, Tweaks, Display, Themes, Change language, Shutdown, About device.
- About device: "OS version" (RedOnion's language files) and Open MainUI's
  own version.
- Optional modern dialogs, set by a theme's `config.json` `"dialog"` keys:
  style, background, titlecolor, textcolor, buttoncolor, buttonbackground,
  bordercolor, overlayopacity.
- `"externalcache": 1` in an Emu config.json marks a mixed game list
  (Search-style database), for an "All games" entry.

rc5 (4/12/2026, md5 2fb5b6b2...): the Settings rows in another order
(robcodedev). Its strings are the same as rc4's (no new texts, keys or
files). robcodedev allows it in the test/beta builds (Amiga500,
4/12/2026).

rc6 (6/12/2026, md5 b5210c29...): reads "order" in an Emu config.json,
to put consoles in the order the user chooses (robcodedev: "Have not
really tested it"). Its strings are the same as rc5's but one.

rc7 (6/12/2026, md5 6c935362...): fixes for themes such as NanoSwitch
(robcodedev: "Theme is fixed but it really needs your fixes too" for full
language support, see RedOnion's ThemeSwitcher and language changes). Its
strings are the same as rc6's.

rc8 (7/12/2026, md5 07123e2e...): console-view.json `list.row_icon`
("folder", the default; "console"; "none"); a valid row_icon wins over
`folder_icon`. With "console" each console list row shows a small icon:
the theme's consoles/small/<folder>.png, then <thumbs>/small/<folder>.png,
then the same two _default.png, then the folder icon. It never scales
them (RedOnion makes them at 75% of the folder icon's size). Its strings are
rc7's plus these and some timing counters.

rc9 (9/12/2026, md5 73f164c9...): an optional rounded style for list
previews, from `preview.json` (`style` "classic" or "rounded", `radius`,
`padding`, `color`, `opacity`; not a JSON object: previews stay classic).
It applies to the large console pictures in list mode too. A tall
`skin/preview-bg.png` runs on beneath the footer. In list mode the console
pictures are all loaded before the list is shown, as in the carousel.

rc10 (9/12/2026, md5 94266b41...): the console list's counter aligned
with two and three digits, and the shoulder buttons in the console list
(robcodedev: "Final rc this time"). Its strings are the same as rc9's.

rc11 (9/12/2026, md5 8dcf07c9...): a game counter on folders in the game
lists, counted from the list cache (type 0 rows directly in the folder,
names starting with "~" left out), and minor fixes. Its strings are
rc10's plus the count query and a "folder-count-queries" timing counter.

rc12 (10/12/2026, md5 840d9a65...): faster artwork previews when the
list wraps around, console row picture cache 64 (was 32), preview loading
failures that could disable A fixed, L/R letter jumps and Game Info
navigation over an unreadable cache page fixed, and regression tests
for them. Its strings are the same as rc11's.

rc13 and rc14 (12/12/2026): fixes from a static analysis (a missing
confirmation text falls back to English per entry, list position restore
retried over an unreadable cache page, Wi-Fi switch repeats filtered).
rc14 (md5 5c0ab34b...) was released unchanged as 1.2.0.

1.2.1 rc1 (13/12/2026, md5 fe453f5c...), from robcodedev's notes:

- Apps grid: `"apps": "grid"` in `console-view.json` (Tweaks > Home
  screen > Manage apps > Apps view), eight apps a page; an app's
  `"labelshort"` is the name under its icon. Apps are always sorted:
  `"order"` first, then by name (`.appsort` is no longer read).
- Preview width: `"width"` in `preview.json` (160 to 480), and
  `"selectedontop": true` draws the selected row over the preview
  (Tweaks > Game lists > Previews > Cover look).
- A and B swapped in its menus with `.tmp_update/config/.swapab`
  (Tweaks > Buttons > Swap A/B in menus).
- Info for apps (their description) in an app's SELECT menu; rounded
  previews; `list.settingsicons` "compact" (Silky RedOnion);
  `iconleftmargin` and `searchcolor` spellings (the old ones still work).
- Messages with one button show only that button; fixes to scrolling
  titles and to re-reading a collection.

Known in rc1 (sent to robcodedev 14/12): holding A on an app's Info
closes it and then launches the app (key repeat not latched there).

1.2.1 rc2 (14/12/2026, md5 5fbd1c03...), from robcodedev's notes:

- Flat ROM lists: `"flatlist": 1` in an Emu or RApp config.json lists
  every game of that console with no folders (Tweaks > Home screen >
  Manage consoles > Games ROM lists). With no readable cache the list
  keeps its folders.
- The game counter on folders counts the games in subfolders too.
- `MainUI --rebuild-cache (--system Emu/<name> ... | --all)` rebuilds
  ROM list caches without the screen.
- No more accidental launches when A or B is held (the rc1 issue above);
  better moves into a grid's last, incomplete row; fixes to scrolling,
  stale app Info text, the Favorite icon's position and the empty Apps
  counter; .swapab with a desktop keyboard.

1.2.1 rc3 (15/12/2026, md5 c03f9ac8...), from robcodedev's notes:

- Game Info text size: `.tmp_update/config/.gameInfoFontSize`, a number
  from 15 to 36 (Tweaks > Game lists > Game Info text > Game Info text:
  size); without it, or out of range, 3/4 of the game list's size.
- Rounded Saved Games thumbnails with a dark background in framed mode.

Same libraries and glibc 2.28 as rc2.

1.2.1 rc4 (15/12/2026, md5 51594bc5...). Compared with rc3, its strings
lose the "A: close", "B: close", "CLOSE" and "Connecting..." texts, and
gain a "folder-count-prepares" timing counter and a longer text cache
key. Same libraries and glibc 2.28 as rc3.

1.2.1 rc6 (17/12/2026, md5 129f94aa...), from robcodedev's notes (rc5,
md5 2cb1f26f..., was tried only on the Mini Plus):

- Full-width selection bars are no longer cut with a fixed-width preview.
- preview.json "enabled": false hides the preview pane (Tweaks > Cover
  look > Preview pane).
- preview.json "clipselection": true stops the selection bar at the
  preview pane (Selection background).
- preview.json "valign": "top" or "bottom" places covers and inline videos
  (Vertical alignment).

1.2.1 rc7 (18/12/2026, md5 7da50b26...), from robcodedev's notes: full
screen video previews still play with the preview pane off (Tweaks >
Previews > Preview pane). With the pane off and Video preview size Cover
there is no video. Same libraries and glibc as rc6.

1.2.1 rc8 (19/12/2026, md5 0aa8f84d...), from robcodedev's notes: the
programs Open MainUI starts for Wi-Fi (wpa_supplicant, udhcpc, the control
and power commands and the sh that starts the DHCP client) no longer get
LD_PRELOAD, so update_networking.sh's libpadsp blocker no longer restarts
them (a short "Disconnected", udhcpc without -T 1 -t 10 -A 3); every other
variable is passed on. A theme's `list.selectedcolor` (#RRGGBB) is the text
colour of the selected row in the lists drawn with the selection bar
(game lists, Settings and its pages with the value, Apps as a list, the
context menu, Change language); without it the selected row keeps
`list.color`. Both checked on the Mini Plus (Amiga500, 19/12/2026).

1.2.2 rc2 (23/12/2026, md5 32649aa2...), from robcodedev's notes:

- Rename and Hide in the game lists' SELECT menu, Restore hidden items on
  the consoles; kept in `.romoverrides.json` in the ROM folder, which is
  user data: never delete it. The names and hidden games are applied to
  `<folder>_cache6.db`, so what reads that list needs no change.
- game-menu.json `"game_info": {"layout"}`: "info", "info_activity",
  "cover_title"; without it, cover and info as before.
- Strings 419 to 426; 78 is now also the text of the Hide question.
- The mi_sys wait is skipped by MainUI too; pictures, fonts and icons load
  while the display starts.
- Wi-Fi names with special characters, passwords with " or \, 200 Recents
  kept at a launch, `/tmp/stay_awake` removed when MainUI is killed.

1.2.2 rc3 (23/12/2026, md5 6af0b162...), from robcodedev's notes; "ok for
test version":

- The first PDF manual after MainUI starts opens 1 to 2 seconds sooner.
- Carousel pictures are scaled faster.
- The Apps grid shows a theme's tiles whole: 2 px were cut at the right and
  bottom.
- preview.json "style": "rounded": the border is also drawn on the left, as
  far as there is room for the same on the right.
- Same strings, libraries and config reader (src/core/config.c) as rc2.

1.2.2 rc4 (26/12/2026, md5 9763c344...), from robcodedev's notes ("seems
stable", not much tested yet):

- Quick Menu on START, from any screen: `.tmp_update/config/quick-menu.json`
  ("enabled", "more", "items", "custom"; without it, on with its own list).
  It shows `skin/icon-START-54.png` in the main menu's footer and
  `.tmp_update/res/hotkeys.png` under Hotkey help. Strings 427 to 430.
- keymap.json: "video" for X and Y; `.romListVideoPreview` "manual" and
  "manual,fullscreen": the video preview starts only with that key.
- `.romListJumpLetter`: the letter is shown when L/R jump in a list.
- Game Info layout "cover_activity".
- Saved Games: Y deletes a save state, after a question.
- TXT walkthroughs open where they were left
  (`Saves/CurrentProfile/mainui/walkthroughs.json`).
- Damaged Recents files are recovered; a game listed twice is deleted
  properly; comments and trailing commas in preview.json; the rounded
  border and the oversized Apps tiles of rc3 fixed; videos keep up better.
- Same libraries and glibc as rc3.

1.2.2 rc5 (26/12/2026, md5 cee0265d...), from robcodedev's notes:

- Quick Menu: "hint": false in quick-menu.json takes START off the main
  menu's footer (Tweaks > Home > Tabs and menus > Quick Menu); the hint is
  in capitals. Recents, Favorites and Expert hidden from the home screen are
  not listed in it unless configured, nor are custom entries that cannot
  start. It keeps the selected game after a tool changed the list's order.
- L, R, L2 or R2 with START or SELECT no longer opens their menus.
- Keyboard letters black or white, whichever stands out on the key's
  picture (Rename and Wi-Fi password could not be read with light themes).
- Play time under an hour as "0h 6m".
- Known: the letter shown on a jump still covers the footer's outline (next
  rc). Rare: back from a tool in Search, the first result with the same ROM
  is selected; a clipped key picture can leave black letters on black keys;
  L2 pressed before SELECT still selects all the text in the keyboard.
- Same libraries as rc4.

1.2.2 rc6 (27/12/2026, md5 28e514d7...), from robcodedev's notes ("not
tested some of the news fully"):

- "position": "left" in preview.json: covers and videos on the left, titles
  beside them (Tweaks > Games > Previews > Cover look > Preview position).
- Faster start: only the keyboard table the buttons need is read, and the
  theme's pictures are loaded on both CPU cores.
- A console whose miyoogamelist.xml lists no game that is on the card shows
  its ROM files.
- Search: back to the same name when one ROM is listed under several.
- Keyboard: the letters look at the drawn part of the key only; SELECT does
  nothing while L2 or R2 is held. The box of the letter jumped to is smaller.
- Same libraries as rc5. Built from the source given with it, the binary is
  the same byte for byte.

2.0.0 rc1 (30/12/2026, md5 37ff75aa...), from robcodedev's notes; 2.0.0 is
the new name of 1.2.2:

- Themes: moving backgrounds (`particles`, `scenery`), music for each
  section, more sounds, `grid.iconpath`, `list.valuerightmargin`. The
  user's switches are in config/effects.json (Tweaks > Look > Effects and
  sounds).
- Screen saver, started by itself, by X or Y or from the Quick Menu
  (Tweaks > Look > Effects and sounds > Screen saver).
- Menu music in Settings, a volume of its own (config/.menuMusicVolume).
- Clock in the header (Tweaks > System > Date and time).
- Folder icons in Favorites and collections, `foldericons` in preview.json.
- Long names in the console grid, `grid.long_labels`.
- Statistics: A five times on Open MainUI in About device
  (config/.showStats).
- It ends as soon as keymon asks (SIGTERM), wakes half as often at rest and
  answers the buttons sooner.
- Same libraries as 1.2.2 rc6. Built from the source given with it, the
  binary is the same byte for byte.

2.0.0 rc2 (1/1/2027, md5 0c7aad09...), from robcodedev's notes:

- START can open one entry at once instead of the Quick Menu: `"direct"` in
  quick-menu.json (Tweaks > Home > Tabs and menus > START opens).
- The boot screen as the screen saver, `"show": "bootscreen"`.
- The Wi-Fi icon moves while it connects, for up to 30 seconds.
- A picture for the Quick Menu's header, `skin/header/quickmenu.png`.
- Folders named `_hidden` are left out of ROM lists.
- `clipselection` keeps the rounded end of the selection bar.
- Waits and animations no longer stall when the clock is set.
- Damaged Favorites, interrupted ROM list changes and damaged sounds are
  handled; File Manager opens FileExplorer, else Commander.
- Built from the source given with it, the binary is the same byte for byte.

Remove this folder to build Open MainUI from source again.
