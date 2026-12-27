#!/bin/sh

rootdir="${MIYOOGAMELIST_EMU_DIR:-/mnt/SDCARD/Emu}"

clean_name() {
    name="$1"
    extlist="$2"

    ### REMOVE NON-ESSENTIALS ###
    # remove file extensions
    while echo "$name" | grep -qE "\.($extlist)$"; do
        name="${name%.*}"
    done

    # remove everything in brackets
    name=$(echo "$name" | sed -e 's/([^)]*)//g')
    name=$(echo "$name" | sed -e 's/\[[^]]*\]//g')

    # remove rankings
    name=$(echo "$name" | sed -e 's/^[0-9]\+\.//')

    # trim
    name=$(echo "$name" | awk '{$1=$1};1')

    ### FORMAT ###
    # move article to the start of the name, if present
    article=$(echo "$name" | sed -ne 's/.*, \(A\|The\|An\).*/\1/p')
    if [ ! -z $article ]; then
        name="$article $(echo "$name" | sed -e 's/, \(A\|The\|An\)//')"
    fi

    # change " - " to ": " for subtitles
    name=$(echo "$name" | sed -e 's/ - /: /')

    echo "$name"
}

# $1 as XML text: a bare "&" in a name is not valid XML.
xml_text() {
    case "$1" in
        *[\&\<\>]*) printf '%s\n' "$1" | sed 's/&/\&amp;/g; s/</\&lt;/g; s/>/\&gt;/g' ;;
        *) printf '%s\n' "$1" ;;
    esac
}

# One <game> for the ROM file $1 (from the ROM folder: "Game.gba" or
# "Hacks/Game.gba"), if it is a game. Its picture is in Imgs itself, whatever
# the game's folder, as in a list made without this file.
add_game() {
    rom="$1"

    # ignore non-game files
    if ! echo "$rom" | grep -qE "\.($extlist)$"; then
        return
    fi

    filename="${rom##*/}"
    digest=$(clean_name "$filename" "$extlist")
    filename="${filename%.*}"

    cat <<EOF >>"$gamelistpath"
    <game>
        <path>$(xml_text "$rompath/$rom")</path>
        <name>$(xml_text "$digest")</name>
        <image>$(xml_text "$imgpath/$filename.png")</image>
    </game>
EOF
}

# The games of a folder, then of the folders in it. $1: "" (the ROM folder) or
# "Hacks/". Open MainUI takes the folders from the games' paths; games left
# out here do not show at all. Not the pictures, manuals and media folders,
# nor a .bin whose .cue is beside it, as in a list made without this file;
# names with a dot first do not match *.
add_folder() {
    local folder="$1" entry
    for entry in "$basepath/$rompath/$folder"*; do
        [ -f "$entry" ] && printf '%s\n' "${entry##*/}"
    done | grep -E "\.($extlist)$" | while IFS= read -r entry; do
        case "$entry:|$extlist|" in
            *.bin:*"|cue|"*) [ -f "$basepath/$rompath/$folder${entry%.bin}.cue" ] && continue ;;
        esac
        add_game "$folder$entry"
    done
    for entry in "$basepath/$rompath/$folder"*/; do
        [ -d "$entry" ] || continue
        entry="${entry%/}"
        entry="${entry##*/}"
        case "$entry" in
            [Ii][Mm][Gg][Ss] | [Mm][Aa][Nn][Uu][Aa][Ll][Ss] | [Mm][Ee][Dd][Ii][Aa]) continue ;;
        esac
        add_folder "$folder$entry/"
    done
}

generate_miyoogamelist() {
    basepath=$1
    gamelistfile="$basepath/miyoogamelist.xml"
    gamelistpath="$gamelistfile.new"
    rompath=$2
    imgpath=$3
    extlist=$4

    echo '<?xml version="1.0"?>' >"$gamelistpath"
    echo '<gameList>' >>"$gamelistpath"

    add_folder ""

    # Games hidden with GLO's Hide game wait in .hidden/<name>/. They are
    # listed at their usual place: MainUI skips an entry whose file is not
    # there, so the game stays hidden, and shows again once it is back.
    # Without them, a list made while a game was hidden left it out for good.
    for rom in "$basepath/$rompath/.hidden"/*/*; do
        [ -f "$rom" ] || continue
        # a visible file of the same name is listed already
        [ -e "$basepath/$rompath/${rom##*/}" ] && continue
        add_game "${rom##*/}"
    done

    echo '</gameList>' >>"$gamelistpath"

    # create backup of previous miyoogamelist.xml
    if [ -f "$gamelistfile" ]; then
        mv "$gamelistfile" "$gamelistfile.bak"
    fi
    # No games, no list: with an empty one Open MainUI shows an empty console,
    # also when games are added later (robcodedev).
    if grep -q '<path>' "$gamelistpath"; then
        mv "$gamelistpath" "$gamelistfile"
    else
        rm -f "$gamelistpath"
    fi
}

for system in "$rootdir"/*; do
    if [ -d "$system" ]; then
        # ignore Arcades & Ports since they have their own gamelist already
        if echo "$system" | grep -qE "(PORTS|FBA2012|FBNEO|MAME2000|ARCADE|NEOGEO|CPS1|CPS2|CPS3)"; then
            continue
        fi

        cd "$system"

        # read info from config.json
        gamelist=$(grep -E '"gamelist":' config.json | sed -e 's/^.*:\s*"\(.*\)",*/\1/')
        rompath=$(grep -E '"rompath":' config.json | sed -e 's/^.*:\s*"\(.*\)",*/\1/')
        imgpath=$(grep -E '"imgpath":' config.json | sed -e 's/^.*:\s*"\(.*\)",*/\1/')
        extlist=$(grep -E '"extlist":' config.json | sed -e 's/^.*:\s*"\(.*\)",*/\1/')

        # some Emu configs do not have the gamelist key, fallback to rompath
        if [ -z "$gamelist" ]; then
            gamelist="$rompath"
        fi

        basepath="${gamelist%/miyoogamelist.xml}"
        # ensure rompath/imgpath are relative to basepath
        rompath=".${rompath#$basepath}"
        imgpath=".${imgpath#$basepath}"

        generate_miyoogamelist "$basepath" "$rompath" "$imgpath" "$extlist"
    fi
done
