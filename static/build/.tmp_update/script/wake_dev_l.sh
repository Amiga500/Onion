#!/bin/sh
# Mini Flip: /dev/l, the firmware's display program, is left paused by the fast
# boot (fast_boot_pause_firmware in runtime.sh) before it sets its own screen
# mode, 752x560 with two pages. It has to be awake to be ended, and then sets
# that mode first, under the program on the screen. So, before ending it (the
# display repair, PICO-8): wake it, let it set its mode while the panel still
# runs, and put back the one that was there. Nothing to do when it is not
# paused: any other model, or no fast boot.
sysdir=${sysdir:-/mnt/SDCARD/.tmp_update}
fbmode="$sysdir/bin/fbmode"

l_pid=$(pidof l) || exit 0
l_pid=${l_pid%% *}
grep -q '^State:.*T' "/proc/$l_pid/status" 2> /dev/null || exit 0

before=$("$fbmode" --probe 2> /dev/null)
kill -CONT "$l_pid"

# What is left of its 2 s wait, then it opens the screen...
i=0
while [ $i -lt 25 ] && [ -d "/proc/$l_pid" ]; do
    ls -l "/proc/$l_pid/fd" 2> /dev/null | grep -q '/dev/fb0' && break
    sleep 0.1
    i=$((i + 1))
done

# ...and sets its mode at once
i=0
while [ $i -lt 5 ]; do
    [ "$("$fbmode" --probe 2> /dev/null)" = "$before" ] || break
    sleep 0.1
    i=$((i + 1))
done
[ $i -lt 5 ] || exit 0

# "640x480 virtual 640x1440 bpp 32 line_length 2560 pages 3"
# shellcheck disable=SC2086
set -- $before
[ $# -eq 9 ] || exit 0
echo "display: /dev/l woken, mode back to $1 with $9 pages"
"$fbmode" "$1" --pages "$9" --no-clear --timeout 500 2> /dev/null
