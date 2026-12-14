#!/bin/sh

# Apps as a grid by default (console-view.json "apps": "grid", Open MainUI
# 1.2.1; Amiga500, 14/12): Open MainUI shows the list while the key is
# missing. Tweaks writes every choice, List included ("apps": "list"), so
# the key is written once here, for new installs and updates, and again by
# Tweaks' Reset system tweaks. An "apps" already there stays. Without
# console-view.json one is made with only this key. A file jq cannot read,
# or that is not a JSON object, is left alone.

CONFIG=${CONSOLE_VIEW_CONFIG:-/mnt/SDCARD/.tmp_update/config/console-view.json}
JQ=${JQ:-/mnt/SDCARD/.tmp_update/bin/jq}

tmp="$CONFIG.tmp"
if [ -f "$CONFIG" ]; then
    "$JQ" -e 'type == "object" and .apps == null' "$CONFIG" > /dev/null 2>&1 || exit 0
    "$JQ" --tab '.apps = "grid"' "$CONFIG" > "$tmp" 2> /dev/null
else
    mkdir -p "$(dirname "$CONFIG")"
    "$JQ" -n --tab '{apps: "grid"}' > "$tmp" 2> /dev/null
fi
if [ -s "$tmp" ] && sync; then
    mv -f "$tmp" "$CONFIG"
    sync
else
    rm -f "$tmp"
fi
exit 0
