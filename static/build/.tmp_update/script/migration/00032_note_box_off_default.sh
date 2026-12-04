#!/bin/sh

# Notes under the list off by default (Amiga500, 4.6.0-b1): larger rows in
# Tweaks, the game menu (GLO) and Kids Mode; SELECT still shows the note.
# Tweaks writes .tweaksNoteBoxOff for Off and removes it for On, so it
# cannot be shipped in the package (every update would turn it off again).
# A migration runs once per SD card: new installs and the update to b1 get
# it off. On chosen in Tweaks before (config_flag_set leaves
# .tweaksNoteBoxOff_ then) is kept, and so is On chosen later.

CONFIG=${NOTE_BOX_CONFIG:-/mnt/SDCARD/.tmp_update/config/.tweaksNoteBoxOff}

[ -e "${CONFIG}_" ] && exit 0
mkdir -p "$(dirname "$CONFIG")"
: > "$CONFIG"
