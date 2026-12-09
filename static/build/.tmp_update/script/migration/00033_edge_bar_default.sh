#!/bin/sh

# Volume/brightness indicator: the edge bar everywhere by default
# (Amiga500, 4.6.0-b1), in the accent (Volume bar color's default; Onion
# chosen in Tweaks stays). Tweaks writes .osdEdgeBar for "Edge bar" and
# removes it for a panel, so it cannot be shipped in the package (every
# update would put it back). A migration runs once per SD card: new
# installs and the update to b1 get it. A panel chosen in Tweaks before
# (config_flag_set leaves .osdEdgeBar_ then) is kept, and so is one chosen
# later.

CONFIG=${EDGE_BAR_CONFIG:-/mnt/SDCARD/.tmp_update/config/.osdEdgeBar}

[ -e "${CONFIG}_" ] && exit 0
# A panel chosen before b1, when Tweaks had no "Edge bar" outside games:
# Top (.osdPanelTop), or the panel of the mid-November betas (.osdPanel).
# Not .osdPanelTop_ (Bottom after Top): configs.pak ships it, and the
# installer extracts it before the migrations, so it was on every card and
# the edge bar was never set (Fable review, 4.6.0-b7). Migration 00040 runs
# this again for the cards that went past 00033 that way.
dir=$(dirname "$CONFIG")
for f in .osdPanelTop .osdPanel; do
    [ -e "$dir/$f" ] && exit 0
done
mkdir -p "$(dirname "$CONFIG")"
: > "$CONFIG"
