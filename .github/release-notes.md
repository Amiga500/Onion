<!-- One line per paragraph or list item: GitHub releases turn every line break into a visible break. -->
# 🧅🔴 RedOnion 4.5.1 beta 9 (tester): theme styles, Kids Mode redone, Random Game on a card, the battery in every app and the volume bar in the accent colour

> ⚠️ **Always back up your SD card before updating!** At least copy `Roms`, `Saves`, `BIOS` and `Screenshots` to your PC.

> 🧪 **Testers only.** This build is for the RedOnion testers (testers OTA channel). Devices on the **beta** and **stable** channels are not offered it. Please report what you find.

RedOnion is still a personal-use build. It is **not** a replacement for Onion and **not** an official release. It runs on the Miyoo Mini, Mini+, Mini v4 and Mini Flip.

Beta 9 is about the look and the small things you meet every day: a new Theme style option, Kids Mode redone in the new look, Random Game on a card, the battery in every app's header, two questions that keep you from losing changes by mistake, and many texts and icons tidied. Everything from beta 8 is still here; below is what changed since.

## 🆕 New in 4.5.1 beta 9

### 🎨 Theme style (Silky RedOnion)

- **Tweaks › Look and feel › Theme style**, under Accent color: **Classic** (the theme as it was), **Tinted** (a little of the accent colour in the background, the bars and the home cards) and **Focus** (only the selected home card in colour, the others grey, a background lighter in the middle). With every accent colour, red too.
- **Tinted and Focus have a rounded bottom bar**, apart from the screen's edges; Classic keeps the full bar.
- **With the SELECT menu open, the bottom of the screen is now darkened too**, like the rest (a fix in Open MainUI 1.1.1, sent to its author).
- Accent color and Theme style only change Silky RedOnion: with any other theme they are greyed out and the theme keeps its own colours.

### 🐞 Fixes

- **Package Manager:** B with changes not applied yet asked nothing and dropped them. It now asks "Discard N changes?" (B KEEP, A DISCARD).
- **Clock:** B or MENU with the time changed left without saving. They now ask "Discard the new time?" (B KEEP, A DISCARD); START still saves.
- **The update's screens:** the last question no longer shows technical lines ("vtpath = /dev/vc/2"…), and every screen's text is on the left.
- **Random Game** (GLO and the app) no longer shows the picture alone, small, with no text or buttons: see Apps below.

### 🧸 Kids Mode

- **Redone in the new look:** the PIN boxes as in Clock (rounded, in the accent colour, the digit centred between its arrows), a note on every row, SELECT INFO in the parent menu, the play timer in the header, "< > PAGE" on Controls & tips, ">" on the rows that open a page, "Off" instead of "OFF", icons in the header of every page.
- **No empty grey bar** at the bottom of "No favorite games yet" and "Time's up".
- **KidsPlay** has the video overlays and the progress bar in the accent colour.

### 🧩 Apps

- **Random Game on a card:** the game's picture, its console and its name, with **A PLAY**, **X ANOTHER** (another game) and **B CANCEL**.
- **The battery in every header** of the new-look apps: Package Manager, Themes, Activity Tracker, AudioTune, Button Lab, DisplayCal, Clock and the others.
- **The volume bar** is in the accent colour (mute in grey; brightness stays white). With another theme it keeps Onion's green and red.
- **Scraper:** the ScreenScraper login uses RedOnion's keyboard (the Search one); B leaves the values as they were.
- **Rob's apps** (AudioTune, Button Lab, DisplayCal, SD Card Doctor): messages and names in sentence case, one EXIT on the main page, the battery in DisplayCal's header, no repeated lines in Button Lab.
- **RedOnion Battery Monitor** and the new-look apps: no text smaller than 16 px.
- **Seven apps** (AudioTune, Button Lab, DisplayCal, MiniCinema, Mixtape, RedAmp, SD Card Doctor) take their icon from `Icons/Default/app`, so a theme can give them its own.

### 🖌️ The new look

- **Silky RedOnion:** the app icons in RedOnion's red, with seven new ones in the theme's style; the SELECT menus rounded at every corner; an icon for the Saturn.
- **Tweaks › Look and feel › SELECT INFO in the footer:** a switch to hide the SELECT INFO hint; SELECT still opens the note. The notes box also follows "Notes under the list" in the game menu (GLO) and Kids Mode.
- **The "< >" buttons** of Themes, Activity Tracker and Clock are accent pills, as every other button.
- **Texts:** "On"/"Off" instead of "ON"/"OFF" (the Wi-Fi switch in Settings too), "A TYPE" on the keyboard, "Back up saves and settings", "Canceled", "ROMs", and colons with no space before them.

## 🔧 Under the hood

- New tests for the theme styles (made for every colour, copied by the script, the option in Tweaks), the two new questions, SELECT INFO, the volume bar's colour, Kids Mode's screens, Random Game's card and the texts.
- The low-battery and charging-screen changes made after beta 8 are kept for a later beta, to be tested on their own.

## 🧪 What to test in this beta

- **Theme style:** try Classic, Tinted and Focus with 2 or 3 accent colours; change theme and come back to Silky RedOnion; switch off right after changing the style and check the colours at the next start.
- **SELECT menu** on the home screen with Tinted or Focus: the whole screen, the bottom too, should be darkened.
- **Kids Mode:** set a PIN, use the timer, leave with SELECT+START for 3 s: the PIN must never lock you out.
- **Random Game:** from the app and from a game's menu (GLO): it should start a random game, not the one under the cursor.
- **Package Manager and Clock:** change something, press B: the question should keep or drop it as chosen.
- **Volume bar** with different accent colours, and with another theme.

## ⚠️ Known issues

- **Updating from beta 8:** the update to beta 9 still runs beta 8's updater, so its last screen may show technical lines ("vtpath = /dev/vc/2"…) instead of "Update applied". Press A: the update goes on normally.
- **Screen recordings in games are choppy:** the recorder encodes on the CPU, and in a game it keeps few frames a second. It is a known limit, not a bug of this build.
- **Volume and brightness panel (Bottom/Top style):** in games it can flicker while it is shown. The Edge bar style is not affected.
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
