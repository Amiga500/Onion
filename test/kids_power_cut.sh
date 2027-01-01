#!/bin/sh
# Kids Mode with the power lost at every single step.
#   kids_power_cut.sh <kid_mode_loop.sh> <work folder> <scenario> [stale]
# Runs the script's own functions on a small card made in the work folder
# and stops before the n-th command that changes something (mv, rm, cp,
# mkdir, touch, sync), for each n. Then the console starts again, the parent
# unlocks, and everything must be where it was: each profile's saves,
# favourites and theme, and the kid's own saves. "stale" is what an earlier
# session left in source_profile.txt.
# Assumed: all that was done before the cut is on the card.
#   switch      Main to Guest from the parent menu
#   switchback  and back to Main
#   arm         started from Main, Guest picked
#   armsame     started from Main, Main picked
#   unlock      unlocked in Main
#   unlockg     unlocked in Guest
KLF=$1
W=$2
SCEN=$3
STALE=${4:-}
SELF=$0

if [ -z "${KIDS_CUT:-}" ]; then
    # The functions, with the card and /tmp moved into the work folder
    mkdir -p "$W"
    {
    for fn in detect_source_profile apply_profile_isolation restore_profile_isolation \
        prepare_game_environment wait_for_game_environment restore_gambatte_remap_lock \
        apply_gambatte_remap_lock patch_gambatte_remap_file switch_kids_profile \
        return_to_entry_profile disarm cmd_cleanup cmd_arm \
        undo_interrupted_profile_switch profile_isolation_in_place place_on_card; do
        sed -n "/^$fn() {/,/^}/p" "$KLF"
    done
    # cmd_run's start, as a function: from the active flag to the async prepare
    echo 'cmd_run_head() {'
    sed -n '/^cmd_run() {/,/^    prepare_game_environment_async$/p' "$KLF" |
        sed -n '/^    touch "\$kidsmode_active_flag"$/,$p'
    echo '}'
    } | sed -e 's#/mnt/SDCARD#$SD#g' -e 's#/tmp/kid#$V/tmp/kid#g' \
            -e 's#exec /bin/sh "\$appdir/kid_mode_loop.sh" \(arm\|run\)#echo \1 > "$V/reexec"; exit 0#' \
            -e 's#^    (sleep 2; sync) &$#    :#' > "$W/fns.sh"

    n=1
    bad=0
    while [ $n -le 150 ]; do
        out=$(KIDS_CUT=$n sh "$SELF" "$KLF" "$W" "$SCEN" "$STALE" 2>&1)
        [ $? -eq 3 ] && break
        case "$out" in
            *'final: OK'*) case "$out" in *BAD*) bad=$((bad + 1)); echo "$out" ;; esac ;;
            *) bad=$((bad + 1)); echo "$out" ;;
        esac
        n=$((n + 1))
    done
    echo "$SCEN${STALE:+ after $STALE}: $((n - 1)) cuts, $bad bad"
    [ $n -gt 1 ] && [ $bad -eq 0 ]
    exit
fi

# ---- one cut ----
V=$W
FNS=$W/fns.sh
CUTN=$KIDS_CUT
SD="$V/sd"
sysdir="$SD/.tmp_update"; appdir="$SD/App/KidsMode"
flagfile="$SD/.kidmode"
kidsmode_active_flag="$V/tmp/kidsmode"
checkoff_dst="$V/tmp/checkoff"
keymap_checked="$V/tmp/keymap_checked"; theme_osd_cache="$V/tmp/osd"; hook_checked="$V/tmp/hook"
timesup_since_file="$V/tmp/tss"; timesup_resume_file="$V/tmp/tsr"; parent_menu_active_file="$V/tmp/pma"
game_prepare_pid_file="$V/tmp/prep.pid"; uiresult="$V/tmp/uiresult"
RA_CHECKED="$V/tmp/ra_checked"
backupdir="$SD/Saves/KidsMode"
source_profile_file="$backupdir/source_profile.txt"
entry_profile_file="$backupdir/entry_profile.txt"
current_profile="$SD/Saves/CurrentProfile"
onion_system_json="$SD/system.json"
isolated_subdirs="saves states romScreens"
profile_isolation_marker="$backupdir/profile_isolation_active"
game_environment_marker="$backupdir/game_environment_ready"
gambatte_remap_backup="$backupdir/gambatte-remaps.backup"
gambatte_remap_absent="$backupdir/gambatte-remaps.was-absent"
gambatte_remap_active="$backupdir/gambatte-remaps.active"
profile_selection_done=0; profile_timer_choice=0
log() { echo "    log: $*" >> "$V/log"; }
for f in apply_ra_lock restore_ra_lock restore_blf_lock restore_onion_battery_warning \
    ensure_fav_shortcut restore_keymap_override restore_configured_brightness stop_ticker \
    start_ticker infoPanel bootScreen themeSwitcher install_hook suppress_onion_battery_warning \
    repair_onion_favorites_if_needed apply_keymap_override uptime_cs ensure_pin set_timer_minutes \
    state_write update_remaining_now get_timer_minutes; do
    eval "$f() { :; }"
done
apply_ra_lock() { [ -f "$backupdir/retroarch.cfg.backup" ] || command touch "$backupdir/retroarch.cfg.backup"; }
restore_ra_lock() { command rm -f "$backupdir/retroarch.cfg.backup"; }
prepare_game_environment_async() { [ -f "$game_environment_marker" ] || prepare_game_environment; }
pick_start_session() {
    [ "$PICK" = "$source_profile" ] && return 0
    switch_kids_profile "$PICK" initial
}
set_source() { # as the top of the script does at each start
    source_profile="$(detect_source_profile "${1:-run}")"
    kids_profile="$SD/Saves/KidsProfile/$source_profile"
    profile_state_dir="$backupdir/$source_profile"
    gambatte_remap_dir="$current_profile/config/remaps/Gambatte"
    command mkdir -p "$backupdir" "$profile_state_dir"
}
# ---- cut injection: the n-th changing command is not run, the shell ends
tick() {
    [ "${TICK:-0}" = 1 ] || return 0
    n=$(cat "$V/step" 2> /dev/null); n=$((${n:-0} + 1)); echo "$n" > "$V/step"
    echo "$n $*" >> "$V/trace"
    [ "$n" -eq "${CUT:-0}" ] && { echo "    == CUT before: $*" >> "$V/log"; exit 99; }
    return 0
}
mv() { tick mv "$@"; command mv "$@"; }
rm() { tick rm "$@"; command rm "$@"; }
cp() { tick cp "$@"; command cp "$@"; }
mkdir() { tick mkdir "$@"; command mkdir "$@"; }
touch() { tick touch "$@"; command touch "$@"; }
sync() { tick sync; }
. "$FNS"
kidui_bin=/bin/sh; kidsplay=/bin/sh; kidsplay_vsync=/bin/sh; kidsplay_fb_reset=/bin/sh
S="$SD/Saves"

mkcard() {
    command rm -rf "$SD" "$V/tmp" "$V/log" "$V/trace" "$V/step" "$V/reexec"
    command mkdir -p "$V/tmp" "$S/CurrentProfile/saves" "$S/CurrentProfile/states" "$S/CurrentProfile/romScreens" \
        "$S/CurrentProfile/lists" "$S/CurrentProfile/theme" "$S/CurrentProfile/config" \
        "$S/GuestProfile/saves" "$S/GuestProfile/states" "$S/GuestProfile/lists" "$S/GuestProfile/theme" \
        "$S/KidsProfile/Main/saves" "$S/KidsProfile/Guest/saves" "$S/KidsMode" "$SD/Roms" \
        "$SD/App/Guest_Mode/data" "$SD/.tmp_update"
    echo main > "$S/CurrentProfile/who"; echo guest > "$S/GuestProfile/who"
    echo MAIN-PARENT > "$S/CurrentProfile/saves/p.srm"; echo MAIN-PARENT > "$S/CurrentProfile/states/p.st"
    echo GUEST-PARENT > "$S/GuestProfile/saves/p.srm"; echo GUEST-PARENT > "$S/GuestProfile/states/p.st"
    echo '{"main":"old"}' > "$S/CurrentProfile/lists/favourite.json"
    echo '{"guest":1}' > "$S/GuestProfile/lists/favourite.json"
    echo /T/MainTheme/ > "$S/CurrentProfile/theme/currentTheme"; echo /T/GuestTheme/ > "$S/GuestProfile/theme/currentTheme"
    echo KID-MAIN > "$S/KidsProfile/Main/saves/p.srm"; echo KID-GUEST > "$S/KidsProfile/Guest/saves/p.srm"
    echo '{"main":1}' > "$SD/Roms/favourite.json"
    printf '{"theme": "/T/MainTheme/"}\n' > "$SD/system.json"
    echo on > "$SD/App/Guest_Mode/data/configON.json"; echo off > "$SD/App/Guest_Mode/data/configOFF.json"
    echo off > "$SD/App/Guest_Mode/config.json"
    [ -n "$STALE" ] && echo "$STALE" > "$S/KidsMode/source_profile.txt"
    return 0
}
reboot_() { command rm -rf "$V/tmp"; command mkdir -p "$V/tmp"; command rm -f "$V/reexec"; }
# phases; $1 = 1 to inject the cut in this phase
ph() { # tick? name
    echo "  [$2]" >> "$V/log"
    ( TICK="$1"; CUT="$CUTN"; "$2" ); rc=$?
    return $rc
}
p_arm() { set_source arm; cmd_arm; }
p_arm2() { set_source arm; profile_selection_done=1; cmd_arm; }
p_run() { set_source run; [ -f "$flagfile" ] || exit 0; cmd_run_head; }
p_switch() { set_source run; cmd_run_head; switch_kids_profile "$TARGET"; }
p_unlock() { set_source run; cmd_run_head; disarm; }
p_cleanup() { set_source cleanup; cmd_cleanup; }
play() { command mkdir -p "$S/CurrentProfile/saves"; echo "+kid" >> "$S/CurrentProfile/saves/p.srm"; }
arm_full() { # $1 tick
    PICK="$PICKP" ph "$1" p_arm || return $?
    if [ "$(cat "$V/reexec" 2> /dev/null)" = arm ]; then command rm -f "$V/reexec"; ph "$1" p_arm2 || return $?; fi
}
boot() {
    reboot_
    if [ -f "$flagfile" ]; then
        ph 0 p_run
    else
        for m in game_environment_ready profile_isolation_active retroarch.cfg.backup keymap.json.backup \
            keymap-was-absent blue_light.sh.backup gambatte-remaps.active profile-parked-saves \
            profile-parked-states profile-parked-romScreens entry_profile.txt; do
            if [ -e "$S/KidsMode/$m" ]; then ph 0 p_cleanup; break; fi
        done
    fi
}
mid() { # armed after the boot: what would the kid play on
    [ -f "$flagfile" ] || return 0
    w=$(cat "$S/CurrentProfile/who" 2> /dev/null); sv=$(head -n 1 "$S/CurrentProfile/saves/p.srm" 2> /dev/null)
    src=$(cat "$S/KidsMode/source_profile.txt" 2> /dev/null)
    echo "armed: profile=${w:-NONE} kid-plays-on=${sv:-NOTHING} source=$src"
    case "$sv" in *PARENT*) echo "BAD kid on the parent's save" ;; esac
    [ -n "$w" ] || echo "BAD CurrentProfile without identity (new/empty)"
}
final() {
    bad=""
    w=$(cat "$S/CurrentProfile/who" 2> /dev/null)
    [ "$w" = main ] || bad="$bad|current profile is '${w:-NONE}', not main"
    for pr in main guest; do
        up=$(echo $pr | tr a-z A-Z)
        if [ "$w" = "$pr" ]; then d="$S/CurrentProfile"; elif [ $pr = main ]; then d="$S/MainProfile"; else d="$S/GuestProfile"; fi
        [ "$(cat "$d/who" 2> /dev/null)" = $pr ] || { bad="$bad|$pr profile not at ${d##*/}"; continue; }
        [ "$(cat "$d/saves/p.srm" 2> /dev/null)" = "$up-PARENT" ] || bad="$bad|$pr parent's save is '$(tr '\n' ' ' < "$d/saves/p.srm" 2> /dev/null)'"
        [ "$(cat "$d/states/p.st" 2> /dev/null)" = "$up-PARENT" ] || bad="$bad|$pr parent's state wrong"
        if [ "$w" = "$pr" ]; then
            [ "$(cat "$SD/Roms/favourite.json" 2> /dev/null)" = "{\"$pr\":1}" ] || bad="$bad|Roms lists are '$(cat "$SD/Roms/favourite.json" 2> /dev/null)'"
            grep -q "$(echo $pr | sed 's/^m/M/; s/^g/G/')Theme" "$SD/system.json" || bad="$bad|theme in system.json: $(cat "$SD/system.json")"
        else
            [ "$(cat "$d/lists/favourite.json" 2> /dev/null)" = "{\"$pr\":1}" ] || bad="$bad|$pr saved lists are '$(cat "$d/lists/favourite.json" 2> /dev/null)'"
            grep -q "$(echo $pr | sed 's/^m/M/; s/^g/G/')Theme" "$d/theme/currentTheme" 2> /dev/null || bad="$bad|$pr saved theme: $(cat "$d/theme/currentTheme" 2> /dev/null)"
        fi
    done
    [ -d "$S/MainProfile" ] && [ -d "$S/GuestProfile" ] && bad="$bad|both MainProfile and GuestProfile parked"
    for k in Main Guest; do
        up=$(echo $k | tr a-z A-Z)
        case "$(head -n 1 "$S/KidsProfile/$k/saves/p.srm" 2> /dev/null)" in KID-$up) ;; *) bad="$bad|kid $k save is '$(tr '\n' ' ' < "$S/KidsProfile/$k/saves/p.srm" 2> /dev/null)'" ;; esac
    done
    [ -e "$S/KidsMode/profile-recovery" ] && bad="$bad|profile-recovery: $(ls "$S/KidsMode/profile-recovery" | tr '\n' ' ')"
    ls -d "$S/KidsMode"/profile-parked-* > /dev/null 2>&1 && bad="$bad|something still parked"
    [ -e "$S/KidsMode/entry_profile.txt" ] && bad="$bad|entry_profile.txt left"
    [ -e "$flagfile" ] && bad="$bad|still armed"
    [ -e "$S/KidsMode/game_environment_ready" ] && bad="$bad|game_environment_ready left"
    if [ -z "$bad" ]; then echo "final: OK"; else echo "final: BAD$bad" | tr '|' '\n' | sed '2,$s/^/        - /'; fi
}

mkcard
PICKP=Main
case "$SCEN" in
    switch)      # armed from Main; Main -> Guest in the parent menu, cut
        arm_full 0; ph 0 p_run; TARGET=Guest ph 1 p_switch ;;
    switchback)  # armed from Main, in Guest; Guest -> Main, cut
        arm_full 0; ph 0 p_run; TARGET=Guest ph 0 p_switch; command rm -f "$V/reexec"; ph 0 p_run; TARGET=Main ph 1 p_switch ;;
    arm)         # arming from Main, Guest picked, cut
        PICKP=Guest; arm_full 1 ;;
    armsame)     # arming from Main, Main picked, cut
        arm_full 1 ;;
    unlock)      # armed from Main, no switch; unlock cut
        arm_full 0; ph 0 p_run; play; ph 1 p_unlock ;;
    unlockg)     # armed from Main, switched to Guest; unlock cut
        arm_full 0; ph 0 p_run; TARGET=Guest ph 0 p_switch; command rm -f "$V/reexec"; ph 0 p_run; play; ph 1 p_unlock ;;
esac
rc=$?
cutline=$(grep 'CUT before' "$V/log" | sed 's/.*CUT before: //; s#'"$SD"'/##g')
if [ "$CUTN" != 0 ] && [ -z "$cutline" ]; then echo "cut $CUTN: beyond the last step"; exit 3; fi
echo "cut $CUTN: before '${cutline:-none}'"
boot
m=$(mid); [ -n "$m" ] && echo "   $m"
if [ -f "$flagfile" ]; then play; ph 0 p_unlock; fi
echo "   $(final)"
