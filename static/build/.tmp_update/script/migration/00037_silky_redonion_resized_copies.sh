#!/bin/sh

# Silky RedOnion's copies made by rescale_theme_list_icons.sh before it
# kept a record of what it wrote (skin/.rescaled): the .bak originals of
# the three list icons and the bg-list-s_N.png row bars. An update brought
# the theme's new folder icon and row bar (4.6.0 beta 2), then the theme
# was reapplied and the resize put the old ones back from these copies, at
# every update and row change (robcodedev, 4.6.0 beta 5).
#
# Once, on update, after the theme's files were installed and before the
# theme is reapplied (themeSwitcher, which runs the resize):
# - a .bak that differs from the icon just installed becomes that icon;
# - the bg-list-s_N.png bars go: the theme ships none, they are all made by
#   the resize, which makes them again from the new bar.
# Only Silky RedOnion: another theme's files are not RedOnion's to judge.

THEME=${SILKY_REDONION:-/mnt/SDCARD/Themes/Silky RedOnion}
SKIN="$THEME/skin"

[ -d "$SKIN" ] || exit 0

for name in icon-folder.png icon-game.png ic-favorite-mark.png; do
    file="$SKIN/$name"
    [ -f "$file.bak" ] && [ -f "$file" ] || continue
    [ "$(md5sum < "$file")" = "$(md5sum < "$file.bak")" ] && continue
    cp "$file" "$file.bak.tmp" && mv -f "$file.bak.tmp" "$file.bak" || rm -f "$file.bak.tmp"
done

rm -f "$SKIN"/bg-list-s_*.png

exit 0
