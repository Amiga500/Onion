#!/bin/sh
# MiniCinema 1.3.2 - RedOnion standalone video player (KidsPlay-derived).
# Copyright 2026 MiniCinema contributors; KidsPlay engine by Veuks.
set -u
APP=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd -P) || exit 1
SYS=/mnt/SDCARD/.tmp_update
MIYOO=/mnt/SDCARD/miyoo
SD_ROOT=/mnt/SDCARD
DEFAULT_MEDIA="$SD_ROOT/Media/Videos"
MEDIA=$DEFAULT_MEDIA
BR="$APP/minicinema"
PLAYER="$APP/minicinema-player"
FBMODE=
for candidate in "$SYS/bin/fbmode" "$MIYOO/app/fbmode" /usr/bin/fbmode; do
    if [ -x "$candidate" ]; then FBMODE="$candidate"; break; fi
done
if [ -z "$FBMODE" ]; then
    FBMODE=$(command -v fbmode 2>/dev/null || true)
fi
SELECTED=/tmp/minicinema_selected
DELETE_NEXT_FILE=/tmp/minicinema_delete_next
POSRUNTIME="/tmp/minicinema_position.$$"
EXIT_FILE="/tmp/minicinema_exit.$$"
BACK_FILE="/tmp/minicinema_back.$$"
NEXT_FILE="/tmp/minicinema_next.$$"
NEXT_CANCEL_FILE="/tmp/minicinema_next_cancel.$$"
SLEEP_FIRED_FILE="/tmp/minicinema_sleep_fired.$$"
PREV_FILE="/tmp/minicinema_prev.$$"
DURRUNTIME="/tmp/minicinema_duration.$$"
SEEK_END_FILE="/tmp/minicinema_seek_end.$$"
FRAME_OK_FILE="/tmp/minicinema_frame_ok.$$"
REASON_FILE="/tmp/minicinema_reason.$$"
RESTART_FILE=/tmp/minicinema_restart
PLAYLIST_FILE="$APP/data/playlist.txt"
SESSION_LIST="/tmp/minicinema_list.$$"
SHUFFLE_SEEN="/tmp/minicinema_seen.$$"
AUTO_MODE_FILE="/tmp/minicinema_auto_mode.$$"
AUTO_TARGET=
FORCE_START=0
COMPLETED_INDEX="$APP/resume/completed.tsv"
BAD_INDEX="$APP/resume/bad.tsv"
SETTINGS_FILE="$APP/data/player-settings.conf"
PLAY_KIND=back
LOG="$APP/reports/last-play.log"
ERROR_FILE=/tmp/minicinema_error
PROGRESS_INDEX="$APP/resume/index.tsv"
APP_EXIT_REQUESTED=0
VIDEO_PLAYING_OWNED=0
BATTERY_DISPLAY_FLAG=/tmp/hasBatteryDisplay
BATTERY_DISPLAY_OWNED=0
FB_PROBED=0
PLAY_CONTEXT=browser
SHUTDOWN_CAPTURED=0
ACTIVE_CHILD=
CPU_POLICY=/sys/devices/system/cpu/cpufreq/policy0
if [ ! -r "$CPU_POLICY/scaling_governor" ]; then
    CPU_POLICY=/sys/devices/system/cpu/cpu0/cpufreq
fi
CPU_BOOST_ATTEMPTED=0
CPU_STATE=/tmp/minicinema_cpu_state
CPU_KIND=
CPU_ORIGINAL_GOV=
CPU_ORIGINAL_MAX=0
CPU_REQUEST=0
CPU_PREVIOUS=0
CPU_PHASE=pending
CPU_TIMEOUT_STYLE=unknown
CPU_TIMEOUT_BUSYBOX=0
SLEEP_SESSION_ACTIVE=0
SLEEP_DEADLINE=0
SLEEP_END_VIDEO=0
BACKLIGHT_PATH=/sys/devices/soc0/soc/1f003400.pwm/pwm/pwmchip0/pwm0/duty_cycle
BACKLIGHT_SAVED=/tmp/minicinema_backlight
BOOT_RESUME="$APP/data/boot_resume"
SAVED_COMMAND="$APP/data/cmd_to_run.saved"
ONION_COMMAND="$SYS/cmd_to_run.sh"
PATH="$SYS/bin:$PATH"
export PATH
mkdir -p "$APP/resume" "$APP/data" "$APP/overlays" || exit 1
# Keep the original default available for the folder picker and fallback.
mkdir -p "$DEFAULT_MEDIA" 2>/dev/null || :
# Respect RedOnion's global diagnostic switch. Without it, never create,
# truncate or append the on-card log, and discard program diagnostics.
LOG_ENABLED=0
LOG_DEST=/dev/null
if [ -f "$SYS/config/.logging" ]; then
    mkdir -p "$APP/reports" || exit 1
    LOG_ENABLED=1
    LOG_DEST="$LOG"
    # Keep the previous diagnostic session through one relaunch. Never rotate
    # logs when system logging is off, and do not grow an unbounded history.
    if [ -f "$LOG" ] && ! mv -f "$LOG" "$APP/reports/last-play.prev.log"; then
        # A logging problem must never prevent playback or erase the old log.
        LOG_ENABLED=0
        LOG_DEST=/dev/null
    fi
    if [ "$LOG_ENABLED" -eq 1 ] && ! : > "$LOG"; then
        LOG_ENABLED=0
        LOG_DEST=/dev/null
    fi
fi
log() {
    [ "$LOG_ENABLED" -eq 1 ] || return 0
    printf '%s\n' "$*" >> "$LOG"
}
# Read one key without executing the settings file as shell code.
mc_setting() {
    [ -r "$SETTINGS_FILE" ] || return 0
    awk -F= -v wanted="$1" '{ sub(/\r$/, "") }
        $1 == wanted && index($0, "=") { value=substr($0, index($0, "=")+1) } END { print value }' "$SETTINGS_FILE"
}
# Snapshot per-video settings in one awk process. Fixed output keys and
# prefixed values preserve empty strings, whitespace, and literal backslashes
# without sourcing configuration or evaluating its contents.
load_play_settings() {
    play_resume= play_audio= play_subtitle= play_night= play_scaler=
    play_performance= play_overlay= play_aspect= play_boost= play_sleep=
    [ -r "$SETTINGS_FILE" ] || return 0
    settings_snapshot=$(awk '
        BEGIN {
            n=split("remember_resume preferred_audio_language preferred_subtitle_language night_mode video_scaler performance_mode screen_overlay default_aspect_ratio cpu_boost sleep_timer_minutes", keys, " ")
            for (i=1;i<=n;i++) wanted[keys[i]]=1
        }
        { sub(/\r$/, ""); p=index($0,"=")
          if (p && (substr($0,1,p-1) in wanted))
              values[substr($0,1,p-1)]=substr($0,p+1) }
        END { for(i=1;i<=n;i++) print keys[i] "=" values[keys[i]] }
    ' "$SETTINGS_FILE") || return 0
    while IFS= read -r setting_line; do
        value=${setting_line#*=}
        case "${setting_line%%=*}" in
            remember_resume) play_resume=$value ;;
            preferred_audio_language) play_audio=$value ;;
            preferred_subtitle_language) play_subtitle=$value ;;
            night_mode) play_night=$value ;;
            video_scaler) play_scaler=$value ;;
            performance_mode) play_performance=$value ;;
            screen_overlay) play_overlay=$value ;;
            default_aspect_ratio) play_aspect=$value ;;
            cpu_boost) play_boost=$value ;;
            sleep_timer_minutes) play_sleep=$value ;;
        esac
    done <<EOF
$settings_snapshot
EOF
}
# CPU policy ownership is per playback chain. The marker is RAM-only and is
# written before changing the policy, so a later launch can recover a kill.
# Never execute marker contents as shell code. A live owner is left alone.
cpu_dynamic_governor() {
    case "$1" in ondemand|conservative|schedutil|interactive) return 0 ;; esac
    return 1
}
cpu_stock_clock() {
    case "$1" in 1199|1200) return 0 ;; esac
    return 1
}
cpu_read_policy() {
    cpu_now_governor= cpu_now_max=
    IFS= read -r cpu_now_governor < "$CPU_POLICY/scaling_governor" 2>/dev/null &&
        IFS= read -r cpu_now_max < "$CPU_POLICY/scaling_max_freq" 2>/dev/null || return 1
    case "$cpu_now_max" in ''|*[!0-9]*) return 1 ;; esac
    [ -n "$cpu_now_governor" ]
}
# BusyBox 1.20 uses -t SECS; modern BusyBox/coreutils use positional SECS.
# No unbounded fallback if timeout is absent or unrecognized.
cpu_timeout_run() {
    if [ "$CPU_TIMEOUT_BUSYBOX" -eq 1 ]; then busybox timeout "$@";
    else timeout "$@"; fi
}
cpu_timeout_init() {
    [ "$CPU_TIMEOUT_STYLE" != unknown ] && [ "$CPU_TIMEOUT_STYLE" != none ] && return 0
    [ "$CPU_TIMEOUT_STYLE" = none ] && return 1
    CPU_TIMEOUT_STYLE=none
    command -v cpuclock >/dev/null 2>&1 || return 1
    if ! command -v timeout >/dev/null 2>&1; then
        command -v busybox >/dev/null 2>&1 || return 1
        CPU_TIMEOUT_BUSYBOX=1
    fi
    cpu_timeout_help=$(cpu_timeout_run --help 2>&1 || :)
    case "$cpu_timeout_help" in
        *'-t SECS'*|*'-t SECONDS'*) CPU_TIMEOUT_STYLE=legacy ;;
        *SECS*|*DURATION*|*SECONDS*) CPU_TIMEOUT_STYLE=modern ;;
        *) return 1 ;;
    esac
}
cpu_clock() {
    cpu_timeout_init || return 1
    case "$CPU_TIMEOUT_STYLE" in
        legacy) cpu_timeout_run -t 3 -s KILL cpuclock "$@" ;;
        modern) cpu_timeout_run -s KILL 3 cpuclock "$@" ;;
        *) return 1 ;;
    esac
}
cpu_read_clock() {
    clock_read=$(cpu_clock 2>/dev/null) || return 1
    case "$clock_read" in
        [0-9][0-9][0-9]|[0-9][0-9][0-9][0-9]) printf '%s\n' "$clock_read" ;;
        *) return 1 ;;
    esac
}
cpu_save_state() {
    # phase: pending before mutation; active after readback; restoring before
    # the stock PLL write. The last phase makes an interrupted restore retryable.
    (umask 077; printf '%s %s %s %s %s %s %s\n' "$$" "$CPU_KIND" \
        "$CPU_ORIGINAL_GOV" "$CPU_ORIGINAL_MAX" "$CPU_REQUEST" "$CPU_PREVIOUS" \
        "$CPU_PHASE" > "$CPU_STATE.$$" && mv -f "$CPU_STATE.$$" "$CPU_STATE") || {
        rm -f "$CPU_STATE.$$"; return 1;
    }
}
cpu_clear_state() {
    rm -f "$CPU_STATE" "$CPU_STATE.$$" || return 1
    CPU_KIND=
}
# Restore the governor-only ownership first, even when no PLL boost was used.
# Keep ownership on I/O failure, so cleanup/TERM or the next launch can retry.
restore_cpu_boost() {
    [ -n "$CPU_KIND" ] || return 0
    if ! cpu_read_policy; then
        log 'CPU: cannot read policy for restoration; retaining recovery state'
        return 0
    fi
    if [ "$cpu_now_max" != "$CPU_ORIGINAL_MAX" ]; then
        log 'CPU: frequency limit changed externally; leaving policy alone'
        cpu_clear_state || :; return 0
    fi
    if [ "$CPU_KIND" = performance ]; then
        if [ "$cpu_now_governor" != performance ]; then
            log 'CPU: governor already restored or changed externally'
            cpu_clear_state || :; return 0
        fi
        if printf '%s\n' "$CPU_ORIGINAL_GOV" > "$CPU_POLICY/scaling_governor" 2>/dev/null; then
            log "CPU: restored $CPU_ORIGINAL_GOV governor"
            cpu_clear_state || :
        else
            log 'CPU: governor restore failed; retaining recovery state'
        fi
        return 0
    fi
    if [ "$cpu_now_governor" != userspace ]; then
        log 'CPU BOOST: governor already restored or changed externally; leaving clock alone'
        cpu_clear_state || :; return 0
    fi
    boost_now=$(cpu_read_clock) || boost_now=
    if [ -z "$boost_now" ]; then
        log 'CPU BOOST: unknown readback; retaining recovery state'
        return 0
    fi
    if [ "$boost_now" != "$CPU_REQUEST" ]; then
        # A partial application can pin the stock (or previous dynamic) clock.
        # A verified overclock returning to stock is ours only after we have
        # explicitly started restoration. Other overclocks are never touched.
        if [ "$CPU_PHASE" = pending ] && { cpu_stock_clock "$boost_now" ||
            [ "$boost_now" = "$CPU_PREVIOUS" ]; }; then
            log "CPU BOOST: recovering unverified state ($boost_now MHz)"
        elif [ "$CPU_PHASE" = restoring ] && cpu_stock_clock "$boost_now"; then
            :
        else
            log 'CPU BOOST: current clock changed externally; not restoring'
            cpu_clear_state || :; return 0
        fi
    fi
    # Commit restore intent before touching PLL. In-memory ownership stays
    # armed until governor restoration succeeds, including during TERM traps.
    if [ "$CPU_PHASE" != restoring ]; then
        # Pending attempts at a previous dynamic clock need a stock PLL write.
        # Keep the pending phase until that write is verified, so it remains
        # retryable if the set command fails without changing the clock.
        if [ "$CPU_PHASE" != pending ] || [ "$boost_now" = "$CPU_REQUEST" ] ||
            cpu_stock_clock "$boost_now"; then
            cpu_old_phase=$CPU_PHASE
            CPU_PHASE=restoring
            if ! cpu_save_state; then CPU_PHASE=$cpu_old_phase; return 0; fi
        fi
    fi
    if ! cpu_stock_clock "$boost_now"; then
        cpu_clock 1200 >> "$LOG_DEST" 2>&1 || log 'CPU BOOST: stock set command failed'
    fi
    boost_restored=$(cpu_read_clock) || boost_restored=
    if ! cpu_stock_clock "$boost_restored"; then
        log 'CPU BOOST: could not verify stock clock restoration; retaining recovery state'
        return 0
    fi
    # Recheck the policy after the command before touching the governor.
    if ! cpu_read_policy; then return 0; fi
    if [ "$cpu_now_governor" != userspace ] || [ "$cpu_now_max" != "$CPU_ORIGINAL_MAX" ]; then
        log 'CPU BOOST: policy changed during restoration; leaving it alone'
        cpu_clear_state || :; return 0
    fi
    if printf '%s\n' "$CPU_ORIGINAL_GOV" > "$CPU_POLICY/scaling_governor" 2>/dev/null; then
        log "CPU BOOST: restored stock clock and $CPU_ORIGINAL_GOV governor"
        cpu_clear_state || :
    else
        log 'CPU BOOST: could not restore governor; retaining recovery state'
    fi
    return 0
}
recover_cpu_state() {
    [ -f "$CPU_STATE" ] && [ ! -L "$CPU_STATE" ] || return 0
    cpu_pid= cpu_kind= cpu_gov= cpu_max= cpu_req= cpu_prev= cpu_phase= cpu_extra=
    if ! IFS=' ' read -r cpu_pid cpu_kind cpu_gov cpu_max cpu_req cpu_prev cpu_phase cpu_extra < "$CPU_STATE"; then
        log 'CPU: unreadable recovery marker; not changing policy'; return 0
    fi
    case "$cpu_pid" in ''|*[!0-9]*|0|1) return 0 ;; esac
    [ -z "$cpu_extra" ] || return 0
    case "$cpu_max" in ''|*[!0-9]*) return 0 ;; esac
    case "$cpu_phase" in pending|active|restoring) ;; *) return 0 ;; esac
    case "$cpu_kind" in
        performance)
            cpu_dynamic_governor "$cpu_gov" && [ "$cpu_req" = 0 ] && [ "$cpu_prev" = 0 ] || return 0 ;;
        boost)
            case "$cpu_gov" in userspace|performance|ondemand|conservative|schedutil|interactive) ;; *) return 0 ;; esac
            case "$cpu_req" in 1400|1600|1800) ;; *) return 0 ;; esac
            case "$cpu_prev" in [0-9][0-9][0-9]|[0-9][0-9][0-9][0-9]) ;; *) return 0 ;; esac
            [ "$cpu_prev" -ge 100 ] && [ "$cpu_prev" -le 1200 ] && [ "$cpu_max" = 1200000 ] || return 0 ;;
        *) return 0 ;;
    esac
    if kill -0 "$cpu_pid" 2>/dev/null; then
        log 'CPU: recovery marker has a live owner; leaving policy alone'; return 0
    fi
    CPU_KIND=$cpu_kind CPU_ORIGINAL_GOV=$cpu_gov CPU_ORIGINAL_MAX=$cpu_max
    CPU_REQUEST=$cpu_req CPU_PREVIOUS=$cpu_prev CPU_PHASE=$cpu_phase
    log "CPU: recovering stale $CPU_KIND state"
    restore_cpu_boost
}
start_stock_performance() {
    [ -z "$CPU_KIND" ] && [ ! -e "$CPU_STATE" ] && [ ! -L "$CPU_STATE" ] || return 0
    cpu_read_policy && cpu_dynamic_governor "$cpu_now_governor" &&
        [ -w "$CPU_POLICY/scaling_governor" ] || return 0
    CPU_KIND=performance CPU_ORIGINAL_GOV=$cpu_now_governor CPU_ORIGINAL_MAX=$cpu_now_max
    CPU_REQUEST=0 CPU_PREVIOUS=0 CPU_PHASE=pending
    if ! cpu_save_state; then CPU_KIND=; return 0; fi
    if printf '%s\n' performance > "$CPU_POLICY/scaling_governor" 2>/dev/null; then
        log "CPU: performance governor during playback (limit $CPU_ORIGINAL_MAX kHz)"
    else
        log 'CPU: performance governor unavailable; recovering'
        restore_cpu_boost
    fi
    return 0
}
start_cpu_boost() {
    [ "$CPU_BOOST_ATTEMPTED" -eq 0 ] || return 0
    CPU_BOOST_ATTEMPTED=1
    [ -z "$CPU_KIND" ] && [ ! -e "$CPU_STATE" ] && [ ! -L "$CPU_STATE" ] || return 0
    boost_requested=$play_boost
    case "$boost_requested" in
        1400|1600|1800) ;;
        *) start_stock_performance; return 0 ;;
    esac
    if ! cpu_timeout_init || ! cpu_read_policy || [ "$cpu_now_max" != 1200000 ] ||
       [ ! -w "$CPU_POLICY/scaling_governor" ] || [ ! -w "$CPU_POLICY/scaling_setspeed" ]; then
        log 'CPU BOOST: missing bounded clock utility or unknown/non-stock policy; skipped'
        start_stock_performance; return 0
    fi
    boost_governor=$cpu_now_governor
    boost_clock=$(cpu_read_clock) || boost_clock=
    if [ -z "$boost_clock" ]; then
        log 'CPU BOOST: invalid clock readback; skipped'
        # Unknown PLL state: do not change the governor as a fallback.
        return 0
    fi
    case "$boost_governor" in
        userspace|performance) cpu_stock_clock "$boost_clock" || return 0 ;;
        ondemand|conservative|schedutil|interactive)
            [ "$boost_clock" -ge 100 ] && [ "$boost_clock" -le 1200 ] || return 0 ;;
        *) return 0 ;;
    esac
    CPU_KIND=boost CPU_ORIGINAL_GOV=$boost_governor CPU_ORIGINAL_MAX=$cpu_now_max
    CPU_REQUEST=$boost_requested CPU_PREVIOUS=$boost_clock CPU_PHASE=pending
    if ! cpu_save_state; then CPU_KIND=; return 0; fi
    log "CPU BOOST: requested $CPU_REQUEST MHz; previous $boost_clock MHz, $boost_governor governor"
    if ! cpu_clock "$CPU_REQUEST" >> "$LOG_DEST" 2>&1; then
        log 'CPU BOOST: set command failed or timed out; checking partial application'
    fi
    boost_after=$(cpu_read_clock) || boost_after=
    log "CPU BOOST: readback ${boost_after:-unavailable} MHz"
    if [ "$boost_after" = "$CPU_REQUEST" ]; then
        CPU_PHASE=active
        cpu_save_state || log 'CPU BOOST: could not update recovery marker'
        log "CPU BOOST: $CPU_REQUEST MHz applied"
    else
        log 'CPU BOOST: could not verify requested clock; recovering partial attempt'
        restore_cpu_boost
        # Only fall back when we know the PLL returned to stock (or the set
        # never changed it), not when another process changed the clock.
        if [ -z "$CPU_KIND" ] && cpu_read_policy && cpu_dynamic_governor "$cpu_now_governor" &&
            boost_after=$(cpu_read_clock) && [ "$boost_after" -ge 100 ] && [ "$boost_after" -le 1200 ]; then
            start_stock_performance
        fi
    fi
    return 0
}

# Match the browser's canonical SD-card paths and reject symlink components.
# cd -P can hide traversals, so reject their lexical forms before resolving.
valid_media_root() (
    candidate=$1
    LC_ALL=C; export LC_ALL
    [ "${#candidate}" -le 750 ] || exit 1
    case "$candidate" in "$SD_ROOT"|"$SD_ROOT"/*) ;; *) exit 1 ;; esac
    case "$candidate" in */|*//*|*/./*|*/../*|*/.|*/..|*"$(printf '\t')"*|*"$(printf '\r')"*) exit 1 ;; esac
    # Check every component, including links that resolve back to the same path.
    remaining=${candidate#"$SD_ROOT"}
    checked=$SD_ROOT
    while [ -n "$remaining" ]; do
        remaining=${remaining#/}
        component=${remaining%%/*}
        checked="$checked/$component"
        [ -d "$checked" ] && [ ! -L "$checked" ] || exit 1
        case "$remaining" in */*) remaining=${remaining#"$component"} ;; *) remaining= ;; esac
    done
    [ -d "$candidate" ] || exit 1
    sd_real=$(CDPATH= cd -- "$SD_ROOT" && pwd -P) || exit 1
    candidate_real=$(CDPATH= cd -- "$candidate" && pwd -P) || exit 1
    case "$candidate_real" in "$sd_real"|"$sd_real"/*) exit 0 ;; *) exit 1 ;; esac
)
refresh_media_root() {
    candidate=$(mc_setting video_root)
    if valid_media_root "$candidate"; then
        MEDIA=$candidate
    else
        MEDIA=$DEFAULT_MEDIA
        valid_media_root "$MEDIA" || return 1
    fi
}

# A sleep timer covers the complete auto-next chain, not each new video.
# Refresh it after returning to the browser and selecting a new video.
start_sleep_session() {
    if [ "$SLEEP_SESSION_ACTIVE" -eq 1 ]; then return; fi
    SLEEP_SESSION_ACTIVE=1
    rm -f "$SLEEP_FIRED_FILE"
    SLEEP_DEADLINE=0
    SLEEP_END_VIDEO=0
    setting=$play_sleep
    case "$setting" in
        15|30|60|90)
            # Kernel uptime is independent of wall-clock synchronization.
            now=$(awk 'NR == 1 { split($1, a, "."); print a[1]; exit }' /proc/uptime 2>/dev/null || true)
            case "$now" in ''|*[!0-9]*) ;; *) SLEEP_DEADLINE=$((now + setting * 60));; esac
            ;;
        -1) SLEEP_END_VIDEO=1 ;;
    esac
    log "SLEEP TIMER: $setting, deadline=$SLEEP_DEADLINE, end_video=$SLEEP_END_VIDEO"
}
consume_sleep_timer() {
    if [ -f "$SLEEP_FIRED_FILE" ]; then
        SLEEP_DEADLINE=0
        rm -f "$SLEEP_FIRED_FILE"
        log 'SLEEP TIMER: expired; disabled for the rest of this playback session'
    fi
}
remember_resume_enabled() {
    # Enabled by default; an explicit 0 disables all position/history writes.
    [ -r "$SETTINGS_FILE" ] || return 0
    awk -F= '{ sub(/\r$/, "") } $1 == "remember_resume" { value=$2 }
        END { exit (value == "0") }' "$SETTINGS_FILE"
}
# Last-resort recovery when the player exits/crashes while it owns the PWM.
# The player removes this marker on a clean restoration.
restore_backlight() {
    if [ -r "$BACKLIGHT_SAVED" ]; then
        IFS= read -r duty < "$BACKLIGHT_SAVED" || true
        case "$duty" in
            ''|*[!0-9]*) ;;
            *) if [ "$duty" -gt 0 ] && [ "$duty" -le 1000000 ]; then
                   printf '%s\n' "$duty" > "$BACKLIGHT_PATH" 2>/dev/null || true
               fi ;;
        esac
        rm -f "$BACKLIGHT_SAVED"
    fi
}

# Preserve Onion's exact command only for a controlled shutdown, never on a
# normal return to MainUI. RedOnion must be tested for the same flag behavior.
record_shutdown() {
    [ -f /tmp/.offOrder ] || return 1
    if [ "$SHUTDOWN_CAPTURED" -eq 1 ]; then return 0; fi
    SHUTDOWN_CAPTURED=1
    if [ -r "$SAVED_COMMAND" ] && [ ! -e "$SYS/config/.noAutoStart" ]; then
        temporary="$APP/data/.boot_resume.$$"
        if printf '%s\n' "$PLAY_CONTEXT" > "$temporary" &&
            mv -f "$temporary" "$BOOT_RESUME" &&
            cp "$SAVED_COMMAND" "$ONION_COMMAND"; then
            log "SHUTDOWN: saved $PLAY_CONTEXT startup state"
        else
            rm -f "$BOOT_RESUME" "$temporary"
        fi
    else
        rm -f "$BOOT_RESUME"
    fi
    sync
    return 0
}

handle_term() {
    trap - TERM INT
    if [ -n "$ACTIVE_CHILD" ]; then
        kill -TERM "$ACTIVE_CHILD" 2>/dev/null || :
        wait "$ACTIVE_CHILD" 2>/dev/null || :
        ACTIVE_CHILD=
    fi
    restore_backlight
    restore_cpu_boost
    if record_shutdown; then exit 0; fi
    exit 143
}

cleanup() {
    restore_backlight
    restore_cpu_boost
    if [ -f /tmp/.offOrder ]; then record_shutdown || :; fi
    # Leave a pre-existing flag belonging to another process untouched.
    if [ "$VIDEO_PLAYING_OWNED" -eq 1 ]; then rm -f /tmp/video_playing; fi
    if [ "$BATTERY_DISPLAY_OWNED" -eq 1 ]; then rm -f "$BATTERY_DISPLAY_FLAG"; fi
    rm -f "$EXIT_FILE" "$BACK_FILE" "$NEXT_FILE" "$NEXT_CANCEL_FILE" "$PREV_FILE" \
        "$POSRUNTIME" "$DURRUNTIME" "$SEEK_END_FILE" "$FRAME_OK_FILE" "$REASON_FILE" \
        "$SELECTED" "$DELETE_NEXT_FILE" "$RESTART_FILE" "$SLEEP_FIRED_FILE" \
        "$SESSION_LIST" "$SHUFFLE_SEEN" "$AUTO_MODE_FILE"
}
trap cleanup 0
trap handle_term TERM INT
recover_cpu_state
# Suppress RedOnion's duplicate low-battery icon while MiniCinema is running.
# Noclobber makes creation exclusive: never claim or remove an existing flag.
if (set -C; : > "$BATTERY_DISPLAY_FLAG") 2>/dev/null; then
    BATTERY_DISPLAY_OWNED=1
fi
rm -f "$ERROR_FILE"
# A prior crashed instance may have left a dimmed screen.
restore_backlight
# Only snapshot a launch command that actually refers to MiniCinema. This
# protects against replacing another app's autostart command on poweroff.
if [ -r "$ONION_COMMAND" ]; then
    case "$(cat "$ONION_COMMAND")" in
        *'/MiniCinema/'*|*'/Emu/VIDEOS/'*) cp "$ONION_COMMAND" "$SAVED_COMMAND" ;;
        *) rm -f "$SAVED_COMMAND" ;;
    esac
else
    rm -f "$SAVED_COMMAND"
fi
# Consume one-shot boot state immediately, preventing reboot loops. A normal
# MainUI launch has /tmp/prev_state and must not consume the boot request.
BOOT_KIND=
if [ -r "$BOOT_RESUME" ]; then
    if [ ! -e /tmp/prev_state ] && [ ! -e "$SYS/config/.noAutoStart" ]; then
        IFS= read -r BOOT_KIND < "$BOOT_RESUME" || true
    fi
    rm -f "$BOOT_RESUME"
fi
case "$BOOT_KIND" in video|browser) ;; *) BOOT_KIND= ;; esac

# Same per-video hash as previous versions, now inside resume/.
position_file() {
    if command -v md5sum >/dev/null 2>&1; then
        key=$(printf '%s' "$1" | md5sum)
    else
        key=$(printf '%s' "$1" | cksum)
    fi
    key=${key%% *}
    case "$key" in ''|*[!0-9a-fA-F]*) return 1 ;; esac
    printf '%s/resume/.resume-%s.pos\n' "$APP" "$key"
}

# Uses the selected sort order written by the browser. No directory rescans in
# the playback engine. Paths are separated by newlines, like the selection file.
playlist_neighbor() {
    [ -r "$SESSION_LIST" ] || return 0
    MC_PATH_TARGET="$1" awk -v direction="$2" '
        $0 == ENVIRON["MC_PATH_TARGET"] {
            seen=1
            if(direction=="previous" && previous!="") {print previous;exit}
            next
        }
        seen && direction=="next" {print;exit}
        {previous=$0}
    ' "$SESSION_LIST"
}

# Snapshot a matching browser playlist for any playback entry point.
# Direct and boot launches never inherit an unrelated saved playlist.
start_playlist_session() {
    SLEEP_SESSION_ACTIVE=0
    FORCE_START=0
    : > "$SHUFFLE_SEEN" || return 1
    : > "$SESSION_LIST" || return 1
    [ -r "$PLAYLIST_FILE" ] || return 0
    MC_PATH_TARGET="$1" awk '$0 == ENVIRON["MC_PATH_TARGET"] {found=1} END {exit !found}' \
        "$PLAYLIST_FILE" || return 0
    while IFS= read -r entry || [ -n "$entry" ]; do
        [ -f "$entry" ] && printf '%s\n' "$entry"
    done < "$PLAYLIST_FILE" | awk '!seen[$0]++' > "$SESSION_LIST"
}

# Compute candidates for every mode before starting the player. A setting
# changed during playback can then select the correct target at EOF without
# doing a directory scan or starting a shell inside the player.
plan_playback() {
    previous=$(playlist_neighbor "$1" previous)
    following=$(playlist_neighbor "$1" next)
    [ -f "$previous" ] || previous=
    [ -f "$following" ] || following=
    directory_next=$following
    if [ -z "$directory_next" ] && [ -s "$SESSION_LIST" ]; then
        IFS= read -r directory_next < "$SESSION_LIST" || :
        [ -f "$directory_next" ] || directory_next=
    fi
    shuffle_next=
    shuffle_repeat_next=
    shuffle_new_cycle=0
    # Count the selected video as visited, including manual navigation. Exact
    # matching preserves paths containing spaces or literal backslashes.
    if [ -s "$SESSION_LIST" ]; then
        if ! MC_PATH_TARGET="$1" awk '$0 == ENVIRON["MC_PATH_TARGET"] {found=1;exit}
            END {exit !found}' "$SHUFFLE_SEEN"; then
            printf '%s\n' "$1" >> "$SHUFFLE_SEEN" || return 1
        fi
        shuffle_next=$(awk 'BEGIN {srand()}
            FILENAME==ARGV[1] {seen[$0]=1;next}
            !seen[$0] {if (rand()*++n<1) pick=$0}
            END {print pick}' "$SHUFFLE_SEEN" "$SESSION_LIST")
        [ -f "$shuffle_next" ] || shuffle_next=
        shuffle_repeat_next=$shuffle_next
        if [ -z "$shuffle_next" ]; then
            shuffle_new_cycle=1
            # Avoid immediately repeating the last video if another exists.
            shuffle_repeat_next=$(MC_PATH_TARGET="$1" awk 'BEGIN {srand()}
                $0 != ENVIRON["MC_PATH_TARGET"] {if (rand()*++n<1) pick=$0}
                END {if(n) print pick; else print ENVIRON["MC_PATH_TARGET"]}' "$SESSION_LIST")
            [ -f "$shuffle_repeat_next" ] || shuffle_repeat_next=
        fi
    fi
}

# Completed is separate from the resume index, so a video remains marked
# watched after clearing its resume position at normal end-of-file.
# A separate BAD index prevents broken or unsupported videos from showing as
# successfully completed, even if FFplay exits with status 0 before decoding.
# Every filter, append and rename must succeed before publishing an index.
# A subshell also keeps helper variables from clobbering play_video's state.
rewrite_history() (
    index=$1
    target=$2
    kind=$3
    add=$4
    temp="$index.tmp.$$"
    ok="$temp.ok"
    trap 'rm -f "$temp" "$ok"' 0
    trap 'exit 1' 1 2 3 15
    rm -f "$ok" || exit 1
    if [ -e "$index" ]; then
        # Older awk implementations may silently ignore failed buffered
        # stdout writes. Use cat as a checked writer and a separate success
        # marker for awk, rather than relying on non-portable pipefail.
        ( MC_PATH_TARGET="$target" awk -F "$(printf '\t')" -v kind="$kind" '
            (kind == "progress" ? $1 : $0) != ENVIRON["MC_PATH_TARGET"]
        ' "$index" && : > "$ok" ) | cat > "$temp" || exit 1
        [ -f "$ok" ] || exit 1
    else
        [ "$add" -eq 1 ] || exit 0
        : > "$temp" || exit 1
    fi
    if [ "$add" -eq 1 ]; then
        if [ "$kind" = progress ]; then
            printf '%s\t%s\t%s\n' "$target" "$5" "$6" >> "$temp" || exit 1
        else
            printf '%s\n' "$target" >> "$temp" || exit 1
        fi
    fi
    mv -f "$temp" "$index"
)

set_bad() {
    rewrite_history "$BAD_INDEX" "$1" full "$2" ||
        { log 'WARN: bad index update failed'; return 1; }
}

set_completed() {
    rewrite_history "$COMPLETED_INDEX" "$1" full "$2" ||
        { log 'WARN: completed index update failed'; return 1; }
}

# Exact path matching, including backslashes and literal BusyBox tab fields.
delete_index_entry() {
    rewrite_history "$1" "$2" "$3" 0
}

# Preview names are shared by equal stems across extensions (and FAT case).
# Examine the entire directory, not just the browser's first 512 entries.
preview_is_shared() (
    folder=$1
    stem=$2
    preview="$folder/Imgs/$stem.png"
    for entry in "$folder"/* "$folder"/.[!.]* "$folder"/..?*; do
        [ -f "$entry" ] || continue
        name=${entry##*/}
        case "$name" in
            *.[mM][pP]4|*.[mM][kK][vV]|*.[aA][vV][iI]|*.[mM][oO][vV]|*.[mM]4[vV]|\
            *.[wW][eE][bB][mM]|*.[mM][pP][gG]|*.[mM][pP][eE][gG]|*.[wW][mM][vV]|\
            *.[fF][lL][vV]|*.[tT][sS]|*.3[gG][pP]|*.[oO][gG][vV])
                candidate="$folder/Imgs/${name%.*}.png"
                if [ -e "$preview" ] && [ "$candidate" -ef "$preview" ]; then
                    printf '%s\n' "$stem"
                else
                    printf '%s\n' "${name%.*}"
                fi ;;
        esac
    done | LC_ALL=C MC_PREVIEW_STEM="$stem" awk '
        tolower($0) == tolower(ENVIRON["MC_PREVIEW_STEM"]) { found=1 }
        END { exit (found ? 0 : 3) }
    '
)

# Keep the deletion neighbor update atomic, including an explicit empty selection.
save_delete_selection() (
    state="$APP/data/.browser-selection.txt"
    temporary="$state.tmp.$$"
    trap 'rm -f "$temporary"' 0
    next_selection=
    if [ -f "$DELETE_NEXT_FILE" ]; then
        IFS= read -r next_selection < "$DELETE_NEXT_FILE" || :
    fi
    printf '%s\n' "$next_selection" > "$temporary" && mv -f "$temporary" "$state"
)

# Called only for a confirmed browser deletion (status 2), with no player
# running. Refuse paths outside the physical media root, symlinks and folders.
delete_browser_video() (
    target=$1
    case "$target" in "$MEDIA"/*) ;; *) exit 1 ;; esac
    folder=${target%/*}
    name=${target##*/}
    case "$name" in ''|.*|*/*) exit 1 ;; esac
    root_real=$(CDPATH= cd -- "$MEDIA" && pwd -P) || exit 1
    folder_real=$(CDPATH= cd -- "$folder" && pwd -P) || exit 1
    case "$folder_real" in "$root_real"|"$root_real"/*) ;; *) exit 1 ;; esac
    case "$name" in
        *.[mM][pP]4|*.[mM][kK][vV]|*.[aA][vV][iI]|*.[mM][oO][vV]|*.[mM]4[vV]|\
        *.[wW][eE][bB][mM]|*.[mM][pP][gG]|*.[mM][pP][eE][gG]|*.[wW][mM][vV]|\
        *.[fF][lL][vV]|*.[tT][sS]|*.3[gG][pP]|*.[oO][gG][vV]) ;;
        *) exit 1 ;;
    esac
    [ -f "$target" ] && [ ! -L "$target" ] || exit 1
    # No history or preview mutation until the actual video has been removed.
    rm -- "$target" || exit 1
    failed=0
    if posfile=$(position_file "$target"); then
        rm -f -- "$posfile" || failed=1
    else
        failed=1
    fi
    delete_index_entry "$PROGRESS_INDEX" "$target" progress || failed=1
    delete_index_entry "$COMPLETED_INDEX" "$target" full || failed=1
    delete_index_entry "$BAD_INDEX" "$target" full || failed=1
    if [ -e "$PLAYLIST_FILE" ]; then
        MC_PATH_TARGET="$target" awk '$0 == ENVIRON["MC_PATH_TARGET"] {found=1}
            END {if (!found) exit 3}' "$PLAYLIST_FILE"
        matched=$?
        case "$matched" in
            0) delete_index_entry "$PLAYLIST_FILE" "$target" full || failed=1 ;;
            3) ;; # Unrelated directory: leave the playlist untouched.
            *) failed=1 ;;
        esac
    fi
    # A deleted last-played video cannot be resumed. Never substitute a neighbor.
    last_played=
    if [ -r "$APP/data/.last-file.txt" ]; then
        IFS= read -r last_played < "$APP/data/.last-file.txt" || :
        if [ "$last_played" = "$target" ]; then
            rm -f "$APP/data/.last-file.txt" || failed=1
        fi
    fi
    stem=${name%.*}
    if [ ! -L "$folder/Imgs" ] && [ -e "$folder/Imgs/$stem.png" ]; then
        preview_is_shared "$folder" "$stem"
        shared=$?
        case "$shared" in
            0) ;; # Another video uses this preview.
            3) rm -f -- "$folder/Imgs/$stem.png" || failed=1 ;;
            *) failed=1 ;; # Unknown result: keep the preview.
        esac
    fi
    # The browser supplied its neighboring entry before exiting. Keep its
    # scroll position, and use an empty selection when the directory is empty.
    save_delete_selection || failed=1
    [ "$failed" -eq 0 ] || exit 2
    exit 0
)

# Separate status from video deletion: rmdir is atomic with respect to
# emptiness and cannot remove a non-empty directory, even with hidden files.
delete_browser_folder() (
    target=$1
    case "$target" in "$MEDIA"/*) ;; *) exit 1 ;; esac
    name=${target##*/}
    case "$name" in ''|.*) exit 1 ;; esac
    [ -d "$target" ] && [ ! -L "$target" ] || exit 1
    root_real=$(CDPATH= cd -- "$MEDIA" && pwd -P) || exit 1
    target_real=$(CDPATH= cd -- "$target" && pwd -P) || exit 1
    case "$target_real" in "$root_real"/*) ;; *) exit 1 ;; esac
    [ "$target_real" != "$root_real" ] || exit 1
    # The browser hides Imgs; remove it only if empty and not a symlink.
    if [ -d "$target/Imgs" ] && [ ! -L "$target/Imgs" ]; then
        rmdir -- "$target/Imgs" 2>/dev/null || :
    fi
    rmdir -- "$target" || exit 1
    save_delete_selection || :
    exit 0
)

ensure_audio() {
    if ! pgrep audioserver >/dev/null 2>&1; then
        if [ -x "$MIYOO/app/audioserver" ]; then
            volume=$(/customer/app/jsonval vol 2>/dev/null || true)
            case "$volume" in ''|*[!0-9]*) volume=20 ;; esac
            defvol=$(awk -v v="$volume" \
                'BEGIN { printf "%.0f\n", 48 * (log(1 + v) / log(10)) - 60 }')
            case "$defvol" in ''|*[!0-9-]*) defvol=-30 ;; esac
            "$MIYOO/app/audioserver" "$defvol" >/dev/null 2>&1 &
        fi
    fi
    i=0
    while [ "$i" -lt 40 ] && { ! pgrep audioserver >/dev/null 2>&1 ||
                                [ ! -e /tmp/audio_fifo_server ]; }; do
        sleep 0.1
        i=$((i+1))
    done
    if ! pgrep audioserver >/dev/null 2>&1 || [ ! -e /tmp/audio_fifo_server ]; then
        log 'WARN: audio FIFO unavailable; playback may be silent.'
    fi
}

prepare_display() {
    if [ -z "$FBMODE" ] || [ ! -x "$FBMODE" ]; then
        log 'ERROR: RedOnion fbmode not found (required for safe display handoff).'
        return 1
    fi
    # The Miyoo SDL2 player currently uses 640x480 with two pages.
    # Probe without changing geometry; RedOnion owns native mode restoration.
    if [ "$FB_PROBED" -eq 0 ]; then
        original=$("$FBMODE" --probe 2>> "$LOG_DEST" || true)
        [ -n "$original" ] && log "DISPLAY BEFORE: $original"
        FB_PROBED=1
    fi
    if ! "$FBMODE" 640x480 --pages 2 --preclear --no-clear >> "$LOG_DEST" 2>&1; then
        log 'ERROR: fbmode failed to set 640x480 with two pages.'
        return 1
    fi
    return 0
}

# "Rocky.II.srt" and "Rocky.II.en.srt" belong to "Rocky.II.mp4", not to "Rocky.mp4".
srt_of_other_video() {
    owner=${1%.srt}
    while [ "$owner" != "$stem" ] && [ "${#owner}" -gt "${#stem}" ]; do
        for ext in mp4 mkv avi mov m4v webm mpg mpeg wmv flv ts 3gp ogv; do
            [ ! -e "$owner.$ext" ] || return 0
        done
        owner=${owner%.*}
    done
    return 1
}

play_video() {
    PLAY_CONTEXT=video
    video=$1
    APP_EXIT_REQUESTED=0
    PLAY_KIND=back
    AUTO_TARGET=
    if [ ! -f "$video" ]; then
        log "ERROR: video missing: $video"
        return 1
    fi
    posfile=$(position_file "$video") || {
        log "ERROR: could not generate resume key: $video"
        return 1
    }
    load_play_settings
    RESUME_ENABLED=1
    if [ "$play_resume" = 0 ]; then RESUME_ENABLED=0; fi
    start=0
    if [ "$RESUME_ENABLED" -eq 1 ] && [ -r "$posfile" ]; then
        IFS= read -r start < "$posfile" || true
        case "$start" in ''|*[!0-9]*) start=0 ;; esac
        # Start three seconds before the saved checkpoint on any new player
        # launch. Do not subtract time again in the player or checkpoint path.
        if [ "$start" -gt 3 ]; then start=$((start - 3))
        elif [ "$start" -gt 0 ]; then start=0
        fi
    fi
    if [ -f "$RESTART_FILE" ]; then
        start=0
        rm -f "$RESTART_FILE"
        if [ "$RESUME_ENABLED" -eq 1 ]; then
            rm -f "$posfile"
            set_completed "$video" 0
        fi
    fi
    if [ "$FORCE_START" -eq 1 ]; then start=0; FORCE_START=0; fi
    checkpoint_output=$posfile
    position_output=$POSRUNTIME
    if [ "$RESUME_ENABLED" -eq 1 ]; then
        printf '%s\n' "$start" > "$POSRUNTIME"
    else
        # Neither a runtime position nor an SD-card checkpoint is needed.
        checkpoint_output=''
        position_output=''
        rm -f "$POSRUNTIME"
    fi
    rm -f "$DURRUNTIME" "$SEEK_END_FILE" "$FRAME_OK_FILE" "$REASON_FILE"
    preview_dir="${video%/*}/Imgs"
    preview_name="${video##*/}"
    preview_name="${preview_name%.*}"
    preview_file="$preview_dir/$preview_name.png"
    plan_playback "$video" || return 1
    has_previous=0
    has_next=0
    if [ -n "$previous" ] && [ -f "$previous" ]; then has_previous=1; fi
    if [ -n "$following" ] && [ -f "$following" ]; then has_next=1; fi
    title=${video##*/}
    title=${title%.*}
    # Browser selection is independent of playback history. The browser
    # clears its selection when it explicitly starts a video, not here.
    printf '%s\n' "$video" > "$APP/data/.last-file.txt"
    ensure_audio
    player_lib="$APP/libs:/config/lib:/customer/lib:$SYS/lib"
    # A page flip already waits for the screen refresh: no extra wait here.
    player_preload=
    if [ -r "$MIYOO/lib/libpadsp.so" ]; then
        player_preload="$MIYOO/lib/libpadsp.so"
    else
        log 'WARN: libpadsp missing; DSP audio bridge unavailable.'
    fi
    unset PADSP_NO_DSP
    pref_audio=$play_audio
    pref_subtitle=$play_subtitle
    case "$pref_audio" in eng|swe|deu|fra|spa|jpn|ita|nld|nor|dan|fin|zho|por|ara|tur|pol) ;; *) pref_audio=auto ;; esac
    case "$pref_subtitle" in eng|swe|deu|fra|spa|jpn|ita|nld|nor|dan|fin|zho|por|ara|tur|pol) ;; *) pref_subtitle=auto ;; esac
    night_mode=$play_night
    [ "$night_mode" = 1 ] || night_mode=0
    # Preferred external subtitle, then untagged file, then any other named
    # language. Never interpolate an untrusted settings value into a glob.
    subtitle=''
    stem=${video%.*}
    case "$pref_subtitle" in
        swe) aliases='swe sv' ;; eng) aliases='eng en' ;;
        deu) aliases='deu de ger' ;; fra) aliases='fra fr fre' ;;
        spa) aliases='spa es' ;; jpn) aliases='jpn ja' ;;
        ita) aliases='ita it' ;; nld) aliases='nld nl dut' ;;
        nor) aliases='nor no nob nno nb nn' ;; dan) aliases='dan da' ;;
        fin) aliases='fin fi' ;; zho) aliases='zho zh chi' ;;
        por) aliases='por pt pob pb' ;; ara) aliases='ara ar' ;;
        tur) aliases='tur tr' ;; pol) aliases='pol pl' ;;
        *) aliases='' ;;
    esac
    for lang in $aliases; do
        if [ -r "$stem.$lang.srt" ]; then subtitle=$stem.$lang.srt; break; fi
    done
    # Then the same language with more in the name: .pt-BR.srt, .en.sdh.srt
    if [ -z "$subtitle" ]; then
        for lang in $aliases; do
            for candidate in "$stem.$lang"[-_.]*.srt; do
                suffix=${candidate#"$stem"}
                case "$suffix" in *[Ff]orced*) continue ;; esac
                if [ -r "$candidate" ] && ! srt_of_other_video "$candidate"; then
                    subtitle=$candidate; break 2
                fi
            done
        done
    fi
    if [ -z "$subtitle" ] && [ -r "$stem.srt" ]; then subtitle=$stem.srt; fi
    if [ -z "$subtitle" ]; then
        for candidate in "$stem".*.srt; do
            if [ -r "$candidate" ] && ! srt_of_other_video "$candidate"; then
                subtitle=$candidate; break
            fi
        done
    fi
    if [ -n "$subtitle" ]; then
        log "SUBTITLES: $subtitle"
    else
        log "SUBTITLES: no matching external .srt for $video"
    fi
    prepare_display || return 1
    rm -f "$EXIT_FILE" "$BACK_FILE" "$NEXT_FILE" "$NEXT_CANCEL_FILE" "$PREV_FILE" "$AUTO_MODE_FILE"
    log "PLAY: $video"
    log "RESUME: $start seconds"
    # A global scaler choice also applies to the explicit aspect-ratio scale
    # filters; -sws_flags by itself does not necessarily control those.
    scaler=bilinear
    case "$play_scaler" in bicubic|bilinear|fast_bilinear) scaler=$play_scaler ;; esac
    # Per-video decoder optimizations use the browser's global preference.
    # Missing or invalid settings use Balanced's selective optimizations.
    perf_mode=balanced
    case "$play_performance" in quality|balanced|speed) perf_mode=$play_performance ;; esac
    log "PERFORMANCE: $perf_mode"
    overlay_name=$play_overlay
    screen_overlay=
    case "$overlay_name" in
        ''|.*|*/*|*\\*) ;;
        *.png|*.PNG)
            if [ -f "$APP/overlays/$overlay_name" ]; then
                screen_overlay="$APP/overlays/$overlay_name"
            fi ;;
    esac
    log "OVERLAY: ${screen_overlay:-off}"
    help_name=controls.png
    [ ! -e "$SYS/config/.swapab" ] || help_name=controls-swapped.png
    if [ -r "$APP/help/$help_name" ]; then
        log "HELP: $help_name ok"
    else
        log "HELP: $help_name missing"
    fi
    # The browser alone changes this persistent preference. START in the player
    # only changes the aspect mode for the current playback session.
    default_aspect=0
    case "$play_aspect" in 0|1|2|3) default_aspect=$play_aspect ;; esac
    start_sleep_session
    # All graphs output 640x480. Original uses a centered native-pixel crop.
    set -- -hide_banner -loglevel warning -nostats -framedrop -autoexit \
        -sws_flags "$scaler" \
        -vf "scale=640:480:force_original_aspect_ratio=decrease:flags=$scaler,pad=640:480:(ow-iw)/2:(oh-ih)/2" \
        -vf "scale=640:480:force_original_aspect_ratio=increase:flags=$scaler,crop=640:480" \
        -vf "scale=640:480:flags=$scaler" \
        -vf "crop=w='min(iw,640)':h='min(ih,480)',pad=640:480:(ow-iw)/2:(oh-ih)/2"
    log "SCALER: $scaler; pixel format: BGRA"
    if [ "$start" -gt 0 ]; then
        set -- "$@" -ss "$start"
    fi
    if [ "$pref_audio" != auto ]; then set -- "$@" -ast "m:language:$pref_audio"; fi
    if [ "$pref_subtitle" != auto ]; then set -- "$@" -sst "m:language:$pref_subtitle"; fi
    set -- "$@" -i "$video"
    # Only clean up a video_playing flag that was absent before this player.
    VIDEO_PLAYING_OWNED=0
    if [ ! -e /tmp/video_playing ]; then VIDEO_PLAYING_OWNED=1; fi
    start_cpu_boost
    MC_VIDEO_SCALER="$scaler" MC_DEFAULT_ASPECT="$default_aspect" MC_PERF_MODE="$perf_mode" \
    MC_NIGHT_MODE="$night_mode" MC_SCREEN_OVERLAY="$screen_overlay" \
    MC_ORDER_NEXT="$following" MC_REPEAT_VIDEO="$video" MC_DIRECTORY_NEXT="$directory_next" \
    MC_SHUFFLE_NEXT="$shuffle_next" MC_SHUFFLE_REPEAT_NEXT="$shuffle_repeat_next" \
    MC_AUTO_MODE_FILE="$AUTO_MODE_FILE" \
    MC_SLEEP_DEADLINE="$SLEEP_DEADLINE" MC_SLEEP_END_VIDEO="$SLEEP_END_VIDEO" \
    MC_SLEEP_FIRED_FILE="$SLEEP_FIRED_FILE" \
    MC_AUTO_NEXT_CANCEL_FILE="$NEXT_CANCEL_FILE" \
    MC_SRT_FILE="$subtitle" VC_START_SECONDS="$start" VC_POSITION_FILE="$position_output" \
    VC_CHECKPOINT_FILE="$checkpoint_output" VC_MEDIA_KIND=video \
    VC_DURATION_FILE="$DURRUNTIME" MC_SETTINGS_FILE="$SETTINGS_FILE" \
    MC_PREVIEW_FILE="$preview_file" MC_NEXT_FILE="$NEXT_FILE" MC_PREV_FILE="$PREV_FILE" \
    MC_HAS_NEXT="$has_next" MC_HAS_PREV="$has_previous" \
    MC_SEEK_END_FILE="$SEEK_END_FILE" MC_FRAME_OK_FILE="$FRAME_OK_FILE" \
    MC_REASON_FILE="$REASON_FILE" \
    VC_MEDIA_TITLE="$title" VC_SCREENSHOT_FILE='' \
    VC_OSD_FONT="$MIYOO/app/Helvetica-Neue-2.ttf" \
    VC_OSD_FONT_SIZE=24 VC_TIMER_FONT="$MIYOO/app/Helvetica-Neue-2.ttf" \
    VC_TIMER_FONT_SIZE=24 MC_EXIT_APP_FILE="$EXIT_FILE" \
    MC_BACK_BROWSER_FILE="$BACK_FILE" \
    LD_LIBRARY_PATH="$player_lib" LD_PRELOAD="$player_preload" \
    SDL_VIDEODRIVER=mini SDL_AUDIODRIVER=dsp \
        "$PLAYER" "$@" >> "$LOG_DEST" 2>&1 &
    ACTIVE_CHILD=$!
    wait "$ACTIVE_CHILD"
    status=$?
    ACTIVE_CHILD=
    consume_sleep_timer
    restore_backlight
    if [ "$VIDEO_PLAYING_OWNED" -eq 1 ]; then rm -f /tmp/video_playing; fi
    VIDEO_PLAYING_OWNED=0
    if record_shutdown; then
        # Never classify a shutdown as DONE, BAD, or auto-next. The checkpoint
        # was saved by kp_shutdown on SIGTERM or by the POWER pause handler.
        PLAY_KIND=shutdown
        return 0
    fi
    PLAY_CONTEXT=browser
    if [ "$status" -eq 143 ]; then
        # SIGTERM always takes priority over stale/competing navigation markers.
        # Preserve the checkpoint; never mark DONE, BAD, or auto-advance.
        PLAY_KIND=back
        log 'INTERRUPTED: SIGTERM (143), resume retained'
    elif [ -f "$EXIT_FILE" ]; then
        APP_EXIT_REQUESTED=1
        PLAY_KIND=exit
        log 'EXIT: double/long MENU or START+SELECT; returning to MainUI'
    elif [ -f "$BACK_FILE" ]; then
        PLAY_KIND=back
        log 'BACK: MENU or B after pause; returning to video browser'
    elif [ -f "$NEXT_FILE" ]; then
        PLAY_KIND=next
        log 'NEXT: next video requested'
    elif [ -f "$PREV_FILE" ]; then
        PLAY_KIND=previous
        log 'PREVIOUS: previous video requested'
    elif [ "$status" -eq 0 ] && [ ! -f "$FRAME_OK_FILE" ]; then
        # FFplay can autoexit successfully even when no valid video frame
        # was decoded. Treat that as BAD, never DONE or auto-next.
        PLAY_KIND=error
        log 'ERROR: player ended without a decoded video frame'
    elif [ "$status" -eq 0 ] && [ -f "$SEEK_END_FILE" ]; then
        # A manual seek to the last seconds is not a completed viewing.
        # Do not mark DONE or launch the next episode automatically.
        PLAY_KIND=back
        log 'END: reached boundary after manual seek (not marked complete)'
    elif [ "$status" -eq 0 ]; then
        # Normal end-of-file, not user return: next playback starts at 0.
        if [ "$RESUME_ENABLED" -eq 1 ]; then
            if set_completed "$video" 1; then
                rm -f "$posfile" || log 'WARN: completed checkpoint removal failed'
            fi
        fi
        PLAY_KIND=back
        # Only the player's confirmed EOF decision can advance. This keeps the
        # displayed countdown target and actual next file identical even if
        # saving a newly selected mode failed or settings changed externally.
        if [ "$SLEEP_END_VIDEO" -eq 0 ] && [ ! -f "$NEXT_CANCEL_FILE" ] &&
            [ -r "$AUTO_MODE_FILE" ]; then
            eof_mode=
            IFS= read -r eof_mode < "$AUTO_MODE_FILE" || :
            case "$eof_mode" in
                1) AUTO_TARGET=$following ;;
                2) AUTO_TARGET=$video ;;
                3) AUTO_TARGET=$directory_next ;;
                4) AUTO_TARGET=$shuffle_next ;;
                5) AUTO_TARGET=$shuffle_repeat_next ;;
            esac
            if [ -n "$AUTO_TARGET" ] && [ -f "$AUTO_TARGET" ]; then
                PLAY_KIND=auto
                if [ "$AUTO_TARGET" = "$video" ]; then FORCE_START=1; fi
                if [ "$eof_mode" = 5 ] && [ "$shuffle_new_cycle" -eq 1 ]; then
                    : > "$SHUFFLE_SEEN" || PLAY_KIND=back
                fi
            fi
        fi
        log 'END: video completed'
    else
        PLAY_KIND=error
        log "WARN: playback error status $status (resume retained)"
    fi
    if [ "$PLAY_KIND" = error ]; then
        if [ "$RESUME_ENABLED" -eq 1 ]; then set_completed "$video" 0; fi
        set_bad "$video" 1
    elif [ "$status" -ne 143 ] && [ -f "$FRAME_OK_FILE" ]; then
        # A video that successfully decoded a frame is no longer BAD,
        # even when the viewer returns before reaching the end.
        set_bad "$video" 0
    fi
    log "PLAYER STATUS: $status"
    # When resume is disabled, retain old history untouched and hidden.
    # Durations support percentages; old entries without a duration remain dots.
    if [ "$RESUME_ENABLED" -eq 1 ]; then
    saved=0
    if [ -r "$posfile" ]; then
        IFS= read -r saved < "$posfile" || true
        case "$saved" in ''|*[!0-9]*) saved=0 ;; esac
    fi
    if [ "$saved" -gt 0 ]; then
        media_duration=0
        if [ -r "$DURRUNTIME" ]; then
            IFS= read -r media_duration < "$DURRUNTIME" || true
            case "$media_duration" in ''|*[!0-9]*) media_duration=0 ;; esac
        fi
        if rewrite_history "$PROGRESS_INDEX" "$video" progress 1 "$saved" "$media_duration"; then
            # Only supersede END after publishing a real progress record.
            if [ -f "$FRAME_OK_FILE" ] && [ -r "$COMPLETED_INDEX" ] &&
                MC_COMPLETED_TARGET="$video" awk '$0 == ENVIRON["MC_COMPLETED_TARGET"] { found=1; exit }
                    END { exit !found }' "$COMPLETED_INDEX"; then
                set_completed "$video" 0
            fi
        else
            log 'WARN: resume index update failed'
        fi
    else
        rewrite_history "$PROGRESS_INDEX" "$video" progress 0 ||
            log 'WARN: resume index update failed'
    fi
    fi
    if [ "$PLAY_KIND" = error ]; then
        # The player names a video codec that it cannot decode.
        reason=
        [ ! -r "$REASON_FILE" ] || IFS= read -r reason < "$REASON_FILE" || :
        printf '%s\n' "${reason:-Video playback failed}" > "$ERROR_FILE"
        [ "$status" -eq 0 ] && status=1
    fi
    rm -f "$POSRUNTIME" "$DURRUNTIME" "$SEEK_END_FILE" "$FRAME_OK_FILE" "$REASON_FILE" \
        "$EXIT_FILE" "$BACK_FILE" "$NEXT_FILE" "$NEXT_CANCEL_FILE" "$PREV_FILE" "$AUTO_MODE_FILE"
    # A handled termination returns to the browser as an ordinary Back;
    # do not let its nonzero process status create a playback-error popup.
    if [ "$status" -eq 143 ]; then return 0; fi
    return "$status"
}

# All playback entry points share the transition logic and one sleep session.
play_chain() {
    current=$1
    start_playlist_session "$current" || return 1
    CPU_BOOST_ATTEMPTED=0
    chain_status=0
    while [ -f "$current" ]; do
        play_video "$current"
        chain_status=$?
        if [ "$chain_status" -ne 0 ]; then
            [ -f "$ERROR_FILE" ] || printf '%s\n' 'Video could not be played' > "$ERROR_FILE"
            break
        fi
        if [ "$PLAY_KIND" = shutdown ] || [ "$APP_EXIT_REQUESTED" -eq 1 ]; then break; fi
        case "$PLAY_KIND" in
            auto) neighbor=$AUTO_TARGET ;;
            next|previous) neighbor=$(playlist_neighbor "$current" "$PLAY_KIND") ;;
            *) break ;;
        esac
        [ -n "$neighbor" ] && [ -f "$neighbor" ] || break
        current=$neighbor
    done
    restore_cpu_boost
    return "$chain_status"
}

if [ ! -x "$PLAYER" ]; then
    log 'ERROR: missing player.'
    log 'Build the player: cd src && make engine'
    exit 1
fi

# External direct-file launch does not depend on the MiniCinema browser.
# An Onion reboot can supply the originally selected Emu path; use the last
# playing video instead if this is a one-shot controlled boot resume.
if [ "$#" -gt 0 ] && [ "$BOOT_KIND" != browser ]; then
    direct_video=$1
    if [ "$BOOT_KIND" = video ] && remember_resume_enabled &&
        [ -r "$APP/data/.last-file.txt" ]; then
        last_video=
        IFS= read -r last_video < "$APP/data/.last-file.txt" || true
        if [ -f "$last_video" ]; then direct_video=$last_video; fi
    fi
    play_chain "$direct_video"
    result=$?
    exit "$result"
fi

if [ ! -x "$BR" ]; then
    log 'ERROR: missing browser executable.'
    exit 1
fi
# A previously shutdown video starts directly at its existing checkpoint.
# Resume=0 deliberately does not reload an old checkpoint.
if [ "$BOOT_KIND" = video ] && remember_resume_enabled &&
    [ -r "$APP/data/.last-file.txt" ]; then
    IFS= read -r boot_video < "$APP/data/.last-file.txt" || true
    if [ -n "$boot_video" ] && [ -f "$boot_video" ]; then
        log "BOOT RESUME: $boot_video"
        play_chain "$boot_video" || :
        if [ "$PLAY_KIND" = shutdown ] || [ "$APP_EXIT_REQUESTED" -eq 1 ]; then exit 0; fi
    fi
fi
PLAY_CONTEXT=browser
prepare_display || exit 1
while :; do
    rm -f "$SELECTED" "$DELETE_NEXT_FILE"
    refresh_media_root || { log 'ERROR: video directory unavailable.'; break; }
    log "BROWSER: starting ($MEDIA)"
    PLAY_CONTEXT=browser
    "$BR" >> "$LOG_DEST" 2>&1 &
    ACTIVE_CHILD=$!
    wait "$ACTIVE_CHILD"
    result=$?
    ACTIVE_CHILD=
    if record_shutdown; then exit 0; fi
    # Settings may have changed while this browser process was running.
    case "$result" in
        0|2|7) refresh_media_root || { log 'ERROR: video directory unavailable.'; break; } ;;
    esac
    if [ "$result" -eq 2 ] || [ "$result" -eq 7 ]; then
        selected=
        if [ -s "$SELECTED" ]; then IFS= read -r selected < "$SELECTED" || :; fi
        if [ "$result" -eq 7 ]; then
            if delete_browser_folder "$selected"; then message='Folder deleted'
            else message='Folder not empty or could not be deleted'; fi
        else
            delete_browser_video "$selected"
            deleted=$?
            case "$deleted" in
                0) message='Video deleted' ;;
                2) message='Video deleted; cleanup incomplete' ;;
                *) message='Could not delete video' ;;
            esac
        fi
        log "DELETE: $message: $selected"
        printf '%s\n' "$message" > "$ERROR_FILE"
        continue
    fi
    if [ "$result" -ne 0 ]; then
        if [ "$result" -ne 1 ]; then
            log "ERROR: browser returned $result (4=directory, 5=framebuffer, 6=input)"
        fi
        break
    fi
    if [ ! -s "$SELECTED" ]; then
        log 'ERROR: browser returned no selected video.'
        break
    fi
    IFS= read -r selected < "$SELECTED" || true
    case "$selected" in
        "$MEDIA"/*) ;;
        *) log 'ERROR: selected path outside video directory.'; break ;;
    esac
    if [ -f "$selected" ]; then
        play_chain "$selected" || :
        if [ "$PLAY_KIND" = shutdown ]; then exit 0; fi
        if [ "$APP_EXIT_REQUESTED" -eq 1 ]; then break; fi
    else
        log 'ERROR: selected video disappeared.'
    fi
    prepare_display || break
done
exit 0
