#!/bin/sh
appdir=${SCREENLAB_DIR:-/mnt/SDCARD/App/ScreenLab}
cd "$appdir" || exit 1
sysdir=/mnt/SDCARD/.tmp_update
miyoodir=/mnt/SDCARD/miyoo
cfg=/tmp/screenlab.cfg

# The beep goes through the audio server, as the sound of the games
[ -f "$miyoodir/lib/libpadsp.so" ] && export LD_PRELOAD="$miyoodir/lib/libpadsp.so"

# "As in a game": RetroArch with the user's own settings, and nothing of
# this in its history or its configuration. B leaves RetroArch, not only the
# core (load_dummy_on_core_shutdown).
as_in_a_game() { # test
    printf '%s = "false"\n' config_save_on_exit history_list_enable savestate_auto_save savestate_auto_load \
        load_dummy_on_core_shutdown > "$cfg"
    pressMenu2Kill retroarch &
    (cd /mnt/SDCARD/RetroArch && SCREENLAB_TEST=$1 ./retroarch --appendconfig "$cfg" -L "$appdir/screenlab_libretro.so" > /dev/null 2>&1)
    pkill -9 pressMenu2Kill
    rm -f "$cfg"
}

test=0
while :; do
    PATH="$sysdir/bin:$miyoodir/app:$PATH" \
        LD_LIBRARY_PATH="$sysdir/lib:$miyoodir/lib:${LD_LIBRARY_PATH:-/lib}:$sysdir/lib/parasyte" \
        ./screenlab $test
    # 10 and more: the test to open in RetroArch, then back to the menu
    test=$(($? - 10))
    [ $test -ge 0 ] && [ $test -lt 8 ] || exit 0
    as_in_a_game $test
done
