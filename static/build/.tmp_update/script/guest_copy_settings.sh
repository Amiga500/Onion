#!/bin/sh
# Copy the main profile's emulator settings to the Guest profile (Veuks):
# Saves/<profile>/config holds RetroArch's core and game overrides (.cfg),
# core options (.opt), remaps and per-core CPU clock, and the settings of the
# standalone Saturn and ScummVM; retroarch.cfg itself is shared. Saves,
# states, lists and theme stay apart.
#
# Guest Mode swaps the folders. Saves/MainProfile exists only while the Guest
# is the current profile, and decides, as in Guest Mode and Kids Mode: a
# Saves/GuestProfile beside it is a leftover of an update.
#
# The Guest's config is replaced only once the copy is whole. Cut off (the
# console turned off) between the two renames, it is put right at the next
# run. Exit: 0 copied, 1 no Guest profile, 2 copy failed, 3 the main profile
# has no settings to copy.
#
# Used by Tweaks > System > Guest profile and by Guest Mode ("Guest follows
# main settings", before switching to the Guest).

saves=${SAVES_DIR:-/mnt/SDCARD/Saves} # SAVES_DIR: tests

if [ -d "$saves/MainProfile" ]; then
    main=$saves/MainProfile
    guest=$saves/CurrentProfile
elif [ -d "$saves/GuestProfile" ]; then
    main=$saves/CurrentProfile
    guest=$saves/GuestProfile
else
    echo "guest_copy_settings: no Guest profile"
    exit 1
fi

if [ ! -d "$guest/config" ] && [ -d "$guest/config.old" ]; then
    mv "$guest/config.old" "$guest/config"
fi

if [ ! -d "$main/config" ] || [ ! -d "$guest" ]; then
    echo "guest_copy_settings: nothing to copy"
    exit 3
fi

rm -rf "$guest/config.new" "$guest/config.old"
if ! cp -R "$main/config" "$guest/config.new" || ! sync; then
    rm -rf "$guest/config.new"
    echo "guest_copy_settings: copy failed"
    exit 2
fi
if [ -d "$guest/config" ] && ! mv "$guest/config" "$guest/config.old"; then
    rm -rf "$guest/config.new"
    echo "guest_copy_settings: the Guest's settings could not be replaced"
    exit 2
fi
if ! mv "$guest/config.new" "$guest/config"; then
    [ -d "$guest/config.old" ] && mv "$guest/config.old" "$guest/config"
    rm -rf "$guest/config.new"
    echo "guest_copy_settings: the Guest's settings could not be replaced"
    exit 2
fi
sync
rm -rf "$guest/config.old"
echo "guest_copy_settings: $main/config -> $guest/config"
exit 0
