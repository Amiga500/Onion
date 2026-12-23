#!/bin/sh

# PAC-MIYOO's "READY!" was cut in the theme's own grid tile, seen in Apps
# since they are a grid (4.6.1). The theme's zip in the release has the
# picture whole (.github/theme-fixes), but a theme already installed is not
# extracted again by an update: its picture is replaced here, only while it
# is the one the theme came with. Written next to it first, then renamed: a
# power loss leaves the old picture or the new one.

SD=${SDCARD_ROOT:-/mnt/SDCARD}
NEW="$(dirname "$0")/data/00049_pac_miyoo_tile.png"
OLD_MD5=ce2cab509f54d95d695c568ca8d445bd

[ -s "$NEW" ] || exit 0

for file in "$SD/Themes/PAC-MIYOO"*/skin/bg-game-item-f.png; do
    [ -f "$file" ] || continue
    [ "$(md5sum < "$file" | cut -d' ' -f1)" = "$OLD_MD5" ] || continue
    cp "$NEW" "$file.tmp" && sync && mv -f "$file.tmp" "$file" || rm -f "$file.tmp"
done
sync
exit 0
