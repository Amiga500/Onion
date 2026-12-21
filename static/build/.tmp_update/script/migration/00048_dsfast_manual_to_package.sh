#!/bin/sh

# dsfast installed by hand (its release zip: Emu/NDS/launch.sh and
# Emu/NDS/libs/libdsfast.so) stopped working after an update: the update
# copies DraStic's package again, launch.sh included, and RedOnion's
# launcher starts dsfast only from Emu/NDS/dsfast, where the Package
# Manager's package (4.6.1) puts it. So the package is installed here when
# the manual library is found; the Package Manager then keeps it on the
# next updates. Copied to dsfast.tmp first, then renamed: a power loss
# leaves no half package that would look installed.

SD=${SDCARD_ROOT:-/mnt/SDCARD}
NDS="$SD/Emu/NDS"
PKG="$SD/App/PackageManager/data/Emu/Nintendo - DS (dsfast for DraStic)/Emu/NDS/dsfast"

[ -f "$NDS/libs/libdsfast.so" ] || exit 0
[ -f "$NDS/dsfast/launch.sh" ] && exit 0
[ -f "$PKG/launch.sh" ] || exit 0

rm -rf "$NDS/dsfast.tmp" "$NDS/dsfast"
cp -r "$PKG" "$NDS/dsfast.tmp" && sync && mv "$NDS/dsfast.tmp" "$NDS/dsfast"
sync
exit 0
