<!-- One line per paragraph or list item: GitHub releases turn every line break into a visible break. -->
# 🧅🔴 RedOnion 4.5.1 beta 9 (tester): Open MainUI 1.2.0 rc3, theme styles, a faster screen recorder, Kids Mode redone and Random Game on a card

> ⚠️ **Always back up your SD card before updating!** At least copy `Roms`, `Saves`, `BIOS` and `Screenshots` to your PC.

> 🧪 **Testers only.** This build is for the RedOnion testers (testers OTA channel). Devices on the **beta** and **stable** channels are not offered it. Please report what you find.

RedOnion is still a personal-use build. It is **not** a replacement for Onion and **not** an official release. It runs on the Miyoo Mini, Mini+, Mini v4 and Mini Flip.

Beta 9 brings Open MainUI 1.2.0 (rc3) with its new keyboard, a faster screen recorder, and the look and the small things you meet every day: a new Theme style option, Kids Mode redone in the new look, Random Game on a card, the battery in every app's header, two questions that keep you from losing changes by mistake, and many texts and icons tidied. Everything from the previous beta is still here; below is what changed since.

## 🆕 New in 4.5.1 beta 9

### 🏠 Open MainUI 1.2.0 (rc3, by robcodedev)

- **The new RedOnion look** throughout, and a **new keyboard** (Wi-Fi password and the other text fields): cursor, Select All, Shift and Caps Lock.
- **Settings:** the Wi-Fi row shows the address or the connection status, and Left/Right turn Wi-Fi off and on there, as on the Wi-Fi page. Settings, About and the Wi-Fi page count their rows (3/8).
- **Apps:** the selected app's long description scrolls.
- **Fixes:** neogeo.zip is no longer listed as a game (Refresh roms to update an existing list); turning Wi-Fi on or off says so when it fails, and can be tried again; OK and CANCEL centred in confirmations; under the SELECT menu, confirmations and messages the whole screen is darkened, the footer's corners too.

### 🎬 Screen recorder

- **Tweaks › Tools › Screen recorder… › Profile:** **High quality** (full size, sharpest, for menus and apps), **Native fast** (full size, light on the game; the default), **Balanced** (75 % size) and **Performance** (half size, smoothest).
- **Frame rate:** Auto (the profile's) or 10 to 30 frames a second; it is now how often the screen is captured, and the video no longer repeats frames (60-70 % of them were copies).
- **CPU boost** (on by default): 1600 MHz while recording, kept when a game sets its own speed (it dropped back to 1200 MHz), and back to the usual speed when the recording stops.
- **MENU+A** (hold 2 seconds to start or stop) now works whichever of the two you press first: with A a moment before MENU it did nothing.

### 🎨 Theme style (Silky RedOnion)

- **Tweaks › Look and feel › Theme style**, under Accent color: **Classic** (the theme as it was), **Tinted** (a little of the accent colour in the background, the bars and the home cards), **Focus** (only the selected home card in colour, the others grey, a background lighter in the middle) and **Minimal** (no cards on the home screen: the icons alone, a soft halo behind the selected one). With every accent colour, red too.
- **Tinted, Focus and Minimal have a rounded bottom bar**, apart from the screen's edges, and SELECT menus rounded at every corner; Classic keeps the theme as it was.
- Accent color and Theme style only change Silky RedOnion: with any other theme they are greyed out and the theme keeps its own colours.

### 🐞 Fixes

- **Package Manager:** B with changes not applied yet asked nothing and dropped them. It now asks "Discard N changes?" (B KEEP, A DISCARD).
- **Clock:** B or MENU with the time changed left without saving. They now ask "Discard the new time?" (B KEEP, A DISCARD); START still saves.
- **The update's screens:** the last question no longer shows technical lines ("vtpath = /dev/vc/2"…), and every screen's text is on the left.
- **Random Game** (GLO and the app) no longer shows the picture alone, small, with no text or buttons: see Apps below.
- **GameSwitcher:** MENU pressed right after going back to the game from the GameSwitcher was ignored for about a second. It now opens the GameSwitcher again.
- **Volume and brightness:** the panel flickered in games, where the game draws over it. Now the panel is shown in the menus and apps (Tweaks › Look and feel › Volume/brightness indicator: Bottom or Top) and the edge bar in games; the GameSwitcher shows the panel.
- **Scraper:** NOT FOUND stayed at 0 when a game failed for another reason (a CD image too big for a checksum, a failed request…), and a game could be counted twice. Each game now counts once, and every failure as not found.
- **Scraper:** the last screen of a source said "A CLOSE", and A went on to the next source, so the scraping seemed to start over. It now says which source is next: **A NEXT** goes on, **B STOP** ends the scraping.
- **Scraper, Delete media of deleted games:** the screen stayed black while it looked for the files and deleted them. It now shows a waiting screen.
- **Scraper, Scrape favorites:** a game that already had its cover and only got Game Info media (a manual, for example) was counted nowhere: FOUND said 0. It now counts as found.
- **Scraper, faster on games already done:** no 2-second wait after each game in Scrape favorites, one game is taken from its own path instead of searching the whole console folder (that search also scraped other games whose name contained it), and the list of media ScreenScraper doesn't have is read once per game.
- **Keyboard** (Search, Rename ROM, the scraper login): the cursor and backspace move by whole letters (Y deletes the whole "é" of "Pokémon"), and text that can't be drawn no longer crashes the screen.

### 🧸 Kids Mode

- **Redone in the new look:** the PIN boxes as in Clock (rounded, in the accent colour, the digit centred between its arrows), a note on every row, SELECT INFO in the parent menu, the play timer in the header, "< > PAGE" on Controls & tips, ">" on the rows that open a page, "Off" instead of "OFF", icons in the header of every page.
- **No empty grey bar** at the bottom of "No favorite games yet" and "Time's up".
- **KidsPlay** has the video overlays and the progress bar in the accent colour.

### 🧩 Apps

- **Random Game on a card:** the game's picture, its console and its name, with **A PLAY**, **X ANOTHER** (another game) and **B CANCEL**.
- **The battery in every header** of the new-look apps: Package Manager, Themes, Activity Tracker, AudioTune, Button Lab, DisplayCal, Clock and the others.
- **The volume panel** (in the menus and apps) is in the accent colour, mute in grey; the edge bar, the one shown in games, keeps Onion's green and red, so the volume stays apart from the brightness (white). With another theme both keep Onion's green and red.
- **Scraper:** the ScreenScraper login uses RedOnion's keyboard (the Search one); B leaves the values as they were.
- **File Explorer** in the accent colour: the selection and the lines in two shades of it, instead of old Onion's purple.
- **Rob's apps** (AudioTune, Button Lab, DisplayCal, SD Card Doctor): messages and names in sentence case, one EXIT on the main page, the battery in DisplayCal's header, no repeated lines in Button Lab.
- **RedOnion Battery Monitor** and the new-look apps: no text smaller than 16 px.
- **Seven apps** (AudioTune, Button Lab, DisplayCal, MiniCinema, Mixtape, RedAmp, SD Card Doctor) take their icon from `Icons/Default/app`, so a theme can give them its own.

### 🖌️ The new look

- **Silky RedOnion:** the app icons in RedOnion's red, with seven new ones in the theme's style; an icon for the Saturn.
- **Tweaks › Look and feel › SELECT INFO in the footer:** a switch to hide the SELECT INFO hint, in Tweaks, the game menu (GLO) and Kids Mode; SELECT still opens the note. The word in the SELECT pill is now centred on its letters. The notes box also follows "Notes under the list" in the game menu (GLO) and Kids Mode.
- **Tweaks › Carousel look › Console size:** the size of the selected console's picture (Full, 85%, 70%, 50%).
- **The "< >" buttons** of Themes, Activity Tracker and Clock are accent pills, as every other button.
- **Texts:** "On"/"Off" instead of "ON"/"OFF" (the Wi-Fi switch in Settings too), "A TYPE" on the keyboard, "Back up saves and settings", "Canceled", "ROMs", and colons with no space before them.

## 🔧 Under the hood

- New tests for the theme styles (made for every colour, copied by the script, the option in Tweaks), the two new questions, SELECT INFO, the volume bar's colour, Kids Mode's screens, Random Game's card and the texts.
- The low-battery and charging-screen changes made after the previous beta are kept for a later beta, to be tested on their own.

## 🧪 What to test in this beta

- **Theme style:** try Classic, Tinted, Focus and Minimal with 2 or 3 accent colours; change theme and come back to Silky RedOnion; switch off right after changing the style and check the colours at the next start.
- **SELECT menu** on the home screen with Tinted or Focus: the whole screen, the bottom too, should be darkened.
- **Kids Mode:** set a PIN, use the timer, leave with SELECT+START for 3 s: the PIN must never lock you out.
- **Random Game:** from the app and from a game's menu (GLO): it should start a random game, not the one under the cursor.
- **Package Manager and Clock:** change something, press B: the question should keep or drop it as chosen.
- **Volume and brightness:** the panel in the menus, apps and GameSwitcher (Bottom and Top), the edge bar in games with no flicker; with different accent colours and with another theme.
- **Screen recorder:** record a game with Native fast and with Performance (MENU+A, both at once); is the game still smooth, and is the video?
- **Open MainUI 1.2.0:** the keyboard (Wi-Fi password), Settings' Wi-Fi row (Left/Right), confirmations, Search.
- **Scraper** with two or three sources on: the counts, and A NEXT / B STOP between sources.

## ⚠️ Known issues

- **Scraper slower than Onion's:** besides the cover, ScreenScraper also gets the Game Info media (description, 2D box front and back, 3D box, screenshot: 5 per game), and a game counts as already scraped only when it has them all, so games scraped with Onion's scraper (cover only) are looked up again. For Onion's speed, turn off the ones you don't need in Scraper › Configuration › Screenscraper: Game Info media.
- **Updating from the previous beta:** the update to beta 9 still runs the previous beta's updater, so its last screen may show technical lines ("vtpath = /dev/vc/2"…) instead of "Update applied". Press A: the update goes on normally.
- **Screen recordings in games are choppy:** the recorder encodes on the CPU, and in a game it keeps few frames a second. It is a known limit, not a bug of this build.
- **RedAmp, "Music in games":** it needs RedOnion to start games and MainUI through RedAmp's audio hook, which is not in this build: leave it **off**.
- **AudioTune in games:** the EQ outside the app is a beta and needs the exact firmware audio library it was checked against. After a restart, open and close AudioTune once to have it in games again.
- **Easy Netplay:** the hotspot uses Onion's fixed name and password on purpose, so consoles join with no code to type. Use it with people you know.
- **Low-battery icon in MainUI:** the red warning icon is not shown while MainUI runs, so it doesn't cover MainUI's own battery icon.
- **Tweaks** is in English in every language.
- **Other themes:** the new look is made for Silky RedOnion. With a light theme some Tweaks texts may be hard to read (being looked at), and the new-look apps stay red.
- **OTA security (inherited from Onion):** the updater downloads without checking TLS certificates and only verifies the size of the package.

Please report RedOnion issues on the [RedOnion tracker](https://github.com/Amiga500/Onion/issues), with your model, the version (Tweaks › About, or `.tmp_update/onionVersion/version.txt`) and the steps to reproduce. Turning on Tweaks › Advanced › Diagnostics › Enable logging and sending `.tmp_update/logs` helps a lot.

---

## 🙏 Thanks

Thanks to the Onion team and the community, whose work RedOnion sits on. Thanks to @robcodedev for Open MainUI, the ideas and choices behind the new look, MiniCinema, RedAmp, SD Card Doctor, AudioTune, DisplayCal, the faster scripts and many fixes; to ksielick for the Battery Monitor; to Veuks for Kids Mode and MiniCinema; to KyleBing for the console pictures; to SundownerSport for the GameTank core, Clyde Shaffer for the GameTank and its emulator, and tenlevels for the GameTank icon; to zazzagone for the SELECT INFO idea; to AP for the Mini Flip tests and logs; and to the RedOnion testers Machiavellian, Veuks and zazzagone.

## 🔗 Links

- Repo: https://github.com/Amiga500/Onion
- Issues: https://github.com/Amiga500/Onion/issues
- Open MainUI: https://github.com/robcodedev/onionos-mainui-opensource
- Expected behaviour is still the official guide: https://onionui.github.io/docs
