#!/bin/sh

# The new Ebook Reader takes the place of PixelReader, which had its name. Who
# had that installed gets the new one instead; the others find it in the
# Package Manager. The old one goes only when the new one is there, whole. The
# places it kept, in Saves, stay: the new one takes them over when it is opened.

SD=${SDCARD_ROOT:-/mnt/SDCARD}
OLD="$SD/App/PixelReader"
APP="$SD/App/EbookReader"
DATA="$SD/App/PackageManager/data/App"
PKG="$DATA/Ebook Reader/App/EbookReader"
TMP_APP="$SD/App/PackageManager/EbookReader.tmp"
FONTS="$SD/Media/Books/Fonts"
KEYMAP="$SD/.tmp_update/config/keymap.json"

whole() { # as large as the package's own
    for _f in launch.sh config.json ebookreader fonts/serif.ttf fonts/serif-bold.ttf fonts/serif-italic.ttf fonts/sans.ttf fonts/sans-bold.ttf fonts/sans-italic.ttf; do
        [ -s "$1/$_f" ] && [ "$(wc -c < "$1/$_f")" -eq "$(wc -c < "$PKG/$_f")" ] || return 1
    done
}

# X or Y on the home screen set to it
keys() {
    if grep -q '"app:PixelReader"' "$KEYMAP" 2> /dev/null; then
        sed 's/"app:PixelReader"/"app:EbookReader"/g' "$KEYMAP" > "$KEYMAP.tmp" && [ -s "$KEYMAP.tmp" ] &&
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
        _icon=$(sed -n 's#.*"icon" *: *"\(/[^"]*/ereader\.png\)".*#\1#p' "$OLD/config.json" 2> /dev/null | head -n 1)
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
    # Fonts of the user's own, put beside the ones it came with
    for _f in "$OLD"/resources/fonts/*; do
        case "${_f##*/}" in
            DejaVuSans.ttf | DejaVuSansMono.ttf | DejaVuSerif.ttf) ;;
            *.ttf | *.TTF | *.otf | *.OTF)
                [ -f "$_f" ] || continue
                mkdir -p "$FONTS"
                [ -e "$FONTS/${_f##*/}" ] || mv "$_f" "$FONTS/" || exit 0
                ;;
        esac
    done
    sync
    rm -rf "$OLD"
    keys # again: on a full card there is room only now
fi
rm -rf "$TMP_APP" "$DATA/Ebook Reader (PixelReader)"
sync
exit 0
