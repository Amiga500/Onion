<p align="center"><img src="docs/redonion.jpg" alt="RedOnion" width="100%"></p>

<h1 align="center">RedOnion</h1>

<p align="center"><b>Supported devices: Miyoo Mini, Mini v4, Mini+ and Mini Flip</b></p>

RedOnion is a custom firmware based on [Onion](https://github.com/OnionUI/Onion) for the Miyoo Mini family. It keeps Onion's menus, themes, emulators and folder layout, and adds fixes, performance improvements and new features developed and tested on real hardware.

Games, saves, BIOS files and themes from Onion carry over without changes.

Website: [amiga500.github.io/RedOnion-site](https://amiga500.github.io/RedOnion-site/), with downloads, installation guide and themes.

News, help and discussion: [r/RedOnionOfficial](https://www.reddit.com/r/RedOnionOfficial/) on Reddit.

**Important:** Always back up your SD card before installing or updating.

## Screenshots

<p align="center">Most of these screenshots show <b>4.6.2</b>, the next version, now in development. Details can still change before the release.</p>

<table align="center">
  <tr>
    <td align="center" width="33%"><img src="docs/screenshots/4.6.2/look-editor-fine-tune.png" alt="Look editor, a colour of your own"><br><sub>Look editor, a colour of your own</sub></td>
    <td align="center" width="33%"><img src="docs/screenshots/4.6.2/ota-update.png" alt="OTA Update"><br><sub>OTA Update</sub></td>
    <td align="center" width="33%"><img src="docs/screenshots/4.6.2/main-menu-fuchsia.png" alt="Main menu, fuchsia accent"><br><sub>Main menu, fuchsia accent</sub></td>
  </tr>
  <tr>
    <td align="center" width="33%"><img src="docs/screenshots/4.6.2/main-menu-purple.png" alt="Main menu, purple accent"><br><sub>Main menu, purple accent</sub></td>
    <td align="center" width="33%"><img src="docs/screenshots/4.6.2/consoles-carousel-brown.png" alt="Console carousel, brown accent"><br><sub>Console carousel, brown accent</sub></td>
    <td align="center" width="33%"><img src="docs/screenshots/4.6.2/apps-grid-blue.png" alt="Apps grid, blue accent"><br><sub>Apps grid, blue accent</sub></td>
  </tr>
  <tr>
    <td align="center" width="33%"><img src="docs/screenshots/4.6.2/consoles-grid-green.png" alt="Console grid, green accent"><br><sub>Console grid, green accent</sub></td>
    <td align="center" width="33%"><img src="docs/screenshots/4.6.2/gameswitcher-orange.png" alt="GameSwitcher, orange accent"><br><sub>GameSwitcher, orange accent</sub></td>
    <td align="center" width="33%"><img src="docs/screenshots/4.6.2/apps-list-cyan.png" alt="Apps list, cyan accent"><br><sub>Apps list, cyan accent</sub></td>
  </tr>
</table>

<p align="center">The current version, 4.6.1, has 15 accent colours and 7 theme styles, all changed from Tweaks.<br>More than 350 screenshots, and videos, are in the <a href="https://amiga500.github.io/RedOnion-site/gallery.html">Gallery</a> on the website.</p>

## About the project

RedOnion started as a personal build for testing fixes on real devices and is now maintained as a public project. It does not aim to replace Onion: every change is published, and the Onion team is free to adopt any of it.

## Features

### User interface

- Open MainUI, an open-source launcher by [robcodedev](https://github.com/robcodedev/onionos-mainui-opensource), in place of Miyoo's closed-source MainUI. The stock MainUI remains on the card as a fallback.
- Console views as a carousel, grid or list, with video previews in the game lists.
- Game Info menu with box art, screenshots, game maps, walkthroughs and PDF manuals.
- Saved Games with a preview of every save state.
- Selectable accent colours and theme styles.
- A consistent button layout across the system, with hints in button order.

### Performance and reliability

- Faster game launches, menus, sleep, volume control and GameSwitcher.
- Lower CPU use while the launcher is idle.
- Settings, key mapping, recent games and play history are written safely and recovered after a power loss.
- Fixes for crashes, memory leaks, lost settings, clock errors and play history issues inherited from Onion.

### Games and emulation

- GameSwitcher previews, Save and Load for Neo Geo, arcade, PS1 and large GBA games.
- Resolved GameSwitcher crashes in Game & Watch and eleven other cores.
- Additional cores and emulators.

### Connectivity and updates

- Wi-Fi power saving enabled by default. It is suspended automatically during netplay and while file transfer services (FTP, SSH, Samba, web file manager) are running.
- Updates over Wi-Fi through the OTA application, with a stable channel and a beta channel.

### Device support

- Mini Flip support, ported from Onion's development branch, with lid and suspend fixes.

### Testing

- More than 2,600 automated tests run before every release, in addition to testing on Miyoo Mini, Mini+ and Mini Flip hardware.
- More than 450 bug fixes since RedOnion started from Onion 4.4.0-beta, in the code it shares with Onion and in its own.

## Development

RedOnion is developed by a small team of developers and testers with long experience in software, embedded systems and custom firmware. The codebase combines hand-written, AI-assisted and AI-generated code. Every change is reviewed, covered by automated tests where possible, and tested on real Miyoo hardware before release. The full approach is described in [Development philosophy](docs/DEVELOPMENT.md).

## Installation

Before you start:

- The release ZIP holds seven folders: `.tmp_update`, `BIOS`, `Media`, `miyoo`, `miyoo354`, `RetroArch` and `Themes`. Copy all seven to the root of the card, not the ZIP itself. `.tmp_update` starts with a dot and may be hidden: show hidden files first (on a Mac, Command+Shift+. in Finder). It must stay on the card.
- Use an SD card from a known brand. The card supplied with the device is slow and can lose data.
- If the installer shows a firmware notice and stops, update the device firmware first, as described in the [Onion installation guide](https://onionui.github.io/docs/installation).

### Switching from Onion

1. Back up your SD card, at least the `Roms`, `Saves` and `BIOS` folders.
2. Download the latest release from the [Releases page](https://github.com/Amiga500/Onion/releases).
3. Copy the seven folders onto the card and replace the existing files (Windows: Yes to replace; Mac: Merge for folders, Replace for files; Linux: `cp -r extracted-folder/. /path/to/card`). Games, saves, BIOS files, themes and settings stay.
4. Insert the card and power on the device. The installer updates the system and keeps your settings. Hold MENU while it starts to choose between Update, Reinstall (reset settings) and Update OS/RetroArch only.

### New SD card or clean install

1. Back up your SD card, at least the `Roms`, `Saves`, `BIOS` and `Screenshots` folders, and the themes you added in `Themes`.
2. Format the card as FAT32, not exFAT. Windows: up to 32 GB with the built-in format, larger cards with [Rufus](https://rufus.ie) (Non bootable, MBR, Large FAT32, 32 KB clusters; 16 KB also works on cards up to 128 GB and, according to the Onion guide, might extend the life of the card). Mac: Disk Utility, select the card itself, Erase, MS-DOS (FAT), Master Boot Record. See also the [Onion formatting guide](https://onionui.github.io/docs/installation/fresh#format-your-sd-card-as-fat32-not-exfat).
3. Copy the seven folders onto the empty card, then copy back your folders and themes.
4. Insert the card and power on the device.

### Updates

On the Mini+ and Mini Flip, later versions are installed through the OTA application, over Wi-Fi. On the other models, or without Wi-Fi, copy the new release onto the card as in "Switching from Onion".

## Disclaimer

- RedOnion is provided "as is", without warranty, as stated in sections 15 and 16 of the [GPL-3.0 licence](LICENSE). The authors and contributors are not responsible for damage to devices, SD cards, batteries or data.
- Overclocking, undervolting and similar settings run the hardware outside its default limits and may cause instability, data corruption, overheating, faster battery wear or permanent damage. They are used at your own risk.
- No games or BIOS files are included. Users are responsible for the content on their devices and for complying with local laws.
- RedOnion is not an official Onion release and is not affiliated with the Onion team, Miyoo, or the authors of the included emulators and applications.

## Documentation

- [Onion documentation](https://onionui.github.io/docs), which still describes most features.
- [Technical reference](docs/TECHNICAL.md), with a detailed list of changes, measurements and tests.

## Reporting issues

[Open an issue](https://github.com/Amiga500/Onion/issues) with your device model, RedOnion version and the steps to reproduce the problem. Diagnostic logs are particularly helpful.

## Acknowledgements

We extend our gratitude to the original Onion team and its contributors. The menus, emulators, themes and most of the code are their work, and RedOnion would not exist without it.

Special thanks to robcodedev for Open MainUI; dredvm for the RedOnion logo, the Silky RedOnion theme and the project name; KyleBing for the retro game console icons (CC BY 4.0); Guilhermecmt for the shortcut pages of the Quick Guide ([#356](https://github.com/Amiga500/Onion/pull/356)); and zazzagone, Veuks and lordelan for their development work, testing and feedback.

We also thank the wider community for its bug reports, contributions and continued support.

## Support RedOnion

If you appreciate the project and would like to support its continued development, donations are welcome through [Ko-fi](https://ko-fi.com/redonion) or [PayPal](https://www.paypal.com/donate/?hosted_button_id=8AYM4PQA2R7MY).

Bug reports, contributions and GitHub stars are equally appreciated.

## Links

- [RedOnion website](https://amiga500.github.io/RedOnion-site/), downloads, installation guide and themes
- [r/RedOnionOfficial](https://www.reddit.com/r/RedOnionOfficial/), the RedOnion community on Reddit
- [Releases](https://github.com/Amiga500/Onion/releases)
- [Report an issue](https://github.com/Amiga500/Onion/issues)
- [Open MainUI](https://github.com/robcodedev/onionos-mainui-opensource)
- [Original Onion project](https://github.com/OnionUI/Onion)
