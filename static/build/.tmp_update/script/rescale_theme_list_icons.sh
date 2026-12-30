#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Resize the current theme's list assets to fit a game-list row count
# (Tweaks > Game lists > Layout > Resize theme icons to fit).
# Adapted from robcodedev/onionos-mainui-patcher. Scales with pngresize
# (alpha-aware, rounded sizes); Onion's pngScale if pngresize is missing.
#
# Usage: rescale_theme_list_icons.sh THEME_PATH MAX_HEIGHT ROW_COUNT [small]
#
# "small" (the option is off) makes only the console list's small icons.
#
# The three icons keep a one-time .bak original and are always made from it,
# never larger than the original. bg-list-s.png is never changed: for a row
# count other than 6, bg-list-s_N.png is made from it, which Open MainUI uses
# for that row count (docs/THEMES.md). 6 rows puts the originals back.

set -u

PNGRESIZE="${PNGRESIZE:-/mnt/SDCARD/.tmp_update/bin/pngresize}"
PNGSCALE="${PNGSCALE:-/mnt/SDCARD/.tmp_update/bin/pngScale}"
CONSOLE_PICTURES="${CONSOLE_PICTURES:-/mnt/SDCARD/miyoo/app/consoles}"
THEME_OVERRIDES="${THEME_OVERRIDES:-/mnt/SDCARD/Saves/CurrentProfile/theme}"
BUILTIN_THEME="${BUILTIN_THEME:-/mnt/SDCARD/miyoo/app}"

theme_path=${1:-}
max_height=${2:-}
row_count=${3:-}
mode=${4:-}

case "$max_height" in '' | *[!0-9]*) echo "Invalid max height: $max_height" >&2; exit 2 ;; esac
case "$row_count" in '' | *[!0-9]*) echo "Invalid row count: $row_count" >&2; exit 2 ;; esac
if [ -z "$theme_path" ] || [ ! -d "$theme_path" ]; then
    echo "Missing theme path: $theme_path" >&2
    exit 2
fi
if [ "$max_height" -le 0 ] || [ "$row_count" -lt 6 ] || [ "$row_count" -gt 20 ]; then
    echo "Invalid size: $max_height px, $row_count rows" >&2
    exit 2
fi

theme_path=${theme_path%/}

# PNG IHDR: big-endian width at offset 16, height at offset 20.
png_size() {
    set -- $(od -An -tu1 -j16 -N8 "$1" 2> /dev/null)
    [ "$#" -eq 8 ] || return 1
    echo "$(($1 * 16777216 + $2 * 65536 + $3 * 256 + $4)) $(($5 * 16777216 + $6 * 65536 + $7 * 256 + $8))"
}

# is_png FILE: the PNG signature and a width and height that are not 0 (a
# copy cut short, or a file that is not a picture, is not)
is_png() {
    set -- $(od -An -tu1 -N24 "$1" 2> /dev/null)
    [ "$#" -eq 24 ] || return 1
    [ "$1 $2 $3 $4 $5 $6 $7 $8" = "137 80 78 71 13 10 26 10" ] || return 1
    shift 16
    [ $(($1 + $2 + $3 + $4)) -gt 0 ] && [ $(($5 + $6 + $7 + $8)) -gt 0 ]
}

# What this script wrote last, in skin/.rescaled: one line per file, its
# name, its MD5 and, for a bg-list-s_N.png, the MD5 of the bg-list-s.png it
# was made from. A theme file that is no longer what was written came from
# the theme since (an update, the theme installed again): it is the new
# original. Without it the .bak made the first time stayed the original for
# good, and an update's new picture was replaced at once by the old one
# (robcodedev, 4.6.0 beta 5: Silky RedOnion's folder icon and row bar from
# before 4.6.0 beta 2). A file with no line (written before the record, or
# never) is left as it was.
#
# A file's line goes before the file is written, and comes back after: a
# run cut short (a power cut, a full card) leaves no line, and the .bak stays
# the original, as before the record. With a stale line, the resized or
# half-written icon was taken for the theme's new one and became the .bak
# for good (Fable review).
RECORD="$theme_path/skin/.rescaled"

md5() {
    sum=$(md5sum < "$1" 2> /dev/null) || return 1
    echo "${sum%% *}"
}

# recorded NAME: the line's MD5s, nothing when there is no line
recorded() {
    [ -f "$RECORD" ] || return 1
    while read -r rec_name rec_sums; do
        [ "$rec_name" = "$1" ] && echo "$rec_sums" && return 0
    done < "$RECORD"
    return 1
}

# write_record NAME [LINE]: the record without NAME's line, LINE added
write_record() {
    [ -f "$RECORD" ] || [ -n "${2:-}" ] || return 0
    {
        if [ -f "$RECORD" ]; then
            while read -r rec_name rec_sums; do
                [ "$rec_name" = "$1" ] || echo "$rec_name $rec_sums"
            done < "$RECORD"
        fi
        [ -n "${2:-}" ] && echo "$2"
        :
    } > "$RECORD.tmp" && mv -f "$RECORD.tmp" "$RECORD" || {
        rm -f "$RECORD.tmp"
        return 1
    }
}

# forget NAME: before NAME is written. Fails when the record keeps the line
# (NAME is then not written).
forget() {
    recorded "$1" > /dev/null || return 0
    write_record "$1"
}

# remember NAME [SOURCE]: NAME as it is now, made from SOURCE
remember() {
    sum=$(md5 "$theme_path/$1") || return 0
    src=
    [ -n "${2:-}" ] && src=$(md5 "$theme_path/$2")
    write_record "$1" "$1 $sum${src:+ $src}"
}

# put SRC NAME: SRC copied to NAME through a sibling and a rename, so a cut
# copy never takes NAME's place
put() {
    cp "$1" "$theme_path/$2.tmp.$$" && mv -f "$theme_path/$2.tmp.$$" "$theme_path/$2" || {
        rm -f "$theme_path/$2.tmp.$$"
        return 1
    }
}

# an MD5 as md5sum writes it: a damaged line counts as no line
valid_sum() {
    [ "${#1}" -eq 32 ] || return 1
    case $1 in *[!0-9a-f]*) return 1 ;; esac
}

# replaced NAME: the file is there and is not what this script wrote last
replaced() {
    [ -f "$theme_path/$1" ] || return 1
    want=$(recorded "$1") || return 1
    set -- "$theme_path/$1" $want
    valid_sum "${2:-}" || return 1
    [ "$(md5 "$1")" != "$2" ]
}

# written NAME: the file is what this script wrote last
written() {
    want=$(recorded "$1") || return 1
    set -- "$theme_path/$1" $want
    valid_sum "${2:-}" && [ "$(md5 "$1")" = "$2" ]
}

# make_backup NAME: the first .bak, through a sibling and a rename
make_backup() {
    cp "$theme_path/$1" "$theme_path/$1.bak.tmp" &&
        mv -f "$theme_path/$1.bak.tmp" "$theme_path/$1.bak" || {
        rm -f "$theme_path/$1.bak.tmp"
        return 1
    }
}

# new_original NAME: a file the theme replaced becomes the .bak original
# (only a picture: a damaged one is not)
new_original() {
    replaced "$1" || return 0
    is_png "$theme_path/$1" || return 0
    make_backup "$1"
}

restore_one() {
    file="$theme_path/$1"
    [ -f "$file.bak" ] || return 0
    new_original "$1" || return 1
    # a .bak cut short: the icon there is kept
    is_png "$file.bak" || return 0
    forget "$1" || return 1
    put "$file.bak" "$1" || return 1
    remember "$1"
}

if [ "$mode" = small ]; then
    RESTORED=1
    RESTORED_STATUS=0
elif [ "$row_count" -eq 6 ]; then
    status=0
    restore_one "skin/icon-folder.png" || status=1
    restore_one "skin/icon-game.png" || status=1
    restore_one "skin/ic-favorite-mark.png" || status=1
    RESTORED=1
    RESTORED_STATUS=$status
fi

if [ -z "${RESTORED:-}" ] && [ ! -x "$PNGRESIZE" ] && [ ! -x "$PNGSCALE" ]; then
    echo "pngresize and pngScale not found: $PNGRESIZE, $PNGSCALE" >&2
    exit 3
fi

# scale SRC DST WIDTH HEIGHT [stretch]: fit inside WIDTH x HEIGHT keeping the
# aspect ratio, or exactly WIDTH x HEIGHT with "stretch".
scale() {
    if [ -x "$PNGRESIZE" ]; then
        if [ "${5:-}" = "stretch" ]; then
            "$PNGRESIZE" --quiet --overwrite --stretch "$1" "$2" "$3" "$4"
        else
            "$PNGRESIZE" --quiet --overwrite "$1" "$2" "$3" "$4"
        fi
    else
        "$PNGSCALE" "$1" "$2" "$3" "$4" ${5:+"$5"}
    fi
}

# A deliberate wide spacer game icon (at least 120 px and 3:1) keeps its
# geometry, as Open MainUI expects (docs/THEMES.md). The rule is for
# skin/icon-game.png only: a wide folder icon or favorite mark is resized.
is_wide_icon() {
    size=$(png_size "$1") || return 1
    set -- $size
    [ "$2" -gt 0 ] && [ "$1" -ge 120 ] && [ "$1" -ge $(($2 * 3)) ]
}

resize_icon() {
    name=$1
    file="$theme_path/$1"
    backup="$file.bak"
    if [ ! -f "$backup" ]; then
        [ -f "$file" ] || return 0
        make_backup "$name" || return 1
    elif ! is_png "$backup" && is_png "$file" && ! written "$name"; then
        # A first .bak cut short, next to the theme's own icon: made again.
        make_backup "$name" || return 1
    else
        new_original "$name" || return 1
    fi
    forget "$name" || return 1

    if [ "$1" = "skin/icon-game.png" ] && is_wide_icon "$backup"; then
        put "$backup" "$name" && remember "$name"
        return
    fi

    size=$(png_size "$backup") || return 1
    set -- $size
    width=$1
    height=$2
    if [ "$height" -le "$max_height" ]; then
        # Already fits: never upscale.
        put "$backup" "$name" && remember "$name"
        return
    fi

    tmp="$file.tmp.$$"
    if scale "$backup" "$tmp" "$width" "$max_height" > /dev/null 2>&1 && [ -s "$tmp" ]; then
        mv -f "$tmp" "$file" && remember "$name"
    else
        rm -f "$tmp"
        return 1
    fi
}

resize_row_background() {
    source="$theme_path/skin/bg-list-s.png"
    target="$theme_path/skin/bg-list-s_${row_count}.png"
    name="skin/bg-list-s_${row_count}.png"
    [ -f "$source" ] || return 0
    if [ -f "$target" ]; then
        # The theme's own, or one made before the record: kept.
        made=$(recorded "$name") || return 0
        set -- $made
        # Replaced since it was made: no longer this script's.
        [ "$(md5 "$target")" = "${1:-}" ] || return 0
        # Made from this bg-list-s.png already.
        [ "$(md5 "$source")" = "${2:-}" ] && return 0
    fi

    size=$(png_size "$source") || return 1
    set -- $size
    width=$1
    # Fits the row already: Open MainUI uses bg-list-s.png as it is (one
    # made here from an earlier bg-list-s.png would be used instead).
    if [ "$2" -le "$max_height" ]; then
        [ -f "$target" ] && rm -f "$target"
        return 0
    fi

    # Same width, row height: stretched, as the row is. The old one goes
    # first (it is this script's, or the run ended above): a run cut short
    # leaves no bar, made on the next run, rather than an old bar with no
    # line, kept from then on as the theme's own.
    if [ -f "$target" ]; then
        rm -f "$target" || return 1
    fi
    tmp="$target.tmp.$$"
    if scale "$source" "$tmp" "$width" "$max_height" stretch > /dev/null 2>&1 && [ -s "$tmp" ]; then
        mv -f "$tmp" "$target" && remember "$name" skin/bg-list-s.png
    else
        rm -f "$tmp"
        return 1
    fi
}

# Small console icons for Open MainUI's console list (list.row_icon
# "console"): consoles/small/ made from the 96x96 masters in
# consoles/small-src/, at 75% of the slot (the folder icon's width and the
# smaller of its height and the row's: Open MainUI's slot is the folder
# icon's width and it never scales them), smaller under a shorter selection
# bar (see small_icons). The folder icon is the one Open MainUI draws: the
# profile's override, the theme's, the built-in theme's. The masters are
# square, so the icons are too. Nothing is done when the set has that size
# already (45 px shipped: Silky RedOnion at 6 rows). The new set is written to small.tmp/ and swapped in through
# small.old/ (a FAT rename cannot replace a folder): an interrupted run leaves
# small/ or small.old/, which console_pictures.sh puts back at boot. An icon
# in small/ without a master (put there by hand) is kept as it is.
# The visible height of the selection bar Open MainUI draws: the active
# theme's bg-list-s_N.png for this row count, else bg-list-s.png from the
# profile's override, the theme, the built-in theme. Empty when there is none
# or it cannot be read (pngresize without --opaque-height).
bar_height() {
    bar=
    for file in "$theme_path/skin/bg-list-s_${row_count}.png" "$THEME_OVERRIDES/skin/bg-list-s.png" \
        "$theme_path/skin/bg-list-s.png" "$BUILTIN_THEME/skin/bg-list-s.png"; do
        [ -f "$file" ] || continue
        bar=$file
        break
    done
    [ -n "$bar" ] && [ -x "$PNGRESIZE" ] || return 0
    # A bar taller than the row (no bg-list-s_N.png: "Resize theme icons" off)
    # is drawn cut to the row, not scaled: its visible height says nothing of
    # the row's, and at 10 rows Silky's 50 px gave icons as tall as the row.
    h=$(png_size "$bar") || return 0
    set -- $h
    [ -n "$max_height" ] && [ "$2" -gt "$max_height" ] && return 0
    h=$("$PNGRESIZE" --opaque-height "$bar" 2> /dev/null) || return 0
    case "$h" in '' | *[!0-9]*) return 0 ;; esac
    echo "$h"
}

small_icons() {
    [ -d "$CONSOLE_PICTURES/small-src" ] || [ -d "$theme_path/consoles/small-src" ] || return 0
    size=$max_height
    folder=
    for icon in "$THEME_OVERRIDES/skin/icon-folder.png" "$theme_path/skin/icon-folder.png" \
        "$BUILTIN_THEME/skin/icon-folder.png"; do
        [ -f "$icon" ] || continue
        folder=$(png_size "$icon") || folder=
        break
    done
    if [ -n "$folder" ]; then
        set -- $folder
        [ "$1" -gt 0 ] && [ "$1" -lt "$size" ] && size=$1
        [ "$2" -gt 0 ] && [ "$2" -lt "$size" ] && size=$2
    fi
    # Inside the visible selection bar, 5 px less (robcodedev): a picture fills
    # its square, a folder icon only part of its own, and at the slot's full
    # size a square console went past Silky RedOnion's bar (50 px visible in a
    # 60 px picture) at 6 rows. Without a bar to read, 75% of the slot.
    # A bar under half the row (an underline, a thin frame) is not the row's
    # height either: an 8 px underline gave 3x3 icons.
    # Never over 75% of the slot either (robcodedev): a bar as tall as the
    # row (Silky RedOnion's full bar) gave 55 px at 6 rows, the shipped set
    # is 45.
    bar=$(bar_height)
    [ -n "$bar" ] && [ -n "$max_height" ] && [ $((bar * 2)) -lt "$max_height" ] && bar=
    slot=$((size * 3 / 4))
    if [ -n "$bar" ] && [ "$bar" -gt 5 ]; then
        [ $((bar - 5)) -lt "$size" ] && size=$((bar - 5))
    fi
    [ "$slot" -lt "$size" ] && size=$slot
    [ "$size" -ge 1 ] || size=1
    small_status=0
    # The theme's own masters (consoles/small-src, docs/THEMES.md): Open MainUI
    # reads the theme's consoles/small/ first (robcodedev). RedOnion's set too,
    # always: it fills in the consoles the theme's masters leave out.
    if [ -d "$theme_path/consoles/small-src" ]; then
        small_set "$theme_path/consoles" "$size" || small_status=1
    fi
    if [ -d "$CONSOLE_PICTURES/small-src" ]; then
        small_set "$CONSOLE_PICTURES" "$size" || small_status=1
    fi
    # the other sets, once chosen in Tweaks (console_pictures.sh)
    for other in redonion realistic; do
        [ -d "$CONSOLE_PICTURES-$other/small-src" ] || continue
        small_set "$CONSOLE_PICTURES-$other" "$size" || small_status=1
    done
    return $small_status
}

# small_set DIR SIZE: DIR/small/ made from DIR/small-src/ at SIZE x SIZE,
# nothing when it has that size already.
small_set() {
    dir=$1
    size=$2
    # an interrupted swap (small/ moved away, the new set not in place)
    [ ! -d "$dir/small" ] && [ -d "$dir/small.old" ] && mv "$dir/small.old" "$dir/small"
    # the set's size: its _default.png, or the first master's icon for a
    # theme's set without one
    ref=_default.png
    if [ ! -f "$dir/small-src/$ref" ]; then
        for master in "$dir/small-src/"*.png; do
            [ -f "$master" ] && ref=${master##*/} && break
        done
    fi
    have=$(png_size "$dir/small/$ref") || have=
    [ "$have" = "$size $size" ] && return 0
    [ -x "$PNGRESIZE" ] || [ -x "$PNGSCALE" ] || return 1
    # an old set whose deletion a power cut stopped (a theme's set is not
    # looked at boot); not one a run still going is deleting
    for trash in "$dir"/small.trash.*; do
        [ -d "$trash" ] && ! kill -0 "${trash##*.}" 2> /dev/null && rm -rf "$trash" > /dev/null 2>&1 &
    done

    rm -rf "$dir/small.tmp"
    mkdir "$dir/small.tmp" || return 1
    # pngresize does the whole folder in one run: starting it once per master
    # cost more than the resizing (about 0.8 s of 2 for 119 on a Mini Plus)
    batch=
    [ -x "$PNGRESIZE" ] && "$PNGRESIZE" --stretch-dir "$size" "$size" "$dir/small-src" "$dir/small.tmp" \
        > /dev/null 2>&1 && batch=1
    for master in "$dir/small-src/"*.png; do
        [ -f "$master" ] || continue
        # one by one with an older pngresize, or pngScale
        [ -n "$batch" ] || scale "$master" "$dir/small.tmp/${master##*/}" "$size" "$size" stretch > /dev/null 2>&1
        if [ ! -s "$dir/small.tmp/${master##*/}" ]; then
            rm -rf "$dir/small.tmp"
            return 1
        fi
    done
    for icon in "$dir/small/"*.png; do
        [ -f "$icon" ] || continue
        [ -e "$dir/small-src/${icon##*/}" ] || cp "$icon" "$dir/small.tmp/" || {
            rm -rf "$dir/small.tmp"
            return 1
        }
    done
    sync
    rm -rf "$dir/small.old"
    if [ -d "$dir/small" ]; then
        mv "$dir/small" "$dir/small.old" || return 1
    fi
    mv "$dir/small.tmp" "$dir/small" || return 1
    # The new set is in place: deleting the old one (about 0.4 s for 119 on
    # the SD card) is left out of the wait Tweaks shows after a row change.
    # A name of its own, so a second change does not meet a deletion still
    # running; one left by a power cut goes at boot (console_pictures.sh).
    mv "$dir/small.old" "$dir/small.trash.$$" 2> /dev/null || rm -rf "$dir/small.old"
    [ -d "$dir/small.trash.$$" ] && rm -rf "$dir/small.trash.$$" > /dev/null 2>&1 &
    return 0
}

status=0
if [ -n "${RESTORED:-}" ]; then
    status=$RESTORED_STATUS
else
    resize_icon "skin/icon-folder.png" || status=1
    resize_icon "skin/icon-game.png" || status=1
    resize_icon "skin/ic-favorite-mark.png" || status=1
    resize_row_background || status=1
fi
small_icons || status=1
sync
exit "$status"
