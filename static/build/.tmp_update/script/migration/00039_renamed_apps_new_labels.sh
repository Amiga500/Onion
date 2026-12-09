#!/bin/sh

# Three apps have a new name in RedOnion: Battery Monitor became
# "RedOnion Battery Monitor", the 240p Test Suite was "Display
# Calibration" (the name of Rob's DisplayCal now), the OTA app is
# "RedOnion OTA Update". Package Manager keeps the label of an installed
# app on update (pacman_install.sh), so the old names stayed until the app
# was removed and installed again (tester report, 4.6.0-b4). Once, before
# Package Manager updates the apps: an old default name becomes the new
# one; a name the user chose stays. The new file is synced before it
# replaces the old one: a power cut on FAT must not leave config.json
# empty (the app would be gone from Apps).

SDCARD=${SDCARD:-/mnt/SDCARD}

# rename <app folder> <new label> <old label>...
rename() {
    config="$SDCARD/App/$1/config.json"
    new=$2
    shift 2
    [ -f "$config" ] || return 0
    for old in "$@"; do
        grep -q "\"label\"[[:space:]]*:[[:space:]]*\"$old\"" "$config" || continue
        sed -r "s/(\"label\"[[:space:]]*:[[:space:]]*)\"$old\"/\1\"$new\"/" "$config" > "$config.tmp" &&
            [ -s "$config.tmp" ] && sync && mv -f "$config.tmp" "$config"
        rm -f "$config.tmp"
        return 0
    done
}

rename BatteryMonitorUI "RedOnion Battery Monitor" "Battery Monitor" "Onion Battery Tool"
rename 240pSuite "240p Test Suite" "Display Calibration"
rename OtaUpdate "RedOnion OTA Update" "Onion OTA update" "RedOnion OTA update"

exit 0
