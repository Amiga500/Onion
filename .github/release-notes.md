<!-- One line per paragraph or list item: GitHub releases turn every line break into a visible break. -->
# 🧅🔴 RedOnion 4.5.1 beta 7 (tester): the new look on every theme, notes for every Tweaks option, a sturdier keymon, the installation at your brightness

> ⚠️ **Always back up your SD card before updating!** At least copy `Roms`, `Saves`, `BIOS` and `Screenshots` to your PC.

> 🧪 **Testers only.** This build is for the RedOnion testers (testers OTA channel). Devices on the **beta** and **stable** channels are not offered it. Please report what you find.

RedOnion is still a personal-use build. It is **not** a replacement for Onion and **not** an official release. It runs on the Miyoo Mini, Mini+, Mini v4 and Mini Flip.

Beta 7 is a review of the new look of beta 6: every RedOnion screen and text checked again, the look tried with all the themes of OnionUI/Themes, and fixes from an independent review of the parts that matter most. Everything from beta 6 is still here; below is what changed since.

## 🆕 New in 4.5.1 beta 7

### 🎨 The new look on every theme

- **Every theme, not only Silky RedOnion:** Tweaks and RedOnion's own screens were drawn with all 248 themes of OnionUI/Themes and fixed where they did not work. Title bars with a logo or picture on the left (TechDweeb Orange, OOSFC, MiNook Mini, Cards…) keep it clear: the title starts after it, shrinks or is cut with "…" when it does not fit, and a theme that hides its title keeps its bar as it is. On the 80 themes whose selection picture is see-through or an outline, the selected row now shows. On light and coloured themes the icons, the words on the selection and the descriptions use the theme's own text colour, so they can be read.
- **Settings icons a theme lacks:** most themes have no Wi-Fi, Themes or Tweaks icon for Settings (or the stock white one), which stood out among theirs. When a theme is applied, those icons are now made in the colour, size and place of the theme's own. The theme itself is not changed: they go into your profile's theme overrides and are removed when you pick another theme. Thanks to robcodedev for the idea of doing it in Themes.
- **Accent colour:** green, gold and graphite join the six of beta 6, in rainbow order. Tweaks shows a preview of the selection and the A, B and X buttons while you choose, and applies the colour once when you leave the page (it took 1-2 seconds at every step).
- **Long option names scroll about 5 times faster** and smoothly in Tweaks: only the scrolling row is redrawn.
- **Icons:** Backup and Kids Mode in the Silky RedOnion style, a new alarm-clock icon for Clock.
- **Quick Guide:** "< > PAGE" in the footer, pages turned with LEFT/RIGHT, one background colour.

### ⚙️ Tweaks

- **Every option has a note** that says what it does: **SELECT** shows it, and "[SELECT] INFO" is shown whenever the selected option has one. The notes window centres its title and wraps the text to its width; the same in the prompt and in Kids Mode.
- **Clearer names:** "Theme" instead of "-" for the options a theme sets itself (fonts, sizes, alignment, labels…), "Turn on at" / "Turn off at" for the timers, "not connected" for the IP address, the tools by their names (Make CUE files, Make M3U files…) instead of their scripts' names.
- **Buttons:** the held-button delay and repeat moved here from Game lists › Scrolling (they are for all of MainUI). Accent colour is the first option of Look and feel.
- **Tweaks can no longer lock itself out:** of its three ways in (the Apps tab, the SELECT menu entry and L1+R1+L2+R2), the last one left on stays on.
- **Loading/saving screen:** its choices are named by what they show (Screenshot + message, Screenshot only, Black, Message only), and a new one, **None**, draws nothing.
- **Resets:** the confirmation has the name of the menu entry, and long titles fit.

### ✍️ Texts

- **The same words everywhere:** Wi-Fi (also in Open MainUI's Settings, in every language), RetroArch, "color"; RedOnion instead of Onion in Kids Mode, Telnet and PICO-8; dialog titles in sentence case (Game core, Hide game, Leave without changes?…).
- **Apps:** each description says what the app is for, with the program's name in brackets; "Display Calibration" is now "240p Test Suite" (it sat next to DisplayCal), and "RedOnion OTA Update" is in title case like the other apps.
- **Game lists:** the "~Filter" and "~Refresh roms" rows left by the List shortcuts package are gone (Refresh roms is in the SELECT menu).

### 🔄 Installation and updates

- **The installation keeps your brightness also when you update by copying the zip to the card:** the installer did not know which console it ran on, and with the settings of more than one console on the card it ran at nearly full brightness. Its display colours come from the same settings. Thanks to robcodedev for the report and the log.
- **OTA over Wi-Fi:** each step of turning Wi-Fi on is shown, and the update no longer fails when Wi-Fi takes more than 50 seconds to join (since beta 6 it gave up).

### 🛡️ Stability

- **keymon starts again by itself if it crashes**, also during sleep: before, MENU, POWER and the volume stopped working, and a crash during sleep left the console stopped with the screen off until a forced power-off. Now the console wakes up as from a normal sleep.
- **If Open MainUI keeps closing as it starts**, RedOnion switches to the original MainUI and tells you how to go back, instead of a black screen that only a PC could fix.
- **X and Y on the home screen** work right after leaving an app: X set to Search sometimes did nothing.

## 🔧 Under the hood

- The installer writes what the brightness was read from in `.tmp_update/config/.installer_display.log`, with the console's serial and the settings files on the card.
- The script tests run in the C locale, as BusyBox on the device; new tests for keymon's crash restart and sleep recovery, the Tweaks lock-out, the MainUI fallback, the installer's serial and the Settings icons (also run on all 249 themes of OnionUI/Themes).

## 🧪 What to test in this beta

- **Another theme** from Themes: open Settings and look at the Wi-Fi, Themes and Tweaks icons; then go back to your theme.
- **An update by copying the zip** to the card: the installation screens should stay at your brightness.
- **Mini Flip:** sleep with the lid, and wake, a few times.
- **Tweaks:** press SELECT on the options you use, and tell us when a note is unclear.

## ⚠️ Known issues

- **RedAmp, "Music in games":** it needs RedOnion to start games and MainUI through RedAmp's audio hook, which is not in this build: leave it **off**. Turned on, the music does not reach games or MainUI, and its background player keeps the console from suspending games on POWER.
- **RedAmp, Play during standby:** a standby started while music plays has no automatic power-off, also after the music ends. Wake the console, or switch it off, when you are done.
- **MiniCinema after a power-off:** reopening the video you were watching at the next start is still experimental.
- **Kids Mode:** the progress bar of videos and audio is still violet with every theme, and the **Video overlay** does not show yet. Kids Mode passes both to its player; the player will use them from its next build.
- **AudioTune in games:** the EQ outside the app is a beta and needs the exact firmware audio library it was checked against; on other firmware only the app's own preview uses it. It is set up when you leave AudioTune: after a restart, open and close AudioTune once to have it in games again.
- **Game Info auto scroll** after a Reinstall on a card where it was switched off stays off: switch it on in Tweaks.
- **SD card check after an OTA update:** the OTA still restarts the console without unmounting the card, so you may see a one-time "SD card check" notice. Checking the card on a PC clears it. If you see it after an update, please send `/appconfigs/shutdown_busy.log` (see below).
- **Easy Netplay:** the hotspot has the same password on every console; during a session anyone nearby who knows it can join. Use it with people you know.
- **Low-battery icon in MainUI:** the red warning icon is not shown while MainUI runs, so it doesn't cover MainUI's own battery icon.
- **Long transfers:** with nobody touching the console, a long FTP, HTTP, Samba or Syncthing transfer can be cut by the sleep timer (Settings › Sleep timer). Press a button now and then, or keep the device charging.
- **Tweaks** is in English in every language.
- **Other themes:** the new look is made for Silky RedOnion. Themes without their own popup menu backgrounds still show Open MainUI's built-in ones; making them like the theme's is the next step.
- **OTA security (inherited from Onion):** the updater downloads without checking TLS certificates and only verifies the size of the package.

Please report RedOnion issues on the [RedOnion tracker](https://github.com/Amiga500/Onion/issues), with your model, the version (Tweaks › About, or `.tmp_update/onionVersion/version.txt`) and the steps to reproduce. Turning on Tweaks › Advanced › Diagnostics › Enable logging and sending `.tmp_update/logs` helps a lot.

---

## 🙏 Thanks

Thanks to the Onion team and the community, whose work RedOnion sits on. Thanks to @robcodedev for Open MainUI, the ideas and choices behind the new look, MiniCinema, RedAmp, SD Card Doctor, AudioTune, DisplayCal, the faster scripts and many fixes; to ksielick for the Battery Monitor; to Veuks for Kids Mode and MiniCinema; to KyleBing for the console pictures; to SundownerSport for the GameTank core, Clyde Shaffer for the GameTank and its emulator, and tenlevels for the GameTank icon; to QuackWalks for the Mini Flip lid report; to ToastedLion and AP for the Mini Flip scraper freeze; and to the RedOnion testers Machiavellian, Veuks and zazzagone.

## 🔗 Links

- Repo: https://github.com/Amiga500/Onion
- Issues: https://github.com/Amiga500/Onion/issues
- Open MainUI: https://github.com/robcodedev/onionos-mainui-opensource
- Expected behaviour is still the official guide: https://onionui.github.io/docs
