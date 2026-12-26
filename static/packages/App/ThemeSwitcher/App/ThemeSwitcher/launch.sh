#!/bin/sh
echo $0 $*

cd /mnt/SDCARD/.tmp_update
./bin/themeSwitcher

# Y: the Look editor (themeSwitcher.c, THEMES_EXIT_LOOK_EDITOR), then Themes
# again. Two programs cannot have the screen at once.
while [ $? -eq 10 ]; do
    ./bin/tweaks --page look-editor
    # turned off from there: no Themes again
    [ ! -f /tmp/.offOrder ] && [ ! -f /tmp/shutting_down ] || break
    ./bin/themeSwitcher
done
