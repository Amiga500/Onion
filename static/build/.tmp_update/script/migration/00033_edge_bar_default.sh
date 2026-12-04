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
# Top (.osdPanelTop), Bottom after Top (.osdPanelTop_), or the panel of the
# mid-November betas (.osdPanel).
dir=$(dirname "$CONFIG")
for f in .osdPanelTop .osdPanelTop_ .osdPanel; do
    [ -e "$dir/$f" ] && exit 0
done
mkdir -p "$(dirname "$CONFIG")"
: > "$CONFIG"
