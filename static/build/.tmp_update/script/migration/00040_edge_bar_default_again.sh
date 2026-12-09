#!/bin/sh

# Migration 00033 (the edge bar by default) did nothing on updates and new
# installs since 4.6.0-b2: it took .osdPanelTop_, which configs.pak ships,
# for a panel chosen by the user. Run once more with the fixed 00033, so
# the cards already past it get the edge bar. A choice made in Tweaks since
# b1 (.osdEdgeBar or .osdEdgeBar_) stays.

sh "$(dirname "$0")/00033_edge_bar_default.sh"
exit 0
