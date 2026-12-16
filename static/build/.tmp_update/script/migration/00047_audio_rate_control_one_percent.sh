#!/bin/sh

# With V-Sync on, the Miyoo video driver waits for the panel (~59.7 Hz)
# while RetroArch counts 60 Hz: a gap of ~0.55%, just over the 0.5% that
# dynamic audio rate control corrects, and the sound popped after a few
# minutes of play (#365). 1% is the default now; an updated card keeps its
# retroarch.cfg, so the old default is moved here. A value chosen by the
# user stays.

RA_CFG=${RA_CFG:-/mnt/SDCARD/RetroArch/.retroarch/retroarch.cfg}

[ -f "$RA_CFG" ] || exit 0
grep -q '^audio_rate_control_delta = "0.005000"$' "$RA_CFG" || exit 0

sed 's/^audio_rate_control_delta = "0.005000"$/audio_rate_control_delta = "0.010000"/' \
    "$RA_CFG" > "$RA_CFG.tmp" && [ -s "$RA_CFG.tmp" ] && mv -f "$RA_CFG.tmp" "$RA_CFG"
rm -f "$RA_CFG.tmp"
sync
exit 0
