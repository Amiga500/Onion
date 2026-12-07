#!/bin/sh
sysdir=/mnt/SDCARD/.tmp_update
emudir=/mnt/SDCARD/Emu/SEARCH

# A fresh copy of Search's console entry, with the name, "hide" and
# "order" the user set (Tweaks > Home screen > Manage consoles) kept: the
# copy put them back to the package's at each update. The plain copy when
# the old file or jq can't be read.
# $1 the package's config.json, $2 the console's, $3 the copy of it the
# installer kept before removing Emu/SEARCH (remove_old_search), read when
# $2 is gone and removed once used.
install_search_config() {
    jq_bin=${JQ:-$sysdir/bin/jq}
    old=$2
    [ -f "$old" ] || old=${3:-}
    if [ -n "$old" ] && [ -f "$old" ] &&
        "$jq_bin" -s '.[0] + (.[1] | {label: .label, hide: .hide, order: .order} | with_entries(select(.value != null)))' \
            "$1" "$old" > "$2.tmp" 2> /dev/null && [ -s "$2.tmp" ]; then
        mv -f "$2.tmp" "$2"
    else
        rm -f "$2.tmp"
        cp "$1" "$2"
    fi
    [ -z "${3:-}" ] || rm -f "$3"
}

if [ -f $sysdir/active_search ]; then
    mkdir -p $emudir
    install_search_config $sysdir/res/search_config.json $emudir/config.json $sysdir/config/.search_kept.json
fi
