#!/bin/sh
sysdir=/mnt/SDCARD/.tmp_update
miyoodir=/mnt/SDCARD/miyoo
export LD_LIBRARY_PATH="/lib:/config/lib:$miyoodir/lib:$sysdir/lib:$sysdir/lib/parasyte"
export PATH="$sysdir/bin:$PATH"

logfile=$(basename "$0" .sh)
. $sysdir/script/log.sh

MODEL_MM=283
MODEL_MMF=285
MODEL_MMP=354
screen_resolution="640x480"

romwinidx_device="/appconfigs/romwinidx.json"
romwinidx_sd="$sysdir/config/romwinidx.json"
# Open MainUI 1.1.0 (rc10) keeps the console last selected in Games and
# Expert in /tmp, so it is lost at shutdown. With Tweaks > Home screen >
# Console page > "Remember last console" (this flag) it is kept on
# the SD card like the list positions (thanks zazzagone, robcodedev).
console_position_tmp="/tmp/console-position.json"
console_position_sd="$sysdir/config/console-position.json"
console_position_flag="$sysdir/config/.rememberConsole"

# ---------------------------------------------------------------------------
# Timing marks, written to logs/timing.log only when logging is enabled
# (config/.logging). They cost one `test` per mark when logging is off, and
# use /proc/uptime (10 ms resolution) with shell builtins only.
#   perf_begin NAME         start a named interval
#   perf_end NAME [INFO]    log "NAME <seconds> s [INFO]"
# ---------------------------------------------------------------------------
perf_now() {
    read -r _perf_up _perf_idle < /proc/uptime
    _perf_s=${_perf_up%.*}
    _perf_c=${_perf_up#*.}
    # "1${_perf_c}" avoids octal parsing of values like "08"
    perf_cs=$((_perf_s * 100 + 1${_perf_c} - 100))
}

perf_begin() {
    [ -f $sysdir/config/.logging ] || return 0
    perf_now
    eval "perf_t_$1=$perf_cs"
}

# Dirty and under-writeback page cache before a sync, for the timing log
# (logging on only): shows whether a slow sync had much to write.
perf_dirty() {
    perf_dirty_kb=""
    [ -f $sysdir/config/.logging ] || return 0
    while read -r _pd_key _pd_val _pd_unit; do
        case "$_pd_key" in
            Dirty: | Writeback:) perf_dirty_kb="$perf_dirty_kb${_pd_key%:}=${_pd_val}kB " ;;
        esac
    done < /proc/meminfo
}
perf_end() {
    [ -f $sysdir/config/.logging ] || return 0
    perf_now
    eval "_perf_t0=\${perf_t_$1:-}"
    [ -n "$_perf_t0" ] || return 0
    _perf_d=$((perf_cs - _perf_t0))
    _perf_r=$((_perf_d % 100))
    [ $_perf_r -lt 10 ] && _perf_r="0$_perf_r"
    echo "$1 $((_perf_d / 100)).$_perf_r s $2" >> $sysdir/logs/timing.log
}

# Device model, same order as the installer (install.sh check_device_model)
# and OnionUI v4.5-dev: the Hall sensor identifies the Mini Flip on its own,
# then the AXP PMU tells the Mini+ from the Mini. Checking the Hall sensor
# only after a successful AXP probe made a Flip whose probe failed boot as a
# Mini (wrong MainUI, no lid handling) while the installer said Flip.
# Never use /dev/input/event* numbering: it depends on enumeration order.
hall_sensor=/sys/devices/soc0/soc/soc:hall-mh248/hallvalue

detect_device_model() {
    if [ -e "$hall_sensor" ]; then
        echo $MODEL_MMF
    elif axp 0 > /dev/null 2>&1; then
        echo $MODEL_MMP
    else
        echo $MODEL_MM
    fi
}

# Boot trace: each step up to the boot screen, with the uptime, in
# logs/boot_trace.txt (the boot before in boot_trace.prev.txt, with its
# number). The console stayed on the MIYOO logo for minutes once, and /tmp
# with every log was lost when it was turned off: this tells which step it
# stopped at. Not synced: the kernel writes it out within 30 s, and a stuck
# boot is not turned off that soon.
boot_trace_start() { # logs folder
    mkdir -p "$1"
    [ -f "$1/boot_trace.txt" ] && mv -f "$1/boot_trace.txt" "$1/boot_trace.prev.txt"
    _bt_n=0
    [ -f "$1/boot_count" ] && read -r _bt_n < "$1/boot_count"
    case "$_bt_n" in
        '' | *[!0-9]*) _bt_n=0 ;;
    esac
    _bt_n=${_bt_n#"${_bt_n%%[!0]*}"}; _bt_n=${_bt_n:-0} # 08 is octal in $(( )): see update_time
    _bt_n=$((_bt_n + 1))
    echo "$_bt_n" > "$1/boot_count"
    boot_trace_file="$1/boot_trace.txt"
    echo "boot $_bt_n" > "$boot_trace_file"
    boot_trace "runtime.sh started"
}

boot_trace() { # step
    [ -n "$boot_trace_file" ] || return 0
    read -r _bt_up _bt_idle < /proc/uptime
    echo "$_bt_up $1" >> "$boot_trace_file"
}

main() {
    boot_trace_start "$sysdir/logs"
    DEVICE_ID=$(detect_device_model)
    export DEVICE_ID
    boot_trace "model $DEVICE_ID"
    echo -n "$DEVICE_ID" > /tmp/deviceModel

    # HW capability flags
    HAS_AXP=0
    if [ $DEVICE_ID -eq $MODEL_MMF ] || [ $DEVICE_ID -eq $MODEL_MMP ]; then
        HAS_AXP=1
    fi

    # init_lcd: the panel's driver starts, on its own. Here, before the serial,
    # the logs and the settings are read (over 0.3 s on a Mini v2), and not
    # right before audioserver with a wait of 0.25 s (robcodedev). What needs
    # the screen waits for the driver itself (wait_for_fb_driver).
    # With an installer on the card, only after check_installer: it starts the
    # driver itself, and once more is seen on the screen. Its file and not its
    # folder: an empty one can stay after a full package.
    [ -f $miyoodir/app/.tmp_update/install.sh ] || start_screen_driver

    # read once, below where device_settings is set
    SERIAL_NUMBER=$device_uuid
    echo -n "$SERIAL_NUMBER" > /tmp/deviceSN
    boot_trace "serial read"

    touch /tmp/is_booting
    check_installer
    boot_trace "installer checked"
    start_screen_driver
    fast_boot_begin
    # Early, while the kernel's mount message is surely still in dmesg.
    sd_card_boot_state
    clear_logs
    boot_trace "logs cleared (sd dirty: $sd_card_was_dirty)"

    if [ -f $sysdir/config/.logging ]; then
        perf_now
        echo "boot: runtime.sh started $((perf_cs / 100)) s after kernel start" >> $sysdir/logs/timing.log
    fi
    perf_begin boot
    perf_begin boot_init
    init_system
    perf_end boot_init

    # Remount passwd/group to add our own users
    mount -o bind $sysdir/config/passwd /etc/passwd
    mount -o bind $sysdir/config/group /etc/group

    # Start the battery monitor
    batmon &
    batmon_pid=$!
    boot_trace "batmon started"

    # Guest Mode: a change of profile cut short by a power cut is finished
    # before anything can make a new, empty CurrentProfile.
    if [ -f /mnt/SDCARD/Saves/.profileSwitch ] || [ ! -d /mnt/SDCARD/Saves/CurrentProfile ]; then
        audio_ready
        sh "$sysdir/script/profile_switch.sh" repair > /dev/null 2>&1
        boot_trace "profile change finished"
    fi

    # Reapply theme when this SD is first used on a device.
    system_theme=$(sysjson_get theme)
    read_file_to active_theme "$sysdir/config/active_theme"
    read_file_to applied_theme "$sysdir/config/theme-applied-$SERIAL_NUMBER"

    if [ "$system_theme" = "./" ] ||
        [ "$system_theme" != "$active_theme" ] ||
        [ "$applied_theme" != "$system_theme" ] ||
        [ ! -d "$system_theme" ]; then
        audio_ready
        # Saves the theme it ends up with in system.json, active_theme and
        # theme-applied-<serial>, also when it falls back to another one.
        themeSwitcher --reapply_icons
    fi
    boot_trace "theme checked"

    # Show charging animation (charging state read in init_system), but not
    # when POWER turned the console on, nor after a restart asked for in
    # RedOnion, like the one that ends an update: then the menu
    if [ "$restarted" = 1 ] || [ "$started_by_power" = 1 ]; then
        boot_trace "no charging screen (restarted: $restarted, POWER: $started_by_power)"
    elif [ "$is_charging" = 1 ]; then
        cd $sysdir
        audio_ready
        fast_boot_screen_ready
        fast_boot_end # it can stay up for hours
        chargingState
        boot_trace "charging screen closed"
        fast_boot_begin
    fi

    # Make sure MainUI doesn't show charging animation
    touch /tmp/no_charging_ui

    # The boot screen, left out with fast boot, is the first to use the screen
    [ -f "$fast_boot_flag" ] || audio_ready

    # Mini Flip: put the display colours saved in Settings > Display back
    # once at boot (robcodedev): the Flip starts with its default colours
    # otherwise. Written to the display driver's proc node, as
    # disp_csc_reset.sh does (it brought them back on a Flip, issue #285),
    # with Open MainUI's formulas, not through MI_SYS (restore_lcd_csc):
    # MI_SYS_Exit takes the display device down for everyone, and changes
    # in Settings > Display were then applied only after a reboot. In
    # robcodedev's boot order: the colours first, then the Blue Light
    # Filter and DisplayCal, then the boot screen. Written to this node, they
    # survive a later SDL start (robcodedev, 20/12, Mini v2, v4, Plus, Flip).
    # Fast boot has not waited for the display driver yet: in the job below.
    if [ "$DEVICE_ID" -eq "$MODEL_MMF" ] && [ "$fast_boot_unchecked" != 1 ]; then
        restore_display_colours
    fi

    # Blue Light Filter, then DisplayCal (an app in the Package Manager),
    # in the background before the boot screen, in robcodedev's order: the
    # filter first (starting it can run disp_init), then DisplayCal's
    # --apply puts this device's saved red, green, blue and warmth on,
    # unless the filter is on (--apply skips while /tmp/.blfOn is there).
    # --apply only uses shell built-ins and changes nothing without a
    # profile for this device's serial (/tmp/deviceSN, written above).
    (
        if [ "$fast_boot_unchecked" = 1 ]; then
            fast_boot_wait_screen
            [ "$DEVICE_ID" -ne "$MODEL_MMF" ] || restore_display_colours
        fi

        if [ -f $sysdir/config/.blf ]; then
            /mnt/SDCARD/.tmp_update/script/blue_light.sh check
        elif [ -f $sysdir/config/.blfOn ]; then
            /mnt/SDCARD/.tmp_update/script/blue_light.sh enable
        fi

        if [ -f /mnt/SDCARD/App/DisplayCal/launch.sh ]; then
            displaycal_out=$(sh /mnt/SDCARD/App/DisplayCal/launch.sh --apply 2>&1) ||
                log "DisplayCal --apply failed: $displaycal_out"
        fi
    ) &

    cd $sysdir
    boot_trace "boot screen"
    if [ -f "$fast_boot_flag" ]; then
        boot_trace "boot screen left out (fast boot)"
    else
        bootScreen "Boot"
        boot_trace "boot screen shown"
    fi
    boot_trace_file=""
    clear_ra_cache "$RA_CACHE_DIR"

    # Set filebrowser branding to "Onion" and apply custom theme
    if [ -f "$sysdir/config/filebrowser/first.run" ]; then
        $sysdir/bin/filebrowser config set --branding.name "Onion" -d $sysdir/config/filebrowser/filebrowser.db
        $sysdir/bin/filebrowser config set --branding.files "$sysdir/config/filebrowser/theme" -d $sysdir/config/filebrowser/filebrowser.db

        rm "$sysdir/config/filebrowser/first.run"
    fi

    # Start networking (Checks networking, checks timezone)
    # Its boot messages (an update found, waiting for the time) use the screen
    if [ -f "$sysdir/.updateAvailable" ] || [ -f "$sysdir/config/.ntpWait" ] || [ -f "$sysdir/config/.ntpForce" ]; then
        audio_ready
    fi
    perf_begin boot_network
    start_networking
    perf_end boot_network

    # Start the key monitor (it sets the volume: after audioserver)
    audio_ready
    keymon &
    keymon_pid=$!

    # A console folder renamed or copied by hand gets its console picture
    # (in background: only missing ones are copied).
    sh $sysdir/script/console_pictures.sh renamed &

    # Init
    rm /tmp/.offOrder 2> /dev/null
    HOME=/mnt/SDCARD/RetroArch/

    # Disable VNC server flag at boot
    if [ -f "$sysdir/config/.vncServer" ]; then
        rm "$sysdir/config/.vncServer"
    fi

    # Detect if MENU button is held
    detectKey 1
    menu_pressed=$?

    if [ $menu_pressed -eq 0 ]; then
        rm -f "$sysdir/cmd_to_run.sh" 2> /dev/null
    fi

    if [ $DEVICE_ID -eq $MODEL_MMF ] || [ $DEVICE_ID -eq $MODEL_MMP ]; then
        if [ -f /mnt/SDCARD/RetroArch/retroarch_miyoo354 ]; then
            # Mount miyoo354 RA version
            mount -o bind /mnt/SDCARD/RetroArch/retroarch_miyoo354 /mnt/SDCARD/RetroArch/retroarch
        fi
    fi

    # Bind arcade name library to customer path
    mount -o bind $miyoodir/lib/libgamename.so /customer/lib/libgamename.so

    rm -rf /tmp/is_booting

    fast_boot_screen_ready
    check_sd_card "$sd_card_was_dirty"

    #EmuDeck - Startup scripts
    mkdir -p "$sysdir/startup"
    mkdir -p "$sysdir/checkoff"
    run_scripts_in "$sysdir/startup"

    kids_mode_cleanup_if_disarmed

    # Again, and waited for: right before the first MainUI, game or Kids Mode.
    # Usually ready already, which takes a few ms.
    skip_mi_wait launch
    wait "$drop_open_pid"

    if kids_mode_armed; then
        # Kids Mode decides what runs, a game left from before included
        # (resumed only while play time is left): no startup app.
        rm -f "$sysdir/.runGameSwitcher" /tmp/quick_switch /tmp/run_advmenu
        launch_kids_mode
        state_change check_game
    else
        # Auto launch
        if [ ! -f $sysdir/config/.noAutoStart ]; then
            state_change check_game
        else
            rm -f "$sysdir/cmd_to_run.sh" 2> /dev/null
        fi

        # Only launch startup app if not quick switching
        if [ ! -f /tmp/quick_switch ]; then
            startup_app=$(cat $sysdir/config/startup/app)

            if [ $startup_app -eq 1 ]; then
                log "\n\n:: STARTUP APP: GameSwitcher\n\n"
                touch $sysdir/.runGameSwitcher
            elif [ $startup_app -eq 2 ]; then
                log "\n\n:: STARTUP APP: RetroArch\n\n"
                echo "LD_PRELOAD=$miyoodir/lib/libpadsp.so ./retroarch -v" > $sysdir/cmd_to_run.sh
                touch /tmp/quick_switch
            elif [ $startup_app -eq 3 ]; then
                log "\n\n:: STARTUP APP: AdvanceMENU\n\n"
                touch /tmp/run_advmenu
            fi
        fi
    fi

    perf_end boot "(until the first menu/game)"
    # MainUI or GameSwitcher starts at the boot clock too.
    if [ -f "$fast_boot_active" ]; then
        { sleep 3; fast_boot_end; } &
        fast_boot_timer=$!
    fi
    preload_retroarch &
    state_change check_switcher
    set_startup_tab
    # Main runtime loop
    while true; do
        check_batmon
        state_change check_main_ui
        state_change check_game_menu
        state_change check_game
        state_change check_switcher
    done
}

# RetroArch into memory while the first menu is open (robcodedev's idea): the
# first game after power-on starts sooner, 1.33 -> 1.07 s from A to the first
# picture with an NES game on a Mini+. It stays there as long as the memory is
# not needed. 8 MB, read in 0.45 s, once the menu has read its own pictures.
# With a game already open there is nothing to gain.
preload_retroarch() {
    sleep 4
    pidof MainUI > /dev/null || return 0
    cat "$sysdir/../RetroArch/retroarch" > /dev/null 2>&1
}

# Runs every *.sh under a folder (startup/, checkoff/). The list was split
# on spaces: a script with a space in its name or folder was never run (sh
# was given the pieces of its path). Read on fd 3, so a script that reads
# its input does not take the rest of the list.
run_scripts_in() { # folder
    find "$1" -type f -name "*.sh" > /tmp/run_scripts_list 2> /dev/null
    while IFS= read -r _rs_script <&3; do
        sh "$_rs_script"
    done 3< /tmp/run_scripts_list
    rm -f /tmp/run_scripts_list
}

state_change() {
    log "state change: $1"
    ensure_keymon
    check_networking
    # Shell builtin instead of `touch` (no fork). /tmp is tmpfs, so the
    # global sync that used to follow flushed only the SD card, four times
    # per loop; data written by games/apps is now synced once when they
    # exit (launch_game_postprocess).
    : > /tmp/state_changed
    eval "$1"
}

# Cheap liveness check for keymon: /proc lookup of the pid we started
# (no fork); pgrep only when it is gone.
ensure_keymon() {
    if [ -n "$keymon_pid" ] && [ -r "/proc/$keymon_pid/comm" ]; then
        read -r _keymon_comm < "/proc/$keymon_pid/comm"
        [ "$_keymon_comm" = "keymon" ] && return
    fi
    runifnecessary "keymon" keymon
    set -- $(pgrep keymon)
    keymon_pid=$1
}

# RetroArch extracts a zipped game into its cache folder (cache_directory in
# retroarch.cfg) and deletes it when the game is closed in order. After a
# crash, a forced stop or a power cut the copy stayed: before, next to the
# zip, as a second copy of the game in its list; now in this folder, emptied
# at each boot, before any game can start. Only a folder named "cache".
RA_CACHE_DIR=/mnt/SDCARD/RetroArch/.retroarch/cache

clear_ra_cache() { # folder
    case "$1" in
        /*/cache) ;;
        *) return 1 ;;
    esac
    if [ -d "$1" ]; then
        rm -rf "${1:?}"/* "${1:?}"/.[!.]* "${1:?}"/..?* 2> /dev/null
    else
        mkdir -p "$1"
    fi
}

set_prev_state() {
    echo "$1" > /tmp/prev_state
}

clear_logs() {
    mkdir -p $sysdir/logs

    cd $sysdir/logs
    # Keep the previous session's timings for comparison
    [ -f ./timing.log ] && mv -f ./timing.log ./timing.prev.log
    # and its network log: a service missing after a reboot (SSH, 12/2026)
    # is only noticed after the next one
    [ -f ./update_networking.log ] && mv -f ./update_networking.log ./update_networking.prev.log
    # and what turned the console off, or went wrong before it: seen only at
    # the next start, which deleted it (logging on only)
    [ -f ./keymon.log ] && mv -f ./keymon.log ./keymon.prev.log
    [ -f ./runtime.log ] && mv -f ./runtime.log ./runtime.prev.log
    rm -f \
        ./MainUI.log \
        ./gameSwitcher.log \
        ./keymon.log \
        ./game_list_options.log \
        ./dnsmasq.log \
        ./ftp.log \
        ./runtime.log \
        ./update_networking.log \
        ./easy_netplay.log \
        2> /dev/null
}

check_main_ui() {
    if [ ! -f $sysdir/cmd_to_run.sh ]; then
        if kids_mode_armed; then
            launch_kids_mode
        elif [ -f /tmp/run_advmenu ]; then
            rm /tmp/run_advmenu
            $sysdir/bin/adv/run_advmenu.sh
        else
            launch_main_ui
        fi

        check_off_order "End"
    fi
}

# Kids Mode (App/KidsMode): /mnt/SDCARD/.kidmode is there while it is armed
# (deleting it from a computer turns it off).
kids_mode_loop=/mnt/SDCARD/App/KidsMode/kid_mode_loop.sh

kids_mode_armed() {
    [ -f /mnt/SDCARD/.kidmode ] && [ -f "$kids_mode_loop" ]
}

# Kids Mode's app gone while it was armed (Reinstall, App/KidsMode deleted
# on a computer): its script, which puts the parent's saves, states and
# GameSwitcher pictures back, is gone with it. MainUI then started with the
# child's in Saves/CurrentProfile and the parent's left in
# Saves/KidsMode/profile-parked-*. They are put back here, as its
# restore_profile_isolation does: the child's go to Saves/KidsProfile/<Main
# or Guest> (a copy already there is renamed, never overwritten). The other
# marks stay in Saves/KidsMode: once the app is installed again, the hook
# below runs its cleanup (RetroArch settings, keymap) at the next boot.
kids_mode_restore_parked_saves() {
    kids_park=/mnt/SDCARD/Saves/KidsMode
    # Nothing parked (the usual case: Kids Mode never installed): no fork
    [ -d "$kids_park/profile-parked-saves" ] || [ -d "$kids_park/profile-parked-states" ] ||
        [ -d "$kids_park/profile-parked-romScreens" ] || return 0
    kids_from=$(sed -n 1p "$kids_park/source_profile.txt" 2> /dev/null)
    case "$kids_from" in Main | Guest) ;; *) kids_from=Main ;; esac
    kids_moved=
    for kids_d in saves states romScreens; do
        [ -d "$kids_park/profile-parked-$kids_d" ] || continue
        kids_cur=/mnt/SDCARD/Saves/CurrentProfile/$kids_d
        kids_keep=/mnt/SDCARD/Saves/KidsProfile/$kids_from/$kids_d
        if [ -d "$kids_cur" ]; then
            [ -e "$kids_keep" ] && kids_keep="$kids_keep-$(date +%Y%m%d-%H%M%S)"
            mkdir -p "${kids_keep%/*}" && mv "$kids_cur" "$kids_keep" || continue
        fi
        mv "$kids_park/profile-parked-$kids_d" "$kids_cur" && kids_moved="$kids_moved $kids_d"
    done
    [ -n "$kids_moved" ] || return 0
    rm -f "$kids_park/profile_isolation_active" /mnt/SDCARD/.kidmode
    log "Kids Mode: app gone while armed, the parent's$kids_moved put back"
}

# .kidmode deleted from a computer while Kids Mode was on: what it locked
# (RetroArch, keymap, the parent's saves...) is still there. Its script puts
# it back. Nothing is run when nothing of it is left in Saves/KidsMode.
kids_mode_cleanup_if_disarmed() {
    if [ ! -f "$kids_mode_loop" ]; then
        kids_mode_restore_parked_saves
        return 0
    fi
    [ -f /mnt/SDCARD/.kidmode ] && return 0
    kids_left=
    for kids_mark in game_environment_ready profile_isolation_active \
        retroarch.cfg.backup keymap.json.backup keymap-was-absent \
        blue_light.sh.backup gambatte-remaps.active \
        profile-parked-saves profile-parked-states profile-parked-romScreens \
        entry_profile.txt; do
        if [ -e "/mnt/SDCARD/Saves/KidsMode/$kids_mark" ]; then
            kids_left=$kids_mark
            break
        fi
    done
    [ -n "$kids_left" ] || return 0
    log "Kids Mode: .kidmode gone but $kids_left left, cleaning up"
    KIDSMODE_HOST=runtime sh "$kids_mode_loop" cleanup
    cd $sysdir
}

# Kids Mode's launcher in place of MainUI. It returns with a game in
# cmd_to_run.sh, launched by launch_game as from MainUI (services paused,
# screen mode, saving screen...), and is started again after it; or with
# Kids Mode turned off (then MainUI), or for a shutdown.
launch_kids_mode() {
    log "\n:: Launch Kids Mode"
    fast_boot_end # it can start a game at once
    cd $sysdir
    start_audioserver

    # Accent colour (Silky RedOnion), as before MainUI
    sh "$sysdir/script/accent_color.sh" 2> /dev/null

    # Its launcher and video player flip between two 640x480 pages.
    if [ -x "$sysdir/bin/fbmode" ] && [ -f /tmp/new_res_available ]; then
        probe=$($sysdir/bin/fbmode --probe 2> /dev/null)
        fb_probe_fields "$probe"
        if [ "$fb_f1" != "640x480" ] || [ "$fb_f3" != "640x960" ] ||
           [ "$fb_f5" != "32" ] || [ "$fb_flast" != "2" ]; then
            if ! $sysdir/bin/fbmode 640x480 --pages 2 --preclear --no-clear \
                --linger 150 --timeout 500; then
                log "fbmode failed before Kids Mode, falling back to fbset"
                fbset -g 640 480 640 960 32
            fi
            notify_resolution_change
        fi
    fi

    perf_now
    kids_started=$perf_cs
    KIDSMODE_HOST=runtime sh "$kids_mode_loop" run
    log "Kids Mode returned ($?)"
    cd $sysdir
    perf_now
    kids_mode_check_crash_loop $((perf_cs - kids_started))
}

# Kids Mode's loop coming back at once while still on (its script damaged on
# the card, a kidmode.json it cannot read) was started again at once, forever:
# no launcher on screen, so no PIN gesture and no "Interface failed" brake,
# and the same at every boot; the only way out was deleting .kidmode from a
# computer. Three returns in a row within KIDS_QUICK_CS of the start, with
# nothing asked (no game to run, no shutdown), turn Kids Mode off, as the loop
# does itself when its launcher fails three times, and say so.
KIDS_MODE_FLAG=/mnt/SDCARD/.kidmode
KIDS_CRASH_COUNT=/tmp/kidsmode_quick_exits
KIDS_CRASH_LIMIT=3
KIDS_QUICK_CS=300

kids_mode_check_crash_loop() { # how long the loop ran, in 1/100 s
    if ! kids_mode_armed || [ -f "$sysdir/cmd_to_run.sh" ] ||
        [ -f "$MAINUI_HANDOFF_DIR/cmd_to_run.sh" ] || [ -f "$MAINUI_HANDOFF_DIR/.offOrder" ] ||
        [ "${1:-$KIDS_QUICK_CS}" -ge "$KIDS_QUICK_CS" ] 2> /dev/null; then
        rm -f "$KIDS_CRASH_COUNT"
        return 0
    fi

    read_file_to _kc_n "$KIDS_CRASH_COUNT"
    case "$_kc_n" in '' | *[!0-9]*) _kc_n=0 ;; esac
    _kc_n=${_kc_n#"${_kc_n%%[!0]*}"}; _kc_n=${_kc_n:-0} # 08 is octal in $(( )): see update_time
    _kc_n=$((_kc_n + 1))
    if [ $_kc_n -lt "$KIDS_CRASH_LIMIT" ]; then
        echo "$_kc_n" > "$KIDS_CRASH_COUNT"
        return 0
    fi
    rm -f "$KIDS_CRASH_COUNT"

    log "Kids Mode returned at start $_kc_n times in a row: turned off"
    rm -f "$KIDS_MODE_FLAG"
    sync
    # what it locked (RetroArch, keymap, the parent's saves) back, if its
    # script still can
    kids_mode_cleanup_if_disarmed
    infoPanel --title "KIDS MODE" --message "Kids Mode could not start.\nIt was turned off." --ok
}

launch_main_ui() {
    log "\n:: Launch MainUI"
    perf_begin mainui_prepare

    cd $sysdir

    # Hide any new recents if applicable
    check_hide_recents

    # Accent colour (Silky RedOnion): its images in the theme overrides, or
    # removed after a theme change. Nothing to do when nothing changed.
    sh "$sysdir/script/accent_color.sh" 2> /dev/null

    # Ensure we've mounted the correct MainUI binary
    mount_main_ui

    # Wifi state before
    wifi_setting=$(sysjson_get wifi)

    start_audioserver

    mute_theme_bgm
    battery_percentage_image

    # Prepare MainUI's three-page 640x480 layout before SDL starts.
    if [ -x "$sysdir/bin/fbmode" ] && [ -f /tmp/new_res_available ]; then
        # Skip when already correct: arriving from init_system, or from a
        # previous MainUI launch, there is nothing to do, and skipping avoids
        # clearing whatever is on screen. Any real change preclears, so the
        # pitch never changes with stale pixels still in memory.
        # --probe: WxH virtual WxH bpp N line_length N pages N
        probe=$($sysdir/bin/fbmode --probe 2> /dev/null)
        fb_probe_fields "$probe"
        current_res=$fb_f1
        current_virtual=$fb_f3
        current_bpp=$fb_f5
        current_pages=$fb_flast

        if [ "$current_res" = "640x480" ] &&
           [ "$current_virtual" = "640x1440" ] &&
           [ "$current_bpp" = "32" ] &&
           [ "$current_pages" = "3" ]; then
            log "Framebuffer already 640x480/3, preserving"
        else
            # An app leaves two pages: what is on the screen stays when only
            # the number of pages changes, as in fast_boot_set_mode.
            _fb_clear="--preclear --linger 150"
            [ "$current_res" = "640x480" ] && [ "$current_bpp" = "32" ] && _fb_clear=
            if ! $sysdir/bin/fbmode 640x480 --pages 3 $_fb_clear --no-clear \
                --timeout 500; then
                log "fbmode failed before MainUI, falling back to fbset"
                fbset -g 640 480 640 1440 32
            fi
            notify_resolution_change
        fi
    fi

    # MainUI launch
    perf_end mainui_prepare
    perf_begin mainui_session
    perf_now
    mainui_started=$perf_cs
    : > "$MAINUI_START_STAMP"
    fast_boot_hold_mode
    cd $miyoodir/app
    PATH="$miyoodir/app:$PATH" \
        LD_LIBRARY_PATH="$miyoodir/lib:/config/lib:/lib" \
        LD_PRELOAD="$miyoodir/lib/libpadsp.so" \
        ./MainUI 2>&1 > /dev/null
    fast_boot_hold_end
    fast_boot_end
    menu_press_wait
    perf_now
    mainui_check_crash_loop $((perf_cs - mainui_started))
    perf_end mainui_session
    perf_begin mainui_return

    # Merge the last game launched into the recent list
    perf_begin mr_recents
    check_hide_recents sync_follows
    perf_end mr_recents

    # The command MainUI left goes to the card before the sync below.
    [ -f /tmp/cmd_to_run.sh ] && mv -f /tmp/cmd_to_run.sh $sysdir/cmd_to_run.sh

    # Flush what MainUI wrote (recents, favourites, system.json). This is the
    # one sync per cycle that check_hide_recents used to provide implicitly.
    # Toward the GameSwitcher it goes on by itself: nothing waits for it.
    perf_dirty
    perf_begin mr_sync
    if [ -f "$sysdir/.runGameSwitcher" ] && [ ! -f "$sysdir/cmd_to_run.sh" ]; then
        sync &
    else
        sync
    fi
    perf_end mr_sync "$perf_dirty_kb"

    # Check if wifi setting changed. Only /tmp (tmpfs) changes here: no
    # second sync (the one above already flushed what MainUI wrote).
    if [ $(sysjson_get wifi) -ne $wifi_setting ]; then
        : > /tmp/network_changed
        rm -f /tmp/ntp_synced
    fi

    # The menu's last picture stays until the app or the game draws
    perf_begin mr_freemma
    $sysdir/bin/freemma --keep
    perf_end mr_freemma

    set_prev_state "mainui"
    perf_end mainui_return
}

check_game_menu() {
    if [ ! -f /tmp/launch_alt ]; then
        return
    fi

    rm -f /tmp/launch_alt

    if [ ! -f $sysdir/cmd_to_run.sh ]; then
        return
    fi

    launch_game_menu
}

launch_game_menu() {
    log "\n\n:: GLO\n\n"

    cd $sysdir
    ./script/game_list_options.sh
    glo_status=$?

    if [ $glo_status -ne 0 ]; then
        log "\n\n< Back to MainUI\n\n"
        rm -f $sysdir/cmd_to_run.sh 2> /dev/null
        check_off_order "End"
    fi
}

check_game() {
    # Game launch
    if [ -f $sysdir/cmd_to_run.sh ]; then
        launch_game
    fi
}

check_is_game() {
    # Same matches as the former three `echo | grep -q` pipelines (up to 6
    # processes), without forking. `?` mirrors grep's `.` in "/../../Roms/".
    case "$1" in
        *retroarch/cores* | */??/??/Roms/* | */mnt/SDCARD/Roms/*) return 0 ;;
    esac
    return 1
}

notify_resolution_change() {
    killall -SIGUSR1 batmon
    killall -SIGUSR1 keymon
}

change_resolution() {
    res_x=""
    res_y=""

    # Same fields as `cut -d x -f 1` / `-f 2`, without forking
    _res=${1:-$screen_resolution}
    res_x=${_res%%x*}
    _after=${_res#*x}
    res_y=${_after%%x*}
    log "Changing resolution to $res_x x $res_y"

    if [ -x "$sysdir/bin/fbmode" ]; then
        probe=$($sysdir/bin/fbmode --probe 2> /dev/null)
        fb_probe_fields "$probe"
        current_res=$fb_f1
        current_pages=$fb_flast

        # Keep game-side mode changes at the stock two-page layout.
        if [ "$current_res" = "${res_x}x${res_y}" ] && [ "$current_pages" = "2" ]; then
            notify_resolution_change
            return
        fi

        if ! $sysdir/bin/fbmode "${res_x}x${res_y}" --pages 2 \
            --preclear --linger 120 --timeout 500; then
            log "fbmode failed, falling back to fbset"
            bootScreen clear
            fbset -g "$res_x" "$res_y" "$res_x" "$((res_y * 2))" 32
        fi
    else
        bootScreen clear
        fbset -g "$res_x" "$res_y" "$res_x" "$((res_y * 2))" 32
    fi

    notify_resolution_change
}

launch_game() {
    perf_begin game_prepare
    log "\n:: Launch game"
    fast_boot_end # before the game sets a clock of its own
    rm -f /tmp/.forceKillRetroarch
    read_file_to cmd $sysdir/cmd_to_run.sh
    read_file_to TZ_VALUE "$sysdir/config/.tz"

    # Saved Games (Open MainUI) loads the chosen state through the auto
    # slot: it leaves /tmp/force_auto_load_state on its way out. The
    # GameSwitcher screenshot shows the auto save as it was, not that state.
    # keymon's "Resume last game" from MainUI leaves the same flag but
    # really loads the auto save, so it marks itself with resume_last_game.
    launch_screen_shot=""
    read_file_to _lg_prev /tmp/prev_state
    if [ -f /tmp/force_auto_load_state ] && [ ! -f /tmp/resume_last_game ] &&
        [ "$_lg_prev" = "mainui" ]; then
        launch_screen_shot="no_screenshot"
    fi
    rm -f /tmp/resume_last_game

    is_game=0
    rompath=""
    romext=""
    romcfgpath=""
    retroarch_core=""
    full_resolution_path=""
    launch_script=""

    start_audioserver
    save_settings

    # Single-line command (the normal case): parse with parameter expansion
    # instead of echo|awk/grep pipelines. Multi-line input keeps the old
    # awk-based parsing, whose per-line output the expansions do not mimic.
    cmd_single_line=1
    case "$cmd" in *"
"*) cmd_single_line=0 ;; esac

    if check_is_game "$cmd"; then
        # Extract rom path: text after the first `" "`, minus the last char
        _after=${cmd#*\"\ \"}
        if [ $cmd_single_line -eq 1 ] && [ "$_after" != "$cmd" ]; then
            rompath=${_after%?}
        else
            rompath=$(echo "$cmd" | awk '{ st = index($0,"\" \""); print substr($0,st+3,length($0)-st-3)}')
        fi

        # An earlier launch escaped the $ of the path (\$, "Handle dollar sign"
        # below), and the backtick: the file name has no such backslash.
        case "$rompath" in *'\$'* | *'\`'*) rompath=$(printf '%s\n' "$rompath" | sed 's/\\\$/$/g; s/\\`/`/g') ;; esac

        # Check for custom launch script ("script:rom")
        case "$rompath" in
            *:*)
                launch_script=${rompath%%:*}
                _after=${rompath#*:}
                rompath=${_after%%:*}
                echo "LD_PRELOAD=/mnt/SDCARD/miyoo/app/../lib/libpadsp.so \"$launch_script\" \"$rompath\"" > $sysdir/cmd_to_run.sh
                ;;
        esac

        orig_path="$rompath"
        # Extension of the file name, lowercased (tr only if needed)
        _base=${rompath##*/}
        romext=${_base##*.}
        case "$romext" in *[A-Z]*) romext=$(echo "$romext" | tr 'A-Z' 'a-z') ;; esac

        if [ "$romext" != "miyoocmd" ]; then
            # Resolve real path
            if [ -f "$rompath" ]; then
                rompath=$(realpath "$rompath")
            fi

            # Update cmd_to_run with resolved path
            if [ "$rompath" != "$orig_path" ]; then
                temp=""
                if [ $cmd_single_line -eq 1 ] &&
                    { IFS= read -r temp < $sysdir/cmd_to_run.sh || [ -n "$temp" ]; }; then
                    cmd_with_rom_path "$temp" "$rompath"
                    cmd_replaced=$cmd_with_rom
                else
                    temp=$(cat $sysdir/cmd_to_run.sh)
                    cmd_replaced=$(echo "$temp" | rev | sed 's/^"[^"]*"//g' | rev)"\"$rompath\""
                fi
                echo "$cmd_replaced" > $sysdir/cmd_to_run.sh
            fi

            # Game config path (dirname / basename without forking)
            case "$rompath" in
                */*) _dir=${rompath%/*}; [ -z "$_dir" ] && _dir=/ ;;
                *) _dir=. ;;
            esac
            _base=${rompath##*/}
            _name=${_base%".$romext"}
            [ -z "$_name" ] && _name=$_base
            romcfgpath="$_dir/.game_config/$_name.cfg"
            log "rompath: $rompath (ext: $romext)"
            log "romcfgpath: $romcfgpath"
            is_game=1
        fi
    fi

    play_activity_pid=""
    services_kill_pid=""
    if [ $is_game -eq 1 ]; then
        playActivity start "$rompath" &
        play_activity_pid=$!
    fi

    full_resolution_path="$(get_full_resolution_path)"

    if [ -z "$launch_script" ]; then
        # First double-quoted field of the command
        if [ $cmd_single_line -eq 0 ]; then
            launch_script=$(echo "$cmd" | awk -F'"' '{print $2}')
        else
            case "$cmd" in
                *\"*) _after=${cmd#*\"}; launch_script=${_after%%\"*} ;;
                *) launch_script="" ;;
            esac
        fi
    fi

    if [ $is_game -eq 1 ]; then
        if [ -f "$launch_script" ] && grep -q '.retroarch/cores' "$launch_script"; then
            # Override core if needed
            override_game_core "$romcfgpath" "$launch_script"
        fi

        # Handle dollar sign. The former `grep -q "\$"` matched every line
        # (regex end-of-line), so cmd_to_run.sh was rewritten on each launch.
        # The backtick too: between two of them the shell ran the name.
        if case "$rompath" in *'$'* | *'`'*) true ;; *) false ;; esac; then
            temp=$(cat $sysdir/cmd_to_run.sh)
            # Unescaped first: a command escaped by an earlier launch is not escaped twice.
            echo "$temp" | sed 's/\\\$/$/g; s/\\`/`/g; s/\$/\\$/g; s/`/\\`/g' > $sysdir/cmd_to_run.sh
        fi

        # Kill services while remaining launch preparation continues (not on
        # the Mini: it has no Wi-Fi, so none can be running).
        if [ "$HAS_AXP" = 1 ] && [ ! -f $sysdir/config/.keepServicesAlive ]; then
            # Tells the boot-time network bring-up (still running in the
            # background when a game resumes at boot) not to start them.
            # Syncthing is asked to stop (it closes its database) and is
            # killed if it is still there after 2 s: the wait below holds
            # the game until it is gone. With a plain TERM and no wait, a
            # busy Syncthing (a big first scan) was found still running
            # with the device stuck on LOADING (128 MB of RAM).
            : > /tmp/services_paused_in_game
            {
                killall -9 dropbear bftpd filebrowser telnetd smbd
                # pgrep also matches syncthing.sh: then stop finds nothing.
                if pgrep syncthing > /dev/null; then
                    $sysdir/script/network/syncthing.sh stop
                fi
            } 2> /dev/null &
            services_kill_pid=$!
            # Services stopped: Wi-Fi power save back on for the game
            # (start_services_outside_game sets it again afterwards).
            $sysdir/script/network/wifi_power_save.sh auto &
        fi
    fi

    # Prevent quick switch loop
    rm -f /tmp/quick_switch /tmp/force_auto_load_state 2> /dev/null

    if [ -f $sysdir/config/.logging ]; then
        read_file_to _launch_log_cmd $sysdir/cmd_to_run.sh
        log "----- COMMAND:\n$_launch_log_cmd"
    fi

    if [ $is_game -eq 0 ] || [ -f "$rompath" ]; then
        if [ "$romext" == "miyoocmd" ]; then
            /mnt/SDCARD/.tmp_update/script/remove_last_recent_entry.sh
            emupath=$(dirname $(echo "$cmd" | awk '{ gsub(/"/, "", $2); st = index($2,".."); if (st) { print substr($2,0,st) } else { print $2 } }'))
            cd "$emupath"
            chmod a+x "$rompath"
            "$rompath" "$rompath" "$emupath"
            retval=$?
        else
            # Change resolution if needed
            if [ -f /tmp/new_res_available ] && [ -f "$full_resolution_path" ]; then
                log "Found full_resolution file, changing resolution to 560p"
                change_resolution
            fi

            if [ $is_game -eq 1 ] && [ ! -f /tmp/new_res_available ]; then
                show_launch_screen "LOADING" "$launch_screen_shot"
                sync
            fi

            # GAME LAUNCH
            cd /mnt/SDCARD/RetroArch
            force_retroarch_cfg
            remap_keep_disabled /mnt/SDCARD/Saves/CurrentProfile/config/remaps

            # Finish launch-side work before emulator handoff.
            if [ -n "$services_kill_pid" ]; then
                wait "$services_kill_pid" 2> /dev/null
                services_kill_pid=""
            fi
            if [ -n "$play_activity_pid" ]; then
                wait "$play_activity_pid"
                play_activity_pid=""
            fi

            perf_end game_prepare "${rompath##*/}"
            perf_begin game_run

            # make the cmd_to_run shell env aware of the new timezone
            TZ="$TZ_VALUE" $sysdir/cmd_to_run.sh
            retval=$?

            perf_end game_run "${rompath##*/}"
            perf_begin game_exit

            if [ -f /tmp/new_res_available ]; then
                # infoPanel caches the old geometry and must not survive a mode change.
                killall infoPanel 2>/dev/null
                sleep 0.01
                killall -9 infoPanel 2>/dev/null
                rm -f /tmp/dismiss_info_panel

                if [ -f /tmp/quick_switch ] || [ -f "$sysdir/.runGameSwitcher" ]; then
                    # A handoff is pending. Whoever runs next owns the mode, so
                    # leave the framebuffer alone rather than transitioning to
                    # 640x480 only for the next step to transition away again.
                    log "Handoff pending, preserving framebuffer"
                elif [ -f /tmp/.offOrder ]; then
                    # Shutting down. Nothing after this renders except the
                    # shutdown screen, which reads the live geometry, and
                    # keymon may already have one on screen from deepsleep.
                    # Changing the mode underneath it shears whatever it is
                    # still drawing.
                    log "Shutdown pending, preserving framebuffer"
                elif fb_is_640; then
                    # The app or game left MainUI's resolution: its last picture
                    # stays on the screen until MainUI draws.
                    log "Framebuffer already 640x480/$fb_flast, preserving"
                    # A game started in 752x560 may have changed it by itself:
                    # with three pages nothing else tells keymon and batmon.
                    notify_resolution_change
                else
                    if [ -x "$sysdir/bin/fbmode" ]; then
                        if ! $sysdir/bin/fbmode 640x480 --pages 2 --preclear --no-clear \
                            --linger 150 --timeout 500; then
                            log "fbmode failed returning to MainUI, falling back to fbset"
                            fbset -g 640 480 640 960 32
                        fi
                    fi

                    change_resolution "640x480"
                fi
            fi

            if [ $is_game -eq 1 ] && [ ! -f /tmp/.offOrder ] && [ -f /tmp/.displaySavingMessage ]; then
                rm /tmp/.displaySavingMessage
                show_launch_screen "SAVING"
                sync
            fi
        fi
    else
        if [ -n "$services_kill_pid" ]; then
            wait "$services_kill_pid" 2> /dev/null
            services_kill_pid=""
        fi
        if [ -n "$play_activity_pid" ]; then
            wait "$play_activity_pid"
            play_activity_pid=""
        fi
        retval=404
    fi

    log "cmd retval: $retval"

    forced_retroarch_kill=0
    if [ -f /tmp/.forceKillRetroarch ]; then
        forced_retroarch_kill=1
        rm -f /tmp/.forceKillRetroarch
    fi

    if [ $retval -eq 404 ]; then
        infoPanel --title "File not found" --message "The requested file was not found." --auto
    elif [ $retval -ge 128 ] && [ $retval -ne 143 ] && [ $retval -ne 255 ] && [ $forced_retroarch_kill -eq 0 ]; then
        infoPanel --title "Fatal error occurred" --message "The program exited unexpectedly.\n(Error code: $retval)" --auto
    fi

    launch_game_postprocess $is_game "$launch_script" "$rompath"
}

force_retroarch_cfg() {
    ra_cfg=/mnt/SDCARD/RetroArch/.retroarch/retroarch.cfg
    # The last line of the file as shipped, and where the patch below adds
    # it: seen there without reading the other 3000 lines.
    case "$(tail -c 64 "$ra_cfg" 2> /dev/null)" in
        *"
network_cmd_enable = \"true\"") return ;;
    esac
    if grep -q '^[[:space:]]*network_cmd_enable[[:space:]]*=[[:space:]]*"true"[[:space:]]*$' "$ra_cfg" 2> /dev/null; then
        return
    fi

    # Enable network commands in RetroArch
    cat > /tmp/onion_ra_patch.cfg <<- EOM
network_cmd_enable = "true"
EOM

    $sysdir/script/patch_ra_cfg.sh /tmp/onion_ra_patch.cfg

    rm /tmp/onion_ra_patch.cfg
}

# MENU and POWER reach RetroArch as L3 and R3; the shipped remaps of these
# cores disable them with `input_player1_btn_l3/r3 = "-1"`. RetroArch 1.22
# drops that line when it saves a remap (remap_save_on_exit) for a button
# the core gives no name, so MENU then presses L in mGBA (#354). Put the
# line back before each launch, only where the button has no line at all:
# a button the user remapped to something else is kept.
# The files are read by the shell itself: a grep for each button took about
# 50 ms before every game (robcodedev).
remap_keep_disabled() { # remaps folder
    for _rk in "mGBA:l3 r3" "FCEUmm:l3 r3" "PCSX-ReARMed:l3 r3" \
        "FB Alpha 2012:r3" "FB Alpha 2012 CPS-1:r3" "FB Alpha 2012 CPS-2:r3" \
        "FB Alpha 2012 CPS-3:r3" "FB Alpha 2012 Neo Geo:r3" "FinalBurn Neo:r3"; do
        for _rf in "$1/${_rk%%:*}"/*.rmp; do
            [ -f "$_rf" ] || continue
            _rk_found=""
            while IFS= read -r _rl || [ -n "$_rl" ]; do
                case "$_rl" in input_player1_btn_[lr]3*=*) ;; *) continue ;; esac
                _rl=${_rl%%=*}
                case "${_rl#input_player1_btn_?3}" in *[![:space:]]*) continue ;; esac
                _rl=${_rl#input_player1_btn_}
                _rk_found="$_rk_found ${_rl%"${_rl#??}"}"
            done < "$_rf"
            for _rb in ${_rk#*:}; do
                case "$_rk_found " in *" $_rb "*) continue ;; esac
                [ -n "$(tail -c 1 "$_rf")" ] && echo >> "$_rf"
                echo "input_player1_btn_$_rb = \"-1\"" >> "$_rf"
            done
        done
    done
}

# Emulator folder of a launch script: /mnt/SDCARD/Emu/GBA for
# /mnt/SDCARD/Emu/GBA/launch.sh and /mnt/SDCARD/Emu/GBA/../../x/proxy.sh.
launcher_emu_dir() {
    case "$1" in
        */../*) echo "${1%%/../*}" ;;
        *) echo "${1%/*}" ;;
    esac
}

# Same helpers as in game_list_options.sh, which writes the file.
system_core_file() { # emulator folder (/mnt/SDCARD/Emu/GBA)
    _sc_key=${1#/mnt/SDCARD/}
    _sc_key=$(echo "${_sc_key%/}" | tr '/' '-')
    echo "$sysdir/config/system_cores/$_sc_key"
}

system_default_core() { # emulator folder: the core, or nothing
    _sc_file=$(system_core_file "$1")
    [ -f "$_sc_file" ] || return 0
    head -n 1 "$_sc_file" | tr -d ' \r\n'
}

override_game_core() {
    romcfgpath="$1"
    launch_path="$2"

    retroarch_core=""

    # Determine the appropriate appendconfig
    if [ -f /tmp/reset_game ]; then
        echo -e "savestate_auto_load = \"false\"\nconfig_save_on_exit = \"false\"\n" > /tmp/reset.cfg
        appendconfig="/tmp/reset.cfg"
        rm /tmp/reset_game
    elif [ -f /tmp/force_auto_load_state ]; then
        echo -e "savestate_auto_load = \"true\"\nconfig_save_on_exit = \"false\"\n" > /tmp/auto_load_state.cfg
        appendconfig="/tmp/auto_load_state.cfg"
        rm /tmp/force_auto_load_state
    else
        appendconfig=""
    fi

    # Extract the core name from the ROM's config file
    if [ -f "$romcfgpath" ]; then
        romcfg=$(cat "$romcfgpath")
        retroarch_core=$(get_info_value "$romcfg" core)
    fi

    # Else the core chosen for all games of the system (GLO > Game core >
    # All games), if any
    if [ -z "$retroarch_core" ]; then
        retroarch_core=$(system_default_core "$(launcher_emu_dir "$launch_path")")
    fi

    # Check if core override is specified in the ROM's config
    if [ ! -z "$retroarch_core" ]; then
        corepath=".retroarch/cores/$retroarch_core.so"
        log "Overriding core to: $retroarch_core"

        if [ -f "/mnt/SDCARD/RetroArch/$corepath" ]; then
            if [ -z "$appendconfig" ]; then
                # No appendconfig needed
                echo "LD_PRELOAD=$miyoodir/lib/libpadsp.so ./retroarch -v -L \"$corepath\" \"$rompath\"" > $sysdir/cmd_to_run.sh
            else
                # Inject appendconfig directly into the final runtime command
                echo "LD_PRELOAD=$miyoodir/lib/libpadsp.so ./retroarch -v --appendconfig \"$appendconfig\" -L \"$corepath\" \"$rompath\"" > $sysdir/cmd_to_run.sh
            fi
            return 0 # Success
        else
            log "Specified core not found: $corepath"
        fi
    fi

    # Add appendconfig to the launch script if necessary
    if [ ! -z "$appendconfig" ]; then
        # Ours, left by a launch whose cleanup never ran (power lost during
        # the game), go first: replaced below with ".*", which ran to the
        # last quote of the line, they took the core and the ROM with them.
        sed -i 's| --appendconfig "/tmp/reset.cfg"||g; s| --appendconfig "/tmp/auto_load_state.cfg"||g' "$launch_path"
        if grep -q -- "--appendconfig" "$launch_path"; then
            # Update existing appendconfig in the script
            sed -i "s|--appendconfig \"[^\"]*\"|--appendconfig \"$appendconfig\"|g" "$launch_path"
            log "Updated existing appendconfig in launch script: $appendconfig (path: $launch_path)"
        else
            # Inject appendconfig argument into the command
            sed -i "s|./retroarch -v|& --appendconfig \"$appendconfig\"|g" "$launch_path"
            log "Injected appendconfig into launch script: $appendconfig (path: $launch_path)"
        fi
    fi
}

cleanup_appendconfig() {
    launch_path="$1"

    if [ ! -f /tmp/quick_switch ]; then
        # Cleanup `cmd_to_run.sh` by removing any existing appendconfig
        if [ -f "$sysdir/cmd_to_run.sh" ]; then
            cmd=$(cat $sysdir/cmd_to_run.sh)
            # Pattern match instead of two echo|grep pipelines on every game
            # exit (`?` stands for grep's `.`).
            case "$cmd" in
                */tmp/reset?cfg*)
                    echo "$cmd" | sed 's/ --appendconfig \"\/tmp\/reset.cfg\"//g' > $sysdir/cmd_to_run.sh
                    ;;
                */tmp/auto_load_state?cfg*)
                    echo "$cmd" | sed 's/ --appendconfig \"\/tmp\/auto_load_state.cfg\"//g' > $sysdir/cmd_to_run.sh
                    ;;
            esac
        fi
    fi

    # Clean up launch_path: Remove explicit appendconfig paths
    # One grep for the usual case, neither file mentioned (was two).
    if [ -w "$launch_path" ] && grep -qE '/tmp/(reset|auto_load_state).cfg' "$launch_path"; then
        if grep -q '/tmp/reset.cfg' "$launch_path"; then
            sed -i 's| --appendconfig "/tmp/reset.cfg"||g' "$launch_path"
            log "Removed /tmp/reset.cfg from $launch_path"
        elif grep -q '/tmp/auto_load_state.cfg' "$launch_path"; then
            sed -i 's| --appendconfig "/tmp/auto_load_state.cfg"||g' "$launch_path"
            log "Removed /tmp/auto_load_state.cfg from $launch_path"
        fi
    fi
}

# After a game closed by keymon's "Low battery: save and quit" (/tmp/.lowBat):
# shut down only if the battery is still at that level (+2 %: the reading
# rises a little once the game's load is gone) and not charging. The flag
# stays in /tmp until a reboot, so a charge in between used to be ignored and
# the next game's exit shut the device down. No reading: shut down, as before.
low_battery_shutdown_due() {
    _lb_charging=0
    if [ "$DEVICE_ID" = "$MODEL_MM" ]; then
        _lb_charging=$(cat /sys/devices/gpiochip0/gpio/gpio59/value 2> /dev/null)
    elif [ "$HAS_AXP" = 1 ]; then
        _lb_axp=$(axp 0 2> /dev/null | cut -d':' -f2)
        case $_lb_axp in
            '' | *[!0-9a-fA-F]*) ;;
            *) [ $((0x$_lb_axp & 0x4)) -eq 4 ] && _lb_charging=1 ;;
        esac
    fi
    [ "$_lb_charging" = 1 ] && return 1
    _lb_pct=$(cat /tmp/percBat 2> /dev/null)
    case $_lb_pct in '' | *[!0-9]*) return 0 ;; esac
    _lb_at=$(cat "$sysdir/config/battery/exitAt" 2> /dev/null)
    case $_lb_at in '' | *[!0-9]*) _lb_at=4 ;; esac
    _lb_at=${_lb_at#"${_lb_at%%[!0]*}"}; _lb_at=${_lb_at:-0} # 08 is octal in $(( )): see update_time
    [ "$_lb_pct" -le $((_lb_at + 2)) ]
}

launch_game_postprocess() {
    is_game=$1
    launch_path="$2"
    rompath="$3"

    # Flush what the game/app wrote (saves, configs) once, now that it exited
    sync

    # Reset CPU frequency
    echo ondemand > /sys/devices/system/cpu/cpu0/cpufreq/scaling_governor

    # Reset flags
    rm /tmp/stay_awake /tmp/video_playing 2> /dev/null

    # TIMER END + SHUTDOWN CHECK
    if [ $is_game -eq 1 ]; then
        cd $sysdir
        playActivity stop "$rompath"

        # Collections shown (Tweaks > Manage consoles): the game leaves its
        # "Never played" folder, before the menu reads the list again
        [ -f /mnt/SDCARD/Emu/Collections/config.json ] &&
            $sysdir/script/collections.sh played "$rompath"

        # Remove appended configs
        cleanup_appendconfig "$launch_path"

        if [ -f /tmp/.lowBat ]; then
            if low_battery_shutdown_due; then
                bootScreen lowBat
                sleep 3
                touch /tmp/.offOrder
            else
                # Charged (or on the charger) since keymon set it: the flag
                # stayed in /tmp and shut the device down after a later game.
                log "Low battery flag dropped: charging or above the save-and-quit level"
                rm -f /tmp/.lowBat
            fi
        fi

        # Reset networking if needed
        rm -f /tmp/services_paused_in_game
        # (with Wi-Fi off nothing was stopped, and nothing has to start)
        if [ ! -f "$sysdir/config/.keepServicesAlive" ] &&
            [ "$(sysjson_get wifi)" = 1 -o -f "$sysdir/config/.hotspotState" ]; then
            for service in smbd http ssh ftp telnet syncthing; do
                if [ -f "$sysdir/config/.${service}State" ]; then
                    touch /tmp/network_changed
                    break
                fi
            done
        fi

        set_prev_state "game"
        perf_end game_exit "${rompath##*/}"
        check_off_order "End_Save"
    else
        set_prev_state "app"
        check_off_order "End"
    fi
}

# `read_file_to var file`: var=$(cat file) with shell builtins (no fork):
# lines joined with newlines, trailing newlines removed, empty when the
# file cannot be read. Used twice before every game launch.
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

# Single-line launch command with its trailing quoted field (the ROM path)
# replaced by "$2", in cmd_with_rom. Same result as the multi-line
# fallback `echo "$1" | rev | sed 's/^"[^"]*"//g' | rev` plus "\"$2\"",
# without its four processes on every launch whose path realpath changes
# (MainUI paths contain ../../Roms).
cmd_with_rom_path() {
    _cwr=$1
    case "$_cwr" in
        *\")
            _cwr_open=${_cwr%\"}
            case "$_cwr_open" in *\"*) _cwr=${_cwr_open%\"*} ;; esac
            ;;
    esac
    cmd_with_rom=$_cwr"\"$2\""
}

get_full_resolution_path() {
    [ -f /tmp/new_res_available ] || return 0

    # Read cmd_to_run.sh with builtins (it may have been rewritten since
    # launch_game read it). For a single-line command, answer with parameter
    # expansion; otherwise use the original grep/cut/sed code below.
    _frp_cmd=""
    _frp_lines=0
    while IFS= read -r _frp_line || [ -n "$_frp_line" ]; do
        _frp_lines=$((_frp_lines + 1))
        _frp_cmd=$_frp_line
    done < $sysdir/cmd_to_run.sh

    if [ $_frp_lines -eq 1 ]; then
        case "$_frp_cmd" in
            */mnt/SDCARD/App/*)
                # ----- App launch: 2nd space-separated field, first ';'
                # replaced by /full_resolution (was cut -d' ' -f2 | sed)
                case "$_frp_cmd" in
                    *" "*) _frp_f=${_frp_cmd#* }; _frp_f=${_frp_f%% *} ;;
                    *) _frp_f=$_frp_cmd ;;
                esac
                case "$_frp_f" in
                    *";"*) _frp_f="${_frp_f%%;*}/full_resolution${_frp_f#*;}" ;;
                esac
                echo "$_frp_f"
                ;;
            */mnt/SDCARD/Roms/PORTS/*)
                # ----- Port launch: from the first PORTS path to the last
                # ".port" (greedy, like grep -o)
                _frp_f=${_frp_cmd#*/mnt/SDCARD/Roms/PORTS}
                case "$_frp_f" in
                    *.port*)
                        _frp_f="/mnt/SDCARD/Roms/PORTS${_frp_f%.port*}.port"
                        if grep -qF "FullResolution=1" "$_frp_f"; then
                            echo "/tmp/new_res_available"
                        fi
                        ;;
                esac
                ;;
            *)
                # ----- Everything else: from the first '"' to the last
                # 'launch.sh"', quotes removed, first launch.sh replaced
                _frp_f=""
                case "$_frp_cmd" in
                    *\"*)
                        _frp_m=${_frp_cmd#*\"}
                        case "$_frp_m" in
                            *'launch.sh"'*)
                                # Unquoted, the '"' escaped: with quotes inside
                                # "${x%...}", BusyBox 1.20.2 ash (the firmware's)
                                # took them as plain characters, cut nothing and
                                # the 752x560 switch never happened (Mini v4, Flip)
                                _frp_f=${_frp_m%launch.sh\"*}launch.sh
                                while :; do
                                    case "$_frp_f" in
                                        *\"*) _frp_f="${_frp_f%%\"*}${_frp_f#*\"}" ;;
                                        *) break ;;
                                    esac
                                done
                                _frp_f="${_frp_f%%launch.sh*}full_resolution${_frp_f#*launch.sh}"
                                ;;
                        esac
                        ;;
                esac
                echo "$_frp_f"
                ;;
        esac
        return 0
    fi

    if [ -f /tmp/new_res_available ]; then
        # Check if the program to be launched supports 560p
        # Different programs need different checks (Apps vs Ports vs the rest)
        if grep -qF "/mnt/SDCARD/App/" $sysdir/cmd_to_run.sh; then
            # ----- App launch ----- #

            echo "$(cat $sysdir/cmd_to_run.sh | cut -d' ' -f 2 | sed 's/;/\/full_resolution/')"

        elif grep -qF "/mnt/SDCARD/Roms/PORTS/" $sysdir/cmd_to_run.sh; then
            # ----- Port launch ----- #

            dot_port_path=$(grep -o '\/mnt\/SDCARD\/Roms\/PORTS.*\.port' $sysdir/cmd_to_run.sh)

            if grep -qF "FullResolution=1" "$dot_port_path"; then
                # Look for FullResolution=1 in the .port file
                # set full_resolution_path to a file that will always exist
                echo "/tmp/new_res_available"
            fi

        else
            # ----- Everything else ----- #
            echo "$(grep -o '".*launch\.sh"' $sysdir/cmd_to_run.sh | sed 's/"//g; s/launch\.sh/full_resolution/')"
        fi
    fi
}

is_running() {
    process_name="$1"
    pgrep "$process_name" > /dev/null
}

get_info_value() {
    # Same result as the former echo | grep "$2\b" | awk | awk | tr pipeline:
    # for each line containing KEY at a word boundary, the text between the
    # first two double quotes of the part between the first and second '=',
    # all concatenated. Shell builtins only.
    _giv_out=""
    while IFS= read -r _giv_line || [ -n "$_giv_line" ]; do
        _giv_rest=$_giv_line
        _giv_match=0
        while :; do
            case "$_giv_rest" in
                *"$2"*) ;;
                *) break ;;
            esac
            _giv_rest=${_giv_rest#*"$2"}
            case "$_giv_rest" in
                [A-Za-z0-9_]*) ;;
                *) _giv_match=1; break ;;
            esac
        done
        [ $_giv_match -eq 1 ] || continue
        case "$_giv_line" in
            *=*) ;;
            *) continue ;;
        esac
        _giv_f=${_giv_line#*=}
        _giv_f=${_giv_f%%=*}
        case "$_giv_f" in
            *\"*)
                _giv_f=${_giv_f#*\"}
                _giv_out="$_giv_out${_giv_f%%\"*}"
                ;;
        esac
    done << EOF_GIV
$1
EOF_GIV
    echo -n "$_giv_out"
}

check_switcher() {
    # Kids Mode: back to its launcher, never the GameSwitcher (the parent's
    # recent games).
    if kids_mode_armed; then
        rm -f "$sysdir/.runGameSwitcher" /tmp/quick_switch
    fi
    if [ -f $sysdir/.runGameSwitcher ]; then
        launch_switcher
    elif [ -f /tmp/quick_switch ]; then
        # Quick switch
        rm -f /tmp/quick_switch
    else
        # Return to MainUI
        rm $sysdir/cmd_to_run.sh 2> /dev/null
        sync
        # Still there: the card can't be written to any more (the kernel
        # makes it read-only after a card or FAT error). check_main_ui would
        # skip MainUI and check_game start the same app or game again at
        # once, forever, with nothing saved (tester report, 4.5.1 beta 3).
        [ -f $sysdir/cmd_to_run.sh ] && sd_read_only_stop
    fi

    check_off_order "End"
}

# The card is read-only until the next start: say so, then turn off (a
# restart would open the same app once more: B leaves it normally then).
sd_read_only_stop() {
    log "SD card: cmd_to_run.sh can't be removed (read-only card): turning off"
    infoPanel --title "SD card is read-only" --message "The SD card can't be written to:\nnothing can be saved.\nThe console will now turn off.\nCheck the card on a PC:\nWindows: Properties > Tools > Check\nMac: Disk Utility > First Aid" --ok
    shutdown
}

launch_switcher() {
    log "\n:: Launch switcher"
    perf_begin switcher_prepare
    cd $sysdir

    # GameSwitcher owns its framebuffer requirement: a game exiting toward it
    # leaves the mode alone, so this is the only place 752x560 is established.
    if [ -f /tmp/new_res_available ] && [ -x "$sysdir/bin/fbmode" ]; then
        # --probe: WxH virtual WxH bpp N line_length N pages N
        probe=$($sysdir/bin/fbmode --probe 2> /dev/null)
        fb_probe_fields "$probe"
        current_res=$fb_f1
        current_virtual=$fb_f3
        current_bpp=$fb_f5
        current_pages=$fb_flast

        if [ "$current_res" = "752x560" ] &&
           [ "$current_virtual" = "752x1120" ] &&
           [ "$current_bpp" = "32" ] &&
           [ "$current_pages" = "2" ]; then
            log "Framebuffer already 752x560/2, preserving"
        else
            if ! $sysdir/bin/fbmode 752x560 --pages 2 --preclear --no-clear \
                --linger 150 --timeout 500; then
                log "fbmode failed before GameSwitcher, falling back to fbset"
                fbset -g 752 560 752 1120 32
            fi
            notify_resolution_change
        fi
    fi

    start_audioserver
    perf_end switcher_prepare
    perf_begin switcher_session
    LD_PRELOAD="$miyoodir/lib/libpadsp.so" gameSwitcher
    perf_end switcher_session
    rm $sysdir/.runGameSwitcher
    set_prev_state "switcher"
    sync
}

restore_romwinidx() {
    if [ -f "$romwinidx_sd" ]; then
        cp -f "$romwinidx_sd" "$romwinidx_device"
        log "romwinidx: restored from SD"
    else
        rm -f "$romwinidx_device"
    fi
}

restore_console_position() {
    if [ -f "$console_position_flag" ] && [ -f "$console_position_sd" ]; then
        cp -f "$console_position_sd" "$console_position_tmp"
        log "console position: restored from SD"
    fi
}

save_console_position() {
    if [ -f "$console_position_flag" ] && [ -f "$console_position_tmp" ]; then
        cp -f "$console_position_tmp" "$console_position_sd"
        log "console position: saved to SD"
    else
        rm -f "$console_position_sd"
    fi
}

save_romwinidx() {
    if [ -f "$romwinidx_device" ]; then
        cp -f "$romwinidx_device" "$romwinidx_sd"
        log "romwinidx: saved to SD"
    else
        rm -f "$romwinidx_sd"
    fi
    sync
}

# Waits until bootScreen has drawn (0.2 to 0.3 s on a Mini+) and ended: a
# fixed second was waited before (robcodedev). That second is still the most
# it takes, so a bootScreen that hangs cannot keep the console on.
wait_boot_screen() { # bootScreen's pid
    _wbs=0
    while [ $_wbs -lt 20 ] && kill -0 "$1" 2> /dev/null; do
        sleep 0.05
        _wbs=$((_wbs + 1))
    done
}

# Kids Mode: keymon turns the backlight off as soon as POWER goes down, so
# that nothing half drawn is seen when its programs are stopped, and nobody
# turned it on again: the shutdown screen was drawn in the dark (Veuks). Lit
# once it is on screen, but not when the standby ran out (keymon's flag).
kids_mode_light_off_screen() {
    kids_mode_armed || return 0
    [ -f /tmp/dark_shutdown ] && return 0
    _kl_level=$(sysjson_get brightness)
    case "$_kl_level" in '' | *[!0-9]*) _kl_level=7 ;; esac
    awk "BEGIN { print int(3 * exp(0.350656 * $_kl_level) + 0.5) }" \
        > /sys/class/pwm/pwmchip0/pwm0/duty_cycle
}

check_off_order() {
    if [ -f /tmp/.offOrder ]; then
        log "power-off ordered ($1)"
        touch /tmp/shutting_down
        save_console_position
        # Copy system.json (volume, brightness, display colours...) to this
        # device's settings on the SD card now, as a game launch does
        # (robcodedev). bin/shutdown moves it there too, but only as its
        # last step: settings changed since the last game could be missing
        # from the card after a shutdown, and then on another device.
        save_settings
        save_romwinidx

        #EmuDeck - CheckOff scripts
        run_scripts_in "$sysdir/checkoff"

        bootScreen "$1" &
        wait_boot_screen $!
        kids_mode_light_off_screen
        shutdown
    fi
}

recentlist=/mnt/SDCARD/Roms/recentlist.json
recentlist_hidden=/mnt/SDCARD/Roms/recentlist-hidden.json
# Next to the lists, not in /tmp: from there the mv below was a copy onto the
# card, and a power loss during it left a cut list in place of the whole one.
recentlist_temp=/mnt/SDCARD/Roms/recentlist-temp.json

check_hide_recents() { # sync_follows: the caller syncs next
    # Global sync only when a list was actually moved (it used to run
    # unconditionally, twice per MainUI cycle).
    # Hide recents on
    if [ ! -f $sysdir/config/.showRecents ]; then
        # Hide recents by removing the json file
        if [ -f $recentlist ] && [ ! -f $recentlist_hidden ] &&
            [ "$(wc -l < $recentlist)" -le 250 ] 2> /dev/null; then
            # Nothing to merge (Open MainUI renames the hidden list back at
            # each start) and nothing to cut: one rename, not a copy with
            # its own flush. 40 ms less at each exit from the menu. A full
            # list of 200 too: it is cut to 200 again only past 250, or it
            # would be copied at every exit.
            mv -f $recentlist $recentlist_hidden
            [ "$1" = sync_follows ] || sync
        elif [ -f $recentlist ]; then
            # The list it came from goes only once the merged one is written
            # and renamed: a full or read-only card (head's write or the mv
            # failed) lost the recent games.
            # A game already in the hidden list leaves its older line, or one
            # game started many times pushed the others past the 200th. Not
            # after Y: Game List Options removes the first line when it is
            # left, and the older one is then the only one of that game.
            if { if [ -f $recentlist_hidden ] && [ ! -f /tmp/launch_alt ]; then
                awk '{
                    rom = launch = ""
                    if (match($0, /"rompath": *"[^"]*"/)) rom = substr($0, RSTART + 10, RLENGTH - 10)
                    if (match($0, /"launch": *"[^"]*"/)) launch = substr($0, RSTART + 9, RLENGTH - 9)
                    sub(/^ */, "", rom); sub(/^ */, "", launch)
                    if (rom != "" && seen[rom launch]++) next
                    print
                }' $recentlist $recentlist_hidden
            else
                cat $recentlist $recentlist_hidden 2>/dev/null
            fi; } | head -n 200 > $recentlist_temp &&
                sync && mv -f $recentlist_temp $recentlist_hidden; then
                rm -f $recentlist
            else
                rm -f $recentlist_temp
            fi
            [ "$1" = sync_follows ] || sync
        fi
    else
        # Restore recentlist
        if [ -f $recentlist_hidden ]; then
            if cat $recentlist $recentlist_hidden 2>/dev/null | head -n 200 > $recentlist_temp &&
                sync && mv -f $recentlist_temp $recentlist; then
                rm -f $recentlist_hidden
            else
                rm -f $recentlist_temp
            fi
            [ "$1" = sync_follows ] || sync
        fi
    fi
}

# batmon is started once, at boot, and nothing started it again: ended (a
# crash, out of memory) the battery level stood still, with no low battery
# warning and no save and shutdown before the battery ran out. A process
# stopped for a standby (SIGSTOP) is still there and is left alone.
# Its pid's name is read first, no program started (as ensure_keymon).
check_batmon() {
    if [ -n "$batmon_pid" ] && [ -r "/proc/$batmon_pid/comm" ]; then
        read -r _batmon_comm 2> /dev/null < "/proc/$batmon_pid/comm"
        [ "$_batmon_comm" = "batmon" ] && return
    fi
    pidof batmon > /dev/null && return
    log "batmon was not running: started again"
    batmon &
    batmon_pid=$!
}

mainui_target=$miyoodir/app/MainUI

# Display colours from system.json (0..20) to the display driver, as Open
# MainUI's Settings > Display sets them: lumination + 35, hue * 5,
# saturation * 5, (contrast + 15) * 2. A value missing or out of range gets
# the model's default, as in res/miyoo<ID>_system.json and Open MainUI 1.1.1
# rc9: lumination 7 on the Mini, 10 on the Mini+ and Flip; the others 10.
# Lumination 7 on every model put a Flip darker than its default.
restore_display_colours() {
    _node=${MI_DISP_NODE:-/proc/mi_modules/mi_disp/mi_disp0}
    if [ ! -e "$_node" ]; then
        log "display colours: $_node missing, not restored"
        return 1
    fi
    _l=$(sysjson_get lumination)
    _h=$(sysjson_get hue)
    _s=$(sysjson_get saturation)
    _c=$(sysjson_get contrast)
    for _v in l h s c; do
        eval "_x=\$_$_v"
        case "$_x" in
            '' | *[!0-9]*) _x=-1 ;;
            *) _x=${_x#"${_x%%[!0]*}"}; _x=${_x:-0} ;; # 08 is octal in $(( )): see update_time
        esac
        if [ "$_x" -lt 0 ] || [ "$_x" -gt 20 ]; then
            _x=10
            [ "$_v" = l ] && [ "$DEVICE_ID" = "$MODEL_MM" ] && _x=7
        fi
        eval "_$_v=\$_x"
    done
    # csc <device> <matrix 3 = BT709> <contrast> <hue> <luma> <saturation> <sharpness> <gain>
    if ! echo "csc 0 3 $(((_c + 15) * 2)) $((_h * 5)) $((_l + 35)) $((_s * 5)) 0 0" > "$_node"; then
        log "display colours: could not be written"
        return 1
    fi
    log "display colours restored: lumination $_l, hue $_h, saturation $_s, contrast $_c"
}

# Open MainUI is external code that changes often: a version that can't read
# a setting, or crashes as it starts, made runtime.sh start it again forever
# (a black screen, a global sync and a mode change each time) and only a PC
# could fix the card. Three exits within MAINUI_QUICK_CS of starting, in a
# row, with nothing asked of runtime.sh (no command to run, no GameSwitcher,
# no shutdown: keymon always leaves one of those before it kills MainUI)
# switch to the stock MainUI, which the MainUI wrapper starts while
# mainui-test/DISABLED exists. Deleting that file tries Open MainUI again.
# Open MainUI also ends by itself to start again (a language change that
# needs other fonts): it then leaves mainui-return.json and no command. One
# written since this start (newer than MAINUI_START_STAMP) is such an exit;
# an older one was left by a MainUI that ended before it could take it.
MAINUI_HANDOFF_DIR=/tmp
MAINUI_START_STAMP=/tmp/mainui_started
MAINUI_CRASH_COUNT=/tmp/mainui_quick_exits
MAINUI_CRASH_LIMIT=3
MAINUI_QUICK_CS=300

# keymon closes MainUI at the first MENU press and still waits for a second
# one (0.3 s from the press: GameSwitcher or the last game). Nothing starts,
# and the recent list is not touched, until it has decided. 2 s at most, in
# case keymon ended meanwhile.
menu_press_wait() {
    _mw=0
    while [ -f "$MAINUI_HANDOFF_DIR/.menu_press_wait" ] && [ $_mw -lt 200 ]; do
        _mw=$((_mw + 1))
        usleep 10000
    done
    [ $_mw -lt 200 ] || rm -f "$MAINUI_HANDOFF_DIR/.menu_press_wait"
}

mainui_check_crash_loop() { # how long MainUI ran, in 1/100 s
    if [ -f "$MAINUI_HANDOFF_DIR/cmd_to_run.sh" ] || [ -f "$sysdir/cmd_to_run.sh" ] ||
        [ -f "$sysdir/.runGameSwitcher" ] || [ -f "$MAINUI_HANDOFF_DIR/.offOrder" ] ||
        [ "$MAINUI_HANDOFF_DIR/mainui-return.json" -nt "$MAINUI_START_STAMP" ] ||
        [ "${1:-$MAINUI_QUICK_CS}" -ge "$MAINUI_QUICK_CS" ] 2> /dev/null; then
        [ ! -f "$MAINUI_CRASH_COUNT" ] || rm -f "$MAINUI_CRASH_COUNT"
        return 0
    fi

    read_file_to _mc_n "$MAINUI_CRASH_COUNT"
    case "$_mc_n" in '' | *[!0-9]*) _mc_n=0 ;; esac
    _mc_n=${_mc_n#"${_mc_n%%[!0]*}"}; _mc_n=${_mc_n:-0} # 08 is octal in $(( )): see update_time
    _mc_n=$((_mc_n + 1))
    if [ $_mc_n -lt "$MAINUI_CRASH_LIMIT" ]; then
        echo "$_mc_n" > "$MAINUI_CRASH_COUNT"
        return 0
    fi
    rm -f "$MAINUI_CRASH_COUNT"

    _mc_dir="$sysdir/mainui-test"
    if [ -f "$_mc_dir/DISABLED" ] || [ ! -x "$_mc_dir/stock/MainUI-$DEVICE_ID-$mainui_mode" ]; then
        # Already on the stock MainUI, or none to fall back to: at least
        # don't spin (each start costs a sync and a mode change).
        log "MainUI keeps exiting at start, no fallback left"
        sleep 5
        return 1
    fi

    log "Open MainUI exited at start $_mc_n times in a row: using the stock MainUI"
    touch "$_mc_dir/DISABLED" 2> /dev/null # not `: >` (see check_sd_card)
    sync
    infoPanel --title "MAINUI" --message "Open MainUI could not start.\nThe original MainUI is used instead.\n \nTo try Open MainUI again, delete\n.tmp_update/mainui-test/DISABLED\nfrom the SD card." --ok
}

# Read one top-level value from system.json with shell builtins (jsonval is a
# separate process per call). system.json keeps one key per line, as the sed
# edits in load_settings already assume. Falls back to jsonval whenever the
# line is not a plain `"key": value`, e.g. escaped characters.
sysjson_get() {
    _sj_val=""
    _sj_found=0
    if [ -f /appconfigs/system.json ]; then
        while IFS= read -r _sj_line || [ -n "$_sj_line" ]; do
            # trim leading blanks
            _sj_line=${_sj_line#"${_sj_line%%[!	 ]*}"}
            case "$_sj_line" in
                \"$1\":*)
                    _sj_val=${_sj_line#*:}
                    _sj_val=${_sj_val#"${_sj_val%%[!	 ]*}"}
                    _sj_val=${_sj_val%"${_sj_val##*[!	 ]}"}
                    _sj_val=${_sj_val%,}
                    _sj_val=${_sj_val%"${_sj_val##*[!	 ]}"}
                    case "$_sj_val" in
                        \"*\") _sj_val=${_sj_val#\"}; _sj_val=${_sj_val%\"} ;;
                    esac
                    _sj_found=1
                    break
                    ;;
            esac
        done < /appconfigs/system.json
    fi
    case "$_sj_val" in
        *\\* | *\"* | *[{}[]*) _sj_found=0 ;;
    esac
    if [ $_sj_found -eq 1 ] && [ -n "$_sj_val" ]; then
        echo "$_sj_val"
    else
        /customer/app/jsonval "$1"
    fi
}

# Split `fbmode --probe` output ("WxH virtual WxH bpp N line_length N pages N")
# into fb_f1, fb_f3, fb_f5 and fb_flast without forking (was 2-4 echo|awk
# or echo|cut pipelines per call). Word splitting only; globbing is disabled
# while the fields are assigned.
fb_probe_fields() {
    fb_f1=""
    fb_f3=""
    fb_f5=""
    fb_flast=""
    set -f
    # shellcheck disable=SC2086
    set -- $1
    set +f
    [ $# -ge 1 ] && fb_f1=$1
    [ $# -ge 3 ] && fb_f3=$3
    [ $# -ge 5 ] && fb_f5=$5
    [ $# -ge 1 ] && eval "fb_flast=\${$#}"
}

# The screen is in 640x480 at 32 bits, whatever its number of pages
fb_is_640() {
    fb_probe_fields "$($sysdir/bin/fbmode --probe 2> /dev/null)"
    [ "$fb_f1" = "640x480" ] && [ "$fb_f5" = "32" ]
}

mount_main_ui() {
    if [ -f $sysdir/config/.showExpert ]; then
        mainui_mode="expert"
    else
        mainui_mode="clean"
    fi
    mainui_srcname="MainUI-$DEVICE_ID-$mainui_mode"

    # Mount root (field 4) of the last mountinfo line mentioning the MainUI
    # path, basename only: same result as the former
    # cat | grep | cut | basename pipeline, read with shell builtins.
    mainui_mount=""
    while read -r _mi_id _mi_parent _mi_dev _mi_root _mi_rest; do
        case "$_mi_id $_mi_parent $_mi_dev $_mi_root $_mi_rest" in
            *"$mainui_target"*) mainui_mount=${_mi_root##*/} ;;
        esac
    done < /proc/self/mountinfo

    if [ "$mainui_mount" != "$mainui_srcname" ]; then
        if mount | grep -q "$mainui_target"; then
            umount $mainui_target 2> /dev/null
        fi

        if [ ! -f $mainui_target ]; then
            touch $mainui_target
        fi

        mount -o bind "$sysdir/bin/$mainui_srcname" $mainui_target
    fi
}

# Called at each try of the two waits for the screen driver below. While
# audioserver is in its 2 s wait on /dev/mi_sys (see skip_mi_wait), mi_fb0 is
# not ready either: a Mini v4 lost 2 s here at every normal boot (robcodedev).
free_fb_driver() { # tries so far
    [ $(($1 % 5)) -eq 2 ] && skip_mi_wait display
    return 0
}

#
#   attempts to retrieve the physical screen resolution from mi_fb module
#   resolution is stored in /tmp/screen_resolution
#   times out after 5 seconds, defaults to 640x480
#
wait_for_fb_driver() {
    # Detection below can now answer from dmesg without ever reading mi_fb0,
    # which removes the implicit barrier the old polling provided. A mode change
    # issued while the LCD driver is still bringing the panel up can be
    # overwritten by the driver's own late init, leaving the panel scanning at a
    # pitch that does not match what was drawn. mi_fb0 publishing its timing is
    # the signal that init finished, so make the barrier explicit and call it
    # before every boot-time mode change.
    fb_wait_attempt=0
    while [ "$fb_wait_attempt" -lt 50 ]; do
        if grep -q 'Current TimingWidth=' /proc/mi_modules/fb/mi_fb0 2> /dev/null; then
            return 0
        fi
        fb_wait_attempt=$((fb_wait_attempt + 1))
        free_fb_driver "$fb_wait_attempt"
        [ "$fb_wait_attempt" -ne 5 ] || revive_screen_driver
        sleep 0.1
    done
    log "wait_for_fb_driver: timed out waiting for mi_fb0"
    return 1
}

read_mi_fb_resolution() {
    grep 'Current TimingWidth=' /proc/mi_modules/fb/mi_fb0 2> /dev/null | sed 's/Current TimingWidth=\([0-9]*\),TimingWidth=\([0-9]*\),.*/\1x\2/'
}

read_dmesg_resolution() {
    # Match the value attached to the key itself. Splitting the line on "="
    # would pick up any earlier "=" and mis-parse lines carrying both WIDTH
    # and HEIGHT, or a prefix such as "opt=1".
    dmesg 2> /dev/null | awk '
        {
            if (match($0, /FB_TIMM?ING_WIDTH=[0-9]+/)) {
                s = substr($0, RSTART, RLENGTH); sub(/.*=/, "", s); w = s
            }
            if (match($0, /FB_TIMM?ING_HEIGHT=[0-9]+/)) {
                s = substr($0, RSTART, RLENGTH); sub(/.*=/, "", s); h = s
            }
        }
        END {
            if (w != "" && h != "") print w "x" h
        }
    '
}

# MainUI 640x480/3. Wait for mi_fb0 first: fbmode during late LCD init is
# overwritten by the driver (the failure wait_for_fb_driver exists to prevent).
commit_mainui_fbmode() {
    linger_ms="$1"
    timeout_ms="$2"

    if ! wait_for_fb_driver; then
        log "wait_for_fb_driver timed out, falling back to fbset"
        fbset -g 640 480 640 1440 32
        return
    fi

    if ! $sysdir/bin/fbmode 640x480 --pages 3 --preclear --no-clear \
        --linger "$linger_ms" --timeout "$timeout_ms"; then
        log "fbmode failed, falling back to fbset"
        fbset -g 640 480 640 1440 32
    fi
}

get_screen_resolution() {
    log "get_screen_resolution: start"

    # 1. mi_fb0 is authoritative and stays so: if the driver is already up,
    #    nothing below can override it. Costs a single read.
    screen_resolution=$(read_mi_fb_resolution)
    if [ -n "$screen_resolution" ]; then
        log "get_screen_resolution: mi_fb0 ready, resolution: $screen_resolution"
    fi

    # 2. Driver not up yet. The kernel log records the timings the framebuffer
    #    was configured with, which answers the same question without waiting.
    #    Only consulted when mi_fb0 could not answer, so it can never contradict
    #    the authoritative source.
    dmesg_hint=""
    if [ -z "$screen_resolution" ]; then
        dmesg_hint=$(read_dmesg_resolution)
        case "$dmesg_hint" in
        752x560)
            screen_resolution="$dmesg_hint"
            log "get_screen_resolution: from dmesg, resolution: $screen_resolution"
            ;;
        640x480)
            log "get_screen_resolution: from dmesg, resolution: $dmesg_hint"
            # Early boot can log 640 before the panel's real timing is up,
            # and the Mini v4 (752x560) has no AXP, so keep polling mi_fb0
            # on every model. dmesg's 640x480 is still used if polling times out.
            ;;
        esac
    fi
    # 3. Poll mi_fb0 when still unknown. Same 5 s ceiling as before, finer
    #    granularity, so detection lands within 100 ms of the driver coming up.
    if [ -z "$screen_resolution" ]; then
        max_attempts=50
        attempt=0

        log "get_screen_resolution: polling mi_fb0"
        while [ "$attempt" -lt "$max_attempts" ]; do
            screen_resolution=$(read_mi_fb_resolution)
            if [ -n "$screen_resolution" ]; then
                log "get_screen_resolution: success after $attempt polls, resolution: $screen_resolution"
                break
            fi
            attempt=$((attempt + 1))
            free_fb_driver "$attempt"
            sleep 0.1
        done
        if [ -z "$screen_resolution" ] && [ "$dmesg_hint" = "640x480" ]; then
            screen_resolution="$dmesg_hint"
            log "get_screen_resolution: poll failed, using dmesg 640x480"
        fi
    fi

    if [ -z "$screen_resolution" ]; then
        log "get_screen_resolution: failed to get screen resolution, fall back to 640x480"
        touch /tmp/get_screen_resolution_failed
    fi

    panel_resolution=$screen_resolution

    if [ -f "$sysdir/config/.force640Res" ]; then
        log "get_screen_resolution: .force640Res set, forcing 640x480"
        rm -f /tmp/new_res_available
        screen_resolution="640x480"

        if [ -x "$sysdir/bin/fbmode" ]; then
            commit_mainui_fbmode 150 800
        fi
    elif [ "$screen_resolution" = "752x560" ] && [ "$(/etc/fw_printenv miyoo_version | cut -d'=' -f2)" -ge "202310271401" ]; then
        touch /tmp/new_res_available
    else
        # can't use 752x560 without appropriate firmware or screen
        screen_resolution="640x480"
    fi

    echo -n "$screen_resolution" > /tmp/screen_resolution
    fast_boot_save_resolution "$panel_resolution"
}

# The battery percentage drawn into the theme's folder: only the original
# MainUI shows it. Open MainUI draws its own, and this one, made again after
# every game (the level had changed), was a picture written on the card for
# nobody. Run too for a theme an old Onion left changed (its _back icon):
# mainUiBatPerc puts it right. system_theme: from mute_theme_bgm.
battery_percentage_image() {
    if [ -x "$sysdir/mainui-test/MainUI" ] && [ ! -f "$sysdir/mainui-test/DISABLED" ] &&
        [ ! -f "${system_theme}skin/power-full-icon_back.png" ] &&
        [ ! -f /mnt/SDCARD/Saves/CurrentProfile/theme/skin/power-full-icon_back.png ]; then
        return
    fi
    mainUiBatPerc
}

mute_theme_bgm() {
    system_theme="$(sysjson_get theme)"
    bgm_file="${system_theme}sound/bgm.mp3"
    muted_bgm_file="${system_theme}sound/bgm_muted.mp3"

    if [ -f "$sysdir/config/.bgmMute" ]; then
        if [[ -f "$bgm_file" ]]; then
            mv -f "$bgm_file" "$muted_bgm_file"
        fi
    else
        if [[ -f "$muted_bgm_file" ]]; then
            mv -f "$muted_bgm_file" "$bgm_file"
        fi
    fi
}

create_swap() {
    swapfile="/mnt/SDCARD/cachefile"
    # Rebuilt unless it is a complete swap file (128 MB, with mkswap's
    # signature at the end of the first page). It was made only when missing,
    # so a first creation cut short (power off during the dd) left a file
    # swapon refused on every boot. Made under another name, renamed when
    # ready; removed when the dd fails (a full card is not left full).
    if [ "$(stat -c %s "$swapfile" 2> /dev/null)" != "134217728" ] ||
        [ "$(dd if="$swapfile" bs=1 skip=4086 count=10 2> /dev/null)" != "SWAPSPACE2" ]; then
        log "Creating swap file"
        rm -f "$swapfile" "$swapfile.tmp"
        # No room for it (128 MB and a little more): not written until the
        # card is full, and deleted, at every boot.
        _swap_free=$(df -k /mnt/SDCARD 2> /dev/null | awk 'NR == 2 { print $4 }')
        case "$_swap_free" in
            '' | *[!0-9]*) ;; # not known: tried
            *)
                if [ "$_swap_free" -lt 140000 ]; then
                    log "No room for the swap file: $_swap_free KB free"
                    return
                fi
                ;;
        esac
        if dd if=/dev/zero of="$swapfile.tmp" bs=1M count=128 &&
            mkswap "$swapfile.tmp"; then
            mv -f "$swapfile.tmp" "$swapfile"
        else
            rm -f "$swapfile.tmp"
        fi
    fi
    # Nothing in the first seconds of boot needs swap: enable it in the
    # background instead of waiting for swapon to map the 128 MB file.
    log "Enabling swap (background)"
    swapon "$swapfile" &
}

# audioserver's process is there before it is ready: it makes its pipe a
# little later (Kids Mode's ensure_audio_server waits for it too). A second
# at most, as it may never come.
audio_pipe_ready() {
    _ap_try=0
    while [ ! -e /tmp/audio_fifo_server ] && [ $_ap_try -lt 50 ]; do
        _ap_try=$((_ap_try + 1))
        sleep 0.02
    done
}

firmware_main=/customer/main

# The Mini Flip's firmware of December 2026 starts /dev/l itself, a moment
# before RedOnion (init_lcd in its /customer/main). Started a second time, at
# some starts it was gone, and the screen left without its driver: programs
# without pictures and text until the next start (robcodedev, 27/12).
start_screen_driver() { # once
    [ "$screen_driver_started" != 1 ] || return 0
    screen_driver_started=1
    backlight_dark
    if grep -q '^init_lcd [0-9]' "$firmware_main" 2> /dev/null; then
        _sd_try=0
        while [ $_sd_try -lt 15 ]; do
            if [ -n "$(pidof l)" ]; then
                boot_trace "screen driver started by the firmware ($_sd_try)"
                return 0
            fi
            _sd_try=$((_sd_try + 1))
            sleep 0.02
        done
    fi
    cat /proc/ls
    boot_trace "screen driver started"
}

# Mini Flip: the driver is not ready after half a second, and /dev/l is gone:
# started again, once.
revive_screen_driver() {
    [ "$DEVICE_ID" = "$MODEL_MMF" ] && [ "$screen_driver_revived" != 1 ] || return 0
    screen_driver_revived=1
    [ -z "$(pidof l)" ] || return 0
    cat /proc/ls
    log "The display program was gone: started again"
    boot_trace "screen driver started again"
}

# Before the first program that uses the screen (SDL) or the volume (keymon)
audio_ready() {
    [ -n "$audio_job" ] || return 0
    wait "$audio_job"
    audio_job=""
}

init_system() {
    log "\n:: Init system"

    perf_begin boot_swap
    create_swap
    perf_end boot_swap
    boot_trace "swap file checked"
    load_settings
    boot_trace "settings loaded"

    # setup loopback interface for RetroArch CMDs
    ip addr add 127.0.0.1/8 dev lo
    ifconfig lo up

    if [ $DEVICE_ID -eq $MODEL_MMP ] && [ -f $sysdir/config/.lcdvolt ]; then
        $sysdir/script/lcdvolt.sh 2> /dev/null
    fi

    boot_trace "audio"
    perf_begin boot_audio
    # In the background (robcodedev), while the backlight, the clock and the
    # rest get ready. skip_mi_wait in the same job, after audioserver: before
    # it, audioserver would clear the flag again. audio_ready waits for both.
    (
        start_audioserver
        perf_end boot_audio
        boot_trace "audio started"
        audio_pipe_ready
        boot_trace "audio pipe"
        skip_mi_wait early
        boot_trace "audio job done"
    ) &
    audio_job=$!

    brightness=$(sysjson_get brightness)
    brightness_raw=$(awk "BEGIN { print int(3 * exp(0.350656 * $brightness) + 0.5) }")
    log "brightness: $brightness -> $brightness_raw"

    # init backlight
    [ -d /sys/class/pwm/pwmchip0/pwm0 ] || echo 0 > /sys/class/pwm/pwmchip0/export
    pwmfile="$sysdir/config/.pwmfrequency"
    frequency=800
    if [ -s $pwmfile ]; then
        # 0 - 9 = 100 - 1000 Hz. Anything else keeps 800: it went straight
        # into $(( )), where a syntax error ends this script (no boot).
        read -r pwm_value < "$pwmfile"
        case "$pwm_value" in
            [0-9]) frequency=$(((pwm_value + 1) * 100)) ;;
        esac
    fi
    echo $frequency > /sys/class/pwm/pwmchip0/pwm0/period
    echo $brightness_raw > /sys/class/pwm/pwmchip0/pwm0/duty_cycle
    backlight_on_when_steady

    # gpio59, read on the Mini, is exported by load_settings.
    read_charging_state
    take_restart_mark
    boot_trace "charging checked ($is_charging)"
    wifi_power_early

    # Files and the clock only, done while the LCD driver gets ready:
    # get_screen_resolution waits for it (robcodedev).
    restore_romwinidx
    restore_console_position
    boot_trace "positions restored"
    update_time
    boot_trace "time set"

    perf_begin boot_display
    fast_boot_resolution || get_screen_resolution
    perf_end boot_display
    boot_trace "screen resolution read"

    # Establish MainUI's layout before the boot screen is drawn. Doing it here
    # means the boot screen is painted in the mode MainUI will use, so nothing
    # has to clear it later and it stays up until MainUI paints over it. On
    # 640-only devices this is skipped and behaviour is unchanged.
    # Fast boot: later, see fast_boot_screen_ready.
    if [ "$fast_boot_unchecked" != 1 ] &&
        [ -f /tmp/new_res_available ] && [ -x "$sysdir/bin/fbmode" ]; then
        commit_mainui_fbmode 150 500
    fi
}

# ---------------------------------------------------------------------------
# Fast boot: on while config/.fastBoot exists (delete it to turn it off, on a
# computer too if the console does not start with it).
#   - The CPU runs at 1200 MHz, the kernel's own maximum (no overclock), from
#     the installer check until 3 s after the first menu starts, or until the
#     first game. A number in the file sets another clock, 1200 to 1800 (1600
#     at most on the Mini), as keymon allows: 1600 saved 0.16 s on a Mini+. A
#     boot at a higher clock that did not get as far as giving it back (a
#     console that hangs there) leaves config/.fastBootTry: from then on 1200.
#   - The screen resolution comes from config/screen-<serial>, saved by an
#     earlier boot.
#   - No boot screen: the menu comes sooner.
# ---------------------------------------------------------------------------
fast_boot_flag="$sysdir/config/.fastBoot"
fast_boot_try="$sysdir/config/.fastBootTry"
fast_boot_active=/tmp/fast_boot_active # holds the governor to put back
fast_boot_screen_done=/tmp/fast_boot_screen_done
backlight_switch=/sys/class/pwm/pwmchip0/pwm0/enable
fast_boot_timer=""
fast_boot_held="" # 1: /dev/l is paused, or the first menu had its mode watched
fast_boot_hold_pid=""
cpufreq_dir=/sys/devices/system/cpu/cpu0/cpufreq

fast_boot_begin() {
    [ -f "$fast_boot_flag" ] || return 0

    _fb_mhz=""
    read -r _fb_mhz < "$fast_boot_flag"
    _fb_mhz=${_fb_mhz%%[!0-9]*} # a file saved on Windows ends in \r
    _fb_max=1800
    [ "$DEVICE_ID" = "$MODEL_MM" ] && _fb_max=1600
    case "$_fb_mhz" in
        1[2-9][0-9][0-9]) [ "$_fb_mhz" -le $_fb_max ] || _fb_mhz=$_fb_max ;;
        *) _fb_mhz=1200 ;;
    esac
    if [ -f "$fast_boot_try" ]; then
        log "Fast boot: the last boot stopped at a higher clock, 1200 MHz from now on"
        echo 1200 > "$fast_boot_flag"
        rm -f "$fast_boot_try"
        _fb_mhz=1200
    elif [ "$_fb_mhz" -gt 1200 ]; then
        # on the card before the clock goes up
        touch "$fast_boot_try" 2> /dev/null
        sync
    fi

    _fb_gov=""
    read -r _fb_gov < $cpufreq_dir/scaling_governor
    echo "$_fb_gov" > "$fast_boot_active"

    # performance stops at 1200 MHz. cpuclock goes higher and holds the clock
    # there; if it fails, performance stays.
    echo performance > $cpufreq_dir/scaling_governor
    _fb_now=1200
    [ "$_fb_mhz" -gt 1200 ] && _fb_now=$(cpuclock "$_fb_mhz" 2> /dev/null)
    boot_trace "fast boot: CPU $_fb_now MHz (was $_fb_gov)"
}

# Back to the normal clock. Safe to call any time: only the first call after
# fast_boot_begin does anything. Main's timer calls it too: stopped first, or
# it could put the clock back over the one a game has just set.
fast_boot_end() {
    [ -f "$fast_boot_active" ] || return 0
    if [ -n "$fast_boot_timer" ]; then
        kill "$fast_boot_timer" 2> /dev/null
        wait "$fast_boot_timer" 2> /dev/null
        fast_boot_timer=""
    fi
    _fb_gov=""
    read -r _fb_gov < "$fast_boot_active"
    case "$_fb_gov" in '' | userspace) _fb_gov=ondemand ;; esac
    # The overclock is set behind the kernel's back: undone the same way
    # before the governor takes over.
    cpuclock 1200 > /dev/null 2>&1
    echo "$_fb_gov" > $cpufreq_dir/scaling_governor
    rm -f "$fast_boot_active"
    [ -f "$fast_boot_try" ] && { rm -f "$fast_boot_try"; sync; } &
    log "Fast boot: clock back to $_fb_gov"
}

# Frames the screen has shown since power-on, on either CPU core. Nothing when
# the driver does not count (yet).
screen_frames() {
    awk '/mi_disp_isr/ { print $2 + $3; exit }' /proc/interrupts 2> /dev/null
}

# Dark before the display driver starts: it takes the firmware's logo away and
# leaves a green and a white line on a gray screen, seen for half a second
# until init_system set the backlight up (filmed on a Mini+, Amiga500). Black
# from the logo on; backlight_on_when_steady gives the light back.
backlight_dark() {
    _bd_pwm=${backlight_switch%/enable}
    [ -d "$_bd_pwm" ] || echo 0 > "${_bd_pwm%/*}/export"
    [ -e "$backlight_switch" ] || return 0
    # The bootloader's light goes off only once this one has been on: on at
    # no brightness, which needs a period first. Refused: left as it was.
    echo 800 > "$_bd_pwm/period"
    echo 0 > "$_bd_pwm/duty_cycle" || return 0
    echo 1 > "$backlight_switch"
    echo 0 > "$backlight_switch"
    backlight_is_dark=1
}

# The firmware's /dev/l shows 8 frames, stops for 0.7 s while it sets the panel
# up, and goes on. The panel then rolls the picture up for 16 frames at most
# before it holds it still (filmed on a Mini+): seen with fast boot, where the
# menu, GameSwitcher or LOADING is there by then. So the backlight stays off up
# to 28 frames, 4 to spare, while everything else goes on: black, in place of
# the panel's grey, up to the boot screen too, which comes a little later. By
# its switch: keymon sets the brightness meanwhile.
backlight_on_when_steady() {
    _fb_frames=$(screen_frames)
    if [ "${_fb_frames:-0}" -ge 28 ]; then
        echo 1 > "$backlight_switch"
        return 0
    fi
    # Dark already, or the bootloader's light, which goes off only once this
    # one has been on.
    [ "$backlight_is_dark" = 1 ] || echo 1 > "$backlight_switch"
    echo 0 > "$backlight_switch"
    (
        # In hundredths of a second: never dark for more than about 5 s
        _fb_dark=0
        _fb_uncounted=0
        while [ $_fb_dark -lt 450 ]; do
            _fb_frames=$(screen_frames)
            if [ -z "$_fb_frames" ]; then
                # The driver can be ready before its count is there (seen on
                # a Mini+). A model without one: on 1.5 s after it is ready,
                # when the frames that roll have gone by.
                if [ -n "$(read_mi_fb_resolution)" ]; then
                    _fb_uncounted=$((_fb_uncounted + 1))
                    [ $_fb_uncounted -le 15 ] || break
                fi
            elif [ "$_fb_frames" -ge 28 ]; then
                break
            fi
            if [ "${_fb_frames:-0}" -lt 9 ]; then
                sleep 0.1
                _fb_dark=$((_fb_dark + 10))
            else
                sleep 0.02
                _fb_dark=$((_fb_dark + 2))
            fi
        done
        echo 1 > "$backlight_switch"
        log "Backlight on at frame ${_fb_frames:-?}"
    ) &
}

fast_boot_resolution_file() {
    fast_boot_res_file=""
    [ -f "$fast_boot_flag" ] || return 1
    [ ! -f "$sysdir/config/.force640Res" ] || return 1
    case "$SERIAL_NUMBER" in '' | *[!0-9A-Za-z_-]*) return 1 ;; esac
    fast_boot_res_file="$sysdir/config/screen-$SERIAL_NUMBER"
}

# The saved resolution is taken as it is, without waiting for the display
# driver: fast_boot_screen_ready does, once the rest of the boot is done. There
# is no boot screen: it took 0.2 to 0.3 s, and on the Mini v4 (640x480 on a
# 752x560 screen) a picture drawn before the driver was ready was garbled
# until MainUI (robcodedev, 23/12). Fails only when nothing is saved.
fast_boot_resolution() {
    fast_boot_unchecked=0
    fast_boot_resolution_file || return 1
    read_file_to _fb_saved "$fast_boot_res_file"
    case "$_fb_saved" in
        640x480) ;;
        752x560) touch /tmp/new_res_available ;;
        *) return 1 ;;
    esac
    fast_boot_unchecked=1
    screen_resolution=$_fb_saved
    echo -n "$screen_resolution" > /tmp/screen_resolution
}

# Before the first program that sets the screen up (charging screen, SD card
# notice, menu or game): the display driver has to be ready by then. Mostly it
# is, and this takes one look. The saved resolution is checked against it. Then
# MainUI's mode on 752x560 models, which init_system sets without fast boot.
fast_boot_screen_ready() {
    if [ "$fast_boot_unchecked" != 1 ]; then
        # The first fast boot, with no resolution saved yet: init_system has
        # set the screen up, /dev/l may still change it.
        [ ! -f "$fast_boot_flag" ] || fast_boot_pause_firmware
        return 0
    fi
    fast_boot_unchecked=0
    perf_begin fast_boot_screen
    _fb_panel=$(read_mi_fb_resolution)
    _fb_try=0
    while [ $_fb_try -lt 250 ]; do
        case "$_fb_panel" in 640x480 | 752x560) break ;; esac
        _fb_try=$((_fb_try + 1))
        [ $_fb_try -ne 25 ] || revive_screen_driver
        sleep 0.02
        _fb_panel=$(read_mi_fb_resolution)
    done
    _fb_note="driver ready after $_fb_try polls"
    case "$_fb_panel" in
        "$_fb_saved") ;;
        640x480 | 752x560)
            _fb_note="saved $_fb_saved, screen says $_fb_panel"
            rm -f "$fast_boot_res_file" /tmp/new_res_available
            get_screen_resolution
            ;;
        *) _fb_note="driver NOT ready" ;;
    esac
    fast_boot_pause_firmware
    fast_boot_set_mode
    perf_end fast_boot_screen "($_fb_note$_fb_mode)"
    : > "$fast_boot_screen_done"
}

# The colours are written to the display driver once it is ready and in
# MainUI's mode, as without fast boot.
fast_boot_wait_screen() {
    _fb_try=0
    while [ ! -f "$fast_boot_screen_done" ] && [ $_fb_try -lt 200 ]; do
        _fb_try=$((_fb_try + 1))
        sleep 0.05
    done
}

# MainUI's 640x480 with three pages.
fast_boot_set_mode() {
    _fb_mode=""
    [ -f /tmp/new_res_available ] && [ -x "$sysdir/bin/fbmode" ] || return 0
    probe=$($sysdir/bin/fbmode --probe 2> /dev/null)
    fb_probe_fields "$probe"
    _fb_mode=", mode was $fb_f1/$fb_flast"
    if [ "$fb_f1" = "640x480" ] && [ "$fb_f3" = "640x1440" ] &&
        [ "$fb_f5" = "32" ] && [ "$fb_flast" = "3" ]; then
        # The Mini v4: the mode has the right name, but batmon and keymon
        # opened the screen before the driver was ready. Setting the same mode
        # again does nothing in the kernel, so go by way of two pages.
        if [ "$DEVICE_ID" = "$MODEL_MM" ]; then
            fbset -g 640 480 640 960 32
            fbset -g 640 480 640 1440 32
            _fb_mode="$_fb_mode, set again"
        fi
        return 0
    fi
    # What is on the screen stays when only the number of pages changes.
    _fb_clear=--preclear
    [ "$fb_f1" = "640x480" ] && [ "$fb_f5" = "32" ] && _fb_clear=
    # No --linger: the next program starts only after fbmode has ended. 0.15 s
    # less on a Mini Flip, with a clean picture (robcodedev).
    if ! $sysdir/bin/fbmode 640x480 --pages 3 $_fb_clear --no-clear \
        --timeout 500; then
        log "fbmode failed, falling back to fbset"
        _fb_mode="$_fb_mode, fbmode failed"
        fbset -g 640 480 640 1440 32
    fi
    notify_resolution_change
}

# Mini Flip, firmware of December 2026: the console is ready 2 s after the
# kernel (it was 7). /dev/l, the firmware's display program, starts the panel,
# waits 2 s, then opens the screen and sets 752x560 with two pages. Without
# fast boot everything waits for that; with it the menu is up already, and was
# garbled from then on (robcodedev). So /dev/l is paused in its wait: the panel
# goes on, and standby leaves it paused (keymon wakes only what it stopped).
# Not in the first 8 frames, when it still sets the panel up (with the charger
# in, the boot gets here sooner), and not when it has the screen open already
# (the older firmware). Who ends /dev/l has to wake it first: script/wake_dev_l.sh.
fast_boot_pause_firmware() {
    [ "$DEVICE_ID" = "$MODEL_MMF" ] && [ -f /tmp/new_res_available ] &&
        [ -z "$fast_boot_held" ] || return 0
    _fb_wait=0
    while :; do
        _fb_l=$(pidof l)
        _fb_l=${_fb_l%% *}
        if [ -n "$_fb_l" ]; then
            ls -l "/proc/$_fb_l/fd" 2> /dev/null | grep -q '/dev/fb0' && return 0
            _fb_frames=$(screen_frames)
            [ "${_fb_frames:-0}" -lt 9 ] || break
        fi
        # the panel is about to run: 1 s for it
        [ $_fb_wait -lt 50 ] || return 0
        _fb_wait=$((_fb_wait + 1))
        sleep 0.02
    done
    kill -STOP "$_fb_l" 2> /dev/null || return 0
    fast_boot_held=1
    # What /dev/l does after setting its mode, and now will not
    $sysdir/bin/fbmode --opaque 2> /dev/null
    _fb_note="$_fb_note, /dev/l paused"
}

# Where /dev/l could not be paused: its change is undone, at once but seen.
# Only for the first menu, and only while it runs: a game or GameSwitcher sets
# its own mode.
fast_boot_hold_mode() {
    [ "$DEVICE_ID" = "$MODEL_MMF" ] && [ -f "$fast_boot_flag" ] &&
        [ -z "$fast_boot_held" ] || return 0
    fast_boot_held=1
    [ -f /tmp/new_res_available ] && [ -x "$sysdir/bin/fbmode" ] || return 0
    $sysdir/bin/fbmode 640x480 --pages 3 --hold 4000 &
    fast_boot_hold_pid=$!
}

fast_boot_hold_end() {
    [ -n "$fast_boot_hold_pid" ] || return 0
    # It ends by itself after 4 s: hours later the number can be another program's
    [ "$(cat "/proc/$fast_boot_hold_pid/comm" 2> /dev/null)" != fbmode ] ||
        kill "$fast_boot_hold_pid" 2> /dev/null
    wait "$fast_boot_hold_pid" 2> /dev/null
    fast_boot_hold_pid=""
}

# Save what get_screen_resolution found for the next boot, only when the
# screen's own resolution is the one used: a 752x560 screen held at 640x480 by
# an old firmware is looked at again at every boot, so a firmware update counts.
fast_boot_save_resolution() { # screen's own resolution
    [ "$1" = "$screen_resolution" ] || return 0
    fast_boot_resolution_file || return 0
    echo "$1" > "$fast_boot_res_file.tmp" &&
        mv -f "$fast_boot_res_file.tmp" "$fast_boot_res_file"
}

# Charging state for the charging screen: 1, 0, or empty when it cannot be read
# (the charging screen is then not shown, as before).
# started_by_power, on a Mini+ and a Mini Flip: 1 when POWER turned the console on,
# 0 when the cable did (bit 0 of the same register: the power chip's start
# source). Empty on a Mini, which cannot tell: the charging screen, as before.
read_charging_state() {
    is_charging=""
    started_by_power=""
    if [ "$DEVICE_ID" -eq "$MODEL_MM" ]; then
        is_charging=$(cat /sys/devices/gpiochip0/gpio/gpio59/value 2> /dev/null)
    elif [ "$HAS_AXP" -eq 1 ]; then
        axp_status=$(axp 0 2> /dev/null | cut -d':' -f2)
        case "$axp_status" in
            '' | *[!0-9a-fA-F]*) ;;
            *)
                is_charging=$(((0x$axp_status & 4) != 0))
                started_by_power=$(((0x$axp_status & 1) == 0))
                ;;
        esac
    fi
}

# Was the console restarted (bin/shutdown -r)? An update asks to be left on the
# charger, and its restart stopped at the charging screen: on a Mini+ and a
# Mini Flip, with no button pressed, the console turned off 15 s later. The
# mark is good for one start only.
take_restart_mark() {
    restarted=0
    if [ -f "$sysdir/config/.restarted" ]; then
        rm -f "$sysdir/config/.restarted"
        restarted=1
    fi
}

# Opening /dev/mi_sys (MI_SYS_Init, in every SDL_Init) waits up to 2 s for a
# "client disconnected" flag, which the driver clears at each open and sets at
# each close. audioserver opens the device and keeps it open, so the next
# program waited the full 2 s. Nothing is being set up in that time: warmup
# only waited it out, and its exit set the flag for MainUI. skip_mi_wait sets
# the flag in about 0.1 s: it cuts its own wait short with a signal, then
# closes. Not before audioserver has opened the device, which would clear the
# flag again (why warmup started early "warmed nothing").
skip_mi_wait() { # early|launch
    if [ ! -x $sysdir/bin/skip_mi_wait ]; then
        log "skip_mi_wait missing: the first program may wait 2 s"
        return 0
    fi
    perf_begin skip_mi_wait_$1
    _smw_out=$($sysdir/bin/skip_mi_wait 2> /dev/null)
    perf_end skip_mi_wait_$1 "($_smw_out)"
}

device_uuid=$(read_uuid)
device_settings="/mnt/SDCARD/.tmp_update/config/system/$device_uuid.json"
# The console the card's system.json belongs to: written by each start
settings_owner="/mnt/SDCARD/.tmp_update/config/system/.owner"

# Replace a file crash-safely: write a sibling, flush it, then rename over the
# target (rename is atomic on the same filesystem). An empty or failed copy
# never replaces the original. Used for system.json at boot, where a power cut
# used to be able to leave an empty file.
replace_file_safely() {
    # $1 = new content file, $2 = target
    if [ -s "$1" ]; then
        sync
        mv -f "$1" "$2"
    else
        rm -f "$1"
    fi
}

# Temporary copies a save cut short by a power loss left behind (Onion
# programs save through "<file>.tmp.<pid>.<n>"): system.json's, and those in
# config and its folders (battery/, startup/, display/... were not looked
# at, and theirs stayed on the card for good).
clean_temp_saves() { # SD card
    # Globs, not find -maxdepth (an option BusyBox builds can leave out).
    # rm is only started when something matches (nearly never).
    for _cts_file in "$1"/system.json.tmp.* "$1"/.tmp_update/config/*.tmp.* \
        "$1"/.tmp_update/config/*/*.tmp.*; do
        [ -e "$_cts_file" ] && rm -f "$_cts_file" 2> /dev/null
    done
}

# system.json is one flat object: a "{" and, after it, a "}" last. A save cut
# short by a power loss never ends in "}", nor does an empty file or junk,
# and MainUI and keymon then run on their defaults (theme, volume, keys...).
# Spaces and line ends after the "}" (a file saved on Windows ends "}\r")
# and anything before the "{" (a BOM) are left to the JSON reader.
system_json_whole() {
    _sjw=$1
    while :; do
        case "$_sjw" in
            *[[:space:]]) _sjw=${_sjw%?} ;;
            *) break ;;
        esac
    done
    case "$_sjw" in
        *"{"*"}") return 0 ;;
    esac
    return 1
}

# Set a whole number in the settings text in $_ls_new. A key that is missing,
# or whose value is not a number, is left alone.
ls_set_number() { # key, value
    # The key in a variable: BusyBox 1.20.2 (the firmware's) has taken quotes
    # inside "${x%...}" as plain characters, and cut nothing.
    _lsn_key="\"$1\":"
    case "$_ls_new" in
        *"$_lsn_key"*) ;;
        *) return 0 ;;
    esac
    _lsn_head=${_ls_new%%"$_lsn_key"*}
    _lsn_rest=${_ls_new#*"$_lsn_key"}
    _lsn_rest=${_lsn_rest#"${_lsn_rest%%[!	 ]*}"}
    _lsn_old=${_lsn_rest%%[!0-9]*}
    [ -n "$_lsn_old" ] && [ "$_lsn_old" != "$2" ] || return 0
    _lsn_rest=${_lsn_rest#"$_lsn_old"}
    _ls_new="$_lsn_head$_lsn_key	$2$_lsn_rest"
}

load_settings() {
    # Nothing else saves settings this early in the boot.
    clean_temp_saves /mnt/SDCARD

    # The settings are put together in memory and saved once, at the end, and
    # only when they differ from the file (robcodedev).
    read_file_to _ls_old /mnt/SDCARD/system.json

    # A shutdown moves system.json to this console's copy. One still there
    # means the power went away without: when this console wrote it, it is
    # newer than the copy (made at each launch), and a setting changed since
    # went back. Another console's (the card moved) is not taken.
    _ls_owner=""
    [ ! -f "$settings_owner" ] || read -r _ls_owner < "$settings_owner"
    _ls_new=""
    [ -z "$device_uuid" ] || [ "$_ls_owner" != "$device_uuid" ] || _ls_new=$_ls_old

    # Only a whole per-device copy: a broken one (saved by an older build)
    # would replace a good system.json.
    system_json_whole "$_ls_new" || read_file_to _ls_new "$device_settings"
    if ! system_json_whole "$_ls_new"; then
        if [ -f /mnt/SDCARD/system.json ]; then
            _ls_new=$_ls_old
        else
            read_file_to _ls_new /appconfigs/system.json
        fi
        # Still broken: the model's defaults, as on a first start, in place
        # of a file every program reads as defaults anyway.
        system_json_whole "$_ls_new" ||
            read_file_to _ls_new "$sysdir/res/miyoo${DEVICE_ID}_system.json"
    fi

    if [ $DEVICE_ID -eq $MODEL_MM ]; then
        # init charger detection
        if [ ! -f /sys/devices/gpiochip0/gpio/gpio59/direction ]; then
            echo 59 > /sys/class/gpio/export
            echo in > /sys/devices/gpiochip0/gpio/gpio59/direction
        fi

        # Force volume and mute settings
        ls_set_number vol 20
        ls_set_number mute 0
    fi

    default_volume="${sysdir}/config/.defaultVolume-${device_uuid}"
    if [ -f "$default_volume" ]; then
        volume=""
        read -r volume < "$default_volume"
        case "$volume" in
            '' | *[!0-9]*) ;;
            *)
                # no leading zeros: 08 is not valid JSON
                volume=${volume#"${volume%%[!0]*}"}
                ls_set_number vol "${volume:-0}"
                ;;
        esac
    fi

    # No owner while system.json changes hands: cut there, the next start
    # goes by the copies.
    [ "$_ls_owner" = "$device_uuid" ] || rm -f "$settings_owner"

    if [ "$_ls_new" != "$_ls_old" ]; then
        # The usual start: bin/shutdown moved system.json to the copy. Synced
        # before the rename, also with that copy there: the card is mounted
        # "dirsync", the new name is on it at once and would point to clusters
        # still free in the FAT after a power cut.
        printf '%s\n' "$_ls_new" > /mnt/SDCARD/system.json.tmp &&
            replace_file_safely /mnt/SDCARD/system.json.tmp /mnt/SDCARD/system.json
    fi

    if [ -n "$device_uuid" ] && [ "$_ls_owner" != "$device_uuid" ]; then
        mkdir -p "${settings_owner%/*}"
        echo "$device_uuid" > "$settings_owner"
    fi

    # link /appconfigs/system.json to SD card. A regular file there (left by
    # the stock firmware, or by a start without the card) goes first: it made
    # ln fail and stayed, so MainUI and RedOnion read two files. A link that
    # is right already stays: /appconfigs is in the internal flash.
    if [ ! -L /appconfigs/system.json ] ||
        [ ! /appconfigs/system.json -ef /mnt/SDCARD/system.json ]; then
        rm -f /appconfigs/system.json
        ln -s /mnt/SDCARD/system.json /appconfigs/system.json
    fi
}

save_settings() {
    if [ -f /mnt/SDCARD/system.json ]; then
        # Nothing to do when the copy is the same (nearly every launch).
        read_file_to _ss_new /mnt/SDCARD/system.json
        # A broken system.json is not saved over the copy load_settings
        # puts back at the next start.
        system_json_whole "$_ss_new" || return 0
        read_file_to _ss_old "$device_settings"
        [ -n "$_ss_new" ] && [ "$_ss_new" = "$_ss_old" ] && return 0
        # Through a sibling and a rename: a power cut during the copy left a
        # partial file, which load_settings then put back as system.json.
        # Flushed before the rename, as replace_file_safely does: on FAT the
        # new name could reach the card before the data it names.
        cp -f /mnt/SDCARD/system.json "$device_settings.tmp" &&
            sync &&
            mv -f "$device_settings.tmp" "$device_settings"
    fi
}

update_time() {
    # A play session still open here was cut by an unclean power-off. Closing
    # it by the clock counted the time off (RTC) or dropped it anyway (no
    # RTC, the clock is set back below): drop it on every model, first.
    # In the background (robcodedev): it does not look at the clock. Waited
    # for before a game can start: a game gone on with opens its session.
    playActivity drop_open &
    drop_open_pid=$!

    # Detect RTC, if available, do not restore time
    # Without one the clock starts from 0 with the console: it says the
    # uptime, whatever the boot has done until here (a fixed 15 s took a
    # Mini that had just made its swap file for one with an RTC, and the
    # clock saved at power off became 1970).
    read -r _uptime _ < /proc/uptime
    rtc_treshold=$((${_uptime%%.*} + 15))
    current_time=$(date +%s)

    if [ "$current_time" -gt "$rtc_treshold" ]; then
        log "RTC available, not restoring time. Current time: $current_time"
        touch /tmp/rtc_available
        return
    else
        log "RTC not available, restoring time. Current time: $current_time"
    fi

    timepath=/mnt/SDCARD/Saves/CurrentProfile/saves/currentTime.txt
    currentTime=0
    # Load current time
    if [ -f $timepath ]; then
        log "Restoring time"
        read -r currentTime < $timepath
    fi
    # Both values below go into $(( )), where a syntax error ends this
    # script: the console rebooted at every start ("Runtime exited
    # unexpectedly") when one of the two files held anything but a number
    # (a power cut while it was written, an edit on a computer).
    case "$currentTime" in
        '' | *[!0-9]*) currentTime=0 ;;
    esac
    # Nor a leading 0: $(( )) reads 010 as 8 (octal), and 08 or 09 is a
    # syntax error there too. Only a file edited by hand has one: RedOnion
    # writes the time without.
    currentTime=${currentTime#"${currentTime%%[!0]*}"}; currentTime=${currentTime:-0}
    date +%s -s @$currentTime

    #Add 4 hours to the current time
    hours=4
    if [ -f $sysdir/config/startup/addHours ]; then
        read -r hours < $sysdir/config/startup/addHours
    fi
    case "$hours" in
        '' | - | *[!0-9-]* | ?*-*) hours=4 ;;
    esac
    _uh_sign=
    case "$hours" in -*) _uh_sign=- hours=${hours#-} ;; esac
    hours=${hours#"${hours%%[!0]*}"}; hours=$_uh_sign${hours:-0}
    addTime=$(($hours * 3600))
    if [ ! -f $sysdir/config/.ntpState ]; then
        currentTime=$(($currentTime + $addTime))
    fi
    date +%s -s @$currentTime
}

set_startup_tab() {
    startup_tab=0
    if [ -f $sysdir/config/startup/tab ]; then
        startup_tab=$(cat $sysdir/config/startup/tab)
    fi

    cd $sysdir
    setState "$startup_tab"
}

start_audioserver() {
    # Already running (the usual case on every game launch): skip computing
    # the start volume, which cost jsonval + awk + a subshell each time.
    # Check the pid found last time through /proc first (no fork, like
    # ensure_keymon); pgrep, a full /proc scan, only when it is gone. This
    # runs before every MainUI, game and GameSwitcher start.
    if [ -n "$audioserver_pid" ] && [ -r "/proc/$audioserver_pid/comm" ]; then
        read -r _as_comm < "/proc/$audioserver_pid/comm"
        case "$_as_comm" in *audioserver*) return ;; esac
    fi
    set -- $(pgrep audioserver)
    if [ -n "$1" ]; then
        audioserver_pid=$1
        return
    fi
    audioserver_pid=""
    _as_vol=$(sysjson_get vol)
    case "$_as_vol" in
        '' | *[!0-9]*) _as_vol=0 ;;
    esac
    [ "$_as_vol" -le 20 ] || _as_vol=20
    # Muted (keymon's flag, not "mute" in system.json, which is not read):
    # silent from its start, not only once keymon has set the volume
    [ ! -f "$sysdir/config/.muteVolume" ] || _as_vol=0
    if [ "$DEVICE_ID" = "$MODEL_MMF" ] && [ ! -f "$sysdir/config/.volumeLoud" ]; then
        # the Mini Flip's limited curve, up to -3 dB, see volume_toRaw in
        # common/system/volume.h: 57 * log10(1 + vol) / log10(21) - 60
        set -- -60 -47 -39 -34 -30 -26 -24 -21 -19 -17 -15 -13 -12 -11 -9 -8 -7 -6 -5 -4 -3
    else
        # 48 * log10(1 + vol) - 60, rounded
        set -- -60 -46 -37 -31 -26 -23 -19 -17 -14 -12 -10 -8 -7 -5 -4 -2 -1 0 1 2 3
    fi
    shift "$_as_vol"
    defvol=$1
    runifnecessary "audioserver" $miyoodir/app/audioserver $defvol
}

runifnecessary() {
    cnt=0
    #a=`ps | grep $1 | grep -v grep`
    a=$(pgrep $1)
    while [ "$a" == "" ] && [ $cnt -lt 8 ]; do
        log "try to run: $2"
        $2 $3 &
        # Was a fixed 0.5 s before every check; the process is usually up in
        # a few ms. Poll every 50 ms with the same 0.5 s ceiling per attempt.
        wait_polls=0
        a=""
        while [ -z "$a" ] && [ $wait_polls -lt 10 ]; do
            sleep 0.05
            a=$(pgrep $1)
            wait_polls=$((wait_polls + 1))
        done
        cnt=$(expr $cnt + 1)
    done
}

# The Wi-Fi chip needs about a second to show up once it has power: given here,
# as soon as the settings are read, it is ready when update_networking.sh
# (check_wifi, which takes the flag) starts Wi-Fi. Not when the charging screen
# is going to be shown: it can stay up for hours.
wifi_power_early() {
    [ "$HAS_AXP" = 1 ] && [ "$(sysjson_get wifi)" = 1 ] || return 0
    [ "$is_charging" != 1 ] || [ "$restarted" = 1 ] || [ "$started_by_power" = 1 ] || return 0
    : > /tmp/wifi_powered_early
    /customer/app/axp_test wifion > /dev/null 2>&1 &
}

start_networking() {
    rm $sysdir/config/.hotspotState # dont start hotspot at boot

    touch /tmp/network_changed
    sync

    check_networking
}

# Screen shown while a game starts ("LOADING") or saves on exit ("SAVING"),
# per Tweaks > Look and feel > Loading/saving screen: 0 the game screenshot
# with a popup (as in Onion), 1 the screenshot alone, 2 black, 3 the message
# on the theme's full-screen panel (no screenshot), 4 none: nothing shown,
# the screen stays as it was (robcodedev, 4.5.1 beta 6).
# show_launch_screen MESSAGE [no_screenshot]
# no_screenshot: the GameSwitcher screenshot is not the state being loaded
# (Saved Games), so "Screenshot + message" shows the message only and
# "Screenshot only" a black screen.
show_launch_screen() {
    _ls_mode=$(cat "$sysdir/config/display/launchScreen" 2> /dev/null)
    if [ "$2" = "no_screenshot" ]; then
        case "$_ls_mode" in
            1 | 2) _ls_mode=2 ;;
            4) ;;
            *) _ls_mode=3 ;;
        esac
    fi
    case "$_ls_mode" in
        4) ;;
        1)
            infoPanel --persistent --romscreen &
            touch /tmp/dismiss_info_panel
            ;;
        2)
            bootScreen clear
            ;;
        3)
            infoPanel --message "$1" --persistent &
            touch /tmp/dismiss_info_panel
            ;;
        *)
            infoPanel --message "$1" --persistent --romscreen &
            touch /tmp/dismiss_info_panel
            ;;
    esac
}

check_networking() {
    if [ ! -f /tmp/network_changed ]; then
        return
    fi

    if pgrep -f update_networking.sh; then
        log "update_networking already running"
        queue_network_check
    else
        run_network_check
    fi
}

# Runs the pending network check. Only one caller takes it (this state
# change or a queued retry): the flag is moved away atomically first.
run_network_check() {
    mv /tmp/network_changed /tmp/network_changed.taken 2> /dev/null || return 0
    rm -f /tmp/network_changed.taken
    perf_begin net_check
    $sysdir/script/network/update_networking.sh check
    perf_end net_check
}

# A check skipped because update_networking.sh was still running (e.g. a
# time sync after Wi-Fi came on) used to wait for the next state change:
# services such as SSH stayed off while the user sat in a menu. Retry in
# the background once that run ends (at most 2 min; one waiter at a time).
# Services still skip a running game (start_services_outside_game).
queue_network_check() {
    mkdir /tmp/network_check_queued 2> /dev/null || return 0
    (
        _qn_waited=0
        while pgrep -f update_networking.sh > /dev/null && [ $_qn_waited -lt 120 ]; do
            sleep 1
            _qn_waited=$((_qn_waited + 1))
        done
        rmdir /tmp/network_check_queued
        [ -f /tmp/network_changed ] && run_network_check
    ) &
}

# The kernel says so when it mounts an SD card whose FAT was not unmounted
# cleanly (power lost, card pulled out, a crash): "FAT-fs (mmcblk0p1):
# Volume was not properly unmounted. Some data may be corrupt. Please run
# fsck." Read only: repairing the card it runs from is not safe here.
sd_card_dirty() {
    ${SD_DMESG_CMD:-dmesg} 2> /dev/null |
        grep -qE 'FAT-fs \(mmcblk[0-9]+(p[0-9]+)?\): Volume was not properly unmounted'
}

# sd_card_dirty once at boot: sd_card_was_dirty (0 or 1), and the same in
# /tmp/sd_dirty_at_boot for SD Card Doctor, which runs later, when dmesg may
# have lost the kernel's line (Rob, 4.6.0-b3). No file when dmesg cannot be
# read: the app says it does not know, never that the card was clean.
sd_card_boot_state() {
    sd_card_was_dirty=0
    _sd_state=${SD_DIRTY_AT_BOOT:-/tmp/sd_dirty_at_boot}
    rm -f "$_sd_state"
    ${SD_DMESG_CMD:-dmesg} > /dev/null 2>&1 || return 0
    sd_card_dirty && sd_card_was_dirty=1
    echo "$sd_card_was_dirty" > "$_sd_state"
}

# The card stays "dirty" until it is checked on a PC, so the notice shows
# once, and again only after a boot with a clean card.
check_sd_card() { # 1 if the card was dirty at boot
    _sd_notified="$sysdir/config/.sdDirtyNotified"
    if [ "$1" != 1 ]; then
        rm -f "$_sd_notified"
        return 0
    fi
    [ -f "$_sd_notified" ] && return 0
    log "SD card: the FAT was not unmounted cleanly"
    # touch, not `: >`: on a card gone read-only a failed redirection on a
    # special builtin ends runtime.sh, and the updater reboots in a loop.
    touch "$_sd_notified" 2> /dev/null
    sd_card_notice
}

# The notice: a check on the console with SD Card Doctor when it is
# installed (read only: it does not write to the card it runs from), and how
# to repair the card on a PC, which is what clears the flag. B or OK goes on.
SD_DOCTOR_DIR=${SD_DOCTOR_DIR:-/mnt/SDCARD/App/SDCardDoctor}
sd_card_notice() {
    fast_boot_end # it waits for a key
    # prompt plays a click on each key: through the audio server, as everywhere
    # else (libpadsp.so). Without it, with the server running, prompt opened
    # the audio device itself and was killed by SIGFPE on A (exit 136), so
    # SD Card Doctor never started (seen on a Miyoo, 4.5.1 new UI test).
    start_audioserver
    while :; do
        if [ -x "$SD_DOCTOR_DIR/launch.sh" ]; then
            LD_PRELOAD="$miyoodir/lib/libpadsp.so" prompt -t "SD card check" -m "The SD card was not shut down cleanly\n(power lost, card removed or a crash).\nIt is often fine, but worth a check:\nSD Card Doctor checks it here, read only;\nthe repair itself is done on a PC." \
                "Check it now (SD Card Doctor)" "How to repair it on a PC" "OK"
            _sd_choice=$?
        else
            LD_PRELOAD="$miyoodir/lib/libpadsp.so" prompt -t "SD card check" -m "The SD card was not shut down cleanly\n(power lost, card removed or a crash).\nIt is often fine, but worth a check:\nthe repair is done on a PC." \
                "How to repair it on a PC" "OK"
            _sd_choice=$?
            # the same numbers as with SD Card Doctor
            case $_sd_choice in 0 | 1) _sd_choice=$((_sd_choice + 1)) ;; esac
        fi
        case $_sd_choice in
            0)
                # straight to Live FAT Check's question (A starts it): what
                # the card has, not only its flag (Rob, SD Card Doctor 0.7.0)
                (cd "$SD_DOCTOR_DIR" && ./launch.sh --fat-check) > /dev/null 2>&1
                return 0
                ;;
            1)
                # OK goes on: it went back to the question, which then needed
                # its own OK (three presses to leave). The check on the
                # console stays one press away.
                _sd_pc_msg="Usually nothing is damaged. Back up\nthe card, then repair it on a PC:\nWindows: Scan and fix\nMac: Disk Utility > First Aid\nLinux: fsck.fat -a, card unmounted\nLost pieces go to FOUND.000.\nShown again only after a repair\nand another unclean shutdown."
                if [ -x "$SD_DOCTOR_DIR/launch.sh" ]; then
                    LD_PRELOAD="$miyoodir/lib/libpadsp.so" prompt -t "Repair on a PC" -m "$_sd_pc_msg" "OK" "Check it now (SD Card Doctor)"
                    [ $? -eq 1 ] && (cd "$SD_DOCTOR_DIR" && ./launch.sh --fat-check) > /dev/null 2>&1
                else
                    LD_PRELOAD="$miyoodir/lib/libpadsp.so" prompt -t "Repair on a PC" -m "$_sd_pc_msg" "OK"
                fi
                return 0
                ;;
            *) return 0 ;;
        esac
    done
}

check_installer() {
    # Check if installer is present
    if [ -d $miyoodir/app/.tmp_update ] && fgrep -q "#!/bin/sh" "$miyoodir/app/MainUI"; then
        echo "Installer detected!"
        cd $miyoodir/app
        ./MainUI
        reboot
        sleep 10
        exit
    fi
}

if [ -f $sysdir/config/.logging ]; then
    main
else
    main 2>&1 > /dev/null
fi
