#!/bin/sh

# RedOnion now ships console pictures (script/console_pictures.sh) and uses
# them by default in Open MainUI's carousel and list: without a
# console-view.json there is no "thumbs" and the theme's pictures show. The
# carousel gets the look robcodedev recommends for them: no selection box,
# the other consoles at 70% size and 50% opacity, smooth 180 ms slides;
# the selected console at 70% of its size, without the game count
# (Amiga500: as on his Plus, for new installs). Games still opens as the
# grid (Open MainUI's default; Amiga500). A
# console-view.json that already exists is left alone: its owner chose
# (Tweaks > Console view). The grid keeps the theme's icons either way.

CONFIG=${CONSOLE_VIEW_CONFIG:-/mnt/SDCARD/.tmp_update/config/console-view.json}
THUMBS=${CONSOLE_PICTURES_DEST:-/mnt/SDCARD/miyoo/app/consoles}

[ -e "$CONFIG" ] && exit 0
[ -f "$THUMBS/_default.png" ] || exit 0
# Written beside it, synced, then renamed: a power cut must not leave an
# empty console-view.json, which stays (the check above) and which Tweaks
# refuses to write over.
printf '{\n\t"thumbs":\t"%s",\n\t"carousel":\t{\n\t\t"selection":\tfalse,\n\t\t"scale_unselected":\t0.7,\n\t\t"opacity_unselected":\t0.5,\n\t\t"easing":\t"smooth",\n\t\t"duration_ms":\t180,\n\t\t"scale":\t0.7\n\t},\n\t"count":\tfalse\n}\n' "$THUMBS" > "$CONFIG.tmp" &&
    [ -s "$CONFIG.tmp" ] && sync && mv -f "$CONFIG.tmp" "$CONFIG"
rm -f "$CONFIG.tmp"
