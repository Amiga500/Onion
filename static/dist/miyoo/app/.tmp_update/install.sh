#!/bin/sh
sysdir=$(
    cd -- "$(dirname "$0")" > /dev/null 2>&1
    pwd -P
)
miyoodir=/mnt/SDCARD/miyoo

CORE_PACKAGE_FILE="$sysdir/onion.pak"
RA_PACKAGE_FILE="/mnt/SDCARD/RetroArch/retroarch.pak"
RA_VERSION_FILE="/mnt/SDCARD/RetroArch/onion_ra_version.txt"
RA_PACKAGE_VERSION_FILE="/mnt/SDCARD/RetroArch/ra_package_version.txt"

export LD_LIBRARY_PATH="/lib:/config/lib:/customer/lib:$sysdir/lib"
export PATH="$sysdir/bin:$PATH"
unset LD_PRELOAD

# Reboot through the clean shutdown (bin/shutdown -r): it stops what uses the
# SD card (this script, its updater, batmon), turns swap off and unmounts the
# card before rebooting. A plain reboot right after writing the whole update
# left its FAT "dirty", so the SD card check notice showed after every update.
# Plain reboot when the script is missing (an installation that failed early).
#
# The shutdown saves /mnt/SDCARD/system.json as this console's settings
# (config/system/<serial>.json), which the boot puts back. During an
# installation that file is not them: the installer runs before the boot
# has put them back, so what its programs saved there (themeSwitcher) holds
# the defaults. Saved by the shutdown, they replaced the console's own:
# brightness, volume, menu sound and display colours reset by every update
# (4.5.1 beta 3). With the console's settings already saved, the card's copy
# is dropped first: the boot makes it again from them, as after a plain
# reboot.
#
# Only when the installation started without it (card_settings_live, below):
# an OTA update restarts with a plain reboot (ota_update.sh), which leaves
# the card's system.json in place, the console's live settings, newer than
# the saved ones from the last shutdown. Dropping it lost every change since
# then (brightness set to full before an OTA update came back lower).
# Nor after "Reinstall (reset settings)": the card's copy is then the
# defaults on purpose (run_installation), and the saved settings came back.
installer_reboot() {
    sync
    if [ -x /mnt/SDCARD/.tmp_update/bin/shutdown ]; then
        if installer_saved_settings_hold; then
            rm -f /mnt/SDCARD/system.json
            sync
        fi
        /mnt/SDCARD/.tmp_update/bin/shutdown -r
    fi
    reboot
}

# This console's own settings are the saved ones, not the card's system.json
installer_saved_settings_hold() {
    [ "${card_settings_live:-0}" -eq 0 ] && [ "${reset_configs:-0}" -eq 0 ] || return 1
    _serial=$(read_uuid 2> /dev/null)
    [ -n "$_serial" ] && [ -f "/mnt/SDCARD/.tmp_update/config/system/$_serial.json" ]
}

# The card turned read-only during the installation: the system does it at the
# first error it finds in the card's data (a faulty card). Nothing more can be
# written: .installed could not be made, and installUI waited for it for ever
# with the bar full (a new card, 4.6.2). installUI says it from this file in
# /tmp; no restart by itself, it would begin again on the same card.
installer_card_check() {
    grep -q '^[^ ]* /mnt/SDCARD [^ ]* ro[, ]' /proc/mounts || return 0
    installer_mark "The SD card is read-only: stopped"
    touch /tmp/.cardReadOnly
    pidof installUI > /dev/null || { cd $sysdir; installUI & }
    sleep 600
    installer_reboot
    sleep 10
    exit 1
}

# The backlight level for the installer screens: the console's brightness
# (0-10), as the boot sets it (runtime.sh: 3 * exp(0.350656 * b), rounded).
# A fixed 80 (about 9.5) was used: an update showed at nearly full brightness
# on a console set to 3, until the next boot (robcodedev, 4.5.1 new UI).
#
# Where the brightness is at this point: an update runs at the start of the
# boot (runtime.sh check_installer), before the settings are put back. After
# a shutdown, the card's system.json was moved to this console's saved
# settings (config/system/<serial>.json) and the /appconfigs/system.json
# link removed. After a plain reboot (an OTA update, a crash) both are still
# there, and the card's file is the newest. So, in order:
# 1. the card's system.json, there only without a clean shutdown: the live
#    settings (the saved ones are from the shutdown before);
# 2. config/system/<serial>.json, the serial from /tmp/deviceSN (written by
#    runtime.sh just before check_installer; read_uuid itself is gone with
#    the old system files);
# 3. /appconfigs/system.json: the stock firmware's own file on a first
#    installation;
# 4. the only saved settings file, when the card has been used in one
#    console only;
# then 80.
INSTALLER_SN_FILE=${INSTALLER_SN_FILE:-/tmp/deviceSN}
INSTALLER_SETTINGS_DIR=${INSTALLER_SETTINGS_DIR:-/mnt/SDCARD/.tmp_update/config/system}
INSTALLER_CARD_JSON=${INSTALLER_CARD_JSON:-/mnt/SDCARD/system.json}
INSTALLER_STOCK_JSON=${INSTALLER_STOCK_JSON:-/appconfigs/system.json}

# The card's system.json when the installation starts: there only when the
# console was not shut down cleanly (an OTA update reboots plainly), and
# then the live settings (installer_reboot keeps them).
card_settings_live=0
[ -f "$INSTALLER_CARD_JSON" ] && card_settings_live=1

# The console's serial, as read_uuid gives it (the name of its saved
# settings): /tmp/deviceSN, written by runtime.sh before check_installer.
# An update copied onto the card from the release zip replaces runtime.sh
# with the stub in the zip's .tmp_update, which starts this installer
# without it: there was no serial then, and with the saved settings of more
# than one console on the card none of them was taken (robcodedev, 4.5.1
# beta 6: "serial none", the brightness at 80). Read here then, the way
# read_uuid does (the second line of riu_r 20 18, 17 and 16, without 0x),
# and written to /tmp/deviceSN for the installer's next steps.
INSTALLER_RIU_R=${INSTALLER_RIU_R:-/config/riu_r}
installer_serial() {
    _isn=""
    [ -f "$INSTALLER_SN_FILE" ] && read -r _isn < "$INSTALLER_SN_FILE"
    if [ -z "$_isn" ] && [ -x "$INSTALLER_RIU_R" ]; then
        for _ir in 18 17 16; do
            _isn="$_isn$("$INSTALLER_RIU_R" 20 $_ir 2> /dev/null | awk 'NR==2' | sed 's/0x//g')"
        done
        [ -n "$_isn" ] && printf '%s' "$_isn" > "$INSTALLER_SN_FILE" 2> /dev/null
    fi
    case "$_isn" in */* | *..*) _isn="" ;; esac
    echo "$_isn"
}

# The settings files to read, in that order, one per line
installer_settings_files() {
    _bsn=$(installer_serial)
    _bonly=""
    set -- "$INSTALLER_SETTINGS_DIR"/*.json
    [ "$#" -eq 1 ] && [ -f "$1" ] && _bonly=$1
    for _bf in "$INSTALLER_CARD_JSON" ${_bsn:+"$INSTALLER_SETTINGS_DIR/$_bsn.json"} "$INSTALLER_STOCK_JSON" ${_bonly:+"$_bonly"}; do
        [ -f "$_bf" ] && echo "$_bf"
    done
}

# The one file the screen's settings come from: the first with a brightness
# (0-10), as installer_brightness reads it, else the first there. The
# colours were taken from the first file there: a card system.json left
# empty by a crash gave the brightness of the saved settings and the
# model's default colours (review, 4.5.1).
installer_settings_file() {
    _sfirst=""
    for _sf in $(installer_settings_files); do
        [ -n "$_sfirst" ] || _sfirst=$_sf
        case "$(sed -n 's/.*"brightness"[^0-9]*\([0-9][0-9]*\).*/\1/p' "$_sf" | head -n 1)" in
            0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 10)
                echo "$_sf"
                return
                ;;
        esac
    done
    [ -n "$_sfirst" ] && echo "$_sfirst"
}

installer_brightness() {
    # (fixed paths, without spaces)
    for _bf in $(installer_settings_files); do
        _bv=$(sed -n 's/.*"brightness"[^0-9]*\([0-9][0-9]*\).*/\1/p' "$_bf" | head -n 1)
        case "$_bv" in
            0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 10)
                set -- 3 4 6 9 12 17 25 35 50 70 100
                shift "$_bv"
                echo "$1"
                return
                ;;
        esac
    done
    echo 80
}

# The display colours (Settings › Display: lumination, hue, saturation,
# contrast) from the same file, as runtime.sh's restore_display_colours
# writes them. Nothing set them during the installation: the screen showed
# the panel's own colours, brighter than the console's with a lowered
# lumination or contrast (robcodedev, 4.5.1 beta 6, after the brightness).
# Missing or odd values: the model's defaults, as in runtime.sh.
INSTALLER_DISP_NODE=${INSTALLER_DISP_NODE:-/proc/mi_modules/mi_disp/mi_disp0}
installer_display_colours() {
    [ -e "$INSTALLER_DISP_NODE" ] || return 0
    _cf=$(installer_settings_file)
    for _v in lumination hue saturation contrast; do
        _x=""
        [ -n "$_cf" ] && _x=$(sed -n "s/.*\"$_v\"[^0-9]*\\([0-9][0-9]*\\).*/\\1/p" "$_cf" | head -n 1)
        case "$_x" in
            '' | *[!0-9]*) _x=-1 ;;
        esac
        if [ "$_x" -lt 0 ] || [ "$_x" -gt 20 ]; then
            _x=10
            [ "$_v" = lumination ] && [ "$DEVICE_ID" = "$MODEL_MM" ] && _x=7
        fi
        eval "_c_$_v=\$_x"
    done
    # csc <device> <matrix 3 = BT709> <contrast> <hue> <luma> <saturation> <sharpness> <gain>
    echo "csc 0 3 $(((_c_contrast + 15) * 2)) $((_c_hue * 5)) $((_c_lumination + 35)) $((_c_saturation * 5)) 0 0" > "$INSTALLER_DISP_NODE" 2> /dev/null
}

# The backlight at the console's brightness and its display colours, for
# the installer's screens. The installer's MainUI calls it first too
# (install.sh --display), before it removes the old system files: that
# took seconds at the firmware's own start-up brightness (robcodedev,
# 4.5.1 beta 6). One line per call in config/.installer_display.log (the
# last installation's only), to see what was set and from which file.
INSTALLER_PWM_DIR=${INSTALLER_PWM_DIR:-/sys/class/pwm/pwmchip0}
INSTALLER_DISPLAY_LOG=${INSTALLER_DISPLAY_LOG:-/mnt/SDCARD/.tmp_update/config/.installer_display.log}
installer_display() { # stage
    _duty=$(installer_brightness)
    echo 0 > $INSTALLER_PWM_DIR/export 2> /dev/null
    echo 800 > $INSTALLER_PWM_DIR/pwm0/period
    echo "$_duty" > $INSTALLER_PWM_DIR/pwm0/duty_cycle
    echo 1 > $INSTALLER_PWM_DIR/pwm0/enable
    installer_display_colours
    [ -d "${INSTALLER_DISPLAY_LOG%/*}" ] || return 0
    [ "$1" = pre ] && : > "$INSTALLER_DISPLAY_LOG"
    # What the settings could have come from, for a log with no settings
    # file (robcodedev, 4.5.1 beta 6: "settings ," and the default 80): the
    # serial read, this card's saved settings, the card's and the stock
    # firmware's system.json.
    _dsn=$(installer_serial)
    _dsaved=""
    for _df in "$INSTALLER_SETTINGS_DIR"/*.json; do
        [ -f "$_df" ] && _dsaved="$_dsaved ${_df##*/}"
    done
    _dcard=no
    [ -f "$INSTALLER_CARD_JSON" ] && _dcard=yes
    _dstock=no
    [ -f "$INSTALLER_STOCK_JSON" ] && _dstock=yes
    echo "$1: model $DEVICE_ID, settings $(installer_settings_file), duty $_duty (now $(cat $INSTALLER_PWM_DIR/pwm0/duty_cycle 2> /dev/null), period $(cat $INSTALLER_PWM_DIR/pwm0/period 2> /dev/null)); serial ${_dsn:-none}, saved${_dsaved:- none}, card system.json $_dcard, stock system.json $_dstock" >> "$INSTALLER_DISPLAY_LOG" 2> /dev/null
}

MODEL_MM=283
MODEL_MMF=285
MODEL_MMP=354

install_ra=1

version() {
    echo "$@" | tr -d '[:alpha:]' | awk -F'[.-]' '{ printf("%d%03d%03d%03d\n", $1,$2,$3,$4); }'
}

# globals
total_core=0
total_ra=0
# installUI's options for "What's new" (run_installation); empty: no page
news_page=

# The screen ready for the installer's programs (main, --delta-check)
installer_screen() {
    # init_lcd
    if [ "$(ps | grep dev/l | grep -v grep)" == "" ]; then
        cat /proc/ls
        sleep 1
    fi

    # Wait for the LCD driver to finish its init (mi_fb0 publishes its timing).
    # A mode change issued earlier is overwritten by the driver's late init: on
    # a Mini Flip the installer was drawn at 640x480 on the 752x560 panel
    # (sheared screen; there the timing came about 0.3 s after the start).
    # Same barrier as wait_for_fb_driver in runtime.sh, up to 5 s.
    fb_wait=0
    while [ "$fb_wait" -lt 50 ]; do
        grep -q 'Current TimingWidth=' /proc/mi_modules/fb/mi_fb0 2>/dev/null && break
        fb_wait=$((fb_wait + 1))
        sleep 0.1
    done

    # Drop old-stride pixels and park at 640x480/2 before any installer UI.
    # fbmode is preferred on updates (already on the card); otherwise stock fbset.
    # Two pages: installer SDL, not MainUI's three-page layout.
    if [ -x /mnt/SDCARD/.tmp_update/bin/fbmode ]; then
        /mnt/SDCARD/.tmp_update/bin/fbmode 640x480 --pages 2 --preclear --no-clear \
            --linger 150 --timeout 500 \
            || { dd if=/dev/zero of=/dev/fb0 bs=1M 2>/dev/null; fbset -g 640 480 640 960 32; }
    else
        dd if=/dev/zero of=/dev/fb0 bs=1M 2>/dev/null
        fbset -g 640 480 640 960 32
    fi

    # Mini Flip only (hall sensor, as in check_device_model): on a slower unit
    # the driver could still reset the mode just after publishing its timing.
    # Check once more and park at 640x480/2 again if it did.
    if [ -e /sys/devices/soc0/soc/soc:hall-mh248/hallvalue ]; then
        sleep 0.2
        if ! fbset | grep -q 'geometry 640 480 640 960 32'; then
            dd if=/dev/zero of=/dev/fb0 bs=1M 2>/dev/null
            fbset -g 640 480 640 960 32
        fi
    fi
}

main() {
    installer_screen
    check_device_model
    check_install_ra

    # Start the battery monitor
    # ($MODEL_MM: without the "$" the test was an error, never true, and the
    # Mini's charger GPIO was not set up for the installer's batmon)
    if [ $DEVICE_ID -eq $MODEL_MM ]; then
        # init charger detection
        gpiodir=/sys/devices/gpiochip0/gpio
        if [ ! -f $gpiodir/gpio59/direction ]; then
            echo 59 > /sys/class/gpio/export
            echo "in" > $gpiodir/gpio59/direction
        fi
    fi

    # init backlight, at the console's own brightness, and the colours
    installer_display main

    killall keymon

    check_firmware

    # An update with the changed files only: no MENU choice, as a reinstall
    # or the system alone needs the files it does not have.
    if delta_update; then
        if ! delta_start; then
            rm -f $sysdir/.updateAvailable
            cleanup
            return
        fi
        cd $sysdir
        batmon 2>&1 > /dev/null &
        run_installation 0 0
        cleanup
        return
    fi

    # Stopped part way (power lost, 7z failed): the same installation again,
    # without asking what to do.
    if [ -f "$FULL_MODE" ]; then
        if ! full_start; then
            rm -f $sysdir/.updateAvailable
            cleanup
            return
        fi
        cd $sysdir
        batmon 2>&1 > /dev/null &
        run_installation $reset_configs $system_only
        cleanup
        return
    fi

    if [ ! -d /mnt/SDCARD/.tmp_update/onionVersion ]; then
        run_installation 1 0
        cleanup
        return
    fi

    # Start the battery monitor
    cd $sysdir
    batmon 2>&1 > /dev/null &

    detectKey 1
    menu_pressed=$?

    if [ $menu_pressed -eq 0 ]; then
        # Cancelled (POWER held at the prompt): keep the installer. The
        # trigger has already removed the previous system, so there is
        # nothing to go back to; cleanup would remove install.sh, the
        # packages and the trigger, and every boot would then end in
        # "Install script exited unexpectedly". Kept, the next boot runs
        # the installer again (a normal update unless MENU is held).
        prompt_update && cleanup
        return
    fi

    run_installation 0 0
    cleanup
}

prompt_update() {
    # Prompt for update or fresh install
    prompt -r -m "Welcome to the RedOnion installer!\nPlease choose an action:" \
        "Update (keep settings)" \
        "Reinstall (reset settings)" \
        "Update OS/RetroArch only"
    retcode=$?

    if [ $retcode -eq 0 ]; then
        # Update (keep settings)
        run_installation 0 0
    elif [ $retcode -eq 1 ]; then
        prompt -r -m "Warning: Reinstall will reset everything,\nremoving any custom emus or apps." \
            "Yes, reset my system" \
            "Cancel"
        retcode=$?

        if [ $retcode -eq 0 ]; then
            # Reinstall (reset settings)
            run_installation 1 0
        else
            # Back to the first choice: its answer is this one
            prompt_update
            return
        fi
    elif [ $retcode -eq 2 ]; then
        # Update OS/RetroArch only
        run_installation 0 1
    else
        # Cancel (can be reached if pressing POWER): nothing installed
        return 1
    fi
    return 0
}

cleanup() {
    echo ":: Cleanup"
    cd $sysdir

    # From here on the next boot is a normal one, and the card's system.json
    # still has themeSwitcher's defaults until installer_reboot: with the power
    # cut on the "What's new" page load_settings took it for this console's,
    # newer than the saved one (Guigacmt). Without an owner it is not.
    if installer_saved_settings_hold; then
        rm -f /mnt/SDCARD/.tmp_update/config/system/.owner
        sync
    fi

    # Remove update trigger script (before delta_finish: from there on the
    # next boot starts RedOnion, and nothing would remove it any more)
    rm -f /mnt/SDCARD/miyoo/app/MainUI

    rm -f /mnt/SDCARD/miyoo354/app/MainUI
    rmdir /mnt/SDCARD/miyoo354/app
    rmdir /mnt/SDCARD/miyoo354

    delta_finish
    full_finish
    rm -f \
        /tmp/.update_msg \
        .installed \
        install.sh

    # Remove dirs if empty
    rmdir /mnt/SDCARD/Backup/saves
    rmdir /mnt/SDCARD/Backup/states
    rmdir /mnt/SDCARD/Backup

    # Clean zips if still present
    rm -f $CORE_PACKAGE_FILE
    rm -f $RA_PACKAGE_FILE
    rm -f $RA_PACKAGE_VERSION_FILE
}

DEVICE_ID=0

check_device_model() {
    # Same three-way split as runtime.sh: Flip vs Plus is the hall sensor.
    # Never use /dev/input/event* — enumeration order is not stable.
    # Hall first so a Flip is still Flip if the installer PATH lacks `axp`.
    # `axp_test` covers Plus when the axp helper is not on PATH yet.
    if [ -e /sys/devices/soc0/soc/soc:hall-mh248/hallvalue ]; then
        DEVICE_ID=$MODEL_MMF
    elif axp 0 > /dev/null 2>&1 || [ -f /customer/app/axp_test ]; then
        DEVICE_ID=$MODEL_MMP
    else
        DEVICE_ID=$MODEL_MM
    fi
    echo -n "$DEVICE_ID" > /tmp/deviceModel
}

check_install_ra() {
    # An existing version of Onion's RetroArch exist
    # (the binaries too: they are the last files of retroarch.pak, after the
    # version, and a power cut in between left a RetroArch without them)
    if [ -f $RA_VERSION_FILE ] && [ -f $RA_PACKAGE_VERSION_FILE ] &&
        [ -s /mnt/SDCARD/RetroArch/retroarch ] && [ -s /mnt/SDCARD/RetroArch/retroarch_miyoo354 ]; then
        local current_ra_version=$(cat $RA_VERSION_FILE)
        local package_ra_version=$(cat $RA_PACKAGE_VERSION_FILE)

        # Skip installation if current version is up-to-date.
        if [ $(version $current_ra_version) -ge $(version $package_ra_version) ]; then
            install_ra=0
            echo "RetroArch is up-to-date!"
        fi
    fi

    if [ ! -f "$RA_PACKAGE_FILE" ]; then
        install_ra=0
    fi
}

get_install_stats() {
    total_core=$(zip_total "$CORE_PACKAGE_FILE")
    total_ra=0

    if [ -f $RA_PACKAGE_FILE ]; then
        total_ra=$(zip_total "$RA_PACKAGE_FILE")
    fi

    echo "STATS"
    echo "Install RA check:" $install_ra
    echo "Onion total:" $total_core
    echo "RetroArch total:" $total_ra
}

remove_configs() {
    echo ":: Remove configs"
    rm -f /mnt/SDCARD/RetroArch/.retroarch/retroarch.cfg \
        /mnt/SDCARD/Backup/retroarch.cfg.installer

    rm -rf \
        /mnt/SDCARD/Saves/CurrentProfile/config/* \
        /mnt/SDCARD/Saves/GuestProfile/config/*
}

verify_file() {
    local file="/mnt/SDCARD/.tmp_update/onion.pak"

    if [ -f "$file" ]; then
        echo "File $file exists."

        if [ -w "$file" ]; then
            echo "File $file has write permission."
        else
            echo "File $file does not have write permission."
        fi

        if fuser "$file" > /dev/null; then
            echo "Something is currently writing to $file."
        else
            echo "No process is currently writing to $file."
        fi

        size=$(stat -c %s "$file")
        echo "File $file size: $size bytes."
    else
        echo "File $file does not exist."
    fi

    echo ""
}

run_installation() {
    reset_configs=$1
    system_only=$2
    # Never a reinstall from the changed files only: App, Emu and RApp are
    # removed below, and they are not all in it.
    if delta_update; then
        reset_configs=0
        system_only=0
    elif [ ! -f "$FULL_MODE" ]; then
        full_mark $reset_configs $system_only 0
    fi

    killall batmon

    #get_install_stats

    rm -f /tmp/.update_msg 2> /dev/null
    # a new random order of the tips (installUI keeps it for its last screen)
    rm -f $sysdir/config/currentSlide $sysdir/config/slideSeed 2> /dev/null

    # a failure of the attempt before: installUI showed it again at the end
    # of this one. And its end: with .installed there, installUI closes at
    # once (a small update started again after a power cut in its last step)
    rm -f $sysdir/.installFailed $sysdir/.installed

    # Show installation progress. An update has the "What's new" page: at
    # once for a small one, over before the logo's 10 seconds, else after it.
    cd $sysdir
    news_page=
    if [ $reset_configs -ne 1 ] && installUI --whats-new check; then
        news_page="--whats-new after"
        delta_update && news_page="--whats-new first"
    fi
    installUI $news_page &
    sync
    sleep 1

    verb="Updating"
    verb2="Update"

    if [ $reset_configs -eq 1 ]; then
        verb="Installing"
        verb2="Installation"
        echo "Preparing installation..." >> /tmp/.update_msg

        # (Not again when the core is installed already, by an attempt that
        # stopped after it: its package is gone, and these are its files.)
        if [ -f "$CORE_PACKAGE_FILE" ]; then
            # Backup important stock files
            backup_system

            remove_configs
            if [ -f $RA_PACKAGE_FILE ]; then
                maybe_remove_retroarch
                install_ra=1
            fi

            # Remove stock folders.
            cd /mnt/SDCARD
            emu_saves keep
            rm -rf App Emu RApp miyoo
            emu_saves restore
        fi

    elif [ $system_only -ne 1 ]; then
        echo "Preparing update..." >> /tmp/.update_msg

        # Ensure packages are fresh !
        # (an update with the changed files only does not have them all; one
        # whose core is installed already has put them there)
        delta_update || [ ! -f "$CORE_PACKAGE_FILE" ] || rm -rf /mnt/SDCARD/App/PackageManager 2> /dev/null

        remove_old_search
    fi

    packages_pending

    # Saves kept by a reinstall that a power cut stopped (none otherwise).
    emu_saves restore

    # The OTA update demo (test builds of the new UI only) is gone: its
    # launcher, left on the card, would now start the real updater.
    rm -rf /mnt/SDCARD/App/OtaDemo 2> /dev/null

    if [ $install_ra -eq 1 ]; then
        verify_file
        install_core "1/2: $verb RedOnion..."
        install_retroarch "2/2: $verb RetroArch..."
    else
        verify_file
        install_core "1/1: $verb RedOnion..."
        echo "Skipped installing RetroArch"
        rm -f $RA_PACKAGE_FILE
        rm -f $RA_PACKAGE_VERSION_FILE
    fi

    if [ $reset_configs -eq 0 ]; then
        restore_ra_config
    fi

    install_configs $reset_configs
    [ $reset_configs -eq 1 ] && new_look

    # Console pictures for the carousel and the list: only the missing ones,
    # so pictures put there by hand stay (before migration 00026 uses them).
    sh $sysdir/script/console_pictures.sh

    run_migration_scripts

    # The update this flag announced is the one just installed. Nothing else
    # removed it, and the boot check skips while it exists, so "Update
    # available!" stayed on every boot after an update.
    rm -f /mnt/SDCARD/.tmp_update/.updateAvailable

    if [ -d "/mnt/SDCARD/Emu/drastic" ]; then
        echo "Migrating drastic ..."
        cd /mnt/SDCARD/.tmp_update/script
        ./drastic_migration.sh
    fi

    echo "Finishing up - Get ready!" >> /tmp/.update_msg
    installer_mark "Finishing up"

    if [ $reset_configs -eq 1 ]; then
        refresh_roms
    fi

    # The new files put Onion's original system artwork back. A full update
    # reapplies the theme below (themeSwitcher), a system-only one does not:
    # give the active theme its system skin again (script/system_skin.sh).
    if [ $system_only -eq 1 ] && [ -f /mnt/SDCARD/.tmp_update/config/.systemSkin ]; then
        sh /mnt/SDCARD/.tmp_update/script/system_skin.sh "$(cat /mnt/SDCARD/.tmp_update/config/active_theme)"
    fi
    # The Settings icons the theme lacks (themeSettingsIcons): a full update
    # makes them when it reapplies the theme, a system-only one here.
    if [ $system_only -eq 1 ] && [ -f /mnt/SDCARD/.tmp_update/config/active_theme ]; then
        /mnt/SDCARD/.tmp_update/bin/themeSettingsIcons "$(cat /mnt/SDCARD/.tmp_update/config/active_theme)" > /dev/null 2>&1
    fi

    #########################################################################################
    #                                  Installation is done                                 #
    #                           Show quick guide and package manager                        #
    #########################################################################################

    if [ $system_only -ne 1 ]; then
        if [ $reset_configs -eq 1 ]; then
            cp -f $sysdir/res/miyoo${DEVICE_ID}_system.json /mnt/SDCARD/system.json
        fi

        # Start the battery monitor
        cd $sysdir
        batmon 2>&1 > /dev/null &

        # Reapply theme
        system_theme="$(/customer/app/jsonval theme)"
        active_theme="$(cat ./config/active_theme)"

        installer_mark "Theme: start"
        if [ -d "$(cat ./config/active_icon_pack)" ] && [ "$system_theme" == "$active_theme" ] && [ -d "$system_theme" ]; then
            themeSwitcher --update
        else
            themeSwitcher --update --reapply_icons
        fi
        theme_result=$?
        # The accent's pictures again: themeSwitcher gives the list icons their
        # row's size after making them, and a new size had them made again at
        # the first start, 1.8 s. Nothing to do when the sizes are the same.
        # With the theme just applied: during an installation the console's
        # system.json can name another one, and the first start had the red
        # logo instead of the accent's.
        applied_theme=
        IFS= read -r applied_theme < $sysdir/config/active_theme
        sh /mnt/SDCARD/.tmp_update/script/accent_color.sh "$applied_theme" > /dev/null 2>&1
        installer_mark "Theme: end ($theme_result)"

        installer_card_check
        touch $sysdir/.installed
        sync

        # Show quick guide
        if [ $reset_configs -eq 1 ]; then
            cd /mnt/SDCARD/App/Onion_Manual/
            ./launch.sh
        fi

        # Launch package manager
        cd /mnt/SDCARD/App/PackageManager/
        installer_mark "Package Manager: start"
        touch /tmp/.installer_watch
        installer_watch packageManager /tmp/.installer_watch &
        if [ $reset_configs -eq 1 ]; then
            packageManager --confirm
        elif packages_only > /tmp/packages_only; then
            packageManager --confirm --auto_update --only /tmp/packages_only
        else
            packageManager --confirm --auto_update
        fi
        pm_status=$?
        installer_mark "Package Manager: end ($pm_status)"
        [ $pm_status -eq 0 ] && rm -f "$PACKAGES_PENDING"
        rm -f /tmp/.installer_watch /tmp/packages_only
        free_mma
        installer_mark "Memory freed ($?)"

        cd $sysdir
        # ./config/boot_mod.sh # disabled because of possible incompatibility with new firmware

        # Show installation complete
        rm -f .installed
    fi

    #########################################################################################
    #                                  Wizards are completed                                #
    #                                           Exit                                        #
    #########################################################################################

    # Every model ends the same way: "Rebooting...", then the clean reboot
    # (installer_reboot). A Mini-only "Press A to turn off" countdown and End
    # screen were here, behind a test written "-eq MODEL_MM" (no "$") that was
    # never true: the Minis have always taken this way too.
    installer_card_check
    installer_mark "$verb2 complete"
    echo "$verb2 complete - Rebooting..." >> /tmp/.update_msg

    installUI $news_page &
    last_ui_pid=$!
    sleep 1

    touch $sysdir/.installed

    rm -f $sysdir/config/currentSlide $sysdir/config/slideSeed 2> /dev/null
    sync
}

# "What's new" for 15 seconds before the restart (A: at once), the only time
# a small update leaves to read it. After cleanup: the installation is over
# and written to the card, so a power cut here only leaves the card marked as
# not closed properly. A program that hangs is stopped: the console must
# restart by itself.
installer_news() {
    [ -n "$news_page" ] || return 0
    cd $sysdir
    sync
    # The progress screen ends when it sees .installed, which cleanup deletes:
    # one that missed it would draw over the page.
    _news_t=0
    while kill -0 "$last_ui_pid" 2> /dev/null; do
        if [ $_news_t -ge 20 ]; then
            kill -9 "$last_ui_pid" 2> /dev/null
            break
        fi
        _news_t=$((_news_t + 1))
        sleep 0.1
    done
    installUI --whats-new end &
    _news_pid=$!
    _news_t=0
    while kill -0 $_news_pid 2> /dev/null && [ $_news_t -lt 200 ]; do
        _news_t=$((_news_t + 1))
        sleep 0.1
    done
    kill -9 $_news_pid 2> /dev/null
    return 0
}

# Manage apps (Tweaks): an app hidden or moved keeps it over an update.
# The core zip holds the config.json of the apps it brings (Tweaks,
# Themes, Activity Tracker, Quick Guide...), which had no "hide" or
# "order": the app came back, or lost its place (review). Their
# numbers (or true/false) are kept aside before the zip and put back after
# it, as the package manager does for the apps it installs. They are kept
# on the card, not in /tmp: an update cut short (power lost, 7z failed)
# finds them at the next attempt, and a failed one puts them back too.
APPS_DIR=${APPS_DIR:-/mnt/SDCARD/App}
APPS_CHOICES=${APPS_CHOICES:-/mnt/SDCARD/.tmp_update/config/.apps_choices}

app_json_number() { # key < config.json
    sed -nr "s/.*\"$1\"[[:space:]]*:[[:space:]]*(-?[0-9]+|true|false).*/\1/p" | head -n 1
}

app_json_set() { # key value config.json
    if grep -q "\"$1\"[[:space:]]*:" "$3"; then
        sed -i -r "s/\"$1\"[[:space:]]*:[[:space:]]*(-?[0-9]+|true|false)/\"$1\": $2/" "$3"
    else
        awk -v k="$1" -v v="$2" '!done && /\{/ { sub(/\{/, "{\"" k "\": " v ","); done = 1 } { print }' \
            "$3" > "$3.tmp" && [ -s "$3.tmp" ] && mv -f "$3.tmp" "$3"
        rm -f "$3.tmp"
    fi
}

apps_choices_save() {
    # Left by an update cut short: its choices, from before that zip, are
    # the ones to keep (the config.json files may be the zip's by now)
    [ -f "$APPS_CHOICES" ] && return 0
    mkdir -p "$(dirname "$APPS_CHOICES")"
    rm -f "$APPS_CHOICES.tmp"
    for config in "$APPS_DIR"/*/config.json; do
        [ -f "$config" ] || continue
        hide=$(app_json_number hide < "$config")
        order=$(app_json_number order < "$config")
        [ -n "$hide$order" ] || continue
        # "-" for none: read collapses two tabs in a row
        printf '%s\t%s\t%s\n' "${hide:--}" "${order:--}" "$config" >> "$APPS_CHOICES.tmp"
    done
    [ -f "$APPS_CHOICES.tmp" ] || return 0
    sync
    mv -f "$APPS_CHOICES.tmp" "$APPS_CHOICES"
    sync
}

apps_choices_restore() {
    [ -f "$APPS_CHOICES" ] || return 0
    tab=$(printf '\t')
    while IFS="$tab" read -r hide order config; do
        [ -f "$config" ] || continue
        [ "$hide" = - ] || app_json_set hide "$hide" "$config"
        [ "$order" = - ] || app_json_set order "$order" "$config"
    done < "$APPS_CHOICES"
    rm -f "$APPS_CHOICES"
}

install_core() {
    echo ":: Install Onion"
    msg="$1"

    if [ ! -f "$CORE_PACKAGE_FILE" ]; then
        echo "CORE FILE MISSING"
        return
    fi

    # updater is the installer's until the end (full_finish, delta_finish):
    # stopped at any point, the next boot starts this installation again. It
    # was replaced here by the package's, and after a power cut nothing went
    # on: half a system was left (Guigacmt). bin/prompt stays too, to ask
    # when it stops each time.
    installer_keep_7z
    rm -f /mnt/SDCARD/miyoo/app/.isExpert

    # lang_backup is kept: it holds the strings hidden labels used to blank
    # (before 4.6.0), which migration 00035 puts back. Its files are no
    # longer copied over lang/, so an old copy does no harm.

    # Onion core installation / update.
    delta_remove
    cd /
    apps_choices_save
    if ! delta_update && [ -s "$sysdir/updater.system" ]; then
        unzip_progress "$CORE_PACKAGE_FILE" "$msg" /mnt/SDCARD '-x!.tmp_update/updater'
    else
        unzip_progress "$CORE_PACKAGE_FILE" "$msg" /mnt/SDCARD
    fi
    apps_choices_restore

    # Cleanup, with what was extracted on the card first: a power cut could
    # keep the removal and lose the files, and the next attempt, without the
    # package, ended as good.
    sync
    rm -f $CORE_PACKAGE_FILE
}

install_retroarch() {
    echo ":: Install RetroArch"
    msg="$1"

    # Check if RetroArch zip also exists
    if [ ! -f "$RA_PACKAGE_FILE" ]; then
        return
    fi

    # Backup old RA configuration (put back by restore_ra_config on an update)
    cd /mnt/SDCARD/RetroArch
    mkdir -p /mnt/SDCARD/Backup
    # (with one kept by the attempt before, this one is the package's)
    if [ -f .retroarch/retroarch.cfg ] &&
        ! { [ "${full_resumed:-0}" -eq 1 ] && [ -f /mnt/SDCARD/Backup/retroarch.cfg.installer ]; }; then
        mv -f .retroarch/retroarch.cfg /mnt/SDCARD/Backup/retroarch.cfg.installer
        sync
    fi

    # Remove old RetroArch before unzipping
    maybe_remove_retroarch

    # Install RetroArch
    cd /
    unzip_progress "$RA_PACKAGE_FILE" "$msg" /mnt/SDCARD

    # Cleanup (the files on the card first, as in install_core)
    sync
    rm -f $RA_PACKAGE_FILE
    rm -f $RA_PACKAGE_VERSION_FILE
}

maybe_remove_retroarch() {
    if [ -f $RA_PACKAGE_FILE ]; then
        cd /mnt/SDCARD/RetroArch

        tempdir=/mnt/SDCARD/.temp
        mkdir -p $tempdir

        for _dir in cheats overlay filters thumbnails; do
            [ -d .retroarch/$_dir ] || continue
            # Kept there by the attempt before: this one is the package's
            [ "${full_resumed:-0}" -eq 1 ] && [ -d $tempdir/$_dir ] && continue
            mv .retroarch/$_dir $tempdir/
        done

        remove_everything_except $(basename $RA_PACKAGE_FILE)

        mkdir -p .retroarch
        mv $tempdir/* .retroarch/
        rm -rf $tempdir
    fi
}

restore_ra_config() {
    echo ":: Restore RA config"
    # The copy install_retroarch made, in this run or in one a power cut
    # stopped. Its own name: a Backup/retroarch.cfg of the user's is not the
    # live configuration.
    cfg_file=/mnt/SDCARD/Backup/retroarch.cfg.installer
    if [ -f $cfg_file ]; then
        mv -f $cfg_file /mnt/SDCARD/RetroArch/.retroarch/retroarch.cfg
    fi
}

install_configs() {
    reset_configs=$1
    zipfile=$sysdir/config/configs.pak

    echo ":: Install configs (reset: $reset_configs)"

    if [ ! -f $zipfile ]; then
        return
    fi

    # Guest Mode on: Saves/MainProfile holds the owner's profile and
    # CurrentProfile the guest's, so there is no Saves/GuestProfile, and
    # configs.pak must not bring one back. Guest Mode would take it for the
    # parked guest profile and swap the wrong way: the guest's profile went
    # inside MainProfile and an empty one became the current profile.
    guest_on_exclude=""
    if [ -d /mnt/SDCARD/Saves/MainProfile ]; then
        guest_on_exclude="-x!Saves/GuestProfile"
    fi

    cd /mnt/SDCARD
    if [ $reset_configs -eq 1 ]; then
        # Overwrite all default configs
        rm -rf /mnt/SDCARD/Saves/CurrentProfile/config/*
        7z x -aoa $zipfile $guest_on_exclude # aoa = overwrite existing files
    else
        # Extract config files without overwriting any existing files
        7z x -aos $zipfile $guest_on_exclude # aos = skip existing files
    fi

    # X and Y in MainUI are no longer set back to Search and GLO here: an
    # empty value is Tweaks' first choice ("B button" for X, "A button" for
    # Y), and every update undid it. A fresh install gets Search and GLO
    # from the default keymap.json.
}

# The look a new installation starts with: "RedOnion blue" of the Look editor
# (LOOK_READY_VALUES in tweaks/look_looks.h). Never for an update, nor over a
# look chosen before a reinstall. The colour is written last: a power cut
# before it, and all three are written again.
new_look() {
    display=/mnt/SDCARD/.tmp_update/config/display
    [ -f $display/accentColor ] && return
    for part in themeStyle:3 "lookParts:17 0 3000 8000 0000 222222 0"; do
        saved=
        [ -f $display/${part%%:*} ] || continue
        read -r saved < $display/${part%%:*}
        [ "$saved" = "${part#*:}" ] || [ -z "$saved" ] || return
    done
    mkdir -p $display
    echo 3 > $display/themeStyle
    echo "17 0 3000 8000 0000 222222 0" > $display/lookParts
    sync
    echo 1 > $display/accentColor
}

check_firmware() {
    echo ":: Check firmware"
    if [ ! -f /customer/lib/libpadsp.so ]; then
        cd $sysdir
        infoPanel -i "res/firmware.png"
        rm -rf $sysdir
        reboot
        sleep 10
        exit 0
    fi
}

# Saves kept in the folder of an emulator, which "Reinstall" removes with
# Emu and RApp: DraStic's in Emu/NDS (its HOME), backup/ (cartridge saves)
# and savestates/; PCSX-ReARMed's in .pcsx, memcards/ and sstates/. They wait
# in Backup and go back at once; the package installs around them. A power
# cut in between leaves them in Backup: the next installation (update or
# reinstall, the one offered at the next boot) puts them back.
emu_saves() { # keep | restore
    emu_saves_of "$1" /mnt/SDCARD/Emu/NDS /mnt/SDCARD/Backup/NDS backup savestates
    emu_saves_of "$1" /mnt/SDCARD/RApp/PCSX-ReARMed/.pcsx /mnt/SDCARD/Backup/PCSX memcards sstates
    [ "$1" = keep ] || rmdir /mnt/SDCARD/Backup 2> /dev/null
    sync
    return 0
}

emu_saves_of() { # keep|restore folder kept subfolder...
    _what=$1
    _emu=$2
    _kept=$3
    shift 3
    for _d in "$@"; do
        if [ "$_what" = keep ]; then
            [ -d "$_emu/$_d" ] || continue
            mkdir -p "$_kept/$_d"
            mv -f "$_emu/$_d"/* "$_emu/$_d"/.[!.]* "$_kept/$_d"/ 2> /dev/null
        elif [ -d "$_kept/$_d" ]; then
            mkdir -p "$_emu/$_d"
            # A save made since (none, normally) is newer: kept as it is.
            for _f in "$_kept/$_d"/* "$_kept/$_d"/.[!.]*; do
                [ -e "$_f" ] || continue
                [ -e "$_emu/$_d/${_f##*/}" ] || mv "$_f" "$_emu/$_d/"
            done
            rmdir "$_kept/$_d" 2> /dev/null
        fi
    done
    [ "$_what" = keep ] || rmdir "$_kept" 2> /dev/null
    return 0
}

backup_system() {
    echo ":: Backup system"
    old_ra_dir=/mnt/SDCARD/RetroArch/.retroarch

    # Move BIOS files from stock location
    if [ -d $old_ra_dir/system ]; then
        mkdir -p /mnt/SDCARD/BIOS
        mv -f $old_ra_dir/system/* /mnt/SDCARD/BIOS/
    fi

    # Backup old saves
    if [ -d $old_ra_dir/saves ]; then
        mkdir -p /mnt/SDCARD/Backup/saves
        mv -f $old_ra_dir/saves/* /mnt/SDCARD/Backup/saves/
    fi

    # Backup old states
    if [ -d $old_ra_dir/states ]; then
        mkdir -p /mnt/SDCARD/Backup/states
        mv -f $old_ra_dir/states/* /mnt/SDCARD/Backup/states/
    fi

    # Imgs
    if [ -d /mnt/SDCARD/Imgs ]; then
        mv -f /mnt/SDCARD/Imgs /mnt/SDCARD/Backup/Imgs
    fi
}

remove_old_search() {
    echo ":: Remove old search"
    local search_dir=${SEARCH_DIR:-/mnt/SDCARD/Emu/SEARCH}
    local search_kept=${SEARCH_KEPT:-/mnt/SDCARD/.tmp_update/config/.search_kept.json}

    # Its console entry with the name, hide and order set in Manage
    # consoles, kept for Search's install.sh (install_search_config): gone
    # with the folder, they went back to the package's at each update.
    if [ -f "$search_dir/config.json" ] &&
        cp -f "$search_dir/config.json" "$search_kept.tmp" 2> /dev/null; then
        sync
        mv -f "$search_kept.tmp" "$search_kept"
    else
        # Already kept, by an update that a power cut stopped after this
        # step: it stays, or the name, hide and order were lost.
        rm -f "$search_kept.tmp"
    fi

    rm -rf "$search_dir" 2> /dev/null
    rm -f /mnt/SDCARD/App/Search/data/data_cache6.db 2> /dev/null
}

run_migration_scripts() {
    local MIGRATION_DIR=$sysdir/script/migration
    local MIGRATION_STATE_FILE=$sysdir/config/migration_state
    local MIGRATION_LIST_FILE=/tmp/active_migrations
    local count=0
    local migration_state=$([ -f "$MIGRATION_STATE_FILE" ] 2> /dev/null && cat "$MIGRATION_STATE_FILE" || echo 0)

    [ -n "$migration_state" ] && [ "$migration_state" -eq "$migration_state" ] 2> /dev/null
    if [ $? -ne 0 ]; then
        migration_state=0
    fi

    if [ -d "$MIGRATION_DIR" ]; then
        for entry in "$MIGRATION_DIR"/*.sh; do
            if [ ! -f "$entry" ]; then
                continue
            fi

            migration_id=$(basename "$entry" | cut -d'_' -f1)

            # Validate migration ID
            [ -n "$migration_id" ] && [ "$migration_id" -eq "$migration_id" ] 2> /dev/null
            if [ $? -ne 0 ]; then
                continue
            fi

            if [ $migration_state -ge $migration_id ]; then
                continue
            fi

            echo "$entry" >> "$MIGRATION_LIST_FILE"
            count=$((count + 1))
        done
    fi

    if [ $count -gt 0 ] && [ -f "$MIGRATION_LIST_FILE" ]; then
        # Sorted next to the list, not as "temp" in the working directory:
        # that is the card's root here, and a user's folder or file named
        # temp (Temp, TEMP) was moved into /tmp or overwritten, and no
        # migration ran.
        sort -f -o "$MIGRATION_LIST_FILE.sorted" "$MIGRATION_LIST_FILE" &&
            mv -f "$MIGRATION_LIST_FILE.sorted" "$MIGRATION_LIST_FILE"

        echo "0/$count: Running migrations... 0%" >> /tmp/.update_msg
        local n=0
        local max_id=0

        while read entry; do
            n=$((n + 1))
            echo "Running migration script ($n/$count):" $(basename "$entry")
            migration_id=$(basename "$entry" | cut -d'_' -f1)

            cd $sysdir
            chmod a+x "$entry"
            eval "$entry"

            local percent=$((n * 100 / count))
            echo "$n/$count: Running migrations... $percent%" >> /tmp/.update_msg

            if [ $migration_id -gt $max_id ]; then
                max_id=$migration_id
                # Beside it, then renamed: written in place, a power cut
                # could leave it empty, read as 0, and every migration
                # ran again at the next update
                echo "$migration_id" > "$MIGRATION_STATE_FILE.tmp" &&
                    sync &&
                    mv -f "$MIGRATION_STATE_FILE.tmp" "$MIGRATION_STATE_FILE"
                sync
            fi

            sleep 0.1
        done < "$MIGRATION_LIST_FILE"

        rm $MIGRATION_LIST_FILE
    fi
}

refresh_roms() {
    echo ":: Refresh roms"
    # Force refresh the rom lists. Only the names in the folders a list can be
    # of: find looks each game and picture up too, and on FAT each of those
    # lookups goes through the whole folder (11 s with 14,000 files).
    if [ -d /mnt/SDCARD/Roms ]; then
        rm -f /mnt/SDCARD/Roms/*/*_cache[0-9].db /mnt/SDCARD/Roms/*/Shortcuts/*_cache[0-9].db
    fi
}

remove_everything_except() {
    find * .* -maxdepth 0 -not -name "$1" -exec rm -rf {} \;
}

md5hash() {
    echo $(md5sum "$1" | awk '{ print $1; }')
}

zip_total() {
    zipfile="$1"
    total=$(unzip -l "$zipfile" | tail -1 | grep -Eo "([0-9]+) files" | sed "s/[^0-9]*//g")
    echo $total
}

unzip_progress() {
    zipfile="$1"
    msg="$2"
    dest="$3"
    shift 3 # then options for 7z

    echo "   - Extract '$zipfile' into $dest"

    echo "Verifying package..." > /tmp/.update_msg
    verify_file
    if [ ! -f "$zipfile" ]; then
        echo "$zipfile is missing, the extraction will fail"
    fi

    # 7z runs in the background; the subshell writes its status when it
    # ends. The progress is read until that subshell has ended (its PID,
    # not "pgrep 7z": with fixed sleeps around it, the status could be read
    # before it was written, and a missing status counted as a success:
    # install_core then deleted the package).
    rm -f /tmp/extraction_status
    _7z=7z
    [ ! -s "$sysdir/7z.installer" ] || _7z="$sysdir/7z.installer"
    (
        "$_7z" x -aoa -o"$dest" "$zipfile" "$@" -bsp1 -bb > /tmp/.extraction_output
        echo $? > "/tmp/extraction_status"
    ) &
    extraction_pid=$!

    # Update /tmp/.update_msg every 500 milliseconds until it finishes
    while kill -0 $extraction_pid 2> /dev/null; do
        last_line=$(tail -n 1 /tmp/.extraction_output)
        value=$(echo "$last_line" | sed 's/.* \([0-9]\+\)%.*/\1/')
        if [ "$value" -eq "$value" ] 2> /dev/null; then # check if the value is numeric
            if [ $value -eq 0 ]; then
                echo "Preparing file system..." > /tmp/.update_msg # It gets stuck a bit at 0%, so don't show percentage yet
            else
                echo "$msg $value%" > /tmp/.update_msg # Now we can show completion percentage
            fi
        fi
        > /tmp/.extraction_output # to avoid to parse a too big file
        sleep 0.5
    done
    wait $extraction_pid 2> /dev/null

    # Check the exit status of the extraction command: none, or not a
    # number, is a failure too
    extraction_status=$(cat "/tmp/extraction_status" 2> /dev/null)
    case "$extraction_status" in
        '' | *[!0-9]*) extraction_status=255 ;;
    esac
    if [ "$extraction_status" -ne 0 ]; then
        installer_card_check
        touch $sysdir/.installFailed
        echo ":: Installation failed! (7z status: $extraction_status)"
        # the apps hidden or moved, on what the zip left
        apps_choices_restore
        # installUI shows "Installation failed" for 5 s: let it be read
        sleep 6
        installer_reboot
        sleep 10
        exit 0
    else
        echo "$msg 100%" >> /tmp/.update_msg
    fi

    rm -f /tmp/extraction_status
    rm -f /tmp/.extraction_output
}

free_mma() {
    /mnt/SDCARD/.tmp_update/bin/freemma
}

# A line of the last step in install.log, with the seconds since power-on
# (the clock can be wrong during an update), and the card synced at once: an
# update that hangs there and is ended by pulling the battery still tells
# which program it was waiting for (POGMAN, 4.6.0, stopped on "Finishing up"
# twice and the log could not say whether in themeSwitcher or Package
# Manager).
installer_mark() { # text
    echo "[$(cut -d ' ' -f 1 /proc/uptime 2> /dev/null)] :: $1"
    sync
}

# While FLAG is there (Package Manager in the last step): after 2 minutes,
# and then every 30 s, what the program is doing, in install.log: the
# system call it is in (/proc/PID/syscall: number, then its arguments; 54
# is ioctl), the files it has open, and every process with its command
# line (a package's install.sh, say). It only looks: nothing is stopped.
# One-second steps, so it ends at most a second after FLAG is removed.
installer_watch() { # program flag
    _w_t=0
    while [ -e "$2" ]; do
        sleep 1
        _w_t=$((_w_t + 1))
        [ $_w_t -ge 120 ] && [ $((_w_t % 30)) -eq 0 ] || continue
        _w_pids=$(pidof "$1" 2> /dev/null)
        installer_mark "$1 still running after $_w_t s (${_w_pids:-no process})"
        for _w_p in $_w_pids; do
            echo "   $_w_p syscall: $(cat /proc/$_w_p/syscall 2> /dev/null)"
            echo "   $_w_p files: $(ls -l /proc/$_w_p/fd 2> /dev/null | sed -n 's/.* -> //p' | tr '\n' ' ')"
        done
        ps 2> /dev/null
        free 2> /dev/null
        sync
    done
}

# ---- An update with the changed files only (tools/delta/make_delta.py) ----
#
# The same installer and the same steps, with an onion.pak that holds only
# the files changed since one version, in $sysdir/delta, which the full
# package does not have:
#   onion.pak    the changed files
#   updater.system  the system's updater, put in its place at the end
#   info         from=, to= (the versions), ra= (RetroArch's version before),
#                build= (the MD5 of installUI, which has the commit in it, in
#                the two versions: version.txt has only the date),
#                need_kb= (free space), installer= (installer.md5's MD5)
#   installer.md5  every other file of the package's installer, this folder
#                too: what is copied by hand can be cut short
#   md5.txt      programs and scripts that are not in it and must be there
#   sizes.txt    the libraries, the same (size and path)
#   removed.txt  files of the old version that the new one does not have,
#                then its folders, with a "/" at the end
#   packages.txt  Package Manager's packages with changed files: only these
#                are copied again, if installed (packages_only)
# miyoo/app/MainUI does not remove the installed system for it, after
# --delta-check has found it is the right one.
DELTA_DIR=${DELTA_DIR:-$sysdir/delta}
DELTA_ROOT=${DELTA_ROOT:-/mnt/SDCARD}

delta_update() { [ -f "$DELTA_DIR/info" ]; }
delta_update && CORE_PACKAGE_FILE=$DELTA_DIR/onion.pak

delta_value() { # key
    sed -n "s/^$1=//p" "$DELTA_DIR/info" 2> /dev/null | head -n 1
}

# The new packages are on the card, but not yet copied to App and Emu: there
# until Package Manager has ended well. After "Update OS/RetroArch only", or
# a power cut before it, the installed packages are older than the system, and
# an update with the changed files only would have left them so for ever.
PACKAGES_PENDING=${PACKAGES_PENDING:-/mnt/SDCARD/.tmp_update/config/.packages_pending}

packages_pending_id() { # this update
    delta_update && echo "$(delta_value from) $(delta_value to)" || echo full
}

packages_pending() {
    [ -f "$PACKAGES_PENDING" ] && return 0 # an earlier update's stays
    mkdir -p "$(dirname "$PACKAGES_PENDING")"
    packages_pending_id > "$PACKAGES_PENDING"
    sync
}

# The packages to copy again after an update with the changed files only,
# one a line; status 1: all of them, also when an earlier update did not copy
# its own. Search always: remove_old_search has removed its console, which its
# install.sh makes again.
packages_only() {
    delta_update && [ -f "$DELTA_DIR/packages.txt" ] || return 1
    [ "$(cat "$PACKAGES_PENDING" 2> /dev/null)" = "$(packages_pending_id)" ] || return 1
    cat "$DELTA_DIR/packages.txt" && echo "App/Search (Find your games)"
}

# Whether this update can go on the installed system: nothing is changed
# here. The reason, when it cannot, is in delta_reason and in the log.
delta_verify() {
    _dfrom=$(delta_value from)
    _dto=$(delta_value to)
    _dneed=$(delta_value need_kb)
    delta_reason="This update package is damaged.\nPlease copy it again."
    case "$_dneed" in '' | *[!0-9]*) return 1 ;; esac
    [ -n "$_dfrom" ] && [ -n "$_dto" ] || return 1
    # The package itself, whole: an empty md5.txt would find nothing wrong
    # on any card, and an install.sh cut short would never finish.
    if [ "$(md5sum < "$DELTA_DIR/installer.md5" 2> /dev/null | cut -d ' ' -f 1)" != "$(delta_value installer)" ] ||
        ! (cd "$sysdir" && md5sum -c "$DELTA_DIR/installer.md5" 2> /dev/null) > /tmp/delta_md5; then
        echo "the package is not whole"
        grep -v ': OK$' /tmp/delta_md5
        rm -f /tmp/delta_md5
        return 1
    fi
    rm -f /tmp/delta_md5

    _dhave=$(cat "$DELTA_ROOT/.tmp_update/onionVersion/version.txt" 2> /dev/null)
    _dhave=${_dhave#v}
    echo "installed: ${_dhave:-none}, update: $_dfrom to $_dto"
    if [ "$_dhave" = "$_dto" ]; then
        delta_reason="RedOnion $_dto\nis already installed."
        return 1
    fi
    if [ "$_dhave" != "$_dfrom" ]; then
        delta_reason="This small update is only for\nRedOnion $_dfrom.\nPlease use the full package."
        return 1
    fi

    # Two builds of the same day have the same version.txt. The new one's
    # installUI: a power cut after some of the installer's files were copied.
    _dbuild=$(md5sum < "$DELTA_ROOT/.tmp_update/bin/installUI" 2> /dev/null | cut -d ' ' -f 1)
    case " $(delta_value build) " in
        *" ${_dbuild:-none} "*) ;;
        *)
            echo "installUI ${_dbuild:-none}: another build"
            delta_reason="This card has another build of\nRedOnion $_dfrom.\nPlease use the full package."
            return 1
            ;;
    esac

    delta_reason="Some RedOnion files are missing or\ndifferent on this card.\nPlease use the full package."
    _dra=$(cat "$DELTA_ROOT/RetroArch/onion_ra_version.txt" 2> /dev/null)
    if [ "$_dra" != "$(delta_value ra)" ] || [ ! -s "$DELTA_ROOT/RetroArch/retroarch" ] ||
        [ ! -s "$DELTA_ROOT/RetroArch/retroarch_miyoo354" ] || [ ! -d "$DELTA_ROOT/App/PackageManager/data" ]; then
        echo "RetroArch (${_dra:-none}) or the packages are not as expected"
        return 1
    fi
    # One stat for many files: one each took a program per library. These
    # paths have no spaces (make_delta.py).
    if ! (cd "$DELTA_ROOT" && cut -d ' ' -f 2- "$DELTA_DIR/sizes.txt" | xargs stat -c '%s %n' 2> /dev/null) |
        awk 'NR == FNR { want[$2] = $1; next }
            { have[$2] = $1 }
            END {
                for (f in want) if (have[f] != want[f]) { print "missing or different: " f; bad = 1 }
                exit bad
            }' "$DELTA_DIR/sizes.txt" -; then
        return 1
    fi
    if ! (cd "$DELTA_ROOT" && md5sum -c "$DELTA_DIR/md5.txt" 2> /dev/null) > /tmp/delta_md5; then
        grep -v ': OK$' /tmp/delta_md5
        rm -f /tmp/delta_md5
        return 1
    fi
    rm -f /tmp/delta_md5

    _dfree=$(df -k "$DELTA_ROOT" 2> /dev/null | tail -n 1 | awk '{ print $(NF - 2) }')
    echo "free: ${_dfree:-?} KB, needed: $_dneed KB"
    if [ "${_dfree:-0}" -lt "$_dneed" ] 2> /dev/null; then
        delta_reason="Not enough free space on the SD card.\n$((_dneed / 1024 + 1)) MB are needed."
        return 1
    fi
    return 0
}

delta_test() {
    mkdir -p "$DELTA_ROOT/.tmp_update/logs"
    delta_verify > "$DELTA_ROOT/.tmp_update/logs/delta_check.log" 2>&1 && return 0
    printf '%b\n' "$delta_reason"
    return 1
}

# miyoo/app/MainUI, before it changes anything. Returns 42 to go on (not 0,
# which an install.sh cut short returns too), 44 when it is refused and there
# is no system to go back to, 1 when it is refused.
delta_check() {
    rm -f /tmp/dismiss_info_panel
    infoPanel -t "UPDATE" -m "Checking the installed system..." --persistent > /dev/null 2>&1 &
    _dpanel=$!
    mkdir -p "$DELTA_ROOT/.tmp_update/logs"
    delta_verify > "$DELTA_ROOT/.tmp_update/logs/delta_check.log" 2>&1
    _drc=$?
    # The panel goes when it sees the flag (it does not listen to SIGTERM):
    # up to 5 s, as a refusal can come before it is drawn. Never waited for
    # longer.
    touch /tmp/dismiss_info_panel
    _dwait=0
    while kill -0 $_dpanel 2> /dev/null && [ $_dwait -lt 50 ]; do
        _dwait=$((_dwait + 1))
        sleep 0.1
    done
    kill -9 $_dpanel 2> /dev/null
    rm -f /tmp/dismiss_info_panel
    [ $_drc -eq 0 ] && return 42
    _drc=1
    delta_after="The installed system was not changed."
    if delta_no_system; then
        _drc=44
        delta_reason="The full package on this card is not\ncomplete, and RedOnion cannot start."
        delta_after="Please copy the full package again."
    fi
    infoPanel -t "UPDATE" -m "$delta_reason\n \n$delta_after" --ok > /dev/null 2>&1
    return $_drc
}

# The full package's boot script (three lines, it starts the installer) in
# the place of the system's
delta_no_system() {
    [ "$(cat "$DELTA_ROOT/.tmp_update/runtime.sh" 2> /dev/null | wc -c)" -lt 200 ]
}

# The full package copied to the card too, before or after this one, and not
# cut short (the list of a 7z archive is at its end)
delta_full_there() {
    [ -s "$sysdir/onion.pak" ] && 7z l "$sysdir/onion.pak" > /dev/null 2>&1
}

# Until the end, updater is the installer's: stopped at any point (power
# lost, 7z failed), the next boot starts this update again. Not for ever:
# from the third time it asks. Returns 1 to start RedOnion as it is, offered
# once every file is installed: a last step that stops each time (a theme, a
# package) would otherwise never let the console start.
delta_start() {
    # RetroArch's changes are in this update's own pak. A retroarch.pak is of
    # a full package copied and not whole: it would have removed RetroArch
    # to extract it.
    install_ra=0
    rm -f "$RA_PACKAGE_FILE" "$RA_PACKAGE_VERSION_FILE"

    # (as in FULL_MODE below)
    if [ -f "$DELTA_DIR/live" ]; then
        [ "$(cat "$DELTA_DIR/live")" != 0 ] || card_settings_live=0
    else
        echo "${card_settings_live:-0}" > "$DELTA_DIR/live"
    fi
    _dtries=$(cat "$DELTA_DIR/tries" 2> /dev/null)
    case "$_dtries" in '' | *[!0-9]*) _dtries=0 ;; esac
    _dtries=$((_dtries + 1))
    echo "$_dtries" > "$DELTA_DIR/tries"
    sync
    echo ":: Changed files only: $(delta_value from) to $(delta_value to), attempt $_dtries"
    [ $_dtries -ge 3 ] || return 0
    installer_ask_again "The update was not completed.\nIf it stops again, copy the full\npackage to the SD card."
}

# After three attempts: again, or not. Returns 1 to start RedOnion as it is.
installer_ask_again() { # text
    _dask=$1
    _doff=1
    set -- "Try again"
    if [ ! -f "$CORE_PACKAGE_FILE" ] && { delta_update || [ ! -f "$RA_PACKAGE_FILE" ]; }; then
        _dask="The files are installed, but the\nlast step was not completed."
        _doff=2
        set -- "Try again" "Start RedOnion"
    fi
    # The Miyoo Mini has no command to turn off (bin/shutdown): by hand,
    # while this waits
    [ "$DEVICE_ID" = "$MODEL_MM" ] || set -- "$@" "Turn off"
    prompt -r -m "$_dask" "$@"
    _dchoice=$?
    [ $_doff = 2 ] && [ $_dchoice -eq 1 ] && return 1
    [ $_dchoice -eq $_doff ] && [ "$DEVICE_ID" != "$MODEL_MM" ] || return 0
    sync
    poweroff
    sleep 10
    exit 0
}

# ---- the full package ----

# Which installation is being made: "reset system_only attempts live". There
# from its start to its end, it is what the next boot goes on with when it
# stops part way. (miyoo/app/MainUI removes it: a package copied again starts
# over.) live: card_settings_live as it was at the first attempt; stopped after
# the theme, the card has a system.json with the defaults, which was taken for
# the live settings, and the shutdown saved it over the user's (Guigacmt).
FULL_MODE=${FULL_MODE:-$sysdir/config/.installing}

full_mark() { # reset system_only attempts
    mkdir -p "${FULL_MODE%/*}"
    echo "$1 $2 $3 ${card_settings_live:-0}" > "$FULL_MODE.tmp" && sync && mv -f "$FULL_MODE.tmp" "$FULL_MODE"
    sync
}

# Returns 1 to start RedOnion as it is, offered once every file is installed
full_start() {
    read -r reset_configs system_only _dtries _dlive < "$FULL_MODE"
    [ "$_dlive" != 0 ] || card_settings_live=0
    [ "$reset_configs" = 1 ] || reset_configs=0
    [ "$system_only" = 1 ] || system_only=0
    case "$_dtries" in '' | *[!0-9]*) _dtries=0 ;; esac
    _dtries=$((_dtries + 1))
    full_mark $reset_configs $system_only $_dtries
    # Not written: the card is full, and it never got to the third attempt
    read -r _dlive _dlive _dwritten _dlive < "$FULL_MODE"
    [ "$_dwritten" = $_dtries ] || _dtries=3
    full_resumed=1
    echo ":: Not completed the last time: again (reset: $reset_configs, system only: $system_only), attempt $_dtries"
    [ $_dtries -ge 3 ] || return 0
    installer_ask_again "The installation was not completed.\nIf it stops again, copy the package\nto the SD card again."
}

# All done: the system's own updater in its place
full_finish() {
    sync
    [ ! -s "$sysdir/updater.system" ] || mv -f "$sysdir/updater.system" "$sysdir/updater"
    sync
    rm -rf /mnt/SDCARD/miyoo/app/.tmp_update
    rm -f "$FULL_MODE" "$sysdir/7z.installer"
}

# The package has its own bin/7z, written over the one that is extracting it:
# stopped there, the next attempt would have none. A copy of it extracts.
installer_keep_7z() {
    [ ! -s "$sysdir/7z.installer" ] || return 0
    cp -f "$sysdir/bin/7z" "$sysdir/7z.tmp" && chmod +x "$sysdir/7z.tmp" && sync &&
        mv -f "$sysdir/7z.tmp" "$sysdir/7z.installer" || rm -f "$sysdir/7z.tmp"
    sync
}

# Both packages whole? The list of a 7z archive is at its end: a copy to the
# card that stopped part way has none.
full_whole() {
    for _fpak in "$CORE_PACKAGE_FILE" "$RA_PACKAGE_FILE"; do
        [ -f "$_fpak" ] || continue
        7z l "$_fpak" > /dev/null 2>&1 || return 1
    done
    return 0
}

# "KB path" of each file in an archive, in whole clusters as on the card, and
# of each folder, which takes one too: 1,400 of them are 45 MB (Guigacmt)
full_sizes() { # archive bytes_per_cluster
    7z l -slt "$1" 2> /dev/null | awk -v c="$2" '
        /^----------/ { on = 1 }
        on && /^Path = / { path = substr($0, 8) }
        on && /^Size = / { printf "%d %s\n", int(($3 + c - 1) / c) * c / 1024, path }
        on && /^Attributes = D/ { printf "%d %s\n", c / 1024, path }'
}
full_du() { du -sk "$@" 2> /dev/null | awk '{ s += $1 } END { printf "%d\n", s }'; }
# KB of what is in a list from full_sizes and on the card already
full_there() {
    _fthere=0
    while read -r _fkb _fpath; do
        [ ! -e "/mnt/SDCARD/$_fpath" ] || _fthere=$((_fthere + _fkb))
    done
    echo $_fthere
}

# The KB that are missing on the card for the full package; 0 when it fits, or
# when that cannot be told. The installed system is removed first, and with too
# little space for the new one nothing started any more, at every boot
# (Guigacmt). Counted as free: what is removed or replaced (the folders as in
# miyoo/app/MainUI, install_core and maybe_remove_retroarch), and onion.pak
# itself, gone before RetroArch is extracted.
full_missing() {
    _ffree=$(df -k /mnt/SDCARD 2> /dev/null | tail -n 1 | awk '{ print $(NF - 2) }')
    case "$_ffree" in '' | *[!0-9]*) echo 0 && return ;; esac
    _fcluster=$(stat -f -c %s /mnt/SDCARD 2> /dev/null)
    case "$_fcluster" in '' | 0 | *[!0-9]*) _fcluster=32768 ;; esac
    _ffree=$((_ffree - 8192)) # the logs, the settings, the folders

    full_sizes "$CORE_PACKAGE_FILE" $_fcluster > /tmp/full_core
    : > /tmp/full_ra
    check_install_ra > /dev/null
    [ $install_ra -ne 1 ] || full_sizes "$RA_PACKAGE_FILE" $_fcluster > /tmp/full_ra
    _fcore=$(awk '{ s += $1 } END { printf "%d", s }' /tmp/full_core)
    _fra=$(awk '{ s += $1 } END { printf "%d", s }' /tmp/full_ra)
    if [ $_ffree -lt $((_fcore + _fra)) ]; then
        _fsys=/mnt/SDCARD/.tmp_update
        _ffree=$((_ffree - _fcore + $(full_du $_fsys /mnt/SDCARD/App/PackageManager) -
            $(full_du $_fsys/config $_fsys/onionVersion $_fsys/etc $_fsys/logs) +
            $(grep -v '^[0-9]* \(\.tmp_update\|App/PackageManager\)\(/\|$\)' /tmp/full_core | full_there)))
        if [ $_fra -gt 0 ]; then
            _fold=/mnt/SDCARD/RetroArch/.retroarch
            _fafter=$((_ffree - _fra + $(full_du "$CORE_PACKAGE_FILE" /mnt/SDCARD/RetroArch) -
                $(full_du "$RA_PACKAGE_FILE" $_fold/cheats $_fold/overlay $_fold/filters $_fold/thumbnails) +
                $(grep '^[0-9]* RetroArch/\.retroarch/\(cheats\|overlay\|filters\|thumbnails\)/' /tmp/full_ra | full_there)))
            [ $_fafter -ge $_ffree ] || _ffree=$_fafter
        fi
    else
        _ffree=0
    fi
    rm -f /tmp/full_core /tmp/full_ra
    [ $_ffree -lt 0 ] && echo $((-_ffree)) || echo 0
}

# The old version's files that are no longer there. The full package removes
# .tmp_update (but for these three folders), App/PackageManager and, when it
# is updated, RetroArch: only there.
delta_remove() {
    delta_update && [ -f "$DELTA_DIR/removed.txt" ] || return 0
    while IFS= read -r _dfile; do
        case "$_dfile" in
            # (".." as a folder: some names have dots in them)
            '' | /* | ../* | */../* | */..) continue ;;
            .tmp_update/config/* | .tmp_update/onionVersion/* | .tmp_update/etc/*) continue ;;
            .tmp_update/* | App/PackageManager/* | RetroArch/*) ;;
            *) continue ;;
        esac
        case "$_dfile" in
            */)
                rmdir "$DELTA_ROOT/${_dfile%/}" 2> /dev/null # only when empty
                continue
                ;;
        esac
        [ -f "$DELTA_ROOT/$_dfile" ] || continue
        rm -f "$DELTA_ROOT/$_dfile"
        # Its folders, when empty: Package Manager lists a package's folder
        while :; do
            _dfile=${_dfile%/*}
            case "$_dfile" in App/PackageManager/data) break ;; */*) rmdir "$DELTA_ROOT/$_dfile" 2> /dev/null || break ;; *) break ;; esac
        done
    done < "$DELTA_DIR/removed.txt"
    # States the full package removes with the folder: a stock MainUI chosen
    # after three failed starts, a game to resume, a search still active
    # (its console is made again without the list of what was found)
    rm -f "$DELTA_ROOT/.tmp_update/mainui-test/DISABLED" "$DELTA_ROOT/.tmp_update/active_search" \
        "$DELTA_ROOT/.tmp_update/cmd_to_run.sh" "$DELTA_ROOT/.tmp_update/.runGameSwitcher"
    return 0
}

# All done: the system's own updater in its place
delta_finish() {
    delta_update || return 0
    sync
    [ -s "$DELTA_DIR/updater.system" ] && mv -f "$DELTA_DIR/updater.system" "$sysdir/updater"
    sync
    # Left there by a power cut while miyoo/app/MainUI removed or moved them
    rm -rf "$DELTA_ROOT/miyoo/app/.tmp_update" "$sysdir/update.new"
    rm -rf "$DELTA_DIR"
}

# The installer's MainUI, before anything else (installer_display)
if [ "${1:-}" = "--display" ]; then
    check_device_model
    installer_display pre
    exit 0
fi

# The same, for an update with the changed files only
if [ "${1:-}" = "--delta-check" ]; then
    delta_full_there && exit 43
    installer_screen
    check_device_model
    installer_display main
    delta_check
    exit $?
fi

# The full package, before the installed system is removed (miyoo/app/MainUI)
if [ "${1:-}" = "--full-check" ]; then
    _ftext="The package on the SD card is not\ncomplete. Nothing was installed.\n \nPlease copy it to the card again."
    if full_whole; then
        _fmissing=$(full_missing)
        [ "$_fmissing" -gt 0 ] || exit 42
        _ftext="Not enough free space on the SD card:\n$((_fmissing / 1024 + 1)) MB more are needed.\nNothing was installed.\n \nPlease free some space on a computer."
    fi
    installer_screen
    check_device_model
    installer_display main
    infoPanel -t "UPDATE" -m "$_ftext" --ok > /dev/null 2>&1
    exit 1
fi

# Its files could not be copied over the system's (miyoo/app/MainUI)
if [ "${1:-}" = "--delta-failed" ]; then
    installer_screen
    check_device_model
    installer_display main
    infoPanel -t "UPDATE" -m "The update was not installed: its\nfiles could not be copied. The SD card\nmay be full or damaged.\n \nPlease use the full package." --ok > /dev/null 2>&1
    exit 0
fi

# The same check for the OTA updater, before it extracts the package over
# the system: no screen, the reason on stdout, the details in the log.
if [ "${1:-}" = "--delta-test" ]; then
    delta_test
    exit $?
fi

main
installer_news
installer_reboot
sleep 10
