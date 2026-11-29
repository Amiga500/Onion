#!/bin/sh
export sysdir=/mnt/SDCARD/.tmp_update
export miyoodir=/mnt/SDCARD/miyoo
export LD_LIBRARY_PATH="/lib:/config/lib:$miyoodir/lib:$sysdir/lib:$sysdir/lib/parasyte"
export PATH="$sysdir/bin:$PATH"

re_dir="/mnt/SDCARD/Media/Videos/Recorded"
active_file="/tmp/recorder_active"
lock_file="/tmp/screen_recorder.lock"
rec_icon="$sysdir/res/rec.png"

# The follower (see follow_geometry) runs beside a recording and takes the
# lock itself, only while it starts the next file.
if [ "$1" != "follow" ]; then
    if [ -f "$lock_file" ]; then
        exit 1
    fi

    touch "$lock_file"
fi

if [ ! -d "$re_dir" ]; then
    mkdir -p "$re_dir"
fi

cd $re_dir

# we'll hopefully never need this, but it checks whether /dev/l has the screen init already (and mi_disp exists, otherwise we can't change the screen colour)
# the function will call, the binary will run but if it detects disp is init it will return
check_disp_init() {
    if [ -z "$sysdir" ] || [ ! -x "$sysdir/bin/disp_init" ]; then
        echo "Error: disp_init not found or not executable"
        exit
    fi

    # disp_init runs in place of /dev/l after a display repair (or PICO-8).
    if ! pgrep -f "/dev/l" >/dev/null && ! killall -0 disp_init 2>/dev/null; then
        $sysdir/bin/disp_init &
    fi
}

file_write() {
    echo "$2" >"$1"
}

setup_gpio_for_vibration() {
    file_write "/sys/class/gpio/export" "48"
    file_write "/sys/class/gpio/gpio48/direction" "out"
}

# use the vibration motor to countdown
# pulse -> pulse -> pulse ... recording/stopped
#  3        2        1          0

vibrate() {
    file_write "/sys/class/gpio/gpio48/value" "$([ "$1" -eq 1 ] && echo "0" || echo "1")"
}

short_vibration() {
    vibrate 1
    usleep 15000
    vibrate 0
}

strong_vibration() {
    vibrate 1
    usleep 100000
    vibrate 0
}

pulsating_vibration() {
    loop_count="${1:-6}"

    setup_gpio_for_vibration

    if [ ! -f "/tmp/time_warp" ]; then
        usleep_duration=550000
    else
        usleep_duration=450000
        rm -rf /tmp/time_warp
    fi

    i=1
    while [ "$i" -le "$loop_count" ]; do
        short_vibration
        usleep "$usleep_duration"
        i=$((i + 1))
    done

    strong_vibration
}

# use the screen to countdown
# pulse -> pulse -> pulse ... recording/stopped (then back to original screen prop)
#  3        2        1          0
# this display colour change doesn't appear in the video, neither does blue light filter.

show_countdown() {
    if [ $# -gt 0 ] && echo "$1" | grep -qE '^[0-9]+$' && [ "$1" -ge 0 ] && [ "$1" -le 10 ]; then
        count="$1"
        echo $count
    else
        count=0
    fi

    check_disp_init
    default_colour="128 128 128"
    pulse_colour="200 200 200"

    if [ -f "$sysdir/config/.blf" ] && [ -f "/tmp/blueLightOn" ]; then
        combinedRGB=$(cat "$sysdir/config/display/blueLightRGB")
        combinedRGB=$(echo "$combinedRGB" | tr -d '[:space:]/#')

        blfB=$((combinedRGB & 0xFF))
        blfG=$(((combinedRGB >> 8) & 0xFF))
        blfR=$(((combinedRGB >> 16) & 0xFF))
        current_colour="$blfB $blfG $blfR"
    else
        current_colour=$default_colour
    fi

    original_colour=$current_colour

    if [ "$count" -gt 1 ]; then
        pulsating_vibration $(($count * 2)) &
    else
        pulsating_vibration 1 &
    fi

    for i in $(seq 1 "$count"); do
        for step in $(seq 1 10); do
            new_blue=$(echo "$original_colour $pulse_colour" | awk -v step="$step" '{printf "%.0f", $1 + ($4 - $1) * step / 10}')
            new_green=$(echo "$original_colour $pulse_colour" | awk -v step="$step" '{printf "%.0f", $2 + ($5 - $2) * step / 10}')
            new_red=$(echo "$original_colour $pulse_colour" | awk -v step="$step" '{printf "%.0f", $3 + ($6 - $3) * step / 10}')

            echo "colortemp 0 0 0 0 $new_blue $new_green $new_red" >/proc/mi_modules/mi_disp/mi_disp0
            usleep 20000
        done

        for step in $(seq 1 10); do
            new_blue=$(echo "$pulse_colour $original_colour" | awk -v step="$step" '{printf "%.0f", $1 + ($4 - $1) * step / 10}')
            new_green=$(echo "$pulse_colour $original_colour" | awk -v step="$step" '{printf "%.0f", $2 + ($5 - $2) * step / 10}')
            new_red=$(echo "$pulse_colour $original_colour" | awk -v step="$step" '{printf "%.0f", $3 + ($6 - $3) * step / 10}')

            echo "colortemp 0 0 0 0 $new_blue $new_green $new_red" >/proc/mi_modules/mi_disp/mi_disp0
            usleep 20000
        done
    done
}

show_indicator() {
    imgpop 10000 0 $rec_icon 150 435 >/dev/null 2>&1 &
}

ffmpeg_running() {
    pgrep -f "ffmpeg -f fbdev -nostdin" >/dev/null
}

# The framebuffer's visible size, depth and line length ("640x480 32 2560"):
# what ffmpeg's fbdev input reads once, when it starts.
fb_geometry() {
    if [ -x "$sysdir/bin/fbmode" ]; then
        "$sysdir/bin/fbmode" --probe 2>/dev/null | awk '{ print $1, $5, $7; exit }'
    else
        fbset 2>/dev/null | awk '/geometry/ { print $2 "x" $3, $6; exit }'
    fi
}

# A new file named after the time, never one that exists (two files can
# start in the same second when the screen mode changes).
# At half the screen's size (320x240, 376x280 on the 752x560 screens): the
# full-size colour conversion took the CPU, and in a game the video kept 2
# frames a second out of 25 (bomberman30, #353); at half size about 13, the
# game at full speed. Retro games are about that size anyway.
start_ffmpeg() {
    name=$(date +%Y%m%d%H%M%S)
    file="$name.mp4"
    n=2
    while [ -e "$file" ]; do
        file="${name}_$n.mp4"
        n=$((n + 1))
    done
    ffmpeg -f fbdev -nostdin -framerate 25 -i /dev/fb0 -vf "vflip,hflip,scale=trunc(iw/4)*2:trunc(ih/4)*2:flags=fast_bilinear,format=yuv420p" -c:v libx264 -preset superfast -maxrate 1500k -bufsize 3000k -threads 2 "$file" >/dev/null 2>&1 &
}

# SIGINT lets ffmpeg finish the mp4 (without its index the file can't be
# played); wait up to 5 s for it.
stop_ffmpeg_wait() {
    pkill -2 -f "ffmpeg -f fbdev -nostdin"
    i=0
    while ffmpeg_running && [ $i -lt 50 ]; do
        sleep 0.1
        i=$((i + 1))
    done
}

# While recording: the Mini Flip and Mini v4 run some games at 752x560 and
# MainUI at 640x480 (runtime.sh change_resolution). ffmpeg keeps the size it
# started with, so after a change every line was read at the wrong place
# and the video was garbage (#353). On a change the current file is closed
# and a new one started at the new size: one file per screen mode.
follow_geometry() {
    geometry=$(fb_geometry)
    [ -n "$geometry" ] || return 0
    while [ -f "$active_file" ]; do
        sleep 1
        # stopped (toggle, hardkill) or ffmpeg gone: nothing to follow
        if [ ! -f "$active_file" ] || ! ffmpeg_running; then
            break
        fi
        now=$(fb_geometry)
        if [ -z "$now" ] || [ "$now" = "$geometry" ]; then
            continue
        fi
        # let the mode settle: the same reading twice, 0.5 s apart
        sleep 0.5
        if [ "$(fb_geometry)" != "$now" ]; then
            continue
        fi
        # a toggle or hardkill in progress decides; look again next time
        if [ -f "$lock_file" ]; then
            continue
        fi
        touch "$lock_file"
        stop_ffmpeg_wait
        if [ -f "$active_file" ]; then
            start_ffmpeg
        fi
        rm -f "$lock_file"
        geometry=$now
    done
}

toggle_ffmpeg() {
    sync
    if pgrep -f "ffmpeg -f fbdev -nostdin" >/dev/null; then
        cpuclock 1200
        pkill -2 -f "ffmpeg -f fbdev -nostdin"
        killall -9 imgpop

        if [ "$(cat "$sysdir/config/recCountdown")" -lt 1 ]; then
            show_countdown 0
        else
            show_countdown 1
        fi

        rm -f "$active_file"
    else
        if [ "$(cat "$sysdir/config/recCountdown")" -gt 1 ]; then
            show_countdown $(cat "$sysdir/config/recCountdown")
        else
            short_vibration &
        fi

        if [ -f "$sysdir/config/.recIndicator" ]; then
            show_indicator
        fi

        cpuclock 1600
        start_ffmpeg

        sleep 0.5

        if ! pgrep -f "ffmpeg -f fbdev -nostdin" >/dev/null; then
            return 1
        fi

        touch "$active_file"
        "$sysdir/script/screen_recorder.sh" follow </dev/null >/dev/null 2>&1 &
    fi
    rm -f "$lock_file"
    return 0
}

hardkill_ffmpeg() {
    killall -2 ffmpeg # give it a chance

    sleep 0.5

    if pgrep -f "ffmpeg -f fbdev -nostdin" >/dev/null; then
        killall -9 ffmpeg
        rm -f "$lock_file"
        return 1
    fi

    rm -f "$active_file"
    rm -f "$lock_file"
    killall -9 imgpop
    return 0
}

case "$1" in
toggle)
    toggle_ffmpeg
    exit $?
    ;;
hardkill)
    hardkill_ffmpeg
    exit $?
    ;;
follow)
    follow_geometry
    exit 0
    ;;
*)
    echo "Invalid argument. Usage: $0 {toggle|hardkill}"
    rm -f "$lock_file"
    exit 1
    ;;
esac

rm -f "$lock_file"
exit 0
