#!/bin/sh
cd /mnt/SDCARD/App/Screenshots_Viewer || exit 1
sysdir=/mnt/SDCARD/.tmp_update
miyoodir=/mnt/SDCARD/miyoo

PATH="$sysdir/bin:$miyoodir/app:$PATH" \
    LD_LIBRARY_PATH="$sysdir/lib:$miyoodir/lib:${LD_LIBRARY_PATH:-/lib}:$sysdir/lib/parasyte" \
    ./gallery
sync
