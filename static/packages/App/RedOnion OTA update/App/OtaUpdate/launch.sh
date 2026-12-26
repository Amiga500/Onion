#!/bin/sh
scriptdir=/mnt/SDCARD/.tmp_update/script

touch /tmp/stay_awake
# Mini Flip: no Wi-Fi noise from the speaker during the download (keymon's
# speaker_off.h; other models ignore it). It ends by itself with this script.
echo $$ > /tmp/speaker_off

cd $scriptdir
# New UI: the updater's questions, messages and download are drawn natively
# (prompt, progressUI); OTA_TERMINAL=1 runs it in the terminal as before.
if [ -z "$OTA_TERMINAL" ]; then
    OTA_NATIVE=1 sh $scriptdir/ota_update.sh
else
    st -q -e sh $scriptdir/ota_update.sh
fi
