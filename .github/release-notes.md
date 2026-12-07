<!-- One line per paragraph or list item: GitHub releases turn every line break into a visible break. -->
# RedOnion 4.6.0 Beta 3 (testers)

RedOnion 4.6.0 Beta 3 adds console management, new theme styles and accent colours, Open MainUI 1.2.0 RC7 and a large set of compatibility, stability and Kids Mode improvements.

This build is for the testers channel. It includes fixes and improvements identified through hardware testing, automated testing, code reviews and tester feedback since Beta 2.

RedOnion is an independent fork of Onion and supports the Miyoo Mini, Mini+, Mini v4 and Mini Flip.

**Release information**

- Available through the testers OTA channel.
- Replaces 4.6.0 Beta 2 for testers. The beta channel remains on Beta 2.
- Includes Open MainUI 1.2.0 RC7.

**Important:** Always back up your SD card before updating. This is a test build and may contain unresolved issues.

## User interface

- Three new theme styles: Dark, Gradient and Soft.
- Six additional accent colours: Coral, Brown, Olive, Cyan, Navy and Fuchsia.
- The accent colour can be selected with any theme. RedOnion applications follow it; the theme keeps its own colours.
- Accent colour on the charging animation, the RetroArch menu title and the Package Manager waiting screen.
- New icon pack, RedOnion Consoles by KyleBing, also used for the Silky RedOnion console grid.
- Improved readability of dialogs, buttons, lists, switches, headers and the GameSwitcher with themes that hide hints or use light or transparent graphics.
- Themes with a font that cannot be opened now fall back to the default font.
- Progress dialogs redesigned around the progress indicator.

## Open MainUI 1.2.0 RC7

- Console ordering read from each console's configuration.
- Hiding icon labels and hints without changing language files.

Developed by [robcodedev](https://github.com/robcodedev).

## Tweaks

- Manage consoles (Home screen): show or hide each console, and Refresh "All games" collection.
- Games order and Expert order: rearrange consoles. Press A to pick up a console, Up and Down to move it, A to drop it or B to cancel.
- Settings order (Home screen): rearrange the Settings page, with the same pick-up controls.
- Default order is the first row on all order pages and asks for confirmation.
- Volume control in System, for devices with faulty volume buttons.
- The header path uses the theme's title colour.

## New and updated applications

- **MiniCinema 1.2.4:** playback modes, selectable video folder, preview cache and faster Balanced decoding that reduces audio crackling.
- **SD Card Doctor 0.7.0:** explained Live FAT Check results. The SD card notice at startup opens Live FAT Check directly.
- **Quick Guide:** every default shortcut, based on Guilhermecmt's Controls Guide.

## PC Tools

- Added Favorites Editor by robcodedev.

## Game management

- Search excludes hidden consoles and the All games collection.
- Package updates preserve console names, visibility and order, including names with special characters.
- Import games no longer changes the position of other consoles.
- Random Game stores complete Recents entries.
- Screenshot as missing cover: new Keep updated option.

## Kids Mode

- Faster startup, carousel and video playback.
- Video decoding and scaling aligned with MiniCinema, reducing audio crackling.
- Improved readability with all themes.
- Holding POWER during standby no longer exits Kids Mode.
- Returning to the original profile is protected against power loss.
- Oversized cover images are skipped.

## Scraper

- Added Sega Saturn and Pokemon Mini.

## Installation and updates

- Reinstalling with reset settings now preserves DraStic saves and savestates.
- Language strings previously removed by hidden labels are restored once, from the existing backup.

## System stability and performance

- Improved MENU handling: double press, long press and games that do not respond.
- keymon no longer stops responding when a battery query hangs.
- The GameSwitcher returns to the game when it does not respond.
- The charging indicator disappears when the cable is removed.

## Additional fixes

- Long messages are displayed in full.
- Corrected the All games busy dialog and notes.

## Development and testing

- More than 3,000 automated test assertions executed with every code change.
- Shell script compatibility testing under BusyBox.
- Continuous testing on physical Miyoo hardware.

## Known issues

- Saving a Search filter for a console removes its hide and order settings.
- Folders in game lists do not show the game counter.

## What to test

Please report your model and what you tested, especially:

1. Manage consoles: showing and hiding consoles, Games order, Settings order and the pick-up controls.
2. The new theme styles and accent colours, also with other themes.
3. Themes that hide labels, such as NanoSwitch: page titles must remain visible.
4. Kids Mode and MiniCinema video playback, including audio.
5. Anything that worked in Beta 2 and no longer does.

## Acknowledgements

- robcodedev for Open MainUI, MiniCinema and Favorites Editor.
- Veuks for Kids Mode and KidsPlay.
- KyleBing for the console icons (CC BY 4.0, github.com/KyleBing/retro-game-console-icons).
- Guilhermecmt for the Controls Guide.
- All testers for their reports.

## Links

- Testers' releases: https://github.com/Amiga500/RedOnion-testers/releases
