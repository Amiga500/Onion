<!-- One line per paragraph or list item: GitHub releases turn every line break into a visible break. -->
# 🧅🔴 RedOnion 4.6.0 beta 2 (tester): the volume panel in games too, Open MainUI 1.2.0 rc5, Netplay's B and a round of fixes from a review

> ⚠️ **Always back up your SD card before updating!** At least copy `Roms`, `Saves`, `BIOS` and `Screenshots` to your PC.

> 🧪 **Testers only.** This build is for the RedOnion testers (testers OTA channel). Devices on the **beta** and **stable** channels are not offered it. Please report what you find.

RedOnion is still a personal-use build. It is **not** a replacement for Onion and **not** an official release. It runs on the Miyoo Mini, Mini+, Mini v4 and Mini Flip.

4.6.0 beta 2 is beta 1 with the volume and brightness indicator you choose shown in games too, Open MainUI 1.2.0 rc5, and the fixes from a review of the code that runs at every start, resume and standby. Everything from beta 1 is still here; below is what changed since.

## 🆕 New in 4.6.0 beta 2

### 🎨 Look

- **Tweaks › Look and feel › Volume/brightness indicator** now applies everywhere: with **Bottom** or **Top** the panel shows in games and DraStic too (before, games always showed the edge bar). **Edge bar** stays the default.
- **Volume/brightness bar width** is greyed out unless the indicator is Edge bar: it is the edge bar's width.

### 🏠 Open MainUI 1.2.0 (rc5, by robcodedev)

- **Settings** rows in a new order.

### 🐞 Fixes

- **Netplay:** B in its menu, "No Netplay" and the end of a session went back to the game list and then started the game. They now go back to the list.
- **A card that went read-only** (after a power cut with the card not cleanly unmounted) no longer makes the device restart over and over at boot: the SD card notice is shown.
- **A ROM with a backtick (`) in its name** starts and resumes.
- **Game core** lists only the cores that take the game's format: no more gpSP for a `.gb` game.
- **Themes:** a theme archive that could not be extracted (damaged, card full) is no longer deleted.
- **Favourites:** a favourite with `"` in its name no longer disappears after B or X in the main menu with Open MainUI.
- **Double MENU in the main menu with no game to resume** does nothing, instead of restarting MainUI (three in a row switched to the stock MainUI).
- **Standby:** every app is put back after a standby even if keymon was restarted in the middle of it, and busy sessions (Kids Mode with a video) have room for all their apps.
- **Sleep timer:** after waking from its standby, the time counts again from the wake.
- **Resume:** the game to resume is on the card before it is synced, so a power cut right after leaving the main menu keeps it.
- **Tweaks:** a new number of rows per page also forgets the saved list positions kept on the card; a blue light time out of range reads as 00:00; with the Apps tab, the SELECT menu's Tweaks entry and the hotkey all already off, the other switches can be turned off again.
- **ScreenScraper:** "API is currently down" no longer leaves the following text red.
- **From beta 9:** a volume panel chosen there (Top, or Bottom after Top) is kept by the update; it is the edge bar only when nothing was chosen.

## 🔧 Under the hood

- Every fix above has a test that fails without it; the GameSwitcher picture names and the stopping of the volume bar are checked again.
- Game core's per-format core lists are made again once, after the update.

## 🧪 What to test in this beta

- **Volume/brightness indicator** at Bottom and at Top in a RetroArch game and in **DraStic** (Mini v4 and Flip especially): is the panel right, how much does it flicker, is the game clean when it goes?
- **Open MainUI rc5:** the Settings order, and everything as in beta 1.
- **Netplay:** B at each of its questions goes back to the list.
- **Game core** on a `.gb` and a `.gba` game.
- **Standby** a few times in a game and in the menus; the **sleep timer** after a long standby.
- **Favourites** with `"` or other symbols in their names (from Game Info names), pressing B in the main menu.

## ⚠️ Known issues

- **Scraper slower than Onion's:** besides the cover, ScreenScraper also gets the Game Info media (description, 2D box front and back, 3D box, screenshot: 5 per game), and a game counts as already scraped only when it has them all, so games scraped with Onion's scraper (cover only) are looked up again. For Onion's speed, turn off the ones you don't need in Scraper › Configuration › Screenscraper: Game Info media.
- **All games** shows the games as a list, with no console name yet, and has to be rebuilt by hand after adding games.
- **Switched on with the charger plugged in** (through the charging screen): Settings › Display, the Blue Light Filter, DisplayCal and the screen recorder's pulse do nothing until the next restart. Restart without the cable to have them back. A fix is planned for a later beta.
- **Volume panel at the Bottom or Top** (Tweaks › Look and feel): now shown in games too, where it can flicker, since the game redraws the whole screen every frame; on the home screen, the page dots under it can flash for a moment. The edge bar, the default, sits on the border games never draw.
- **"Reinstall (reset settings)"** in the installer deletes DraStic's saves and savestates (`Emu/NDS/backup`, `Emu/NDS/savestates`): copy them to your PC first. A fix is being tested for the next beta.
- **Screen recordings in games are choppy:** the recorder encodes on the CPU, and in a game it keeps few frames a second. It is a known limit, not a bug of this build.
- **RedAmp, "Music in games":** it needs RedOnion to start games and MainUI through RedAmp's audio hook, which is not in this build: leave it **off**.
- **AudioTune in games:** the EQ outside the app is a beta and needs the exact firmware audio library it was checked against. After a restart, open and close AudioTune once to have it in games again.
- **Easy Netplay:** the hotspot uses Onion's fixed name and password on purpose, so consoles join with no code to type. Use it with people you know.
- **Low-battery icon in MainUI:** the red warning icon is not shown while MainUI runs, so it doesn't cover MainUI's own battery icon.
- **Tweaks** is in English in every language.
- **Other themes:** the new look is made for Silky RedOnion. With a light theme some Tweaks texts may be hard to read (being looked at).
- **OTA security (inherited from Onion):** the updater downloads without checking TLS certificates and only verifies the size of the package.

Please report RedOnion issues on the [RedOnion tracker](https://github.com/Amiga500/Onion/issues), with your model, the version (Tweaks › About, or `.tmp_update/onionVersion/version.txt`) and the steps to reproduce. Turning on Tweaks › Advanced › Diagnostics › Enable logging and sending `.tmp_update/logs` helps a lot.

---

## 🙏 Thanks

Thanks to the Onion team and the community, whose work RedOnion sits on. Thanks to @robcodedev for Open MainUI, the ideas and choices behind the new look, MiniCinema, RedAmp, SD Card Doctor, AudioTune, DisplayCal, the faster scripts and many fixes; to ksielick for the Battery Monitor; to Veuks for Kids Mode, MiniCinema and the volume bar ideas; to thomasklemenc for the Activity Tracker removal (OnionUI/Onion#1430); to DiMo for Silky; to KyleBing for the console pictures; to SundownerSport for the GameTank core, Clyde Shaffer for the GameTank and its emulator, and tenlevels for the GameTank icon; to zazzagone for the SELECT INFO idea; to AP for the Mini Flip tests and logs; and to the RedOnion testers Machiavellian, Veuks and zazzagone.

## 🔗 Links

- Repo: https://github.com/Amiga500/Onion
- Issues: https://github.com/Amiga500/Onion/issues
- Open MainUI: https://github.com/robcodedev/onionos-mainui-opensource
- Expected behaviour is still the official guide: https://onionui.github.io/docs
