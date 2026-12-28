#!/bin/sh

# The new File Explorer takes the place of DinguxCommander, which had its name.
# Who had that installed gets the new one instead; the others find it in the
# Package Manager. The old one goes only when the new one is there, whole.

SD=${SDCARD_ROOT:-/mnt/SDCARD}
OLD="$SD/App/Commander_Italic"
APP="$SD/App/FileExplorer"
DATA="$SD/App/PackageManager/data/App"
PKG="$DATA/File Explorer/App/FileExplorer"
TMP_APP="$SD/App/PackageManager/FileExplorer.tmp"
KEYMAP="$SD/.tmp_update/config/keymap.json"

whole() { # as large as the package's own
    for _f in launch.sh config.json fileexplorer; do
        [ -s "$1/$_f" ] && [ "$(wc -c < "$1/$_f")" -eq "$(wc -c < "$PKG/$_f")" ] || return 1
    done
}

# X or Y on the home screen set to it
keys() {
    if grep -q '"app:Commander_Italic"' "$KEYMAP" 2> /dev/null; then
        sed 's/"app:Commander_Italic"/"app:FileExplorer"/g' "$KEYMAP" > "$KEYMAP.tmp" && [ -s "$KEYMAP.tmp" ] &&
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
        # The icon of the theme in use: the old one had the same
        _icon=$(sed -n 's#.*"icon" *: *"\(/[^"]*/commander\.png\)".*#\1#p' "$OLD/config.json" 2> /dev/null | head -n 1)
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
rm -rf "$TMP_APP" "$DATA/File Explorer (DinguxCommander)"
sync
exit 0
