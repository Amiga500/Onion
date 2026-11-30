#!/bin/sh
# Battery Saver: one press turns it on, the next press turns it off and puts
# everything back as it was.
#
# On:  brightness down to 4 (never raised if it is already lower) and, on the
#      models with Wi-Fi (Mini Plus, Mini Flip), Wi-Fi off.
# Off: the brightness and the Wi-Fi state from before.
#
# Measured on a Mini Plus (RedOnion 4.5.0, PMIC current x voltage, 20 s
# averages, idle in an app): Wi-Fi on + brightness 7 = 1516 mW, Wi-Fi off =
# 1135 mW (-25%), Wi-Fi off + brightness 4 = 1058 mW (-30%), about 40% more
# play time. Lowering the CPU clock of light RetroArch cores was also tried:
# gpSP at 800 instead of 1200 MHz saved only ~2%, so it is not done here.
#
# Settings are changed the way Tweaks does it: system.json, then
# /tmp/settings_changed (keymon and MainUI reload it, otherwise they would put
# the old values back) and /tmp/network_changed (runtime.sh applies the Wi-Fi
# change through update_networking.sh when this app exits).

cd "$(dirname "$0")" || exit 1

SYS=/appconfigs/system.json
STATE=./state_on
SAVED=./saved.env
ECO_BRIGHTNESS=4
LABEL_OFF="Battery Saver"
LABEL_ON="Battery Saver (on)"

model=$(cat /tmp/deviceModel 2> /dev/null)
has_wifi=0
case "$model" in 354 | 285) has_wifi=1 ;; esac

json_get() { /customer/app/jsonval "$1"; }
json_set() {
    sed -i "s/\"$1\":[[:space:]]*[0-9]*/\"$1\":\t$2/" "$SYS"
}
apply_brightness() {
    # Same curve as display_brightnessToRaw() (common/system/display.h)
    raw=$(awk "BEGIN { print int(3 * exp(0.350656 * $1) + 0.5) }")
    echo "$raw" > /sys/class/pwm/pwmchip0/pwm0/duty_cycle
}
set_label() {
    sed -i "s/\"label\":.*/\"label\":\t\"$1\",/" config.json
}

if [ -f "$STATE" ]; then
    BRIGHTNESS=7
    WIFI=1
    [ -f "$SAVED" ] && . "$SAVED"

    json_set brightness "$BRIGHTNESS"
    apply_brightness "$BRIGHTNESS"
    if [ $has_wifi -eq 1 ]; then
        json_set wifi "$WIFI"
        touch /tmp/network_changed
    fi
    touch /tmp/settings_changed
    rm -f "$STATE"
    set_label "$LABEL_OFF"
    sync

    infoPanel --title "BATTERY SAVER OFF" --message "Brightness back to $BRIGHTNESS.\nWi-Fi back as it was.\n \nPress the app again to turn it on."
else
    BRIGHTNESS=$(json_get brightness)
    WIFI=$(json_get wifi)
    echo "BRIGHTNESS=${BRIGHTNESS:-7}" > "$SAVED"
    echo "WIFI=${WIFI:-1}" >> "$SAVED"

    level=$ECO_BRIGHTNESS
    [ -n "$BRIGHTNESS" ] && [ "$BRIGHTNESS" -lt "$level" ] && level=$BRIGHTNESS
    json_set brightness "$level"
    apply_brightness "$level"
    msg="Brightness $level (you can still change it with the keys)."
    if [ $has_wifi -eq 1 ]; then
        json_set wifi 0
        touch /tmp/network_changed
        msg="$msg\nWi-Fi off."
    fi
    touch /tmp/settings_changed
    touch "$STATE"
    set_label "$LABEL_ON"
    sync

    infoPanel --title "BATTERY SAVER ON" --message "$msg\n \nPress the app again to turn it off\nand restore everything."
fi
