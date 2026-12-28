#!/bin/sh

# Screen Lab takes the place of the 240p Test Suite, which is gone from the
# Package Manager. Who had it installed gets Screen Lab instead; the others
# find Screen Lab in the Package Manager.
# The 240p Test Suite goes only when Screen Lab is there, whole.

SD=${SDCARD_ROOT:-/mnt/SDCARD}
OLD="$SD/App/240pSuite"
APP="$SD/App/ScreenLab"
DATA="$SD/App/PackageManager/data/App"
PKG="$DATA/Screen Lab/App/ScreenLab"
TMP_APP="$SD/App/PackageManager/ScreenLab.tmp"
KEYMAP="$SD/.tmp_update/config/keymap.json"

whole() { # as large as the package's own
    for _f in launch.sh config.json screenlab screenlab_libretro.so; do
        [ -s "$1/$_f" ] && [ "$(wc -c < "$1/$_f")" -eq "$(wc -c < "$PKG/$_f")" ] || return 1
    done
}

# X or Y on the home screen set to it
keys() {
    if grep -q '"app:240pSuite"' "$KEYMAP" 2> /dev/null; then
        sed 's/"app:240pSuite"/"app:ScreenLab"/g' "$KEYMAP" > "$KEYMAP.tmp" && [ -s "$KEYMAP.tmp" ] &&
            sync && mv -f "$KEYMAP.tmp" "$KEYMAP"
    fi
}

[ -s "$PKG/launch.sh" ] || exit 0

if [ -d "$OLD" ]; then
    if [ ! -f "$APP/launch.sh" ]; then
        # Copied aside, then moved: a power cut leaves no half app in Apps
        rm -rf "$TMP_APP"
        if ! cp -r "$PKG" "$TMP_APP" || ! sync || ! whole "$TMP_APP"; then
            rm -rf "$TMP_APP" # no room: all stays as it was
            exit 0
        fi
        # The icon of the theme in use: the 240p Test Suite had the same one
        _icon=$(sed -n 's#.*"icon" *: *"\(/[^"]*/display\.png\)".*#\1#p' "$OLD/config.json" 2> /dev/null | head -n 1)
        if [ -n "$_icon" ] && [ -f "$SD${_icon#/mnt/SDCARD}" ]; then
            # "Tom & Jerry": & is what was found, for sed
            _icon=$(printf '%s' "$_icon" | sed 's/[&#\\]/\\&/g')
            sed "s#\"icon\" *: *\"[^\"]*\"#\"icon\": \"$_icon\"#" "$TMP_APP/config.json" > "$TMP_APP/config.json.tmp" &&
                [ -s "$TMP_APP/config.json.tmp" ] && mv -f "$TMP_APP/config.json.tmp" "$TMP_APP/config.json"
        fi
        rm -rf "$APP"
        sync
        mv "$TMP_APP" "$APP" || exit 0
        sync
    fi

    keys
    rm -rf "$OLD"
    keys # again: on a full card there is room only now
fi
rm -rf "$TMP_APP" "$DATA/240p Test Suite (Screen test patterns)"
sync
exit 0
