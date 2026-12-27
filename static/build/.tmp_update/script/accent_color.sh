#!/bin/sh
# Accent colour of the Silky RedOnion theme (Tweaks > Look and feel >
# Accent colour): red (the theme's own), blue, purple, teal, pink, orange.
#
# Usage: accent_color.sh [THEME_PATH]
#   THEME_PATH: the theme being applied (themeSwitcher); without it, the
#   active theme from system.json (the boot, before MainUI starts, and
#   Tweaks when the colour changes).
#
# The colour is the theme's: Open MainUI and the RedOnion programs draw the
# selection, the buttons and the menu icons from its images. For a colour
# other than red, the images that carry the red accent, recoloured
# (res/accent/<colour>/, made by tools/accent/gen_accent.py, listed in
# res/accent/files.txt), are copied into the theme overrides
# (Saves/CurrentProfile/theme/skin), which both read before the theme's own
# files. Only with Silky RedOnion: another theme keeps its own colours, and
# the copies are removed; there the colour chosen (not red) goes only to
# the programs that read accentRGB (below).
#
# The files copied are listed in the overrides' .accent_files, after a first
# line with the state they were made for; only those are ever removed, so
# the user's own theme tweaks stay. A file the user already overrides is
# not replaced. (A picture the user puts later in place of one of these
# copies, same name, is taken for the copy and goes at the next change:
# telling them apart would cost a program per picture at every change.) The theme's list images resized for the game-list row count
# (rescale_theme_list_icons.sh: bg-list-s_N.png, *.png.bak originals) are
# matched: the copy is resized the same way, or the theme's red resized
# image would be used.
#
# The style (Tweaks > Look and feel > Theme style, config/display/
# themeStyle: 0 Classic, 1 Tinted, 2 Focus, 3 Minimal, 4 Dark, 5 Gradient,
# 6 Soft, and 7 Outline, 8 Horizon, 9 Retro, made on the console, as the ten
# after them, 10 Raised to 19 Tiles: below):
# Classic is the theme's own pictures; the others' (background, bars, main menu cards, made for every
# colour, red too: res/accent/<colour>/<style>/, listed in
# res/accent/files-<style>.txt) are copied over the colour's, the same way
# and listed the same. Only with Silky RedOnion, as the colour.
#
# The Look editor (Tweaks > Look, 4.6.2) takes the style apart:
# config/display/lookParts, one line, 0 being the style's own (its fields
# are in tweaks/look_parts.h). The background and the cards may come from
# two styles; the bars and the selected row are then made by accentgen
# --look in place of the copies, and listed as them; the home screen's
# icons by --icons. The backgrounds and cards from number 7 on are in no
# folder: accentgen --scene and --cards make them, on the pictures of Soft
# or Gradient. The styles from 10 on are only parts put together: Tweaks
# writes them all in the line. Background 99 is the user's own picture,
# from the card's Backgrounds folder (accentgen --picture): not there, the
# style's.
#
# Custom (Tweaks > Look and feel > Custom color..., 4.6.2): accentColor
# 99, a number past palette.txt's lines (left for new colours), the colour
# in config/display/accentCustom (RRGGBB). Its pictures are made on the
# console by accentgen (res/accent/editor/recipe.txt), as those of
# palette.txt's colours that have no folder here (from Scarlet on), in
# config/accent-custom, which an update keeps, and made again only when the
# colour or the set of pictures (files.txt) changes; its shades, from
# accentgen --palette, are kept in config/display/accentCustomPalette. No
# colour saved, or accentgen failing: red, as an unknown number.
#
# config/display/accentRGB gets the colour in use, as "accent light dark"
# (RRGGBB): the programs that draw without theme images read it (red when
# it is missing). config/display/accentTheme exists only while Silky
# RedOnion is active: keymon's volume bar takes the accent only then, and
# Onion's own green with another theme (where accentRGB is the colour
# chosen, or red or the theme's own in themes.txt, for the RedOnion apps).
#
# Speed: Tweaks runs this on every change of the colour, and the boot before
# every MainUI start. A command started here costs a few milliseconds on the
# console, so the usual paths start almost none: the files are read with
# the shell's own read, the copies made with one cp and removed with one rm
# (the first version, one cp, od and mkdir per picture, took 1-2 seconds
# per change in Tweaks; robcodedev). Resized theme images (the game-list
# row count) are fitted one by one after that cp, only them; only the
# user's own overrides among the pictures take the file-by-file way.

SDROOT=${SDROOT:-/mnt/SDCARD}
sysdir=${SYSDIR:-$SDROOT/.tmp_update}
ACCENT_RES=${ACCENT_RES:-$sysdir/res/accent}
OVERRIDES=${OVERRIDES:-$SDROOT/Saves/CurrentProfile/theme}
ACCENT_CONFIG=${ACCENT_CONFIG:-$sysdir/config/display/accentColor}
ACCENT_RGB=${ACCENT_RGB:-$sysdir/config/display/accentRGB}
ACCENT_THEME_FLAG=${ACCENT_THEME_FLAG:-$sysdir/config/display/accentTheme}
STYLE_CONFIG=${STYLE_CONFIG:-$sysdir/config/display/themeStyle}
LOOK_PARTS=${LOOK_PARTS:-$sysdir/config/display/lookParts}
PICTURES=${PICTURES:-$SDROOT/Backgrounds}
SYSTEM_JSON=${SYSTEM_JSON:-/appconfigs/system.json}
PNGRESIZE=${PNGRESIZE:-$sysdir/bin/pngresize}
PNGSCALE=${PNGSCALE:-$sysdir/bin/pngScale}
ACCENT_THEME="Silky RedOnion"
ACCENT_CUSTOM_INDEX=99
ACCENT_CUSTOM=${ACCENT_CUSTOM:-$sysdir/config/display/accentCustom}
ACCENT_CUSTOM_PALETTE=${ACCENT_CUSTOM_PALETTE:-$sysdir/config/display/accentCustomPalette}
ACCENT_CUSTOM_DIR=${ACCENT_CUSTOM_DIR:-$sysdir/config/accent-custom}
ACCENTGEN=${ACCENTGEN:-$sysdir/bin/accentgen}

LIST=$OVERRIDES/.accent_files
CUSTOM_FAILED=${CUSTOM_FAILED:-/tmp/accent_custom_failed}
FILES=$ACCENT_RES/files.txt

# The theme folder: the argument, or system.json's "theme" value.
theme_path=${1:-}
if [ -z "$theme_path" ] && [ -f "$SYSTEM_JSON" ]; then
    while IFS= read -r _l || [ -n "$_l" ]; do
        case "$_l" in
            *\"theme\"*:*\"*\"*)
                _l=${_l#*\"theme\"}
                _l=${_l#*\"}
                theme_path=${_l%%\"*}
                break
                ;;
        esac
    done < "$SYSTEM_JSON"
fi
theme_path=${theme_path%/}
theme_name=${theme_path##*/}

# The chosen colour: its line in palette.txt (Tweaks' order, 0 = red).
index=0
[ -f "$ACCENT_CONFIG" ] && read -r index < "$ACCENT_CONFIG"
case "$index" in '' | *[!0-9]*) index=0 ;; esac
colour=red
rgb="9E2C45 D65670 782036"
_n=0
if [ -f "$ACCENT_RES/palette.txt" ]; then
    while read -r _name _a _l _d; do
        case "$_name" in '' | \#*) continue ;; esac
        if [ "$_n" -eq 0 ] || [ "$_n" -eq "$index" ]; then
            colour=$_name
            rgb="$_a $_l $_d"
        fi
        _n=$((_n + 1))
    done < "$ACCENT_RES/palette.txt"
    # out of range: the first (red), already taken above
    [ "$index" -lt "$_n" ] || {
        while read -r _name _a _l _d; do
            case "$_name" in '' | \#*) continue ;; esac
            colour=$_name
            rgb="$_a $_l $_d"
            break
        done < "$ACCENT_RES/palette.txt"
    }
fi

# The set of pictures: files.txt's first line ("# set <id>", made by
# gen_accent.py), so an update that brings other pictures (the top bars'
# logo, 4.5.1) copies them again, even for the colour already applied.
files_id=
[ -f "$FILES" ] && IFS= read -r files_id < "$FILES"
case "$files_id" in "# set "*) files_id=${files_id#\# set } ;; *) files_id= ;; esac

# A colour of palette.txt without its pictures: made as Custom's
custom_hex=
if [ "$colour" != red ] && [ ! -d "$ACCENT_RES/$colour" ] && [ -f "$ACCENT_RES/editor/recipe.txt" ]; then
    custom_hex=${rgb%% *}
    colour=custom
fi
# Custom: the colour saved and its shades (accentgen --palette, run only
# when the colour changes).
if [ "$index" -eq "$ACCENT_CUSTOM_INDEX" ] && [ -f "$ACCENT_CUSTOM" ]; then
    read -r custom_hex < "$ACCENT_CUSTOM"
    custom_hex=${custom_hex#\#}
    case "$custom_hex" in [0-9A-Fa-f][0-9A-Fa-f][0-9A-Fa-f][0-9A-Fa-f][0-9A-Fa-f][0-9A-Fa-f]) ;; *) custom_hex= ;; esac
fi
if [ -n "$custom_hex" ] && [ "$colour" != custom ]; then
    _pal=
    [ -f "$ACCENT_CUSTOM_PALETTE" ] && read -r _pal < "$ACCENT_CUSTOM_PALETTE"
    set -- $_pal
    if [ "$#" -ne 4 ] || [ "$1" != "$custom_hex" ]; then
        set -- $("$ACCENTGEN" --palette "$custom_hex" 2> /dev/null)
        if [ "$#" -eq 3 ]; then
            mkdir -p "${ACCENT_CUSTOM_PALETTE%/*}"
            printf '%s %s %s %s\n' "$custom_hex" "$1" "$2" "$3" > "$ACCENT_CUSTOM_PALETTE.tmp" &&
                mv -f "$ACCENT_CUSTOM_PALETTE.tmp" "$ACCENT_CUSTOM_PALETTE"
            set -- "$custom_hex" "$1" "$2" "$3"
        fi
    fi
    if [ "$#" -eq 4 ] && [ "$1" = "$custom_hex" ]; then
        colour=custom
        rgb="$2 $3 $4"
    else
        custom_hex=
    fi
fi

# The folder of the colour's pictures
cdir=$ACCENT_RES/$colour
# Custom with Silky RedOnion: its pictures, made when missing or made for
# another colour or set (the first line of its .made). Made in a new
# folder that replaces the old one when complete, so a power-off midway
# leaves the old pictures or none, never a mix; failing: red.
if [ "$colour" = custom ]; then
    cdir=$ACCENT_CUSTOM_DIR
    if [ "$theme_name" = "$ACCENT_THEME" ]; then
        _made=
        [ -f "$cdir/.made" ] && read -r _made < "$cdir/.made"
        # Failed since the console was turned on (a full card: some 6 MB of
        # pictures): not made again, for seconds, each time a game is left.
        # Tweaks removes the note when a colour is chosen.
        _failed=
        [ -f "$CUSTOM_FAILED" ] && read -r _failed < "$CUSTOM_FAILED"
        if [ "$_made" != "$custom_hex $files_id" ] && [ "$_failed" != "$custom_hex $files_id" ]; then
            printf '%s\n' "$custom_hex $files_id" > "$CUSTOM_FAILED"
            rm -rf "$cdir.new"
            if "$ACCENTGEN" "$custom_hex" "$ACCENT_RES/editor/recipe.txt" "$theme_path" \
                "$ACCENT_RES/red" "$ACCENT_RES/editor" "$cdir.new" > /dev/null 2>&1; then
                # on the card before they take the old ones' place: cut off
                # right after the swap, a valid .made with pictures still
                # unwritten was never made again
                printf '%s\n' "$custom_hex $files_id" > "$cdir.new/.made" && sync &&
                    rm -rf "$cdir" && mv "$cdir.new" "$cdir" || rm -rf "$cdir.new"
            else
                rm -rf "$cdir.new"
            fi
        fi
        # only pictures made for this colour and set: none left from
        # another when accentgen failed
        _made=
        [ -f "$cdir/.made" ] && read -r _made < "$cdir/.made"
        if [ "$_made" = "$custom_hex $files_id" ]; then
            rm -f "$CUSTOM_FAILED"
        else
            cdir=$ACCENT_RES/none
        fi
    fi
fi

if [ "$theme_name" != "$ACCENT_THEME" ] || [ "$colour" = red ] || [ ! -d "$cdir" ]; then
    want_red=1
else
    want_red=0
fi
if [ "$want_red" -eq 1 ]; then
    chosen=$colour
    chosen_rgb=$rgb
    colour=red
    cdir=$ACCENT_RES/red
    if [ -f "$ACCENT_RES/palette.txt" ]; then
        while read -r _name _a _l _d; do
            case "$_name" in '' | \#*) continue ;; esac
            rgb="$_a $_l $_d"
            break
        done < "$ACCENT_RES/palette.txt"
    fi
    # Another theme with a colour of its own (themes.txt, "name|accent
    # light dark"): the programs in it instead of red, no picture copied
    # (Silky by DiMo, Onion's theme: its purple; Amiga500).
    if [ "$theme_name" != "$ACCENT_THEME" ] && [ -f "$ACCENT_RES/themes.txt" ]; then
        while IFS='|' read -r _name _rgb; do
            case "$_name" in '' | \#*) continue ;; esac
            if [ "$_name" = "$theme_name" ]; then
                set -- $_rgb
                [ "$#" -eq 3 ] && rgb="$1 $2 $3"
                break
            fi
        done < "$ACCENT_RES/themes.txt"
    fi
    # Another theme with a colour chosen in Tweaks (not red): that colour
    # for the RedOnion apps that draw their own (accentRGB: Search, File
    # Explorer, Activity...), so they match the theme; still no picture
    # copied, nothing of the theme changed (zazzagone, 4.6.0-b3).
    if [ "$theme_name" != "$ACCENT_THEME" ] && [ "$chosen" != red ]; then
        rgb=$chosen_rgb
    fi
fi

# The style: Classic with another theme, for an unknown number, or when its
# pictures are missing.
style_name() { # number, 0..60: _style the pictures to copy, _made what to make on them
    _made=
    case "$1" in
        1) _style=tinted ;;
        2) _style=focus ;;
        3) _style=minimal ;;
        4) _style=dark ;;
        5) _style=gradient ;;
        6) _style=soft ;;
        7) _style=soft _made=0 ;;
        8 | 9 | [1-5][0-9] | 60) _style=gradient _made=$(($1 - 7)) ;;
        *) _style=classic ;;
    esac
    if [ "$theme_name" != "$ACCENT_THEME" ] || [ ! -d "$cdir/$_style" ] ||
        [ ! -f "$ACCENT_RES/files-$_style.txt" ]; then
        _style=classic
        _made=
    fi
}
style_index=0
[ -f "$STYLE_CONFIG" ] && read -r style_index < "$STYLE_CONFIG"
case "$style_index" in [0-9] | 1[0-9]) ;; *) style_index=0 ;; esac
style_name "$style_index"
style=$_style

# The Look editor's parts (none: "")
parts=
if [ "$theme_name" = "$ACCENT_THEME" ]; then
    # the styles that are only parts, for a line missing or damaged:
    # LOOK_STYLE_PARTS in tweaks/look_parts.h
    p_own="0 0 0000 0000 0000"
    case "$style_index" in
        10) p_own="16 11 0000 9000 7000" ;;
        11) p_own="27 12 0000 a000 8000" ;;
        12) p_own="21 13 b000 b000 9000" ;;
        13) p_own="18 14 0000 8000 2000" ;;
        14) p_own="22 15 0000 4390 2090" ;;
        15) p_own="19 16 0000 5000 3000" ;;
        16) p_own="17 17 g000 g000 c000" ;;
        17) p_own="25 18 0000 f560 a060" ;;
        18) p_own="20 19 0000 6000 5000" ;;
        19) p_own="26 20 0000 3500 0000" ;;
    esac
    p_bg= p_cards= p_top= p_bottom= p_row= p_icons=000000 p_dark=0 p_picture=
    [ -f "$LOOK_PARTS" ] && read -r p_bg p_cards p_top p_bottom p_row p_icons p_dark p_picture < "$LOOK_PARTS"
    # damaged: the style alone
    case "$p_bg $p_cards $p_top $p_bottom $p_row $p_icons $p_dark" in
        *[!0-9a-n\ ]*) p_top= ;;
        [0-9]\ * | [1-5][0-9]\ * | 6[01]\ * | 99\ *) ;;
        *) p_top= ;;
    esac
    case "$p_cards" in [0-9] | 1[0-9] | 20) ;; *) p_top= ;; esac
    case "$p_top $p_bottom $p_row $p_dark" in
        [0-9a-g]???\ [0-9a-g]???\ [0-9a-c]???\ [0-2]) ;;
        *)
            set -- $p_own
            p_bg=$1 p_cards=$2 p_top=$3 p_bottom=$4 p_row=$5 p_icons=000000 p_dark=0 p_picture=
            ;;
    esac
    case "$p_icons" in
        *[!0-9a-j]*) p_icons=000000 ;;
        ??????) ;;
        *) p_icons=000000 ;;
    esac
    case "$p_bg $p_picture" in
        99\ */* | 99\ ) p_bg=0 p_picture= ;;
        99\ *) [ -f "$PICTURES/$p_picture" ] || p_bg=0 p_picture= ;;
        *) p_picture= ;;
    esac
    # a style that is only parts has no pictures of its own number
    if [ "$style_index" -ge 10 ]; then
        set -- $p_own
        [ "$p_bg" -ne 0 ] || p_bg=$1
        [ "$p_cards" -ne 0 ] || p_cards=$2
    fi
    parts="$p_bg $p_cards $p_top $p_bottom $p_row $p_icons $p_dark${p_picture:+ $p_picture}" # no space at the end: read back without it
    # nothing changed in a style that is copied: as before the editor
    [ "$parts" != "0 0 0000 0000 0000 000000 0" ] || [ -n "$_made" ] || parts=
    [ -z "$parts" ] || parts="$style_index $parts"
fi

# The colours applied before this run: a RetroArch title in their light
# shade is ours (a Custom colour, not in palette.txt, changed since).
prev_rgb=
[ -f "$ACCENT_RGB" ] && read -r prev_rgb < "$ACCENT_RGB"

# The colours for the programs, written only when they change; the flag
# for the volume bar with them (on every path, the boot's included).
write_rgb() {
    if [ "$theme_name" = "$ACCENT_THEME" ]; then
        [ -f "$ACCENT_THEME_FLAG" ] || {
            mkdir -p "${ACCENT_THEME_FLAG%/*}"
            : > "$ACCENT_THEME_FLAG"
        }
    else
        rm -f "$ACCENT_THEME_FLAG"
    fi
    _old=""
    [ -f "$ACCENT_RGB" ] && read -r _old < "$ACCENT_RGB"
    [ "$_old" = "$rgb" ] && return 0
    mkdir -p "${ACCENT_RGB%/*}"
    printf '%s\n' "$rgb" > "$ACCENT_RGB.tmp" && mv -f "$ACCENT_RGB.tmp" "$ACCENT_RGB"
}

# RetroArch's menu title (RGUI, assets/rgui/Onion.cfg) in the accent
# colour with Silky RedOnion (lucas_mb, 4.6.0-b2). system_skin.sh gives it
# the theme's red when the theme is applied; here that red becomes the
# chosen colour's light shade (text on RGUI's black), and red puts the
# theme's red back. Only a title of ours changes, the theme's red or a
# colour's shade: one the user set in RetroArch stays. Read with the shell,
# sed only when it changes (every boot comes here).
# Another theme follows the colour chosen too (zazzagone, 4.6.2): red there
# gives the theme its own title back, the red with a "system" folder,
# Onion's purple without one (as system_skin.sh).
RA_RGUI=${RA_RGUI:-$SDROOT/RetroArch/.retroarch/assets/rgui/Onion.cfg}
RA_TITLE_RED=0xFFc43b59
RA_TITLE_ONION=0xFF9160fd
# Light shades of blue, teal, coral and olive before 4.6.0 beta 6 (the four
# moved apart then): a title left in one of them is still ours. Same list in
# system_skin.sh.
ACCENT_FORMER_LIGHT="5E94F2 3FA5A0 FF8D7C A2A537"
ra_title() {
    # No theme read (system.json missing or unreadable): left alone, it
    # would be taken for another theme's.
    [ -f "$RA_RGUI" ] && [ -n "$theme_name" ] || return 0
    _cur=
    while IFS= read -r _l || [ -n "$_l" ]; do
        case "$_l" in
            "rgui_title_color = "*)
                _cur=${_l#*\"}
                _cur=${_cur%\"*}
                break
                ;;
        esac
    done < "$RA_RGUI"
    [ -n "$_cur" ] || return 0
    _ours=0
    if [ "$theme_name" = "$ACCENT_THEME" ]; then
        set -- $rgb
        _want=0xFF$2
        [ "$colour" = red ] && _want=$RA_TITLE_RED
    else
        if [ "$chosen" != red ]; then
            set -- $chosen_rgb
            [ -n "$2" ] || return 0
            _want=0xFF$2
        elif [ -d "$theme_path/system" ]; then
            _want=$RA_TITLE_RED
        else
            _want=$RA_TITLE_ONION
        fi
    fi
    [ "$_cur" = "$_want" ] && return 0
    # Onion's purple too: another theme's red title, so Silky RedOnion
    # takes it back
    [ "$_cur" = "$RA_TITLE_RED" ] || [ "$_cur" = "$RA_TITLE_ONION" ] && _ours=1
    if [ "$_ours" -eq 0 ] && [ -f "$ACCENT_RES/palette.txt" ]; then
        while read -r _name _a _lt _d; do
            case "$_name" in '' | \#*) continue ;; esac
            [ "$_cur" = "0xFF$_lt" ] && _ours=1
        done < "$ACCENT_RES/palette.txt"
    fi
    for _lt in $ACCENT_FORMER_LIGHT; do
        [ "$_cur" = "0xFF$_lt" ] && _ours=1
    done
    set -- $prev_rgb
    [ "$#" -eq 3 ] && [ "$_cur" = "0xFF$2" ] && _ours=1
    [ "$_ours" -eq 1 ] || return 0
    sed -i "s/^rgui_title_color = \"$_cur\"/rgui_title_color = \"$_want\"/" "$RA_RGUI"
}

# PNG IHDR: big-endian width at offset 16, height at offset 20.
png_size() {
    set -- $(od -An -tu1 -j16 -N8 "$1" 2> /dev/null)
    [ "$#" -eq 8 ] || return 1
    echo "$(($1 * 16777216 + $2 * 65536 + $3 * 256 + $4)) $(($5 * 16777216 + $6 * 65536 + $7 * 256 + $8))"
}

# The theme's resized list images, by name and size: when they change
# (Tweaks > Game lists > Layout), the copies are made again. Usually there
# are none, and nothing is started.
resized=""
for f in "$theme_path"/skin/bg-list-s_*.png "$theme_path"/skin/*.png.bak; do
    [ -f "$f" ] || continue
    f=${f%.bak}
    # one od each, no other process: this runs at every return to the menu
    set -- $(od -An -tu1 -j16 -N8 "$f" 2> /dev/null)
    if [ "$#" -eq 8 ]; then
        resized="$resized${f##*/}:$(($1 * 16777216 + $2 * 65536 + $3 * 256 + $4))x$(($5 * 16777216 + $6 * 65536 + $7 * 256 + $8)) "
    else
        resized="$resized${f##*/}: "
    fi
done

_state_colour=$colour
[ "$colour" = custom ] && _state_colour=custom:$custom_hex
state="$theme_name|$_state_colour|$style|$resized|$files_id"
# "pane": the picture behind the covers follows the background (4.6.2); a
# look put there before it is done again once (2: Classic's page too, and
# the bars whose line or buttons could not be seen; 3: the white bar of a
# light style, the corners of a card; 4: written to load faster)
[ "$style" = classic ] && [ -z "$parts" ] || state="$state|pane4"
[ -z "$parts" ] || state="$state|$parts"

# Silky by DiMo (Onion's theme) lacks what Open MainUI 1.2.0 draws in
# Silky RedOnion (Amiga500): the title on the left with the page's icon,
# the header icons (Silky RedOnion's, white), their badge (in its purple,
# res/accent/themes/) and the sleep timer's moon (it showed About's "i").
# Only what is missing is added, a file the theme has stays: every boot
# comes here, and a theme installed again gets them back.
# The files of folder $1 missing in folder $2, copied (subfolders too).
# Not cp -n: the devices' BusyBox 1.20.2 has no -n, the copy failed and
# nothing came (Fable review). Through a .tmp: one cut short by a power-off
# is not taken for a file the theme has.
copy_missing() {
    [ -d "$1" ] || return 0
    (cd "$1" && find . -type f) | while IFS= read -r _f; do
        _f=${_f#./}
        _to="$2/$_f"
        [ -e "$_to" ] && continue
        mkdir -p "${_to%/*}"
        cp "$1/$_f" "$_to.tmp" 2> /dev/null && mv -f "$_to.tmp" "$_to" || rm -f "$_to.tmp"
    done
}

theme_extras() {
    [ "$theme_name" = "Silky by DiMo" ] && [ -d "$theme_path/skin" ] || return 0
    copy_missing "$SDROOT/Themes/$ACCENT_THEME/skin/header" "$theme_path/skin/header"
    copy_missing "$ACCENT_RES/themes/$theme_name/skin" "$theme_path/skin"
    _cfg="$theme_path/config.json"
    [ -f "$_cfg" ] || return 0
    grep -q '"align"' "$_cfg" && return 0
    # "align": "left" as the title's first key, its "{" ending the line;
    # no comma when the object is empty. Written only when the key was
    # added (awk exits 0): a file in another shape was rewritten as it was
    # at every boot (Fable review).
    awk 'added == 1 { comma = /^[[:space:]]*}/ ? "" : ","; print "        \"align\": \"left\"" comma; added = 2 }
        { print }
        !added && /^[[:space:]]*"title"[[:space:]]*:[[:space:]]*\{[[:space:]]*$/ { added = 1 }
        END { exit added == 2 ? 0 : 1 }' "$_cfg" > "$_cfg.tmp" &&
        mv -f "$_cfg.tmp" "$_cfg" || rm -f "$_cfg.tmp"
}
theme_extras

# The theme's app icons (icons/app, which the apps' config.json point to)
# in the colour in use, any of them, Custom too: made here by accentgen from
# their red originals (res/accent/red/icons/app, res/accent/icons.txt), and
# red put back from those. .accent beside them, "<colour> <set>", says what
# they are: removed before they are written and made after, so a run cut
# short is done again, and brought back red by an update with the icons.
# With another theme they are Silky RedOnion's still, in the colour chosen:
# the apps keep them when a theme is installed without its icons, and they
# stayed in the last colour (zazzagone, 4.6.2-tester1). That theme's own
# icons, and the Default pack's: left as they are.
theme_icons() {
    _home=$theme_path
    _colour=$colour
    _rgb=$rgb
    if [ "$theme_name" != "$ACCENT_THEME" ]; then
        _home="$SDROOT/Themes/$ACCENT_THEME"
        _colour=$chosen
        _rgb=$chosen_rgb
    fi
    _dir="$_home/icons/app"
    _recipe="$ACCENT_RES/icons.txt"
    [ -d "$_dir" ] && [ -f "$_recipe" ] || return 0
    _set=
    IFS= read -r _set < "$_recipe"
    _set=${_set#\# set }
    _want="${_rgb%% *} $_set"
    _have=
    [ -f "$_dir/.accent" ] && IFS= read -r _have < "$_dir/.accent"
    [ "$_have" = "$_want" ] && return 0
    _new=
    _from="$ACCENT_RES/red/icons/app"
    if [ "$_colour" != red ]; then
        _new="${TMPDIR:-/tmp}/accent_icons.$$"
        rm -rf "$_new"
        "$ACCENTGEN" "${_rgb%% *}" "$_recipe" "$_home" "$ACCENT_RES/red" "$ACCENT_RES/editor" "$_new" > /dev/null 2>&1 || {
            rm -rf "$_new"
            return 0
        }
        _from="$_new/icons/app"
    fi
    rm -f "$_dir/.accent"
    sync
    cp "$_from"/*.png "$_dir/" 2> /dev/null && sync && printf '%s\n' "$_want" > "$_dir/.accent"
    [ -z "$_new" ] || rm -rf "$_new"
}
theme_icons

# Nothing changed: nothing to do (every boot comes here).
# A run cut short (the console turned off) leaves $LIST.busy: then it is
# done again, even for the same state.
_first=""
[ -f "$LIST" ] && read -r _first < "$LIST"
if [ -f "$LIST" ] && [ "$_first" = "$state" ] && [ ! -f "$LIST.busy" ]; then
    write_rgb
    ra_title
    exit 0
fi

scale() { # src dst width height
    if [ -x "$PNGRESIZE" ]; then
        "$PNGRESIZE" --quiet --overwrite --stretch "$1" "$2" "$3" "$4"
    else
        "$PNGSCALE" "$1" "$2" "$3" "$4" stretch
    fi
}

# A copy whole or not at all: cut by a full card, it was listed nowhere and
# taken for the user's own picture, empty for good.
copy_whole() { # from to
    cp -f "$1" "$2" && return 0
    rm -f "$2"
    return 1
}

# One picture, file by file: as large as the theme's own file is now
# (resized for the row count, or as it came). For the slow way only.
place() { # rel_src rel_dst
    src=$cdir/$1
    rel=$2
    dst=$OVERRIDES/$rel
    theme_file=$theme_path/$rel
    [ -e "$dst" ] && return 0 # the user's own override stays
    # Listed first, as in copy_part: a picture cut by a power loss, listed
    # nowhere, was taken for the user's own at the next run.
    echo "$rel" >> "$LIST"
    mkdir -p "${dst%/*}"
    want=$(png_size "$theme_file" 2> /dev/null)
    have=$(png_size "$src")
    if [ -n "$want" ] && [ "$want" != "$have" ]; then
        set -- $want
        scale "$src" "$dst.tmp" "$1" "$2" > /dev/null 2>&1 && [ -s "$dst.tmp" ] &&
            mv -f "$dst.tmp" "$dst" || {
            rm -f "$dst.tmp"
            return 0
        }
    else
        copy_whole "$src" "$dst"
    fi
    return 0
}

# A picture already copied (the fast way) whose theme image was resized
# for the row count: made as large as it from the colour's own. Left as
# copied when it cannot be (no size, the resize failed).
fit() { # rel
    want=$(png_size "$theme_path/$1" 2> /dev/null)
    have=$(png_size "$OVERRIDES/$1" 2> /dev/null)
    [ -n "$want" ] && [ "$want" != "$have" ] || return 0
    set -- "$1" $want
    scale "$cdir/$1" "$OVERRIDES/$1.tmp" "$2" "$3" > /dev/null 2>&1 &&
        [ -s "$OVERRIDES/$1.tmp" ] && mv -f "$OVERRIDES/$1.tmp" "$OVERRIDES/$1" ||
        rm -f "$OVERRIDES/$1.tmp"
}

# The files listed (after the list's first line, its state) removed: one rm
# for all of them. Only paths under skin/ made of plain file-name
# characters, never one with "..".
remove_listed() {
    [ -f "$LIST" ] || return 0
    set --
    {
        read -r _skip
        while IFS= read -r f; do
            case "$f" in
                *..* | *[!A-Za-z0-9._/%+\&-]*) ;;
                skin/*) set -- "$@" "$OVERRIDES/$f" ;;
            esac
        done
    } < "$LIST"
    [ "$#" -gt 0 ] && rm -f "$@"
}

# The list is kept up to date as the copies are made, never written at the
# end only: cut short by a power-off, a run left copies listed nowhere, the
# next took them for the user's own, kept them (a colour mixed with
# another) and never took the fast way again (Fable review, 4.5.1). Until
# the run ends, $LIST.busy says it is not complete.
mkdir -p "$OVERRIDES/skin"
: > "$LIST.busy"

# The previous colour's files go first.
remove_listed
printf '%s\n' "$state" > "$LIST"
if [ "$colour" != red ]; then
    # The list of pictures (one per line, skin/...); made by find if missing
    if [ ! -f "$FILES" ]; then
        FILES=/tmp/accent_files.$$
        (cd "$cdir" && find skin -type f -name '*.png') > "$FILES"
    fi
    # The fast way: one cp for all the pictures, when none of them is
    # already overridden by the user (checked with the shell's own test).
    # Resized theme images do not stop it: only those few are fitted after
    # it (below). They made every picture go the slow way, about 170
    # programs started, seconds stuck in Tweaks at each change once the
    # list icons had been resized, even back at 6 rows (their .bak stays;
    # robcodedev, 4.5.1 beta 6).
    fast=1
    while IFS= read -r f; do
        case "$f" in '' | \#*) continue ;; esac
        [ -e "$OVERRIDES/$f" ] && {
            fast=0
            break
        }
    done < "$FILES"
    if [ "$fast" -eq 1 ]; then
        # listed before they are copied: none of them was there
        while IFS= read -r f; do
            case "$f" in '' | \#*) continue ;; esac
            echo "$f"
        done < "$FILES" >> "$LIST"
        if cp -r "$cdir/skin" "$OVERRIDES/"; then
            # a theme image resized for the row count (it has a .bak):
            # the copy made as large
            while IFS= read -r f; do
                case "$f" in '' | \#*) continue ;; esac
                [ -f "$theme_path/$f.bak" ] && fit "$f"
            done < "$FILES"
        else
            # Stopped part-way (a full card): what it copied is ours, not
            # the user's; removed, then the pictures one by one.
            remove_listed
            printf '%s\n' "$state" > "$LIST"
            fast=0
        fi
    fi
    if [ "$fast" -eq 0 ]; then
        while IFS= read -r f; do
            case "$f" in '' | \#*) continue ;; esac
            place "$f" "$f"
        done < "$FILES"
    fi
    # The selection for a game-list row count other than 6
    for f in "$theme_path"/skin/bg-list-s_*.png; do
        [ -f "$f" ] || continue
        place skin/bg-list-s.png "skin/${f##*/}"
    done
fi
# The files this run has listed, to tell its copies from the user's own
read_listed() {
    listed="|"
    while IFS= read -r f; do listed="$listed$f|"; done < "$LIST"
}

# May skin/... be written: not there, or ours
is_ours() {
    [ -e "$OVERRIDES/$1" ] || return 0
    case "$listed" in *"|$1|"*) return 0 ;; esac
    return 1
}

# The pictures of a style, only the home cards ($2 cards) or the others
copy_part() { # style cards|rest
    [ "$1" != classic ] || return 0
    _part_style=$1
    _part=$2
    set --
    while IFS= read -r f; do
        case "$f" in
            '' | \#*) continue ;;
            skin/ic-*) _is=cards ;;
            *) _is=rest ;;
        esac
        [ "$_is" = "$_part" ] && is_ours "$f" || continue
        echo "$f" >> "$LIST"
        set -- "$@" "$cdir/$_part_style/$f"
    done < "$ACCENT_RES/files-$_part_style.txt"
    [ "$#" -eq 0 ] || cp -f "$@" "$OVERRIDES/skin/" ||
        for f in "$@"; do copy_whole "$f" "$OVERRIDES/skin/${f##*/}"; done
}

# The accent a digit of the parts asks for, from palette.txt: 8 its first
# line, then 9, a, b...
palette_hex() { # digit
    _hex=-
    _i=89abcdefghijklmn
    case "$_i" in *"$1"*) ;; *) return 0 ;; esac
    _i=${_i%%"$1"*}
    _i=${#_i}
    while read -r _name _a _l _d; do
        case "$_name" in '' | \#*) continue ;; esac
        [ "$_i" -gt 0 ] || {
            _hex=$_a
            break
        }
        _i=$((_i - 1))
    done < "$ACCENT_RES/palette.txt"
}

# A bar or a row in place of the picture in use (our copy, or the theme's
# own), in its size. Failing: that picture stays.
make_look() { # place digits skin/file [skin/file whose colour and size it takes]
    is_ours "$3" || return 0
    _src=$OVERRIDES/${4:-$3}
    [ -f "$_src" ] || _src=$theme_path/${4:-$3}
    [ -f "$_src" ] || return 0
    _shape=0123456789abcdefg # the one before the digit
    _shape=${_shape%%"${2%???}"*}
    _shape=${_shape#"${_shape%?}"}
    _spec=${2#?}
    palette_hex "${_spec%??}"
    echo "$3" >> "$LIST"
    "$ACCENTGEN" --look "$1" "$_shape$_spec" "${rgb%% *}" "$_hex" "$_src" "$OVERRIDES/$3" > /dev/null 2>&1
}

# The background made here or the user's picture, over the style's copy.
# Failing: that one stays.
make_background() { # accentgen's arguments
    is_ours skin/background.png || return 0
    echo skin/background.png >> "$LIST"
    "$ACCENTGEN" "$@" "$OVERRIDES/skin/background.png" > /dev/null 2>&1
}

# The picture behind a list's cover, in the colors of the background put
# there by this run: the theme's is the grey of its own background, a strip
# beside the cover on any other (Guigacmt, 4.6.2-dev4). Failing: the
# theme's stays.
make_pane() {
    _page=$OVERRIDES/skin/background.png
    case "$listed" in *"|skin/background.png|"*) ;; *)
        # Classic's own page: its strip goes with its own bars only
        [ -n "$parts" ] && [ "$p_top$p_bottom" != 00000000 ] && [ ! -e "$_page" ] || return 0
        _page=$theme_path/skin/background.png
        ;;
    esac
    is_ours skin/preview-bg.png && [ -f "$theme_path/skin/preview-bg.png" ] || return 0
    echo skin/preview-bg.png >> "$LIST"
    "$ACCENTGEN" --pane "$_page" "$theme_path/skin/preview-bg.png" "$OVERRIDES/skin/preview-bg.png" > /dev/null 2>&1
}

# The home cards with another icon, made from Games' of the same style and
# colour, or all of them drawn when the style's are made here. A tab whose
# card is the user's own keeps it. Failing: the cards stay as copied.
make_icons() { # style digits what_to_make
    _dir=$cdir/$1/skin
    [ "$1" != classic ] || _dir=$cdir/skin
    [ -f "$_dir/ic-game-n.png" ] || _dir=$theme_path/skin
    _todo=$2
    _digits=
    _none=0
    [ -z "$3" ] || _none=x
    for _tab in recent favorite game retroarch app setting; do
        _n=${_todo%"${_todo#?}"}
        _todo=${_todo#?}
        is_ours "skin/ic-$_tab-n.png" && is_ours "skin/ic-$_tab-f.png" || _n=$_none
        _digits=$_digits$_n
        [ "$_n" = "$_none" ] || printf 'skin/ic-%s-n.png\nskin/ic-%s-f.png\n' "$_tab" "$_tab" >> "$LIST"
    done
    if [ -n "$3" ]; then
        "$ACCENTGEN" --cards "$3" "$_digits" "$ACCENT_RES/home-icons.png" "${rgb%% *}" "$OVERRIDES/skin" > /dev/null 2>&1
    elif [ "$_digits" != 000000 ]; then
        "$ACCENTGEN" --icons "$_digits" "$ACCENT_RES/home-icons.png" "$_dir/ic-game-n.png" "$_dir/ic-game-f.png" "$OVERRIDES/skin" > /dev/null 2>&1
    fi
}

apply_parts() {
    read_listed
    _bg=$style_index
    _cards=$style_index
    [ "$p_bg" -eq 0 ] || _bg=$((p_bg - 1))
    [ "$p_cards" -eq 0 ] || _cards=$((p_cards - 1))
    # under a picture of the user's, Gradient's bars and popups
    [ -z "$p_picture" ] || _bg=5
    style_name "$_bg"
    copy_part "$_style" rest
    read_listed
    if [ -n "$p_picture" ]; then
        make_background --picture "$p_dark" "$PICTURES/$p_picture"
    elif [ -n "$_made" ]; then
        make_background --scene "$_made" "${rgb%% *}" "$p_dark" "$ACCENT_RES/scene-icons.png"
    fi
    style_name "$_cards"
    copy_part "$_style" cards
    read_listed
    make_icons "$_style" "$p_icons" "$_made"
    # the top bar first: both take the colour of the style's bottom bar
    [ "$p_top" = 0000 ] || make_look top "$p_top" skin/bg-title.png skin/tips-bar-bg.png
    [ "$p_bottom" = 0000 ] || make_look bottom "$p_bottom" skin/tips-bar-bg.png
    if [ "$p_row" != 0000 ]; then
        for f in "$theme_path"/skin/bg-list-l.png "$theme_path"/skin/bg-list-s.png "$theme_path"/skin/bg-list-s_*.png; do
            [ -f "$f" ] && make_look row "$p_row" "skin/${f##*/}"
        done
    fi
}

if [ -n "$parts" ]; then
    apply_parts
elif [ "$style" != classic ]; then
    SFILES=$ACCENT_RES/files-$style.txt
    # What this run copied (the colour's pictures): replaced by the style's;
    # any other file there is the user's own and stays.
    listed="|"
    while IFS= read -r f; do listed="$listed$f|"; done < "$LIST"
    sfast=1
    while IFS= read -r f; do
        case "$f" in '' | \#*) continue ;; esac
        if [ -e "$OVERRIDES/$f" ]; then
            case "$listed" in *"|$f|"*) ;; *)
                sfast=0
                break
                ;;
            esac
        fi
    done < "$SFILES"
    if [ "$sfast" -eq 1 ]; then
        while IFS= read -r f; do
            case "$f" in '' | \#*) continue ;; esac
            echo "$f"
        done < "$SFILES" >> "$LIST"
        cp -r "$cdir/$style/skin" "$OVERRIDES/" || {
            sfast=0
            read_listed # what it copied is ours, not the user's
        }
    fi
    if [ "$sfast" -eq 0 ]; then
        while IFS= read -r f; do
            case "$f" in '' | \#*) continue ;; esac
            if [ -e "$OVERRIDES/$f" ]; then
                case "$listed" in *"|$f|"*) ;; *) continue ;; esac
            fi
            mkdir -p "$OVERRIDES/${f%/*}"
            copy_whole "$cdir/$style/$f" "$OVERRIDES/$f" && echo "$f" >> "$LIST"
        done < "$SFILES"
    fi
fi
read_listed
make_pane
# the pictures on the card before the mark that says they are there
sync
rm -f "$LIST.busy"
case "$FILES" in /tmp/accent_files.*) rm -f "$FILES" ;; esac
rmdir "$OVERRIDES/skin/extra" "$OVERRIDES/skin" 2> /dev/null

write_rgb
ra_title
sync
