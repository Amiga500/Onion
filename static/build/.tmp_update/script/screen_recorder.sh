#!/bin/sh
export sysdir=/mnt/SDCARD/.tmp_update
export miyoodir=/mnt/SDCARD/miyoo
export LD_LIBRARY_PATH="/lib:/config/lib:$miyoodir/lib:$sysdir/lib:$sysdir/lib/parasyte"
export PATH="$sysdir/bin:$PATH"

re_dir="/mnt/SDCARD/Media/Videos/Recorded"
active_file="/tmp/recorder_active"
lock_file="/tmp/screen_recorder.lock"
follow_pid_file="/tmp/recorder_follow.pid"
rec_icon="$sysdir/res/rec.png"
disp_proc="/proc/mi_modules/mi_disp/mi_disp0"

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

    if [ "$count" -gt 1 ]; then
        pulsating_vibration $(($count * 2)) &
    else
        pulsating_vibration 1 &
    fi

    pulse_display "$count"
}

# The panel's colour pulses, count times: seen on the screen, never in the
# video (the panel, not the framebuffer). Also how the recorder shows on
# the screen that it started or stopped (the icon is in the video).
pulse_display() {
    count="${1:-0}"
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

    for i in $(seq 1 "$count"); do
        for step in $(seq 1 10); do
            new_blue=$(echo "$original_colour $pulse_colour" | awk -v step="$step" '{printf "%.0f", $1 + ($4 - $1) * step / 10}')
            new_green=$(echo "$original_colour $pulse_colour" | awk -v step="$step" '{printf "%.0f", $2 + ($5 - $2) * step / 10}')
            new_red=$(echo "$original_colour $pulse_colour" | awk -v step="$step" '{printf "%.0f", $3 + ($6 - $3) * step / 10}')

            echo "colortemp 0 0 0 0 $new_blue $new_green $new_red" >"$disp_proc"
            usleep 20000
        done

        for step in $(seq 1 10); do
            new_blue=$(echo "$pulse_colour $original_colour" | awk -v step="$step" '{printf "%.0f", $1 + ($4 - $1) * step / 10}')
            new_green=$(echo "$pulse_colour $original_colour" | awk -v step="$step" '{printf "%.0f", $2 + ($5 - $2) * step / 10}')
            new_red=$(echo "$pulse_colour $original_colour" | awk -v step="$step" '{printf "%.0f", $3 + ($6 - $3) * step / 10}')

            echo "colortemp 0 0 0 0 $new_blue $new_green $new_red" >"$disp_proc"
            usleep 20000
        done
    done

    # The pulse ends on the neutral 128s: DisplayCal's calibration, written
    # at boot, was gone until a reboot (Fable review). Put back, as the
    # filter does when it fades out; with the filter on its colours stay.
    _dc=${displaycal_launcher:-/mnt/SDCARD/App/DisplayCal/launch.sh}
    if [ "$count" -gt 0 ] && [ "$original_colour" = "$default_colour" ] && [ -f "$_dc" ]; then
        sh "$_dc" --apply
    fi
}

# imgpop, a prebuilt from upstream, draws at fixed places of a 640x480
# screen: on a 752x560 panel (Mini v4, Mini Flip) the icon was not seen.
# Tweaks hides the option there; a .recIndicator set before is ignored.
# The Flip (model 285) is told by its model: its resolution file can say
# 640x480, the mode it starts in (Machiavallian, Flip).
indicator_fits() {
    [ "$(cat "${device_model_file:-/tmp/deviceModel}" 2>/dev/null)" != 285 ] &&
        [ "$(cat "${screen_resolution_file:-/tmp/screen_resolution}" 2>/dev/null || echo 640x480)" = 640x480 ]
}

show_indicator() {
    indicator_fits || return 0
    imgpop 10000 0 $rec_icon 155 442 >/dev/null 2>&1 &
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

# Recording profiles (Tweaks > Screen recorder > Profile, config/recProfile),
# from robcodedev's measurements: the original recorder captured about 9.6
# frames a second at 640x480, 60-70 % of the video's frames being copies.
#   0 High quality  100 %, 2 threads, CRF 23, 25 fps
#   1 Native fast   100 %, 1 thread, QP 28, less motion search, 15 fps
#   2 Balanced       75 %, 1 thread, QP 28, less motion search, 20 fps
#   3 Performance    50 %, 1 thread, QP 30, less motion search, 25 fps
# All: x264 ultrafast with zero latency, no bitrate cap, the frames' own
# times (no copies), scaled before the 180-degree turn.
rec_profile() {
    p=$(cat "$sysdir/config/recProfile" 2>/dev/null)
    case "$p" in
    0 | 1 | 2 | 3) echo "$p" ;;
    *) echo 1 ;;
    esac
}

# Frames captured each second: config/recFps (10, 15, 20, 25 or 30), or
# Auto (no file, 0): the profile's.
rec_fps() { # profile
    f=$(cat "$sysdir/config/recFps" 2>/dev/null)
    case "$f" in
    10 | 15 | 20 | 25 | 30)
        echo "$f"
        return
        ;;
    esac
    case "$1" in
    0) echo 25 ;;
    1) echo 15 ;;
    2) echo 20 ;;
    *) echo 25 ;;
    esac
}

# The video's size for a profile, from the screen's ("640x480 32 2560",
# fb_geometry): a share of it, even (H.264 4:2:0), as "480:360".
rec_size() { # profile, geometry
    wh=${2%% *}
    w=${wh%x*}
    h=${wh#*x}
    case "$1" in
    2) num=3 den=4 ;;
    3) num=1 den=2 ;;
    *) num=1 den=1 ;;
    esac
    echo "$((w * num / den / 2 * 2)):$((h * num / den / 2 * 2))"
}

# ffmpeg's options after the input, for a profile and the screen's geometry
rec_output_args() { # profile, geometry
    vf="vflip,hflip,format=yuv420p"
    case "$1" in
    2 | 3) vf="scale=$(rec_size "$1" "$2"),$vf" ;;
    esac
    case "$1" in
    0) enc="-threads 2 -crf 23" ;;
    3) enc="-threads 1 -qp 30 -x264-params me=dia:subme=0:merange=4" ;;
    *) enc="-threads 1 -qp 28 -x264-params me=dia:subme=0:merange=4" ;;
    esac
    echo "-fps_mode passthrough -vf $vf -c:v libx264 -preset ultrafast -tune zerolatency $enc"
}

# A new file named after the time, never one that exists (two files can
# start in the same second when the screen mode changes).
start_ffmpeg() {
    name=$(date +%Y%m%d%H%M%S)
    file="$name.mp4"
    n=2
    while [ -e "$file" ]; do
        file="${name}_$n.mp4"
        n=$((n + 1))
    done
    profile=$(rec_profile)
    # no * or ? in the options: unquoted, they are split on spaces only
    ffmpeg -f fbdev -nostdin -framerate "$(rec_fps "$profile")" -i /dev/fb0 $(rec_output_args "$profile" "$(fb_geometry)") "$file" >/dev/null 2>&1 &
}

# CPU boost (Tweaks, on unless config/.recCpuBoostOff): 1600 MHz while
# recording. Games and emulators set their own clock or governor when they
# start, which left the recording at 1200 MHz: the follower sets it again.
# The clock to go back to is the one the system or the game last asked for.
rec_cpu_file="/tmp/recorder_cpu"
gov_file="/sys/devices/system/cpu/cpufreq/policy0/scaling_governor"
# keymon's standby (system_powersave_on): its saved state, then powersave
powersave_state_file="/tmp/.powersave_state"

rec_boost_on() {
    [ ! -f "$sysdir/config/.recCpuBoostOff" ]
}

# Someone else set the CPU: not the boost's governor, or not its clock
# (cpuclock reads the hardware's).
rec_cpu_overridden() { # governor, MHz
    [ "$1" != userspace ] || [ "${2:-0}" -lt 1590 ] || [ "${2:-0}" -gt 1610 ]
}

# A clock already above the boost's (keymon's CPU clock hotkey goes up to
# 1800 MHz, a core's cpuclock.txt too): the boost would slow it down.
rec_cpu_faster() { # governor, MHz
    [ "$1" = userspace ] && [ "${2:-0}" -gt 1610 ]
}

rec_cpu_boost() {
    rec_boost_on || return 0
    # cpuclock knows only some models: elsewhere the clock is left alone
    mhz=$(cpuclock 2>/dev/null) || return 0
    case "$mhz" in
    "" | *[!0-9]*) return 0 ;;
    esac
    gov=$(cat "$gov_file" 2>/dev/null)
    # a state not put back yet stays the one to go back to: saving now
    # would make the boost's 1600 MHz the usual clock
    [ -f "$rec_cpu_file" ] || echo "$gov $mhz" >"$rec_cpu_file"
    rec_cpu_faster "$gov" "$mhz" || cpuclock 1600 >/dev/null 2>&1
}

# While recording (the follower, each second)
rec_cpu_keep() {
    [ -f "$rec_cpu_file" ] || return 0
    # In standby: the follower is not stopped (its parent has ended), and
    # powersave taken for a game's setting was boosted over, then put back
    # at the stop. keymon restores its own state on waking.
    [ -f "$powersave_state_file" ] && return 0
    gov=$(cat "$gov_file" 2>/dev/null)
    [ "$gov" = powersave ] && return 0
    mhz=$(cpuclock 2>/dev/null)
    rec_cpu_overridden "$gov" "$mhz" || return 0
    # recheck: the recording may have stopped meanwhile
    [ -f "$active_file" ] || return 0
    echo "$gov $mhz" >"$rec_cpu_file"
    rec_cpu_faster "$gov" "$mhz" || cpuclock 1600 >/dev/null 2>&1
}

# Back to the governor (ondemand...) or the fixed clock asked for last
rec_cpu_restore() {
    [ -f "$rec_cpu_file" ] || return 0
    read -r gov mhz <"$rec_cpu_file"
    rm -f "$rec_cpu_file"
    if [ "$gov" = userspace ] && [ -n "$mhz" ]; then
        cpuclock "$mhz" >/dev/null 2>&1
    elif [ -n "$gov" ]; then
        echo "$gov" >"$gov_file"
    fi
}

# The follower (follow_geometry) ends with the recording; stopped first so
# it can't boost the CPU again after rec_cpu_restore.
stop_follower() {
    pid=$(cat "$follow_pid_file" 2>/dev/null)
    [ -n "$pid" ] && kill "$pid" 2>/dev/null
    rm -f "$follow_pid_file"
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
# It also keeps the CPU boost (rec_cpu_keep).
follow_geometry() {
    echo $$ >"$follow_pid_file"
    geometry=$(fb_geometry)
    while [ -f "$active_file" ]; do
        sleep 1
        # stopped (toggle, hardkill): they put the CPU back
        if [ ! -f "$active_file" ]; then
            break
        fi
        # ffmpeg gone by itself (card full, a restart that failed): nobody
        # else puts the CPU back or ends the recording
        if ! ffmpeg_running; then
            rec_cpu_restore
            rm -f "$active_file" "$follow_pid_file"
            break
        fi
        rec_cpu_keep
        [ -n "$geometry" ] || continue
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
        stop_follower
        rec_cpu_restore
        pkill -2 -f "ffmpeg -f fbdev -nostdin"
        killall -9 imgpop

        # one pulse also with the countdown off: the stop is seen
        show_countdown 1

        rm -f "$active_file"
    else
        if [ "$(cat "$sysdir/config/recCountdown")" -gt 1 ]; then
            show_countdown $(cat "$sysdir/config/recCountdown")
        else
            short_vibration &
            pulse_display 1
        fi

        if [ -f "$sysdir/config/.recIndicator" ]; then
            show_indicator
        fi

        rec_cpu_boost
        start_ffmpeg

        sleep 0.5

        if ! pgrep -f "ffmpeg -f fbdev -nostdin" >/dev/null; then
            rec_cpu_restore
            killall -9 imgpop
            rm -f "$lock_file"
            return 1
        fi

        touch "$active_file"
        "$sysdir/script/screen_recorder.sh" follow </dev/null >/dev/null 2>&1 &
    fi
    rm -f "$lock_file"
    return 0
}

hardkill_ffmpeg() {
    stop_follower
    rec_cpu_restore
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
