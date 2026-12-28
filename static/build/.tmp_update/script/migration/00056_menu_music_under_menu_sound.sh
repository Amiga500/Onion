#!/bin/sh

# "Menu music" (Open MainUI 2.0.0) under "Menu sound" in an order of the
# Settings chosen before it was there: Open MainUI puts a row that
# main-menu.json's "settings" does not name after all the others. Without
# "settings" its own order is right. A list ([...]) shows only what it
# names: left alone, as a file jq cannot read.

CONFIG=${MAIN_MENU_CONFIG:-/mnt/SDCARD/.tmp_update/config/main-menu.json}
JQ=${JQ:-/mnt/SDCARD/.tmp_update/bin/jq}

[ -f "$CONFIG" ] || exit 0

ADD='def sound: . == "sound" or . == "menuSound" or . == "menu_sound";
    if type != "object" or (.settings | type) != "object" or .settings.music != null or
        (any(.settings | keys[]; sound) | not) then empty else . end |
    .settings |= (. as $old | reduce keys_unsorted[] as $key ({};
        .[$key] = $old[$key] | if ($key | sound) and .music == null then .music = true else . end))'

tmp="$CONFIG.tmp"
if "$JQ" --tab "$ADD" "$CONFIG" > "$tmp" 2> /dev/null && [ -s "$tmp" ] && sync; then
    mv -f "$tmp" "$CONFIG"
    sync
else
    rm -f "$tmp"
fi
exit 0
