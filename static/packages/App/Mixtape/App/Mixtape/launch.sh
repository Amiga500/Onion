#!/bin/sh
# Mixtape — community port deck for OnionOS
appdir=/mnt/SDCARD/App/Mixtape
cd "$appdir" || exit 1
mkdir -p data
log="$appdir/data/stdout.log"
if [ -f "$log" ] && [ "$(wc -c < "$log")" -gt 262144 ]; then mv "$log" "$log.1"; fi

export SSL_CERT_FILE="$appdir/cacert.pem"
export GODEBUG=tlsmlkem=0
touch /tmp/stay_awake            # don't auto-sleep in the middle of a download
# Mini Flip: no Wi-Fi noise from the speaker meanwhile (keymon's
# speaker_off.h; other models ignore it). It ends by itself with this script.
echo $$ > /tmp/speaker_off

# Mixtape leaves data/.restart behind after updating itself, so run it again.
while :; do
    rm -f "$appdir/data/.restart"
    "$appdir/mixtape" >> "$log" 2>&1
    sync
    [ -f "$appdir/data/.restart" ] || break
done

rm -f /tmp/stay_awake
sync
