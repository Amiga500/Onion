#!/bin/sh
# The page of the console keys is the model's own (images_<model>.json:
# 283 Mini and Mini v4, 285 Mini Flip, 354 Mini Plus); images.json, with
# the Mini Plus page, for a model it does not know. With Silky RedOnion
# and an accent colour other than red, the pages of that colour, in
# accent/<colour>/ (made by tools/artwork/quick_guide_accent.py).
dir=/mnt/SDCARD/App/Onion_Manual
sysdir=/mnt/SDCARD/.tmp_update

# The JSON to open: dir, model, sysdir. The colour is the accentColor line
# of palette.txt, as accent_color.sh reads it; accentTheme exists while
# Silky RedOnion is the theme. Red, another theme, or a colour without its
# folder: the pages in dir (the theme's, put there by system_skin.sh).
guide_json() {
    _d=$1
    if [ -f "$3/config/display/accentTheme" ] && [ -f "$3/config/display/accentColor" ] &&
        [ -f "$3/res/accent/palette.txt" ]; then
        read -r _i < "$3/config/display/accentColor"
        case "$_i" in '' | *[!0-9]*) _i=0 ;; esac
        _n=0
        while read -r _name _rest; do
            case "$_name" in '' | \#*) continue ;; esac
            if [ "$_n" -eq "$_i" ]; then
                [ -d "$_d/accent/$_name" ] && _d=$_d/accent/$_name
                break
            fi
            _n=$((_n + 1))
        done < "$3/res/accent/palette.txt"
    fi
    if [ -n "$2" ] && [ -f "$_d/images_$2.json" ]; then
        echo "$_d/images_$2.json"
    else
        echo "$_d/images.json"
    fi
}

model=
[ -f /tmp/deviceModel ] && read -r model < /tmp/deviceModel
infoPanel --images-json "$(guide_json "$dir" "$model" "$sysdir")"
