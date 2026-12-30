#!/bin/sh
sysdir=/mnt/SDCARD/.tmp_update
miyoodir=/mnt/SDCARD/miyoo
confdir=/mnt/SDCARD/.tmp_update/config
jsonfile="$confdir/.net_service_restart.json"
filebrowserbin=$sysdir/bin/filebrowser
filebrowserdb=$sysdir/config/filebrowser/filebrowser.db
netscript=/mnt/SDCARD/.tmp_update/script/network
export LD_LIBRARY_PATH="/lib:/config/lib:$miyoodir/lib:$sysdir/lib:$sysdir/lib/parasyte"
export PATH="$sysdir/bin:$PATH"
is_booting=0
[ -f /tmp/is_booting ] && is_booting=1

# add service flags here to be remembered when wifi change is detected
services="httpState ftpState smbdState sshState authsshState authftpState authhttpState syncthingState"

logfile=${0##*/}
logfile=${logfile%.sh}
. $sysdir/script/log.sh

main() {
    init_json
    set_tzid
    get_password
    case "$1" in
        check) # called by runtime.sh::check_networking
            check
            ;;
        ftp | telnet | http | ssh | smbd)
            service=$1
            case "$2" in
                toggle)
                    check_${service}state &
                    store_state & # if anything is toggled, store the state
                    # Tweaks sets the flag first: power save follows it
                    $netscript/wifi_power_save.sh auto &
                    ;;
                authed)
                    ${service}_authed &
                    store_state &
                    ;;
                *)
                    print_usage
                    ;;
            esac
            ;;
        syncthing) # no authed: the login is set in its web interface
            case "$2" in
                toggle)
                    # Turned on by hand: download again at once, even if
                    # the last try failed a moment ago.
                    export ST_RETRY_NOW=1
                    check_syncthingstate &
                    store_state &
                    ;;
                *)
                    print_usage
                    ;;
            esac
            ;;
        ntp | hotspot)
            service=$1
            case "$2" in
                toggle)
                    check_${service}state
                    ;;
                *)
                    echo "Usage: $0 {ntp|hotspot} toggle"
                    exit 1
                    ;;
            esac
            ;;
        disableall)
            disable_all_services
            ;;
        save) # Save the state before wifi goes down so we can quick restore on re-enabling
            store_state
            ;;
        restore) # Restore the net service state after restarting
            restore_state
            ;;
        full_reset) # Do a full reset of the json file
            full_reset
            ;;
        *)
            print_usage
            ;;
    esac
}

# Standard check from runtime for startup.
check() {
    log "Network Checker: Update networking"

    # Read the Wi-Fi setting once for this run. Nothing below changes it in
    # system.json, and every wifi_enabled/wifi_disabled call used to start a
    # jsonval process (8-10 per run, after every game when a service is on).
    # The background service checks inherit the value.
    WIFI_STATE_CACHED=$($sysdir/bin/jsonval wifi)
    local force_wifi_on_startup=0
    if [ -f /customer/app/axp_test ] && [ -f $sysdir/config/.ntpForce ]; then
        force_wifi_on_startup=1
    fi
    local has_wifi=0
    if wifi_enabled; then
        has_wifi=1
    fi

    # At boot, the network only holds the boot when "Wait for sync on
    # startup" (ntpWait) applies: Wi-Fi enabled, or Wi-Fi forced on for the
    # sync. Otherwise Wi-Fi, services and time sync run in the background and
    # the boot continues to the menu (wifi_on alone waits a second or more for
    # the chip). Measured on device: boot_network 3.34 s of a 5.51 s boot.
    local wait_for_network=0
    if flag_enabled ntpWait && { [ "$has_wifi" -eq 1 ] || [ "$force_wifi_on_startup" -eq 1 ]; }; then
        wait_for_network=1
    fi

    if [ "$is_booting" -eq 1 ] && [ "$wait_for_network" -eq 0 ]; then
        if [ -f "$sysdir/.updateAvailable" ]; then
            bootScreen Boot "Update available!"
            sleep 1
        fi
        if [ "$force_wifi_on_startup" -eq 1 ] && [ "$has_wifi" -eq 0 ]; then
            # "Enable Wi-Fi temporarily" with Wi-Fi off: used to turn Wi-Fi on
            # and straight off again at boot without syncing (sync only ran
            # with ntpWait), costing ~3.4 s for nothing.
            log "Network Checker: boot bring-up continues in the background (temporary Wi-Fi for the time sync)"
            check_boot_temporary_wifi &
        else
            log "Network Checker: boot bring-up continues in the background"
            check_boot_background "$has_wifi" &
        fi
        return
    fi

    if [ "$is_booting" -eq 1 ]; then
        log "Network Checker: boot waits for the network (ntpWait=$(flag_enabled ntpWait && echo 1 || echo 0), forced Wi-Fi=$force_wifi_on_startup, Wi-Fi=$has_wifi)"
    fi

    check_wifi
    start_services_outside_game &

    if [ "$is_booting" -eq 1 ]; then
        if [ "$has_wifi" -eq 0 ]; then
            if [ "$force_wifi_on_startup" -eq 1 ]; then
                bootScreen Boot "Turning on Wi-Fi..."
                wifi_on
                has_wifi=1
            fi
        else
            bootScreen Boot "Waiting for network..."
        fi
    fi

    if [ "$has_wifi" -eq 1 ] && flag_enabled ntpWait && [ $is_booting -eq 1 ]; then
        bootScreen Boot "Syncing time..."
        check_ntpstate && bootScreen Boot "Time synced: $(date +"%H:%M")" || bootScreen Boot "Time sync failed"
        sleep 1
    elif wifi_enabled; then
        check_ntpstate &
    fi

    if [ -f "$sysdir/.updateAvailable" ] && [ $is_booting -eq 1 ]; then
        bootScreen Boot "Update available!"
        sleep 1
    elif [ "$has_wifi" -eq 1 ] && [ ! -f /tmp/update_checked ]; then
        touch /tmp/update_checked
        $sysdir/script/ota_update.sh check &
    fi

    if [ "$is_booting" -eq 1 ] && [ "$force_wifi_on_startup" -eq 1 ] && wifi_disabled; then
        bootScreen Boot "Turning off Wi-Fi..."
        wifi_off
    fi
}

# Function to help disable and kill off all processes
disable_all_services() {
    disable_flag sshState
    disable_flag authsshState
    disable_flag telnetState
    disable_flag ftpState
    disable_flag authftpState
    disable_flag httpState
    disable_flag authhttpState
    disable_flag smbdState
    disable_flag syncthingState

    for process in dropbear bftpd filebrowser telnetd hostapd dnsmasq smbd; do
        if is_running $process; then
            killall -9 $process
        fi
    done
    $netscript/syncthing.sh stop

    $netscript/wifi_power_save.sh auto
}

# runtime.sh::launch_game creates this flag when it kills the network
# services for a game ("Disable services in game"), and removes it when the
# game exits.
services_paused_flag=/tmp/services_paused_in_game

# Service start, run in the background. Nothing waits for it, so a game
# may be launched (and its launch may already have killed the services)
# while it runs: at boot (a game resumed at boot), and after a Wi-Fi or
# service change followed straight away by a game. Skip them while that
# game runs: launch_game_postprocess marks the network as changed and they
# start once it exits. The second check closes the window where the game
# starts while the services are being started.
start_services_outside_game() {
    if [ -f "$services_paused_flag" ]; then
        log "Network Checker: services start after the running game"
        return
    fi

    check_ftpstate &
    check_sshstate &
    check_telnetstate &
    check_httpstate &
    check_smbdstate &
    check_syncthingstate &
    wait

    if [ -f "$services_paused_flag" ]; then
        log "Network Checker: a game started meanwhile, stopping services"
        killall -9 dropbear bftpd filebrowser telnetd smbd 2> /dev/null
        $netscript/syncthing.sh stop
    fi

    # Off while somebody is connected to one, on if a game paused them
    $netscript/wifi_power_save.sh auto
}

# Core function
# Boot-time network bring-up, run in the background by check(). Same steps
# and order as the synchronous path, without the boot-screen messages (the
# menu may already be on screen).
check_boot_background() {
    local has_wifi=$1
    NTP_MAX_WAIT_IP=30

    check_wifi
    start_services_outside_game &

    if wifi_enabled; then
        check_ntpstate &
    fi

    if [ "$has_wifi" -eq 1 ] && [ ! -f "$sysdir/.updateAvailable" ] && [ ! -f /tmp/update_checked ]; then
        touch /tmp/update_checked
        $sysdir/script/ota_update.sh check &
    fi
}

# "Enable Wi-Fi temporarily" with Wi-Fi off, run in the background at boot:
# turn Wi-Fi on, sync the time, check for updates, turn Wi-Fi off again.
check_boot_temporary_wifi() {
    NTP_MAX_WAIT_IP=30

    check_wifi
    start_services_outside_game &

    wifi_on
    check_ntpstate

    if [ ! -f "$sysdir/.updateAvailable" ] && [ ! -f /tmp/update_checked ]; then
        touch /tmp/update_checked
        $sysdir/script/ota_update.sh check
    fi

    # Re-read the setting: the user may have enabled Wi-Fi meanwhile.
    WIFI_STATE_CACHED=""
    if wifi_disabled; then
        wifi_off
    fi
}

check_wifi() {
    # Fixes lockups entering some apps after enabling wifi (because wpa_supp/udhcpc are preloaded with libpadsp.so)
    libpadspblocker &

    if is_running hostapd; then
        return
    else
        if wifi_enabled; then
            # wifi_powered_early: runtime.sh gave the chip its power, no more
            if ! ifconfig wlan0 >> /dev/null 2>&1 || [ -f /tmp/restart_wifi ] || [ -f /tmp/wifi_powered_early ]; then
                wifi_powered=0
                [ ! -f /tmp/wifi_powered_early ] || wifi_powered=1
                rm -f /tmp/wifi_powered_early
                restore_state
                if [ -f /tmp/restart_wifi ]; then
                    pkill -9 wpa_supplicant
                    pkill -9 udhcpc
                    rm /tmp/restart_wifi
                fi
                wifi_on
            fi
        else
            if [ ! -f "/tmp/dont_restart_wifi" ]; then
                store_state
                wifi_off
            fi
        fi
    fi
}

# The chip is there about a second after its power (this was a wait of 2 s,
# whatever it did). False: not in 5 s.
wait_for_wifi_chip() {
    _wifi_wait=0
    while [ ! -e "${WIFI_NET_DIR:-/sys/class/net}/wlan0" ]; do
        [ $_wifi_wait -lt 50 ] || return 1
        usleep 100000
        _wifi_wait=$((_wifi_wait + 1))
    done
}

wifi_on() {
    log "Network Checker: Turning on Wi-Fi..."
    # Not a second time when it had its power early in the boot: that takes the
    # chip off USB and puts it back, and wpa_supplicant stays on the wlan0 that
    # goes away ("Unknown" in Settings, no Wi-Fi until Off and On)
    if [ "$wifi_powered" != 1 ] || ! wait_for_wifi_chip; then
        /customer/app/axp_test wifion
        wait_for_wifi_chip
    fi
    wifi_powered=0
    ifconfig wlan0 up
    $miyoodir/app/wpa_supplicant -B -D nl80211 -iwlan0 -c /appconfigs/wpa_supplicant.conf
    # Asked for before the network is joined: every second, as Open MainUI does,
    # and not every 3 s, then after 20 s more when joining took over 9 s
    _dhcp_often=""
    udhcpc --help 2>&1 | grep -q -- '-A' && _dhcp_often="-T 1 -t 10 -A 3"
    udhcpc -i wlan0 -s /etc/init.d/udhcpc.script $_dhcp_often &
    # Power save on, the driver's own default: Onion set it off here, which
    # kept the radio awake while idle. On a Mini Plus idling in the menu with
    # Wi-Fi connected that drained the battery about 20% faster (0.75 vs
    # 0.62 %/min) and made the device warm. Onion's stock MainUI restarts
    # Wi-Fi and so ran with power save on; Open MainUI keeps this Wi-Fi.
    # Off while a file-transfer service is on: with it, FTP transfers
    # stuttered and new files took a minute to show on the phone.
    $netscript/wifi_power_save.sh auto
}

wifi_off() {
    log "Network Checker: Turning off Wi-Fi..."
    pkill -9 wpa_supplicant
    pkill -9 udhcpc
    /customer/app/axp_test wifioff
}

# Without Wi-Fi the service checkers below stop the service but keep its
# toggle, as in Onion (whose disable_flag never matched a file): the
# service starts again by itself when Wi-Fi comes back. Nothing restores
# toggles switched off here (restore_state cannot parse store_state's
# one-line JSON), so switching them off lost them for good.

# Starts the samba daemon if the toggle is set to on
check_smbdstate() {
    if flag_enabled smbdState; then
        if is_running smbd; then
            if wifi_disabled; then
                log "Samba: Wifi is turned off, stopping smbd (toggle kept)"
                killall -9 smbd
            fi
        else
            if wifi_enabled; then
                # (no global sync here: files are already visible to the service
                # through the page cache; services restart after every game)

                mkdir -p \
                    /var/lib/samba \
                    /var/run/samba/ncalrpc \
                    /var/private \
                    /var/log/

                $netscript/start_smbd.sh $PASS &
                log "Samba: Starting smbd.."
            fi
        fi
    else
        if is_running smbd; then
            killall -9 smbd
            log "Samba: Killed"
        fi
    fi
}

smbd_authed() {
    if flag_enabled smbdState; then
        update_smbconf
        if is_running smbd; then
            killall -9 smbd
        fi
        $netscript/start_smbd.sh $PASS &
    fi
}

# Starts bftpd if the toggle is set to on
check_ftpstate() {
    if flag_enabled ftpState; then
        if is_running bftpd; then
            if wifi_disabled; then
                log "FTP: Wifi is turned off, stopping FTP (toggle kept)"
                killall -9 bftpd
            fi
        else
            if wifi_enabled; then
                log "FTP: Starting bftpd"
                # (no global sync here: files are already visible to the service
                # through the page cache; services restart after every game)
                if flag_enabled authftpState; then
                    ftp_authed
                else
                    bftpd -d -c /mnt/SDCARD/.tmp_update/config/bftpd.conf
                    log "FTP: Starting bftpd without auth"
                fi
            fi
        fi
    else
        if is_running bftpd; then
            killall -9 bftpd
            log "FTP: Killed"
        fi
    fi
}

# Called by above function on boot or when auth state is toggled in tweaks
ftp_authed() {
    if flag_enabled ftpState; then
        if is_running_exact "bftpd -d -c /mnt/SDCARD/.tmp_update/config/bftpd.conf" || flag_enabled authftpState; then
            killall -9 bftpd
            bftpd -d -c /mnt/SDCARD/.tmp_update/config/bftpdauth.conf
            log "FTP: Starting bftpd with auth"
        else
            killall -9 bftpd
            bftpd -d -c /mnt/SDCARD/.tmp_update/config/bftpd.conf
        fi
    fi
}

# dropbear's errors at its start, for ssh_check_started
dropbear_errfile=/tmp/dropbear.err

# SSH was found off after a reboot with its toggle on, cause not known yet
# (17/12/2026): a second after the start, whether dropbear still runs, and
# its error if it stopped. clear_logs keeps the log as
# update_networking.prev.log for the next boot.
ssh_check_started() {
    sleep 1
    if is_running dropbear; then
        log "SSH: dropbear running (pid $(pidof dropbear))"
    else
        log "SSH: dropbear not running 1 s after its start: $(tr '\n' ' ' < "$dropbear_errfile" 2> /dev/null | cut -c1-300)"
    fi
}

# Starts dropbear if the toggle is set to on
check_sshstate() {
    if flag_enabled sshState; then
        if is_running dropbear; then
            if wifi_disabled; then
                log "SSH: Wifi is turned off, stopping dropbear (toggle kept)"
                killall -9 dropbear
            else
                log "SSH: dropbear already running (pid $(pidof dropbear))"
            fi
        else
            if wifi_enabled; then
                # Global sync only when the key folder is actually created
                # (this runs after every game while SSH is enabled).
                if [ ! -d $sysdir/etc/dropbear ]; then
                    mkdir -p $sysdir/etc/dropbear
                    sync
                fi
                if flag_enabled authsshState; then
                    ssh_authed
                else
                    log "SSH: Starting dropbear without auth"
                    dropbear -R -B 2> "$dropbear_errfile"
                fi
                ssh_check_started
            else
                log "SSH: Wi-Fi is off, dropbear not started"
            fi
        fi
    else
        if is_running dropbear; then
            killall -9 dropbear
            log "SSH: Killed"
        fi
    fi
}

# Called by above function on boot or when auth state is toggled in tweaks
ssh_authed() {
    if flag_enabled sshState; then
        if is_running_exact "dropbear -R -B" || flag_enabled authsshState; then
            killall -9 dropbear
            log "SSH: Starting dropbear with auth"
            dropbear -R 2> "$dropbear_errfile"
        else
            log "SSH: Starting dropbear without auth"
            killall -9 dropbear
            dropbear -R -B 2> "$dropbear_errfile"
        fi
    fi
}

# Starts telnet if the toggle is set to on
# Telnet is generally already running when you boot your MMP. This will kill the firmware version and launch a passworded version if auth is turned on, if auth is off it will launch a version with env vars set
check_telnetstate() {
    if is_running_exact "telnetd -l sh"; then
        pkill -9 -f "telnetd -l sh"
        log "Telnet: Killing firmware telnetd process"
        sleep 1 # Wait for the process to die
    fi

    if flag_enabled telnetState; then
        if is_running telnetd; then
            if wifi_disabled; then
                log "Telnet: Wifi is turned off, stopping Telnet (toggle kept)"
                killall -9 telnetd
            fi
        else
            if wifi_enabled; then
                # (no global sync here: files are already visible to the service
                # through the page cache; services restart after every game)
                log "Telnet: Starting telnet"
                telnetd -l $netscript/telnetenv.sh
            fi
        fi
    else
        if is_running telnetd; then
            killall -9 telnetd
            log "Telnet: Killed"
        fi
    fi
}

# Starts Filebrowser if the toggle in tweaks is set on
check_httpstate() {
    if flag_enabled httpState && [ -f $filebrowserbin ]; then
        if is_running_exact "$filebrowserbin -p 80 -a 0.0.0.0 -r /mnt/SDCARD -d $filebrowserdb"; then
            if wifi_disabled; then
                log "Filebrowser(HTTP server): Wifi is turned off, stopping HTTP FS (toggle kept)"
                pkill -9 filebrowser
            fi
        else
            # Checks if the toggle for WIFI is turned on.
            if wifi_enabled; then
                # Check if authhttpState is enabled/set to json, if not set noauth
                # (no global sync here: files are already visible to the service
                # through the page cache; services restart after every game)
                if flag_enabled authhttpState; then
                    http_authed
                else
                    $filebrowserbin -p 80 -a 0.0.0.0 -r /mnt/SDCARD -d $filebrowserdb >> /dev/null 2>&1 &
                    log "Filebrowser(HTTP server): Starting filebrowser listening on 0.0.0.0"
                fi
            fi
        fi
    else
        if is_running filebrowser; then
            killall -9 filebrowser
        fi
    fi
}

# Syncthing (script/network/syncthing.sh). The first start downloads the
# program, which can take a minute: Tweaks runs this toggle in the
# background. Without Wi-Fi it stops and keeps the toggle, like the others.
# This runs after every game: with Syncthing off and not running it only
# reads /proc, without starting syncthing.sh.
check_syncthingstate() {
    if flag_enabled syncthingState && wifi_enabled; then
        $netscript/syncthing.sh start
        return
    fi
    lowest_pid_named syncthing
    if [ -n "$found_pid" ]; then
        if flag_enabled syncthingState; then
            log "Syncthing: Wifi is turned off, stopping Syncthing (toggle kept)"
        fi
        $netscript/syncthing.sh stop
    fi
}

# Called by above function on boot or when auth state is toggled in tweaks
http_authed() {
    if flag_enabled httpState; then
        if flag_enabled authhttpState; then
            killall -9 filebrowser
            $filebrowserbin config set --auth.method=json -d $filebrowserdb 2>&1 > /dev/null
        else
            if [ "$(is_noauth_enabled)" -eq 0 ]; then
                killall -9 filebrowser
                $filebrowserbin config set --auth.method=noauth -d $filebrowserdb 2>&1 > /dev/null
            fi
        fi
        $filebrowserbin -p 80 -a 0.0.0.0 -r /mnt/SDCARD -d $filebrowserdb 2>&1 > /dev/null &
    fi
}

# Starts the hotspot based on the results of check_hotspotstate, called twice saves repeating
# We have to sleep a bit or sometimes supllicant starts before we can get the hotspot logo
# Starts AP and DHCP

start_hotspot() {
    ifconfig wlan1 up >> /dev/null 2>&1
    ifconfig wlan0 down >> /dev/null 2>&1

    sleep 1
    # IP setup
    hotspot0addr=$(grep -E '^dhcp-range=' "$sysdir/config/dnsmasq.conf" | cut -d',' -f1 | cut -d'=' -f2)
    hotspot0addr=$(echo $hotspot0addr | awk -F'.' -v OFS='.' '{$NF-=1; print}')
    gateway0addr=$(grep -E '^dhcp-option=3' $sysdir/config/dnsmasq.conf | awk -F, '{print $2}')
    subnetmask=$(grep -E '^dhcp-range=.*,[0-9]+\.[0-9]+\.[0-9]+\.[0-9]+,' "$sysdir/config/dnsmasq.conf" | cut -d',' -f3)

    # Set IP route / If details
    ifconfig wlan1 $hotspot0addr netmask $subnetmask >> /dev/null 2>&1

    # Start
    $sysdir/bin/dnsmasq --conf-file=$sysdir/config/dnsmasq.conf -u root &
    $sysdir/bin/hostapd -i wlan1 $sysdir/config/hostapd.conf >> /dev/null 2>&1 &

    ip route add default via $gateway0addr

    if is_running hostapd; then
        log "Hotspot: Started with IP of: $hotspot0addr, subnet of: $subnetmask"
    else
        log "Hotspot: Failed to start, please try turning off/on. If this doesn't resolve the issue reboot your device."
        disable_flag hotspotState
    fi

}

# Starts personal hotspot if toggle is set to on
# Calls start_hotspot from above
# IF toggle is disabled, shuts down hotspot and bounces wifi.
check_hotspotstate() {
    sync
    if [ ! -f $sysdir/config/.hotspotState ]; then
        if is_running hostapd; then
            log "Hotspot: Killed"
            pkill -9 hostapd
            pkill -9 dnsmasq
            ifconfig wlan0 up
            ifconfig wlan1 down
            killall -9 udhcpc
            udhcpc -i wlan0 -s /etc/init.d/udhcpc.script &
            check_wifi
        else
            return
        fi
    else
        if is_running hostapd; then
            if wifi_disabled; then
                log "Hotspot: Wifi is turned off, disabling the toggle for hotspot and killing the process"
                rm $sysdir/config/.hotspotState
                pkill -9 hostapd
                pkill -9 dnsmasq
            fi
        else
            start_hotspot &
        fi
    fi
}

# This is the fallback!
# We need to check if NTP is enabled and then check the state of tzselect in /.tmp_update/config/tzselect, based on the value we'll pass the TZ via the env var to ntpd and get the time (has to be POSIX)
# This will work but it will not export the TZ var across all opens shells so you may find the hwclock (and clock app, retroarch time etc) are correct but terminal time is not.

check_ntpstate() {
    ret_val=0
    if flag_enabled ntpState && [ ! -f "$sysdir/config/.hotspotState" ]; then
        set_tzid
        [ -f /tmp/ntp_synced ] && return 0

        if [ -f /tmp/ntp_failed ]; then
            # only run once on boot, but don't prevent more checks later on state_change
            # effectively only running every second time this is called while off network
            rm /tmp/ntp_failed
            return 1
        fi

        attempts=0
        # 10 s when something waits for it; the background boot paths allow
        # more (NTP_MAX_WAIT_IP) since a slow DHCP no longer delays anything.
        max_wait_ip=${NTP_MAX_WAIT_IP:-10}
        max_attempts=3
        ret_val=1
        got_ip=0
        # wait for an ip address from dhcp before we start
        while true; do
            ip=$(ifconfig wlan0 | grep 'inet addr:' | cut -d: -f2 | cut -d' ' -f1)
            if [ -z "$ip" ]; then
                attempts=$((attempts + 1))
                log "NTPwait: Waiting for IP address since $attempts seconds"
                if [ $attempts -ge $max_wait_ip ]; then
                    log "NTPwait: Could not aquire an IP address"
                    ret_val=1
                    got_ip=0
                    break
                fi
            else
                log "NTPwait: IP address aquired: $ip"
                got_ip=1
                break
            fi
            sleep 1
        done
        attempts=0
        if [ "$got_ip" -eq 1 ]; then
            while true; do
                log "NTPwait: get_time attempt $attempts"
                # The ping is only a quick "is the network up yet". Some routers
                # (a 5G home router in testing; the phone hotspot worked) drop
                # ping, or worldtimeapi.org is down, while timeapi.io and NTP
                # work: then get_time was never tried and the sync always failed.
                # The last attempt tries it anyway (curl and ntpdate time out).
                if ping -q -c 1 -W 1 worldtimeapi.org > /dev/null 2>&1 ||
                    [ $((attempts + 1)) -ge $max_attempts ]; then
                    if get_time; then
                        ret_val=0
                        break
                    fi
                else
                    log "NTPwait: Can't reach network."
                fi
                attempts=$((attempts + 1))
                if [ $attempts -eq $max_attempts ]; then
                    log "NTPwait: Ran out of time before we could sync, stopping."
                    ret_val=1
                    touch /tmp/ntp_failed
                    break
                fi
                sleep 1
            done
        fi
    fi
    return "$ret_val"
}

get_time() { # handles 2 types of network time, instant from an API or longer from an NTP server, if the instant API checks fails it will fallback to the longer ntp
    log "NTP: started time update"

    # The time zone is only rewritten when a lookup really returned an offset.
    # A failed lookup used to produce "UTC" and silently replace the user's
    # time zone (seen on device: local time shifted by the zone's offset).
    utc_offset=""
    response=$(curl -s -m 3 http://worldtimeapi.org/api/ip.txt)
    utc_datetime=$(echo "$response" | grep -o 'utc_datetime: [^.]*' | cut -d ' ' -f2 | sed "s/T/ /")
    if ! flag_enabled "manual_tz"; then
        _wt_offset=$(echo "$response" | grep -o 'utc_offset: [^.]*' | cut -d ' ' -f2)
        [ -n "$_wt_offset" ] && utc_offset="UTC$_wt_offset"
    fi

    if [ -z "$utc_datetime" ]; then
        log "NTP: Failed to get time from worldtimeapi.org, trying timeapi.io"
        utc_datetime=$(curl -s -k -m 5 https://timeapi.io/api/Time/current/zone?timeZone=UTC | grep -o '"dateTime":"[^.]*' | cut -d '"' -f4 | sed 's/T/ /')
        if ! flag_enabled "manual_tz"; then
            ip_address=$(curl -s -k -m 5 https://api.ipify.org)
            utc_offset_seconds=""
            [ -n "$ip_address" ] &&
                utc_offset_seconds=$(curl -s -k -m 5 https://timeapi.io/api/TimeZone/ip?ipAddress=$ip_address | jq '.currentUtcOffset.seconds')
            case "$utc_offset_seconds" in
                "" | null | -| *[!0-9-]* | ?*-*)
                    log "NTP: Time zone lookup failed, keeping the current time zone"
                    ;;
                *)
                    utc_offset="$(convert_seconds_to_utc_offset $utc_offset_seconds)"
                    ;;
            esac
        fi
    fi

    if [ -n "$utc_datetime" ]; then
        playActivity stop_all

        if [ -n "$utc_offset" ]; then
            store_tz "$(echo "$utc_offset" | sed 's/\+/_/;s/-/+/;s/_/-/')"
        fi

        if date -u -s "$utc_datetime" > /dev/null 2>&1; then
            # In UTC (-u), as the Clock app stores it: TZ is exported here,
            # and without -u BusyBox's hwclock stored the local time, which
            # the next boot without a sync (Mini Plus, Flip) took as UTC:
            # the clock was off by the time zone.
            hwclock -w -u
            log "NTP: Time successfully aquired using API"
            touch /tmp/ntp_synced
            play_activity_resume
            return 0
        fi

        play_activity_resume
    fi

    log "NTP: Failed to get time via timeapi.io as well, falling back to NTP."
    rm $sysdir/config/.tz_sync 2> /dev/null

    # Close open play sessions around the clock change, like the API path
    # above: a session started at the old time and closed at the new one
    # would otherwise last decades (e.g. from 1970 on first sync).
    playActivity stop_all
    ntpdate -t 3 -u time.google.com
    ntp_ret=$?
    play_activity_resume
    if [ $ntp_ret -eq 0 ]; then
        # Into the RTC too (it was left as it was: the next restart went
        # back to its old time)
        hwclock -w -u
        log "NTP: Time successfully aquired using NTP"
        # Mark the sync as done, like the API path: without it every later
        # network check (after each game) synced again.
        touch /tmp/ntp_synced
        return 0
    fi

    log "NTP: Failed to synchronize time using NTPdate, both methods have failed."
    return 1
}

# Utility functions

# create/pop the json file for remembering states
init_json() {
    if [ ! -f "$jsonfile" ]; then
        echo '{}' > "$jsonfile"
    fi

    if [ ! -s "$jsonfile" ]; then
        echo '{}' > "$jsonfile"
    fi
}

# Lowest pid whose process name (/proc/<pid>/comm) is exactly $1, in
# found_pid (empty if none). Shell builtins only: the firmware's BusyBox
# 1.20 pgrep -x never matches anything.
lowest_pid_named() {
    found_pid=
    for _pd in "${proc_dir:-/proc}"/[0-9]*; do
        read -r _pc < "$_pd/comm" 2> /dev/null || continue
        [ "$_pc" = "$1" ] || continue
        _pp=${_pd##*/}
        if [ -z "$found_pid" ] || [ "$_pp" -lt "$found_pid" ]; then
            found_pid=$_pp
        fi
    done
}

# unhook libpadsp.so on the wifi servs
libpadspblocker() {
    # Lowest pid of each daemon by exact process name, without the two
    # ps|grep|awk pipelines (six processes) run on every check. The
    # pipelines also matched any command line containing the name, such as
    # udhcpc.script run by a lease event.
    lowest_pid_named wpa_supplicant
    wpa_pid=$found_pid
    lowest_pid_named udhcpc
    udhcpc_pid=$found_pid
    if [ -n "$wpa_pid" ] && [ -n "$udhcpc_pid" ]; then
        if grep -q "libpadsp.so" /proc/$wpa_pid/maps || grep -q "libpadsp.so" /proc/$udhcpc_pid/maps; then
            echo "Network Checker: $wpa_pid(WPA) and $udhcpc_pid(UDHCPC) found preloaded with libpadsp.so"
            unset LD_PRELOAD
            killall -9 wpa_supplicant
            killall -9 udhcpc
            $miyoodir/app/wpa_supplicant -B -D nl80211 -iwlan0 -c /appconfigs/wpa_supplicant.conf &
            udhcpc -i wlan0 -s /etc/init.d/udhcpc.script &
            echo "Network Checker: Removing libpadsp.so preload on wpa_supp/udhcpc"
        fi
    fi
}

# Store the network service state currently
store_state() {
    service_key="{"
    first_item=true

    for service in $services; do
        if [ "$first_item" = true ]; then
            first_item=false
        else
            service_key="$service_key,"
        fi

        if [ -f "$sysdir/config/.$service" ]; then
            service_key="$service_key \"$service\": \"1\""
        else
            service_key="$service_key \"$service\": \"0\""
        fi
    done

    service_key="$service_key }"
    echo "$service_key" > "$jsonfile"
}

# Restore the network service state, don't use jq it's too slow and holds the UI thread until it returns
# (you can't background this, you'll miss the checks for net servs as the flags won't be set)
restore_state() {
    [ ! -f "$jsonfile" ] && return
    log "Network Checker: Restoring state from $jsonfile"

    grep -E '"(httpState|ftpState|smbdState|sshState|authsshState|authftpState|authhttpState|syncthingState)":\s*"[01]"' "$jsonfile" | while IFS=":" read -r key value; do
        key=$(echo "$key" | tr -d ' "{}')
        value=$(echo "$value" | tr -d ' ",')

        if echo "$services" | grep -wq "$key"; then
            if [ "$value" = "1" ]; then
                enable_flag "$key"
            elif [ "$value" = "0" ]; then
                disable_flag "$key"
            fi
        fi
    done
}

full_reset() {
    for service in $services; do
        disable_flag "$service"
    done
    rm -f "$jsonfile"
}

convert_seconds_to_utc_offset() {
    seconds=$(($1))
    if [ $seconds -ne 0 ]; then
        # The minutes as they are: 45 in Nepal, Eucla and Chatham (they
        # were always 30)
        printf "UTC%s%02d:%02d" \
            $([[ $seconds -lt 0 ]] && echo -n "-" || echo -n "+") \
            $(($(abs $seconds) / 3600)) \
            $(($(abs $seconds) % 3600 / 60))
    else
        echo -n "UTC"
    fi
}

abs() {
    [[ $(($@)) -lt 0 ]] && echo "$((($@) * -1))" || echo "$(($@))"
}

# Save the time zone found by the time sync (TZ format, sign inverted) to
# config/.tz and config/.tz_sync, and apply it. Every API time sync (each
# boot, each time Wi-Fi comes on) rewrote both files on the SD card and ran
# a global sync, although the zone rarely changes: skip that when both
# files already hold it.
store_tz() {
    read_file_to _st_old "$sysdir/config/.tz"
    read_file_to _st_sync "$sysdir/config/.tz_sync"
    if [ "$_st_old" = "$1" ] && [ "$_st_sync" = "$1" ] && [ -f "$sysdir/config/.tz_sync" ]; then
        return 0
    fi
    echo "$1" > $sysdir/config/.tz
    cp $sysdir/config/.tz $sysdir/config/.tz_sync
    sync
    set_tzid
}

set_tzid() {
    read_file_to TZ "$sysdir/config/.tz"
    export TZ
}

# `read_file_to var file`: var=$(cat file) with shell builtins (same as in
# runtime.sh). set_tzid and get_password run on every invocation of this
# script, which runs after every game while a network service is enabled.
read_file_to() {
    _rft_val=""
    _rft_nl=""
    if [ -r "$2" ]; then
        while IFS= read -r _rft_line || [ -n "$_rft_line" ]; do
            _rft_val="$_rft_val$_rft_nl$_rft_line"
            _rft_nl="
"
        done < "$2"
    fi
    while :; do
        case "$_rft_val" in
            *"
") _rft_val=${_rft_val%?} ;;
            *) break ;;
        esac
    done
    eval "$1=\$_rft_val"
}

is_noauth_enabled() { # Used to check authMethod val for HTTPFS
    DB_PATH="$filebrowserdb"
    OUTPUT=$(cat $DB_PATH)

    if echo $OUTPUT | grep -q '"authMethod":"noauth"'; then
        echo 1
    else
        echo 0
    fi
}

print_usage() {
    echo "Usage: $0 {check|ftp|telnet|http|ssh|smbd|syncthing|disableall|save|restore|full_reset} [toggle|authed]"
    echo "       - For {ftp|telnet|http|ssh|smbd}, [toggle|authed] can be specified; syncthing takes toggle."
    echo "       - Commands {ntp|hotspot} only accept 'toggle'."
    echo "       - Commands {save|restore|full_reset} do not require additional args."
    echo "e.g:"
    echo "ftp toggle       - Will toggle the current FTP state"
    exit 1
}

wifi_enabled() {
    if [ -n "$WIFI_STATE_CACHED" ]; then
        [ "$WIFI_STATE_CACHED" -eq 1 ] 2> /dev/null
    else
        [ $($sysdir/bin/jsonval wifi) -eq 1 ]
    fi
}

wifi_disabled() {
    if [ -n "$WIFI_STATE_CACHED" ]; then
        [ "$WIFI_STATE_CACHED" -eq 0 ] 2> /dev/null
    else
        [ $($sysdir/bin/jsonval wifi) -eq 0 ]
    fi
}

flag_enabled() {
    flag="$1"
    [ -f "$sysdir/config/.$flag" ]
}

enable_flag() {
    flag="$1"
    touch "$sysdir/config/.$flag"
}

# Turn a service flag off the way Tweaks does: .<flag> becomes .<flag>_
# (the "explicitly off" marker). "$flag_" used to expand the unset variable
# flag_, so the move failed and the flag was never cleared: services came
# back after every game / Wi-Fi change.
disable_flag() {
    flag="$1"
    if [ -f "$sysdir/config/.$flag" ]; then
        mv -f "$sysdir/config/.$flag" "$sysdir/config/.${flag}_"
    fi
}

# Play Activity around the clock change. While the GameSwitcher is in front
# of a paused game, its own "playActivity stop_all" has closed the session
# and its "resume" opens it again when the game goes on: a resume here would
# count the time spent in the GameSwitcher as play.
play_activity_resume() {
    if [ -f "$sysdir/.runGameSwitcher" ]; then
        lowest_pid_named gameSwitcher
        [ -n "$found_pid" ] && return 0
    fi
    playActivity resume
}

is_running() {
    process_name="$1"
    pgrep "$process_name" > /dev/null
}

is_running_exact() {
    process_name="$1"
    pgrep -f "$process_name" > /dev/null
}

get_password() {
    # Get password from file for use with network services authentication
    read_file_to PASS "$sysdir/config/.password.txt"
}

if [ -f $sysdir/config/.logging ]; then
    main "$@"
else
    main "$@" 2>&1 > /dev/null
fi
