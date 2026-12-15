# Cucuzziello's Game

Onion/RedOnion 155-level Easter egg (SDL 1.2, SDL_ttf, C11), by Amiga500.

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

The board can be drawn in ten looks: Classic (the first one), Stone, Brick,
Ice, Desert, Station, Forest, Volcano, Neon and Blueprint. With Auto (the
default) the look changes every 100 levels, Classic first. START, Look picks
Auto or one look for the whole game (LEFT/RIGHT); the choice is kept between
runs (`.tmp_update/config/easterLook`).

Each look draws its walls, floor, markers, crates and porter with rectangles
only, like the rest of the game; walls and markers are drawn once per level.

## Levels

The 155 levels are the whole of Microban by **David W. Skinner**, unchanged.
Microban (April 2000) is his set for beginners: small levels, each built
around one idea. They are credited on the title screen.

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
