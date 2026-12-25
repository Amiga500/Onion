#!/bin/bash

fixes_dir="$(cd "$(dirname "$0")" && pwd)/theme-fixes"

# Pictures put right in a bundled theme's zip: theme-fixes/<theme>/ holds
# them, and replaces.md5 the picture each one takes the place of. A picture
# the theme has changed since is left alone. Themes tells an installed theme
# by its zip's md5: same time, mode and order here, so each release makes the
# same zip.
fix_theme() { # zip, the theme's name, theme-fixes
    local zip="$1" theme="$2" fixes="$3/${2%% by *}" work sum file
    [ -f "$fixes/replaces.md5" ] || return 0
    work=$(mktemp -d) || return 1
    while read -r sum file; do
        if [ "$(7z x -so "$zip" "$theme/$file" 2> /dev/null | md5sum | cut -d' ' -f1)" != "$sum" ]; then
            echo "-- theme changed, not fixed: $theme/$file"
            continue
        fi
        mkdir -p "$work/$theme/$(dirname "$file")"
        cp "$fixes/$file" "$work/$theme/$file"
        chmod 644 "$work/$theme/$file"
        TZ=UTC touch -d "2026-12-23 00:00:00" "$work/$theme/$file"
        if (cd "$work" && TZ=UTC 7z a -tzip -mtc=off "$zip" "$theme/$file" > /dev/null); then
            echo "-- fixed: $theme/$file"
        else
            echo "-- NOT fixed (7z failed): $theme/$file"
        fi
    done < "$fixes/replaces.md5"
    rm -rf "$work"
}

# A theme from Amiga500/RedOnion-themes: only the very zip that was looked at
# (redonion-themes.sha256), so a newer one goes in when its sum is changed
# there. Run in the cache folder.
redonion_theme() { # sha256, zip, destination
    if ! echo "$1  $2" | sha256sum -c --status 2> /dev/null; then
        echo "-- downloading theme: ${2%.zip}"
        wget -O "$2" "https://github.com/Amiga500/RedOnion-themes/raw/main/themes/${2// /%20}" -q
    fi
    if echo "$1  $2" | sha256sum -c --status 2> /dev/null; then
        echo "-- copying theme: ${2%.zip}"
        cp "$2" "$3"
    else
        echo "-- NOT included, not the zip expected: $2"
        rm -f "$2"
        return 1
    fi
}

mkdir -p cache
cd cache

wget -O featured.txt https://raw.githubusercontent.com/OnionUI/Themes/main/.github/data/featured.txt > /dev/null 2>&1
featured=`cat ./featured.txt`
rm -f ./featured.txt

readarray -t themes <<< "$featured"

f() { themes=("${BASH_ARGV[@]}"); }

shopt -s extdebug
f "${themes[@]}"
shopt -u extdebug

mkdir -p ../dist/Themes

for element in "${themes[@]}"
do
    zipfile="$element.zip"

    if [[ ! -f "$zipfile" ]]
    then
        echo "-- downloading theme: $element"
        wget -O "$zipfile" "https://github.com/OnionUI/Themes/raw/main/release/$element.zip" -q --show-progress
    fi

    if [ "$element" == "Silky by DiMo" ]; then
        echo "-- extracting theme: $element"
        unzip -oq "$zipfile" -d ../dist/Themes
    else
        echo "-- copying theme: $element"
        cp "$zipfile" ../dist/Themes
        fix_theme "$(cd ../dist/Themes && pwd)/$zipfile" "$element" "$fixes_dir"
    fi
done

while read -r sum zipfile; do
    redonion_theme "$sum" "$zipfile" ../dist/Themes
done < "$fixes_dir/../redonion-themes.sha256"
