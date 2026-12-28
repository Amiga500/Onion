#!/bin/sh
cd /mnt/SDCARD/App/ScreenLab || exit 1
sysdir=/mnt/SDCARD/.tmp_update
miyoodir=/mnt/SDCARD/miyoo
export PATH="$sysdir/bin:$miyoodir/app:$PATH"
export LD_LIBRARY_PATH="$sysdir/lib:$miyoodir/lib:${LD_LIBRARY_PATH:-/lib}:$sysdir/lib/parasyte"
# The beep goes through the audio server, as the sound of the games
[ -f "$miyoodir/lib/libpadsp.so" ] && export LD_PRELOAD="$miyoodir/lib/libpadsp.so"
exec ./screenlab
