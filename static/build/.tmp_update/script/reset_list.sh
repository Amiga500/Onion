#!/bin/sh
romdir="$1"

# Only files that exist: a missing one was made, with one empty line in it
# (an /appconfigs/romwinidx.json MainUI could not read, a junk state.json).
if [ -f /tmp/state.json ]; then
    current_state="$(echo "$(cat /tmp/state.json)
" | tac)"
    echo "$current_state" \
        | sed "1,/\"currpos\"/s/:\s*[0-9]*,/:\t0,/" \
        | sed "1,/\"pagestart\"/s/:\s*[0-9]*,/:\t0,/" \
        | sed "1,/\"pageend\"/s/:\s*[0-9]*,/:\t5,/" \
        | tac > /tmp/state.json
fi

# Only this list's entry goes. Open MainUI writes the file on one line: the
# old "matching line and the 3 after it" emptied it, and every console lost
# its place in its list at each Ports or ScummVM import. A file jq cannot
# read is left as it is; the new one replaces it whole.
if [ -f /appconfigs/romwinidx.json ]; then
    ${RESET_LIST_JQ:-/mnt/SDCARD/.tmp_update/bin/jq} -c --arg p "$romdir" \
        '.list |= map(select(.rompath != $p))' \
        /appconfigs/romwinidx.json > /appconfigs/romwinidx.json.tmp 2> /dev/null &&
        [ -s /appconfigs/romwinidx.json.tmp ] &&
        mv -f /appconfigs/romwinidx.json.tmp /appconfigs/romwinidx.json ||
        rm -f /appconfigs/romwinidx.json.tmp
fi

rm -f "$romdir/$(basename "$romdir")_cache2.db" 2> /dev/null
rm -f "$romdir/$(basename "$romdir")_cache6.db" 2> /dev/null
