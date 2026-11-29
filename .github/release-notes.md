<!-- One line per paragraph or list item: GitHub releases turn every line break into a visible break. -->
# 🧅🔴 RedOnion 4.5.1 beta 8 (tester): MENU fixed in mGBA, screen recordings that follow the game, smooth shapes, larger texts and the accent colour in more places

> ⚠️ **Always back up your SD card before updating!** At least copy `Roms`, `Saves`, `BIOS` and `Screenshots` to your PC.

> 🧪 **Testers only.** This build is for the RedOnion testers (testers OTA channel). Devices on the **beta** and **stable** channels are not offered it. Please report what you find.

RedOnion is still a personal-use build. It is **not** a replacement for Onion and **not** an official release. It runs on the Miyoo Mini, Mini+, Mini v4 and Mini Flip.

Beta 8 fixes two reported bugs, makes the new look smoother and easier to read on the device's small screen, and updates Open MainUI and MiniCinema. Everything from beta 7 is still here; below is what changed since.

## 🆕 New in 4.5.1 beta 8

### 🐞 Fixes

- **MENU no longer presses L in mGBA** (and POWER no longer presses R) after the first game (#354). RetroArch 1.22 drops the lines that turn MENU and POWER off when it saves the core's remap on exit; RedOnion now puts them back before each game. A button you remapped yourself is left as it is. Also for FCEUmm, PCSX-ReARMed, FinalBurn Neo and FB Alpha.
- **Screen recordings of games** on the Mini Flip and Mini v4 are no longer broken (#353): when a game changes the screen mode, the recorder starts a new file at the new size. A recording that goes from the menu to a game and back is now three files.
- **The testers' beta 7 was offered as an update of itself** at every check: an installed build without its commit in the version now counts as the same build as the release with it.
- **No more SD card check notice after an OTA update:** the update now unmounts the card before the restart (from the next update on: see Known issues).
- **A standby with RedAmp playing now powers off after the music ends**, as any standby: before, it stayed on until the battery ran out.
- **Long transfers are no longer cut by the sleep timer:** while files go over Wi-Fi (FTP, HTTP, Samba, Syncthing), the console counts as in use.
- **Tweaks:** the selected row is 50 px high also on the pages with the note box.

### 🔄 Updates

- **The summary before the download is readable:** it was shrunk to the smallest size by the download address. It now shows, at the theme's size and on the left, the installed and the online version, the channel, the size, the date and the **battery**, with a warning under 30% before a 450 MB download.
- **The progress screen** (scraper, download, extraction) has larger texts, and the scraper's lines no longer show the stars and spaces written for a terminal.

### 🎨 The new look

- **Smooth shapes:** the toggles, the selection and the windows in Tweaks, the Search and Filter keyboard, and DisplayCal had their round corners cut to whole pixels; their edges are now smooth.
- **The selection uses the theme's own picture**, as in MainUI, and a theme's faint shadow no longer makes it smaller.
- **Larger texts:** the status label at the top right (Working, Done, 1 change…) and the longer buttons (START, SELECT) in every app; L1/R1 and the counts in the Package Manager; the labels in Clock; the theme's details in Themes; the play counts in the Activity Tracker. The footers of Themes, Clock and the Activity Tracker show the buttons first, then the arrows, as the other apps.
- **Notes (SELECT):** the title on the left, the text in the theme's list font instead of bold italic, paragraphs closer together. The note box under the Tweaks list has a larger text and can be turned off.
- **Search keyboard:** the selected text is highlighted as in the menus, with the same space on every side, and the A and B letters sit in the middle of their circles.

### 🌈 Accent colour

- **More places follow it:** the Search and Filter keyboard, the shut-down and saving screens (the power and save icons), and the tips during an installation or update.
- **The RedOnion logo** at startup and on the waiting screens is now the same red as the theme's accent; it stays red with every accent colour.

### 🧩 Apps

- **Open MainUI 1.1.1**, built from its source.
- **MiniCinema 1.1.45:** standby and sleep timer fixes (by robcodedev and Veuks).
- **Silky RedOnion:** backgrounds for context menus of 4, 5 and 6 items.
- **Languages:** "Previous session" and "Auto save" in sentence case.

## 🔧 Under the hood

- New tests for the remap fix, the recorder's new files, the update summary, the smooth corners' coverage, the accent colour of pictures and of the Search keyboard, and the progress screen's line tidying.
- Testers' builds are made with their commit in the version (`VERSION_OVERRIDE`), as the public betas.

## 🧪 What to test in this beta

- **mGBA:** start a GBA game, close it, start it again: MENU should only open the menu.
- **Screen recorder on a Mini Flip or v4:** record from the menu into a game and back; each part should play at its size.
- **An accent colour other than red:** open Search, switch the console off, and look at the tips during the next update.
- **Scraper:** scrape a few games and read the progress screen.

## ⚠️ Known issues

- **Screen recordings in games are choppy:** the recorder encodes on the CPU, and in a game it keeps few frames a second. It is a known limit, not a bug of this build.
- **Volume and brightness panel (Bottom/Top style):** in games it can flicker while it is shown: it is drawn over the game, which sometimes shows a frame before the panel is drawn again. The Edge bar style is not affected.
- **RedAmp, "Music in games":** it needs RedOnion to start games and MainUI through RedAmp's audio hook, which is not in this build: leave it **off**. Turned on, the music does not reach games or MainUI, and its background player keeps the console from suspending games on POWER.
- **MiniCinema after a power-off:** reopening the video you were watching at the next start is still experimental.
- **Kids Mode:** the progress bar of videos and audio is still violet with every theme, and the **Video overlay** does not show yet. Kids Mode passes both to its player; the player will use them from its next build.
- **AudioTune in games:** the EQ outside the app is a beta and needs the exact firmware audio library it was checked against; on other firmware only the app's own preview uses it. It is set up when you leave AudioTune: after a restart, open and close AudioTune once to have it in games again.
- **SD card check after updating to this beta by OTA:** the update to beta 8 still runs beta 7's updater, which restarts without unmounting the card, so you may see the "SD card check" notice once. Checking the card on a PC clears it. From beta 8 on, updates unmount the card first.
- **The next update's last screen:** at the end of an update made from beta 8, the Reboot screen shows technical lines ("vtpath = /dev/vc/2"…) instead of "Update applied". Press A: the update goes on normally. Fixed for beta 9.
- **Easy Netplay:** the hotspot uses Onion's fixed name and password on purpose, so consoles join with no code to type and RedOnion can play with Onion. It exists only during the session, but anyone nearby who knows the password can join it: use it with people you know.
- **Low-battery icon in MainUI:** the red warning icon is not shown while MainUI runs, so it doesn't cover MainUI's own battery icon.
- **Tweaks** is in English in every language.
- **Other themes:** the new look is made for Silky RedOnion. Themes without their own popup menu backgrounds still show Open MainUI's built-in ones.
- **OTA security (inherited from Onion):** the updater downloads without checking TLS certificates and only verifies the size of the package.

Please report RedOnion issues on the [RedOnion tracker](https://github.com/Amiga500/Onion/issues), with your model, the version (Tweaks › About, or `.tmp_update/onionVersion/version.txt`) and the steps to reproduce. Turning on Tweaks › Advanced › Diagnostics › Enable logging and sending `.tmp_update/logs` helps a lot.

---

## 🙏 Thanks

Thanks to the Onion team and the community, whose work RedOnion sits on. Thanks to @robcodedev for Open MainUI, the ideas and choices behind the new look, MiniCinema, RedAmp, SD Card Doctor, AudioTune, DisplayCal, the faster scripts and many fixes; to ksielick for the Battery Monitor; to Veuks for Kids Mode and MiniCinema; to KyleBing for the console pictures; to SundownerSport for the GameTank core, Clyde Shaffer for the GameTank and its emulator, and tenlevels for the GameTank icon; to QuackWalks for the Mini Flip lid report; to bomberman30 for the screen recorder report and test; to AdrianChungie, aloven and ddrsoul for finding why MENU pressed L in mGBA; to ToastedLion and AP for the Mini Flip scraper freeze; and to the RedOnion testers Machiavellian, Veuks and zazzagone.

## 🔗 Links

- Repo: https://github.com/Amiga500/Onion
- Issues: https://github.com/Amiga500/Onion/issues
- Open MainUI: https://github.com/robcodedev/onionos-mainui-opensource
- Expected behaviour is still the official guide: https://onionui.github.io/docs
