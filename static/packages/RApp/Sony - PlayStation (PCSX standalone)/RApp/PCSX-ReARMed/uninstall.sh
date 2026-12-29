#!/bin/sh
# The memory cards and the states stay: they are the user's saves
cd /mnt/SDCARD/RApp/PCSX-ReARMed 2> /dev/null || exit 0
for f in * .[!.]*; do
    [ "$f" = .pcsx ] || rm -rf "$f"
done
for f in .pcsx/* .pcsx/.[!.]*; do
    case "$f" in
        .pcsx/memcards | .pcsx/sstates) ;;
        *) rm -rf "$f" ;;
    esac
done
# (only when there are none)
rmdir .pcsx/memcards .pcsx/sstates .pcsx 2> /dev/null
cd ..
rmdir PCSX-ReARMed 2> /dev/null
exit 0
