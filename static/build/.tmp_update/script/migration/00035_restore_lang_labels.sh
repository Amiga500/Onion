#!/bin/sh

# Before 4.6.0, hidden labels (a theme's or Tweaks' "hideLabels") wrote a
# space over 14 strings of every miyoo/app/lang/*.lang (Expert, Favorites,
# Games, Settings, Recents, Apps; CANCEL, OK, SELECT, BACK, EXIT, SAVE AND
# EXIT, NEXT, DELETE), after copying the files to lang_backup. Open MainUI
# uses them as page titles too, which went (robcodedev's themefix_red.md).
# Put back, once, only those strings still a single space, from the same
# file in lang_backup when it has them. Other strings, other files and
# lang_backup stay as they are; a file is written only when it changes.
# Strings with no copy are left to Open MainUI's own fallback.

LANG_DIR=${LANG_DIR:-/mnt/SDCARD/miyoo/app/lang}
LANG_BACKUP=${LANG_BACKUP:-/mnt/SDCARD/miyoo/app/lang_backup}
JQ=${JQ:-/mnt/SDCARD/.tmp_update/bin/jq}

IDS='["0","1","2","15","18","107","45","46","88","89","111","112","300","304"]'

# The keys to put back: blank here, a real string in the copy
FIND='[$ids[] as $k | select(.[$k] == " ") | select(($bk[0][$k] | type) == "string") | select($bk[0][$k] != " " and $bk[0][$k] != "") | $k]'

[ -d "$LANG_DIR" ] && [ -d "$LANG_BACKUP" ] || exit 0

for file in "$LANG_DIR"/*.lang; do
    [ -f "$file" ] || continue
    backup="$LANG_BACKUP/$(basename "$file")"
    [ -f "$backup" ] || continue
    keys=$("$JQ" -c --argjson ids "$IDS" --slurpfile bk "$backup" "$FIND" "$file" 2> /dev/null) || continue
    [ -n "$keys" ] && [ "$keys" != "[]" ] || continue
    if "$JQ" --argjson keys "$keys" --slurpfile bk "$backup" \
        'reduce $keys[] as $k (.; .[$k] = $bk[0][$k])' "$file" > "$file.tmp" 2> /dev/null &&
        [ -s "$file.tmp" ] &&
        "$JQ" -e 'type == "object"' "$file.tmp" > /dev/null 2>&1; then
        # read back whole first: a write cut short (a full card) is not
        # put in place of the language
        sync
        mv -f "$file.tmp" "$file"
    else
        rm -f "$file.tmp"
    fi
done
sync
exit 0
