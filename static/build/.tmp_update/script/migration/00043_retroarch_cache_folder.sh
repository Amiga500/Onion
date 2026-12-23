#!/bin/sh
# RetroArch extracted a zipped game next to the zip (cache_directory ""),
# and a crash, a forced stop or a power cut left the copy there: a second
# copy of the game in its list. It now extracts into RetroArch's cache
# folder, which runtime.sh empties at each boot. Changed only where it is
# still Onion's "" (a folder chosen in RetroArch stays). Copies already left
# next to the zips are not removed: nothing tells them from the user's games.

RA_DIR=${RA_DIR:-/mnt/SDCARD/RetroArch/.retroarch}
RA_CFG="$RA_DIR/retroarch.cfg"
CACHE="$RA_DIR/cache"

[ -f "$RA_CFG" ] || exit 0
mkdir -p "$CACHE"
grep -q '^cache_directory = ""$' "$RA_CFG" || exit 0
sed "s#^cache_directory = \"\"\$#cache_directory = \"$CACHE\"#" \
    "$RA_CFG" > "$RA_CFG.tmp" && [ -s "$RA_CFG.tmp" ] && sync && mv -f "$RA_CFG.tmp" "$RA_CFG"
rm -f "$RA_CFG.tmp"
sync
exit 0
