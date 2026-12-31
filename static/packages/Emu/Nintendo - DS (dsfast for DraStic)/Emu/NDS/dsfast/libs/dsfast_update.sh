#!/bin/sh
# dsfast_update.sh: the "Check for updates" of the menu (System page), over Wi-Fi.
#   dsfast_update.sh check VERSION [auto]   asks GitHub for the last release
#   dsfast_update.sh get                    downloads it, checks it and puts it in place
# It answers in $W/state, one line, read by the menu: checking | newest | newer VERSION | got PERCENT | done VERSION |
# error net|server|download|space|install. DSFAST_DIR (launch.sh) is the folder of launch.sh and libs/: Emu/NDS, or
# Emu/NDS/dsfast for RedOnion's package.
# (TEST: DSFAST_UPD_API, the address asked; DSFAST_UPD_HAVE, the version installed.)
# curl, jq and 7z are the ones of OnionOS / RedOnion. The connection is checked against cacert.pem (Mozilla's list) and
# the zip against the SHA-256 that GitHub gives. The files in use are changed by name: the game that is open keeps the old
# ones until it closes.
main() {
    unset LD_PRELOAD
    B=/mnt/SDCARD/.tmp_update
    export PATH=$B/bin:$PATH LD_LIBRARY_PATH=/lib:/config/lib:/mnt/SDCARD/miyoo/lib:$B/lib:$B/lib/parasyte
    W=/tmp/dsfast_upd
    D=${DSFAST_DIR%/}
    API=${DSFAST_UPD_API:-https://api.github.com/repos/cacuracaptors/drastic-onion/releases/latest}
    [ -f "$D/libs/cacert.pem" ] || return 1
    mkdir -p $W
    case "$1" in
        check) check "$2" "$3" ;;
        get) get ;;
    esac
}
say() { echo "$*" > $W/state.new && mv $W/state.new $W/state; }
online() { awk '$2 == "00000000" && $1 != "lo" { ok = 1 } END { exit !ok }' /proc/net/route; }
web() { curl -sSL --cacert "$D/libs/cacert.pem" -A drastic-onion --connect-timeout 15 "$@"; }
# "dsfast-1.0.1" -> 1000001: 0 when there is no number
number() { echo "$1" | sed 's/^[^0-9]*//' | awk -F. '{ printf "%d", $1 * 1000000 + $2 * 1000 + $3 }'; }

check() {
    online || { [ "$2" = auto ] || say error net; return; }
    say checking
    code=$(web --max-time 20 -H "Accept: application/vnd.github+json" -o $W/rel.json -w "%{http_code}" "$API" 2> $W/err)
    [ "$code" = 404 ] && { touch $W/asked; say newest; return; }          # no release yet, only test ones
    tag=$(jq -r '.tag_name // empty' $W/rel.json 2> /dev/null)
    [ "$code" = 200 ] && [ -n "$tag" ] || { say error server; return; }
    touch $W/asked
    [ "$(number "$tag")" -gt "$(number "${DSFAST_UPD_HAVE:-$1}")" ] || { say newest; return; }
    jq -r '[.assets[] | select(.name | startswith("DraStic-dsfast-Onion") and endswith(".zip"))][0] | .browser_download_url, .size, (.digest // "")' \
        $W/rel.json > $W/asset 2> /dev/null
    grep -q "^https://github.com/" $W/asset || { say error server; return; }
    # the text of the release, without the marks of its format
    jq -r '.body // ""' $W/rel.json | tr -d '\r' | sed 's/<[^>]*>//g; s/!\[[^]]*\]([^)]*)//g; s/\[\([^]]*\)\]([^)]*)/\1/g; s/\*\*//g; s/`//g
s/^#* *//; /^|[-: |]*|$/d; s/^| *//; s/ *| *$//; s/ *| */  -  /g' | sed '/^$/N;/^\n$/D' | head -c 14000 > $W/notes
    echo "$tag" | sed 's/^[^0-9]*//' > $W/version
    say newer "$(cat $W/version)"
}

get() {
    online || { say error net; return; }
    { read -r url; read -r size; read -r sum; } < $W/asset
    v=$(cat $W/version)
    case "$size" in "" | *[!0-9]*) say error server; return ;; esac
    U=$D/.update
    rm -rf "$U"; mkdir -p "$U/x" "$U/old" || { say error space; return; }
    free=$(df -k "$D" | awk 'END { print $(NF - 2) }')
    [ "${free:-0}" -gt $((size * 5 / 1024 + 4096)) ] || { rm -rf "$U"; say error space; return; }
    say got 0
    web -f --speed-limit 512 --speed-time 30 -o "$U/upd.zip" "$url" 2> $W/err &
    p=$!
    while kill -0 $p 2> /dev/null; do
        n=$([ -f "$U/upd.zip" ] && wc -c < "$U/upd.zip")
        say got $((${n:-0} * 100 / size))
        sleep 1
    done
    wait $p && [ "$(wc -c < "$U/upd.zip")" = "$size" ] || { rm -rf "$U"; say error download; return; }
    # GitHub gives the sum of every file: without it, or with another one, nothing is installed
    [ "sha256:$(sha256sum "$U/upd.zip" | cut -c1-64)" = "$sum" ] || { rm -rf "$U"; say error download; return; }
    7z x -y -o"$U/x" "$U/upd.zip" > $W/7z.log 2>&1 || unzip -o -q "$U/upd.zip" -d "$U/x" > $W/7z.log 2>&1 ||
        { rm -rf "$U"; say error install; return; }
    N=$U/x/Emu/NDS
    [ -s "$N/launch.sh" ] && [ -s "$N/libs/libdsfast.so" ] && sh -n "$N/launch.sh" || { rm -rf "$U"; say error install; return; }
    sync
    # one at a time, the launcher last; if one fails, those already changed go back
    ok=1
    for f in "$N"/libs/*; do put "$f" "$D/libs" || { ok=0; break; }; done
    [ $ok = 1 ] && { put "$N/launch.sh" "$D" || ok=0; }
    if [ $ok = 0 ]; then
        for f in "$U"/old/libs/*; do [ -f "$f" ] && mv -f "$f" "$D/libs/"; done
        rm -rf "$U"; sync; say error install; return
    fi
    # the texts of the menu are in DraStic's own folder in both cases; one missing only shows English
    r=$D; [ "$(basename "$D")" = dsfast ] && r=$(dirname "$D")
    for f in "$N"/resources/lang/*; do [ -f "$f" ] && mv -f "$f" "$r/resources/lang/"; done
    sync; rm -rf "$U"; sync
    say done "$v"
}
put() {                         # FILE FOLDER: in the place of the one with its name, which is kept in old/
    o=$U/old; [ "$(basename "$2")" = libs ] && o=$o/libs
    mkdir -p "$o"
    n=$(basename "$1")
    [ -f "$2/$n" ] && { mv -f "$2/$n" "$o/$n" || return 1; }
    mv -f "$1" "$2/$n" && return 0
    [ -f "$o/$n" ] && mv -f "$o/$n" "$2/$n"
    return 1
}
main "$@"
exit
