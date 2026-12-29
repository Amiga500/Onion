#!/bin/sh
echo $0 $*

cd /mnt/SDCARD/.tmp_update
./bin/themeSwitcher

# Y: the Look editor, X: the themes to download (themeSwitcher.c,
# THEMES_EXIT_...), then Themes again. Two programs cannot have the screen at
# once.
while next=$?; [ $next -eq 10 ] || [ $next -eq 11 ]; do
    if [ $next -eq 10 ]; then
        ./bin/tweaks --page look-editor
    else
        ./bin/themeStore
    fi
    # turned off from there: no Themes again
    [ ! -f /tmp/.offOrder ] && [ ! -f /tmp/shutting_down ] || break
    ./bin/themeSwitcher
done
