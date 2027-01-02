#!/bin/sh
# Read in by launchers that do not set it: without it, wpa_supplicant was
# looked for in /app and Wi-Fi ended (after the hotspot, Guigacmt).
miyoodir=/mnt/SDCARD/miyoo

# The mute and the volume of the first output: "0 -19". The mute first: an
# empty volume cannot take its place.
get_curlevel() {
    awk '/LineOut/ { gsub(",", "", $8); print $6, $8; exit }' "${mi_ao:-/proc/mi_modules/mi_ao/mi_ao0}"
}

# Lowest pid with this exact process name, no program started (as in
# update_networking.sh).
lowest_pid_named() { # sets found_pid
    found_pid=
    for _pd in "${proc_dir:-/proc}"/[0-9]*; do
        read -r _pc 2> /dev/null < "$_pd/comm" || continue
        [ "$_pc" = "$1" ] || continue
        _pp=${_pd##*/}
        if [ -z "$found_pid" ] || [ "$_pp" -lt "$found_pid" ]; then
            found_pid=$_pp
        fi
    done
}

# when wifi is restarted, udhcpc and wpa_supplicant may be started with libpadsp.so preloaded, this is bad as they can hold mi_ao open even after audioserver has been killed.
libpadspblocker() {
    lowest_pid_named wpa_supplicant
    wpa_pid=$found_pid
    lowest_pid_named udhcpc
    udhcpc_pid=$found_pid
    if [ -n "$wpa_pid" ] && [ -n "$udhcpc_pid" ]; then
        if grep -q "libpadsp.so" /proc/$wpa_pid/maps || grep -q "libpadsp.so" /proc/$udhcpc_pid/maps; then
            echo "Network Checker: $wpa_pid(WPA) and $udhcpc_pid(UDHCPC) found preloaded with libpadsp.so"
            unset LD_PRELOAD
            killall -9 wpa_supplicant
            killall -9 udhcpc
            $miyoodir/app/wpa_supplicant -B -D nl80211 -iwlan0 -c /appconfigs/wpa_supplicant.conf &
            . /mnt/SDCARD/.tmp_update/script/network/dhcp.sh
            start_dhcp
            echo "Network Checker: Removing libpadsp.so preload on wpa_supp/udhcpc"
        fi
    fi
}

kill_audio_servers() {
    pkill -9 -f "audioserver"
    killall -q "audioserver.mod"
}

set_snd_level() {
    local target_vol="$1"
    local target_mute="$2"
    local current
    local start_time
    local elapsed_time

    start_time=$(date +%s)
    while [ ! -e /proc/mi_modules/mi_ao/mi_ao0 ]; do
        sleep 0.2
        elapsed_time=$(($(date +%s) - start_time))
        if [ "$elapsed_time" -ge 30 ]; then
            echo "Timed out waiting for /proc/mi_modules/mi_ao/mi_ao0"
            return 1
        fi
    done

    start_time=$(date +%s)
    while true; do
        echo "set_ao_volume 0 ${target_vol}dB" >/proc/mi_modules/mi_ao/mi_ao0
        echo "set_ao_volume 1 ${target_vol}dB" >/proc/mi_modules/mi_ao/mi_ao0
        echo "set_ao_mute ${target_mute}" >/proc/mi_modules/mi_ao/mi_ao0

        current=$(get_curlevel)

        if [ "$current" = "$target_mute $target_vol" ]; then
            echo "Volume set to ${target_vol}dB, Mute status: ${target_mute}"
            return 0
        fi

        elapsed_time=$(($(date +%s) - start_time))
        if [ "$elapsed_time" -ge 360 ]; then
            echo "Timed out trying to set volume and mute status"
            return 1
        fi

        sleep 0.2
    done
}

main() {
    curmute=$(get_curlevel)
    curvol=${curmute#* }
    curmute=${curmute%% *}
    kill_audio_servers
    libpadspblocker
    # No level to put back when the audio server had not opened the output yet
    # (one game right after another, a game resumed at boot). With an empty
    # volume the level was never reached: it was written every 0.2 s for 6
    # minutes, and a game closed at that moment could stop for ever, the driver
    # closing its output while a write to it was waiting (only a restart helps).
    [ -n "$curvol" ] && [ -n "$curmute" ] || return 0
    set_snd_level "${curvol}" "${curmute}" &
}

main
