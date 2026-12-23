#!/bin/sh

# Game core (GLO) reads the list of every core, core_extensions.cache, and
# keeps one list per ROM extension made from it (ext_cores_<ext>.cache).
# 4.6.0 shipped the first with every line empty (";gpsp_libretro;", the
# build's awk) and "No core to choose" showed on every console (#368); the
# per-extension lists were then saved empty. Remove a list with a line
# without name, and every per-extension list, once: Game core makes them
# again. A whole list (made on the device, or a new RetroArch package's)
# stays.

RA_DIR=${RA_DIR:-/mnt/SDCARD/RetroArch/.retroarch}
cache_dir="$RA_DIR/cores/cache"

[ -d "$cache_dir" ] || exit 0

if grep -q '^;' "$cache_dir/core_extensions.cache" 2> /dev/null; then
    rm -f "$cache_dir/core_extensions.cache"
fi
rm -f "$cache_dir"/ext_cores_*.cache 2> /dev/null
exit 0
