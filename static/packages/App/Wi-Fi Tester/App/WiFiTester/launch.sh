#!/bin/sh
cd /mnt/SDCARD/App/WiFiTester || exit 1
sysdir=/mnt/SDCARD/.tmp_update
export PATH="$sysdir/bin:/mnt/SDCARD/miyoo/app:$PATH:/bin:/sbin:/usr/bin:/usr/sbin"
export LD_LIBRARY_PATH="$sysdir/lib:/mnt/SDCARD/miyoo/lib:${LD_LIBRARY_PATH:-/lib}:$sysdir/lib/parasyte"
export LC_ALL=C
exec ./wifitester
