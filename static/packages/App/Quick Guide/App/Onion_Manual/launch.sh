#!/bin/sh
# The page of the console keys is the model's own (images_<model>.json:
# 283 Mini and Mini v4, 285 Mini Flip, 354 Mini Plus); images.json, with
# the Mini Plus page, for a model it does not know. With Silky RedOnion
# and an accent colour other than red, the pages of that colour, in
# accent/<colour>/ (made by tools/artwork/quick_guide_accent.py); for a
# Custom colour (accentColor 99, Tweaks > Custom color...) and those of
# palette.txt without a folder in res/accent, made here.
dir=/mnt/SDCARD/App/Onion_Manual
sysdir=/mnt/SDCARD/.tmp_update

# The pages in the Custom colour, made from the red ones in dir by accentgen
# the first time the guide is opened after a boot or a change of colour, and
# kept in /tmp. Prints their folder; nothing when they cannot be made (the
# red pages are then shown). dir, sysdir, the colour when not Custom's.
guide_custom() {
    _hex=$3
    [ -z "$3" ] && [ -f "$2/config/display/accentCustom" ] && read -r _hex < "$2/config/display/accentCustom"
    _hex=${_hex#\#}
    case "$_hex" in [0-9A-Fa-f][0-9A-Fa-f][0-9A-Fa-f][0-9A-Fa-f][0-9A-Fa-f][0-9A-Fa-f]) ;; *) return 0 ;; esac
    _out="${TMPDIR:-/tmp}/quick_guide_$_hex"
    if [ ! -d "$_out" ]; then
        rm -rf "${TMPDIR:-/tmp}"/quick_guide_*
        for _p in "$1"/*.png; do
            echo "recolour ${_p##*/} theme:${_p##*/}"
        done > "$_out.recipe"
        "$2/bin/accentgen" "$_hex" "$_out.recipe" "$1" "$1" "$1" "$_out.new" > /dev/null 2>&1 &&
            cp "$1"/images*.json "$_out.new/" && mv "$_out.new" "$_out" || rm -rf "$_out.new"
        rm -f "$_out.recipe"
    fi
    [ -d "$_out" ] && echo "$_out"
    return 0
}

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
        if [ "$_i" -eq 99 ]; then
            _c=$(guide_custom "$_d" "$3")
            [ -n "$_c" ] && _d=$_c
        fi
        _n=0
        while read -r _name _accent _rest; do
            case "$_name" in '' | \#*) continue ;; esac
            if [ "$_n" -eq "$_i" ]; then
                if [ -d "$_d/accent/$_name" ]; then
                    _d=$_d/accent/$_name
                elif [ "$_n" -gt 0 ] && [ ! -d "$3/res/accent/$_name" ]; then
                    _c=$(guide_custom "$_d" "$3" "$_accent")
                    [ -n "$_c" ] && _d=$_c
                fi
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
