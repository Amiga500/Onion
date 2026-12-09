#!/bin/sh

# The Favorites Editor (robcodedev) moved from "PC Tools" into its own
# folder, "PC Tools/Favorites Editor", with all the files of its repository
# (robcodedev, 4.6.0). An update adds the folder but leaves the two files
# of the old place, a second copy of the editor. Once, on update: they go,
# only when the new folder is there.

SDCARD=${SDCARD:-/mnt/SDCARD}
PC_TOOLS="$SDCARD/PC Tools"

[ -f "$PC_TOOLS/Favorites Editor/onionos-favorites-editor.html" ] || exit 0

rm -f "$PC_TOOLS/Favorites Editor.html" "$PC_TOOLS/Favorites Editor LICENSE.txt"

exit 0
