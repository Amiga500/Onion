<!-- One line per paragraph or list item: GitHub releases turn every line break into a visible break. -->
# RedOnion 4.6.0

RedOnion 4.6.0 is a major update over 4.5.0. It introduces a redesigned user interface, extensive personalisation options, Open MainUI 1.2.0, the new Kids Mode, several new applications and wide-ranging improvements to stability and performance.

This release incorporates fixes and improvements identified through hardware testing, automated testing, systematic code reviews and community feedback across several public and internal beta builds.

RedOnion is an independent fork of Onion and supports the Miyoo Mini, Mini+, Mini v4 and Mini Flip.

**Release information**

- Available through the stable and beta OTA channels and as a full release package.
- Replaces RedOnion 4.5.0 as the stable release, and the 4.6.0 public beta (beta 9).
- Includes Open MainUI 1.2.0 and RedAmp 1.4.4.
- Updates from 4.5.0 and from the 4.6.0 betas keep your games, saves, settings and themes.

**Important:** Always back up your SD card before updating.

## User interface

- Redesigned system applications with consistent layouts, icons, dialogs and navigation.
- Fifteen selectable accent colours, also applied to the charging animation, the RetroArch menu title and the Package Manager.
- Seven theme styles: Classic, Tinted, Focus, Minimal, Dark, Gradient and Soft.
- Console pictures by KyleBing, now also in the console grid through the new RedOnion Consoles icon pack.
- Silky RedOnion: 18 console icons in the grid resized to match the others.
- The console list shows a small picture of each console, sized to the selection bar and the number of rows.
- Compatibility with all 248 themes in the Onion theme repository, including themes with transparent selections, hidden button hints, unusual key icons or very large fonts.
- Header titles that never overlap the battery indicator.
- Improved typography, readability and graphical rendering.
- Dedicated graphical interfaces for the OTA updater, scraper and file browsers.
- Redesigned Package Manager, Themes, Activity Tracker, Clock, Random Game and installer.
- Configurable volume and brightness indicators with edge, top and bottom layouts. The edge bar is the default, also after updating from a 4.6.0 beta; a style chosen in Tweaks is kept.
- Silky RedOnion: the selected row is a full-width bar with rounded corners, in every list and in the RedOnion applications.
- Accent colours that are easier to tell apart: blue, teal, coral and olive have been adjusted. A colour already chosen keeps its name.
- The preview background on the right of the lists runs on beneath the bottom bar.
- Long messages displayed in full.
- Messages with a single OK button show it centred, and notices with nothing to cancel show only OK.
- Themes with a font that cannot be opened fall back to the default font.

## Open MainUI 1.2.0

- Integration with the new RedOnion visual design.
- Improved keyboard with cursor navigation, Select All, Shift and Caps Lock.
- Reorganised Settings menu and improved Wi-Fi controls.
- Restored navigation position when returning from GameSwitcher (since 1.1.1).
- Console ordering read from each console's configuration.
- Row icons in the console list: folder, console picture or none.
- Folders in game lists show the number of games they contain.
- Faster artwork previews, and fixed preview loading and L/R letter navigation.
- Final fixes for confirmation texts, the list position restored over an unreadable cache page, and the Wi-Fi switch.
- Improved application descriptions and ROM filtering.

Developed by @robcodedev.

## Tweaks

- Contextual descriptions for all settings.
- Improved organisation and navigation.
- Manage consoles: show or hide each console and refresh the All games list.
- Games order and Expert order: rearrange the consoles with pick-up controls.
- Configurable order of the Settings menu entries.
- List row icons: Folder, Console or None.
- System volume control, for devices with faulty volume buttons.
- Screenshot as missing cover: Off, Missing only or Keep updated. Covers created by RedOnion can follow the latest screenshot; scraped and custom covers are never replaced.
- Expanded loading and saving screen options.
- Game Info descriptions scroll automatically by default.
- Optional direct access to game galleries.
- Improved settings reset functionality.
- Protection against accidentally disabling all Tweaks access methods.
- Quick key presses are no longer missed, and keys pressed while Tweaks is busy are ignored.
- "Resize theme icons to fit" keeps the original icons when interrupted, and reports icons it cannot resize.

## New and updated applications

Available through Package Manager. SD Card Doctor and Quick Guide are installed by default.

- **MiniCinema 1.2.11**: FFmpeg-based video player with playback resume, chapters, subtitles, audio track selection, playback modes, a selectable default video folder, sleep timer and an optional CPU boost. The processor stays at its standard speed during playback, which reduces audio crackling without overclocking.
- **RedAmp 1.4.4**: Music player with extensive format support, internet radio, playlists, equalizer, visualizers and Winamp-style skins. Adds a RAM track cache, battery saver, automatic screen off, automatic library updates with disc numbers and an optional pause between tracks, with shortcuts, a controls help screen and audio diagnostics.
- **SD Card Doctor 0.7.0**: SD card diagnostics, performance tests, Live FAT Check with explained results, and maintenance tools. Installed by default.
- **AudioTune**: Audio diagnostics and a five-band equalizer with presets.
- **DisplayCal**: Display calibration (RGB, warmth, brightness and LCD colour) with device-specific defaults.
- **Button Lab**: Button and controls test, with live diagnostics.
- **Quick Guide**: Every default shortcut, based on Guilhermecmt's Controls Guide.
- **GameTank**: Experimental support for GameTank games.

## PC Tools

- **Favorites Editor**: Edit your favourites list from a computer, directly on the SD card. Runs offline in a desktop browser; saving directly to the SD card needs Chrome, Edge or Opera. Found in "PC Tools/Favorites Editor", with its guide.
- **Theme Creator**: Make your own theme on a computer, by Guilhermecmt: start from a ready-made one, change backgrounds, colours, fonts and icons, and see every screen before saving. Runs offline in a desktop browser. Found in "PC Tools/Theme Creator".

## Screen recording

- Four configurable recording profiles.
- Automatic or selectable frame rate between 10 and 30 FPS.
- Optional CPU boost during recording.
- Improved recording shortcut handling.
- Visual feedback when starting and stopping recordings.
- Corrected recording compatibility on the Mini Flip and Mini v4.
- The recording indicator icon is offered only on screens where it can be displayed.

## Game management

- Added an optional All games list, configurable and rebuildable from Tweaks.
- Improved game menu performance.
- Improved core selection based on ROM compatibility.
- GameSwitcher returns control to a game that stops responding, and its menu adapts to every theme.
- Multiple GameSwitcher and savestate fixes.
- Improved Netplay cancellation and error handling.
- Added removal and restoration of Activity Tracker entries.
- Corrected gameplay time calculations.
- Improved handling of special characters in ROM filenames and console names.
- Importing games keeps the position of the other consoles.
- Search leaves out hidden consoles, the All games list and consoles whose configuration cannot be read.
- Package updates keep console names, visibility and order.
- Fixed Random Game not starting a game on a new card or profile, and its Recents entry for some game names.

## Kids Mode

Kids Mode by Veuks is now built into RedOnion as an optional app, with:

- A RedOnion interface and parent menu.
- Fast navigation, startup and video playback.
- Smooth video scaling.
- The processor stays at its standard speed while a video plays, reducing audio crackling.
- Playtime management and enforcement.
- LCD grid and scanline overlays for videos.
- Leaving Kids Mode restores the profile it was started from.
- Steadier sound in KidsPlay, with more decoded audio buffered.
- Protection against leaving Kids Mode without the PIN.
- Oversized cover images are skipped instead of exhausting memory.
- Preservation of profiles, settings and save data.
- Kids Mode turns itself off with a message if it cannot start, instead of retrying at every boot, and a damaged settings file is reset while keeping the PIN.

## Scraper

- Added Sega Saturn and Pokémon Mini support on ScreenScraper.
- Resolved LaunchBox scraping freezes on the Mini Flip.
- Improved scraping performance and result accuracy.
- Added confirmation before lengthy scraping operations.
- B stops scraping immediately, including when a download stalls after the Wi-Fi connection is lost. Results already found are kept.
- ScreenScraper stops when less than 200 MB remain free on the SD card.
- Improved media cleanup and navigation.
- Integrated the new RedOnion keyboard.

## Installation and updates

- Improved recovery from interrupted installations and OTA updates.
- Reinstalling with reset settings keeps DraStic saves and savestates.
- Clean SD card unmounting before restarting.
- Improved preservation of system and RetroArch settings.
- Improved update progress reporting and Wi-Fi initialisation.
- Added battery warnings and improved extraction error handling.
- Resolved Guest Mode profile issues during updates.
- Added Syncthing folder sync (Tweaks > Network), downloaded on first use and kept across updates.
- Applications renamed in RedOnion show their new names after an update. Names changed by the user are kept.
- Update steps record their progress safely, so a power loss during an update does not repeat them at the next update.

## System stability and performance

- Automatic recovery from keymon and battery monitor crashes.
- GameSwitcher closes by itself when the game behind it has ended unexpectedly.
- Automatic fallback to the original MainUI following repeated startup failures.
- Resolved several MENU button freezes and conflicts, including double and long presses.
- MENU in a game waits until RetroArch is ready.
- Battery readings that stop responding no longer block the buttons.
- Improved standby, shutdown and game resume behaviour.
- Improved Mini Flip lid and power management.
- Charging indicator updated as soon as the cable is disconnected.
- The sleep timer no longer interrupts Wi-Fi transfers, and standby power-off waits until the music has finished.
- Improved recovery and diagnostics for read-only SD cards, with a direct link to Live FAT Check.
- Introduced atomic writes for critical system data.
- A damaged system settings file no longer replaces the saved per-device copy.
- Corrected display resolution and timezone issues on affected models.
- Improved battery monitoring and reporting.
- More reliable battery level on the Miyoo Mini: impossible readings are ignored and the level is correct right after a restart.
- The battery monitor restarts automatically if it stops running.

## Additional fixes

- Improved theme installation and recovery.
- Corrected favourites containing special characters.
- Improved Blue Light Filter persistence.
- Resolved icon management crashes.
- Improved Samba configuration compatibility.
- Improved Package Manager, Clock, Terminal, Search and File Explorer behaviour.
- Corrected CUE file generation for multi-track games.
- Removed Wi-Fi credentials and network names from diagnostic log snapshots.

## Development and testing

- More than 3,300 automated test assertions executed with every code change.
- Shell scripts are tested under BusyBox and checked for compatibility with BusyBox 1.20.2, used by the device.
- Continuous testing on physical Miyoo hardware.
- Dedicated stability reviews before release.
- Improved startup diagnostics and logging.
- Continued source code maintenance and systematic code reviews.

## Known issues

- ScreenScraper may be slower when downloading additional Game Info media.
- Display adjustments may not function when starting through the charging screen. Restart without the charging cable connected.
- In-game screen recording performance remains limited by CPU encoding.
- RedAmp's Music in games option should remain disabled in this release.
- In RedAmp, the FIP (HLS) radio station may skip occasionally.
- AudioTune may require opening and closing the application after restarting to restore in-game EQ.
- Easy Netplay uses Onion's existing fixed hotspot credentials.
- The system low-battery indicator is not displayed while MainUI is running.
- Kids Mode displays PNG covers only.
- Tweaks is currently available in English only.
- Some third-party themes may have text contrast issues.
- The inherited OTA updater does not validate TLS certificates and verifies packages by file size only.

## Acknowledgements

We extend our gratitude to the original Onion team and its contributors for creating the foundation on which RedOnion is built.

Special thanks to @robcodedev, Veuks, ksielick, thomasklemenc, DiMo, KyleBing, SundownerSport, Clyde Shaffer, tenlevels, QuackWalks, bomberman30, AdrianChungie, aloven, ddrsoul, ToastedLion, AP, Machiavellian, zazzagone, @Guilhermecmt, lucas_mb, Kolfae and ProfessionalTheme193 for their development work, contributions, testing and bug reports.

We also thank the wider community for its continued feedback and support.

## Support RedOnion

If you appreciate the project and would like to support its continued development, donations are welcome through [Ko-fi](https://ko-fi.com/redonion) or [PayPal](https://www.paypal.com/donate/?hosted_button_id=8AYM4PQA2R7MY).

Bug reports, contributions and GitHub stars are equally appreciated.

## Links

- [RedOnion GitHub repository](https://github.com/Amiga500/Onion)
- [Report an issue](https://github.com/Amiga500/Onion/issues)
- [Open MainUI](https://github.com/robcodedev/onionos-mainui-opensource)
- [Original Onion documentation](https://onionui.github.io/docs)

When reporting an issue, please include your device model, RedOnion version and steps to reproduce the problem. Diagnostic logs are particularly helpful when investigating system issues.
