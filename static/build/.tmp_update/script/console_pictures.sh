#!/bin/sh
# Console pictures for Open MainUI 1.1.0's carousel and list (Tweaks > Main
# menu > Console view > Console pictures): KyleBing's "Retro game console
# icons" (CC BY 4.0, res/consoles/LICENSE.txt), one per emulator folder.
# Open MainUI looks up <thumbs>/<emulator folder in lower case>.png, then
# <thumbs>/_default.png, then the theme's picture. map.txt names the icon for
# each folder: Games lists Emu folders, Expert RApp folders.
#
# Copies only the pictures missing from the folder, so a picture put there by
# hand is never replaced. Run by the installer on every update.
#
# A folder renamed or copied by hand (Emu/GBA -> Emu/GBA mGBA) has no name in
# map.txt: its console is found from its config.json, the ROM folder first
# (rompath ../../Roms/GBA: gba, in map.txt or roms.txt), then its icon
# (.../gba.png: gba, a name of map.txt or a picture of that name).
# "console_pictures.sh renamed", run at every boot, only does those folders
# and only when the pictures folder exists: a picture deleted on purpose for
# a folder of map.txt comes back with an update, not at every boot.
#
# "console_pictures.sh set NAME", run by Tweaks when another set is chosen,
# makes the same folder with its pictures beside it (consoles-NAME), from
# res/consoles-NAME.tar: one file on the SD card until then. Its .ready is
# written last; exit 1 without it. The sets, both drawn for RedOnion: redonion
# and realistic (on the real shapes and colours).

src=${CONSOLE_PICTURES_SRC:-/mnt/SDCARD/.tmp_update/res/consoles}
dest=${CONSOLE_PICTURES_DEST:-/mnt/SDCARD/miyoo/app/consoles}
sets=${CONSOLE_PICTURES_SETS:-/mnt/SDCARD/.tmp_update/res}
sd=${CONSOLE_PICTURES_SD:-/mnt/SDCARD}
PNGRESIZE=${PNGRESIZE:-/mnt/SDCARD/.tmp_update/bin/pngresize}
SYSTEM_JSON=${SYSTEM_JSON:-/appconfigs/system.json}
ROWS_FILE=${ROWS_FILE:-$sd/.tmp_update/config/.romListRows}
RESCALE=${RESCALE:-$sd/.tmp_update/script/rescale_theme_list_icons.sh}

# Small console icons, Open MainUI's console list (list.row_icon "console"):
# small-src/ holds the 96x96 masters, small/ the icons drawn, at 75% of the
# folder icon's size (45x45 shipped, for 6 rows). rescale_theme_list_icons.sh makes
# small/ again from the masters in small.tmp/, then swaps it in through
# small.old/; at boot an interrupted swap is put right here.
small_recover() {
    if [ -d "$dest/small" ]; then
        rm -rf "$dest/small.old"
    elif [ -d "$dest/small.old" ]; then
        mv "$dest/small.old" "$dest/small"
    fi
    rm -rf "$dest/small.tmp"
    # an old set whose deletion a power cut stopped
    for trash in "$dest"/small.trash.*; do
        [ -d "$trash" ] && rm -rf "$trash"
    done
    return 0
}

# PNG IHDR width (offset 16, big-endian), or nothing.
png_width() {
    set -- $(od -An -tu1 -j16 -N4 "$1" 2> /dev/null)
    [ "$#" -eq 4 ] && echo $(($1 * 16777216 + $2 * 65536 + $3 * 256 + $4))
}

# A picture copied beside the folder's others, then renamed: a power cut
# during a plain cp left it empty, and as "already there" it stayed empty.
# An empty one is made again ([ -s ] in the checks below).
put() { # source, destination
    cp -f "$1" "$dest/.new.png" && mv -f "$dest/.new.png" "$2" && return 0
    rm -f "$dest/.new.png"
    return 1
}

# The small icons for a picture: the master, and the icon at the size of the
# set already there (a console added by an update matches the others).
copy_small() { # shipped name, name
    [ -f "$src/small-src/$1.png" ] || return 0
    mkdir -p "$dest/small-src" "$dest/small"
    if [ -n "$small_newer" ]; then
        # newer masters shipped: replaced, and their icons made again
        put "$src/small-src/$1.png" "$dest/small-src/$2.png"
    else
        [ -s "$dest/small-src/$2.png" ] || put "$src/small-src/$1.png" "$dest/small-src/$2.png"
        [ -s "$dest/small/$2.png" ] && return 0
    fi
    size=$(png_width "$dest/small/_default.png")
    shipped=$(png_width "$src/small/$1.png")
    if [ -n "$size" ] && [ "$size" != "$shipped" ] && [ -x "$PNGRESIZE" ]; then
        "$PNGRESIZE" --quiet --overwrite --stretch "$src/small-src/$1.png" \
            "$dest/.new.png" "$size" "$size" > /dev/null 2>&1 &&
            mv -f "$dest/.new.png" "$dest/small/$2.png" && return 0
        rm -f "$dest/.new.png"
    fi
    put "$src/small/$1.png" "$dest/small/$2.png"
}

if [ "$1" = set ]; then
    [ -n "$2" ] || exit 1
    new=$dest-$2
    rm -rf "$new.src"
    mkdir -p "$new.src" "$new" || exit 1
    if tar -xf "$sets/consoles-$2.tar" -C "$new.src" && [ -f "$new.src/map.txt" ]; then
        CONSOLE_PICTURES_SRC="$new.src" CONSOLE_PICTURES_DEST="$new" sh "$0"
        missing=
        while read -r name icon _; do
            case "$name" in '' | '#'*) continue ;; esac
            [ -s "$new/$name.png" ] || missing=1
        done < "$new.src/map.txt"
        [ -s "$new/_default.png" ] && [ -z "$missing" ] && sync && : > "$new/.ready"
    fi
    rm -rf "$new.src"
    [ -f "$new/.ready" ]
    exit
fi

[ -f "$src/map.txt" ] || exit 0

# POSIX-shell ASCII lowercase, without starting tr for every emulator folder.
# Set lower_result in the caller (command substitution would fork a subshell).
lower() {
    lower_result=$1
    case "$lower_result" in
        *[A-Z]*) ;;
        *) return ;;
    esac
    lower_rest=$lower_result
    lower_result=
    while [ -n "$lower_rest" ]; do
        lower_char=${lower_rest%"${lower_rest#?}"}
        lower_rest=${lower_rest#?}
        case "$lower_char" in
            A) lower_char=a ;; B) lower_char=b ;; C) lower_char=c ;;
            D) lower_char=d ;; E) lower_char=e ;; F) lower_char=f ;;
            G) lower_char=g ;; H) lower_char=h ;; I) lower_char=i ;;
            J) lower_char=j ;; K) lower_char=k ;; L) lower_char=l ;;
            M) lower_char=m ;; N) lower_char=n ;; O) lower_char=o ;;
            P) lower_char=p ;; Q) lower_char=q ;; R) lower_char=r ;;
            S) lower_char=s ;; T) lower_char=t ;; U) lower_char=u ;;
            V) lower_char=v ;; W) lower_char=w ;; X) lower_char=x ;;
            Y) lower_char=y ;; Z) lower_char=z ;;
        esac
        lower_result=$lower_result$lower_char
    done
}

# The icon a table (map.txt, roms.txt) names for a name, or nothing.
map_icon() { # name [table]
    [ -f "$src/${2:-map.txt}" ] || return 0
    awk -v n="$1" '$1 == n { print $2; exit }' "$src/${2:-map.txt}"
}

# A string value of config.json ("key": "value", also on a one-line file).
config_value() { # key, file
    sed -n "s/.*\"$1\"[[:space:]]*:[[:space:]]*\"\([^\"]*\)\".*/\1/p" "$2" | head -n 1
}

copy_renamed() {
    for config in "$sd"/Emu/*/config.json "$sd"/RApp/*/config.json; do
        [ -f "$config" ] || continue
        folder=${config%/config.json}
        lower "${folder##*/}"
        name=$lower_result
        [ -s "$dest/$name.png" ] && continue
        [ -n "$(map_icon "$name")" ] && continue
        # ROM folder after Roms/ (gba, ports/shortcuts), icon file name
        rom=$(config_value rompath "$config")
        lower "${rom%/}"
        rom=$lower_result
        case "$rom" in */roms/*) rom=${rom#*/roms/} ;; *) rom=${rom##*/} ;; esac
        icon=$(config_value icon "$config")
        lower "${icon##*/}"
        icon=$lower_result
        icon=${icon%.png}
        for picture in "$(map_icon "$rom")" "$(map_icon "$rom" roms.txt)" \
            "$(map_icon "$icon")" "$icon" "$rom"; do
            [ -n "$picture" ] || continue
            if [ -f "$src/$picture.png" ]; then
                put "$src/$picture.png" "$dest/$name.png"
                copy_small "$picture" "$name"
                break
            fi
        done
    done
}

if [ "$1" = renamed ]; then
    [ -d "$dest" ] || exit 0
    small_recover
    copy_renamed
    # The other sets on the SD card too: there the picture of a ROM folder
    # has its name already
    ours=$dest
    for set in redonion realistic; do
        [ -f "$ours-$set/.ready" ] || continue
        dest=$ours-$set
        src=$dest
        small_recover
        copy_renamed
    done
    exit 0
fi

mkdir -p "$dest" || exit 1
small_recover

# small-src/.version: a number raised when the shipped masters are redrawn
# (robcodedev). Newer than the one on the SD card, the masters are replaced
# and their icons made again; the number is copied last, so an interrupted
# run does it again at the next update. None on the SD card is 1, the masters
# of 4.6.0 beta 4, which came without it: an icon put there by hand stays.
small_version() { # file: its number, 1 when missing or not a number
    v=$(cat "$1" 2> /dev/null)
    case "$v" in '' | *[!0-9]*) v=1 ;; esac
    echo "$v"
}
small_newer=
[ "$(small_version "$src/small-src/.version")" -gt "$(small_version "$dest/small-src/.version")" ] && small_newer=1

copy_new() { # source, destination
    [ -s "$2" ] || put "$1" "$2"
}

[ -f "$src/_default.png" ] && copy_new "$src/_default.png" "$dest/_default.png"
# _default first: the size of the set is read from it
copy_small _default _default

while read -r name icon _; do
    case "$name" in
        '' | '#'*) continue ;;
    esac
    [ -f "$src/$icon.png" ] && copy_new "$src/$icon.png" "$dest/$name.png"
    copy_small "$icon" "$name"
done < "$src/map.txt"

copy_renamed

if [ -d "$dest/small-src" ] && { [ -n "$small_newer" ] || [ ! -f "$dest/small-src/.version" ]; }; then
    cp -f "$src/small-src/.version" "$dest/small-src/.version"
fi

# The small icons at the size the device needs (robcodedev): the shipped set
# is for 6 rows, and an update on a device set to 10 rows kept it. The same
# step as Tweaks and Themes, small icons only, for the active theme and the
# row count; it makes nothing when the sizes are right already.
small_for_device() {
    json=$SYSTEM_JSON
    [ -f "$json" ] || json=$sd/system.json
    theme=
    while IFS= read -r line || [ -n "$line" ]; do
        case "$line" in
            *\"theme\"*:*\"*\"*)
                line=${line#*\"theme\"}
                line=${line#*\"}
                theme=${line%%\"*}
                break
                ;;
        esac
    done < "$json"
    [ -n "$theme" ] && [ -d "$theme" ] || return 0
    rows=$(cat "$ROWS_FILE" 2> /dev/null)
    case "$rows" in '' | *[!0-9]*) rows=6 ;; esac
    [ "$rows" -lt 6 ] && rows=6
    [ "$rows" -gt 20 ] && rows=20
    CONSOLE_PICTURES="$dest" THEME_OVERRIDES="$sd/Saves/CurrentProfile/theme" \
        BUILTIN_THEME="$sd/miyoo/app" PNGRESIZE="$PNGRESIZE" PNGSCALE="$sd/.tmp_update/bin/pngScale" \
        sh "$RESCALE" "$theme" $((360 / rows)) "$rows" small > /dev/null 2>&1
}
[ -f "$RESCALE" ] && { [ -f "$SYSTEM_JSON" ] || [ -f "$sd/system.json" ]; } && small_for_device

[ -f "$src/LICENSE.txt" ] && cp -f "$src/LICENSE.txt" "$dest/LICENSE-console-icons.txt"
exit 0
