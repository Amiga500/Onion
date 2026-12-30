#!/bin/sh
# Wi-Fi power save on the Wi-Fi interfaces present: wifi_power_save.sh on|off|auto
#
# Power save saves battery: idle with Wi-Fi connected, a Mini Plus drained
# 0.62 %/min instead of 0.75. It delays packets that arrive while the radio
# sleeps: a ping to an idle Mini Plus averaged 40 ms (peaks of 220 ms)
# against 3.5 ms (peak 15 ms) with it off, and file transfers stutter.
#
# auto: off while somebody is connected to a file-transfer service switched on
# in Tweaks > Network (FTP, SSH/SFTP, HTTP file server, Samba, Telnet): keymon
# looks every 15 s and keeps the flag net_service_in_use. On with nobody
# connected, once they are all off, or paused for a game ("Disable services in
# game"). Called by keymon when that changes, when Wi-Fi starts, when a
# service is toggled and when services start or stop around a game. Netplay
# turns it off while RetroArch runs, then auto.
# "Wi-Fi power save" turned off in Tweaks > Network (.wifiPowerSaveOff):
# auto is always off, for routers, netplay or weak signals that do badly
# with it.
sysdir=${sysdir:-/mnt/SDCARD/.tmp_update}
net=${WIFI_NET_DIR:-/sys/class/net}
services_paused=${SERVICES_PAUSED_FLAG:-/tmp/services_paused_in_game}
in_use=${SERVICE_USE_FLAG:-/tmp/net_service_in_use}

mode=$1
case "$mode" in
    on | off) ;;
    auto)
        mode=on
        if [ -f "$sysdir/config/.wifiPowerSaveOff" ]; then
            mode=off
        elif [ -f "$in_use" ] && [ ! -f "$services_paused" ]; then
            for service in ftp ssh http smbd telnet; do
                if [ -f "$sysdir/config/.${service}State" ]; then
                    mode=off
                    break
                fi
            done
        fi
        ;;
    *)
        echo "usage: $0 on|off|auto" >&2
        exit 2
        ;;
esac

# iw needs libnl (lib) and libatomic (lib/parasyte), whoever calls this.
export LD_LIBRARY_PATH="$sysdir/lib:$sysdir/lib/parasyte:${LD_LIBRARY_PATH:-/lib}"
# wlan0 is the station, wlan1 the Easy Netplay hotspot (hotspot_create.sh).
for dev in wlan0 wlan1; do
    [ -e "$net/$dev" ] && "$sysdir/bin/iw" dev "$dev" set power_save "$mode" 2> /dev/null
done
exit 0
