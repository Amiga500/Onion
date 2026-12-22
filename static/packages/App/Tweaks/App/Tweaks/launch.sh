#!/bin/sh

cd /mnt/SDCARD/.tmp_update
./bin/tweaks

# X on Tweaks' first page, search: Tweaks closes for the keyboard (on the
# Miyoo two programs cannot have the screen at once: the keyboard hung
# with Tweaks open), then opens again on the results; cancelled, on
# its first page. Tweaks writes the last words to /tmp/tweaks_search.
while [ -f /tmp/tweaks_search ]; do
    mv -f /tmp/tweaks_search /tmp/tweaks_search_last
    LD_PRELOAD=/mnt/SDCARD/miyoo/lib/libpadsp.so ./bin/kbinput -i "$(cat /tmp/tweaks_search_last)" \
        -t "SEARCH SETTINGS" > /tmp/tweaks_search_out 2> /dev/null
    ./bin/tweaks --search /tmp/tweaks_search_out
done
