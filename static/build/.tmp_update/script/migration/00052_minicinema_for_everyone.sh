#!/bin/sh

# MiniCinema is RedOnion's video player now, installed for everyone, and
# the Video Player (App/FFplay) is gone from the Package Manager. Installed
# once, from the package on the card: who removes it later does not get it
# back at each update.
# The Video Player goes only when MiniCinema is there, whole. The videos
# stay where they are, both use Media/Videos.

SD=${SDCARD_ROOT:-/mnt/SDCARD}
APP="$SD/App/MiniCinema"
PKG="$SD/App/PackageManager/data/App/MiniCinema"
TMP_APP="$SD/App/PackageManager/MiniCinema.tmp"
OLD="$SD/App/FFplay"
KEYMAP="$SD/.tmp_update/config/keymap.json"
SAMPLE="$SD/Media/Videos/FFplay controls.mp4"
SAMPLE_SIZE=3470386

whole() { # as large as the package's own
    for _f in launch.sh config.json minicinema minicinema-player libs/libminivsync.so libs/libGLESv2.so; do
        [ -s "$1/$_f" ] || return 1
        [ "$_f" = config.json ] && continue # its icon is the theme's
        [ "$(wc -c < "$1/$_f")" -eq "$(wc -c < "$PKG/App/MiniCinema/$_f")" ] || return 1
    done
}

# X or Y on the home screen set to the Video Player
keys() {
    if grep -q '"app:FFplay"' "$KEYMAP" 2> /dev/null; then
        sed 's/"app:FFplay"/"app:MiniCinema"/g' "$KEYMAP" > "$KEYMAP.tmp" && [ -s "$KEYMAP.tmp" ] &&
            sync && mv -f "$KEYMAP.tmp" "$KEYMAP"
    fi
}

[ -f "$PKG/App/MiniCinema/launch.sh" ] || exit 0

if [ ! -f "$APP/launch.sh" ]; then
    # Copied aside, then moved: a power cut leaves no half app in Apps. A
    # whole copy found here is from one: it may hold the data moved below.
    whole "$TMP_APP" 2> /dev/null || rm -rf "$TMP_APP"
    if [ ! -d "$TMP_APP" ] && { ! cp -r "$PKG/App/MiniCinema" "$TMP_APP" || ! sync || ! whole "$TMP_APP"; }; then
        rm -rf "$TMP_APP" # no room: all stays as it was
        exit 0
    fi
    # Left by an earlier uninstall: where each video had arrived, settings
    for _d in data resume; do
        [ -d "$APP/$_d" ] && [ ! -d "$TMP_APP/$_d" ] && mv "$APP/$_d" "$TMP_APP/$_d"
    done
    rm -rf "$APP"
    mv "$TMP_APP" "$APP" || exit 0
    mkdir -p "$SD/Icons/Default/app"
    [ -f "$SD/Icons/Default/app/minicinema.png" ] ||
        cp "$PKG/Icons/Default/app/minicinema.png" "$SD/Icons/Default/app/minicinema.png"
    # The icon of the theme in use, as Tweaks (always installed) has it
    _dir=$(sed -n 's#.*"icon" *: *"\(/[^"]*\)/[^/"]*".*#\1#p' "$SD/App/Tweaks/config.json" 2> /dev/null | head -n 1)
    if [ -n "$_dir" ] && [ -f "$SD${_dir#/mnt/SDCARD}/minicinema.png" ]; then
        # "Tom & Jerry": & is what was found, for sed
        _dir=$(printf '%s' "$_dir" | sed 's/[&#\\]/\\&/g')
        sed "s#\"icon\" *: *\"[^\"]*\"#\"icon\": \"$_dir/minicinema.png\"#" "$APP/config.json" > "$APP/config.json.tmp" &&
            [ -s "$APP/config.json.tmp" ] && mv -f "$APP/config.json.tmp" "$APP/config.json"
    fi
    sync
fi
rm -rf "$TMP_APP"

# An older version is fine: the Package Manager updates it after this
{ [ -s "$APP/launch.sh" ] && [ -s "$APP/minicinema-player" ]; } || exit 0

keys

rm -rf "$OLD" "$SD/App/PackageManager/data/App/Video Player (FFplay)"
keys # again: on a full card there is room only now
# Its film about the controls, not one of the user's with the same name
[ -f "$SAMPLE" ] && [ "$(wc -c < "$SAMPLE")" -eq $SAMPLE_SIZE ] && rm -f "$SAMPLE"
sync
exit 0
