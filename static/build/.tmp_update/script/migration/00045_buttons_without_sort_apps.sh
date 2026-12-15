#!/bin/sh

# Tweaks no longer has the tools "Sort apps A to Z" and "Z to A" (Open
# MainUI 1.2.1 sorts Apps by name). X or Y in MainUI set to one of them
# did nothing after the update, and Tweaks showed the button's own action
# while keymap.json still held the tool (Fable review): such a button goes
# back to its own action (""). Other values, and a file jq cannot read,
# are left alone.

KEYMAP=${KEYMAP_CONFIG:-/mnt/SDCARD/.tmp_update/config/keymap.json}
JQ=${JQ:-/mnt/SDCARD/.tmp_update/bin/jq}

[ -f "$KEYMAP" ] || exit 0
"$JQ" -e 'type == "object" and
    ([.mainui_button_x, .mainui_button_y] | any(. == "tool:sort_apps_az" or . == "tool:sort_apps_za"))' \
    "$KEYMAP" > /dev/null 2>&1 || exit 0

tmp="$KEYMAP.tmp"
"$JQ" --tab 'def gone: . == "tool:sort_apps_az" or . == "tool:sort_apps_za";
    if (.mainui_button_x | gone) then .mainui_button_x = "" else . end |
    if (.mainui_button_y | gone) then .mainui_button_y = "" else . end' \
    "$KEYMAP" > "$tmp" 2> /dev/null
if [ -s "$tmp" ] && sync; then
    mv -f "$tmp" "$KEYMAP"
    sync
else
    rm -f "$tmp"
fi
exit 0
