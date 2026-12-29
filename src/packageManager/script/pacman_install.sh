#!/bin/sh
datadir="$1"
package="$2"
layer=$(basename "$datadir")

# The JSON text of the first "key": "value", escapes kept (\" and \\ stay
# as they are, for set_json_value to put back). It was cut at the first ":"
# and the first quote: "Game Boy: Color" came back "Game Boy", and a \" in
# the name left config.json broken. sed -r: the firmware's BusyBox 1.20.2
# has no -E.
get_json_value() {
    sed -nr "s/.*\"$1\"[[:space:]]*:[[:space:]]*\"(([^\"\\\\]|\\\\.)*)\".*/\1/p" | head -n 1
}

set_json_value() {
    key="$1"
    value="$2"
    file="$3"
    # The value goes in sed's replacement: "\", "&" and the "," closing it
    # are escaped, or a console named "A & B" left config.json broken and
    # the console out of the menu (4.6.0-b2).
    value=$(printf '%s\n' "$value" | sed 's/[\\&,]/\\&/g')

    sed -i "s,\"$key\"\s*:\s*\".*\",\"$key\": \"$value\"," "$file"
}

# "hide" and "order" (Tweaks > Home screen > Manage consoles) are a number
# or true/false, not a string: the JSON text of the first one, or nothing.
# "hidebios" is another key.
get_json_number() {
    sed -nr "s/.*\"$1\"[[:space:]]*:[[:space:]]*(-?[0-9]+|true|false).*/\1/p" | head -n 1
}

# Put a number or true/false back: in place of the package's value, or
# added after the opening brace when the package's config.json has none.
set_json_number() {
    key="$1"
    value="$2"
    file="$3"
    if grep -q "\"$key\"[[:space:]]*:" "$file"; then
        sed -i -r "s/\"$key\"[[:space:]]*:[[:space:]]*(-?[0-9]+|true|false)/\"$key\": $value/" "$file"
    else
        awk -v k="$key" -v v="$value" '!done && /\{/ { sub(/\{/, "{\"" k "\": " v ","); done = 1 } { print }' \
            "$file" > "$file.tmp" && [ -s "$file.tmp" ] && mv -f "$file.tmp" "$file"
        rm -f "$file.tmp"
    fi
}

# Files a package brings only for the first time: from then on they are the
# user's. Every full update copied the package's over them, and the blank
# memory cards of PCSX-ReARMed replaced the ones with the saves (Guigacmt).
is_user_file() { # path from the card's root
    case "$1" in
        RApp/PCSX-ReARMed/.pcsx/memcards/* | \
            RApp/PCSX-ReARMed/.pcsx/pcsx.cfg | \
            Emu/NDS/config/drastic.cfg | \
            Emu/NDS/resources/settings.json) return 0 ;;
    esac
    return 1
}

# Copy the package's files to the card, but for the user's already there.
# Those are never touched, not moved aside either: a power cut at any point
# leaves them as they are.
copy_package() { # package card
    _user=0
    for _file in RApp/PCSX-ReARMed/.pcsx/memcards RApp/PCSX-ReARMed/.pcsx/pcsx.cfg \
        Emu/NDS/config/drastic.cfg Emu/NDS/resources/settings.json; do
        [ -e "$1/$_file" ] && [ -e "$2/$_file" ] && _user=1
    done

    if [ $_user -eq 0 ]; then
        for _file in "$1"/*; do
            cp -rf "$_file" "$2/"
        done
        return
    fi

    (cd "$1" && find . -type d) | while IFS= read -r _file; do
        [ -d "$2/$_file" ] || mkdir -p "$2/$_file"
    done
    (cd "$1" && find . -type f) | while IFS= read -r _file; do
        _file=${_file#./}
        [ -s "$2/$_file" ] && is_user_file "$_file" && continue
        cp -f "$1/$_file" "$2/$_file"
    done
}

cd "$datadir"

config=$(find "./$package" -name config.json -print | head -n 1)
# (only the start of the path: DisplayCal/App/DisplayCal lost both names, and
# the app's own name, place and "hidden" went with every update)
config="/mnt/SDCARD/${config#"./$package/"}"
preserved_label=""
preserved_imgpath=""
preserved_hide=""
preserved_order=""
preserved_flatlist=""

if [ -f "$config" ]; then
    preserved_label=$(cat "$config" | get_json_value label)
    preserved_imgpath=$(cat "$config" | get_json_value imgpath)
    # A console hidden or moved in Manage consoles stays so after an update
    preserved_hide=$(get_json_number hide < "$config")
    preserved_order=$(get_json_number order < "$config")
    # and one set to Flat in Manage consoles > ROM lists stays flat
    preserved_flatlist=$(get_json_number flatlist < "$config")
fi

copy_package "./$package" /mnt/SDCARD

if [ -f "$config" ]; then
    if [ -n "$preserved_label" ]; then
        set_json_value label "$preserved_label" "$config"
    fi
    if [ -n "$preserved_imgpath" ]; then
        set_json_value imgpath "$preserved_imgpath" "$config"
    fi
    if [ -n "$preserved_hide" ]; then
        set_json_number hide "$preserved_hide" "$config"
    fi
    if [ -n "$preserved_order" ]; then
        set_json_number order "$preserved_order" "$config"
    fi
    if [ -n "$preserved_flatlist" ]; then
        set_json_number flatlist "$preserved_flatlist" "$config"
    fi
fi

sync
