# Cucuzziello's Game

Onion/RedOnion 512-level Easter egg (SDL 1.2, SDL_ttf, C11), by Amiga500.

A warehouse puzzle for Onion/RedOnion on the Miyoo Mini family: push every
crate onto a marker. It takes the place of Neon Breaker and keeps its look
(palette, HUD, panels, rectangles only), its sound code and the way it starts.

## Controls

* D-PAD moves; hold to keep walking
* B takes the last move back; hold to keep undoing
* X starts the level again (press it twice)
* A starts, and continues after a level
* LEFT/RIGHT on the title screen picks the level to start from; L1/R1 by ten
* SELECT turns the music off or on (the sound effects stay); kept between runs
* START opens a menu during a level: Resume, Look, Title screen
* MENU exits; B on the title screen exits too

## Rules

Walk into a crate to push it. One crate at a time, and never pull: a crate in
a corner stays there, so B (undo) goes back as far as you like, to the start of
the level. A level is done when every crate is on a marker. Crates on a marker
turn green; the count under the board says how many are home.

The top bar shows the moves and pushes of the level. After the last level the
game shows the totals of the levels you finished in that run.

The furthest level reached is kept between runs (`.tmp_update/config/easterLevel`):
the title screen starts there. LEFT/RIGHT pick another level, L1/R1 ten at a
time.

## Looks

The board can be drawn in ten looks: Stone (the first one), Classic, Brick,
Ice, Desert, Station, Forest, Volcano, Neon and Blueprint. With Auto (the
default) the look changes every 100 levels, Stone first. START, Look picks
Auto or one look for the whole game (LEFT/RIGHT); the choice is kept between
runs (`.tmp_update/config/easterLook`).

In Stone the crates are cut gems, red until they sit in their grey gem
settings and green once they do; the porter is an explorer in a wide hat.

Each look draws its walls, floor, markers, crates and porter with rectangles
only, like the rest of the game; walls and markers are drawn once per level.

## Levels

The 512 levels are by **David W. Skinner**, from the sets free to use with
credit to him (SokoSolve's library lists them as Acknowledgement Required,
Sasquatch VII as Creative Commons):

* 1 to 155: Microban (April 2000), his set for beginners, unchanged
* 156 to 286: Mas Microban, 131 of its 135 (four are larger than the screen)
* 287 to 512: Sasquatch, III, IV, V, VI and the first 29 of VII (VII 30 is
  the last)

The level card shows the set and the number of each. Levels taller than
wide were turned to fit the screen (a mirror image along the diagonal, the
same puzzle), decoration outside the walls was dropped, and a level already
in the table under another name was left out. A few Sasquatch levels are
missing: no solution was found for them in the time given, and every level
here has one (`test/solutions.txt`).

To add levels, add them to the `levels` table in `easter.c` in the usual
notation (`#` wall, `@` player, `$` crate, `.` marker, `*` crate on a marker,
`+` player on a marker). A level can be up to 30 by 17 cells (Microban 155);
cells are 40 pixels and shrink when a level needs it, to 20 for the largest.
`LEVEL_COUNT` follows the table.

## Testing on a PC

`test/` holds a small stand-in for SDL 1.2 (software only, text through
FreeType) and a script that solves every level and plays the solutions through
the game itself:

```sh
gcc -std=c11 -Wall -Wextra -O2 -Itest/shim -I/usr/include/freetype2 \
    easter.c test/shim/shim.c -o easter_host -lfreetype
python3 test/check.py easter.c ./easter_host
```

The game takes `--input KEYS` (one key per frame: `L R U D` move, `B` undo,
`X` restart, `A`, `M` quit, `P` START, `.` waits), `--frames N`,
`--snapshot file.bmp`, `--level N` and `--look NAME`, as well as Neon Breaker's `--mute`, `--no-music`, `--audio-test`
and `--benchmark`. With `--input` it prints its final state on exit.

With Onion's logging on, it writes `.tmp_update/logs/easter.log`.

## Credits

* Game: Amiga500
* Levels: David W. Skinner (Microban)
* Sound, text and start-up code: from Neon Breaker, the easter egg it replaces

## License

GPL-3.0-only for the code, matching Onion. The levels are David W. Skinner's
and are included with credit to him.
