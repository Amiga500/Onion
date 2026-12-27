#!/bin/sh
# From Onion only: Roms/<folder>/miyoogamelist.xml files that Onion's MainUI
# did not use are renamed to miyoogamelist.xml.old, never deleted.
# That MainUI stopped at the first <game> without <path>, <name> or <image>.
# When it was the first one, or the list had no games, it listed the folder's
# files. Open MainUI reads such a list: after Refresh roms the games not in it
# were gone, their folders too, and with no games the console was empty
# (robcodedev).
# A list whose first game is whole was in use, and stays. So does a file that
# Open MainUI cannot use either (cut off, no <gameList>): it lists the files.

SD=${SD:-/mnt/SDCARD}
ACTIVE=${ACTIVE:-/tmp/active_migrations}

# 00022 is RedOnion's first migration (Onion has none after 00020): it is
# among those of this update only when coming from Onion.
grep -q '/00022_' "$ACTIVE" 2> /dev/null || exit 0

# Whether Onion's MainUI left the list $1 out. Reads up to the first game only.
list_unused() {
    [ "$(awk '
        BEGIN { RS = ">" }
        skip != "" { if ($0 ~ skip) skip = ""; next }
        {
            if ((i = index($0, "<!--")) > 0) {
                if (substr($0, i + 4) !~ /--$/) skip = "--$"
                next
            }
            if ((i = index($0, "<![CDATA[")) > 0) {
                if (substr($0, i + 9) !~ /\]\]$/) skip = "\\]\\]$"
                next
            }
            if (index($0, "<") == 0) next
            tag = $0
            sub(/^.*</, "", tag)
            closed = (tag ~ /\/$/)
            sub(/[ \t\r\n].*$/, "", tag)
            sub(/\/$/, "", tag)
            if (!list) {
                if (tag != "gameList") next
                list = 1
                if (closed) { print "unused"; exit }
            }
            else if (!game) {
                if (tag == "/gameList") { print "unused"; exit }
                if (tag != "game") next
                game = 1
                if (closed) { print "unused"; exit }
            }
            else if (tag == "path") path = 1
            else if (tag == "name") name = 1
            else if (tag == "image") image = 1
            else if (tag == "/game") {
                if (!path || !name || !image) print "unused"
                exit
            }
        }' "$1" 2> /dev/null)" = unused ]
}

for xml in "$SD"/Roms/*/miyoogamelist.xml; do
    [ -f "$xml" ] || continue
    list_unused "$xml" || continue
    old="$xml.old"
    n=1
    while [ -e "$old" ]; do
        n=$((n + 1))
        old="$xml.old$n"
    done
    mv "$xml" "$old" && echo "Not used by Onion: $xml, now ${old##*/}"
done
sync
exit 0
