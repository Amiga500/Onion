#!/bin/sh
# Sourced by the scraper's scripts.

# A ROM's name in find's -name, as it is written: no * ? [ of its own. (The
# name went through eval, to be quoted: one with $( ) or ` in it ran as a
# command. Found by Guigacmt.)
name_pattern() { # name
    printf '%s\n' "$1" | sed 's/[][*?\\]/\\&/g'
}

# A word for a line of a script made here: in quotes, whatever is in it
sh_quote() { # text
    printf "'%s'" "$(printf '%s\n' "$1" | sed "s/'/'\\\\''/g")"
}

# The folders of a console's games, under Roms/<console>, one per line and an
# inner one first: "Shortcuts" for ScummVM and Ports, whose config.json has
# "rompath": "../../Roms/SCUMMVM/Shortcuts". Open MainUI's Game Info looks for
# media and gamelist.xml there, not in Roms/<console>. Nothing for the others,
# where a console's games are in Roms/<console> itself.
rom_subfolders() { # console, SD card's root
    _rs_sd=${2:-/mnt/SDCARD}
    _rs_all=$(sed -n 's/.*"rompath"[^"]*"\([^"]*\)".*/\1/p' \
        "$_rs_sd"/Emu/*/config.json "$_rs_sd"/RApp/*/config.json 2> /dev/null |
        while IFS= read -r _rs_path; do
            _rs_path=${_rs_path%/}
            case "$_rs_path" in
                */Roms/"$1") echo . ;;
                */Roms/"$1"/?*) echo "${_rs_path#*/Roms/"$1"/}" ;;
            esac
        done | sort -ru)
    case "
$_rs_all
" in
        *"
.
"*) return 0 ;;
    esac
    [ -z "$_rs_all" ] || printf '%s\n' "$_rs_all"
}
