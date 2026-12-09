#!/bin/sh

# Console list rows: RedOnion shows each console's small picture
# (console-view.json list.row_icon "console", Open MainUI 1.2.0 rc8) by
# default; Open MainUI shows the folder icon while row_icon is missing
# (Amiga500, 7/12). Tweaks writes every choice, Folder included, so the key
# is written once here, for new installs (after 00026 made the file) and
# updates. A row_icon already there stays, and so does the older
# "folder_icon": false (no icons). Without console-view.json there are no
# console pictures (00026 did not make it), and nothing is done. A file jq
# cannot read or a "list" that is not an object is left alone.

CONFIG=${CONSOLE_VIEW_CONFIG:-/mnt/SDCARD/.tmp_update/config/console-view.json}
JQ=${JQ:-/mnt/SDCARD/.tmp_update/bin/jq}

[ -f "$CONFIG" ] || exit 0

"$JQ" -e '(.list == null or (.list | type) == "object")
    and (.list.row_icon == null) and (.list.folder_icon != false)' "$CONFIG" > /dev/null 2>&1 || exit 0

tmp="$CONFIG.tmp"
if "$JQ" --tab '.list.row_icon = "console"' "$CONFIG" > "$tmp" 2> /dev/null &&
    [ -s "$tmp" ] && sync; then
    mv -f "$tmp" "$CONFIG"
else
    rm -f "$tmp"
fi
