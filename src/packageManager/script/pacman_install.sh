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

cd "$datadir"

config=$(find "./$package" -name config.json -print | head -n 1)
config="/mnt/SDCARD/$(echo "$config" | sed "s:./$package::g")"
preserved_label=""
preserved_imgpath=""

if [ -f "$config" ]; then
    preserved_label=$(cat "$config" | get_json_value label)
    preserved_imgpath=$(cat "$config" | get_json_value imgpath)
fi

for FILE in ./"$package"/*; do
    cp -rf "$FILE" "/mnt/SDCARD/"
done

if [ -f "$config" ]; then
    if [ -n "$preserved_label" ]; then
        set_json_value label "$preserved_label" "$config"
    fi
    if [ -n "$preserved_imgpath" ]; then
        set_json_value imgpath "$preserved_imgpath" "$config"
    fi
fi

sync
