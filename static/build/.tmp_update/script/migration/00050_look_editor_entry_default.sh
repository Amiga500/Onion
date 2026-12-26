#!/bin/sh

# "Look editor" in the home screen's SELECT menu by default: one of the three
# "custom" entries of main-menu.json that Open MainUI shows. Only a free one
# is taken, and nothing changes when the entry is already there, also turned
# off (Tweaks > Home > Tabs and menus > SELECT menu). Run again by Tweaks'
# Reset system tweaks. A file jq cannot read, or that is not a JSON object,
# is left alone. Without main-menu.json one is made with the entries Open
# MainUI shows then (refresh, search, tweaks) and this one.

CONFIG=${MAIN_MENU_CONFIG:-/mnt/SDCARD/.tmp_update/config/main-menu.json}
JQ=${JQ:-/mnt/SDCARD/.tmp_update/bin/jq}
LAUNCH=/mnt/SDCARD/.tmp_update/script/look_editor.sh

ADD='if type != "object" or ((.custom // {}) | type) != "object" or
        any((.custom // {})[]; type == "object" and .launch == $launch) then empty else . end |
    . as $root |
    [("custom1", "custom2", "custom3") | select($root.custom[.] == null)][0] as $key |
    if $key == null then empty else . end |
    if .context == null then .context = {refresh: true, search: true, tweaks: true} else . end |
    if (.context | type) == "object" then .context[$key] = true
    elif (.context | type) == "array" then .context = (.context - [$key]) + [$key]
    else empty end |
    .custom[$key] = {label: "Look editor", launch: $launch}'

tmp="$CONFIG.tmp"
if [ -f "$CONFIG" ]; then
    "$JQ" --tab --arg launch "$LAUNCH" "$ADD" "$CONFIG" > "$tmp" 2> /dev/null || rm -f "$tmp"
else
    mkdir -p "$(dirname "$CONFIG")"
    echo '{}' | "$JQ" --tab --arg launch "$LAUNCH" "$ADD" > "$tmp" 2> /dev/null || rm -f "$tmp"
fi
if [ -s "$tmp" ] && sync; then
    mv -f "$tmp" "$CONFIG"
    sync
else
    rm -f "$tmp"
fi
exit 0
