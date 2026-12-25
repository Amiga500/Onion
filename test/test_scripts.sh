#!/bin/sh
# Host tests for shell functions in static/build/.tmp_update. Each function
# is extracted from the real script text (sed between "name() {" and the
# closing "}" at column 0) and run against stubs in a temp directory, so
# the test exercises the shipped code rather than a copy.
#
# Run: make -f Makefile.unit test_scripts   (also part of make unit-test)

# The device's locale: BusyBox has none, so sort and ls order bytes
# (Manuals/ before a.pdf). A host in it_IT.UTF-8 sorted them by letter and
# file_selector_native_lists failed there only.
export LC_ALL=C

ROOT=$(cd "$(dirname "$0")/.." 2> /dev/null && pwd)
[ -f "$ROOT/static/build/.tmp_update/runtime.sh" ] || ROOT=$(cd "$(dirname "$0")/../.." && pwd)
RUNTIME="$ROOT/static/build/.tmp_update/runtime.sh"
NETWORK="$ROOT/static/build/.tmp_update/script/network/update_networking.sh"

tests=0
asserts=0
fails=0
skipped=0
current=""
current_failed=0

extract_fn() { # file name
    sed -n "/^$2() {/,/^}/p" "$1"
}

begin() {
    current=$1
    current_failed=0
    tests=$((tests + 1))
    TMP=$(mktemp -d)
    export CUSTOM_FAILED="$TMP/custom_failed" # accent_color.sh's, in /tmp
    # TESTS_TRACE=1 (CI's BusyBox run): the block's name before it runs, so a
    # block that hangs is named in the log when the step's time runs out.
    [ "${TESTS_TRACE:-0}" = 1 ] && echo "  [RUN ] $current" >&2
    return 0
}

end() {
    rm -rf "$TMP"
    if [ $current_failed -eq 0 ]; then
        echo "  [ OK ] $current"
    else
        echo "  [FAIL] $current"
    fi
}

# A whole line equal to TEXT (FILE "-": standard input). Not grep -x: the
# console's BusyBox 1.20.2 never matches with -x (and -xF is a substring
# search), so the suite could not run there.
has_line() { # file text
    HL_TEXT=$2 awk '$0 == ENVIRON["HL_TEXT"] { found = 1 } END { exit !found }' "$1"
}

# Line SECOND comes right after line FIRST in FILE (leading and trailing
# blanks ignored). Not grep with a line break in the pattern: GNU grep reads
# it as "or" (either line passed), BusyBox's as a literal line break.
line_follows() { # file first second
    LF_A=$2 LF_B=$3 awk '{ t = $0; sub(/^[ \t]+/, "", t); sub(/[ \t]+$/, "", t) }
        prev == ENVIRON["LF_A"] && t == ENVIRON["LF_B"] { found = 1 }
        { prev = t }
        END { exit !found }' "$1"
}

# Sets $? (an environment for one function call is set, the call made,
# the status kept, the environment taken back: "VAR=x function" does not
# work in the console's BusyBox 1.20.2 ash).
rc() { return "$1"; }

# Runs a command for at most SECONDS (no "timeout": BusyBox 1.20.2's takes
# -t SECONDS, GNU's a bare number).
with_limit() { # seconds, command...
    _wl_s=$1
    shift
    "$@" &
    _wl_pid=$!
    (sleep "$_wl_s" && kill "$_wl_pid") > /dev/null 2>&1 &
    _wl_dog=$!
    wait "$_wl_pid"
    _wl_rc=$?
    kill "$_wl_dog" 2> /dev/null
    return $_wl_rc
}

# A block that cannot run on this PC (no 7-Zip, jq, python3, C compiler...)
# is counted and shown in the result: with TESTS_NO_SKIP=1 (CI) it fails.
skip() {
    skipped=$((skipped + 1))
    echo "  [SKIP] $*"
}

check() { # description, then a test command
    desc=$1
    shift
    asserts=$((asserts + 1))
    if ! "$@"; then
        echo "    FAIL: $current: $desc"
        fails=$((fails + 1))
        current_failed=1
    fi
}

# ---- update_networking.sh: disable_flag ----

eval "$(extract_fn "$NETWORK" disable_flag)"

begin disable_flag_moves_flag_to_underscore
sysdir=$TMP
mkdir -p "$sysdir/config"
touch "$sysdir/config/.sshState"
disable_flag sshState
check ".sshState removed" test ! -e "$sysdir/config/.sshState"
check ".sshState_ created" test -e "$sysdir/config/.sshState_"
check "no stray file named after the directory" test "$(ls -A "$sysdir/config" | wc -l)" -eq 1
end

begin disable_flag_missing_flag_is_noop
sysdir=$TMP
mkdir -p "$sysdir/config"
out=$(disable_flag ftpState 2>&1)
check "no error output" test -z "$out"
check "nothing created" test -z "$(ls -A "$sysdir/config")"
end

begin disable_flag_overwrites_old_marker
sysdir=$TMP
mkdir -p "$sysdir/config"
touch "$sysdir/config/.httpState" "$sysdir/config/.httpState_"
disable_flag httpState
check ".httpState removed" test ! -e "$sysdir/config/.httpState"
check ".httpState_ kept" test -e "$sysdir/config/.httpState_"
end

# ---- update_networking.sh: start_services_outside_game ----

eval "$(extract_fn "$NETWORK" start_services_outside_game)"

stub_services() { # records which checkers ran; killall records its args
    log() { :; }
    for svc in ftp ssh telnet http smbd; do
        eval "check_${svc}state() { echo $svc >> \"\$TMP/started\"; }"
    done
    killall() { echo "$*" >> "$TMP/killed"; }
    netscript=$TMP/netscript # wifi_power_save.sh records its argument
    mkdir -p "$netscript"
    printf '#!/bin/sh\necho "$*" >> "%s/power_save"\n' "$TMP" > "$netscript/wifi_power_save.sh"
    chmod +x "$netscript/wifi_power_save.sh"
}

begin boot_services_start_without_game
stub_services
services_paused_flag="$TMP/paused"
start_services_outside_game
check "all five checkers ran" test "$(wc -l < "$TMP/started")" -eq 5
check "nothing killed" test ! -e "$TMP/killed"
check "then Wi-Fi power save follows the services" test "$(cat "$TMP/power_save")" = auto
end

begin boot_services_skipped_while_game_runs
stub_services
services_paused_flag="$TMP/paused"
: > "$services_paused_flag"
start_services_outside_game
check "no checker ran" test ! -e "$TMP/started"
end

begin boot_services_stopped_when_game_starts_meanwhile
stub_services
services_paused_flag="$TMP/paused"
check_smbdstate() { : > "$services_paused_flag"; } # the game launches here
start_services_outside_game
check "services killed after the game started" grep -q dropbear "$TMP/killed"
check "and power save set for the paused services" test "$(cat "$TMP/power_save")" = auto
end

begin boot_services_flag_path_matches_runtime
flag_line=$(grep '^services_paused_flag=' "$NETWORK")
flag_path=${flag_line#services_paused_flag=}
check "update_networking.sh defines the flag" test -n "$flag_path"
check "launch_game creates it" grep -q ": > $flag_path" "$RUNTIME"
check "launch_game_postprocess removes it" grep -q "rm -f $flag_path" "$RUNTIME"
check "services only start through the guard" test "$(grep -c '^ *check_sshstate &' "$NETWORK")" -eq 1
end

# ---- update_networking.sh: service toggles without Wi-Fi ----

for fn in flag_enabled check_smbdstate check_ftpstate check_sshstate check_telnetstate check_httpstate; do
    eval "$(extract_fn "$NETWORK" $fn)"
done

net_env() { # running (1/0): service processes reported as running
    sysdir=$TMP
    mkdir -p "$sysdir/config"
    filebrowserbin="$TMP/filebrowser"
    filebrowserdb="$TMP/fb.db"
    touch "$filebrowserbin"
    WIFI_STATE_CACHED=0
    wifi_enabled() { [ "$WIFI_STATE_CACHED" -eq 1 ]; }
    wifi_disabled() { [ "$WIFI_STATE_CACHED" -eq 0 ]; }
    log() { :; }
    sleep() { :; }
    if [ "$1" -eq 1 ]; then
        is_running() { true; }
        is_running_exact() { case "$1" in *telnetd*) false ;; *) true ;; esac; }
    else
        is_running() { false; }
        is_running_exact() { false; }
    fi
    killall() { echo "$*" >> "$TMP/killed"; }
    pkill() { echo "$*" >> "$TMP/killed"; }
    for f in smbdState ftpState sshState telnetState httpState; do
        touch "$sysdir/config/.$f"
    done
}

toggles_kept() {
    for f in smbdState ftpState sshState telnetState httpState; do
        [ -f "$sysdir/config/.$f" ] || return 1
    done
}

run_checkers() {
    check_smbdstate
    check_ftpstate
    check_sshstate
    check_telnetstate
    check_httpstate
}

begin wifi_off_stops_services_keeps_toggles
net_env 1
run_checkers
check "all five toggles still on" toggles_kept
check "running services stopped" test "$(wc -l < "$TMP/killed")" -ge 5
end

begin wifi_off_not_running_keeps_toggles
net_env 0
run_checkers
check "all five toggles still on" toggles_kept
check "nothing killed" test ! -e "$TMP/killed"
end

# SSH found off after a reboot with its toggle on (17/12/2026), cause not
# known: the log says why dropbear was not started, and whether it still
# runs a second after its start, with its error.
begin ssh_start_logged_with_its_reason
eval "$(extract_fn "$NETWORK" ssh_check_started)"
net_env 0
dropbear_errfile=$TMP/dropbear.err
log() { echo "$*" >> "$TMP/log"; }
sync() { :; }
pidof() { echo 321; }
dropbear() { echo "Failed listening on '22': Address in use" >&2; }
WIFI_STATE_CACHED=1
check_sshstate
check "the start logged" grep -q "SSH: Starting dropbear without auth" "$TMP/log"
check "its death and error logged" grep -q "SSH: dropbear not running 1 s after its start: Failed listening on '22': Address in use" "$TMP/log"
: > "$TMP/log"
dropbear() { :; }
is_running() { [ -e "$TMP/started" ]; }
dropbear() { touch "$TMP/started"; }
check_sshstate
check "running after its start logged" grep -q "SSH: dropbear running (pid 321)" "$TMP/log"
: > "$TMP/log"
check_sshstate
check "already running logged" grep -q "SSH: dropbear already running (pid 321)" "$TMP/log"
: > "$TMP/log"
rm -f "$TMP/started"
WIFI_STATE_CACHED=0
check_sshstate
check "not started without Wi-Fi, logged" grep -q "SSH: Wi-Fi is off, dropbear not started" "$TMP/log"
check "the errors kept in /tmp on the device" grep -q '^dropbear_errfile=/tmp/dropbear.err$' "$NETWORK"
check "every dropbear start keeps its errors" test "$(grep -c 'dropbear -R.*2> "\$dropbear_errfile"' "$NETWORK")" -eq 3
unset -f ssh_check_started dropbear pidof sync
end

# ---- Syncthing ----

SYNCTHING="$ROOT/static/build/.tmp_update/script/network/syncthing.sh"

begin syncthing_follows_toggle_and_wifi
eval "$(extract_fn "$NETWORK" check_syncthingstate)"
eval "$(extract_fn "$NETWORK" lowest_pid_named)"
sysdir=$TMP
mkdir -p "$sysdir/config" "$TMP/proc/42"
netscript=$TMP/net
mkdir -p "$netscript"
printf '#!/bin/sh\necho "$1" >> "%s/st_calls"\n' "$TMP" > "$netscript/syncthing.sh"
chmod +x "$netscript/syncthing.sh"
log() { :; }
proc_dir=$TMP/proc
WIFI=1
wifi_enabled() { [ "$WIFI" -eq 1 ]; }
touch "$sysdir/config/.syncthingState"
check_syncthingstate
check "toggle on, Wi-Fi on: started" has_line "$TMP/st_calls" 'start'
rm -f "$TMP/st_calls"
WIFI=0
echo syncthing > "$TMP/proc/42/comm"
check_syncthingstate
check "Wi-Fi off while running: stopped" has_line "$TMP/st_calls" 'stop'
check "and the toggle kept" test -f "$sysdir/config/.syncthingState"
rm -f "$TMP/st_calls" "$sysdir/config/.syncthingState"
echo syncthing.sh > "$TMP/proc/42/comm"
check_syncthingstate
check "off and not running (the script itself is not Syncthing): nothing called" test ! -e "$TMP/st_calls"
unset proc_dir netscript
end

begin syncthing_is_a_remembered_service
check "kept across a Wi-Fi change" grep -q '^services=.*syncthingState' "$NETWORK"
check "restored from the saved state" grep -q 'authhttpState|syncthingState)' "$NETWORK"
check "turned off with the others" sh -c "sed -n '/^disable_all_services() {/,/^}/p' '$NETWORK' | grep -q 'disable_flag syncthingState' && sed -n '/^disable_all_services() {/,/^}/p' '$NETWORK' | grep -q 'syncthing.sh stop'"
check "update_networking.sh syncthing toggle" sh -c "grep -A7 '        syncthing) ' '$NETWORK' | grep -q check_syncthingstate"
check "the toggle retries a failed download at once" sh -c "grep -A7 '        syncthing) ' '$NETWORK' | grep -q 'export ST_RETRY_NOW=1'"
check "paused for a game: stopped, and waited for" sh -c "grep -A3 'killall -9 dropbear bftpd filebrowser telnetd smbd\$' '$RUNTIME' | grep -q 'syncthing.sh stop'"
check "and back after the game" grep -q 'for service in smbd http ssh ftp telnet syncthing; do' "$RUNTIME"
check "Tweaks toggles it in the background" sh -c "grep -A3 'void network_setSyncthingState' '$ROOT/src/tweaks/network.h' | grep -q '.syncthingState' && grep -A4 'void network_setSyncthingState' '$ROOT/src/tweaks/network.h' | grep -q 'execServiceState(\"syncthing\", true)'"
end

st_env() {
    for fn in st_find_pids st_running st_installed st_sha256 st_lock_take st_install st_install_steps st_wifi_on st_has_ip st_wait_ip st_free_kb \
        st_failed_recently st_install_then_start st_start; do
        eval "$(extract_fn "$SYNCTHING" $fn)"
    done
    sysdir=$TMP/sd
    mkdir -p "$sysdir/bin" "$TMP/proc"
    eval "$(grep -e '^st_bin=' -e '^st_stamp=' "$SYNCTHING")"
    st_dl=$sysdir/download/syncthing
    st_lock=$TMP/st_lock
    st_failed=$TMP/st_failed
    ST_RETRY_AFTER=600
    services_paused_flag=$TMP/services_paused
    rm -f "$st_failed" "$services_paused_flag"
    proc_dir=$TMP/proc
    ST_VERSION=9.9.9
    ST_FREE_KB_NEEDED=10
    ST_URL=http://example.invalid/st.tar.gz
    log() { echo "$*" >> "$TMP/st_log"; }
    st_wait_ip() { true; }
    st_free_kb() { echo 999999; }
    # The release archive the mocked curl serves.
    mkdir -p "$TMP/pkg/syncthing-linux-arm-v9.9.9"
    printf 'ELF' > "$TMP/pkg/syncthing-linux-arm-v9.9.9/syncthing"
    (cd "$TMP/pkg" && tar -czf "$TMP/st.tar.gz" syncthing-linux-arm-v9.9.9)
    curl() {
        while [ $# -gt 0 ]; do
            [ "$1" = "-o" ] && { cp "$TMP/st.tar.gz" "$2"; return 0; }
            shift
        done
        return 1
    }
}

begin syncthing_download_is_checked
st_env
ST_SHA256=0000
st_install
check "wrong checksum: refused" test $? -ne 0
check "nothing installed" test ! -e "$st_bin"
check "the download is removed" test ! -e "$st_dl"
check "the lock is released" test ! -e "$st_lock"
ST_SHA256=$(sha256sum "$TMP/st.tar.gz" | awk '{ print $1 }')
st_install
check "right checksum: installed" test -s "$st_bin" -a -x "$st_bin"
check "in .tmp_update/etc, which the update trigger keeps" sh -c 'case "$1" in "$2"/etc/*) ;; *) exit 1 ;; esac && grep -q -- "-not -name \"etc\"" "$3"' _ "$st_bin" "$sysdir" "$ROOT/static/dist/miyoo/app/MainUI"
check "for this version" st_installed
ST_VERSION=9.9.10
not_installed() { ! st_installed; }
check "another version asks for a new download" not_installed
unset -f curl
end

begin syncthing_one_download_at_a_time
st_env
st_lock_take
check "the first takes the lock" test "$(cat "$st_lock/pid")" = "$$"
mkdir -p "$proc_dir/$$" # the first download is still running
lock_busy() { ! st_lock_take; }
check "a second call waits for it" lock_busy
rm -rf "$st_lock"
mkdir -p "$st_lock"
echo 999999 > "$st_lock/pid"
st_lock_take
check "a lock left by a killed download is taken over" test "$(cat "$st_lock/pid")" = "$$"
rm -rf "$st_lock"
end

begin syncthing_download_stops_for_a_game
st_env
ST_SHA256=0000
# A slow transfer, until it is killed.
curl() { while :; do sleep 0.1; done; }
(sleep 1; : > "$services_paused_flag") &
t0=$(date +%s)
st_install
st_rc=$?
t1=$(date +%s)
check "stopped when a game starts" test $st_rc -eq 3
check "within a couple of seconds" test $((t1 - t0)) -le 4
check "said so" grep -q "a game started, download stopped" "$TMP/st_log"
check "the lock is released" test ! -e "$st_lock"
st_install_then_start_lock() { st_lock_take && st_install_then_start; }
mkdir -p "$TMP/proc/$$"
st_install_then_start_lock
check "a game is not a failure: retried after it" test ! -e "$st_failed"
unset -f curl st_install_then_start_lock
rm -f "$services_paused_flag"
end

begin syncthing_failed_download_waits_before_retrying
st_env
ST_SHA256=0000
mkdir -p "$TMP/proc/$$"
st_lock_take
st_install_then_start
check "a failed download is remembered" test -s "$st_failed"
check "and the lock released" test ! -e "$st_lock"
: > "$TMP/st_log"
st_start
check "an automatic start right after does not download again" test $? -ne 0
check "and says why" grep -q "not tried again yet" "$TMP/st_log"
check "nothing started in the background" test ! -e "$st_lock"
echo $(($(date +%s) - 700)) > "$st_failed"
not_recent() { ! st_failed_recently; }
check "after 10 minutes it is tried again" not_recent
echo $(($(date +%s) - 10)) > "$st_failed"
st_install_then_start() { sleep 1; }
export ST_RETRY_NOW=1; st_start; _rc=$?; unset ST_RETRY_NOW; rc $_rc
check "the Tweaks toggle tries at once, in the background" test $? -eq 0 -a -d "$st_lock"
check "the lock names the background job" sh -c "test \"\$(cat '$st_lock/pid')\" != $$"
sleep 1.5
rm -rf "$st_lock"
unset -f st_install_then_start curl not_recent
end

begin syncthing_found_by_exact_name
st_env
mkdir -p "$TMP/proc/10" "$TMP/proc/11"
echo syncthing.sh > "$TMP/proc/10/comm"
st_find_pids
check "only syncthing.sh: not running" test -z "$st_pids"
echo syncthing > "$TMP/proc/11/comm"
st_find_pids
check "syncthing: found" test "$(echo $st_pids)" = 11
unset proc_dir
end

begin syncthing_stop_waits_and_forces
st_env
eval "$(extract_fn "$SYNCTHING" st_stop)"
proc_dir=$TMP/proc_stop # only this test's process
rm -f "$TMP/kills" "$TMP/ticks"
ST_STOP_TRIES=25
mkdir -p "$TMP/proc_stop/77"
echo syncthing > "$TMP/proc_stop/77/comm"
: > "$TMP/st_log"
sleep() { echo tick >> "$TMP/ticks"; }
# Exits at TERM, after two checks.
kill() {
    echo "$*" >> "$TMP/kills"
    case "$1" in -9) ;; *) rm -rf "$TMP/proc_stop/77" ;; esac
}
st_stop
check "asked with a plain TERM" test "$(cat "$TMP/kills")" = "77"
check "gone at the first check" test "$(wc -l < "$TMP/ticks")" -eq 1
check "logged as stopped" grep -q "Syncthing: stopped" "$TMP/st_log"
# Ignores TERM: killed after the last check.
rm -f "$TMP/kills" "$TMP/ticks"
ST_STOP_TRIES=25
mkdir -p "$TMP/proc_stop/77"
echo syncthing > "$TMP/proc_stop/77/comm"
kill() { echo "$*" >> "$TMP/kills"; [ "$1" = -9 ] && rm -rf "$TMP/proc_stop/77"; true; }
ST_STOP_TRIES=25
st_stop
check "25 checks, 0.2 s apart (5 s)" test "$(wc -l < "$TMP/ticks")" -eq 25
check "then killed" test "$(tail -n 1 "$TMP/kills")" = "-9 77"
check "and logged" grep -q "Syncthing: killed" "$TMP/st_log"
check "checked every 0.2 s in the script" sh -c "sed -n '/^st_stop() {/,/^}/p' '$SYNCTHING' | grep -q 'sleep 0.2'"
unset -f sleep kill
unset proc_dir
end

begin flip_display_colours_restored_at_boot
eval "$(extract_fn "$RUNTIME" restore_display_colours)"
flip_csc_block=$(awk '/# Mini Flip: put the display colours/ { on = 1 } on { print } on && /^    fi$/ { exit }' "$RUNTIME")
check "the block is found" test -n "$flip_csc_block"
MI_DISP_NODE=$TMP/mi_disp0
: > "$MI_DISP_NODE"
sysjson_get() {
    case "$1" in lumination) echo 7 ;; hue) echo 10 ;; saturation) echo 12 ;; contrast) echo 15 ;; esac
}
log() { echo "$*" >> "$TMP/csc_log"; }
MODEL_MMF=285
DEVICE_ID=354
eval "$flip_csc_block"
check "not on a Mini Plus" test ! -s "$MI_DISP_NODE"
DEVICE_ID=285
eval "$flip_csc_block"
check "on the Flip, at once: Open MainUI's formulas, BT709, sharpness 0" test "$(cat "$MI_DISP_NODE")" = "csc 0 3 60 50 42 60 0 0"
check "not in the background" sh -c '! printf "%s\n" "$1" | grep -q "&\$"' _ "$flip_csc_block"
check "logged" grep -q "display colours restored: lumination 7, hue 10, saturation 12, contrast 15" "$TMP/csc_log"
sysjson_get() {
    case "$1" in lumination) echo "" ;; hue) echo 25 ;; saturation) echo x ;; contrast) echo 0 ;; esac
}
MODEL_MM=283
restore_display_colours
check "missing or out of range on the Flip: its defaults (lumination 10)" test "$(cat "$MI_DISP_NODE")" = "csc 0 3 30 50 45 50 0 0"
DEVICE_ID=283
restore_display_colours
check "missing or out of range on the Mini: its defaults (lumination 7)" test "$(cat "$MI_DISP_NODE")" = "csc 0 3 30 50 42 50 0 0"
DEVICE_ID=354
restore_display_colours
check "missing or out of range on the Mini+: its defaults (lumination 10)" test "$(cat "$MI_DISP_NODE")" = "csc 0 3 30 50 45 50 0 0"
DEVICE_ID=285
rm -f "$MI_DISP_NODE" "$TMP/csc_log"
restore_display_colours
check "no display device: nothing written, said so" sh -c 'test ! -e "$1" && grep -q "missing, not restored" "$2"' _ "$MI_DISP_NODE" "$TMP/csc_log"
check "not through MI_SYS (restore_lcd_csc no longer run)" sh -c "! grep -q 'bin/restore_lcd_csc' '$RUNTIME'"
check "before the blue light filter" sh -c "awk '/# Mini Flip: put the display colours/ { c = NR } /# Blue Light Filter, then DisplayCal/ { b = NR } END { exit !(c && b && c < b) }' '$RUNTIME'"
unset -f sysjson_get log
unset MI_DISP_NODE MODEL_MM
end

begin syncthing_never_starts_open
check "the login is set before the first start" grep -q -- '--gui-user="$ST_GUI_USER" --gui-password="$ST_GUI_PASSWORD"' "$SYNCTHING"
check "no start without a configuration" sh -c "sed -n '/^st_launch() {/,/^}/p' '$SYNCTHING' | grep -q 'st_generate || return 1'"
check "FAT32: permissions ignored, 2 s time window" sh -c "grep -q 'ignorePerms=\"true\"' '$SYNCTHING' && grep -q '<modTimeWindowS>2</modTimeWindowS>' '$SYNCTHING'"
end

# ---- Scraper: Game Info media from ScreenScraper ----

SCRAPER_SS="$ROOT/static/build/.tmp_update/script/scraper/scrap_screenscraper.sh"
SCRAPER_MENU="$ROOT/static/build/.tmp_update/script/scraper/menu.sh"

# The gi_* functions and their settings, as the scraper defines them.
gi_env() {
    eval "$(sed -n '/^GI_DEFAULT=/,/^saveMetadata=false/p' "$SCRAPER_SS" | grep -v '^saveMetadata')"
    GREEN=; YELLOW=; NONE=
    Region1=us; Region2=wor; Region3=eu; Region4=; Region5=; Region6=; Region7=; Region8=
    gi_game=$(cat "$ROOT/test/data/screenscraper_game.json")
    gi_medias=$(printf '%s\n' "$gi_game" | jq '.response.jeu.medias')
    gi_root=$TMP/Roms/SFC
    gi_name="Trials & Co"
    gi_rel="RPG/Trials & Co.sfc"
    mkdir -p "$gi_root/RPG"
    GameInfo_Success=0
    GameInfo_Fail=0
}

begin scraper_game_info_entry
gi_env
gi_entry > "$TMP/entry"
check "path, XML-escaped" has_line "$TMP/entry" '    <path>./RPG/Trials &amp; Co.sfc</path>'
check "name in the first region of the order (us)" has_line "$TMP/entry" '    <name>Trials of Mana</name>'
check "description in English, escaped" grep -q '<desc>Three heroes &amp; a &lt;mana&gt; &quot;tree&quot;' "$TMP/entry"
check "genres in English, or the first language" has_line "$TMP/entry" '    <genre>Action RPG, Aventure</genre>'
check "rating: 17/20 as 0.85" has_line "$TMP/entry" '    <rating>0.85</rating>'
check "date of the region, a year as 1 January" has_line "$TMP/entry" '    <releasedate>20200101T000000</releasedate>'
check "developer, publisher, players" sh -c "grep -q '<developer>Square</developer>' '$TMP/entry' && grep -q '<publisher>Square Enix</publisher>' '$TMP/entry' && grep -q '<players>1-3</players>' '$TMP/entry'"
gi_game='{"response":{"jeu":{"noms":[{"region":"jp","text":"X"}]}}}'
gi_entry > "$TMP/entry2"
check "missing fields are left out" sh -c "! grep -q '<desc>\|<rating>\|<genre>' '$TMP/entry2' && grep -q '<name>X</name>' '$TMP/entry2'"
gi_game='{"response":{"jeu":{"noms":[{"region":"us","text":"Y"}],"dates":[{"region":"us","text":"1995-09-30"}],"note":{"text":"16"}}}}'
gi_entry > "$TMP/entry3"
check "full date as YYYYMMDDT000000" has_line "$TMP/entry3" '    <releasedate>19950930T000000</releasedate>'
check "16/20 as 0.8" has_line "$TMP/entry3" '    <rating>0.8</rating>'
end

begin scraper_game_info_gamelist
gi_env
gi_write_desc
check "no gamelist.xml: made with the entry" sh -c "grep -q '^<gameList>' '$gi_root/gamelist.xml' && grep -q '<path>./RPG/Trials &amp; Co.sfc</path>' '$gi_root/gamelist.xml' && tail -1 '$gi_root/gamelist.xml' | grep -q '^</gameList>$'"
printf '<?xml version="1.0"?><gameList><game><path>./Other.sfc</path><desc>keep</desc></game></gameList>' > "$gi_root/gamelist.xml"
gi_write_desc
check "one-line list: entry inside gameList, old entry kept" sh -c "test \$(grep -c '<game>' '$gi_root/gamelist.xml') -eq 2 && grep -q '<desc>keep</desc>' '$gi_root/gamelist.xml' && tail -1 '$gi_root/gamelist.xml' | grep -q '^</gameList>$' && head -1 '$gi_root/gamelist.xml' | grep -q '^<?xml version=\"1.0\"?><gameList><game><path>./Other.sfc'"
GameInfoMedia=desc
missing=$(gi_missing)
check "desc found by its escaped path" test -z "$missing"
printf '<gameList>\n<game><path>./A.sfc</path></game>\n' > "$gi_root/gamelist.xml"
gi_write_desc
rc=$?
check "a list without </gameList>: refused" test $rc -ne 0
check "and left alone" sh -c "! grep -q 'Trials' '$gi_root/gamelist.xml'"
end

begin scraper_game_info_entry_with_an_apostrophe
gi_env
GameInfoMedia=desc
gi_rel="Kirby's Dream & Land.gb"
printf '<gameList>\n<game><path>./Kirby'"'"'s Dream &amp; Land.gb</path></game>\n</gameList>\n' > "$gi_root/gamelist.xml"
check "another scraper's entry, apostrophe as it is" test -z "$(gi_missing)"
printf '<gameList>\n<game><path>./Kirby&#39;s Dream &amp; Land.gb</path></game>\n</gameList>\n' > "$gi_root/gamelist.xml"
check "ours (&#39;)" test -z "$(gi_missing)"
printf '<gameList>\n<game><path>Kirby&apos;s Dream &amp; Land.gb</path></game>\n</gameList>\n' > "$gi_root/gamelist.xml"
check "as &apos;, without ./" test -z "$(gi_missing)"
printf '<gameList>\n<game><path>./Kirby.gb</path></game>\n</gameList>\n' > "$gi_root/gamelist.xml"
check "another game's entry does not count" test "$(gi_missing)" = desc
gi_rel="Plain Game.gb"
printf '<gameList>\n<game><path>./Plain Game.gb</path></game>\n</gameList>\n' > "$gi_root/gamelist.xml"
jq() { echo called >> "$TMP/jq_calls"; command jq "$@"; }
rm -f "$TMP/jq_calls"
check "a plain name: found" test -z "$(gi_missing)"
check "without starting jq" test ! -e "$TMP/jq_calls"
unset -f jq
rm -f "$gi_root/gamelist.xml"
end

# The cover went through a script with the URL and the ROM's name in it: a $
# in the name lost it, and the server's answer could run a command
begin scraper_cover_name_and_url_not_run_by_the_shell
gi_env
sed -n -e '/^[^#]*MediaURL=$(echo "$api_result" | jq /,/head -n 1)/p' \
    -e '/# echo -e "Downloading Images for/,/# Game Info media (description/p' "$SCRAPER_SS" |
    awk '{ l[NR] = $0 } END { n = NR; while (n > 0 && l[n] !~ /^ *fi$/) n--; for (i = 1; i < n; i++) print l[i] }' |
    sed "s#/mnt/SDCARD/Roms#$TMP/Roms#g" > "$TMP/cover.sh"
check "the part is found" sh -c 'grep -q "jq " "$1" && grep -q "Scraped!" "$1"' _ "$TMP/cover.sh"
mkdir -p "$TMP/bin" "$TMP/Roms/SFC/Imgs"
cat > "$TMP/bin/wget" << 'MOCK'
#!/bin/sh
dir=
while [ $# -gt 0 ]; do
    case "$1" in
        -O) out=$2; shift ;;
        -P) dir=$2/; shift ;;
        http*) echo "$1" > "$URL_FILE" ;;
    esac
    shift
done
printf '\211PNG\r\n\032\nDATA' > "$dir$out"
MOCK
chmod +x "$TMP/bin/wget"
export URL_FILE="$TMP/url"
gi_oldpath=$PATH
PATH="$TMP/bin:$PATH"
CurrentSystem=SFC
MediaType=box-2D
Scrap_Success=0
Scrap_Fail=0
RED=
romNameNoExtension='Ca$h `id` & Co'
api_result='[{"type":"box-2D","region":"us","url":"http://x/$(touch '"$TMP"'/run)?a=1&b=2"}]'
. "$TMP/cover.sh" > "$TMP/out"
check "a name with \$ and backquotes: its cover saved" test -s "$TMP/Roms/SFC/Imgs/Ca\$h \`id\` & Co.png"
check "nothing in the address is run" test ! -e "$TMP/run"
check "asked whole, at the cover's size" grep -qF '?a=1&b=2&maxwidth=250&maxheight=360' "$URL_FILE"
check "counted as got" test "$Scrap_Success $Scrap_Fail" = "1 0"
PATH=$gi_oldpath
unset URL_FILE gi_oldpath
end

# ScreenScraper sends a whole green picture for a box it has no scan of
begin scraper_single_colour_box_not_kept
gi_env
mkdir -p "$TMP/bin"
printf '#!/bin/sh\nwhile [ $# -gt 0 ]; do [ "$1" = -O ] && out=$2; shift; done\nprintf "\\211PNG\\r\\n\\032\\nDATA" > "$out"\n[ -z "$BIG" ] || head -c 130000 /dev/zero >> "$out"\n' > "$TMP/bin/wget"
printf '#!/bin/sh\n[ "$SMALL" = 0 ] || head -c "$SMALL" /dev/zero > "$2"\n' > "$TMP/bin/jpg2png_stb"
chmod +x "$TMP/bin/"*
gi_oldpath=$PATH
PATH="$TMP/bin:$PATH"
GameInfoMedia=box2dback
gi_back="$gi_root/media/box2dback/$gi_name.png"
export SMALL=91 BIG=
gi_download box2dback > "$TMP/out"
check "a single colour: not kept" test ! -e "$gi_back"
check "said as not found" grep -q 'Game Info box2dback: .*not found' "$TMP/out"
check "written down, not asked again" test -z "$(gi_missing)"
rm -f "$gi_root/media/.gameinfo_none"
for SMALL in 284 0 12; do
    rm -f "$gi_back"
    gi_download box2dback > /dev/null
    check "a real box, or not known (thumbnail of $SMALL bytes): kept" test -s "$gi_back"
done
SMALL=91 BIG=y
rm -f "$gi_back"
gi_download box2dback > /dev/null
check "a large file is not looked at" test -s "$gi_back"
PATH=$gi_oldpath
unset SMALL BIG gi_oldpath gi_back
end

begin scraper_game_info_cut_download_not_kept
gi_env
wget() { # writes a PNG's first bytes, then fails like a cut transfer
    while [ $# -gt 0 ]; do [ "$1" = -O ] && out=$2; shift; done
    printf '\211PNG\r\n\032\nHALF' > "$out"
    return "${WGET_RC:-1}"
}
export WGET_RC=1; gi_fetch http://x/cover.png "$gi_root/Imgs/cut.png" png; _rc=$?; unset WGET_RC; rc $_rc
check "a download wget reports as failed is not kept" test ! -e "$gi_root/Imgs/cut.png"
check "nor its .part" test ! -e "$gi_root/Imgs/cut.png.part"
export WGET_RC=0; gi_fetch http://x/cover.png "$gi_root/Imgs/ok.png" png; _rc=$?; unset WGET_RC; rc $_rc
check "a finished one is" test -s "$gi_root/Imgs/ok.png"
unset -f wget
end

begin scraper_gamelist_not_replaced_by_a_short_list
gi_env
printf '<?xml version="1.0"?>\n<gameList>\n<game><path>./Other.sfc</path><desc>keep</desc></game>\n</gameList>\n' > "$gi_root/gamelist.xml"
cp "$gi_root/gamelist.xml" "$TMP/before.xml"
awk() { command awk "$@" | head -c 30; } # the new list written short, as on a full SD card
gi_write_desc
check "a short new list does not replace gamelist.xml" cmp -s "$gi_root/gamelist.xml" "$TMP/before.xml"
check "and is not left behind" test ! -e "$gi_root/gamelist.xml.tmp"
unset -f awk
gi_write_desc
check "a whole one does" grep -q '<path>./RPG/Trials &amp; Co.sfc</path>' "$gi_root/gamelist.xml"
check "keeping the others" grep -q '<desc>keep</desc>' "$gi_root/gamelist.xml"
end

begin scraper_gamelist_back_after_a_cut_rename
gi_env
printf '<gameList>\n<game><path>./Other.sfc</path><desc>keep</desc></game>\n</gameList>\n' > "$gi_root/gamelist.xml.tmp"
rm -f "$gi_root/gamelist.xml"
gi_write_desc
check "the whole list left in .tmp comes back" grep -q '<desc>keep</desc>' "$gi_root/gamelist.xml"
check "with the new entry" grep -q '<path>./RPG/Trials &amp; Co.sfc</path>' "$gi_root/gamelist.xml"
printf '<gameList>\n<game><path>./Half' > "$gi_root/gamelist.xml.tmp"
rm -f "$gi_root/gamelist.xml"
gi_write_desc
check "a cut .tmp (no </gameList>) is not used" sh -c "! grep -q Half '$gi_root/gamelist.xml'"
rm -f "$gi_root/gamelist.xml" "$gi_root/gamelist.xml.tmp"
end

begin battery_icon_levels_match_open_mainui
BATTERY_H="$ROOT/src/common/theme/render/battery.h"
KIDSPLAY_UI="$ROOT/src/kidsMode/kidsplay-src/kidsplay_ui.inc"
check "RedOnion: 5, 15, 45, 70, as stock MainUI and Open MainUI" sh -c "sed -n '/^ThemeImages _getBatteryRequest/,/^}/p' '$BATTERY_H' | grep -o 'percentage < [0-9]*' | tr -d -c '0-9\n' | tr '\n' ' ' | grep -q '^5 15 45 70 $'"
check "KidsPlay: the same levels" sh -c "sed -n '/kp.charging) return 5;/,/return 4;/p' '$KIDSPLAY_UI' | grep -o 'kp.battery < [0-9]*' | tr -d -c '0-9\n' | tr '\n' ' ' | grep -q '^5 15 45 70 $'"
end

begin scraper_gamelist_written_in_batches
gi_env
GI_DESC_BATCH=3
printf '<gameList>\n<game><path>./Other.sfc</path><desc>keep</desc></game>\n</gameList>\n' > "$gi_root/gamelist.xml"
cp "$gi_root/gamelist.xml" "$TMP/before.xml"
echo '<game><path>./Stale.sfc</path>' > "$gi_root/gamelist.xml.entry" # left by a scraping cut short
gi_rel="A & B.sfc"; gi_write_desc; rc1=$?
gi_rel="C.sfc"; gi_write_desc
check "the first two wait: gamelist.xml not written yet" cmp -s "$gi_root/gamelist.xml" "$TMP/before.xml"
check "and count as done" test $rc1 -eq 0
gi_rel="D.sfc"; gi_write_desc
check "the third writes all three" test "$(grep -c '<path>' "$gi_root/gamelist.xml")" -eq 4
check "in their order, before </gameList>" sh -c "awk '/A &amp; B.sfc/ { a = NR } /C.sfc/ { c = NR } /D.sfc/ { d = NR } /<\\/gameList>/ { e = NR } END { exit !(a && a < c && c < d && d < e) }' '$gi_root/gamelist.xml'"
check "the old entry kept" grep -q '<desc>keep</desc>' "$gi_root/gamelist.xml"
check "what an earlier scraping left waiting is not used" sh -c "! grep -q Stale '$gi_root/gamelist.xml'"
gi_rel="E.sfc"; gi_write_desc
gi_flush_desc
check "the end of the scraping writes the ones still waiting" grep -q '<path>./E.sfc</path>' "$gi_root/gamelist.xml"
check "nothing left behind" sh -c "! ls '$gi_root' | grep -q 'gamelist.xml\\.'"
cp "$gi_root/gamelist.xml" "$TMP/before.xml"
gi_flush_desc
check "nothing waiting: gamelist.xml not written again" cmp -s "$gi_root/gamelist.xml" "$TMP/before.xml"
check "the scraping writes every 25, and when it ends or is closed" sh -c "grep -q '^GI_DESC_BATCH=25$' '$SCRAPER_SS' && grep -q '^trap gi_flush_desc EXIT$' '$SCRAPER_SS' && grep -q '^gi_flush_desc$' '$SCRAPER_SS'"
check "and when its terminal is closed or it is stopped (and when its progress screen closes)" has_line "$SCRAPER_SS" "trap 'gi_flush_desc; exit 1' HUP INT TERM PIPE"
check "the waiting entries are not taken for ROMs" grep -q "! -name '\*.xml.entry' ! -name '\*.xml.one'" "$SCRAPER_SS"
GI_DESC_BATCH=1
end

begin scraper_game_not_found_is_remembered
gi_env
GameInfoMedia="desc,box3d"
gi_todo=$(gi_missing)
ss_nomatch=1
cover_present=false
gi_no_game
check "no cover: looked up again next time" test "$(gi_missing | tr '\n' ' ')" = "desc box3d "
cover_present=true
ss_nomatch=0
gi_no_game
check "a failed request is not a no-match" test "$(gi_missing | tr '\n' ' ')" = "desc box3d "
ss_nomatch=1
gi_no_game
check "with its cover, no match: not asked again" test -z "$(gi_missing)"
check "written down per item" test "$(grep -c 'RPG/Trials & Co.sfc' "$gi_root/media/.gameinfo_none")" -eq 2
check "reset at each lookup" sh -c "grep -A4 '^search_on_screenscraper() {' '$SCRAPER_SS' | grep -q 'ss_nomatch=0'"
eval "$(sed -n '/^search_on_screenscraper() {/,/^}/p' "$SCRAPER_SS")"
curl() { printf '%s\n' "$ss_answer"; }
for ss_answer in "Erreur : Rom/Iso/Dossier non trouvée ! " "Erreur de login : Vérifier vos identifiants utilisateur !" "Erreur : Votre quota de scrape est dépassé"; do
    url=x
    search_on_screenscraper > /dev/null 2>&1
    echo "$ss_nomatch" >> "$TMP/ss_nomatch"
done
unset -f curl
check "only 'non trouvée' is a no-match (not a login or quota error)" test "$(tr '\n' ' ' < "$TMP/ss_nomatch")" = "1 0 0 "
check "used where a ROM is given up" test "$(grep -c '^				*gi_no_game$' "$SCRAPER_SS")" -eq 2
rm -rf "$gi_root/media"
end

begin scraper_game_info_missing_and_urls
gi_env
GameInfoMedia="desc,box2dfront,box2dback,box3d,screenshot,video,manual"
check "everything missing at first" test "$(gi_missing | tr '\n' ' ')" = "desc box2dfront box2dback box3d screenshot video manual "
mkdir -p "$gi_root/media/box3d" "$gi_root/media/videos"
touch "$gi_root/media/box3d/Trials & Co.png" "$gi_root/media/videos/Trials & Co.mp4"
check "files there are not missing" test "$(gi_missing | tr '\n' ' ')" = "desc box2dfront box2dback screenshot manual "
printf '<gameList>\n<game><path>RPG/Trials &amp; Co.sfc</path></game>\n</gameList>\n' > "$gi_root/gamelist.xml"
check "another scraper's entry without ./ counts too" test "$(gi_missing | tr '\n' ' ')" = "box2dfront box2dback screenshot manual "
rm -f "$gi_root/gamelist.xml"
GameInfoMedia="box2dfront"
check "only the wanted ones" test "$(gi_missing)" = "box2dfront"
GameInfoMedia=""
check "none wanted: nothing missing" test -z "$(gi_missing)"
check "media URL in the region order (us before jp)" test "$(gi_media_url box-2D)" = "https://x/box2d_us?a=1"
check "media of another region when there is no better one" test "$(gi_media_url box-2D-back)" = "https://x/back_eu?a=1"
check "no media of a type: nothing" test -z "$(gi_media_url box-3D)"
gi_medias=null
check "no medias at all: nothing" test -z "$(gi_media_url box-2D)"
end

# & # % + in a ScreenScraper login cut the request: encoded in the URLs,
# and only there (the menu shows and saves them as typed).
begin scraper_login_encoded_in_the_urls
SCR="$ROOT/static/build/.tmp_update/script/scraper"
check "no login as typed in a URL" \
    test -z "$(grep -nE 'https?://.*(ssid|sspassword)=\$(\{userSS\}|userSS|\{passSS\}|passSS)([^_a-zA-Z]|$)' "$SCR/scrap_screenscraper.sh" "$SCR/menu.sh")"
if command -v jq > /dev/null 2>&1; then
    userSS='me & co' passSS='a&b#c%d+e'
    eval "$(grep -E '^(userSS|passSS)_url=' "$SCR/scrap_screenscraper.sh")"
    check "encoded" test "$userSS_url $passSS_url" = 'me%20%26%20co a%26b%23c%25d%2Be'
    unset userSS passSS userSS_url passSS_url
fi
end

begin scraper_game_info_downloads
gi_env
mkdir -p "$TMP/bin"
# wget: the content depends on the URL (-O file url).
cat > "$TMP/bin/wget" << 'MOCK'
#!/bin/sh
while [ $# -gt 1 ]; do [ "$1" = "-O" ] && out=$2; shift; done
url=$1
echo "$url" >> "$(dirname "$0")/../wget_urls"
case "$url" in
    *back_eu*) printf '\377\330\377\340JFIF' > "$out" ;;
    *ss\?*) printf '\211PNG\r\n\032\nDATA' > "$out" ;;
    *title*) printf '<html>quota</html>' > "$out" ;;
    *box2d_us*) printf '\211PNG\r\n\032\nDATA' > "$out" ;;
    *video*) printf '\000\000\000\030ftypmp42DATA' > "$out" ;;
    *manual*) printf '%%PDF-1.4 DATA' > "$out" ;;
esac
MOCK
# jpg2png_stb: a PNG out of the JPEG.
printf '#!/bin/sh\nprintf "\\211PNG\\r\\n\\032\\nCONV" > "$2"\n' > "$TMP/bin/jpg2png_stb"
chmod +x "$TMP/bin/"*
gi_oldpath=$PATH
PATH="$TMP/bin:$PATH"
GameInfoMedia="box2dfront,box2dback,box3d,screenshot,video,manual"
gi_download "$(gi_missing)" > "$TMP/out"
M="$gi_root/media"
check "box front as PNG" sh -c "head -c 4 '$M/box2dfront/Trials & Co.png' | od -An -tx1 | tr -d ' \n' | grep -q '^89504e47$'"
check "picture asked at the screen's size, as PNG" grep -q 'box2d_us?a=1&maxwidth=752&maxheight=560&outputformat=png' "$TMP/wget_urls"
check "JPEG box back turned into PNG" grep -q CONV "$M/box2dback/Trials & Co.png"
check "screenshot saved" test -s "$M/screenshot/Trials & Co.png"
check "a title screen that is a page of text is not kept" test ! -e "$M/screenshot/Trials & Co-1.png"
check "no stray .part files" sh -c "! find '$M' -name '*.part*' | grep -q ."
check "video (normalized) as mp4" grep -q ftyp "$M/videos/Trials & Co.mp4"
check "manual as pdf" grep -q '%PDF' "$M/manuals/Trials & Co.pdf"
check "no 3D box on ScreenScraper: none made" test ! -e "$M/box3d/Trials & Co.png"
check "counted: 5 got, 1 not found" test "$GameInfo_Success $GameInfo_Fail" = "5 1"
check "what ScreenScraper doesn't have is written down" has_line "$M/.gameinfo_none" 'box3d RPG/Trials & Co.sfc'
check "and not asked again" test -z "$(gi_missing)"
check "a failed download (title page) is not written down" sh -c "! grep -q screenshot '$M/.gameinfo_none'"
check "each item reported" sh -c "grep -q 'Game Info box3d: not found' '$TMP/out' && grep -q 'Game Info manual: OK' '$TMP/out'"
rm -f "$M/box2dfront/Trials & Co.png"
printf '#!/bin/sh\nwhile [ $# -gt 1 ]; do [ "$1" = "-O" ] && out=$2; shift; done\nprintf "<html>no</html>" > "$out"\n' > "$TMP/bin/wget"
GameInfoMedia=box2dfront
gi_download box2dfront > /dev/null
check "an error page instead of a picture: nothing kept" test ! -e "$M/box2dfront/Trials & Co.png"
PATH=$gi_oldpath
end

begin scraper_game_info_menu_and_config
eval "$(sed -n '/^GI_ITEMS=/,/^Menu_Config_GameInfo()/p' "$SCRAPER_MENU" | grep -v '^Menu_Config_GameInfo')"
check "switch one off" test "$(gi_toggle desc,box2dfront,screenshot box2dfront)" = "desc,screenshot"
check "switch one on, in the menu's order" test "$(gi_toggle desc,screenshot video)" = "desc,screenshot,video"
check "the last one off: none (not the default again)" test "$(gi_toggle video video)" = "none"
check "from none" test "$(gi_toggle none manual)" = "manual"
check "menu: Game Info entry in the configuration" grep -q 'Menu_Config_GameInfo ;;' "$SCRAPER_MENU"
check "menu: the current ROM can be scraped again (Game Info media)" has_line "$SCRAPER_MENU" 'Option2="Scrape current rom: $romname"'
check "same default list in the menu and the scraper" test "$(grep '^GI_DEFAULT=' "$SCRAPER_MENU")" = "$(grep '^GI_DEFAULT=' "$SCRAPER_SS")"
check "default config has the key" sh -c "jq -e '.ScreenscraperGameInfo == \"desc,box2dfront,box2dback,box3d,screenshot\"' '$ROOT/static/configs/.tmp_update/config/scraper.json' > /dev/null"
check "config_repair adds it to old configs" grep -q 'if .ScreenscraperGameInfo == null then .ScreenscraperGameInfo = "desc,box2dfront,box2dback,box3d,screenshot"' "$ROOT/static/build/.tmp_update/script/scraper/config_repair.sh"
check "scraper: Game Info after the cover, whatever happened to it" grep -q '\[ -n "\$gi_todo" \] && gi_download "\$gi_todo"' "$SCRAPER_SS"
check "scraper: a ROM is skipped only with its cover and all its Game Info" grep -q 'if \[ "\$cover_present" = true \] && \[ -z "\$gi_todo" \]; then' "$SCRAPER_SS"
# The game's result on the progress screen when no line says it: a cover
# already there with new Game Info media is FOUND (it counted nowhere,
# beta 6), with nothing new ALREADY THERE; no cover and no picture or a
# failed download: NOT FOUND, unless Game Info media came
sed -n '/# Something new for the game: found, even without a new cover./,/^        fi$/p' "$SCRAPER_SS" > "$TMP/gi_result.sh"
check "the result block is found" test -s "$TMP/gi_result.sh"
gi_res() { # result set by the cover, Game Info before, after
    (gi_result=$1 gi_before=$2 GameInfo_Success=$3 PROGRESS_UI=1; . "$TMP/gi_result.sh")
}
check "cover there, Game Info downloaded: found" test "$(gi_res skipped 4 6)" = "@@found"
check "cover there, nothing new: skipped" test "$(gi_res skipped 4 4)" = "@@skipped"
check "no cover found, Game Info downloaded: found" test "$(gi_res notfound 0 1)" = "@@found"
check "no cover found, nothing: not found" test "$(gi_res notfound 0 0)" = "@@notfound"
check "a new cover (Scraped!, counted by progressUI): nothing more" test -z "$(gi_res '' 0 3)"
check "in the terminal: no @@ line" test -z "$( (gi_result=skipped gi_before=0 GameInfo_Success=1 PROGRESS_UI=; . "$TMP/gi_result.sh") )"
check "each case sets its result" sh -c 'test "$(grep -c "gi_result=\(skipped\|notfound\)$" "$1")" -eq 3' _ "$SCRAPER_SS"
unset -f gi_res
end

# ---- runtime.sh: MainUI return path ----

eval "$(extract_fn "$RUNTIME" perf_dirty)"

begin perf_dirty_only_with_logging
sysdir=$TMP
mkdir -p "$sysdir/config"
perf_dirty
check "empty without logging" test -z "$perf_dirty_kb"
touch "$sysdir/config/.logging"
perf_dirty
case "$perf_dirty_kb" in *Dirty=*kB*Writeback=*kB*) ok=0 ;; *) ok=1 ;; esac
check "Dirty and Writeback with logging" test $ok -eq 0
end

begin mainui_return_single_sync
fn=$(extract_fn "$RUNTIME" launch_main_ui)
check "one global sync per MainUI cycle" test "$(printf '%s\n' "$fn" | grep -c '^ *sync$')" -eq 1
# The command MainUI left goes to the card before that sync, not after it
# (v5-alpha ba86c834, not ported): a power cut lost the resume.
mv_line=$(printf '%s\n' "$fn" | grep -n 'mv -f /tmp/cmd_to_run.sh' | head -1 | cut -d: -f1)
sync_line=$(printf '%s\n' "$fn" | grep -n '^ *sync$' | head -1 | cut -d: -f1)
check "the command is moved to the card before the sync" test "${mv_line:-0}" -gt 0 -a "${mv_line:-0}" -lt "${sync_line:-0}"
end

# ---- runtime.sh: cmd_with_rom_path (vs the rev|sed pipeline) ----

eval "$(extract_fn "$RUNTIME" cmd_with_rom_path)"

pipeline_rom_path() { # the multi-line fallback, as in launch_game
    _prp=$(echo "$1" | rev | sed 's/^"[^"]*"//g' | rev)"\"$2\""
    printf '%s\n' "$_prp"
}

same_as_pipeline() { # command, new path
    cmd_with_rom_path "$1" "$2"
    [ "$cmd_with_rom" = "$(pipeline_rom_path "$1" "$2")" ]
}

begin cmd_with_rom_path_matches_pipeline
R=/mnt/SDCARD/Roms/GBA/Game.gba
check "RetroArch command" same_as_pipeline 'LD_PRELOAD=/mnt/SDCARD/miyoo/app/../lib/libpadsp.so "/mnt/SDCARD/Emu/GBA/../../.tmp_update/proxy.sh" "/mnt/SDCARD/Emu/GBA/../../Roms/GBA/Game.gba"' "$R"
check "custom launch script" same_as_pipeline 'LD_PRELOAD=/mnt/SDCARD/miyoo/app/../lib/libpadsp.so "/mnt/SDCARD/Emu/X/launch.sh" "/mnt/SDCARD/Roms/X/a b (c).zip"' "$R"
check "empty last field" same_as_pipeline 'run "a" ""' "$R"
check "no closing quote at the end" same_as_pipeline 'run "a" b' "$R"
check "single quote only" same_as_pipeline 'run b"' "$R"
check "no quotes" same_as_pipeline 'run b' "$R"
check "path with \$ and spaces" same_as_pipeline 'run "x" "/mnt/SDCARD/Roms/A/\$weird name.zip"' '/mnt/SDCARD/Roms/A/$weird name.zip'
end

# ---- the game menu (Y): its values as the pipelines gave them ----

# Opening it ran about 40 programs before the first frame. The old
# pipelines are kept here and compared with what replaced them. BusyBox's
# awk takes substr(s, 0, n) as substr(s, 1, n), other awks do not: 1 here.
begin glo_start_values_match_the_pipelines
GLO="$ROOT/static/build/.tmp_update/script/game_list_options.sh"
for fn in glo_emu_path glo_rom_path glo_emu_config launcher_default_core get_core_name; do eval "$(extract_fn "$GLO" $fn)"; done
eval "$(grep '^_glo_sep=' "$GLO")"
old_json() { echo "$1" | grep "\"$2\"\s*:" | awk '{split($0,a,/\s*:\s*/); print a[2]}' | awk -F'"' '{print $2}' | tr -d '\n' | tr -d '\r'; }
old_paths() {
    dirname $(echo "$cmd" | awk '{ gsub(/"/, "", $2); st = index($2,".."); if (st) { print substr($2,1,st) } else { print $2 } }') 2> /dev/null
    old=$(echo "$cmd" | awk '{ st = index($0,"\" \""); print substr($0,st+3,length($0)-st-3) }')
    if echo "$old" | grep -q ":"; then old=$(echo "$old" | awk '{st = index($0,":"); print substr($0,st+1)}'); fi
    echo "$old"
}
new_paths() { glo_emu_path; glo_rom_path; printf '%s\n' "$emupath" "$rompath"; }
bad=0 n=0
while IFS= read -r name; do
    for cmd in "LD_PRELOAD=/x/libpadsp.so \"/mnt/SDCARD/Emu/$name/../../.tmp_update/proxy.sh\" \"/mnt/SDCARD/Emu/$name/../../Roms/$name/$name.zip\"" \
        "LD_PRELOAD=/x/libpadsp.so \"/mnt/SDCARD/Emu/$name/launch.sh\" \"script:/mnt/SDCARD/Roms/$name/sub dir/$name.zip\""; do
        n=$((n + 1))
        [ "$(old_paths)" = "$(new_paths)" ] || { bad=$((bad + 1)); echo "    $cmd"; }
    done
done << 'EOF'
GBA
Two  spaces
Game (U) [!]
[T-En] x
It's
say "hi"
back\slash\\two
caffè ポケモン
-dash
$HOME $(id) `id`
a&b%20c%d
a..b
dot.
star*q?
semi;colon
a:b
\n\t-e
EOF
check "folder and game, $n commands with difficult names" test "$bad" = 0
bad=0 n=0
for f in "$ROOT"/static/packages/*/*/*/*/config.json "$TMP/one.json" "$TMP/two.json"; do
    case $f in
        "$TMP/one.json") printf '{\r\n\t"label":\t"  Caff\\u00e8: \\"mini\\" $x `y` ",\r\n\t"rompath":\t"../../Roms/a b"\r\n}\r\n' > "$f" ;;
        "$TMP/two.json") printf '{ "label" : "x", "rompath" : "r1",\n "launchlist": [ { "name": "n", "label": "second" } ],\n "icon": 5 }' > "$f" ;;
    esac
    [ -f "$f" ] || continue
    n=$((n + 1)); mkdir -p "$TMP/emu"; cp "$f" "$TMP/emu/config.json"; emupath=$TMP/emu
    glo_emu_config
    json=$(cat "$f")
    [ "$romroot|$emulabel" = "$emupath/$(old_json "$json" rompath)|$(old_json "$json" label | sed -e 's/^\s*//g' -e 's/\s*$//g')" ] || { bad=$((bad + 1)); echo "    $f"; }
done
check "folder of the games and label, $n config.json" test "$bad" = 0 -a "$n" -gt 100
bad=0 n=0
for f in "$ROOT"/static/packages/*/*/*/*/launch.sh; do
    grep -qE 'default_core=|retroarch/cores/' "$f" || continue
    n=$((n + 1))
    if grep -q "default_core=" "$f"; then
        old="$(cat "$f" | grep "default_core=" | head -1 | awk '{split($0,a,"="); print a[2]}' | xargs)_libretro"
    else
        old=$(cat "$f" | grep ".retroarch/cores/" | awk '{st = index($0,".retroarch/cores/"); s = substr($0,st+17); st2 = index(s,".so"); print substr(s,1,st2-1)}' | xargs)
    fi
    [ "$(launcher_default_core "$f")" = "$old" ] || { bad=$((bad + 1)); echo "    $f: $old"; }
done
check "the launcher's core, $n launch.sh" test "$bad" = 0 -a "$n" -gt 80
bad=0 n=0
find "$ROOT/static" -name '*_libretro.info' > "$TMP/infos"
while IFS= read -r f; do
    n=$((n + 1))
    old=$(cat "$f" | grep "corename\b" | awk '{split($0,a,/\s*=\s*/); print a[2]}' | tr -d '"' | tr -d '\n' | tr -d '\r')
    [ "$(get_core_name "$f")" = "$old" ] || { bad=$((bad + 1)); echo "    $f: $old"; }
done < "$TMP/infos"
check "the core's name, $n .info" test "$bad" = 0 -a "$n" -gt 100
# the tab: the second "type" of the state
tab_of() { eval "$(sed -n '/^current_tab=\$(awk/,/^}/p' "$GLO" | sed "s#/tmp/state.json#$1#")"; echo "$current_tab"; }
printf '{\n\t"list":\t[{\n\t\t\t"title":\t1,\n\t\t\t"type":\t1,\n\t\t\t"currpos":\t7\n\t\t}, {\n\t\t\t"title":\t0,\n\t\t\t"type":\t16,\n\t\t\t"currpos":\t3\n\t\t}]\n}\n' > "$TMP/state.json"
check "the tab" test "$(tab_of "$TMP/state.json")" = 16
printf '{\n"type":\t1\n}\n' > "$TMP/state.json"
check "no second type: empty, as before" test -z "$(tab_of "$TMP/state.json")"
unset -f glo_emu_path glo_rom_path glo_emu_config launcher_default_core get_core_name old_json old_paths new_paths tab_of
end

# ---- the Scraper, however its menu ended, gives standby and the CPU back ----

begin scraper_leaves_no_stay_awake
SCRAPER_GLO="$ROOT/static/build/App/romscripts/Scraper.sh"
mkdir -p "$TMP/sys/bin" "$TMP/stub"
# The terminal: the menu started a scraping and was left early
printf '#!/bin/sh\ntouch "%s/stay_awake"\necho performance > "%s/governor"\n[ -f "%s/background" ] && echo "echo job >> %s/job_log" > "%s/scraper_script.sh"\nexit 0\n' \
    "$TMP" "$TMP" "$TMP" "$TMP" "$TMP" > "$TMP/sys/bin/st"
printf '#!/bin/sh\n:\n' > "$TMP/stub/pressMenu2Kill"
printf '#!/bin/sh\n:\n' > "$TMP/stub/pkill"
chmod +x "$TMP/sys/bin/st" "$TMP"/stub/*
# The new UI runs the menu without the terminal: the same stand-in
mkdir -p "$TMP/sys/script/scraper"
cp "$TMP/sys/bin/st" "$TMP/sys/script/scraper/menu.sh"
sed -e "s#/mnt/SDCARD/.tmp_update#$TMP/sys#g" -e "s#/tmp/stay_awake#$TMP/stay_awake#g" \
    -e "s#/tmp/scraper_script.sh#$TMP/scraper_script.sh#g" \
    -e "s#/sys/devices/system/cpu/cpu0/cpufreq/scaling_governor#$TMP/governor#g" "$SCRAPER_GLO" > "$TMP/Scraper.sh"
for mode in native terminal; do
    term=; [ $mode = terminal ] && term=1
    rm -f "$TMP/stay_awake" "$TMP/background" "$TMP/job_log" "$TMP/governor"
    SCRAPER_TERMINAL=$term PATH="$TMP/stub:$PATH" sh "$TMP/Scraper.sh" GB "" > /dev/null 2>&1
    check "$mode: no stay_awake left" test ! -e "$TMP/stay_awake"
    check "$mode: governor back to ondemand" test "$(cat "$TMP/governor")" = ondemand
    touch "$TMP/background"
    SCRAPER_TERMINAL=$term PATH="$TMP/stub:$PATH" sh "$TMP/Scraper.sh" GB "" > /dev/null 2>&1
    n=0; while [ ! -f "$TMP/job_log" ] && [ $n -lt 50 ]; do sleep 0.1; n=$((n + 1)); done; sleep 0.2
    check "$mode: background job run, then the governor back" test -f "$TMP/job_log" -a "$(cat "$TMP/governor")" = ondemand
done
end

# ---- time sync: the RTC is written in UTC, by both ways ----

begin time_sync_writes_the_rtc_in_utc
gt_run() { # api|ntp -> the hwclock calls
    rm -f "$TMP/hw"
    (
        eval "$(extract_fn "$NETWORK" get_time | sed "s#/tmp/ntp_synced#$TMP/ntp_synced#g")"
        sysdir=$TMP
        log() { :; }
        flag_enabled() { return 1; }
        playActivity() { :; }
        play_activity_resume() { :; }
        store_tz() { :; }
        jq() { :; }
        date() { return 0; }
        hwclock() { echo "hwclock $*" >> "$TMP/hw"; }
        ntpdate() { return 0; }
        if [ "$1" = api ]; then
            curl() { printf 'utc_datetime: 2026-11-21T03:00:00.000000+00:00\nutc_offset: -05:00\n'; }
        else
            curl() { :; }
        fi
        get_time
    ) > /dev/null 2>&1
    cat "$TMP/hw" 2> /dev/null
}
check "web API: hwclock -w -u" test "$(gt_run api)" = "hwclock -w -u"
check "NTP fallback: hwclock -w -u" test "$(gt_run ntp)" = "hwclock -w -u"
unset -f gt_run
end

# ---- System log snapshot: no Wi-Fi name or key in the archive ----

begin snapshot_redacts_wifi_keys
eval "$(extract_fn "$ROOT/static/build/.tmp_update/script/diagnostics/util_snapshot.sh" get_wpa_supplicant)"
wpa_conf_path=$TMP/wpa_supplicant.conf
cat > "$wpa_conf_path" << 'WPA'
ctrl_interface=/var/run/wpa_supplicant
update_config=1
network={
	ssid="HomeNet"
	psk="typed-passphrase-1"
	key_mgmt=WPA-PSK
}
network={
	ssid="Second"
	psk=5e884898da28047151d0e56f8dc6292773603d0d6aabbdd62a11ef721d1542d8
}
network={
	ssid="Third"
	psk="first"SECOND-HALF"
}
network={
	ssid=436166c3a9
	key_mgmt=SAE
	sae_password="sae-secret-3"
}
#	psk="old-commented-key"
network={
	ssid="Corp"
	key_mgmt=WPA-EAP
	identity="someone@example.org"
	password="eap-secret-4"
	wep_key0=0102030405
}
WPA
out=$(get_wpa_supplicant)
leak=""
for secret in HomeNet typed-passphrase-1 5e884898da28 SECOND-HALF 436166c3a9 sae-secret-3 old-commented-key someone@example.org eap-secret-4 0102030405 Corp Third Second; do
    case "$out" in *"$secret"*) leak="$leak $secret" ;; esac
done
check "no name or key left:${leak:- none}" test -z "$leak"
check "the rest of the file is kept" sh -c 'printf "%s\n" "$1" | grep -q "^update_config=1$" && printf "%s\n" "$1" | grep -q "key_mgmt=SAE"' _ "$out"
unset -f get_wpa_supplicant
end

# ---- LaunchBox box art: scaled without the graphics hardware ----
# jpg2png and pngScale took video memory without checking it; a big
# LaunchBox picture hung a Mini Flip until a 20 s POWER reset.

begin scraper_launchbox_box_art_in_software
lb="$ROOT/static/build/.tmp_update/script/scraper/scrap_launchbox.sh"
code=$(grep -vE '^[[:space:]]*#' "$lb")
check "no jpg2png (graphics hardware) call" sh -c '! printf "%s\n" "$1" | grep -qE "(^|[^_[:alnum:]])jpg2png[[:space:]]"' _ "$code"
check "JPEG box art goes through jpg2png_stb" sh -c 'printf "%s\n" "$1" | grep -q "jpg2png_stb \"\$img.dl.\$mediaextension\" \"\$img.tmp.png\" 250 360"' _ "$code"
check "the game's picture only by a rename (MENU can cut a write)" sh -c '
    [ "$(printf "%s\n" "$1" | grep -c "mv -f \"\$img.tmp.png\" \"\$img.png\"")" -eq 2 ]' _ "$code"
check "every pngScale call is PNGSCALE_SOFTWARE=1" sh -c '
    all=$(printf "%s\n" "$1" | grep -c "pngScale ")
    soft=$(printf "%s\n" "$1" | grep -c "PNGSCALE_SOFTWARE=1 pngScale ")
    [ "$all" -ge 1 ] && [ "$all" -eq "$soft" ]' _ "$code"
check "a picture that could not be scaled is not kept" sh -c 'printf "%s\n" "$1" | grep -q "Picture could not be converted"' _ "$code"
end

# ---- no grep -x in what is shipped: BusyBox 1.20.2 (the firmware's) ----
# never matches with -x, and with -F it searches for a substring

begin shipped_scripts_have_no_grep_x
found=$(grep -rnE 'grep( +-[a-zA-Z]+)* +-[a-zA-Z]*x' "$ROOT/static" "$ROOT/src" "$ROOT/test" --include='*.sh' 2> /dev/null |
    grep -vE '^[^:]+:[0-9]+:[[:space:]]*#' | sed "s#^$ROOT/##" | head -n 3)
check "a whole-line grep (-x) is used in: ${found:-nothing}" test -z "$found"
# The forms used instead, as the console's tools run them
check "whole line with ^...\$" sh -c "printf 'x abc\nabc\n' | grep -q '^abc\$'"
check "the newline-wrapped case: a whole line only" sh -c '
    l=".name_
.other"
    case "
$l
" in *"
.name
"*) exit 1 ;; esac
    case "
$l
" in *"
.name_
"*) exit 0 ;; esac
    exit 1'
# The two helpers that replaced grep -xF
eval "$(extract_fn "$ROOT/static/packages/Emu/Nintendo - GBA (gpSP)/Emu/GBA/launch.sh" needs_migration)"
eval "$(extract_fn "$ROOT/static/build/.tmp_update/script/scraper/scrap_screenscraper.sh" gi_has_line)"
not_needed() { ! needs_migration; }
not_a_line() { ! gi_has_line "$@"; }
migration_log=$TMP/migration.log
printf 'Super Mario.gba\nZelda [!].gba' > "$migration_log"
romname='Mario.gba'
check "gpSP: a name inside another is not listed" not_needed
romname='Zelda [!].gba'
check "gpSP: the whole name, last line without a line end" needs_migration
migration_log=$TMP/none
check "gpSP: no migration log" not_needed
printf 'box3d GB/Tetris.gb\n' > "$TMP/gameinfo_none"
check "scraper: the whole line" gi_has_line 'box3d GB/Tetris.gb' "$TMP/gameinfo_none"
check "scraper: part of a line is not it" not_a_line 'box3d GB/Tetris' "$TMP/gameinfo_none"
unset -f not_needed not_a_line
unset -f needs_migration gi_has_line
end

# ---- the mGBA save moved to gpSP: names with [ ] and with $ ----

# The game's line was taken out of the migration list with its name as a
# sed pattern: "Zelda [!]" stayed in, the notice came back at each start.
# And the name went through the game menu's eval: $( ) in it was run.
begin mgba_save_transfer_takes_the_name_as_it_is
GLO="$ROOT/static/build/.tmp_update/script/game_list_options.sh"
for fn in add_menu_option get_item transfer_mgba_save; do eval "$(extract_fn "$GLO" $fn)"; done
log() { :; }; infoPanel() { :; }
sysdir=$TMP/sys; mkdir -p "$sysdir/script"
printf '#!/bin/sh\nprintf "%%s" "$1" > "%s/moved"\n' "$TMP" > "$sysdir/script/transfer_mgba_save.sh"
chmod +x "$sysdir/script/transfer_mgba_save.sh"
gpsp_migration_log=$TMP/list
save_dir=$TMP/saves; mkdir -p "$save_dir/mGBA"; retroarch_core=gpsp_libretro
mst_run() { # name: the menu's entry made and chosen, as the script does
    romname=$1; : > "$save_dir/mGBA/$romname.srm"
    menu_options=; menu_option_labels=; menu_option_args=; menu_option_info=; retcode=0
    eval "$(sed -n '/# Add "Migrate mGBA Save" option/,/^        fi$/p' "$GLO")"
    eval "$(sed -n '/# Execute chosen action/,/^    eval \$runcmd$/p' "$GLO")"
}
printf 'Metroid (U) [!]\nMetroid (U) !\n7\nZelda [x\n' > "$TMP/list"
mst_run 'Metroid (U) [!]'
check "a name with [ ]: its line goes, the others stay" test "$(cat "$TMP/list")" = "$(printf 'Metroid (U) !\n7\nZelda [x')"
mst_run 'Zelda [x'
check "an open [: its line goes" test "$(cat "$TMP/list")" = "$(printf 'Metroid (U) !\n7')"
mst_run 007
check "007 is not 7" test "$(cat "$TMP/list")" = "$(printf 'Metroid (U) !\n7')"
cd "$TMP"
mst_run 'Game $(touch RAN) `touch RAN` $HOME'
cd "$ROOT"
check "a name with \$: as it is" test "$(cat "$TMP/moved")" = 'Game $(touch RAN) `touch RAN` $HOME'
check "nothing in it was run" test ! -e "$TMP/RAN"
unset -f mst_run transfer_mgba_save add_menu_option get_item log infoPanel
# The launcher's own notice
GL="$ROOT/static/packages/Emu/Nintendo - GBA (gpSP)/Emu/GBA/launch.sh"
migration_log=$TMP/list; romname='Metroid (U) [!]'
printf 'Metroid (U) [!]\nMetroid (U) !\n7\n' > "$TMP/list"
eval "$(grep -A2 '# If not canceled, remove from migration log' "$GL")"
check "launcher: the same" test "$(cat "$TMP/list")" = "$(printf 'Metroid (U) !\n7')"
unset migration_log gpsp_migration_log retroarch_core save_dir romname
end

begin port_with_a_missing_file_says_which
sed "s#/mnt/SDCARD#$TMP/sd#g; s#/tmp/MissingPortFile.tmp#$TMP/missing#g" \
    "$ROOT/static/packages/Emu/Ports Collection/Emu/PORTS/launch_retroarch.sh" > "$TMP/port.sh"
mkdir -p "$TMP/sd/Roms/PORTS/Games/doom"
sh "$TMP/port.sh" "Doom" prboom doom Doom1.wad "" 0 0 > /dev/null 2>&1
check "the file and its folder" sh -c 'case "$(cat "$1")" in "Doom1.wad is missing in"*"Roms/PORTS/Games/doom.") ;; *) exit 1 ;; esac' _ "$TMP/missing"
end

# ---- model tests compare with the value ($MODEL_MM), not the word ----

begin model_tests_use_the_value
found=$(grep -rnE '(-eq|-ne|-gt|-lt|-ge|-le) +MODEL_' "$ROOT/static" "$ROOT/src" --include='*.sh' 2> /dev/null |
    grep -vE '^[^:]+:[0-9]+:[[:space:]]*#' | sed "s#^$ROOT/##" | head -n 3)
check "MODEL_ compared without \$ in: ${found:-nothing}" test -z "$found"
check "the installer's charger set-up is for the Mini" \
    grep -q '^    if \[ \$DEVICE_ID -eq \$MODEL_MM \]; then$' "$ROOT/static/dist/miyoo/app/.tmp_update/install.sh"
end

# ---- no sed -E in what is shipped: BusyBox 1.20.2's sed knows only -r ----

begin shipped_scripts_have_no_sed_E
found=$(grep -rnE 'sed( +-[a-zA-Z]+)* +-[a-zA-Z]*E' "$ROOT/static" "$ROOT/src" --include='*.sh' 2> /dev/null |
    grep -vE '^[^:]+:[0-9]+:[[:space:]]*#' | sed "s#^$ROOT/##" | head -n 3)
check "sed -E is used in: ${found:-nothing}" test -z "$found"
end

# ---- runtime.sh: the battery picture only for the MainUI that shows it ----
begin battery_picture_for_the_original_mainui
eval "$(extract_fn "$RUNTIME" battery_percentage_image | sed "s#/mnt/SDCARD#$TMP/sd#g")"
mainUiBatPerc() { bp_runs=$((bp_runs + 1)); }
sysdir="$TMP/sd/.tmp_update" system_theme="$TMP/sd/Themes/T/"
mkdir -p "$sysdir/mainui-test" "$TMP/sd/Themes/T/skin"
bp_runs=0
battery_percentage_image
check "no Open MainUI: made for the original one" test "$bp_runs" = 1
: > "$sysdir/mainui-test/MainUI"
chmod +x "$sysdir/mainui-test/MainUI"
battery_percentage_image
check "Open MainUI draws its own: not made" test "$bp_runs" = 1
: > "$sysdir/mainui-test/DISABLED"
battery_percentage_image
check "Open MainUI turned off: made" test "$bp_runs" = 2
rm -f "$sysdir/mainui-test/DISABLED"
: > "$TMP/sd/Themes/T/skin/power-full-icon_back.png"
battery_percentage_image
check "a theme an old Onion left changed: put right" test "$bp_runs" = 3
check "before every MainUI, once the theme is known" sh -c "extract_fn() { sed -n \"/^\$2() {/,/^}/p\" \"\$1\"; }; extract_fn '$RUNTIME' launch_main_ui | awk '/^    mute_theme_bgm/ { t = NR } /^    battery_percentage_image/ { b = NR } END { exit !(t && b > t) }'"
unset -f battery_percentage_image mainUiBatPerc
unset bp_runs system_theme sysdir
end

# ---- Tweaks: menus built with the right state ----
begin tweaks_menus_state
M="$ROOT/src/tweaks/menus.h"
# "Schedule" greyed out though the clock is set from the network: the
# network's state was read two lines after it was looked at
check "Blue light: the network's state read before the clock's is looked at" sh -c "sed -n '/^void menu_blueLight/,/^}/p' '$M' | awk '/network_loadState\(\)/ && !l { l = NR } /network_state.ntp/ && !n { n = NR } END { exit !(l && n && l < n) }'"
check "Reset system tweaks: the network's state read again" sh -c "sed -n '/^void action_resetTweaks/,/^}/p' '$ROOT/src/tweaks/reset.h' | grep -q 'network_forget = true;' && sed -n '/^void network_loadState/,/^}/p' '$ROOT/src/tweaks/network.h' | grep -q '!network_forget'"
# A script's thread writes its note in its row up to 5 s after it ends:
# the menus rebuilt meanwhile (blue light's schedule) freed that row
check "Diagnostics: its list not freed while a thread writes in it" sh -c "sed -n '/^void menu_resetAll/,/^}/p' '$M' | awk '/diags_busy\(\)/ { b = NR } /menu_free_all\(\)/ { f = NR } /_menu_diagnostics._created = true/ { k = NR } END { exit !(b && b < f && f < k) }'"
end

# ---- update_networking.sh: time zones with 45 minutes ----
begin utc_offset_with_its_minutes
UNW="$ROOT/static/build/.tmp_update/script/network/update_networking.sh"
eval "$(extract_fn "$UNW" abs)"
eval "$(extract_fn "$UNW" convert_seconds_to_utc_offset)"
for z in "0 UTC" "3600 UTC+01:00" "19800 UTC+05:30" "20700 UTC+05:45" "45900 UTC+12:45" "-18000 UTC-05:00" "-12600 UTC-03:30" "-1800 UTC-00:30"; do
    check "${z% *} s" test "$(convert_seconds_to_utc_offset "${z% *}")" = "${z#* }"
done
unset -f abs convert_seconds_to_utc_offset
end

# ---- runtime.sh: a value that is not a number does not stop the boot ----

begin boot_survives_bad_time_and_pwm_files
# update_time: a syntax error in $(( )) ended runtime.sh at every boot
ut_run() { # currentTime.txt content, addHours content -> the time set last
    rm -rf "$TMP/sd" "$TMP/date_log"
    mkdir -p "$TMP/sd/Saves/CurrentProfile/saves" "$TMP/sys/config/startup"
    printf '%b' "$1" > "$TMP/sd/Saves/CurrentProfile/saves/currentTime.txt"
    printf '%b' "$2" > "$TMP/sys/config/startup/addHours"
    (
        eval "$(extract_fn "$RUNTIME" update_time | sed "s#/mnt/SDCARD#$TMP/sd#g; s#/tmp/rtc_available#$TMP/rtc#g; s#/proc/uptime#$TMP/uptime#g")"
        sysdir=$TMP/sys
        date() { case "$*" in "+%s") echo "${UT_NOW:-5}" ;; *) echo "$*" >> "$TMP/date_log" ;; esac; }
        playActivity() { :; }
        log() { :; }
        update_time
        echo "boot goes on" >> "$TMP/date_log"
    ) 2> /dev/null
    tail -n 2 "$TMP/date_log" | tr '\n' ' '
}
echo "4.52 3.10" > "$TMP/uptime"
check "valid files: time + hours" test "$(ut_run '1000\n' '2\n')" = "+%s -s @8200 boot goes on "
check "no line end" test "$(ut_run '1000' '2')" = "+%s -s @8200 boot goes on "
check "currentTime.txt not a number: from 0" test "$(ut_run 'LD_PRELOAD=x\n' '2\n')" = "+%s -s @7200 boot goes on "
check "currentTime.txt with two lines: the first" test "$(ut_run '1000\n2000\n' '2\n')" = "+%s -s @8200 boot goes on "
check "addHours empty: 4 hours" test "$(ut_run '1000\n' '')" = "+%s -s @15400 boot goes on "
check "addHours 4.5: 4 hours" test "$(ut_run '1000\n' '4.5\n')" = "+%s -s @15400 boot goes on "
check "addHours negative" test "$(ut_run '10000\n' '-1\n')" = "+%s -s @6400 boot goes on "
# A leading 0 made $(( )) read the number as octal: 08 and 09 stopped
# runtime.sh (and updater rebooted, at every start), 010 was 8
check "addHours 08: 8 hours" test "$(ut_run '1000\n' '08\n')" = "+%s -s @29800 boot goes on "
check "addHours 010: 10 hours" test "$(ut_run '1000\n' '010\n')" = "+%s -s @37000 boot goes on "
check "addHours -08" test "$(ut_run '100000\n' '-08\n')" = "+%s -s @71200 boot goes on "
check "addHours 00: none" test "$(ut_run '1000\n' '00\n')" = "+%s -s @1000 boot goes on "
check "currentTime.txt 01000: 1000" test "$(ut_run '01000\n' '2\n')" = "+%s -s @8200 boot goes on "
check "currentTime.txt 0900: 900" test "$(ut_run '0900\n' '0\n')" = "+%s -s @900 boot goes on "
# The clock of a console without RTC says the uptime: a slow boot (the swap
# file made, 128 MB) passed the fixed 15 s and was taken for an RTC
echo "21.80 3.10" > "$TMP/uptime"
UT_NOW=22
check "no RTC, a slow boot: the time is still restored" test "$(ut_run '1000\n' '2\n')" = "+%s -s @8200 boot goes on "
UT_NOW=1766400000
check "an RTC: the clock is left alone" test "$(ut_run '1000\n' '2\n')" = "boot goes on "
unset UT_NOW
# The backlight's PWM frequency (init_system)
pwm_run() { # .pwmfrequency content -> frequency
    mkdir -p "$TMP/sys/config"
    printf '%b' "$1" > "$TMP/sys/config/.pwmfrequency"
    (
        sysdir=$TMP/sys
        eval "$(sed -n '/^    pwmfile="\$sysdir\/config\/.pwmfrequency"$/,/^    fi$/p' "$RUNTIME")"
        echo "$frequency"
    ) 2> /dev/null
}
check "pwm 3: 400 Hz" test "$(pwm_run '3\n')" = 400
check "pwm not a digit: 800 Hz" test "$(pwm_run 'x\n')" = 800
check "pwm 12: 800 Hz" test "$(pwm_run '12\n')" = 800
check "pwm empty: 800 Hz" test "$(pwm_run '')" = 800
unset -f ut_run pwm_run
end

# ---- runtime.sh: get_full_resolution_path (vs the grep|sed pipeline) ----

begin full_resolution_path_matches_pipeline
eval "$(extract_fn "$RUNTIME" get_full_resolution_path | sed "s#/tmp/new_res_available#$TMP/new_res_available#g")"
sysdir=$TMP
touch "$TMP/new_res_available"
frp_same() { # command: the fast path gives what the pipeline gives
    printf '%s\n' "$1" > "$TMP/cmd_to_run.sh"
    _want=$(grep -o '".*launch\.sh"' "$TMP/cmd_to_run.sh" | sed 's/"//g; s/launch\.sh/full_resolution/')
    [ "$(get_full_resolution_path)" = "$_want" ]
}
check "DraStic (a ROM name with spaces and brackets)" \
    frp_same 'LD_PRELOAD=/mnt/SDCARD/miyoo/lib/libpadsp.so "/mnt/SDCARD/Emu/NDS/launch.sh" "/mnt/SDCARD/Roms/NDS/Mario Kart DS (USA).nds"'
check "the exact path for DraStic" \
    test "$(get_full_resolution_path)" = /mnt/SDCARD/Emu/NDS/full_resolution
check "two launch.sh: up to the last one, the first replaced" \
    frp_same 'run "/mnt/SDCARD/Emu/A/launch.sh" "/mnt/SDCARD/Roms/A/launch.sh" x'
check "RetroArch (no launch.sh): nothing" \
    frp_same 'LD_PRELOAD=/mnt/SDCARD/miyoo/lib/libpadsp.so "/mnt/SDCARD/Emu/GBA/../../.tmp_update/proxy.sh" "/mnt/SDCARD/Roms/GBA/Game.gba"'
rm -f "$TMP/new_res_available"
check "no 752x560 mode: nothing" test -z "$(get_full_resolution_path)"
unset -f frp_same get_full_resolution_path
end

# ---- runtime.sh: cleanup_appendconfig ----

eval "$(extract_fn "$RUNTIME" cleanup_appendconfig)"

appendconfig_env() {
    sysdir=$TMP
    log() { :; }
    printf '%s\n' "$1" > "$sysdir/cmd_to_run.sh"
    printf '%s\n' "$2" > "$TMP/launch.sh"
}

begin cleanup_appendconfig_reset
appendconfig_env 'run "core" --appendconfig "/tmp/reset.cfg" "rom"' './retroarch -L core --appendconfig "/tmp/reset.cfg" "$1"'
cleanup_appendconfig "$TMP/launch.sh"
check "cmd cleaned" test "$(cat "$sysdir/cmd_to_run.sh")" = 'run "core" "rom"'
check "launch.sh cleaned" test "$(cat "$TMP/launch.sh")" = './retroarch -L core "$1"'
end

begin cleanup_appendconfig_auto_load
appendconfig_env 'run "core" --appendconfig "/tmp/auto_load_state.cfg" "rom"' 'x --appendconfig "/tmp/auto_load_state.cfg" y'
cleanup_appendconfig "$TMP/launch.sh"
check "cmd cleaned" test "$(cat "$sysdir/cmd_to_run.sh")" = 'run "core" "rom"'
check "launch.sh cleaned" test "$(cat "$TMP/launch.sh")" = 'x y'
end

# A resumed game (GameSwitcher, auto_load_state) whose cleanup never ran
# (power lost during the game), then resumed or reset again.
begin override_game_core_stale_appendconfig
eval "$(extract_fn "$RUNTIME" override_game_core)"
eval "$(extract_fn "$RUNTIME" launcher_emu_dir)"
eval "$(extract_fn "$RUNTIME" system_core_file)"
eval "$(extract_fn "$RUNTIME" system_default_core)"
get_info_value() { :; }
log() { :; }
sysdir=$TMP/sys miyoodir=/mnt/SDCARD/miyoo rompath=/mnt/SDCARD/Roms/SFC/Game.sfc
mkdir -p "$TMP/sys/config/system_cores" "$TMP/tmp"
line='HOME=/mnt/SDCARD/RetroArch/ $progdir/../../RetroArch/retroarch -v -L $progdir/../../RetroArch/.retroarch/cores/snes9x_libretro.so "$rompath"'
printf '%s\n' "$line" > "$TMP/launch.sh"
lg_flag() { # reset_game | force_auto_load_state: the flags live in /tmp
    rm -f /tmp/reset_game /tmp/force_auto_load_state
    : > "/tmp/$1"
}
lg_saved_flags=""
for f in reset_game force_auto_load_state; do [ -e "/tmp/$f" ] && lg_saved_flags="$lg_saved_flags $f"; done
lg_flag force_auto_load_state
override_game_core "$TMP/none.cfg" "$TMP/launch.sh"
check "first resume: appendconfig added" test "$(cat "$TMP/launch.sh")" = "$(printf '%s' "$line" | sed 's|retroarch -v|& --appendconfig "/tmp/auto_load_state.cfg"|')"
# no cleanup (power lost), resumed again
lg_flag force_auto_load_state
override_game_core "$TMP/none.cfg" "$TMP/launch.sh"
check "second resume: core and ROM still there, one appendconfig" test "$(cat "$TMP/launch.sh")" = "$(printf '%s' "$line" | sed 's|retroarch -v|& --appendconfig "/tmp/auto_load_state.cfg"|')"
lg_flag reset_game
override_game_core "$TMP/none.cfg" "$TMP/launch.sh"
check "then reset: the reset one only" test "$(cat "$TMP/launch.sh")" = "$(printf '%s' "$line" | sed 's|retroarch -v|& --appendconfig "/tmp/reset.cfg"|')"
appendconfig_env 'run "x" "rom"' "$(cat "$TMP/launch.sh")"
cleanup_appendconfig "$TMP/launch.sh"
check "and the cleanup gives the line back" test "$(cat "$TMP/launch.sh")" = "$line"
# Some other appendconfig of the launcher's own: replaced, the rest kept
printf '%s\n' './retroarch -v --appendconfig "./own.cfg" -L core "$1"' > "$TMP/launch.sh"
lg_flag reset_game
override_game_core "$TMP/none.cfg" "$TMP/launch.sh"
check "a launcher's own appendconfig: only its value replaced" test "$(cat "$TMP/launch.sh")" = './retroarch -v --appendconfig "/tmp/reset.cfg" -L core "$1"'
rm -f /tmp/reset_game /tmp/force_auto_load_state /tmp/reset.cfg /tmp/auto_load_state.cfg
for f in $lg_saved_flags; do : > "/tmp/$f"; done
unset -f override_game_core launcher_emu_dir system_core_file system_default_core get_info_value lg_flag
end

begin cleanup_appendconfig_nothing_to_do
appendconfig_env 'run "core" "rom"' './retroarch "$1"'
cleanup_appendconfig "$TMP/launch.sh"
check "cmd unchanged" test "$(cat "$sysdir/cmd_to_run.sh")" = 'run "core" "rom"'
check "launch.sh unchanged" test "$(cat "$TMP/launch.sh")" = './retroarch "$1"'
end

# ---- runtime.sh: start_audioserver (cached pid) ----

eval "$(extract_fn "$RUNTIME" start_audioserver)"

begin audioserver_cached_pid_skips_pgrep
# A script named audioserver: the kernel names its process after the file.
# (A copy of sleep did the same until sleep became a multi-call binary, as
# with uutils on newer Ubuntu: run under another name it just exits.)
printf '#!/bin/sh\nwhile :; do sleep 1; done\n' > "$TMP/audioserver"
chmod +x "$TMP/audioserver"
"$TMP/audioserver" &
as_pid=$!
started=0
runifnecessary() { started=$((started + 1)); }
audioserver_pid=""
# runs in a $(...) subshell: count in a file. The process is found by its
# name in /proc (pgrep -x never matches in BusyBox 1.20.2, and its pgrep
# NAME looks at the first word of the command line: /bin/sh for a script).
pgrep() {
    echo >> "$TMP/pgrep_calls"
    for _pg in /proc/[0-9]*; do
        read -r _pg_comm < "$_pg/comm" 2> /dev/null && [ "$_pg_comm" = audioserver ] && echo "${_pg#/proc/}"
    done
    return 0
}
pgrep_calls() { wc -l < "$TMP/pgrep_calls"; }
start_audioserver
check "found by pgrep the first time" test "$audioserver_pid" = "$as_pid"
start_audioserver
start_audioserver
check "later calls use /proc, not pgrep" test "$(pgrep_calls)" -eq 1
check "never started a second server" test $started -eq 0
kill $as_pid 2> /dev/null
wait $as_pid 2> /dev/null
start_audioserver 2> /dev/null # starting path: no jsonval on the host
check "gone: pgrep again, then started" test "$(pgrep_calls)" -eq 2
check "started once" test $started -eq 1
unset -f pgrep pgrep_calls runifnecessary
end

# ---- runtime.sh: read_file_to (vs $(cat)) ----

eval "$(extract_fn "$RUNTIME" read_file_to)"

same_as_cat() { # printf format for the file content
    printf "$1" > "$TMP/f"
    read_file_to got "$TMP/f"
    [ "$got" = "$(cat "$TMP/f")" ]
}

begin read_file_to_matches_cat
check "single line" same_as_cat 'LD_PRELOAD=x "a b" "c"\n'
check "no final newline" same_as_cat 'abc'
check "empty file" same_as_cat ''
check "trailing blank lines" same_as_cat 'a\n\n\n'
check "blank lines inside" same_as_cat 'a\n\nb\n'
check "leading and trailing spaces" same_as_cat '  a b  \n  c\t\n'
check "backslashes and quotes" same_as_cat 'a\\\\n "b\\\\" $x `y`\n'
check "CRLF" same_as_cat 'a\r\nb\r\n'
read_file_to got "$TMP/missing"
check "missing file is empty" test -z "$got"
check "update_networking.sh has the same helper" test "$(extract_fn "$NETWORK" read_file_to)" = "$(extract_fn "$RUNTIME" read_file_to)"
end

# ---- wpsclient.sh: WPS connect (Tweaks > Network) ----

# wpa_cli as wpa_supplicant 2.6 answers: wps_pbc disables the networks that
# are enabled and wps_cancel enables only those again; "router" in $TMP is
# after how many looks at the state the router answers (none: never).
begin wps_connect
WPS="$ROOT/static/build/.tmp_update/script/network/wpsclient.sh"
cat > "$TMP/wpa_cli" << 'EOF'
#!/bin/sh
cd "$(dirname "$0")" || exit 1
case "$1" in
    disable_network) echo user > disabled; echo INACTIVE > state ;;
    wps_pbc)
        [ -f refuse ] && { echo FAIL; exit; }
        [ -f disabled ] || echo wps > disabled
        echo SCANNING > state
        echo OK
        ;;
    wps_cancel)
        [ "$(cat disabled 2> /dev/null)" = wps ] && rm -f disabled
        echo INACTIVE > state
        ;;
    reassociate) [ -f disabled ] || echo COMPLETED > state ;;
    status)
        if [ -f router ] && [ "$(cat state)" = SCANNING ]; then
            n=$(($(cat router) - 1))
            echo $n > router
            # the exchange itself, then the network it gave
            [ $n -eq 1 ] && { echo "key_mgmt=WPS"; echo "wpa_state=COMPLETED"; exit; }
            [ $n -le 0 ] && { echo COMPLETED > state; echo new > network; }
        fi
        echo "key_mgmt=WPA2-PSK"
        echo "wpa_state=$(cat state)"
        ;;
esac
EOF
chmod +x "$TMP/wpa_cli"
wps_run() { # runs main() of the script, what it showed in $TMP/shown
    rm -f "$TMP/disabled" "$TMP/shown"
    echo old > "$TMP/network"
    if [ "$1" = connected ]; then
        echo COMPLETED > "$TMP/state"
        echo 10.0.0.2 > "$TMP/ip"
    else
        echo INACTIVE > "$TMP/state"
        rm -f "$TMP/ip"
    fi
    (
        WPACLI="$TMP/wpa_cli"
        for _fn in main wps_give_up wps_connected new_address start_udhcpc kill_udhcpc; do
            eval "$(extract_fn "$WPS" $_fn)"
        done
        ifconfig() { [ "$2" = 0.0.0.0 ] && rm -f "$TMP/ip"; return 0; }
        # an address only once connected; the one already there stays
        udhcpc() {
            [ -f "$TMP/ip" ] || [ -f "$TMP/no_address" ] && return
            [ "$(cat "$TMP/state")" = COMPLETED ] && echo "10.0.0.3" > "$TMP/ip"
        }
        ip() { [ -f "$TMP/ip" ] && echo "1.0.0.0 via 10.0.0.1 dev wlan0  src $(cat "$TMP/ip")"; }
        is_running() { return 0; }
        pgrep() { return 1; }
        killall() { :; }
        sleep() { command sleep 0.02; }
        log() { :; }
        wifiup() { :; }
        wpsflicker() { :; }
        wpsfail() { echo fail >> "$TMP/shown"; }
        wpsconnected() { echo "connected to $(cat "$TMP/network")" >> "$TMP/shown"; }
        main
    ) > /dev/null 2>&1
}
wps_run away
check "no answer: said so" test "$(cat "$TMP/shown")" = fail
check "no answer: the saved networks are enabled again" test ! -f "$TMP/disabled"
check "no answer: connected again to the one before" test "$(cat "$TMP/state")" = COMPLETED
wps_run connected
check "already on a network, no answer: not said connected" test "$(cat "$TMP/shown")" = fail
check "already on a network, no answer: back on it" test "$(cat "$TMP/state")" = COMPLETED
echo 4 > "$TMP/router"
wps_run connected
check "connected said only on the new network" test "$(cat "$TMP/shown")" = "connected to new"
check "the new network's address" test "$(cat "$TMP/ip")" = 10.0.0.3
echo 12 > "$TMP/router"
wps_run connected
check "the router answers at the last look: time left for the address" test "$(cat "$TMP/shown")" = "connected to new"
echo 4 > "$TMP/router"
: > "$TMP/no_address"
wps_run connected
check "no address from the router: not said connected" test "$(cat "$TMP/shown")" = fail
rm -f "$TMP/router" "$TMP/no_address"
echo 1 > "$TMP/refuse"
wps_run connected
check "WPS refused: not said connected" test "$(cat "$TMP/shown")" = fail
check "WPS refused: the network and its address stay" test "$(cat "$TMP/state") $(cat "$TMP/ip")" = "COMPLETED 10.0.0.2"
end

# ---- update_networking.sh: store_tz ----

eval "$(extract_fn "$NETWORK" store_tz)"
eval "$(extract_fn "$NETWORK" set_tzid)"

begin store_tz_writes_only_changes
sysdir=$TMP
mkdir -p "$sysdir/config"
sync() { echo >> "$TMP/syncs"; }
syncs() { [ -f "$TMP/syncs" ] && wc -l < "$TMP/syncs" || echo 0; }
store_tz "UTC-02:00"
check ".tz written" test "$(cat "$sysdir/config/.tz")" = "UTC-02:00"
check ".tz_sync written" test "$(cat "$sysdir/config/.tz_sync")" = "UTC-02:00"
check "TZ applied" test "$TZ" = "UTC-02:00"
check "one sync" test "$(syncs)" -eq 1
store_tz "UTC-02:00"
check "same zone: no write, no sync" test "$(syncs)" -eq 1
rm "$sysdir/config/.tz_sync"
store_tz "UTC-02:00"
check "missing .tz_sync: written again" test "$(syncs)" -eq 2
store_tz "UTC+05:30"
check "new zone: written" test "$(cat "$sysdir/config/.tz")" = "UTC+05:30"
check "new zone: synced" test "$(syncs)" -eq 3
unset -f sync syncs
unset TZ
end

# ---- ota_update.sh: which release each channel installs ----

OTA="$ROOT/static/build/.tmp_update/script/ota_update.sh"
if command -v jq > /dev/null; then
    eval "$(extract_fn "$OTA" get_release_info)"
    eval "$(grep '^get_version()' "$OTA")"
    eval "$(grep '^build_date()' "$OTA")"
    eval "$(grep '^PACKAGE_PREFIXES=' "$OTA")"

    ota_asset() { # tag, prerelease (true/false), published_at (default: from the tag date)
        _pub=${3:-$(echo "$1" | sed 's/^.*-\([0-9]\{4\}\)\([0-9]\{2\}\)\([0-9]\{2\}\)-.*$/\1-\2-\3T12:00:00Z/')}
        printf '{"tag_name":"%s","prerelease":%s,"draft":false,"published_at":"%s","body":"","assets":[{"name":"OnionPlus-v%s.zip","browser_download_url":"https://x/%s.zip","size":1048576,"created_at":"2026-09-27T00:00:00Z"}]}' "$1" "$2" "$_pub" "$1" "$1"
    }
    eval "$(grep '^TESTERS_REPOSITORY=' "$OTA")"
    curl() { # the last argument is the URL
        for _u; do :; done
        case "$_u" in
            */releases/latest) cat "$TMP/latest.json" ;;
            */"$TESTERS_REPOSITORY"/releases) cat "$TMP/testers.json" ;;
            */releases) cat "$TMP/list.json" ;;
        esac
    }
    installUI() { echo "4.4.0-beta-20260926-aaaaaaaa"; }
    GITHUB_REPOSITORY=Amiga500/Onion

    begin ota_beta_takes_newest_build
    printf '[%s,%s]' "$(ota_asset 4.4.0-beta-20260927-bbbbbbbb false)" "$(ota_asset 4.4.0-beta-20260920-cccccccc true)" > "$TMP/list.json"
    channel=beta
    get_release_info > /dev/null
    check "no prerelease newer: newest release offered" test "$?" -eq 0 -a "$Release_FullVersion" = 4.4.0-beta-20260927-bbbbbbbb
    printf '[%s,%s]' "$(ota_asset 4.4.0-beta-20260928-dddddddd true)" "$(ota_asset 4.4.0-beta-20260927-bbbbbbbb false)" > "$TMP/list.json"
    get_release_info > /dev/null
    check "newer prerelease offered" test "$Release_FullVersion" = 4.4.0-beta-20260928-dddddddd
    # GitHub's order on 8 Oct 2026: the stable release listed before a beta
    # published 22 hours later.
    printf '[%s,%s,%s]' "$(ota_asset 4.4.0-beta-20261007-9e96c27c false 2026-10-07T02:47:19Z)" \
        "$(ota_asset 4.4.0-beta-20261008-1168b7bf true 2026-10-08T00:17:19Z)" \
        "$(ota_asset 4.4.0-beta-20261007-06ffca3f true 2026-10-07T03:18:18Z)" > "$TMP/list.json"
    get_release_info > /dev/null
    check "newest published offered, whatever GitHub lists first" test "$Release_FullVersion" = 4.4.0-beta-20261008-1168b7bf
    printf '[%s]' "$(ota_asset 4.4.0-beta-20261007-9e96c27c false)" | sed 's/"draft":false/"draft":true/' > "$TMP/list.json"
    get_release_info > /dev/null
    check "draft only: nothing offered" test "$?" -eq 1
    echo '[]' > "$TMP/list.json"
    get_release_info > /dev/null
    check "no release at all: nothing offered" test "$?" -eq 1
    end

    begin ota_testers_channel_reads_its_own_repository
    # The testers' builds are released in their own repository: the beta
    # channel (and the updaters already out there) never sees them.
    check "testers repository is not the main one" test -n "$TESTERS_REPOSITORY" -a "$TESTERS_REPOSITORY" != "$GITHUB_REPOSITORY"
    installUI() { echo "4.5.1-b2-20261119-6ec827a0"; }
    printf '[%s]' "$(ota_asset 4.5.1-b2-20261121-1a2b3c4d true)" > "$TMP/testers.json"
    printf '[%s]' "$(ota_asset 4.5.1-b2-20261119-6ec827a0 true)" > "$TMP/list.json"
    channel=testers
    get_release_info > /dev/null
    check "testers: the testers' newest build offered" test "$?" -eq 0 -a "$Release_FullVersion" = 4.5.1-b2-20261121-1a2b3c4d
    channel=beta
    get_release_info > /dev/null
    check "beta: the testers' build not offered" test "$?" -eq 1
    echo '[]' > "$TMP/testers.json"
    channel=testers
    get_release_info > /dev/null
    check "testers: no release, nothing offered" test "$?" -eq 1
    installUI() { echo "4.4.0-beta-20260926-aaaaaaaa"; }
    # The saved channel: testers only with config/.otaTesters
    _ota_sysdir=$sysdir
    sysdir=$TMP/sys; mkdir -p "$sysdir/config"
    ota_read_channel() { eval "$(sed -n '/^channel=\$(cat /,/^esac/p' "$OTA")"; echo "$channel"; }
    echo testers > "$sysdir/config/ota_channel"
    check "saved testers without the flag: beta" test "$(ota_read_channel)" = beta
    touch "$sysdir/config/.otaTesters"
    check "saved testers with the flag: testers" test "$(ota_read_channel)" = testers
    echo beta > "$sysdir/config/ota_channel"
    check "saved beta: beta" test "$(ota_read_channel)" = beta
    rm -f "$sysdir/config/ota_channel"
    check "nothing saved: stable" test "$(ota_read_channel)" = stable
    # The menu: testers listed and saved only with the flag
    eval "$(extract_fn "$OTA" channel_choice)"
    clear() { :; }
    ota_menu() { echo "$1" > "$TMP/menu_items"; menu_choice=$(cat "$TMP/menu_pick"); }
    echo testers > "$TMP/menu_pick"
    ( channel_choice ); rc=$?
    check "with the flag: testers in the menu" sh -c 'printf "%b" "$(cat "$1")" | grep -q "^testers\$"' _ "$TMP/menu_items"
    check "with the flag: testers saved" test $rc -eq 0 -a "$(cat "$sysdir/config/ota_channel")" = testers
    rm -f "$sysdir/config/.otaTesters" "$sysdir/config/ota_channel"
    ( channel_choice ); rc=$?
    check "without the flag: menu stable and beta only" test "$(printf '%b' "$(cat "$TMP/menu_items")" | tr '\n' ' ')" = "stable beta"
    check "without the flag: testers not saved" test ! -e "$sysdir/config/ota_channel"
    echo beta > "$TMP/menu_pick"
    ( channel_choice )
    check "beta still saved" test "$(cat "$sysdir/config/ota_channel")" = beta
    unset -f clear ota_menu ota_read_channel channel_choice
    sysdir=$_ota_sysdir
    end

    begin ota_stable_takes_latest_release
    ota_asset 4.4.0-beta-20260927-bbbbbbbb false > "$TMP/latest.json"
    echo '[]' > "$TMP/list.json"
    channel=stable
    get_release_info > /dev/null
    check "latest release offered" test "$?" -eq 0 -a "$Release_FullVersion" = 4.4.0-beta-20260927-bbbbbbbb
    ota_asset 4.4.0-beta-20260926-aaaaaaaa false > "$TMP/latest.json"
    get_release_info > /dev/null
    check "installed build: up to date" test "$?" -eq 1
    end

    begin ota_never_offers_an_older_build
    # A device on beta 6 (10 Oct) must not be offered the stable of 9 Oct.
    installUI() { echo "4.4.0-beta-20261010-f7c522a5"; }
    channel=stable
    ota_asset 4.4.0-beta-20261009-8c2d8c75 false > "$TMP/latest.json"
    get_release_info > /dev/null
    check "older stable: not offered" test "$?" -eq 1
    ota_asset 4.4.0-beta-20261010-0badc0de false > "$TMP/latest.json"
    get_release_info > /dev/null
    check "same-day build: offered" test "$?" -eq 0
    ota_asset 4.4.0-beta-20261011-1234abcd false > "$TMP/latest.json"
    get_release_info > /dev/null
    check "newer build: offered" test "$?" -eq 0
    check "build date parsed" test "$(build_date 4.4.0-beta-20261010-f7c522a5)" = 20261010
    check "date only: parsed" test "$(build_date 4.4.0-beta-20261010)" = 20261010
    check "no date: empty" test -z "$(build_date 4.4.0)"
    # A build made by hand with a word after the commit keeps its date.
    check "suffix: date parsed" test "$(build_date 4.4.0-beta-20261023-a6a42951-readline)" = 20261023
    installUI() { echo "4.4.0-beta-20261023-a6a42951-readline"; }
    ota_asset 4.4.0-beta-20261007-9e96c27c false > "$TMP/latest.json"
    get_release_info > /dev/null
    check "suffix: older stable not offered" test "$?" -eq 1
    ota_asset 4.4.0-beta-20261025-0123abcd false > "$TMP/latest.json"
    get_release_info > /dev/null
    check "suffix: newer build offered" test "$?" -eq 0
    installUI() { echo "4.4.0-beta-20260926-aaaaaaaa"; }
    end

    begin ota_testers_build_without_commit_is_up_to_date
    # The b7 testers zip was built with a plain `make release`: the console
    # says 4.5.1-b7-20261128, the release is 4.5.1-b7-20261128-2052d962,
    # and it was offered as an update of itself again and again.
    channel=testers
    installUI() { echo "4.5.1-b7-20261128"; }
    printf '[%s]' "$(ota_asset 4.5.1-b7-20261128-2052d962 false)" > "$TMP/testers.json"
    printf '[]' > "$TMP/list.json"
    get_release_info > /dev/null
    check "same build with its commit: up to date" test "$?" -eq 1
    printf '[%s]' "$(ota_asset 4.5.1-b9-20261128-1a2b3c4d false)" > "$TMP/testers.json"
    get_release_info > /dev/null
    check "next beta, same day: offered" test "$?" -eq 0
    printf '[%s]' "$(ota_asset 4.5.1-b7-20261129-1a2b3c4d false)" > "$TMP/testers.json"
    get_release_info > /dev/null
    check "same beta, a later day: offered" test "$?" -eq 0
    installUI() { echo "4.5.1-b7-20261128-0badc0de"; }
    printf '[%s]' "$(ota_asset 4.5.1-b7-20261128-2052d962 false)" > "$TMP/testers.json"
    get_release_info > /dev/null
    check "installed with another commit, same day: still offered" test "$?" -eq 0
    installUI() { echo "4.4.0-beta-20260926-aaaaaaaa"; }
    end

    begin ota_4_5_0_betas_after_the_4_4_0_stable
    # The betas after the 4.4.0 stable are 4.5.0-b1, -b2...: a higher version
    # number, so the beta channel offers them over the stable, while the
    # stable is not offered back to a device on a 4.5.0 beta.
    check "4.5.0 is newer than 4.4.0" test "$(get_version 4.5.0)" -gt "$(get_version 4.4.0)"
    channel=beta
    installUI() { echo "4.4.0-20261025-e894906a"; }
    printf '[%s,%s]' "$(ota_asset 4.4.0-20261025-e894906a false)" "$(ota_asset 4.5.0-b1-20261027-1a2b3c4d true)" > "$TMP/list.json"
    get_release_info > /dev/null
    check "beta channel: 4.5.0-b1 offered over the 4.4.0 stable" test "$?" -eq 0 -a "$Release_FullVersion" = 4.5.0-b1-20261027-1a2b3c4d
    channel=stable
    installUI() { echo "4.5.0-b1-20261027-1a2b3c4d"; }
    ota_asset 4.4.0-20261025-e894906a false > "$TMP/latest.json"
    get_release_info > /dev/null
    check "stable channel on 4.5.0-b1: 4.4.0 not offered" test "$?" -eq 1
    ota_asset 4.5.0-20261101-5e6f7a8b false > "$TMP/latest.json"
    get_release_info > /dev/null
    check "stable channel on 4.5.0-b1: the 4.5.0 stable offered" test "$?" -eq 0
    check "4.5.0-b1: date parsed" test "$(build_date 4.5.0-b1-20261027-1a2b3c4d)" = 20261027
    # b2 after b1: the same number, a newer build date.
    channel=beta
    printf '[%s]' "$(ota_asset 4.5.0-b2-20261108-9a8b7c6d true)" > "$TMP/list.json"
    get_release_info > /dev/null
    check "beta channel on 4.5.0-b1: 4.5.0-b2 offered" test "$?" -eq 0 -a "$Release_FullVersion" = 4.5.0-b2-20261108-9a8b7c6d
    installUI() { echo "4.5.0-b2-20261108-9a8b7c6d"; }
    printf '[%s]' "$(ota_asset 4.5.0-b1-20261027-1a2b3c4d true)" > "$TMP/list.json"
    get_release_info > /dev/null
    check "beta channel on 4.5.0-b2: b1 not offered back" test "$?" -eq 1
    installUI() { echo "4.4.0-beta-20260926-aaaaaaaa"; }
    end

    begin ota_4_5_1_beta_after_the_4_5_0_stable
    # 4.5.1-b1 for the testers, then the beta channel: offered over the 4.5.0
    # stable there, not on the stable channel, and the 4.5.1 stable offered
    # to it later. Also as a build made by hand (no commit hash).
    check "the Makefile's version is 4.6.0" test "$(sed -n 's/^VERSION_BASE=//p' "$ROOT/Makefile")" = 4.6.0
    check "4.5.1 is newer than 4.5.0" test "$(get_version 4.5.1)" -gt "$(get_version 4.5.0)"
    installUI() { echo "4.5.0-20261106-3d9f2add"; }
    channel=beta
    printf '[%s,%s]' "$(ota_asset 4.5.0-20261106-3d9f2add false)" "$(ota_asset 4.5.1-b1-20261116-1a2b3c4d true)" > "$TMP/list.json"
    get_release_info > /dev/null
    check "beta channel: 4.5.1-b1 offered over the 4.5.0 stable" test "$?" -eq 0 -a "$Release_FullVersion" = 4.5.1-b1-20261116-1a2b3c4d
    channel=stable
    ota_asset 4.5.0-20261106-3d9f2add false > "$TMP/latest.json"
    get_release_info > /dev/null
    check "stable channel on 4.5.0: nothing new (the beta is not offered)" test "$?" -eq 1
    installUI() { echo "4.5.1-b1-20261116"; }
    check "4.5.1-b1 made by hand: date parsed" test "$(build_date 4.5.1-b1-20261116)" = 20261116
    ota_asset 4.5.0-20261106-3d9f2add false > "$TMP/latest.json"
    get_release_info > /dev/null
    check "stable channel on 4.5.1-b1: 4.5.0 not offered back" test "$?" -eq 1
    ota_asset 4.5.1-20261201-5e6f7a8b false > "$TMP/latest.json"
    get_release_info > /dev/null
    check "stable channel on 4.5.1-b1: the 4.5.1 stable offered" test "$?" -eq 0
    channel=beta
    printf '[%s]' "$(ota_asset 4.5.1-b2-20261120-9a8b7c6d true)" > "$TMP/list.json"
    get_release_info > /dev/null
    check "beta channel on 4.5.1-b1: 4.5.1-b2 offered" test "$?" -eq 0 -a "$Release_FullVersion" = 4.5.1-b2-20261120-9a8b7c6d
    installUI() { echo "4.5.1-b2-20261119"; }
    printf '[%s]' "$(ota_asset 4.5.1-b1-20261116-1a2b3c4d true)" > "$TMP/list.json"
    get_release_info > /dev/null
    check "beta channel on 4.5.1-b2: b1 not offered back" test "$?" -eq 1
    # 4.5.1-b3 for the testers (their own repository), over the b2
    installUI() { echo "4.5.1-b2-20261120-ec94ce86"; }
    channel=testers
    printf '[%s]' "$(ota_asset 4.5.1-b3-20261121-8d1d5212 true)" > "$TMP/testers.json"
    get_release_info > /dev/null
    check "testers channel on 4.5.1-b2: 4.5.1-b3 offered" test "$?" -eq 0 -a "$Release_FullVersion" = 4.5.1-b3-20261121-8d1d5212
    printf '[%s]' "$(ota_asset 4.5.1-b2-20261120-ec94ce86 true)" > "$TMP/testers.json"
    installUI() { echo "4.5.1-b3-20261121-8d1d5212"; }
    get_release_info > /dev/null
    check "testers channel on 4.5.1-b3: b2 not offered back" test "$?" -eq 1
    # 4.5.1-b4 for the testers, over the b3 (the "alpha" the new testers got)
    installUI() { echo "4.5.1-b3-20261121-95f2577c"; }
    printf '[%s]' "$(ota_asset 4.5.1-b4-20261122-1a2b3c4d true)" > "$TMP/testers.json"
    get_release_info > /dev/null
    check "testers channel on 4.5.1-b3: 4.5.1-b4 offered" test "$?" -eq 0 -a "$Release_FullVersion" = 4.5.1-b4-20261122-1a2b3c4d
    printf '[%s]' "$(ota_asset 4.5.1-b3-20261121-95f2577c true)" > "$TMP/testers.json"
    get_release_info > /dev/null
    check "testers channel on 4.5.1-b3: the same b3 is up to date" test "$?" -eq 1
    installUI() { echo "4.5.1-b4-20261122-1a2b3c4d"; }
    get_release_info > /dev/null
    check "testers channel on 4.5.1-b4: b3 not offered back" test "$?" -eq 1
    # 4.5.1-b5 for the testers, over the b4
    installUI() { echo "4.5.1-b4-20261122-537d70d4"; }
    printf '[%s]' "$(ota_asset 4.5.1-b5-20261125-4d5e6f7a true)" > "$TMP/testers.json"
    get_release_info > /dev/null
    check "testers channel on 4.5.1-b4: 4.5.1-b5 offered" test "$?" -eq 0 -a "$Release_FullVersion" = 4.5.1-b5-20261125-4d5e6f7a
    printf '[%s]' "$(ota_asset 4.5.1-b4-20261122-537d70d4 true)" > "$TMP/testers.json"
    get_release_info > /dev/null
    check "testers channel on 4.5.1-b4: the same b4 is up to date" test "$?" -eq 1
    installUI() { echo "4.5.1-b5-20261125-4d5e6f7a"; }
    get_release_info > /dev/null
    check "testers channel on 4.5.1-b5: b4 not offered back" test "$?" -eq 1
    # 4.5.1-b6 for the testers (the new look), over the b5 they have
    installUI() { echo "4.5.1-b5-20261125-b102b879"; }
    printf '[%s]' "$(ota_asset 4.5.1-b6-20261127-393be556 true)" > "$TMP/testers.json"
    get_release_info > /dev/null
    check "testers channel on 4.5.1-b5: 4.5.1-b6 offered" test "$?" -eq 0 -a "$Release_FullVersion" = 4.5.1-b6-20261127-393be556
    printf '[%s]' "$(ota_asset 4.5.1-b5-20261125-b102b879 true)" > "$TMP/testers.json"
    get_release_info > /dev/null
    check "testers channel on 4.5.1-b5: the same b5 is up to date" test "$?" -eq 1
    installUI() { echo "4.5.1-b6-20261127-393be556"; }
    get_release_info > /dev/null
    check "testers channel on 4.5.1-b6: b5 not offered back" test "$?" -eq 1
    # 4.5.1-b7 for the testers, over the b6 and over the b6 builds made by
    # hand on 28/11 for robcodedev and Amiga500 (a later date, same version)
    installUI() { echo "4.5.1-b6-20261127-d9c698b6"; }
    printf '[%s]' "$(ota_asset 4.5.1-b7-20261128-5a6b7c8d true)" > "$TMP/testers.json"
    get_release_info > /dev/null
    check "testers channel on 4.5.1-b6: 4.5.1-b7 offered" test "$?" -eq 0 -a "$Release_FullVersion" = 4.5.1-b7-20261128-5a6b7c8d
    installUI() { echo "4.5.1-b6-20261128-bdcbd632"; }
    get_release_info > /dev/null
    check "testers channel on a 28/11 b6 build: 4.5.1-b7 offered" test "$?" -eq 0 -a "$Release_FullVersion" = 4.5.1-b7-20261128-5a6b7c8d
    installUI() { echo "4.5.1-b7-20261128-5a6b7c8d"; }
    printf '[%s]' "$(ota_asset 4.5.1-b6-20261127-d9c698b6 true)" > "$TMP/testers.json"
    get_release_info > /dev/null
    check "testers channel on 4.5.1-b7: b6 not offered back" test "$?" -eq 1
    # 4.5.1-b9 for the testers, over the b7 as installed (built without its
    # commit: 4.5.1-b7-20261128) and with it, and not the b7 back
    installUI() { echo "4.5.1-b7-20261128"; }
    printf '[%s]' "$(ota_asset 4.5.1-b9-20261129-296421bd true)" > "$TMP/testers.json"
    get_release_info > /dev/null
    check "testers channel on the b7 as installed: 4.5.1-b9 offered" test "$?" -eq 0 -a "$Release_FullVersion" = 4.5.1-b9-20261129-296421bd
    installUI() { echo "4.5.1-b7-20261128-2052d962"; }
    get_release_info > /dev/null
    check "testers channel on 4.5.1-b7: 4.5.1-b9 offered" test "$?" -eq 0
    installUI() { echo "4.5.1-b9-20261129-296421bd"; }
    printf '[%s]' "$(ota_asset 4.5.1-b9-20261129-296421bd true)" > "$TMP/testers.json"
    get_release_info > /dev/null
    check "testers channel on 4.5.1-b9: itself not offered" test "$?" -eq 1
    printf '[%s]' "$(ota_asset 4.5.1-b7-20261128-2052d962 true)" > "$TMP/testers.json"
    get_release_info > /dev/null
    check "testers channel on 4.5.1-b9: b7 not offered back" test "$?" -eq 1
    # 4.6.0-b1 for the testers, over the b9 (built with its commit)
    printf '[%s]' "$(ota_asset 4.6.0-b1-20261130-1a2b3c4d true)" > "$TMP/testers.json"
    get_release_info > /dev/null
    check "testers channel on 4.5.1-b9: 4.6.0-b1 offered" test "$?" -eq 0 -a "$Release_FullVersion" = 4.6.0-b1-20261130-1a2b3c4d
    # 4.6.0-b2 for the testers, built the same day as the b1 (made by hand,
    # no commit in its version): offered; once installed, not offered again
    installUI() { echo "4.6.0-b1-20261204"; }
    printf '[%s]' "$(ota_asset 4.6.0-b2-20261204-1a2b3c4d true)" > "$TMP/testers.json"
    get_release_info > /dev/null
    check "testers channel on 4.6.0-b1: the b2 of the same day offered" test "$?" -eq 0 -a "$Release_FullVersion" = 4.6.0-b2-20261204-1a2b3c4d
    installUI() { echo "4.6.0-b2-20261204-1a2b3c4d"; }
    get_release_info > /dev/null
    check "testers channel on 4.6.0-b2: itself not offered" test "$?" -eq 1
    # 4.6.0-b3 for the testers over the b2: offered; once installed, not
    # offered again
    printf '[%s]' "$(ota_asset 4.6.0-b3-20261207-1a2b3c4d true)" > "$TMP/testers.json"
    get_release_info > /dev/null
    check "testers channel on 4.6.0-b2: the b3 offered" test "$?" -eq 0 -a "$Release_FullVersion" = 4.6.0-b3-20261207-1a2b3c4d
    installUI() { echo "4.6.0-b3-20261207-1a2b3c4d"; }
    get_release_info > /dev/null
    check "testers channel on 4.6.0-b3: itself not offered" test "$?" -eq 1
    channel=beta
    installUI() { echo "4.5.1-b2-20261119"; }
    ota_asset 4.5.1-20261201-5e6f7a8b false > "$TMP/latest.json"
    channel=stable
    get_release_info > /dev/null
    check "stable channel on 4.5.1-b2: the 4.5.1 stable offered" test "$?" -eq 0
    installUI() { echo "4.4.0-beta-20260926-aaaaaaaa"; }
    end

    begin ota_4_5_0_stable_over_the_4_4_0_stable
    # 4.5.0 follows the 4.4.0 stable directly (no public 4.5.0 beta): both
    # channels offer it to a 4.4.0 device, and it is not offered again.
    channel=stable
    installUI() { echo "4.4.0-20261027-6cbd9b07"; }
    ota_asset 4.5.0-20261106-1a2b3c4d false > "$TMP/latest.json"
    get_release_info > /dev/null
    check "stable channel on 4.4.0: the 4.5.0 stable offered" test "$?" -eq 0 -a "$Release_FullVersion" = 4.5.0-20261106-1a2b3c4d
    channel=beta
    printf '[%s,%s]' "$(ota_asset 4.5.0-20261106-1a2b3c4d false)" "$(ota_asset 4.4.0-20261027-6cbd9b07 false)" > "$TMP/list.json"
    get_release_info > /dev/null
    check "beta channel on 4.4.0: the 4.5.0 stable offered" test "$?" -eq 0 -a "$Release_FullVersion" = 4.5.0-20261106-1a2b3c4d
    installUI() { echo "4.5.0-20261106-1a2b3c4d"; }
    channel=stable
    get_release_info > /dev/null
    check "stable channel on 4.5.0: up to date" test "$?" -eq 1
    installUI() { echo "4.4.0-beta-20260926-aaaaaaaa"; }
    end

    begin ota_4_6_0_stable_after_the_b9
    # The 4.6.0 stable, published on Amiga500/Onion and on the testers'
    # repository: offered to the 4.5.0 stable, to the b9 on the beta channel
    # and to the testers on the b9; not offered again once installed.
    channel=stable
    installUI() { echo "4.5.0-20261106-3d9f2add"; }
    ota_asset 4.6.0-20261213-1a2b3c4d false > "$TMP/latest.json"
    get_release_info > /dev/null
    check "stable channel on 4.5.0: the 4.6.0 stable offered" test "$?" -eq 0 -a "$Release_FullVersion" = 4.6.0-20261213-1a2b3c4d
    channel=beta
    installUI() { echo "4.6.0-b9-20261210-4ba4682d"; }
    printf '[%s,%s]' "$(ota_asset 4.6.0-20261213-1a2b3c4d false)" "$(ota_asset 4.6.0-b9-20261210-4ba4682d true)" > "$TMP/list.json"
    get_release_info > /dev/null
    check "beta channel on 4.6.0-b9: the 4.6.0 stable offered" test "$?" -eq 0 -a "$Release_FullVersion" = 4.6.0-20261213-1a2b3c4d
    channel=testers
    printf '[%s,%s]' "$(ota_asset 4.6.0-20261213-1a2b3c4d false)" "$(ota_asset 4.6.0-b9-20261210-4ba4682d true)" > "$TMP/testers.json"
    get_release_info > /dev/null
    check "testers channel on 4.6.0-b9: the 4.6.0 stable offered" test "$?" -eq 0 -a "$Release_FullVersion" = 4.6.0-20261213-1a2b3c4d
    installUI() { echo "4.6.0-20261213-1a2b3c4d"; }
    get_release_info > /dev/null
    check "testers channel on 4.6.0: itself not offered" test "$?" -eq 1
    channel=beta
    get_release_info > /dev/null
    check "beta channel on 4.6.0: itself not offered" test "$?" -eq 1
    channel=stable
    get_release_info > /dev/null
    check "stable channel on 4.6.0: up to date" test "$?" -eq 1
    installUI() { echo "4.4.0-beta-20260926-aaaaaaaa"; }
    end

    begin ota_finds_redonion_and_onionplus_packages
    # The rename: releases carry RedOnion-v, OnionPlus-v or both.
    ota_release() { # version, then package names
        _v=$1
        shift
        _assets=
        for _n; do
            _assets="$_assets${_assets:+,}{\"name\":\"$_n\",\"browser_download_url\":\"https://x/$_n\",\"size\":1048576,\"created_at\":\"2026-10-20T00:00:00Z\"}"
        done
        printf '{"tag_name":"%s","prerelease":false,"draft":false,"published_at":"2026-10-20T12:00:00Z","body":"","assets":[%s]}' "$_v" "$_assets"
    }
    channel=stable
    v=4.4.0-beta-20261020-abcdef12
    ota_release $v "OnionPlus-v$v.zip" > "$TMP/latest.json"
    get_release_info > /dev/null
    check "OnionPlus only: offered" test "$?" -eq 0 -a "$Release_FullVersion" = "$v"
    ota_release $v "RedOnion-v$v.zip" > "$TMP/latest.json"
    get_release_info > /dev/null
    check "RedOnion only: offered" test "$?" -eq 0 -a "$Release_FullVersion" = "$v"
    ota_release $v "OnionPlus-v$v.zip" "RedOnion-v$v.zip" > "$TMP/latest.json"
    get_release_info > /dev/null
    check "both: RedOnion downloaded ($Release_url)" test "$Release_url" = "https://x/RedOnion-v$v.zip"
    check "both: same version" test "$Release_FullVersion" = "$v"
    ota_release $v "RedOnion-v$v.zip.sha256" "OnionPlus-v$v.zip" > "$TMP/latest.json"
    get_release_info > /dev/null
    check "only a .zip is a package" test "$Release_url" = "https://x/OnionPlus-v$v.zip"
    ota_release $v "Onion-v$v.zip" > "$TMP/latest.json"
    get_release_info > /dev/null 2>&1
    check "another project's package: error" test "$?" -eq 2
    # What updaters before the rename select (contains "OnionPlus-v"): a
    # release with both packages still gives them one.
    ota_release $v "OnionPlus-v$v.zip" "RedOnion-v$v.zip" > "$TMP/latest.json"
    check "old updaters still find OnionPlus-v" test "$(jq '[.assets[]? | select(.name | contains("OnionPlus-v"))] | length' "$TMP/latest.json")" -eq 1
    end
    unset -f curl installUI ota_asset ota_release
else
    skip "ota_update.sh tests (jq not installed)"
fi

# ---- ota_update.sh: the new UI's download (progressUI) ----

begin ota_native_download_on_progressui
OTA="$ROOT/static/build/.tmp_update/script/ota_update.sh"
mkdir -p "$TMP/sys/bin"
# progressUI: records what it is told; RC_UI is its answer (2: stopped)
printf '#!/bin/sh\ncat > "%s/ui_in"\nexit ${RC_UI:-0}\n' "$TMP" > "$TMP/sys/bin/progressUI"
chmod +x "$TMP/sys/bin/progressUI"
ota_dl() { # rc of progressUI -> the download's return code
    rm -f "$TMP/file" "$TMP/ui_in"
    (
        eval "$(extract_fn "$OTA" onion_percent)"
        eval "$(sed -n '/^if \[ -n "\$OTA_NATIVE" \]/,/^fi$/p' "$OTA" | sed -n '/^\tdownload_file() {/,/^\t}/p')"
        sysdir=$TMP/sys
        ui_unbusy() { :; }
        stop_download() { kill "$_dl_pid" 2> /dev/null; }
        curl() { i=0; while [ $i -lt 3 ]; do printf 'xxxx' >> "$TMP/file"; i=$((i + 1)); sleep 1; done; }
        Release_Version=4.5.1; channel=testers
        RC_UI=$1 download_file https://x "$TMP/file" 12
        echo $? > "$TMP/rc"
    )
    cat "$TMP/rc"
}
check "done: curl's result" test "$(ota_dl 0)" -eq 0
check "the title, the steps and closing by itself" sh -c "grep -q '^@@title RedOnion 4.5.1' '$TMP/ui_in' && grep -q '^@@total 100' '$TMP/ui_in' && grep -q '^@@autoclose' '$TMP/ui_in'"
check "percent and MB as the item, three panels" sh -c "grep -q '^@@item [0-9]* [0-9.]* of 0.0 MB' '$TMP/ui_in' && grep -q '^@@panel 3 TIME LEFT|' '$TMP/ui_in'"
check "stopped on the screen: 130 and no partial file" test "$(ota_dl 2)" -eq 130 -a ! -e "$TMP/file"
end

# ---- ota_update.sh: apply_update keeps the installed boot scripts ----

begin ota_apply_keeps_the_boot_scripts
(
    eval "$(extract_fn "$OTA" apply_update)"
    sysdir=$TMP
    Release_Version=4.5.1-b3
    ota_menu() { menu_choice=Yes; }
    clear() { :; }
    umount() { :; }
    press_a() { :; }
    sync() { :; }
    sleep() { :; }
    reboot() { echo reboot > "$TMP/rebooted"; }
    # 7z: what it was asked, one argument per line; it fails, as a cut
    # extraction would
    mkdir -p "$TMP/stub"
    printf '#!/bin/sh\nprintf "%%s\\n" "$@" > "%s/7z_args"\nexit 2\n' "$TMP" > "$TMP/stub/7z"
    chmod +x "$TMP/stub/7z"
    PATH="$TMP/stub:$PATH"
    apply_update > /dev/null 2>&1
) 2> /dev/null
echo $? > "$TMP/rc"
check "7z was run" test -f "$TMP/7z_args"
check "the boot stub updater is not extracted" grep -q '^-x!\.tmp_update/updater$' "$TMP/7z_args"
check "the boot stub runtime.sh is not extracted" grep -q '^-x!\.tmp_update/runtime\.sh$' "$TMP/7z_args"
check "nothing else is left out (installer, trigger)" test "$(grep -c '^-x' "$TMP/7z_args")" -eq 2
check "into the card root" grep -q '^-o/mnt/SDCARD$' "$TMP/7z_args"
check "files on the card are replaced (-aoa, not -aos)" grep -q '^-aoa$' "$TMP/7z_args"
check "a failed extraction: exit 6, no reboot" test "$(cat "$TMP/rc")" = 6 -a ! -e "$TMP/rebooted"
end

# ---- ota_update.sh: get_version ignores the files around it ----

eval "$(grep '^get_version()' "$OTA")"
begin ota_get_version_ignores_files
touch "$TMP/a"
check "letters dropped with a file named a in the directory" test "$(cd "$TMP" && get_version v4.4.0)" = 4004000000
end

# ---- ota_update.sh: the bootstrap runs only a script ----

begin ota_bootstrap_runs_only_a_script
eval "$(extract_fn "$OTA" run_bootstrap)"
GITHUB_REPOSITORY=Amiga500/Onion
curl() { for _u; do :; done; echo "$*" > "$TMP/curl_args"; printf '%s' "$BOOTSTRAP_BODY"; }
BOOTSTRAP_BODY='#!/bin/sh
echo ran > "$BOOTSTRAP_MARK"'
BOOTSTRAP_MARK="$TMP/ran"
export BOOTSTRAP_MARK
run_bootstrap
check "script: run" test -f "$TMP/ran"
check "follows redirects (-L)" grep -q -- ' -L ' "$TMP/curl_args"
check "fails on HTTP errors (-f)" grep -q -- ' -f ' "$TMP/curl_args"
check "read from the OnionPlus branch of the repository" grep -q 'raw.githubusercontent.com/Amiga500/Onion/OnionPlus/' "$TMP/curl_args"
rm -f "$TMP/ran"
BOOTSTRAP_BODY='404: Not Found'
out=$(run_bootstrap 2>&1)
check "error page: not run" test -z "$out"
BOOTSTRAP_BODY=
out=$(run_bootstrap 2>&1)
check "nothing: not run" test -z "$out"
check "release lists read with -L, compressed, with a time limit" test "$(grep -c 'curl -k -s -L --compressed --connect-timeout 15 --max-time 60 https://api.github.com' "$OTA")" -eq 2
unset -f curl run_bootstrap
unset BOOTSTRAP_BODY BOOTSTRAP_MARK
end

# ---- ota_update.sh: Wi-Fi off must not leave the updater hanging ----

eval "$(extract_fn "$OTA" enable_wifi)"

begin ota_wifi_off_does_not_hang
# No network ever comes up: udhcpc keeps retrying, as the real one does.
ui_busy() { echo "$1" >> "$TMP/busy"; }
wait_for_link() { return 0; }
ip() { :; }
sleep() { :; }
insmod() { :; }
ifconfig() { :; }
pkill() { :; }
clear() { :; }
udhcpc() {
    echo "$*" > "$TMP/udhcpc_args"
    while [ -d "$TMP" ] && [ ! -f "$TMP/stop" ]; do command sleep 0.1; done
}
(enable_wifi > /dev/null 2>&1; touch "$TMP/returned") &
n=0
while [ ! -f "$TMP/returned" ] && [ $n -lt 50 ]; do
    command sleep 0.1
    n=$((n + 1))
done
touch "$TMP/stop"
check "enable_wifi returns without a network" test -f "$TMP/returned"
check "udhcpc started on wlan0" grep -q -- '-i wlan0' "$TMP/udhcpc_args"
check "wpa_supplicant called by its full path" \
    grep -q '/mnt/SDCARD/miyoo/app/wpa_supplicant -B' "$OTA"
check "connection check has a timeout" grep -q 'curl -k -sS -I -L -f --connect-timeout [0-9]* --max-time [0-9]' "$OTA"
check "connection check asks for the headers only (#311)" grep -q 'curl -k -sS -I -L -f' "$OTA"
wait
# Each step on the screen: "Checking the Wi-Fi and the connection..." stayed
# up to a minute and a half while Wi-Fi was turned on (beta 6)
check "the steps on the screen: on, connecting, address" test "$(tr '\n' '|' < "$TMP/busy")" = "Wi-Fi is off: turning it on for the update...|Connecting to Wi-Fi (this can take up to a minute)...|Connected to Wi-Fi: getting an address...|"
# Not joined in 50 s (it took up to 60 s, or a driver that never says
# "up"): udhcpc all the same, as before beta 6, so a later join still
# gets an address (review, 4.5.1)
rm -f "$TMP/busy" "$TMP/udhcpc_args"
wait_for_link() { return 1; }
wait_for_ip() { echo waited > "$TMP/waited_ip"; }
enable_wifi > /dev/null 2>&1
wait # udhcpc runs in the background
check "not joined yet: udhcpc all the same" test -e "$TMP/udhcpc_args"
check "and up to 20 s for an address" test -e "$TMP/waited_ip"
check "not joined yet: said on the screen" test "$(tail -n 1 "$TMP/busy")" = "Still connecting to Wi-Fi..."
check "the connection check says it too" grep -q '^	ui_busy "Checking the connection to GitHub..."$' "$OTA"
unset -f ip sleep insmod ifconfig pkill clear udhcpc ui_busy wait_for_link wait_for_ip
end

# ---- ota_update.sh: Wi-Fi turned on by the updater goes off again ----

eval "$(extract_fn "$OTA" restore_wifi)"
eval "$(extract_fn "$OTA" wait_for_ip)"

begin ota_restores_wifi_it_turned_on
pkill() { echo "$*" >> "$TMP/pkill"; }
wifi_setting_on() { return 1; }
wifi_started_here=1
restore_wifi
check "off in Settings: wpa_supplicant stopped" grep -q 'wpa_supplicant' "$TMP/pkill"
check "off in Settings: udhcpc stopped" grep -q 'udhcpc' "$TMP/pkill"
rm -f "$TMP/pkill"
restore_wifi
check "runs once" test ! -e "$TMP/pkill"
wifi_started_here=1
wifi_setting_on() { return 0; }
restore_wifi
check "turned on in Settings meanwhile: left on" test ! -e "$TMP/pkill"
wifi_started_here=0
wifi_setting_on() { return 1; }
restore_wifi
check "already on before the updater: left on" test ! -e "$TMP/pkill"
check "restored on every exit" grep -q "^	trap 'stop_download; restore_wifi; restore_keys' EXIT" "$OTA"
unset -f pkill wifi_setting_on
end

begin ota_waits_for_wifi_on_in_settings
# Wi-Fi up but not connected yet: no second wpa_supplicant, and the
# system's udhcpc is not killed.
# Connected at the third look (ip runs in a subshell: count in a file).
ip() { echo x >> "$TMP/ip_calls"; [ "$(wc -l < "$TMP/ip_calls")" -ge 3 ] && echo "1.0.0.0 via 10.0.0.1 dev wlan0 src 10.0.0.2"; }
sleep() { :; }
clear() { :; }
pkill() { echo "$*" >> "$TMP/pkill"; }
udhcpc() { touch "$TMP/udhcpc"; }
wifi_radio_running() { return 0; }
wifi_started_here=0
enable_wifi > /dev/null 2>&1
check "udhcpc not restarted" test ! -e "$TMP/udhcpc"
check "nothing killed" test ! -e "$TMP/pkill"
check "not marked as turned on here" test "$wifi_started_here" = 0
check "address found" test -n "$IP"
# Wi-Fi off, whatever system.json says: the updater turns it on.
rm -f "$TMP/ip_calls" "$TMP/udhcpc"
wifi_started_here=0
ip() { :; }
wifi_radio_running() { return 1; }
wifi_setting_on() { return 0; }
wait_for_link() { return 0; }
(enable_wifi > /dev/null 2>&1; echo "$wifi_started_here" > "$TMP/started")
check "off but on in system.json: turned on" test -e "$TMP/udhcpc"
check "off but on in system.json: marked as turned on here" test "$(cat "$TMP/started")" = 1
check "decided by the process, not the setting" sh -c "sed -n '/^enable_wifi() {/,/^}/p' \"$OTA\" | grep -q 'wifi_radio_running' && ! sed -n '/^enable_wifi() {/,/^}/p' \"$OTA\" | grep -q 'wifi_setting_on'"
unset -f ip sleep clear pkill udhcpc wifi_setting_on wifi_radio_running wait_for_link
end

begin ota_waits_for_boot_network
eval "$(extract_fn "$OTA" wait_boot_network)"
eval "$(extract_fn "$OTA" network_ready)"
sleep() { echo x >> "$TMP/slept"; }
clear() { :; }
ip() { :; }
wifi_setting_on() { return 1; }
# update_networking.sh still running for three more looks.
pgrep() { echo x >> "$TMP/pgrep"; [ "$(wc -l < "$TMP/pgrep")" -le 3 ]; }
wait_boot_network > /dev/null
check "waits while the start-up runs" test "$(wc -l < "$TMP/slept")" -eq 2
check "then goes on" test "$(wc -l < "$TMP/pgrep")" -eq 4
rm -f "$TMP/slept"
pgrep() { return 1; }
wait_boot_network > /dev/null
check "nothing running: no wait" test ! -e "$TMP/slept"
pgrep() { return 0; }
wait_boot_network > /dev/null
check "gives up after 45 s" test "$(wc -l < "$TMP/slept")" -eq 45
# Connected with Wi-Fi on: no wait for the time sync still running.
rm -f "$TMP/slept"
ip() { echo "1.0.0.0 via 10.0.0.1 dev wlan0 src 10.0.0.2"; }
wifi_setting_on() { return 0; }
wait_boot_network > /dev/null
check "connected, Wi-Fi on: no wait" test ! -e "$TMP/slept"
# Connected with Wi-Fi off: the temporary Wi-Fi of the time sync, waited for.
wifi_setting_on() { return 1; }
wait_boot_network > /dev/null
check "temporary Wi-Fi: waited for" test "$(wc -l < "$TMP/slept")" -eq 45
check "before Wi-Fi is touched" sh -c "sed -n '/^main() {/,/^}/p' \"$OTA\" | grep -A1 '^	wait_boot_network' | grep -q '^	enable_wifi'"
unset -f sleep clear pgrep wait_boot_network network_ready ip wifi_setting_on
end

begin ota_waits_for_wlan0_after_power_on
eval "$(extract_fn "$OTA" wait_for_wlan0)"
# The chip shows up at the fourth look, after the power-on.
wlan0_present() { echo x >> "$TMP/looks"; [ "$(wc -l < "$TMP/looks")" -ge 4 ]; }
sleep() { echo "$1" >> "$TMP/slept"; }
wait_for_wlan0 10
check "waits for wlan0" test $? -eq 0
check "in half-second steps until it appears" test "$(cat "$TMP/slept" | tr '\n' ' ')" = "0.5 0.5 0.5 "
rm -f "$TMP/slept"
wlan0_present() { return 1; }
wait_for_wlan0 10
check "never appears: gives up" test $? -eq 1
check "after 10 s" test "$(wc -l < "$TMP/slept")" -eq 20
check "bring-up waits for wlan0, not a fixed 2 s" sh -c "sed -n '/^enable_wifi() {/,/^}/p' \"$OTA\" | grep -A1 'axp_test wifion' | grep -q 'wait_for_wlan0'"
unset -f wlan0_present sleep wait_for_wlan0
end

begin ota_dhcp_after_link_up
eval "$(extract_fn "$OTA" wait_for_link)"
wlan0_linked() { echo x >> "$TMP/looks"; [ "$(wc -l < "$TMP/looks")" -ge 5 ]; }
sleep() { echo "$1" >> "$TMP/slept"; }
wait_for_link 20
check "waits for the network to be joined" test $? -eq 0 -a "$(wc -l < "$TMP/slept")" -eq 4
rm -f "$TMP/slept"
wlan0_linked() { return 1; }
wait_for_link 20
check "never joined: goes on after 20 s" test $? -eq 1 -a "$(wc -l < "$TMP/slept")" -eq 40
check "udhcpc started once the link is up (or the wait is over)" sh -c "sed -n '/^enable_wifi() {/,/^}/p' \"$OTA\" | grep -A6 'start_wpa_supplicant' | grep -q 'if wait_for_link 50; then'"
unset -f wlan0_linked sleep wait_for_link
end

begin ota_wifi_running_needs_wlan0
eval "$(extract_fn "$OTA" wifi_radio_running)"
pgrep() { echo "$*" > "$TMP/pgrep_args"; return 0; }
wlan0_present() { return 1; }
wifi_radio_running
check "wpa_supplicant listed but no wlan0: Wi-Fi off" test $? -eq 1
wlan0_present() { return 0; }
wifi_radio_running
check "wpa_supplicant and wlan0: Wi-Fi on" test $? -eq 0
check "matched by command line (a killed one has none)" grep -q -- '-f' "$TMP/pgrep_args"
pgrep() { return 1; }
wifi_radio_running
check "no wpa_supplicant: Wi-Fi off" test $? -eq 1
unset -f pgrep wlan0_present wifi_radio_running
end

begin ota_dhcp_started_once_joined
# Wi-Fi off: wpa_supplicant once, then the wait for the link, then udhcpc.
ip() { :; }
sleep() { :; }
clear() { :; }
insmod() { :; }
ifconfig() { :; }
iw() { :; }
pkill() { echo "pkill $*" >> "$TMP/steps"; }
udhcpc() { echo udhcpc >> "$TMP/steps"; }
wifi_radio_running() { return 1; }
wait_for_wlan0() { return 0; }
start_wpa_supplicant() { echo wpa >> "$TMP/steps"; }
wait_for_link() { echo "link $1" >> "$TMP/steps"; }
wait_for_ip() { echo "ip $1" >> "$TMP/steps"; }
enable_wifi > /dev/null 2>&1
# udhcpc runs in the background: its line may come after "ip 20". Poll
# for it (a bare `wait` would also wait for any job left by other tests).
n=0
while ! has_line "$TMP/steps" 'udhcpc' && [ $n -lt 50 ]; do
    command sleep 0.1
    n=$((n + 1))
done
check "wpa_supplicant, up to 50 s for the link, then udhcpc" test "$(grep -v '^udhcpc$' "$TMP/steps" | tr '\n' ' ')" = "pkill -9 wpa_supplicant wpa link 50 pkill -9 udhcpc ip 20 "
check "udhcpc started" has_line "$TMP/steps" 'udhcpc'
unset -f ip sleep clear insmod ifconfig iw pkill udhcpc wifi_radio_running wait_for_wlan0 start_wpa_supplicant wait_for_link wait_for_ip
end

begin ota_channel_cancel_keeps_channel
mkdir -p "$TMP/script" "$TMP/config"
sysdir=$TMP
echo beta > "$TMP/config/ota_channel"
clear() { :; }
for f in channel_choice ota_menu drop_keys quiet_keys; do eval "$(extract_fn "$OTA" $f)"; done
printf '#!/bin/sh\ncat > /dev/null\nexit 1\n' > "$TMP/script/shellect.sh"
chmod +x "$TMP/script/shellect.sh"
(channel_choice; touch "$TMP/went_on") > /dev/null 2>&1
check "B leaves the updater" test ! -e "$TMP/went_on"
check "saved channel kept" test "$(cat "$TMP/config/ota_channel")" = beta
printf '#!/bin/sh\ncat > /dev/null\necho stable\n' > "$TMP/script/shellect.sh"
(channel_choice; touch "$TMP/went_on") > /dev/null 2>&1
check "choice saved" test "$(cat "$TMP/config/ota_channel")" = stable
check "choice goes on" test -e "$TMP/went_on"
ask_leave() { return 0; }
printf '#!/bin/sh\ncat > /dev/null\nexit 2\n' > "$TMP/script/shellect.sh"
rm -f "$TMP/went_on"
(channel_choice; touch "$TMP/went_on") > /dev/null 2>&1
check "MENU, then START: leaves" test ! -e "$TMP/went_on"
ask_leave() { printf '#!/bin/sh\ncat > /dev/null\necho beta\n' > "$TMP/script/shellect.sh"; return 1; }
printf '#!/bin/sh\ncat > /dev/null\nexit 2\n' > "$TMP/script/shellect.sh"
(channel_choice; touch "$TMP/went_on") > /dev/null 2>&1
check "MENU, then A: the menu again" test "$(cat "$TMP/config/ota_channel")" = beta
check "MENU, then A: goes on" test -e "$TMP/went_on"
check "Mini without Wi-Fi is told so" grep -q 'This device has no Wi-Fi' "$OTA"
unset -f clear channel_choice ota_menu drop_keys quiet_keys ask_leave
end

begin ota_channel_menu_starts_on_saved_channel
# The Update channel menu always started on stable, so a tester who pressed
# A at once got stable. It starts on the saved channel (shellect.sh -s).
mkdir -p "$TMP/script" "$TMP/config"
sysdir=$TMP
clear() { :; }
for f in channel_choice ota_menu drop_keys quiet_keys; do eval "$(extract_fn "$OTA" $f)"; done
printf '#!/bin/sh\ncat > /dev/null\nwhile [ $# -gt 0 ]; do [ "$1" = -s ] && echo "$2" > "%s/start"; shift; done\necho stable\n' "$TMP" > "$TMP/script/shellect.sh"
chmod +x "$TMP/script/shellect.sh"
: > "$TMP/config/.otaTesters"
for c in testers:3 beta:2 stable:1 :1 junk:1; do
    channel=${c%%:*}
    (channel_choice) > /dev/null 2>&1
    check "saved \"${c%%:*}\": starts on item ${c##*:}" test "$(cat "$TMP/start")" = "${c##*:}"
done
rm -f "$TMP/config/.otaTesters"
channel=testers
(channel_choice) > /dev/null 2>&1
check "saved testers without .otaTesters: starts on stable" test "$(cat "$TMP/start")" = 1
rm -f "$TMP/start" "$TMP/config/ota_channel"
unset -f clear channel_choice ota_menu drop_keys quiet_keys
# shellect.sh -s itself, in a pseudo terminal: A takes the item it starts on.
if command -v python3 > /dev/null 2>&1; then
    SHL="$ROOT/static/build/.tmp_update/script/shellect.sh"
    pick() { # start, keys...
        _s=$1
        shift
        python3 - "$SHL" "$_s" "$TMP/picked" "$@" << 'EOF'
import os, pty, select, struct, sys, termios, time, fcntl
shl, start, out, keys = sys.argv[1], sys.argv[2], sys.argv[3], sys.argv[4:]
send = {"A": b" ", "UP": b"\x1b[A", "DOWN": b"\x1b[B"}
cmd = "printf 'stable\\nbeta\\ntesters' | sh '%s' -m -s '%s' -t T -b B > '%s'" % (shl, start, out)
pid, fd = pty.fork()
if pid == 0:
    os.execvp("sh", ["sh", "-c", cmd])
fcntl.ioctl(fd, termios.TIOCSWINSZ, struct.pack("HHHH", 29, 53, 0, 0))
def pump(t):
    end = time.time() + t
    while time.time() < end:
        r, _, _ = select.select([fd], [], [], 0.05)
        if r:
            try:
                os.read(fd, 4096)
            except OSError:
                return
pump(1.0)
for k in keys:
    os.write(fd, send[k])
    pump(0.6)
end = time.time() + 5
while time.time() < end:
    done, _ = os.waitpid(pid, os.WNOHANG)
    if done:
        break
    pump(0.1)
else:
    os.kill(pid, 9)
EOF
        cat "$TMP/picked" 2> /dev/null
    }
    check "-s 3, A: testers" test "$(pick 3 A)" = testers
    check "-s 2, A: beta" test "$(pick 2 A)" = beta
    check "-s 1, A: stable" test "$(pick 1 A)" = stable
    check "-s 3, Up, A: beta" test "$(pick 3 UP A)" = beta
    check "-s 2, Down, A: testers" test "$(pick 2 DOWN A)" = testers
    check "-s 2, Up, Up, A: stable" test "$(pick 2 UP UP A)" = stable
    check "-s 9 (past the end): stable" test "$(pick 9 A)" = stable
    check "-s x: stable" test "$(pick x A)" = stable
    unset -f pick
    rm -f "$TMP/picked"
else
    skip "shellect -s in a pseudo terminal (no python3)"
fi
end

if command -v jq > /dev/null; then
    begin ota_github_error_is_not_up_to_date
    # Rate limit (60 requests an hour per address), no answer, or no
    # package: an error, not "Version is up to date".
    eval "$(extract_fn "$OTA" get_release_info)"
    eval "$(extract_fn "$OTA" release_info_error)"
    installUI() { echo "4.4.0-beta-20261010-5a3b4ac9"; }
    for ch in stable beta; do
        channel=$ch
        curl() { echo '{"message":"API rate limit exceeded for 1.2.3.4.","documentation_url":"x"}'; }
        out=$(get_release_info 2>&1)
        check "$ch, rate limit: error" test $? -eq 2
        check "$ch, rate limit: reason shown" sh -c 'echo "$1" | grep -q "API rate limit exceeded"' _ "$out"
        curl() { :; }
        get_release_info > /dev/null 2>&1
        check "$ch, no answer: error" test $? -eq 2
    done
    channel=stable
    curl() { echo '{"message": "Not Found","documentation_url":"x"}'; }
    get_release_info > /dev/null 2>&1
    check "no release: nothing to install" test $? -eq 1
    curl() { echo '{"tag_name":"x","assets":[{"name":"other.zip","size":1}]}'; }
    get_release_info > /dev/null 2>&1
    check "no OnionPlus package: error" test $? -eq 2
    # The boot check keeps the flag when GitHub doesn't answer.
    eval "$(extract_fn "$OTA" main)"
    ip() { echo "1.0.0.0 via 10.0.0.1 dev wlan0 src 10.0.0.2"; }
    sysdir=$TMP
    touch "$TMP/.updateAvailable"
    get_release_info() { return 2; }
    (cmd=check; main) > /dev/null 2>&1
    check "boot check, GitHub error: flag kept" test -e "$TMP/.updateAvailable"
    unset -f curl installUI ip get_release_info main release_info_error
    end
else
    skip "OTA GitHub error tests (jq not installed)"
fi

# ---- runtime.sh: network check skipped while update_networking.sh runs ----

# The flags in a folder of this run's, not the real /tmp: two runs of the
# suite at once took each other's network_changed.
NETTMP=$(mktemp -d)
for f in check_networking run_network_check queue_network_check; do
    eval "$(extract_fn "$RUNTIME" $f | sed "s#/tmp/network_#$NETTMP/network_#g")"
done

net_setup() {
    sysdir=$TMP
    mkdir -p "$sysdir/script/network"
    printf '#!/bin/sh\necho "$1" >> "%s/net_runs"\n' "$TMP" > "$sysdir/script/network/update_networking.sh"
    chmod +x "$sysdir/script/network/update_networking.sh"
    rm -rf $NETTMP/network_changed $NETTMP/network_changed.taken $NETTMP/network_check_queued
}
unset -f sleep # the waiter really waits (an earlier section stubs it)
pgrep() { [ -f "$TMP/running" ]; } # pgrep -f update_networking.sh
log() { :; }
perf_begin() { :; }
perf_end() { :; }
net_runs() { [ -f "$TMP/net_runs" ] && wc -l < "$TMP/net_runs" | tr -d ' ' || echo 0; }

begin network_check_runs_when_idle
net_setup
: > $NETTMP/network_changed
check_networking > /dev/null
check "check ran once" test "$(net_runs)" = 1
check "change consumed" test ! -e $NETTMP/network_changed
end

begin network_check_queued_while_running
net_setup
: > $NETTMP/network_changed
: > "$TMP/running"
check_networking > /dev/null
check_networking > /dev/null # a second state change: still one waiter
check "not run while the other check runs" test "$(net_runs)" = 0
check "one waiter queued" test -d $NETTMP/network_check_queued
rm -f "$TMP/running" # the running check ends
i=0
while [ -d $NETTMP/network_check_queued ] && [ $i -lt 50 ]; do sleep 0.1; i=$((i + 1)); done
sleep 0.3
check "run once after it ended" test "$(net_runs)" = 1
check "change consumed" test ! -e $NETTMP/network_changed
end

begin network_check_taken_once
net_setup
run_network_check
check "nothing pending: no run" test "$(net_runs)" = 0
: > $NETTMP/network_changed
run_network_check
run_network_check
check "a pending change runs once" test "$(net_runs)" = 1
end
unset -f pgrep log perf_begin perf_end net_runs net_setup
rm -rf "$NETTMP"

# ---- update_networking.sh: libpadspblocker pid lookup ----

eval "$(extract_fn "$NETWORK" lowest_pid_named)"
eval "$(extract_fn "$NETWORK" libpadspblocker)"

fake_proc() { # pid name
    mkdir -p "$proc_dir/$1"
    echo "$2" > "$proc_dir/$1/comm"
}

begin libpadspblocker_pid_lookup
proc_dir="$TMP/proc"
fake_proc 905 wpa_supplicant
fake_proc 1203 wpa_supplicant # sorts before 905 as text
fake_proc 812 wpa_supplicant
fake_proc 830 udhcpc
fake_proc 840 udhcpc.script # longer name: not the daemon
fake_proc 850 sh
mkdir -p "$proc_dir/860" # process gone: no comm
grep() { echo "$*" >> "$TMP/greps"; return 1; } # maps checked, no preload
killall() { echo "$*" >> "$TMP/killed"; }
libpadspblocker
check "lowest wpa_supplicant pid" test "$wpa_pid" = 812
check "udhcpc pid, exact name" test "$udhcpc_pid" = 830
check "maps of both checked" test "$(cat "$TMP/greps")" = "-q libpadsp.so /proc/812/maps
-q libpadsp.so /proc/830/maps"
check "nothing killed without the preload" test ! -e "$TMP/killed"
rm -rf "$proc_dir"
mkdir -p "$proc_dir"
fake_proc 812 wpa_supplicant
wpa_pid=x
libpadspblocker
check "no udhcpc: empty pid, nothing done" test -z "$udhcpc_pid" -a ! -e "$TMP/killed"
unset -f grep killall
unset proc_dir
end

# The audio server stopped before a game: the volume and the mute read at
# once, the two daemons as update_networking.sh does.
begin stop_audioserver_level_and_daemons
SAS="$ROOT/static/build/.tmp_update/script/stop_audioserver.sh"
for fn in get_curlevel lowest_pid_named libpadspblocker; do eval "$(extract_fn "$SAS" $fn)"; done
mi_ao=$TMP/mi_ao0
printf 'AoDev x\nLineOut       48000  16bit     stereo   768          0      (-19 ,-19 )  1                  2\nLineOut       0      0       0        48000\n' > "$mi_ao"
check "mute and volume of the first output" test "$(get_curlevel)" = "0 -19"
sas_main() { eval "$(extract_fn "$SAS" main)"; kill_audio_servers() { :; }; libpadspblocker() { :; }; set_snd_level() { echo "$1|$2" > "$TMP/level"; }; main; wait; cat "$TMP/level"; }
check "given back as they were" test "$(sas_main)" = "-19|0"
: > "$mi_ao"
check "nothing read: both empty, as before" test "$(sas_main)" = "|"
proc_dir="$TMP/proc"
fake_proc 905 wpa_supplicant; fake_proc 812 wpa_supplicant; fake_proc 830 udhcpc; fake_proc 700 udhcpc.script
grep() { echo "$*" >> "$TMP/greps"; return 1; }
killall() { echo "$*" >> "$TMP/killed"; }
libpadspblocker
check "the two daemons, by their exact name" test "$(cat "$TMP/greps")" = "-q libpadsp.so /proc/812/maps
-q libpadsp.so /proc/830/maps"
check "not preloaded: left alone" test ! -e "$TMP/killed"
unset -f grep killall get_curlevel lowest_pid_named libpadspblocker sas_main
unset proc_dir mi_ao
end

begin no_pgrep_x_in_shipped_scripts
# The firmware's BusyBox 1.20.2 pgrep -x never matches anything.
check "no pgrep with -x under static/" test -z "$(command grep -rlE '^[^#]*pgrep +-[a-z]*x' "$ROOT/static")"
end

# ---- runtime.sh: temporaries of interrupted saves removed at boot ----

begin boot_removes_interrupted_save_temporaries
# The first command of load_settings, run on a card with leftovers
mkdir -p "$TMP/sd/.tmp_update/config"
touch "$TMP/sd/system.json.tmp.123.1" "$TMP/sd/.tmp_update/config/display.tmp.9.2" "$TMP/sd/system.json" "$TMP/sd/.tmp_update/config/.showRecents"
eval "$(extract_fn "$RUNTIME" clean_temp_saves)"
clean_temp_saves "$TMP/sd"
unset -f clean_temp_saves
check "load_settings removes system.json and config temporaries" test ! -e "$TMP/sd/system.json.tmp.123.1" -a ! -e "$TMP/sd/.tmp_update/config/display.tmp.9.2"
check "and nothing else" test -e "$TMP/sd/system.json" -a -e "$TMP/sd/.tmp_update/config/.showRecents"
check "it is load_settings' first command" sh -c "sed -n '/^load_settings() {/,/^}/p' \"$RUNTIME\" | grep -v '^[[:space:]]*#' | sed -n 2p | grep -q '^    clean_temp_saves /mnt/SDCARD$'"
check "before batmon or keymon can save" sh -c "grep -n '^    init_system\|^    batmon &' \"$RUNTIME\" | head -1 | grep -q init_system"
end

# ---- runtime.sh: detect_device_model ----

MODEL_MM=283
MODEL_MMF=285
MODEL_MMP=354
eval "$(extract_fn "$RUNTIME" detect_device_model)"

stub_axp() { # exit code of `axp 0`
    mkdir -p "$TMP/bin"
    printf '#!/bin/sh\nexit %s\n' "$1" > "$TMP/bin/axp"
    chmod +x "$TMP/bin/axp"
}

probe() { # hall present (1/0), axp exit code
    stub_axp "$2"
    if [ "$1" -eq 1 ]; then
        hall_sensor="$TMP/hallvalue"
        echo 1 > "$hall_sensor"
    else
        hall_sensor="$TMP/missing/hallvalue"
    fi
    _saved_path=$PATH; PATH="$TMP/bin:$PATH"; detect_device_model; _rc=$?; PATH=$_saved_path; rc $_rc
}

begin detect_flip_with_axp
check "hall + axp -> 285" test "$(probe 1 0)" = 285
end

begin detect_flip_when_axp_probe_fails
check "hall, axp fails -> 285 (was 283)" test "$(probe 1 1)" = 285
end

begin detect_plus
check "no hall + axp -> 354" test "$(probe 0 0)" = 354
end

begin detect_mini
check "no hall, no axp -> 283" test "$(probe 0 1)" = 283
end

# ---- game_list_options.sh: network scripts on WiFi devices ----

GLO="$ROOT/static/build/.tmp_update/script/game_list_options.sh"
eval "$(extract_fn "$GLO" device_has_networking)"

begin glo_networking_on_wifi_devices
check "Mini Plus (354) has networking" test "$(device_has_networking 354)" = 1
check "Mini Flip (285) has networking" test "$(device_has_networking 285)" = 1
check "Mini (283) has none" test "$(device_has_networking 283)" = 0
check "unknown model has none" test "$(device_has_networking "")" = 0
end

begin glo_rename_gives_the_keyboard_the_name_as_it_is
# The keyboard was started through eval: "The $100,000 Pyramid" came up as
# "The 00,000 Pyramid", two spaces as one, and a name with `...` or $(...)
# ran it as a command.
mkdir -p "$TMP/bin"
cat > "$TMP/bin/kbinput" << 'EOF'
#!/bin/sh
printf '%s\n' "$2" >> "$(dirname "$0")/../kb_names"
exit 1
EOF
chmod +x "$TMP/bin/kbinput"
(
    eval "$(extract_fn "$GLO" rename_rom)"
    log() { :; }
    cd "$TMP" || exit 1
    sysdir=$TMP
    romext=zip
    for rompath in 'Roms/The $100,000 Pyramid.zip' 'Roms/Two  spaces `touch ran1`.zip' 'Roms/It'"'"'s $(touch ran2).zip'; do
        rename_rom
    done
) > /dev/null 2>&1
check "a name with a dollar" has_line "$TMP/kb_names" 'The $100,000 Pyramid'
check "two spaces and backquotes" has_line "$TMP/kb_names" 'Two  spaces `touch ran1`'
check "an apostrophe and \$(...)" has_line "$TMP/kb_names" 'It'"'"'s $(touch ran2)'
check "nothing in the name was run" sh -c "! ls '$TMP'/ran* > /dev/null 2>&1"
end

# ---- romscripts: Scraper.sh hands control back to the game list ----

SCRAPER="$ROOT/static/build/App/romscripts/Scraper.sh"

begin scraper_returns_to_game_list
check "last command is exit 1 (0 makes GLO start the game)" \
    test "$(grep -v '^[[:space:]]*$' "$SCRAPER" | tail -n 1)" = "exit 1"
end

begin glo_maintenance_scripts_return_to_the_list
# Repair favorites, Sort favorites (A-Z, by system) and Clean recents ended
# with the tools command, status 0, which GLO takes as "start the game": the
# selected game launched, and since GLO had already taken it out of Recents,
# the GameSwitcher showed its picture under the previous game's title.
mkdir -p "$TMP/bin"
printf '#!/bin/sh\necho "$*" >> "%s/tools.log"\nexit 0\n' "$TMP" > "$TMP/bin/tools"
chmod +x "$TMP/bin/tools"
for script in favorites/favfix.sh:favfix favorites/favsort.sh:favsort \
    favorites/favsort2.sh:favsort2 "recents/clean_recents.sh:recents --clean_all"; do
    file="$ROOT/static/build/App/romscripts/${script%%:*}"
    args=${script#*:}
    rm -f "$TMP/tools.log"
    PATH="$TMP/bin:$PATH" sh "$file" > /dev/null 2>&1
    status=$?
    check "${script%%:*}: back to the list (status 1, was 0)" test "$status" -eq 1
    check "${script%%:*}: still runs tools $args" test "$(cat "$TMP/tools.log" 2> /dev/null)" = "$args"
done
# The import and rename scripts of the Ports and ScummVM packages too, and
# Set time of the Clock app (issue #334: B in the clock started the game).
for file in "$ROOT/static/packages/Emu/Ports Collection/Emu/PORTS/romscripts/Import games (Ports).sh" \
    "$ROOT/static/packages/App/Clock (Set emulated time)/App/romscripts/Set time.sh" \
    "$ROOT/static/packages/Emu/SCUMM (ScummVM)/Emu/SCUMMVM/romscripts/Import games (ScummVM).sh" \
    "$ROOT/static/packages/Emu/SCUMM (ScummVM)/Emu/SCUMMVM/romscripts/Change names (ScummVM).sh" \
    "$ROOT/static/packages/RApp/SCUMM (ScummVM standalone)/RApp/scummvm/scripts/romscripts/Import games (ScummVM).sh" \
    "$ROOT/static/packages/RApp/SCUMM (ScummVM standalone)/RApp/scummvm/scripts/romscripts/Change names (ScummVM).sh"; do
    check "${file##*/}: ends with exit 1" test "$(grep -v '^[[:space:]]*$' "$file" | tail -n 1)" = "exit 1"
done
end

begin glo_script_that_starts_the_game_keeps_recents
# GLO takes the selected game out of Recents when it opens. A script that
# returns 0 starts that game (Netplay): the entry goes back, as
# Reset game does, so the GameSwitcher title matches the game. A script that
# returns 1 leaves it out; one that wrote another command (Random game)
# handles its own entry.
glo_run() { # script body
    (
        eval "$(extract_fn "$GLO" run_script)"
        eval "$(extract_fn "$GLO" add_game_to_recent_list)"
        log() { :; }
        sysdir=$TMP/sys emupath=$TMP rompath=$TMP/rom.gb
        currentrecentlist=$TMP/recent.json recentlist_temp=$TMP/recent.tmp
        firstrecententry='{"label":"Mario"}'
        printf '{"label":"Zelda"}\n' > "$currentrecentlist"
        mkdir -p "$TMP/sys"
        echo 'launch mario' > "$TMP/sys/cmd_to_run.sh"
        printf '#!/bin/sh\n%s\n' "$1" > "$TMP/script.sh"
        run_script "$TMP/script.sh"
    )
}
glo_run 'exit 0'
check "status 0 is passed on (start the game)" test $? -eq 0
check "and the game is first in Recents again" test "$(head -n 1 "$TMP/recent.json")" = '{"label":"Mario"}'
glo_run 'exit 1'
check "status 1 is passed on (back to the list)" test $? -eq 1
check "and Recents is left as it was" test "$(cat "$TMP/recent.json")" = '{"label":"Zelda"}'
glo_run 'echo "launch random" > "$(dirname "$0")/sys/cmd_to_run.sh"; exit 0'
check "another game chosen: started" test $? -eq 0
check "and its entry is the script's business" test "$(cat "$TMP/recent.json")" = '{"label":"Zelda"}'
unset -f glo_run
end

begin system_default_core
# GLO > Game core > "All <system> games" makes a core the default of every
# game of that system (asked on Reddit: mGBA for all GBA games). It is kept
# in .tmp_update/config/system_cores, which updates leave alone (they
# reinstall Emu/<system>/launch.sh), and a core set for one game still wins.
for fn in system_core_file system_default_core; do
    check "runtime.sh and GLO share $fn" test "$(extract_fn "$GLO" $fn)" = "$(extract_fn "$RUNTIME" $fn)"
done
sysdir_saved=${sysdir-}
    eval "$(extract_fn "$GLO" system_core_file)"
    eval "$(extract_fn "$GLO" system_default_core)"
    eval "$(extract_fn "$GLO" set_system_default_core)"
    sysdir=$TMP/sys
    check "the file is named after the emulator folder" \
        test "$(system_core_file /mnt/SDCARD/Emu/GBA)" = "$TMP/sys/config/system_cores/Emu-GBA"
    check "a trailing slash is the same folder" \
        test "$(system_core_file /mnt/SDCARD/Emu/GBA/)" = "$TMP/sys/config/system_cores/Emu-GBA"
    check "no file: no system core" test -z "$(system_default_core /mnt/SDCARD/Emu/GBA)"
    set_system_default_core /mnt/SDCARD/Emu/GBA mgba_libretro gpsp_libretro
    check "All games: the core is saved" test "$(system_default_core /mnt/SDCARD/Emu/GBA)" = mgba_libretro
    check "other systems are not touched" test -z "$(system_default_core /mnt/SDCARD/Emu/GB)"
    set_system_default_core /mnt/SDCARD/Emu/GBA gpsp_libretro gpsp_libretro
    check "back to the launcher's core: the file goes" test ! -e "$TMP/sys/config/system_cores/Emu-GBA"
check "change_core asks for the scope and saves All games" sh -c \
    "sed -n '/^change_core() {/,/^}/p' '$GLO' | grep -q 'Only this game' && sed -n '/^change_core() {/,/^}/p' '$GLO' | grep -q 'set_system_default_core \"\$emupath\" \"\$new_core\" \"\$launcher_core\"'"

# GLO shows the system core as the default (get_core_info uses ash's "==":
# only default_core and launcher_core are checked under this shell)
    eval "$(extract_fn "$GLO" get_core_info)"
    eval "$(extract_fn "$GLO" get_info_value)"
    eval "$(extract_fn "$GLO" launcher_default_core)"
    eval "$(extract_fn "$GLO" system_core_file)"
    eval "$(extract_fn "$GLO" system_default_core)"
    log() { :; }
    sysdir=$TMP/sys radir=$TMP/ra emupath=/mnt/SDCARD/Emu/GBA romext=gba
    rompath=$TMP/Roms/GBA/Game.gba launch_path=$TMP/launch.sh
    mkdir -p "$TMP/ra/cores" "$TMP/Roms/GBA" "$TMP/sys/config/system_cores"
    : > "$TMP/ra/cores/mgba_libretro.so"
    echo 'default_core=gpsp' > "$launch_path"
    get_core_info
    check "no system core: the launcher's" test "$default_core" = gpsp_libretro
    echo mgba_libretro > "$TMP/sys/config/system_cores/Emu-GBA"
    get_core_info
    check "system core: the default" test "$default_core:$launcher_core" = mgba_libretro:gpsp_libretro
    rm -f "$TMP/ra/cores/mgba_libretro.so"
    get_core_info
    check "system core not installed: the launcher's" test "$default_core" = gpsp_libretro

# runtime.sh starts the game with it
    eval "$(extract_fn "$RUNTIME" override_game_core)"
    eval "$(extract_fn "$RUNTIME" launcher_emu_dir)"
    eval "$(extract_fn "$RUNTIME" system_core_file)"
    eval "$(extract_fn "$RUNTIME" system_default_core)"
    eval "$(extract_fn "$RUNTIME" get_info_value)" 2> /dev/null
    get_info_value() { echo "$1" | grep "$2\b" | awk '{split($0,a,/\s*=\s*/); print a[2]}' | tr -d '"'; }
    log() { :; }
    sysdir=$TMP/sys2 miyoodir=/mnt/SDCARD/miyoo rompath=/mnt/SDCARD/Roms/GBA/Game.gba
    mkdir -p "$TMP/sys2/config/system_cores" "$TMP/rapp"
    check "launcher folder of launch.sh" test "$(launcher_emu_dir /mnt/SDCARD/Emu/GBA/launch.sh)" = /mnt/SDCARD/Emu/GBA
    check "launcher folder of a proxy" test "$(launcher_emu_dir /mnt/SDCARD/Emu/GBA/../../.tmp_update/proxy.sh)" = /mnt/SDCARD/Emu/GBA
    echo mgba_libretro > "$TMP/sys2/config/system_cores/Emu-GBA"
    : > "$TMP/launch.sh"
    # the core must exist under /mnt/SDCARD/RetroArch: fake it with a missing one
    override_game_core "$TMP/none.cfg" /mnt/SDCARD/Emu/GBA/launch.sh
    check "core file missing on this PC: falls back, no command written" test ! -e "$TMP/sys2/cmd_to_run.sh"
    check "it looked for the system core" sh -c "sed -n '/^override_game_core() {/,/^}/p' '$RUNTIME' | grep -q 'system_default_core \"\$(launcher_emu_dir \"\$launch_path\")\"'"
    check "a game's own core is read first" sh -c "sed -n '/^override_game_core() {/,/^}/p' '$RUNTIME' | awk '/get_info_value \"\\\$romcfg\" core/{a=NR} /system_default_core/{b=NR} END{exit !(a && b && a < b)}'"
sysdir=$sysdir_saved
unset -f get_core_info get_info_value system_core_file system_default_core set_system_default_core override_game_core launcher_emu_dir log
end

begin m3u_gen_lists_only_discs_and_bracketed_titles
# #310: the extension filter was a character class ("*[cue|gdi|...]"), so
# "(Disc 1).png" box art was taken for discs, and a title with [ ] (such as
# "[T-En]") was a glob class too: its discs were never moved or listed.
M3U="$ROOT/static/build/.tmp_update/script/m3u_gen.sh"
m3u_run() { # mode (-sd / -md)
    M3U_ROMS_ROOT="$TMP/Roms" M3U_CUE_GEN=true sh "$M3U" "$1" > /dev/null 2>&1
}
mkdir -p "$TMP/Roms/PS"
cd "$TMP/Roms/PS"
: > "Example (Disc 1).chd"; : > "Example (Disc 2).chd"
: > "Picture (Disc 1).png"; : > "Picture (Disc 2).png"
: > "Example [T-En] (Disc 1).chd"; : > "Example [T-En] (Disc 2).chd"
: > "Other (Disc 1) (Rev 1).cue"; : > "Other (Disc 1) (Rev 1).bin"
: > "Other (Disc 2) (Rev 1).cue"; : > "Other (Disc 2) (Rev 1).bin"
# discs in several tracks, and another game with the same first letters
for d in 1 2; do
    : > "Tracks (Disc $d).cue"; : > "Tracks (Disc $d) (Track 1).bin"; : > "Tracks (Disc $d) (Track 02).bin"
    : > "Trackser (Disc $d) (Track 1).bin"
    : > "Songs (Disc $d) (Rev 1).cue"; : > "Songs (Disc $d) (Rev 1) (Track 1).bin"
done
cd "$ROOT"
m3u_run -sd
P=$TMP/Roms/PS
check "plain title: two discs listed" test "$(cat "$P/Example.m3u" 2> /dev/null)" = "$(printf '.multi-disc/Example (Disc 1).chd\n.multi-disc/Example (Disc 2).chd')"
check "pictures are not discs: no playlist" test ! -e "$P/Picture.m3u"
check "and they stay where they are" test -f "$P/Picture (Disc 1).png" -a -f "$P/Picture (Disc 2).png"
check "bracketed title: discs moved" test -f "$P/.multi-disc/Example [T-En] (Disc 1).chd" -a -f "$P/.multi-disc/Example [T-En] (Disc 2).chd"
check "bracketed title: both listed" test "$(cat "$P/Example [T-En].m3u" 2> /dev/null)" = "$(printf '.multi-disc/Example [T-En] (Disc 1).chd\n.multi-disc/Example [T-En] (Disc 2).chd')"
check "type 2: the .cue files listed, not the .bin" test "$(cat "$P/Other (Rev 1).m3u" 2> /dev/null)" = "$(printf '.multi-disc/Other (Disc 1) (Rev 1).cue\n.multi-disc/Other (Disc 2) (Rev 1).cue')"
check "and the .bin moved with them" test -f "$P/.multi-disc/Other (Disc 2) (Rev 1).bin"
check "the tracks go with their .cue" test "$(ls "$P/.multi-disc" | grep -c '^Tracks.*Track.*bin$')$(ls "$P/.multi-disc" | grep -c '^Songs.*Track.*bin$')" = 42
check "the playlist lists the .cue files alone" test "$(cat "$P/Tracks.m3u" 2> /dev/null)" = "$(printf '.multi-disc/Tracks (Disc 1).cue\n.multi-disc/Tracks (Disc 2).cue')"
check "another game's tracks stay" test -f "$P/Trackser (Disc 1) (Track 1).bin" -a -f "$P/Trackser (Disc 2) (Track 1).bin"
# One folder per game (-md)
rm -rf "$TMP/Roms"; mkdir -p "$TMP/Roms/PS"
: > "$TMP/Roms/PS/Game [!] (Disc 1).chd"; : > "$TMP/Roms/PS/Game [!] (Disc 2).chd"
m3u_run -md
check "-md: bracketed title in its own folder" test "$(cat "$TMP/Roms/PS/Game [!].m3u" 2> /dev/null)" = "$(printf '.Game [!]/Game [!] (Disc 1).chd\n.Game [!]/Game [!] (Disc 2).chd')"
# Type 3, "(Disc 1 of 2)": the playlist name has no space at the end...
rm -rf "$TMP/Roms"; mkdir -p "$TMP/Roms/SEGACD"
: > "$TMP/Roms/SEGACD/Lunar (Disc 1 of 2).iso"; : > "$TMP/Roms/SEGACD/Lunar (Disc 2 of 2).iso"
m3u_run -sd
check "type 3: playlist named without the space" test "$(cat "$TMP/Roms/SEGACD/Lunar.m3u" 2> /dev/null)" = "$(printf '.multi-disc/Lunar (Disc 1 of 2).iso\n.multi-disc/Lunar (Disc 2 of 2).iso')"
check "and no \"Lunar .m3u\"" test ! -e "$TMP/Roms/SEGACD/Lunar .m3u"
# ...but one made before keeps its name (its saves follow it)
rm -rf "$TMP/Roms"; mkdir -p "$TMP/Roms/SEGACD"
: > "$TMP/Roms/SEGACD/Lunar (Disc 1 of 2).iso"; : > "$TMP/Roms/SEGACD/Lunar (Disc 2 of 2).iso"
: > "$TMP/Roms/SEGACD/Lunar .m3u"
m3u_run -sd
check "type 3: an old \"Lunar .m3u\" is kept and filled" test -s "$TMP/Roms/SEGACD/Lunar .m3u"
check "and no second playlist" test ! -e "$TMP/Roms/SEGACD/Lunar.m3u"
unset -f m3u_run
end

begin press_menu_to_kill_spares_glo
# pressMenu2Kill runs "pkill -9 -f PATTERN": a literal pattern must not
# also match the GLO script that launched it.
bad=""
for f in $(grep -rl "pressMenu2Kill" "$ROOT/static" --include=*.sh); do
    for pat in $(sed -n 's/^[[:space:]]*pressMenu2Kill \([^ $&]*\) &.*/\1/p' "$f"); do
        if echo "/bin/sh ./script/game_list_options.sh" | grep -q -- "$pat"; then
            bad="$bad ${f#$ROOT/}:$pat"
        fi
    done
done
check "no pattern matches game_list_options.sh:$bad" test -z "$bad"
end

# ---- game_list_options.sh: a filter dropped with the rom list cache ----

eval "$(extract_fn "$GLO" filter_is_applied)"

glo_filter_env() { # rows in the cache matching '~Filter: %' (none: no cache)
    emupath=$TMP/Emu/GBA
    romroot=$emupath/../../Roms/GBA
    mkdir -p "$emupath" "$TMP/Roms/GBA"
    echo zelda > "$emupath/active_filter"
    rm -f "$TMP/Roms/GBA/GBA_cache6.db"
    if [ -n "$1" ]; then
        echo "$1" > "$TMP/Roms/GBA/GBA_cache6.db"
    fi
}
sqlite3() { # db, query: the db file holds the count the query would return
    case "$2" in
        *'FROM "GBA_roms" WHERE disp LIKE '"'~Filter: %'"*) ;;
        *) return 1 ;;
    esac
    [ "$(cat "$1")" = error ] && return 1
    cat "$1"
}

begin glo_hide_game_and_bring_it_back
# Hide game moves the game, with the tracks of a .cue, into
# <folder>/.hidden/<rom name>/ (dot names are not listed); Hidden games puts
# exactly those files back. The rom list cache is dropped both times.
for fn in glo_game_files count_hidden_games drop_from_recents drop_rom_list_cache hide_game show_hidden_games unhide_game; do
    eval "$(extract_fn "$GLO" $fn)"
done
log() { :; }
infoPanel() { echo "$*" >> "$TMP/info"; }
R="$TMP/Roms/PS"
mkdir -p "$R" "$TMP/bin"
printf '#!/bin/sh\nexit $(cat "%s/answer")\n' "$TMP" > "$TMP/bin/prompt"
chmod +x "$TMP/bin/prompt"
: > "$R/PS_cache6.db"
printf 'FILE "Game (Track 1).bin" BINARY\r\nFILE "Game (Track 2).bin" BINARY\r\n' > "$R/Game.cue"
: > "$R/Game (Track 1).bin"; : > "$R/Game (Track 2).bin"; : > "$R/Game 2.cue"; : > "$R/Other.chd"
romroot="$R"
recentlist="$TMP/recentlist.json"; recentlist_hidden="$TMP/recentlist-hidden.json"; recentlist_temp="$TMP/recent.tmp"
printf '{"label":"Other","rompath":"%s/Other.chd","type":5}\n{"label":"Game 2","rompath":"%s/Game 2.cue","type":5}\n' "$R" "$R" > "$recentlist"
printf '{"label":"Other","rompath": "%s/Other.chd","type":5}\n' "$(cd "$R" && pwd -P)" > "$recentlist_hidden"
cd "$TMP"
rompath="$R/Game.cue"
echo 1 > "$TMP/answer"
( hide_game ); rc=$?
check "cancel: nothing moves" test -f "$R/Game.cue" -a ! -d "$R/.hidden"
check "cancel: back to the list" test $rc -eq 1
echo 0 > "$TMP/answer"
( hide_game )
check "the cue and its tracks are hidden" test -f "$R/.hidden/Game/Game.cue" -a -f "$R/.hidden/Game/Game (Track 1).bin" -a -f "$R/.hidden/Game/Game (Track 2).bin"
check "nothing of them stays in the list" test ! -e "$R/Game.cue" -a ! -e "$R/Game (Track 1).bin"
check "another game with a longer name stays" test -f "$R/Game 2.cue"
check "the list cache is dropped" test ! -e "$R/PS_cache6.db"
check "one hidden game" test "$(count_hidden_games "$R/.hidden")" -eq 1
rompath="$R/Other.chd"
( hide_game )
check "a single-file game is hidden" test -f "$R/.hidden/Other/Other.chd"
check "it leaves Recents" sh -c '! grep -q "Other.chd" "$1"' _ "$recentlist"
check "and the other entries stay" grep -q 'Game 2.cue' "$recentlist"
check "also from the hidden Recents (resolved path, spaces)" sh -c '! grep -q "Other.chd" "$1"' _ "$recentlist_hidden"
check "two hidden games" test "$(count_hidden_games "$R/.hidden")" -eq 2
: > "$R/PS_cache6.db"
rompath="$R/Game 2.cue"
echo 0 > "$TMP/answer"   # the first in the list: Game
( show_hidden_games )
check "Game is back with its tracks" test -f "$R/Game.cue" -a -f "$R/Game (Track 2).bin"
check "its hidden folder is gone" test ! -d "$R/.hidden/Game"
check "the other stays hidden" test -f "$R/.hidden/Other/Other.chd"
check "the list cache is dropped again" test ! -e "$R/PS_cache6.db"
echo 0 > "$TMP/answer"
( show_hidden_games )
check "the last one back removes .hidden" test -f "$R/Other.chd" -a ! -d "$R/.hidden"
echo 0 > "$TMP/answer"
( show_hidden_games ); rc=$?
check "no hidden game: back to the list" test $rc -eq 1
# A name already taken is not overwritten
rompath="$R/Other.chd"; ( hide_game ); : > "$R/Other.chd"
( show_hidden_games )
check "taken name: the hidden copy stays" test -f "$R/.hidden/Other/Other.chd"
check "and it says why" grep -q "already in the list folder" "$TMP/info"
cd "$ROOT"
unset -f glo_game_files count_hidden_games drop_from_recents drop_rom_list_cache hide_game show_hidden_games unhide_game log infoPanel
check "offered in Games and Expert" sh -c "grep -q 'add_menu_option hide_game \"Hide game\"' '$GLO' && grep -q 'add_menu_option show_hidden_games' '$GLO'"
end

begin miyoogamelist_lists_hidden_games_at_their_place
# A list made while a game was hidden (GLO Hide game, .hidden/<name>/) left
# it out, so it never showed again once back: it is listed at its usual
# path, which MainUI skips while the file is not there.
GEN="$ROOT/static/build/.tmp_update/script/miyoogamelist_gen.sh"
mkdir -p "$TMP/Emu/GBA" "$TMP/Roms/GBA/.hidden/Zelda" "$TMP/Roms/GBA/.hidden/Dup"
printf '{\n\t"label": "GBA",\n\t"rompath": "../../Roms/GBA",\n\t"imgpath": "../../Roms/GBA/Imgs",\n\t"extlist": "gba|zip"\n}\n' > "$TMP/Emu/GBA/config.json"
: > "$TMP/Roms/GBA/Mario (USA).gba"
: > "$TMP/Roms/GBA/.hidden/Zelda/Zelda (USA).gba"; : > "$TMP/Roms/GBA/.hidden/Zelda/readme.txt"
: > "$TMP/Roms/GBA/.hidden/Dup/Mario (USA).gba"
(cd "$TMP" && MIYOOGAMELIST_EMU_DIR="$TMP/Emu" sh "$GEN" > /dev/null 2>&1)
X="$TMP/Roms/GBA/miyoogamelist.xml"
check "the visible game is listed" grep -q '<path>./Mario (USA).gba</path>' "$X"
check "the hidden one too, at its usual path" grep -q '<path>./Zelda (USA).gba</path>' "$X"
check "not with its hidden path" sh -c '! grep -q "\.hidden" "$1"' _ "$X"
check "a hidden copy of a visible game is not listed twice" test "$(grep -c 'Mario (USA).gba' "$X")" -eq 1
check "non-game files are left out" sh -c '! grep -q readme "$1"' _ "$X"
end

begin glo_filter_dropped_with_cache
glo_filter_env 1
check "filter row in the cache: applied" filter_is_applied
glo_filter_env 0
check "cache rebuilt without the filter row: not applied" test "$(filter_is_applied && echo yes)" = ""
glo_filter_env ""
check "no cache at all: not applied" test "$(filter_is_applied && echo yes)" = ""
glo_filter_env error
check "sqlite3 error: filter kept" filter_is_applied
romroot=""
check "unknown rom folder: filter kept" filter_is_applied
check "no Refresh list entry: the Select menu has Refresh roms" \
    test -z "$(grep -n 'add_menu_option refresh_roms\|^refresh_roms()' "$GLO")"
unset -f sqlite3
end

begin glo_filter_can_be_hidden
# Tweaks > Game lists > List menus > GLO > "Filter list" Off writes
# config/.hideGloFilter: no Filter list, no Current filter, but Clear filter
# while a filter is set.
eval "$(extract_fn "$GLO" glo_shown)"
eval "$(extract_fn "$GLO" add_filter_options)"
log() { :; }
add_menu_option() { echo "$1" >> "$TMP/menu"; }
filter_is_applied() { return 0; }
sysdir="$TMP/sys"; mkdir -p "$sysdir/config"
emupath="$TMP/Emu/GBA"; mkdir -p "$emupath"
menu() { rm -f "$TMP/menu"; add_filter_options; tr '\n' ' ' < "$TMP/menu" 2> /dev/null; }
check "shown, no filter: Filter list" test "$(menu)" = "filter_roms "
echo zelda > "$emupath/active_filter"
check "shown, a filter: Clear filter and Current filter" test "$(menu)" = "clear_filter filter_roms "
: > "$sysdir/config/.hideGloFilter"
check "hidden, a filter: only Clear filter" test "$(menu)" = "clear_filter "
rm -f "$emupath/active_filter"
check "hidden, no filter: nothing" test -z "$(menu)"
check "Tweaks writes the same flag" grep -q '{"Filter list", "Filter", false,' "$ROOT/src/tweaks/main_menu.h"
check "Tweaks names the flags .hideGlo<name>" grep -qF '"%s/.hideGlo%s"' "$ROOT/src/tweaks/main_menu.h"
unset -f filter_is_applied add_menu_option menu
end

begin glo_entries_can_be_hidden
# List menus > GLO > "Reset game/Game manual/Game core/Hide game/Netplay/
# Scraper" Off: the entry is left out of GLO.
eval "$(extract_fn "$GLO" glo_shown)"
sysdir="$TMP/sys"; mkdir -p "$sysdir/config"
check "no flag: shown" glo_shown Reset
: > "$sysdir/config/.hideGloReset"
if glo_shown Reset; then r=shown; else r=hidden; fi
check "flag: hidden" test "$r" = hidden
for name in Reset Manual Core Hide; do
    check "the menu checks $name" grep -q "glo_shown $name" "$GLO"
done
check "Game core and Restore default core go together" test "$(grep -c 'glo_shown Core' "$GLO")" -eq 2
check "an empty GLO says where the entries went" grep -qF 'add_menu_option : "Nothing to show"' "$GLO"
check "Hidden games is not behind a flag" sh -c "grep 'show_hidden_games \"Hidden games' '$GLO' | grep -vq glo_shown"

# Scripts: Netplay and Scraper are skipped while hidden, others stay.
eval "$(extract_fn "$GLO" script_metadata)"
eval "$(extract_fn "$GLO" expand_script_label)"
eval "$(extract_fn "$GLO" add_script_files)"
_glo_sep=$(printf '\037')
log() { :; }
add_menu_option() { echo "$2" >> "$TMP/menu"; }
has_networking=1
emulabel=GBA
sd="$TMP/romscripts"; mkdir -p "$sd"
for n in Netplay Scraper Other; do
    printf 'scriptlabel="%s"\nrequire_networking=0\n' "$n" > "$sd/$n.sh"
done
scripts() { rm -f "$TMP/menu"; add_script_files "$sd"; tr '\n' ' ' < "$TMP/menu" 2> /dev/null; }
check "all shown" test "$(scripts)" = "Netplay Other Scraper "
: > "$sysdir/config/.hideGloNetplay"
check "Netplay hidden" test "$(scripts)" = "Other Scraper "
: > "$sysdir/config/.hideGloScraper"
check "Scraper hidden too" test "$(scripts)" = "Other "
unset -f add_menu_option scripts
end

begin log_line_runs_one_program_at_most
# The log's helper: a line on the screen and in the file, as before; the time
# read once by a script that writes many lines before it shows its menu.
sysdir="$TMP/sys"; mkdir -p "$sysdir/config" "$sysdir/logs" "$TMP/bin"
logfile=demo
. "$ROOT/static/build/.tmp_update/script/log.sh"
date() { echo x >> "$TMP/dates"; echo "2026-12-22 10:20:30"; }
tee() { echo x >> "$TMP/tees"; command tee "$@"; }
log "off" > "$TMP/out"
check "log off: nothing written, no program" test ! -s "$TMP/out" -a ! -e "$sysdir/logs/demo.log" -a ! -e "$TMP/dates"
: > "$sysdir/config/.logging"
log "one  \ttwo" three > "$TMP/out"
printf '(demo) 2026-12-22 10:20:30: one \ttwo three\n' > "$TMP/want"
check "the line on the screen" cmp -s "$TMP/out" "$TMP/want"
check "the same in the file" cmp -s "$sysdir/logs/demo.log" "$TMP/want"
check "one date, no tee" test "$(wc -l < "$TMP/dates")" -eq 1 -a ! -e "$TMP/tees"
log_time="2026-12-22 11:00:00"
log again > /dev/null; log again > /dev/null
check "log_time set: no date" test "$(wc -l < "$TMP/dates")" -eq 1
check "its time in the lines, added to the others" test "$(grep -c '^(demo) 2026-12-22 11:00:00: again$' "$sysdir/logs/demo.log")" -eq 2 -a "$(wc -l < "$sysdir/logs/demo.log")" -eq 3
check "the game menu reads it once, until the menu has closed" sh -c "awk '/log_time=\\$\(date/ { a = NR } /^    show_prompt\$/ { p = NR } /^    log_time=\$/ { z = NR } END { exit !(a && p > a && z > p) }' '$GLO'"
unset -f date tee log
unset log_time logfile program
end

begin glo_scripts_read_together_as_one_by_one
eval "$(extract_fn "$GLO" script_metadata)"
eval "$(extract_fn "$GLO" read_scripts_metadata)"
_glo_sep=$(printf '\037')
_glo_nl='
'
mkdir -p "$TMP/a b" "$TMP/none"
cp "$ROOT"/static/build/App/romscripts/*.sh "$ROOT"/static/build/App/romscripts/*/*.sh "$TMP/a b/"
find "$ROOT/static/packages" -path '*romscripts*' -name '*.sh' -exec cp {} "$TMP/a b/" \;
printf 'scriptlabel="Dos %%LIST%%"\r\nscriptinfo="a\\nb = c"\r\nrequire_networking=1\r\n' > "$TMP/a b/dos.sh"
printf '#!/bin/sh\necho nothing\n' > "$TMP/a b/plain=1.sh"
: > "$TMP/a b/empty.sh"
read_scripts_metadata "$TMP/none" "$TMP/a b" "$TMP/missing"
n=0; bad=
for f in "$TMP/a b"/*.sh; do
    n=$((n + 1))
    want=$(script_metadata "$f")
    case $_glo_all in
        *"$_glo_nl$f$_glo_sep"*) got=${_glo_all#*"$_glo_nl$f$_glo_sep"}; got=${got%%"$_glo_nl"*} ;;
        *) got="not there" ;;
    esac
    [ "$got" = "$want" ] || bad="$bad ${f##*/}"
done
check "several scripts compared" test $n -gt 10
check "each as read alone; the empty one is left to script_metadata" test "$bad" = " empty.sh"
read_scripts_metadata "$TMP/none"
check "no script: nothing" test -z "$_glo_all"
unset -f script_metadata read_scripts_metadata
unset _glo_all _glo_nl
end

begin netplay_label_as_the_pipelines
# The label of GLO's Netplay entry, read without cut and awk
NP="$ROOT/static/build/App/romscripts/Netplay.sh"
conf=$(find "$ROOT/static" -name netplay_cores.conf | head -n 1)
mkdir -p "$TMP/config"
{ cat "$conf"; printf 'ZZ;none;x;\nYY;odd_core\n'; } > "$TMP/config/netplay_cores.conf"
sed -e "s#^sysdir=.*#sysdir=$TMP#" -e "s#/tmp/DynamicLabel.tmp#$TMP/label#" "$NP" > "$TMP/np.sh"
label() { rm -f "$TMP/label"; sh "$TMP/np.sh" rom emu DynamicLabel GBA some_libretro "$1" zip; cat "$TMP/label"; }
bad=; n=0
for k in $(cut -d ';' -f 1 "$TMP/config/netplay_cores.conf"); do
    n=$((n + 1))
    core=$(grep "^$k;" "$TMP/config/netplay_cores.conf" | cut -d ';' -f 2)
    if [ "$core" = none ]; then want="No Netplay for GBA"; else want="Netplay (core supported: $(echo "$core" | awk -F "_libretro.so" '{print $1}'))"; fi
    [ "$(label "$k")" = "$want" ] || bad="$bad $k"
done
check "every system of the list" test $n -gt 5 -a -z "$bad"
check "a system that is not in it" test "$(label NOPE)" = "Netplay (core not verified: some)"
check "no cut or awk for the label" sh -c "! sed -n '/DynamicLabel management/,/^fi/p' '$NP' | grep -qE 'cut -d|awk '"
unset -f label
end

# ---- SD card: a notice when the FAT was not unmounted cleanly ----

begin sd_card_state_kept_for_sd_card_doctor
# SD Card Doctor runs later, when dmesg may have lost the kernel's line: the
# boot's answer is kept in /tmp/sd_dirty_at_boot (Rob), none when dmesg
# could not be read (the app then says it does not know).
eval "$(extract_fn "$RUNTIME" sd_card_dirty)"
eval "$(extract_fn "$RUNTIME" sd_card_boot_state)"
export SD_DIRTY_AT_BOOT="$TMP/state"
printf '[    2.3] FAT-fs (mmcblk0p1): Volume was not properly unmounted. Some data may be corrupt. Please run fsck.\n' > "$TMP/dirty"
printf '[    2.4] random: crng init done\n' > "$TMP/clean"
SD_DMESG_CMD="cat $TMP/dirty"; export SD_DMESG_CMD; sd_card_boot_state
check "dirty at boot: 1 kept" test "$(cat "$TMP/state" 2> /dev/null)" = 1
check "and for runtime.sh's notice" test "$sd_card_was_dirty" = 1
SD_DMESG_CMD="cat $TMP/clean"; sd_card_boot_state
check "clean at boot: 0 kept" test "$(cat "$TMP/state" 2> /dev/null)" = 0
check "no notice" test "$sd_card_was_dirty" = 0
SD_DMESG_CMD="cat $TMP/missing"; sd_card_boot_state
check "dmesg unreadable: no file, not 0" test ! -e "$TMP/state"
check "no notice either" test "$sd_card_was_dirty" = 0
unset SD_DMESG_CMD SD_DIRTY_AT_BOOT
unset -f sd_card_dirty sd_card_boot_state
end

begin sd_card_dirty_notice
eval "$(extract_fn "$RUNTIME" sd_card_dirty)"
eval "$(extract_fn "$RUNTIME" check_sd_card)"
log() { :; }
sd_card_notice() { echo shown >> "$TMP/panel"; }
sysdir="$TMP/sys"; mkdir -p "$sysdir/config"
printf '[    2.1] mmcblk0: mmc0:aaaa SC64G 59.5 GiB\n[    2.3] FAT-fs (mmcblk0p1): Volume was not properly unmounted. Some data may be corrupt. Please run fsck.\n' > "$TMP/dirty"
printf '[    2.1] mmcblk0: mmc0:aaaa SC64G 59.5 GiB\n[    2.4] random: crng init done\n' > "$TMP/clean"
printf '[    9.0] FAT-fs (sda1): Volume was not properly unmounted. Some data may be corrupt. Please run fsck.\n' > "$TMP/usb"
export SD_DMESG_CMD="cat $TMP/dirty"; sd_card_dirty; _rc=$?; unset SD_DMESG_CMD; rc $_rc
check "the kernel's message: dirty" test $? -eq 0
export SD_DMESG_CMD="cat $TMP/clean"; sd_card_dirty; _rc=$?; unset SD_DMESG_CMD; rc $_rc
check "no message: clean" test $? -ne 0
export SD_DMESG_CMD="cat $TMP/usb"; sd_card_dirty; _rc=$?; unset SD_DMESG_CMD; rc $_rc
check "another FAT device (a USB stick) does not count" test $? -ne 0
export SD_DMESG_CMD="cat $TMP/missing"; sd_card_dirty; _rc=$?; unset SD_DMESG_CMD; rc $_rc
check "dmesg failing: clean, no notice" test $? -ne 0
check_sd_card 1
check "dirty: the notice shows" test "$(cat "$TMP/panel" 2> /dev/null)" = shown
check "and is remembered" test -f "$sysdir/config/.sdDirtyNotified"
check_sd_card 1
check "still dirty on the next boot: not shown again" test "$(grep -c shown "$TMP/panel")" -eq 1
check_sd_card 0
check "a clean boot forgets it" test ! -e "$sysdir/config/.sdDirtyNotified"
check_sd_card 1
check "dirty again later: shown again" test "$(grep -c shown "$TMP/panel")" -eq 2
check "read at boot, shown before the auto launch" sh -c "grep -q 'sd_card_dirty && sd_card_was_dirty=1' '$RUNTIME' && grep -q 'check_sd_card \"\$sd_card_was_dirty\"' '$RUNTIME'"
unset -f sd_card_notice
# The notice: SD Card Doctor (when installed), how to repair on a PC, OK.
eval "$(extract_fn "$RUNTIME" sd_card_notice)"
prompt() { # answers from a file, one per call; records the choices offered
    shift 2; shift 2
    echo "$*" >> "$TMP/offered"
    _a=$(head -n 1 "$TMP/answers"); sed -i 1d "$TMP/answers"; return "${_a:-255}"
}
start_audioserver() { echo started >> "$TMP/audio"; }
SD_DOCTOR_DIR=$TMP/doctor; mkdir -p "$SD_DOCTOR_DIR"
printf '#!/bin/sh\necho "ran $*" > "%s/doctor_ran"\n' "$TMP" > "$SD_DOCTOR_DIR/launch.sh"; chmod +x "$SD_DOCTOR_DIR/launch.sh"
rm -f "$TMP/offered"; printf '1\n0\n' > "$TMP/answers"; sd_card_notice
check "with SD Card Doctor: three choices" grep -q "^Check it now (SD Card Doctor) How to repair it on a PC OK$" "$TMP/offered"
check "the PC page: OK first, or the check on the console" test "$(sed -n 2p "$TMP/offered")" = "OK Check it now (SD Card Doctor)"
check "its OK goes on: no question again, nothing opened (it took three presses to leave)" sh -c "test \$(wc -l < '$TMP/offered') -eq 2 && test ! -f '$TMP/doctor_ran'"
rm -f "$TMP/offered"; printf '1\n1\n' > "$TMP/answers"; sd_card_notice
check "the check from the PC page opens SD Card Doctor's Live FAT Check" test "$(cat "$TMP/doctor_ran" 2> /dev/null)" = "ran --fat-check"
rm -f "$TMP/offered" "$TMP/doctor_ran"; printf '0\n' > "$TMP/answers"; sd_card_notice
check "Check it now opens SD Card Doctor" test -f "$TMP/doctor_ran"
check "straight to Live FAT Check's question (--fat-check, Rob)" test "$(cat "$TMP/doctor_ran")" = "ran --fat-check"
check "its launcher passes the option on, the app reads it" sh -c 'grep -qF "./sdcarddoctor \"\$@\"" "$1" && grep -q "strcmp(argv\[1\],\"--fat-check\")==0" "$2"' _ "$ROOT/static/packages/App/SD Card Doctor/App/SDCardDoctor/launch.sh" "$ROOT/src/sdcarddoctor/sdcarddoctor.c"
check "--fat-status still opens Check FAT Status" grep -q 'strcmp(argv\[1\],"--fat-status")==0' "$ROOT/src/sdcarddoctor/sdcarddoctor.c"
# prompt's click without libpadsp.so, with the audio server running: killed
# by SIGFPE on A (exit 136) at boot, so SD Card Doctor never started.
check "the audio server is started for the notice" test -s "$TMP/audio"
check "each question plays its click through the audio server (libpadsp.so)" test "$(sed -n '/^sd_card_notice()/,/^}/p' "$RUNTIME" | grep -c 'LD_PRELOAD="\$miyoodir/lib/libpadsp.so" prompt -t')" -eq "$(sed -n '/^sd_card_notice()/,/^}/p' "$RUNTIME" | grep -c 'prompt -t')"
rm -f "$TMP/offered" "$TMP/doctor_ran"; printf '255\n' > "$TMP/answers"; sd_card_notice
check "B goes on, nothing opened" test ! -f "$TMP/doctor_ran"
rm -f "$SD_DOCTOR_DIR/launch.sh" "$TMP/offered"; printf '0\n0\n' > "$TMP/answers"; sd_card_notice
check "without it: two choices" grep -q "^How to repair it on a PC OK$" "$TMP/offered"
check "the first is the PC page, its OK goes on" sh -c "test \$(wc -l < '$TMP/offered') -eq 2 && test \"\$(sed -n 2p '$TMP/offered')\" = OK"
check "SD Card Doctor is preinstalled (where the notice looks for it)" sh -c 'grep -qF "cp -a \"\$(PACKAGES_APP_DEST)/SD Card Doctor/.\" \$(BUILD_DIR)/" "$1" && test -f "$2/static/packages/App/SD Card Doctor/App/SDCardDoctor/launch.sh" && grep -q "SD_DOCTOR_DIR:-/mnt/SDCARD/App/SDCardDoctor" "$3"' _ "$ROOT/Makefile" "$ROOT" "$RUNTIME"
check "the PC page says how on Windows, Mac and Linux" sh -c 'grep -q "Windows: Scan and fix" "$1" && grep -q "First Aid" "$1" && grep -q "fsck.fat -a" "$1"' _ "$RUNTIME"
# The PC page answers what testers asked (Reddit, 4/12): a repair usually
# changes nothing of theirs, Windows calls it "Scan and fix", lost pieces go
# to FOUND.000. And the notice does not come back while the card stays
# unrepaired: Linux never clears a flag it found at mount (fat_set_state),
# so every boot is dirty and .sdDirtyNotified stays.
pcmsg=$(sed -n 's/^ *_sd_pc_msg="\(.*\)"$/\1/p' "$RUNTIME" | sed 's/\\n/\n/g')
check "the PC page: usually nothing is damaged, back up first" sh -c 'printf "%s\n" "$1" | grep -q "Usually nothing is damaged" && printf "%s\n" "$1" | grep -q "Back up"' _ "$pcmsg"
check "the PC page: Windows' own words, and where lost pieces go" sh -c 'printf "%s\n" "$1" | grep -q "Scan and fix" && printf "%s\n" "$1" | grep -q "FOUND.000"' _ "$pcmsg"
check "the PC page does not promise it comes back after the next unclean shutdown" sh -c '! printf "%s\n" "$1" | grep -q "comes back only after" && printf "%s\n" "$1" | grep -q "only after a repair"' _ "$pcmsg"
long=$(printf '%s\n' "$pcmsg" | awk 'length > 44' | head -n 1)
check "PC page lines of 44 characters or less ($long)" test -z "$long"
check "the PC page fits: 8 lines at most" test "$(printf '%s\n' "$pcmsg" | wc -l)" -le 8
# prompt draws its message with theme_textboxSurface, which copies it into
# char[STR_MAX]: past 255 bytes it was cut ("Shown once; o", seen on the
# Mini Plus, 4/12).
for _m in "$pcmsg" $(sed -n '/^sd_card_notice()/,/^}/p' "$RUNTIME" | grep -o '\-m "[^"]*"' | sed 's/^-m "//; s/"$//; s/ /_/g'); do
    _n=$(printf '%b' "$_m" | wc -c)
    [ "$_n" -le 255 ] || check "a notice message over 255 bytes ($_n): cut on screen" false
done
check "every notice message fits the textbox (255 bytes)" true
long=$(sed -n '/^sd_card_notice()/,/^}/p' "$RUNTIME" | grep -o '\-m "[^"]*"' | sed 's/^-m "//; s/"$//; s/\\n/\n/g' | awk 'length > 44' | head -n 1)
check "message lines of 44 characters or less ($long)" test -z "$long"
unset -f prompt sd_card_notice log start_audioserver
end

# 4.5.0 made the OTA's last step a plain reboot (the clean shutdown hung
# there); the OTA now goes back to bin/shutdown -r, as the installer, now that
# it ignores the terminal's SIGHUP: see ota_reboot_unmounts_the_card.
begin ota_reboots_like_the_installer
check "the OTA ends with the clean shutdown, then a plain reboot" sh -c "grep -A10 'Press A to reboot\"\$' '$OTA' | grep -q 'sleep 1' && grep -A10 'Press A to reboot\"\$' '$OTA' | grep -q 'bin/shutdown\" -r' && grep -q '^			reboot$' '$OTA'"
check "shutdown -r reboots" grep -q 'if \[ "\$1" = "-r" \]; then' "$ROOT/static/build/.tmp_update/bin/shutdown"
end

begin installer_reboots_with_the_clean_shutdown
INST="$ROOT/static/dist/miyoo/app/.tmp_update/install.sh"
# Run, not read: a call commented out or moved behind an exit passed a
# grep for its text.
eval "$(extract_fn "$INST" installer_reboot | sed "s#/mnt/SDCARD#$TMP/sd#g")"
sync() { echo sync >> "$TMP/calls"; }
reboot() { echo reboot >> "$TMP/calls"; }
mkdir -p "$TMP/sd/.tmp_update/bin"
printf '#!/bin/sh\necho "shutdown $*" >> "%s/calls"\n' "$TMP" > "$TMP/sd/.tmp_update/bin/shutdown"
chmod +x "$TMP/sd/.tmp_update/bin/shutdown"
installer_reboot
check "the installer's reboot: sync, bin/shutdown -r, then reboot" test "$(tr '\n' ' ' < "$TMP/calls")" = "sync shutdown -r reboot "
# The console's settings: saved ones are not replaced by the card's copy,
# which during an installation holds the defaults (beta 3: brightness,
# volume and colours reset by the update)
read_uuid() { echo 0123abcd; }
mkdir -p "$TMP/sd/.tmp_update/config/system"
echo '{"brightness": 3}' > "$TMP/sd/.tmp_update/config/system/0123abcd.json"
echo '{"brightness": 7}' > "$TMP/sd/system.json"
rm -f "$TMP/calls"
installer_reboot
check "settings saved for this console: the card's copy is dropped before the shutdown" test ! -e "$TMP/sd/system.json"
check "and the saved ones are left alone" grep -q '"brightness": 3' "$TMP/sd/.tmp_update/config/system/0123abcd.json"
check "then the same reboot" test "$(tr '\n' ' ' < "$TMP/calls")" = "sync sync shutdown -r reboot "
rm -f "$TMP/sd/.tmp_update/config/system/0123abcd.json"
echo '{"brightness": 7}' > "$TMP/sd/system.json"
installer_reboot
check "none saved (a first installation): the card's copy stays, for the shutdown to save" test -f "$TMP/sd/system.json"
# An OTA update reboots plainly: the card's system.json was there when the
# installation started, the live settings, newer than the saved ones
echo '{"brightness": 3}' > "$TMP/sd/.tmp_update/config/system/0123abcd.json"
echo '{"brightness": 10}' > "$TMP/sd/system.json"
card_settings_live=1
installer_reboot
check "the card's copy there at the start (OTA update): kept, for the shutdown to save" grep -q '"brightness": 10' "$TMP/sd/system.json"
card_settings_live=0
installer_reboot
check "not there at the start (after a shutdown): dropped" test ! -e "$TMP/sd/system.json"
echo '{"brightness": 7}' > "$TMP/sd/system.json"
reset_configs=1
installer_reboot
check "Reinstall (reset settings): the card's defaults are kept" test -f "$TMP/sd/system.json"
unset reset_configs
rm -f "$TMP/sd/.tmp_update/config/system/0123abcd.json"
echo '{"brightness": 7}' > "$TMP/sd/system.json"
unset card_settings_live
read_uuid() { return 1; }
installer_reboot
check "no serial number: the card's copy stays" test -f "$TMP/sd/system.json"
unset -f read_uuid
rm -f "$TMP/calls" "$TMP/sd/.tmp_update/bin/shutdown" "$TMP/sd/system.json"
installer_reboot
check "with a plain reboot only if the script is missing" test "$(tr '\n' ' ' < "$TMP/calls")" = "sync reboot "
unset -f sync reboot installer_reboot
check "used at the end of the installation" sh -c "tail -n 5 '$INST' | grep -q '^installer_reboot$'"
check "and when the extraction fails" sh -c "grep -B2 'installer_reboot' '$INST' | grep -q 'Installation failed'"
check "no other plain reboot but the firmware check's (no shutdown script left there)" test "$(grep -cE '^[[:space:]]+reboot$' "$INST")" -eq 2
check "the shutdown script stops the installer's updater" grep -q 'killall -9 updater' "$ROOT/static/build/.tmp_update/bin/shutdown"
end

begin look_editor_parts
AC="$ROOT/static/build/.tmp_update/script/accent_color.sh"
RES="$ROOT/static/build/.tmp_update/res/accent"
SK="$ROOT/static/build/Themes/Silky RedOnion/skin"
rm -rf "$TMP/lk"
mkdir -p "$TMP/lk/sd/Themes/Silky RedOnion/skin" "$TMP/lk/sys/config/display" "$TMP/lk/ov"
cp "$SK/bg-list-s.png" "$SK/bg-list-l.png" "$SK/tips-bar-bg.png" "$SK/bg-title.png" "$SK/preview-bg.png" "$TMP/lk/sd/Themes/Silky RedOnion/skin/"
printf '{\n\t"theme":\t"%s/lk/sd/Themes/Silky RedOnion/"\n}\n' "$TMP" > "$TMP/lk/system.json"
# a stand-in accentgen: writes what it was asked for
printf '#!/bin/sh\n[ "$1" = --pane ] && { echo "pane ${2##*/lk/} ${3##*/lk/}" > "$4"; exit; }\n[ "$1" = --look ] || exit 1\necho "$2 $3 $4 $5 ${6##*/lk/}" > "$7.tmp" && mv "$7.tmp" "$7"\n' > "$TMP/lk/gen"
chmod +x "$TMP/lk/gen"
OV="$TMP/lk/ov"
lk() { SDROOT="$TMP/lk/sd" SYSDIR="$TMP/lk/sys" ACCENT_RES="$RES" OVERRIDES="$OV" SYSTEM_JSON="$TMP/lk/system.json" ACCENTGEN="$TMP/lk/gen" PNGRESIZE=/none PNGSCALE=/none sh "$AC"; }
D="$TMP/lk/sys/config/display"
echo 1 > "$D/accentColor"
echo 3 > "$D/themeStyle"
echo "0 0 0000 0000 0000 000000 0" > "$D/lookParts"
lk
check "the pane behind the covers, over the style's background" test "$(cat "$OV/skin/preview-bg.png")" = "pane ov/skin/background.png sd/Themes/Silky RedOnion/skin/preview-bg.png"
check "listed, to be removed" grep -q '^skin/preview-bg.png$' "$OV/.accent_files"
check "no part changed: the style as before" cmp -s "$OV/skin/ic-game-f.png" "$RES/blue/minimal/skin/ic-game-f.png"
check "and its state as before" sh -c "head -n 1 '$OV/.accent_files' | grep -q '|minimal||[0-9a-f]*|pane2$'"
# background of Gradient, cards of Dark, a line, a dark pill, a rounded row
# shaded in another accent (teal, the palette's fourth)
echo "6 5 2100 5100 2b10 000000 0" > "$D/lookParts"
lk
check "a part changed: the pane too" grep -q '^pane ov/skin/background.png ' "$OV/skin/preview-bg.png"
check "the background of one style" cmp -s "$OV/skin/background.png" "$RES/blue/gradient/skin/background.png"
check "its popups" cmp -s "$OV/skin/bg-pop-menu-3.png" "$RES/blue/gradient/skin/bg-pop-menu-3.png"
check "the cards of another" cmp -s "$OV/skin/ic-game-f.png" "$RES/blue/dark/skin/ic-game-f.png"
check "the top bar made" test "$(cat "$OV/skin/bg-title.png")" = "top 1100 1F6AD6 - ov/skin/tips-bar-bg.png"
check "the bottom bar made" test "$(cat "$OV/skin/tips-bar-bg.png")" = "bottom 4100 1F6AD6 - ov/skin/tips-bar-bg.png"
check "the row made from the colour's" test "$(cat "$OV/skin/bg-list-s.png")" = "row 1b10 1F6AD6 1A7A60 ov/skin/bg-list-s.png"
check "the large one too" grep -q '^row 1b10' "$OV/skin/bg-list-l.png"
check "every one listed" sh -c "for f in bg-title tips-bar-bg bg-list-s bg-list-l ic-game-f background; do grep -q \"^skin/\$f.png\$\" '$OV/.accent_files' || exit 1; done"
echo stays > "$OV/skin/bg-title.png"
lk
check "nothing changed: nothing made again (every boot)" grep -q stays "$OV/skin/bg-title.png"
# red, Classic: the theme's own pictures are the source
echo 0 > "$D/accentColor"
echo 0 > "$D/themeStyle"
echo "0 0 3000 4000 2000 000000 0" > "$D/lookParts"
lk
check "red and Classic, other bars: the pane over Classic's own page" test "$(cat "$OV/skin/preview-bg.png")" = "pane sd/Themes/Silky RedOnion/skin/background.png sd/Themes/Silky RedOnion/skin/preview-bg.png"
check "red and Classic: only what is made is there" test ! -e "$OV/skin/background.png" -a ! -e "$OV/skin/ic-game-f.png"
check "made from the theme's" test "$(cat "$OV/skin/bg-list-s.png")" = "row 1000 9E2C45 - sd/Themes/Silky RedOnion/skin/bg-list-s.png"
check "the bars too" test "$(cat "$OV/skin/tips-bar-bg.png")" = "bottom 3000 9E2C45 - sd/Themes/Silky RedOnion/skin/tips-bar-bg.png"
echo "0 0 0000 0000 2000 000000 0" > "$D/lookParts"
lk
check "Classic with its own bars: the theme's own pane" test ! -e "$OV/skin/preview-bg.png"
echo "0 0 0000 0000 0000 000000 0" > "$D/lookParts"
lk
check "back to the style: nothing left" test ! -e "$OV/skin/bg-list-s.png" -a ! -e "$OV/skin/tips-bar-bg.png" -a ! -e "$OV/skin/bg-title.png"
# the user's own picture is not replaced
mkdir -p "$OV/skin"
echo mine > "$OV/skin/tips-bar-bg.png"
echo "0 0 0000 5000 0000 000000 0" > "$D/lookParts"
lk
check "the user's own bar stays" grep -q mine "$OV/skin/tips-bar-bg.png"
check "and is not listed" sh -c "! grep -q tips-bar '$OV/.accent_files'"
rm -f "$OV/skin/tips-bar-bg.png"
printf '#!/bin/sh\nexit 1\n' > "$TMP/lk/gen"
echo 4 > "$D/themeStyle"
echo "0 0 0000 3000 0000 000000 0" > "$D/lookParts"
lk
check "accentgen failing: the style's bar stays" cmp -s "$OV/skin/tips-bar-bg.png" "$RES/red/dark/skin/tips-bar-bg.png"
# the last two: the line of the editor's first days, and one cut short
for bad in "9 9 bad; rm 1 1 1" "31 1 0000 0000 0000 000000 0" "2 21 0000 0000 0000 000000 0" "2 3 h000 0000 0000 000000 0" "2 3 0000 0000 d000 000000 0" "2 3 1 2 0 1 222222" "2 3 0000 00"; do
    echo "$bad" > "$D/lookParts"
    lk
    check "\"$bad\", damaged: the style alone" cmp -s "$OV/skin/background.png" "$RES/red/dark/skin/background.png"
    check "and its cards" cmp -s "$OV/skin/ic-game-f.png" "$RES/red/dark/skin/ic-game-f.png"
done
# the home screen's icons, one digit a tab
printf '#!/bin/sh\n[ "$1" = --icons ] || exit 1\necho "$2 ${4##*/res/accent/} ${5##*/res/accent/}" > "$6/icons.txt"\n' > "$TMP/lk/gen"
echo 1 > "$D/accentColor"
echo 5 > "$D/themeStyle"
echo "0 5 0000 0000 0000 012009 0" > "$D/lookParts"
rm -f "$OV/skin/ic-app-f.png"
lk
check "the icons made from Games' card of the cards' style and colour" test "$(cat "$OV/skin/icons.txt")" = "012009 blue/dark/skin/ic-game-n.png blue/dark/skin/ic-game-f.png"
check "their cards listed" sh -c "for f in favorite game setting; do grep -q \"^skin/ic-\$f-f.png\$\" '$OV/.accent_files' || exit 1; done"
rm -f "$OV/skin/icons.txt"
lk
check "nothing changed: not made again" test ! -e "$OV/skin/icons.txt"
echo "0 0 0000 0000 0000 0j200a 0" > "$D/lookParts"
echo 0 > "$D/themeStyle"
lk
check "icons alone, past the ninth too, Classic: from the colour's cards" test "$(cat "$OV/skin/icons.txt")" = "0j200a blue/skin/ic-game-n.png blue/skin/ic-game-f.png"
echo 0 > "$D/accentColor"
rm -f "$OV/skin/icons.txt"
lk
check "red: from the theme's" grep -q '^0j200a .*Silky RedOnion/skin/ic-game-n.png' "$OV/skin/icons.txt"
echo mine > "$OV/skin/ic-favorite-n.png"
echo "0 0 0000 0000 0000 022003 0" > "$D/lookParts"
sed -i '/ic-favorite/d' "$OV/.accent_files"
lk
check "the user's own card stays" grep -q mine "$OV/skin/ic-favorite-n.png"
check "and its icon is not made" grep -q '^002003 ' "$OV/skin/icons.txt"
rm -f "$OV/skin/ic-favorite-n.png" "$OV/skin/icons.txt"
for bad in "0 0 0000 0000 0000 01200 0" "0 0 0000 0000 0000 0120039 0" "0 0 0000 0000 0000 01k003 0" "0 0 0000 0000 0000 000000 0" "0 0 0 0 0 0"; do
    echo "$bad" > "$D/lookParts"
    lk
    check "\"$bad\": the theme's icons, the state as before" sh -c "test ! -e '$OV/skin/icons.txt' && head -n 1 '$OV/.accent_files' | grep -q '|classic||[0-9a-f]*$'"
done
# what is made here: the backgrounds and the cards from style 7 on, the
# user's picture; the stand-in notes each call (but the pane's, tried
# above) and fails when told to
printf '#!/bin/sh\n[ "$1" = --pane ] || echo "$*" >> "%s/lk/calls"\n[ ! -e "%s/lk/fail" ] || exit 1\nfor to; do :; done\n[ "$1" = --cards ] && to=$to/ic-game-f.png\necho "made $1" > "$to"\n' "$TMP" "$TMP" > "$TMP/lk/gen"
calls() { cut -d' ' -f1-3 "$TMP/lk/calls" 2> /dev/null | tr '\n' ';'; rm -f "$TMP/lk/calls"; }
echo 1 > "$D/accentColor"
echo 7 > "$D/themeStyle"
rm -f "$D/lookParts" "$TMP/lk/calls"
lk
check "Outline alone (Theme style): its background and cards made" test "$(calls)" = "--scene 0 1F6AD6;--cards 0 000000;"
check "in the theme" sh -c "grep -q 'made --scene' '$OV/skin/background.png' && grep -q 'made --cards' '$OV/skin/ic-game-f.png'"
check "its bars and popups are Soft's" sh -c "cmp -s '$OV/skin/tips-bar-bg.png' '$RES/blue/soft/skin/tips-bar-bg.png' && cmp -s '$OV/skin/bg-pop-menu-3.png' '$RES/blue/soft/skin/bg-pop-menu-3.png'"
check "all listed, to be removed" sh -c "for f in background ic-game-f ic-setting-n tips-bar-bg; do grep -q \"^skin/\$f.png\$\" '$OV/.accent_files' || exit 1; done"
lk
check "nothing changed: nothing made again (every boot)" test -z "$(calls)"
echo 9 > "$D/themeStyle"
lk
check "another style made here is not taken for it" test "$(calls)" = "--scene 2 1F6AD6;--cards 2 000000;"
echo 6 > "$D/themeStyle"
lk
check "back to Soft: its own pictures, nothing made" sh -c "cmp -s '$OV/skin/background.png' '$RES/blue/soft/skin/background.png' && cmp -s '$OV/skin/ic-game-f.png' '$RES/blue/soft/skin/ic-game-f.png' && [ ! -e '$TMP/lk/calls' ]"
echo "13 9 0000 0000 0000 000204 0" > "$D/lookParts"
mkdir -p "$OV/skin"
echo mine > "$OV/skin/ic-app-n.png"
sed -i '/ic-app-n/d' "$OV/.accent_files"
lk
check "Stars with Horizon's cards; the user's own card left out" test "$(calls)" = "--scene 5 1F6AD6;--cards 1 0002x4;"
check "and still there" grep -q mine "$OV/skin/ic-app-n.png"
rm -f "$OV/skin/ic-app-n.png"
# App icons and Line icons, with the sheet they are drawn from
for bg in 14 15; do
    echo "$bg 5 0000 0000 0000 000000 $((bg - 13))" > "$D/lookParts"
    rm -f "$TMP/lk/calls"
    lk
    check "background $bg: scene $((bg - 8)) with the small icons, as strong as chosen" \
        grep -q "^--scene $((bg - 8)) 1F6AD6 $((bg - 13)) $RES/scene-icons.png $OV/skin/background.png\$" "$TMP/lk/calls"
done
# the twenty after them, 4.6.2: the first and the last, their level kept
rm -f "$TMP/lk/calls"
for bg in 16 30; do
    echo "$bg 20 0000 g000 c000 0a0j00 2" > "$D/lookParts"
    lk
    check "background $bg: scene $((bg - 8)), and the last cards" test "$(calls)" = "--scene $((bg - 8)) 1F6AD6;--cards 12 0a0j00;--look bottom f000;--look row b000;--look row b000;"
done
# a style that is only parts: its line, and without one the same parts
echo 13 > "$D/themeStyle"
echo "18 14 0000 8000 2000 000000 0" > "$D/lookParts"
lk
glass=$(calls)
check "Glass (Theme style): its background, cards, bar and row" test "$glass" = "--scene 10 1F6AD6;--cards 6 000000;--look bottom 7000;--look row 1000;--look row 1000;"
cp "$OV/.accent_files" "$TMP/lk/glass"
for bad in "" "18 14 00" "0 0 0000 8000 2000 000000 0"; do
    echo 0 > "$D/themeStyle"
    rm -f "$D/lookParts"
    lk
    rm -f "$TMP/lk/calls"
    echo 13 > "$D/themeStyle"
    [ -z "$bad" ] || echo "$bad" > "$D/lookParts"
    lk
    check "Glass with the line '$bad': the same" test "$(calls)" = "$glass"
    check "and the same state" cmp -s "$OV/.accent_files" "$TMP/lk/glass"
done
check "the styles' parts are Tweaks'" test "$(sed -n 's/^        1[0-9]) p_own="\(.*\)" ;;$/\1/p' "$AC")" = "$(sed -n '/LOOK_STYLE_PARTS\[LOOK_STYLES/,/};/s/^    "\([^"]*\)".*/\1/p' "$ROOT/src/tweaks/look_parts.h")"
check "ten of them" test "$(grep -c '^        1[0-9]) p_own=' "$AC")" -eq 10
echo 6 > "$D/themeStyle"
echo "31 5 0000 0000 0000 000000 0" > "$D/lookParts"
rm -f "$TMP/lk/calls"
lk
check "there is no background 31: the style alone" sh -c "! grep -q scene '$TMP/lk/calls' 2> /dev/null"
mkdir -p "$TMP/lk/sd/Backgrounds"
echo photo > "$TMP/lk/sd/Backgrounds/My dog's \$(x) & me.jpg"
printf '%s\n' "99 6 0000 0000 0000 000000 2 My dog's \$(x) & me.jpg" > "$D/lookParts"
lk
check "the user's picture, any name" grep -qF -- "--picture 2 $TMP/lk/sd/Backgrounds/My dog's \$(x) & me.jpg $OV/skin/background.png" "$TMP/lk/calls"
check "with Gradient's bars" cmp -s "$OV/skin/tips-bar-bg.png" "$RES/blue/gradient/skin/tips-bar-bg.png"
check "and Gradient's cards, as asked" cmp -s "$OV/skin/ic-game-f.png" "$RES/blue/gradient/skin/ic-game-f.png"
rm -f "$TMP/lk/calls"
rm "$TMP/lk/sd/Backgrounds/"*
lk
check "the picture taken off the card: the style's background" cmp -s "$OV/skin/background.png" "$RES/blue/soft/skin/background.png"
echo "99 0 0000 0000 0000 000000 0 ../../secret.png" > "$D/lookParts"
echo x > "$TMP/lk/sd/secret.png"
lk
check "a name with a folder in it: not read" test -z "$(calls)"
echo photo > "$TMP/lk/sd/Backgrounds/a.png"
echo "99 0 0000 0000 0000 000000 0 a.png" > "$D/lookParts"
: > "$TMP/lk/fail"
lk
check "a picture that cannot be read: Gradient's background" cmp -s "$OV/skin/background.png" "$RES/blue/gradient/skin/background.png"
echo "8 0 0000 0000 0000 000000 0" > "$D/lookParts"
lk
check "accentgen failing: the style's background stays" cmp -s "$OV/skin/background.png" "$RES/blue/soft/skin/background.png"
rm -f "$TMP/lk/fail" "$TMP/lk/calls"
unset -f calls
silky=$(printf '{\n\t"theme":\t"%s/lk/sd/Themes/Other/"\n}\n' "$TMP")
echo "$silky" > "$TMP/lk/system.json"
mkdir -p "$TMP/lk/sd/Themes/Other/skin"
echo "8 10 2000 4000 2000 111111 0" > "$D/lookParts"
echo 8 > "$D/themeStyle"
lk
check "another theme: nothing of ours" test ! -e "$OV/skin/background.png" -a ! -e "$OV/skin/bg-title.png"
end

begin accent_colour_follows_tweaks_and_the_theme
AC="$ROOT/static/build/.tmp_update/script/accent_color.sh"
RES="$ROOT/static/build/.tmp_update/res/accent"
mkdir -p "$TMP/sd/Themes/Silky RedOnion/skin" "$TMP/sd/Themes/Other/skin" "$TMP/sys/config/display" "$TMP/ov" "$TMP/bin"
cp "$ROOT/static/build/Themes/Silky RedOnion/skin/bg-list-s.png" "$TMP/sd/Themes/Silky RedOnion/skin/"
silky_json() { printf '{\n\t"theme":\t"%s/sd/Themes/%s/",\n\t"brightness":\t7\n}\n' "$TMP" "$1" > "$TMP/system.json"; }
# a stand-in pngresize: copies the picture and notes the size asked
printf '#!/bin/sh\nfor a; do case "$a" in --*) ;; *) set -- "$@" "$a" ;; esac; shift; done\ncp "$1" "$2"; echo "$3x$4" >> "%s/resized"\n' "$TMP" > "$TMP/bin/pngresize"
chmod +x "$TMP/bin/pngresize"
ac() { SDROOT="$TMP/sd" SYSDIR="$TMP/sys" ACCENT_RES="$RES" OVERRIDES="$TMP/ov" SYSTEM_JSON="$TMP/system.json" PNGRESIZE="$TMP/bin/pngresize" PNGSCALE=/none sh "$AC" "$@"; }
silky_json "Silky RedOnion"
ac
check "no colour chosen: red, nothing copied" test "$(cat "$TMP/sys/config/display/accentRGB")" = "9E2C45 D65670 782036"
check "Silky RedOnion: the volume bar may follow the accent" test -f "$TMP/sys/config/display/accentTheme"
check "and no theme image in the overrides" test ! -e "$TMP/ov/skin/bg-list-s.png"
echo 1 > "$TMP/sys/config/display/accentColor"
mkdir -p "$TMP/ov/skin"
echo mine > "$TMP/ov/skin/icon-A-54.png"
ac
check "blue: the colours for the programs" test "$(cat "$TMP/sys/config/display/accentRGB")" = "1F6AD6 4A94FF 154FA3"
check "the blue selection in the overrides" cmp -s "$TMP/ov/skin/bg-list-s.png" "$RES/blue/skin/bg-list-s.png"
check "and the GameSwitcher bar, in skin/extra" cmp -s "$TMP/ov/skin/extra/gs-bottom-bar.png" "$RES/blue/skin/extra/gs-bottom-bar.png"
check "the user's own override stays" grep -q mine "$TMP/ov/skin/icon-A-54.png"
check "and is not listed as ours" sh -c "! grep -q '^skin/icon-A-54.png$' '$TMP/ov/.accent_files'"
files_id=$(sed -n '1s/^# set //p' "$RES/files.txt")
check "files.txt starts with the id of its set of pictures" test -n "$files_id"
check "the state on the first line" test "$(head -n 1 "$TMP/ov/.accent_files")" = "Silky RedOnion|blue|classic||$files_id"
check "the id line is not taken for a picture" sh -c "! grep -q '^#' '$TMP/ov/.accent_files'"
check "the top bars' logo follows the colour" cmp -s "$TMP/ov/skin/miyoo-topbar.png" "$RES/blue/skin/miyoo-topbar.png"
check "in the GameSwitcher too" cmp -s "$TMP/ov/skin/extra/gs-top-bar.png" "$RES/blue/skin/extra/gs-top-bar.png"
touch -d '2001-01-01' "$TMP/ov/skin/bg-list-s.png" 2> /dev/null || touch -t 200101010000 "$TMP/ov/skin/bg-list-s.png"
before=$(ls -l "$TMP/ov/skin/bg-list-s.png")
ac
check "nothing changed: nothing copied again (every boot)" test "$(ls -l "$TMP/ov/skin/bg-list-s.png")" = "$before"
# An update that brings another set of pictures (the top bars, 4.5.1):
# copied again for the colour already applied, from the state it left
mkdir -p "$TMP/res2"
cp -r "$RES/." "$TMP/res2/"
rm -f "$TMP/ov/skin/miyoo-topbar.png"
sed -i '/^skin\/miyoo-topbar.png$/d' "$TMP/ov/.accent_files"
SDROOT="$TMP/sd" SYSDIR="$TMP/sys" ACCENT_RES="$TMP/res2" OVERRIDES="$TMP/ov" SYSTEM_JSON="$TMP/system.json" PNGRESIZE="$TMP/bin/pngresize" PNGSCALE=/none sh "$AC"
check "same set: the missing copy stays missing (nothing done)" test ! -e "$TMP/ov/skin/miyoo-topbar.png"
sed -i '1s/.*/# set 0123456789ab/' "$TMP/res2/files.txt"
SDROOT="$TMP/sd" SYSDIR="$TMP/sys" ACCENT_RES="$TMP/res2" OVERRIDES="$TMP/ov" SYSTEM_JSON="$TMP/system.json" PNGRESIZE="$TMP/bin/pngresize" PNGSCALE=/none sh "$AC"
check "a new set: copied again for the same colour" cmp -s "$TMP/ov/skin/miyoo-topbar.png" "$RES/blue/skin/miyoo-topbar.png"
check "with the new id in the state" grep -q '|0123456789ab$' "$TMP/ov/.accent_files"
sed -i '1s/^/x/' "$TMP/ov/.accent_files"
ac
check "back to this set (a state from before the id): copied again" test "$(head -n 1 "$TMP/ov/.accent_files")" = "Silky RedOnion|blue|classic||$files_id"
# a game-list row count other than 6: the theme's resized selection is matched
cp "$TMP/sd/Themes/Silky RedOnion/skin/bg-list-s.png" "$TMP/sd/Themes/Silky RedOnion/skin/bg-list-s_8.png"
ac
check "the resized selection gets a blue copy" test -f "$TMP/ov/skin/bg-list-s_8.png"
check "listed with the others" grep -q '^skin/bg-list-s_8.png$' "$TMP/ov/.accent_files"
check "the state notes the resized images" sh -c "head -n 1 '$TMP/ov/.accent_files' | grep -q 'bg-list-s_8.png:640x60'"
# same picture size: copied, not resized
check "a copy as large as the theme's is not resized" test ! -e "$TMP/resized"
printf '\211PNG\r\n\032\n\000\000\000\rIHDR\000\000\002\200\000\000\000\055' > "$TMP/sd/Themes/Silky RedOnion/skin/bg-list-s_8.png"
ac
check "the theme's smaller one: the copy is resized to its size" test "$(cat "$TMP/resized" 2> /dev/null)" = "640x45"
echo 3 > "$TMP/sys/config/display/accentColor"
ac
check "teal: blue's files replaced" cmp -s "$TMP/ov/skin/bg-list-s.png" "$RES/teal/skin/bg-list-s.png"
echo 0 > "$TMP/sys/config/display/accentColor"
ac
check "back to red: the copies removed" test ! -e "$TMP/ov/skin/bg-list-s.png"
check "the resized one too" test ! -e "$TMP/ov/skin/bg-list-s_8.png"
check "the user's own override still there" grep -q mine "$TMP/ov/skin/icon-A-54.png"
echo 2 > "$TMP/sys/config/display/accentColor"
ac
check "purple" cmp -s "$TMP/ov/skin/bg-list-s.png" "$RES/purple/skin/bg-list-s.png"
ac "$TMP/sd/Themes/Other/"
check "another theme (themeSwitcher's argument): the copies removed" test ! -e "$TMP/ov/skin/bg-list-s.png"
# zazzagone: with another theme the colour chosen goes to the RedOnion apps
# only (accentRGB), nothing of the theme changes
check "and the colour chosen for the programs (purple)" test "$(cat "$TMP/sys/config/display/accentRGB")" = "6A3FA0 9C6CD9 502F7A"
check "still no picture copied" sh -c "test ! -e '$TMP/ov/skin/bg-list-s.png' && test \"\$(sed -n 1p '$TMP/ov/.accent_files' 2> /dev/null | cut -d'|' -f2)\" != purple"
check "and the volume bar in Onion's colours (Amiga500: another theme)" test ! -e "$TMP/sys/config/display/accentTheme"
mkdir -p "$TMP/sd/Themes/Silky by DiMo/skin"
ac "$TMP/sd/Themes/Silky by DiMo/"
check "Silky by DiMo with a colour chosen: that colour" test "$(cat "$TMP/sys/config/display/accentRGB")" = "6A3FA0 9C6CD9 502F7A"
echo 0 > "$TMP/sys/config/display/accentColor"
ac "$TMP/sd/Themes/Other/"
check "another theme, red (no colour chosen): red for the programs" test "$(cat "$TMP/sys/config/display/accentRGB")" = "9E2C45 D65670 782036"
# Onion's own theme: its purple for the programs, as its selection (Amiga500)
ac "$TMP/sd/Themes/Silky by DiMo/"
check "Silky by DiMo: its purple for the programs" test "$(cat "$TMP/sys/config/display/accentRGB")" = "7247C2 A879FF 563493"
check "and no accent picture copied" test ! -e "$TMP/ov/skin/bg-list-s.png"
check "the volume bar still in Onion's colours" test ! -e "$TMP/sys/config/display/accentTheme"
ac "$TMP/sd/Themes/Other/"
check "back to a theme not listed: red" test "$(cat "$TMP/sys/config/display/accentRGB")" = "9E2C45 D65670 782036"
echo 2 > "$TMP/sys/config/display/accentColor" # purple chosen again
# Silky by DiMo gets what it lacks for Open MainUI 1.2.0 (Amiga500): the
# title on the left, the header icons (Silky RedOnion's) with a purple
# badge, the sleep timer's moon. What the theme has stays as it is.
D="$TMP/sd/Themes/Silky by DiMo"
mkdir -p "$TMP/sd/Themes/Silky RedOnion/skin/header/consoles" "$D/skin/header"
echo games > "$TMP/sd/Themes/Silky RedOnion/skin/header/games.png"
echo snes > "$TMP/sd/Themes/Silky RedOnion/skin/header/consoles/snes.png"
echo theirs > "$D/skin/header/apps.png"
echo red > "$TMP/sd/Themes/Silky RedOnion/skin/header/apps.png"
printf '{\n    "name": "Silky",\n    "batteryPercentage": {\n        "textAlign": "right",\n        "size": 18\n    },\n    "title": {\n        "size": 25,\n        "color": "#FFFFFF"\n    },\n    "list": {\n        "size": 25\n    }\n}\n' > "$D/config.json"
# The devices' BusyBox 1.20.2 cp has no -n ("cp: invalid option -- 'n'",
# review): a cp that refuses it, as theirs, for this run.
mkdir -p "$TMP/oldbb"
printf '#!/bin/sh\nfor a; do case "$a" in --*) ;; -*n*) echo "cp: invalid option -- n" >&2; exit 1 ;; esac; done\nexec %s "$@"\n' "$(command -v cp)" > "$TMP/oldbb/cp"
chmod +x "$TMP/oldbb/cp"
PATH="$TMP/oldbb:$PATH" ac "$D/"
check "Silky by DiMo: the title on the left" sh -c "sed -n '/\"title\"/,/}/p' '$D/config.json' | grep -q '\"align\": \"left\",'"
check "the rest of config.json as it was" test "$(grep -v '"align"' "$D/config.json")" = "$(printf '{\n    "name": "Silky",\n    "batteryPercentage": {\n        "textAlign": "right",\n        "size": 18\n    },\n    "title": {\n        "size": 25,\n        "color": "#FFFFFF"\n    },\n    "list": {\n        "size": 25\n    }\n}')"
check "Silky RedOnion's header icons" sh -c "grep -q games '$D/skin/header/games.png' && grep -q snes '$D/skin/header/consoles/snes.png'"
check "the theme's own one stays" grep -q theirs "$D/skin/header/apps.png"
check "the purple badge" cmp -s "$D/skin/header-badge.png" "$RES/themes/Silky by DiMo/skin/header-badge.png"
check "the moon for the sleep timer" cmp -s "$D/skin/icon-sleep-48.png" "$RES/themes/Silky by DiMo/skin/icon-sleep-48.png"
cp "$D/config.json" "$TMP/dimo.json"
ac "$D/"
check "again: config.json not changed (every boot)" cmp -s "$D/config.json" "$TMP/dimo.json"
# A config.json awk can't place the key in (on one line): left alone, not
# written again at every boot (review).
printf '{"name": "Silky", "title": {"size": 25}}\n' > "$D/config.json"
before=$(ls -i "$D/config.json")
PATH="$TMP/oldbb:$PATH" ac "$D/"
check "a config.json it can't change is not rewritten (every boot)" test "$(ls -i "$D/config.json")" = "$before"
check "and no .tmp left" test ! -e "$D/config.json.tmp"
# An empty title object: still valid JSON, no comma before its "}"
printf '{\n    "title": {\n    },\n    "list": {\n        "size": 25\n    }\n}\n' > "$D/config.json"
PATH="$TMP/oldbb:$PATH" ac "$D/"
check "an empty title: valid JSON with the key" python3 -c "
import json,sys
assert json.load(open(sys.argv[1]))['title']=={'align':'left'}
" "$D/config.json"
mkdir -p "$TMP/sd/Themes/Other/skin"
printf '{\n    "title": {\n        "size": 25\n    }\n}\n' > "$TMP/sd/Themes/Other/config.json"
ac "$TMP/sd/Themes/Other/"
check "another theme: left as it is" sh -c "! grep -q align '$TMP/sd/Themes/Other/config.json' && test ! -e '$TMP/sd/Themes/Other/skin/header-badge.png'"
silky_json "Silky RedOnion"
ac
check "Silky RedOnion again: purple again" cmp -s "$TMP/ov/skin/bg-list-s.png" "$RES/purple/skin/bg-list-s.png"
check "and the volume bar in the accent again" test -f "$TMP/sys/config/display/accentTheme"
echo 99 > "$TMP/sys/config/display/accentColor"
ac
check "a value out of range: red" test ! -e "$TMP/ov/skin/bg-list-s.png"
printf 'skin/../../escape\n' >> "$TMP/ov/.accent_files"
touch "$TMP/escape"
echo 1 > "$TMP/sys/config/display/accentColor"
ac
check "a listed path out of the overrides is never removed" test -e "$TMP/escape"
# speed: the usual change starts only a handful of programs (it was one cp,
# od and mkdir per picture, 1-2 s in Tweaks): count them with stand-ins
mkdir -p "$TMP/count"
for c in cp rm mkdir mv rmdir sync od find sed head grep tr cat; do
    printf '#!/bin/sh\necho %s >> "%s/count/log"\nexec /bin/%s "$@" 2>/dev/null || exec /usr/bin/%s "$@"\n' "$c" "$TMP" "$c" "$c" > "$TMP/count/$c"
    chmod +x "$TMP/count/$c"
done
silky_json "Silky RedOnion"
rm -f "$TMP/sd/Themes/Silky RedOnion/skin/bg-list-s_8.png" "$TMP/ov/skin/icon-A-54.png" # the usual case: no resized list images, no own overrides
echo 4 > "$TMP/sys/config/display/accentColor"
rm -f "$TMP/count/log"
SDROOT="$TMP/sd" SYSDIR="$TMP/sys" ACCENT_RES="$RES" OVERRIDES="$TMP/ov" SYSTEM_JSON="$TMP/system.json" PNGRESIZE=/none PNGSCALE=/none PATH="$TMP/count:$PATH" sh "$AC"
check "a colour change starts at most 10 programs" test "$(wc -l < "$TMP/count/log")" -le 10
check "pink copied by it" cmp -s "$TMP/ov/skin/bg-list-s.png" "$RES/pink/skin/bg-list-s.png"
rm -f "$TMP/count/log"
SDROOT="$TMP/sd" SYSDIR="$TMP/sys" ACCENT_RES="$RES" OVERRIDES="$TMP/ov" SYSTEM_JSON="$TMP/system.json" PNGRESIZE=/none PNGSCALE=/none PATH="$TMP/count:$PATH" sh "$AC"
check "nothing changed (every MainUI start): no program at all" test ! -s "$TMP/count/log"
# The list icons resized once (Tweaks > Game lists): .bak originals stay,
# even back at 6 rows. Every picture went the slow way (one cp, two od and
# a mkdir each: seconds stuck at each change, beta 6). Now one cp for all,
# and only the resized one fitted.
cp "$ROOT/static/build/Themes/Silky RedOnion/skin/ic-favorite-mark.png" "$TMP/sd/Themes/Silky RedOnion/skin/ic-favorite-mark.png.bak"
cp "$TMP/sd/Themes/Silky RedOnion/skin/ic-favorite-mark.png.bak" "$TMP/sd/Themes/Silky RedOnion/skin/ic-favorite-mark.png"
echo 1 > "$TMP/sys/config/display/accentColor"
rm -f "$TMP/count/log" "$TMP/resized"
SDROOT="$TMP/sd" SYSDIR="$TMP/sys" ACCENT_RES="$RES" OVERRIDES="$TMP/ov" SYSTEM_JSON="$TMP/system.json" PNGRESIZE="$TMP/bin/pngresize" PNGSCALE=/none PATH="$TMP/count:$PATH" sh "$AC"
check "icons resized once, back at 6 rows (.bak left): still a handful of programs" test "$(wc -l < "$TMP/count/log")" -le 14
check "one cp for the pictures" test "$(grep -c '^cp$' "$TMP/count/log")" -eq 1
check "blue copied by it" cmp -s "$TMP/ov/skin/bg-list-s.png" "$RES/blue/skin/bg-list-s.png"
check "the icon as large as the theme's: copied, not resized" sh -c "cmp -s '$TMP/ov/skin/ic-favorite-mark.png' '$RES/blue/skin/ic-favorite-mark.png' && test ! -e '$TMP/resized'"
# the theme's icon smaller (rows other than 6): the copy fitted to it
printf '\211PNG\r\n\032\n\000\000\000\rIHDR\000\000\000\030\000\000\000\030' > "$TMP/sd/Themes/Silky RedOnion/skin/ic-favorite-mark.png"
echo 5 > "$TMP/sys/config/display/accentColor"
rm -f "$TMP/count/log" "$TMP/resized"
SDROOT="$TMP/sd" SYSDIR="$TMP/sys" ACCENT_RES="$RES" OVERRIDES="$TMP/ov" SYSTEM_JSON="$TMP/system.json" PNGRESIZE="$TMP/bin/pngresize" PNGSCALE=/none PATH="$TMP/count:$PATH" sh "$AC"
check "resized icon: the copy fitted to the theme's size" test "$(cat "$TMP/resized" 2> /dev/null)" = "24x24"
check "the others copied as they are (orange)" cmp -s "$TMP/ov/skin/bg-list-s.png" "$RES/orange/skin/bg-list-s.png"
check "still a handful of programs" test "$(wc -l < "$TMP/count/log")" -le 16
check "no .tmp left" test -z "$(find "$TMP/ov" -name '*.tmp')"
rm -f "$TMP/sd/Themes/Silky RedOnion/skin/ic-favorite-mark.png" "$TMP/sd/Themes/Silky RedOnion/skin/ic-favorite-mark.png.bak"
check "a finished run leaves no busy mark" test ! -e "$TMP/ov/.accent_files.busy"
# Cut short (the console turned off) during the copy: the next run takes
# what it left for ours, not the user's (review, 4.5.1). The cp of
# all the pictures copies, then the run is killed.
mkdir -p "$TMP/cut"
printf '#!/bin/sh
case "$1" in -r) /bin/cp "$@"; kill -9 $PPID; exit 1 ;; esac
exec /bin/cp "$@"
' > "$TMP/cut/cp"
chmod +x "$TMP/cut/cp"
echo 3 > "$TMP/sys/config/display/accentColor"
SDROOT="$TMP/sd" SYSDIR="$TMP/sys" ACCENT_RES="$RES" OVERRIDES="$TMP/ov" SYSTEM_JSON="$TMP/system.json" PNGRESIZE=/none PNGSCALE=/none PATH="$TMP/cut:$PATH" sh "$AC" 2> /dev/null
check "cut short: the busy mark stays" test -e "$TMP/ov/.accent_files.busy"
check "and the pictures copied are listed" grep -q '^skin/bg-list-s.png$' "$TMP/ov/.accent_files"
ac
check "the same colour again: done again, not taken as done" test ! -e "$TMP/ov/.accent_files.busy"
echo 2 > "$TMP/sys/config/display/accentColor"
SDROOT="$TMP/sd" SYSDIR="$TMP/sys" ACCENT_RES="$RES" OVERRIDES="$TMP/ov" SYSTEM_JSON="$TMP/system.json" PNGRESIZE=/none PNGSCALE=/none PATH="$TMP/cut:$PATH" sh "$AC" 2> /dev/null
echo 1 > "$TMP/sys/config/display/accentColor"
rm -f "$TMP/count/log"
SDROOT="$TMP/sd" SYSDIR="$TMP/sys" ACCENT_RES="$RES" OVERRIDES="$TMP/ov" SYSTEM_JSON="$TMP/system.json" PNGRESIZE=/none PNGSCALE=/none PATH="$TMP/count:$PATH" sh "$AC"
check "another colour after a cut: every picture replaced" sh -c "cmp -s '$TMP/ov/skin/bg-list-s.png' '$RES/blue/skin/bg-list-s.png' && cmp -s '$TMP/ov/skin/extra/gs-top-bar.png' '$RES/blue/skin/extra/gs-top-bar.png'"
check "the fast way still (one cp)" test "$(grep -c '^cp$' "$TMP/count/log")" -eq 1
# The cp of all the pictures fails part-way (a full card): what it wrote is
# ours, so the pictures go one by one and are all listed.
printf '#!/bin/sh
case "$1" in -r) /bin/cp "$@"; exit 1 ;; esac
exec /bin/cp "$@"
' > "$TMP/cut/cp"
echo 5 > "$TMP/sys/config/display/accentColor"
SDROOT="$TMP/sd" SYSDIR="$TMP/sys" ACCENT_RES="$RES" OVERRIDES="$TMP/ov" SYSTEM_JSON="$TMP/system.json" PNGRESIZE=/none PNGSCALE=/none PATH="$TMP/cut:$PATH" sh "$AC"
check "cp failed: every picture placed (orange)" cmp -s "$TMP/ov/skin/bg-list-s.png" "$RES/orange/skin/bg-list-s.png"
check "and every one listed" test "$(grep -c '^skin/' "$TMP/ov/.accent_files")" -eq "$(grep -c '^skin/' "$RES/files.txt")"
echo 0 > "$TMP/sys/config/display/accentColor"
ac
check "then red: none left" test -z "$(find "$TMP/ov" -name '*.png')"
unset -f ac silky_json
# the colours and the pictures
check "palette: the saved numbers' order, new colours at the end" test "$(grep -v '^#' "$RES/palette.txt" | cut -d' ' -f1 | tr '\n' ' ')" = "red blue purple teal pink orange green gold graphite coral brown olive cyan navy fuchsia scarlet forest petrol indigo violet orchid plum rose "
check "Tweaks: the colours in rainbow order" grep -q '.value_labels = {"Red", "Scarlet", "Coral", "Orange", "Brown", "Gold", "Olive", "Forest", "Green", "Teal", "Cyan", "Petrol", "Blue", "Navy", "Indigo", "Purple", "Violet", "Orchid", "Plum", "Fuchsia", "Pink", "Rose", "Graphite", "Custom"}' "$ROOT/src/tweaks/menus.h"
# Each row of Tweaks saves the number of the colour it names
order=$(sed -n 's/^static const int ACCENT_ORDER\[\] = {\(.*\)};$/\1/p' "$ROOT/src/tweaks/accent_order.h" | tr -d ' ')
labels=$(sed -n 's/.*\.value_labels = {\("Red", "Scarlet".*\)},$/\1/p' "$ROOT/src/tweaks/menus.h" | tr -d '" ' | tr 'A-Z' 'a-z')
palette=$(grep -v '^#' "$RES/palette.txt" | cut -d' ' -f1 | tr '\n' ' ')
i=1
# Custom (4.6.2) last: the line after palette.txt's, its colour made in
# Custom color... (accent_custom.h)
for n in $(echo "$order" | tr ',' ' '); do
    label=$(echo "$labels" | cut -d, -f$i)
    if [ "$n" = ACCENT_CUSTOM_INDEX ]; then
        [ "$label" = custom ] && grep -q '^#define ACCENT_CUSTOM_INDEX 99$' "$ROOT/src/tweaks/accent_order.h" && grep -q '^ACCENT_CUSTOM_INDEX=99$' "$ROOT/static/build/.tmp_update/script/accent_color.sh" ||
            echo "row $i: $label saves the custom colour" >> "$TMP/accent_map"
        i=$((i + 1))
        continue
    fi
    name=$(echo "$palette" | cut -d' ' -f$((n + 1)))
    [ "$label" = "$name" ] || echo "row $i: $label saves $name" >> "$TMP/accent_map"
    i=$((i + 1))
done
check "every row saves the colour it names (red, orange, gold...)" test ! -e "$TMP/accent_map" -a "$i" -eq 25
check "a saved number the list does not have is red" grep -q "return at >= 0 ? at : 0;" "$ROOT/src/tweaks/actions.h"
check "as many colours with pictures in Tweaks as in palette.txt" test "$(sed -n 's/^#define ACCENT_WITH_PICTURES //p' "$ROOT/src/tweaks/accent_order.h")" -eq "$(sed '/^# made/,$d' "$RES/palette.txt" | grep -vc '^#')"
for c in $(sed '1,/^# made/d' "$RES/palette.txt" | cut -d' ' -f1); do
    check "$c: made on the console, no folder" test ! -e "$RES/$c"
done
# Stepping through the colours applied each one (eight in a row from Red to
# Graphite), then each one that stayed 500 ms: the list stuck while
# choosing (beta 6). Saved at once, applied on leaving its page or Tweaks.
check "Tweaks: the colour only saved while choosing" sh -c "sed -n '/^void action_setAccentColor/,/^}/p' '$ROOT/src/tweaks/actions.h' | grep -q 'accent_pending = true' && ! sed -n '/^void action_setAccentColor/,/^}/p' '$ROOT/src/tweaks/actions.h' | grep -q 'accent_color.sh'"
check "applied once its page is left" sh -c "sed -n '/^void accent_applyPending/,/^}/p' '$ROOT/src/tweaks/actions.h' | grep -q 'menu_stack\[menu_level\] == accent_pending_page'"
# Nothing applied while choosing left no preview (Amiga500): the colour from
# the palette shows at once where Tweaks draws the accent; the pictures'
# own selection is the same colour, so nothing changes when applied.
check "a preview of the colour while choosing" sh -c "sed -n '/^void action_setAccentColor/,/^}/p' '$ROOT/src/tweaks/actions.h' | grep -q 'accent_preview(ACCENT_ORDER\[pos\])'"
check "the accent drawn in the preview colour" sh -c "sed -n '/^static inline SDL_Color ui_accent(void)/,/^}/p' '$ROOT/src/common/theme/render/unified.h' | grep -q 'return _ui_accent_preview_colour'"
check "ended once the pictures are reloaded" sh -c "sed -n '/^static inline void ui_resetColors(void)/,/^}/p' '$ROOT/src/common/theme/render/unified.h' | grep -q '_ui_accent_preview = false'"
check "only with Silky RedOnion" sh -c "sed -n '/^static void accent_preview/,/^}/p' '$ROOT/src/tweaks/actions.h' | grep -q 'if (!accent_themeIsSilky())' && sed -n '/^static bool accent_themeIsSilky/,/^}/p' '$ROOT/src/tweaks/actions.h' | grep -q 'Silky RedOnion'"
# With another theme the colour goes to the RedOnion apps only
# (zazzagone, 4.6.0-b3): the option is open with every theme, Theme style
# stays Silky RedOnion's.
check "the colour can be chosen with every theme" sh -c "! sed -n '/^static ListItem \*item_accentColor/,/^}/p' '$ROOT/src/tweaks/menus.h' | sed -n '/\"Accent color\"/,/action_setAccentColor/p' | grep -q '.disabled'"
check "the note says other themes change only the apps" grep -q '"(Search, Activity...) take it.' "$ROOT/src/tweaks/menus.h"
check "Theme style still Silky RedOnion only" sh -c "sed -n '/^static ListItem \*item_themeStyle/,/^}/p' '$ROOT/src/tweaks/menus.h' | sed -n '/\"Theme style\"/,/action_setThemeStyle/p' | grep -q '.disabled = !accent_themeIsSilky()'"
for c in $(sed '/^# made/,$d; /^#/d' "$RES/palette.txt" | cut -d' ' -f1); do
    pal=$(grep "^$c " "$RES/palette.txt" | cut -d' ' -f2)
    if [ "$c" = red ]; then f="$ROOT/static/build/Themes/Silky RedOnion/skin/bg-list-s.png"; else f="$RES/$c/skin/bg-list-s.png"; fi
    mid=$(python3 -c "from PIL import Image; i=Image.open('$f').convert('RGB'); print('%02X%02X%02X' % i.getpixel((i.width//2, i.height//2)))" 2> /dev/null)
    [ -z "$mid" ] || [ "$mid" = "$pal" ] || echo "$c: palette $pal, picture $mid" >> "$TMP/accent_mid"
done
check "the preview colour is the pictures' own (every colour)" test ! -e "$TMP/accent_mid"
check "Tweaks: checked in its loop before all_changed is read, and on leaving" sh -c "awk '/accent_applyPending\(false\);/ { a = NR } /if \(all_changed\) \{/ && !b { b = NR } END { exit !(a && b && a < b) }' '$ROOT/src/tweaks/tweaks.c' && grep -q 'accent_applyPending(true);' '$ROOT/src/tweaks/tweaks.c'"
# A scrolling row: only it redrawn and put on the screen when nothing
# else changed (the whole list at every frame was too slow, robcodedev).
check "Tweaks: a scrolling row alone is drawn, its lines copied in memory" sh -c "grep -A1 'theme_renderListActiveRow(screen, menu_stack\[menu_level\], &row)' '$ROOT/src/tweaks/tweaks.c' | grep -q 'tweaks_putRow(&row);' && ! grep -q 'SDL_BlitSurface(screen, &row, video, &row);' '$ROOT/src/tweaks/tweaks.c'"
check "not with a sticky note or a preview picture (the whole list then)" sh -c "sed -n '/^void theme_renderListCustom/,/^}/p' '$ROOT/src/common/theme/render/list.h' | grep -q 'list->has_sticky' && sed -n '/^void theme_renderListCustom/,/^}/p' '$ROOT/src/common/theme/render/list.h' | grep -q 'preview_path\[0\]'"
# White text on the selection: as readable as on the first six (4.5:1 or more)
grep -v '^#' "$RES/palette.txt" | while read -r n a l d; do
    awk -v h="$a" 'function lin(c) { c /= 255; return c <= 0.03928 ? c / 12.92 : ((c + 0.055) / 1.055) ^ 2.4 }
        function hx(s,  i, v) { v = 0; for (i = 1; i <= 2; i++) v = v * 16 + index("0123456789ABCDEF", substr(s, i, 1)) - 1; return v }
        BEGIN { L = 0.2126 * lin(hx(substr(h, 1, 2))) + 0.7152 * lin(hx(substr(h, 3, 2))) + 0.0722 * lin(hx(substr(h, 5, 2)))
                exit (1.05 / (L + 0.05) >= 4.5 ? 0 : 1) }' || echo "$n" >> "$TMP/accent_dim"
done
check "white text reads on every colour's selection (4.5:1)" test ! -e "$TMP/accent_dim"
# The light shade (text on the dark panels, RetroArch's title) reads on the
# theme's near-black (1C1A1B) as well as red's does (4.47:1): navy 263D80
# gave 3.0:1.
grep -v '^#' "$RES/palette.txt" | while read -r n a l d; do
    awk -v h="$l" 'function lin(c) { c /= 255; return c <= 0.03928 ? c / 12.92 : ((c + 0.055) / 1.055) ^ 2.4 }
        function hx(s,  i, v) { v = 0; for (i = 1; i <= 2; i++) v = v * 16 + index("0123456789ABCDEF", substr(s, i, 1)) - 1; return v }
        function L(s) { return 0.2126 * lin(hx(substr(s, 1, 2))) + 0.7152 * lin(hx(substr(s, 3, 2))) + 0.0722 * lin(hx(substr(s, 5, 2))) }
        BEGIN { exit ((L(h) + 0.05) / (L("1C1A1B") + 0.05) >= 4.45 ? 0 : 1) }' || echo "$n" >> "$TMP/accent_light_dim"
done
check "every colour's light shade reads on the dark panels (4.45:1)" test ! -e "$TMP/accent_light_dim"
for c in blue purple teal pink orange green gold graphite coral brown olive cyan navy fuchsia; do
    [ -f "$RES/$c/skin/bg-list-s.png" ] && [ -f "$RES/$c/skin/icon-A-54.png" ] && [ -f "$RES/$c/skin/ic-game-f.png" ] || echo "$c" >> "$TMP/missing"
    [ "$(cd "$RES/$c" && find skin -type f | sort | cksum)" = "$(cd "$RES/blue" && find skin -type f | sort | cksum)" ] || echo "$c" >> "$TMP/differ"
done
check "every colour has the selection, the A button and the menu icons" test ! -e "$TMP/missing"
check "and the same files" test ! -e "$TMP/differ"
check "files.txt lists exactly the pictures of each colour" test "$(grep -v '^#' "$RES/files.txt" | sort | cksum)" = "$(cd "$RES/blue" && find skin -type f | sort | cksum)"
check "the top bars' logo is among them (MainUI and the GameSwitcher)" sh -c "grep -q '^skin/miyoo-topbar.png$' '$RES/files.txt' && grep -q '^skin/extra/gs-top-bar.png$' '$RES/files.txt'"
check "the charging animation and the empty battery stay red" sh -c "! find '$RES' -name 'power-0%-icon.png' -o -name 'chargingState*' | grep -q ."
check "the boot logo follows the colour (Veuks)" sh -c "grep -q '^skin/extra/bootScreen.png\$' '$RES/files.txt' && for c in blue purple teal pink orange green gold graphite coral brown olive cyan navy fuchsia; do test -s '$RES/'\$c/skin/extra/bootScreen.png || exit 1; done"
check "the boot applies it before MainUI" sh -c "extract_fn() { sed -n \"/^\$2() {/,/^}/p\" \"\$1\"; }; extract_fn '$ROOT/static/build/.tmp_update/runtime.sh' launch_main_ui | grep -q 'script/accent_color.sh'"
check "and before Kids Mode" sh -c "sed -n '/^launch_kids_mode() {/,/^}/p' '$ROOT/static/build/.tmp_update/runtime.sh' | grep -q 'script/accent_color.sh'"
check "the Theme Switcher applies it with the theme" grep -q 'accent_color.sh' "$ROOT/src/themeSwitcher/installTheme.h"
check "the programs without theme images read it" grep -q 'define CUI_ACCENT accent_rgb(ACCENT_MAIN)' "$ROOT/src/common/theme/render/canvas_ui.h"
check "with red when the file is missing" grep -q '{0x9E2C45, 0xD65670, 0x782036}' "$ROOT/src/common/theme/accent.h"
check "Battery Monitor's own pictures follow it (header badge, battery)" sh -c "grep -q 'recolourAccent(background);' '$ROOT/src/batteryMonitorUI/batteryMonitorUI.c' && grep -q 'recolourAccent(waiting_screen);' '$ROOT/src/batteryMonitorUI/batteryMonitorUI.c'"
check "the C recolouring uses the same red as the pictures' script" sh -c "grep -q 'RED = (\"9E2C45\"' '$ROOT/tools/accent/gen_accent.py' && grep -q 'red_h = 0.96345f, red_s = 0.72152f, red_v = 0.61961f' '$ROOT/src/common/theme/accent.h'"
end

# The app icons (icons/app) in the accent colours: gen_accent.py's
# icon_weight takes the theme's crimson but not the reds on its yellow side,
# so skin (Battery Monitor's hand, the guest faces), wood and the orange
# folders stay as they are. The theme's other pictures keep weight().
begin accent_app_icons_keep_skin
if python3 -c 'import PIL' > /dev/null 2>&1; then
    GA="$ROOT/tools/accent"
    ICONS="$ROOT/static/build/Themes/Silky RedOnion/icons/app"
    ga() { (cd "$GA" && python3 -I -c "import sys; sys.path.insert(0, '.'); import gen_accent as g; $1"); }
    BLUE='g.hsv("1F6AD6")'
    check "skin stays (the hand's colour)" test "$(ga "print(g.recolour_pixel(255, 183, 137, $BLUE, g.icon_weight))")" = "(255, 183, 137)"
    check "the crimson changes" test "$(ga "print(g.recolour_pixel(184, 14, 51, $BLUE, g.icon_weight))")" != "(184, 14, 51)"
    check "and its dark shade" test "$(ga "print(g.recolour_pixel(80, 25, 37, $BLUE, g.icon_weight))")" != "(80, 25, 37)"
    check "the same as weight() for the crimson" test "$(ga "print(g.recolour_pixel(184, 14, 51, $BLUE, g.icon_weight) == g.recolour_pixel(184, 14, 51, $BLUE))")" = True
    check "the theme's pictures keep weight() (the skin colour moves there)" test "$(ga "print(g.recolour_pixel(255, 183, 137, $BLUE))")" != "(255, 183, 137)"
    check "Battery Monitor's icon: every skin pixel kept, the battery recoloured" test "$(ga "
from PIL import Image
im = Image.open('$ICONS/battery_monitor.png').convert('RGBA')
out = g.coloured(im, $BLUE, g.icon_weight)
pairs = [(p, q) for p, q in zip(im.getdata(), out.getdata()) if p[3] > 200]
skin = [q == p for p, q in pairs if p[:3] == (255, 183, 137)]
red = [q != p for p, q in pairs if p[:3] == (184, 14, 51)]
print(len(skin) > 100 and all(skin) and len(red) > 100 and all(red))")" = True
else
    skip "app icons in the accent colours (no python3 with PIL)"
fi
end

# The update's last step in install.log: a line before and after each
# program, with the seconds since power-on, synced at once (POGMAN's update
# stopped on "Finishing up" twice and the log could not tell where).
begin installer_marks_the_last_step
INST="$ROOT/static/dist/miyoo/app/.tmp_update/install.sh"
eval "$(extract_fn "$INST" installer_mark | sed "s#/proc/uptime#$TMP/uptime#")"
sync() { : > "$TMP/synced"; }
printf '123.45 456.78\n' > "$TMP/uptime"
check "the line: seconds since power-on and the text" test "$(installer_mark "Theme: start")" = "[123.45] :: Theme: start"
check "the card is synced after it" test -e "$TMP/synced"
rm -f "$TMP/synced"
check "an exit code taken from an if is the program's" test "$(if false; then :; else sh -c 'exit 3'; fi; installer_mark "Package Manager: end ($?)")" = "[123.45] :: Package Manager: end (3)"
rm -f "$TMP/uptime"
check "no /proc/uptime: the line all the same" test "$(installer_mark x)" = "[] :: x"
unset -f sync
# each program between its two lines, in the order they run
marks_order() { # first second ...
    MO_LIST="$*" awk 'BEGIN { n = split(ENVIRON["MO_LIST"], want, "|") }
        i < n && index($0, want[i + 1]) { i++ } END { exit !(i == n) }' "$INST"
}
check "Finishing up is marked" grep -q '^    installer_mark "Finishing up"$' "$INST"
check "themeSwitcher between Theme: start and end" marks_order 'installer_mark "Theme: start"|themeSwitcher --update|installer_mark "Theme: end ($?)"'
check "Package Manager between its start and end, then free_mma and its line" marks_order 'installer_mark "Package Manager: start"|packageManager --confirm --auto_update|installer_mark "Package Manager: end ($?)"|free_mma|installer_mark "Memory freed ($?)"'
check "the end of the update is marked" marks_order 'installer_mark "Memory freed|installer_mark "$verb2 complete"|complete - Rebooting'
end

# While Package Manager runs in the update: after 2 minutes, every 30 s,
# what it is waiting on, in install.log; it ends with the flag and stops
# nothing.
begin installer_watches_package_manager
INST="$ROOT/static/dist/miyoo/app/.tmp_update/install.sh"
eval "$(extract_fn "$INST" installer_mark | sed "s#/proc/uptime#$TMP/uptime#")"
eval "$(extract_fn "$INST" installer_watch | sed "s#/proc/#$TMP/proc/#g")"
printf '200.00 1.00\n' > "$TMP/uptime"
mkdir -p "$TMP/proc/4242/fd"
printf '54 0x3 0x5607 0x1 0x0 0x0 0x0 0xbe 0xb6\n' > "$TMP/proc/4242/syscall"
ln -s /dev/tty0 "$TMP/proc/4242/fd/3"
ln -s /mnt/SDCARD/.tmp_update/logs/install.log "$TMP/proc/4242/fd/1"
pidof() { [ "$1" = packageManager ] && echo 4242; }
ps() { echo "PS LIST"; }
free() { echo "FREE LINE"; }
sync() { echo x >> "$TMP/syncs"; }
# the flag goes after a number of seconds
watch_for() { # seconds
    WF_LEFT=$1
    sleep() { WF_LEFT=$((WF_LEFT - 1)); [ $WF_LEFT -gt 0 ] || rm -f "$TMP/flag"; }
    touch "$TMP/flag"
    installer_watch packageManager "$TMP/flag" > "$TMP/out"
    unset -f sleep
}
watch_for 119
check "under 2 minutes: nothing written" test ! -s "$TMP/out"
watch_for 185
check "2 minutes, then every 30 s: at 120, 150 and 180" test "$(grep -c 'still running after' "$TMP/out")" = 3
check "the first line: time, program, seconds and process" has_line "$TMP/out" "[200.00] :: packageManager still running after 120 s (4242)"
check "the system call it is in" has_line "$TMP/out" "   4242 syscall: 54 0x3 0x5607 0x1 0x0 0x0 0x0 0xbe 0xb6"
check "its open files" grep -q '^   4242 files: .*/dev/tty0' "$TMP/out"
check "every process and the memory" sh -c "grep -q '^PS LIST$' '$TMP/out' && grep -q '^FREE LINE$' '$TMP/out'"
check "synced after each report" test "$(grep -c . "$TMP/syncs")" -ge 3
pidof() { return 1; }
watch_for 121
check "no process: said so" has_line "$TMP/out" "[200.00] :: packageManager still running after 120 s (no process)"
unset -f pidof ps free sync
check "the flag made before the watch and removed after Package Manager's end line" marks_order 'touch /tmp/.installer_watch|installer_watch packageManager /tmp/.installer_watch &|packageManager --confirm --auto_update|installer_mark "Package Manager: end ($?)"|rm -f /tmp/.installer_watch'
check "nothing in it stops a process" sh -c "! sed -n '/^installer_watch() {/,/^}/p' '$INST' | grep -q kill"
end

# The installer's errors in install.log too: "2>&1 > log" sent them to the
# updater's own output, and a failing command left nothing in the log.
begin installer_errors_in_its_log
UPD="$ROOT/static/dist/miyoo/app/.tmp_update/updater"
check "install.sh's output and errors both into install.log" has_line "$UPD" './install.sh > ./logs/install.log 2>&1'
check "and only once" test "$(grep -c 'install.sh' "$UPD")" -le 2
# the line as the updater runs it: an error ends up in the log
mkdir -p "$TMP/u/logs"
printf '#!/bin/sh\necho out\necho err >&2\n' > "$TMP/u/install.sh"
chmod +x "$TMP/u/install.sh"
(cd "$TMP/u" && eval "$(grep '^\./install\.sh' "$UPD")") > "$TMP/u/elsewhere" 2>&1
check "an error is in the log" grep -q '^err$' "$TMP/u/logs/install.log"
check "and not elsewhere" test ! -s "$TMP/u/elsewhere"
end

begin installer_uses_the_consoles_brightness
INST="$ROOT/static/dist/miyoo/app/.tmp_update/install.sh"
eval "$(extract_fn "$INST" installer_serial)"
eval "$(extract_fn "$INST" installer_settings_files | sed -e "s#/mnt/SDCARD#$TMP/sd#g" -e "s#/appconfigs#$TMP/app#g")"
INSTALLER_CARD_JSON="$TMP/sd/system.json" INSTALLER_STOCK_JSON="$TMP/app/system.json"
eval "$(extract_fn "$INST" installer_brightness)"
INSTALLER_SN_FILE="$TMP/deviceSN"
INSTALLER_SETTINGS_DIR="$TMP/sd/.tmp_update/config/system"
mkdir -p "$TMP/sd" "$TMP/app"
printf '{\n\t"vol":\t20,\n\t"brightness":\t3,\n\t"lumination":\t7\n}\n' > "$TMP/app/system.json"
check "brightness 3: the boot's level 9, not the fixed 80" test "$(installer_brightness)" = 9
for pair in 0:3 1:4 2:6 4:12 5:17 6:25 7:35 8:50 9:70 10:100; do
    printf '{\n\t"brightness":\t%s\n}\n' "${pair%%:*}" > "$TMP/app/system.json"
    [ "$(installer_brightness)" = "${pair#*:}" ] || echo "${pair%%:*} gave $(installer_brightness)" >> "$TMP/bad"
done
check "every level the same as runtime.sh's formula" test ! -e "$TMP/bad"
# the levels against the boot's own formula, so the two cannot drift apart
for b in 0 1 2 3 4 5 6 7 8 9 10; do
    printf '{"brightness": %s}\n' "$b" > "$TMP/app/system.json"
    [ "$(installer_brightness)" = "$(awk "BEGIN { print int(3 * exp(0.350656 * $b) + 0.5) }")" ] || echo "$b" >> "$TMP/bad2"
done
check "and as its awk line computes them" test ! -e "$TMP/bad2"
check "the formula is still runtime.sh's" grep -q 'int(3 \* exp(0.350656 \* \$brightness) + 0.5)' "$ROOT/static/build/.tmp_update/runtime.sh"
rm -f "$TMP/app/system.json"
printf '{\n\t"brightness":\t5\n}\n' > "$TMP/sd/system.json"
check "no /appconfigs copy: the card's system.json" test "$(installer_brightness)" = 17
printf '{\n\t"brightness":\t12\n}\n' > "$TMP/app/system.json"
check "a value out of range is skipped for the next file" test "$(installer_brightness)" = 17
rm -f "$TMP/sd/system.json"
check "and with no valid value at all: 80, as before" test "$(installer_brightness)" = 80
rm -f "$TMP/app/system.json"
check "no file: 80" test "$(installer_brightness)" = 80
# An update: after a clean shutdown the settings are only in the console's
# saved file (the card's system.json moved there, the /appconfigs link gone)
mkdir -p "$TMP/sd/.tmp_update/config/system"
printf '{\n\t"brightness":\t3\n}\n' > "$TMP/sd/.tmp_update/config/system/ABC123.json"
printf 'ABC123' > "$TMP/deviceSN"
check "update after a shutdown: the console's saved settings (brightness 3)" test "$(installer_brightness)" = 9
printf '{\n\t"brightness":\t9\n}\n' > "$TMP/sd/.tmp_update/config/system/OTHER9.json"
check "another console's settings on the card are not used" test "$(installer_brightness)" = 9
printf '{\n\t"brightness":\t5\n}\n' > "$TMP/app/system.json"
check "the console's saved settings come before a stale /appconfigs file" test "$(installer_brightness)" = 9
rm -f "$TMP/app/system.json" "$TMP/deviceSN"
check "no serial, two consoles' files: 80" test "$(installer_brightness)" = 80
rm -f "$TMP/sd/.tmp_update/config/system/OTHER9.json"
check "no serial, one console's file: that one" test "$(installer_brightness)" = 9
printf '../../etc' > "$TMP/deviceSN"
rm -f "$TMP/sd/.tmp_update/config/system/ABC123.json"
check "a serial with a path in it is not followed" test "$(installer_brightness)" = 80
# An OTA update reboots plainly: the card's system.json is still there, the
# live settings; the saved ones are from the shutdown before
printf 'ABC123' > "$TMP/deviceSN"
printf '{\n\t"brightness":\t3\n}\n' > "$TMP/sd/.tmp_update/config/system/ABC123.json"
printf '{\n\t"brightness":\t10\n}\n' > "$TMP/sd/system.json"
check "OTA update (no shutdown): the card's live settings, not the older saved ones" test "$(installer_brightness)" = 100
rm -f "$TMP/sd/system.json" "$TMP/sd/.tmp_update/config/system/ABC123.json"
rm -f "$TMP/deviceSN"
unset INSTALLER_SN_FILE INSTALLER_SETTINGS_DIR INSTALLER_CARD_JSON INSTALLER_STOCK_JSON
check "the serial comes from runtime.sh's /tmp/deviceSN, written before check_installer" sh -c "grep -n 'echo -n \"\$SERIAL_NUMBER\" > /tmp/deviceSN\|^    check_installer\$' '$ROOT/static/build/.tmp_update/runtime.sh' | head -2 | tail -1 | grep -q check_installer"
check "the shutdown moves the card's system.json away (why it is read from config/system)" grep -q 'mv -f /mnt/SDCARD/system.json' "$ROOT/static/build/.tmp_update/bin/shutdown"
unset -f installer_brightness installer_settings_files installer_serial
check "the card's settings are looked at before main runs (nothing has saved them yet)" sh -c "grep -n '^card_settings_live=0\$\|^main\$' '$INST' | head -1 | grep -q card_settings_live"
check "the OTA update reboots plainly (why the card's file can be the live one)" grep -q '^			reboot$' "$ROOT/static/build/.tmp_update/script/ota_update.sh"
check "main sets the backlight with it" sh -c "extract_fn() { sed -n \"/^\$2() {/,/^}/p\" \"\$1\"; }; extract_fn '$INST' main | grep -q '^    installer_display main\$' && extract_fn '$INST' installer_display | grep -q '_duty=\$(installer_brightness)'"
# The installer's MainUI removes the old system first, seconds shown at the
# firmware's start-up brightness (beta 6): install.sh --display before it.
mkdir -p "$TMP/pwm/pwm0" "$TMP/cfg" "$TMP/sys/config/system"
echo 0123SN > "$TMP/sn"
printf '{\n\t"brightness":\t1,\n\t"lumination":\t5\n}\n' > "$TMP/sys/config/system/0123SN.json"
: > "$TMP/disp"
INSTALLER_PWM_DIR="$TMP/pwm" INSTALLER_DISP_NODE="$TMP/disp" INSTALLER_DISPLAY_LOG="$TMP/cfg/.installer_display.log" \
    INSTALLER_SN_FILE="$TMP/sn" INSTALLER_SETTINGS_DIR="$TMP/sys/config/system" \
    INSTALLER_CARD_JSON="$TMP/none.json" INSTALLER_STOCK_JSON="$TMP/none.json" sh "$INST" --display > "$TMP/display_out" 2>&1
check "--display: the console's brightness 1 (duty 4)" test "$(cat "$TMP/pwm/pwm0/duty_cycle" 2> /dev/null)" = 4
check "--display: the backlight on, period 800" test "$(cat "$TMP/pwm/pwm0/enable" 2> /dev/null)/$(cat "$TMP/pwm/pwm0/period" 2> /dev/null)" = 1/800
check "--display: its display colours too" grep -q '^csc 0 3 50 50 40 50 0 0$' "$TMP/disp"
check "--display: a log line saying from which file" grep -q "^pre: .*settings $TMP/sys/config/system/0123SN.json, duty 4 (now 4, period 800)" "$TMP/cfg/.installer_display.log"
check "--display: the log says what the settings could come from" grep -q "^pre: .*duty 4 (now 4, period 800); serial 0123SN, saved 0123SN.json, card system.json no, stock system.json no\$" "$TMP/cfg/.installer_display.log"
# robcodedev's log (beta 6): "settings ," and 80, and no way to tell why.
# No serial, two other consoles' settings: the log names them.
rm -f "$TMP/sn" "$TMP/sys/config/system/0123SN.json"
: > "$TMP/sys/config/system/AAAA.json"; : > "$TMP/sys/config/system/BBBB.json"
INSTALLER_PWM_DIR="$TMP/pwm" INSTALLER_DISP_NODE="$TMP/disp" INSTALLER_DISPLAY_LOG="$TMP/cfg/.installer_display.log" \
    INSTALLER_SN_FILE="$TMP/sn" INSTALLER_SETTINGS_DIR="$TMP/sys/config/system" \
    INSTALLER_CARD_JSON="$TMP/none.json" INSTALLER_STOCK_JSON="$TMP/none.json" sh "$INST" --display > /dev/null 2>&1
check "--display: no settings file, the log says why (no serial, other consoles' files)" grep -q "^pre: .*settings , duty 80 .*; serial none, saved AAAA.json BBBB.json, card system.json no, stock system.json no\$" "$TMP/cfg/.installer_display.log"
check "--display: nothing else done (no installation)" test ! -s "$TMP/display_out"
check "the installer's MainUI calls it before removing the old system" sh -c "awk '/install.sh\" --display/ { a = NR } /-exec rm -rf/ { b = NR } END { exit !(a && b && a < b) }' '$ROOT/static/dist/miyoo/app/MainUI'"
check "no fixed 80 written to the backlight" sh -c "! grep -q 'echo 80 > \$pwmdir' '$INST'"
end

begin installer_reads_the_serial_itself
# An update copied from the release zip starts the installer through the
# zip's stub runtime.sh, without /tmp/deviceSN (robcodedev, beta 6: "serial
# none" and 80 with two consoles' settings on the card). The installer reads
# the serial as read_uuid does: riu_r 20 18/17/16, second line, no 0x.
INST="$ROOT/static/dist/miyoo/app/.tmp_update/install.sh"
mkdir -p "$TMP/bin" "$TMP/sys/config/system" "$TMP/pwm/pwm0" "$TMP/cfg"
cat > "$TMP/bin/riu_r" << 'RIU'
#!/bin/sh
echo "BANK $1 OFFSET $2"
case "$2" in 18) echo 0x2BD6 ;; 17) echo 0x9E4F ;; 16) echo 0x6B9A ;; esac
RIU
chmod +x "$TMP/bin/riu_r"
printf '{\n\t"brightness":\t2\n}\n' > "$TMP/sys/config/system/2BD69E4F6B9A.json"
printf '{\n\t"brightness":\t9\n}\n' > "$TMP/sys/config/system/0A0A0A0A0A0A.json"
rm -f "$TMP/sn"
INSTALLER_PWM_DIR="$TMP/pwm" INSTALLER_DISP_NODE="$TMP/disp" INSTALLER_DISPLAY_LOG="$TMP/cfg/.installer_display.log" \
    INSTALLER_SN_FILE="$TMP/sn" INSTALLER_SETTINGS_DIR="$TMP/sys/config/system" INSTALLER_RIU_R="$TMP/bin/riu_r" \
    INSTALLER_CARD_JSON="$TMP/none.json" INSTALLER_STOCK_JSON="$TMP/none.json" sh "$INST" --display > /dev/null 2>&1
check "the serial read as read_uuid does" grep -q "serial 2BD69E4F6B9A," "$TMP/cfg/.installer_display.log"
check "this console's settings, not the other one's" grep -q "settings $TMP/sys/config/system/2BD69E4F6B9A.json, duty 6 " "$TMP/cfg/.installer_display.log"
check "written to /tmp/deviceSN for the next steps" test "$(cat "$TMP/sn" 2> /dev/null)" = 2BD69E4F6B9A
# A serial runtime.sh wrote is used as it is (riu_r not asked)
printf 'ABCDEF123456' > "$TMP/sn"
printf '{\n\t"brightness":\t4\n}\n' > "$TMP/sys/config/system/ABCDEF123456.json"
INSTALLER_PWM_DIR="$TMP/pwm" INSTALLER_DISP_NODE="$TMP/disp" INSTALLER_DISPLAY_LOG="$TMP/cfg/.installer_display.log" \
    INSTALLER_SN_FILE="$TMP/sn" INSTALLER_SETTINGS_DIR="$TMP/sys/config/system" INSTALLER_RIU_R="$TMP/bin/riu_r" \
    INSTALLER_CARD_JSON="$TMP/none.json" INSTALLER_STOCK_JSON="$TMP/none.json" sh "$INST" --display > /dev/null 2>&1
check "runtime.sh's serial first" grep -q "settings $TMP/sys/config/system/ABCDEF123456.json, duty 12 " "$TMP/cfg/.installer_display.log"
check "why: the zip's stub runtime.sh starts the installer directly" grep -q '^./MainUI$' "$ROOT/static/dist/.tmp_update/runtime.sh"
end

begin installer_uses_the_consoles_display_colours
# Settings › Display's colours during the installation, from the same file
# as the brightness: the panel's own colours looked brighter than the
# console's with a lowered lumination or contrast (robcodedev, beta 6)
INST="$ROOT/static/dist/miyoo/app/.tmp_update/install.sh"
eval "$(extract_fn "$INST" installer_serial)"
eval "$(extract_fn "$INST" installer_settings_files | sed -e "s#/mnt/SDCARD#$TMP/sd#g" -e "s#/appconfigs#$TMP/app#g")"
INSTALLER_CARD_JSON="$TMP/sd/system.json" INSTALLER_STOCK_JSON="$TMP/app/system.json"
eval "$(extract_fn "$INST" installer_display_colours)"
eval "$(extract_fn "$INST" installer_settings_file)"
INSTALLER_SN_FILE="$TMP/deviceSN" INSTALLER_SETTINGS_DIR="$TMP/sd/.tmp_update/config/system"
INSTALLER_DISP_NODE="$TMP/mi_disp0" MODEL_MM=283 DEVICE_ID=354
mkdir -p "$TMP/sd" "$TMP/app"
: > "$TMP/mi_disp0"
printf '{\n\t"brightness":\t7,\n\t"lumination":\t4,\n\t"hue":\t10,\n\t"saturation":\t12,\n\t"contrast":\t6\n}\n' > "$TMP/sd/system.json"
installer_display_colours
# runtime.sh: csc 0 3 (c+15)*2 h*5 l+35 s*5 0 0
check "the console's colours, as runtime.sh writes them" test "$(cat "$TMP/mi_disp0")" = "csc 0 3 42 50 39 60 0 0"
rm -f "$TMP/sd/system.json"
printf '{\n\t"brightness":\t7\n}\n' > "$TMP/app/system.json"
installer_display_colours
check "none saved: the defaults (Mini+ / Flip lumination 10)" test "$(cat "$TMP/mi_disp0")" = "csc 0 3 50 50 45 50 0 0"
DEVICE_ID=283
installer_display_colours
check "none saved on the Mini: its lumination 7" test "$(cat "$TMP/mi_disp0")" = "csc 0 3 50 50 42 50 0 0"
printf '{\n\t"lumination":\t99,\n\t"contrast":\t3\n}\n' > "$TMP/app/system.json"
installer_display_colours
check "a value out of range: its default" test "$(cat "$TMP/mi_disp0")" = "csc 0 3 36 50 42 50 0 0"
# The card's system.json left empty by a crash: the colours come from the
# file the brightness comes from, the saved settings (review, 4.5.1)
: > "$TMP/sd/system.json"
echo SERIAL1 > "$TMP/deviceSN"
mkdir -p "$TMP/sd/.tmp_update/config/system"
printf '{\n\t"brightness":\t5,\n\t"lumination":\t3\n}\n' > "$TMP/sd/.tmp_update/config/system/SERIAL1.json"
installer_display_colours
check "an empty card system.json: the saved settings' colours" test "$(cat "$TMP/mi_disp0")" = "csc 0 3 50 50 38 50 0 0"
check "the same file as the brightness" test "$(installer_settings_file)" = "$TMP/sd/.tmp_update/config/system/SERIAL1.json"
rm -rf "$TMP/sd/system.json" "$TMP/deviceSN" "$TMP/sd/.tmp_update"
rm -f "$TMP/mi_disp0"
installer_display_colours
check "no display node: nothing written" test ! -e "$TMP/mi_disp0"
check "same formula as runtime.sh" grep -qF 'echo "csc 0 3 $(((_c + 15) * 2)) $((_h * 5)) $((_l + 35)) $((_s * 5)) 0 0"' "$ROOT/static/build/.tmp_update/runtime.sh"
check "set right after the backlight" sh -c "sed -n '/^installer_display() {/,/^}/p' '$INST' | grep -A1 'pwm0/enable\$' | grep -q '^    installer_display_colours\$'"
rm -f "$TMP/app/system.json"
unset -f installer_settings_files installer_display_colours installer_settings_file installer_serial
unset INSTALLER_SN_FILE INSTALLER_SETTINGS_DIR INSTALLER_DISP_NODE MODEL_MM DEVICE_ID INSTALLER_CARD_JSON INSTALLER_STOCK_JSON
end

begin shutdown_survives_its_terminal_and_has_a_fallback
# bin/shutdown run on stand-ins: its paths moved into $TMP, the commands it
# calls replaced by stubs that log what they were asked.
SHUTDOWN="$ROOT/static/build/.tmp_update/bin/shutdown"
mkdir -p "$TMP/stub" "$TMP/sd/.tmp_update/config" "$TMP/app"
echo 354 > "$TMP/deviceModel"
for c in fuser sync umount swapoff mv mkdir rm read_uuid reboot poweroff; do
    printf '#!/bin/sh\necho "%s $*" >> "%s/log"\n' "$c" "$TMP" > "$TMP/stub/$c"
done
# killall: the first call hangs up the script, as closing its terminal
# does; the second sends it SIGTERM, as keymon does to what it stops
cat > "$TMP/stub/killall" << EOF
#!/bin/sh
echo "killall \$*" >> "$TMP/log"
n=\$(grep -c '^killall' "$TMP/log")
[ \$n -eq 1 ] && kill -HUP \$PPID
[ \$n -eq 2 ] && kill -TERM \$PPID
exit 0
EOF
# sleep: returns at once, and ends the script at the endless wait
cat > "$TMP/stub/sleep" << EOF
#!/bin/sh
echo "sleep \$*" >> "$TMP/log"
[ "\$1" = 10 ] && kill -9 \$PPID
exit 0
EOF
# pgrep: is a second stage running? (the answer in \$TMP/second_stage)
printf '#!/bin/sh\necho "pgrep $*" >> "%s/log"\n[ -f "%s/second_stage" ]\n' "$TMP" "$TMP" > "$TMP/stub/pgrep"
# su: what it would start, and with which LD_PRELOAD
printf '#!/bin/sh\necho "su LD_PRELOAD=${LD_PRELOAD:-none}" >> "%s/log"\n' "$TMP" > "$TMP/stub/su"
chmod +x "$TMP"/stub/*
sed -e "s#/tmp/_shutdown#$TMP/_shutdown#g" -e "s#/tmp/deviceModel#$TMP/deviceModel#g" \
    -e "s#/mnt/SDCARD#$TMP/sd#g" -e "s#/appconfigs#$TMP/app#g" -e "s#/sbin/#$TMP/stub/#g" \
    -e "s#/usr/bin/nohup#nohup#g" "$SHUTDOWN" > "$TMP/_shutdown"
cp "$TMP/_shutdown" "$TMP/shutdown"
shutdown_run() { # the script's name, its argument -> what it did
    rm -f "$TMP/log"
    if [ -n "$shutdown_preload" ]; then
        PATH="$TMP/stub:$PATH" LD_PRELOAD="$shutdown_preload" sh "$TMP/$1" $2 > /dev/null 2>&1
    else
        PATH="$TMP/stub:$PATH" sh "$TMP/$1" $2 > /dev/null 2>&1
    fi
    grep -E '^(killall -9 main|killall -9 smbd|umount -r|reboot|poweroff|sleep 30|su )' "$TMP/log" | tr '\n' ','
}
# The second stage: hung up and sent SIGTERM, it still unmounts and reboots
check "second stage: SIGHUP and SIGTERM do not stop it" \
    test "$(shutdown_run _shutdown -r | cut -d, -f1-4)" = "killall -9 main,killall -9 smbd,umount -r $TMP/sd,reboot "
check "second stage, power off on a Plus: poweroff" \
    sh -c "printf '%s' \"\$1\" | grep -q 'umount -r [^,]*,poweroff ,'" _ "$(shutdown_run _shutdown)"
# The first stage: starts the second without LD_PRELOAD; if that one never
# gets to kill it, it reboots by itself after 30 s
rm -f "$TMP/second_stage"
shutdown_preload=/nonexistent/libpadsp.so
out=$(shutdown_run shutdown -r)
shutdown_preload=
check "first stage: the second stage is started without LD_PRELOAD" \
    sh -c "printf '%s' \"\$1\" | grep -q '^su LD_PRELOAD=none,'" _ "$out"
check "first stage, the second stage killed early: fallback reboot after 30 s" \
    test "$out" = "su LD_PRELOAD=none,sleep 30,reboot ,"
touch "$TMP/second_stage"
check "first stage, second stage running: not started again, left to finish" \
    test "$(shutdown_run shutdown -r)" = "sleep 30,"
rm -f "$TMP/second_stage"
check "first stage, power off on a Plus: fallback poweroff" \
    test "$(shutdown_run shutdown)" = "su LD_PRELOAD=none,sleep 30,poweroff ,"
unset -f shutdown_run
end

# ---- .appsort: Open MainUI 1.2.1 sorts Apps by name and no longer reads it ----

begin no_appsort_flag
check "no migration creates .appsort" \
    sh -c '! grep -rl appsort "$1"' _ "$ROOT/static/build/.tmp_update/script/migration"
check "not shipped in the default configs" \
    test ! -e "$ROOT/static/configs/.tmp_update/config/.appsort"
end

# ---- "Update available!" goes away once the update is installed ----

INSTALLER="$ROOT/static/dist/miyoo/app/.tmp_update/install.sh"

# ---- installer: POWER at the prompt keeps the installer ----

begin installer_prompt_cancel_keeps_the_installer
(
    eval "$(extract_fn "$INSTALLER" prompt_update)"
    # prompt: the answers queued in $TMP/answers, one per call (255 = POWER)
    prompt() {
        _a=$(sed -n 1p "$TMP/answers")
        sed -i 1d "$TMP/answers"
        return "$_a"
    }
    run_installation() { echo "$1 $2" >> "$TMP/installed"; }
    ask() { # answers... -> prints prompt_update's status and what ran
        printf '%s\n' "$@" > "$TMP/answers"
        rm -f "$TMP/installed"
        prompt_update
        echo "$? $(cat "$TMP/installed" 2> /dev/null)"
    }
    ask 255 > "$TMP/r_power"
    ask 0 > "$TMP/r_update"
    ask 2 > "$TMP/r_system"
    ask 1 0 > "$TMP/r_reinstall"
    ask 1 1 255 > "$TMP/r_back_then_power"
    ask 1 1 0 > "$TMP/r_back_then_update"
)
check "POWER: status 1, nothing installed" test "$(cat "$TMP/r_power")" = "1 "
check "Update: status 0" test "$(cat "$TMP/r_update")" = "0 0 0"
check "OS/RetroArch only: status 0" test "$(cat "$TMP/r_system")" = "0 0 1"
check "Reinstall confirmed: status 0" test "$(cat "$TMP/r_reinstall")" = "0 1 0"
check "Reinstall cancelled, then POWER: status 1" test "$(cat "$TMP/r_back_then_power")" = "1 "
check "Reinstall cancelled, then Update: status 0" test "$(cat "$TMP/r_back_then_update")" = "0 0 0"
# main() needs the device (framebuffer, PWM): its MENU branch must clean up
# only after an installation
check "main cleans up only when prompt_update installed something" \
    sh -c "sed -n '/^main() {/,/^}/p' \"$INSTALLER\" | grep -q '^        prompt_update && cleanup\$'"
end

# ---- installer: the extraction's status, read once 7z has ended ----

begin installer_extraction_status_waits_for_7z
unzip_run() { # what the stand-in 7z does -> result
    rm -rf "$TMP/t"
    mkdir -p "$TMP/t/stub" "$TMP/t/sys"
    touch "$TMP/t/pkg.pak"
    case "$1" in
        ok) printf '#!/bin/sh\necho " 50%%"\nsleep 0.2\necho " 99%%"\nexit 0\n' ;;
        fails) printf '#!/bin/sh\necho " 10%%"\nexit 2\n' ;;
        # the shell that waits for 7z ends before it can write the status
        no_status) printf '#!/bin/sh\nkill -9 $PPID\nexit 0\n' ;;
    esac > "$TMP/t/stub/7z"
    chmod +x "$TMP/t/stub/7z"
    (
        eval "$(extract_fn "$INSTALLER" unzip_progress | sed "s#/tmp/#$TMP/t/#g")"
        verify_file() { :; }
        installer_reboot() { echo reboot > "$TMP/t/rebooted"; }
        sysdir=$TMP/t/sys
        PATH="$TMP/t/stub:$PATH"
        unzip_progress "$TMP/t/pkg.pak" "1/1: Updating RedOnion..." /dest > /dev/null 2>&1
        echo returned > "$TMP/t/returned"
    )
    r=""
    [ -f "$TMP/t/returned" ] && r="${r}returned "
    [ -f "$TMP/t/sys/.installFailed" ] && r="${r}failed "
    [ -f "$TMP/t/rebooted" ] && r="${r}reboot "
    grep -q '100%' "$TMP/t/.update_msg" 2> /dev/null && r="${r}100% "
    echo "$r"
}
check "7z succeeds: 100%, the installation goes on" test "$(unzip_run ok)" = "returned 100% "
check "7z fails: installation failed, reboot" test "$(unzip_run fails)" = "failed reboot "
check "no status written: a failure, not a success" test "$(unzip_run no_status)" = "failed reboot "
unset -f unzip_run
end

# ---- installer: the migrations leave a "temp" at the card's root alone ----

begin installer_migrations_keep_a_temp_folder
(
    eval "$(extract_fn "$INSTALLER" run_migration_scripts | sed "s#/tmp/#$TMP/tmp/#g")"
    sysdir=$TMP/sys
    mkdir -p "$sysdir/script/migration" "$sysdir/config" "$TMP/tmp" "$TMP/root/temp"
    echo photo > "$TMP/root/temp/keep.txt"
    for id in 00002 00001; do
        printf '#!/bin/sh\necho %s >> "%s/ran"\n' "$id" "$TMP" > "$sysdir/script/migration/${id}_test.sh"
    done
    cd "$TMP/root"   # install_configs leaves the card's root as the working directory
    run_migration_scripts > /dev/null 2>&1
)
check "the user's temp folder is still there" test -f "$TMP/root/temp/keep.txt"
check "both migrations ran, in order" test "$(cat "$TMP/ran" 2> /dev/null | tr '\n' ' ')" = "00001 00002 "
check "the state is the last one" test "$(cat "$TMP/sys/config/migration_state" 2> /dev/null)" = 00002
check "no list left in /tmp" test -z "$(ls "$TMP/tmp")"
# The state is written beside it and synced before the rename (power
# cuts): a sync stub notes the state in place each time it runs
(
    eval "$(extract_fn "$INSTALLER" run_migration_scripts | sed "s#/tmp/#$TMP/tmp/#g")"
    sysdir=$TMP/sys2
    mkdir -p "$sysdir/script/migration" "$sysdir/config" "$TMP/syncbin"
    printf '#!/bin/sh\ncat "%s" 2> /dev/null || echo none\n' "$sysdir/config/migration_state" > "$TMP/syncbin/sync"
    chmod +x "$TMP/syncbin/sync"
    printf '#!/bin/sh\n' > "$sysdir/script/migration/00001_test.sh"
    cd "$TMP/root"
    PATH="$TMP/syncbin:$PATH"
    run_migration_scripts 2> /dev/null | grep -e '^none$' -e '^00001$' > "$TMP/synced"
)
check "synced while the old state is still in place" test "$(head -1 "$TMP/synced")" = none
check "then the new state, no temporary file left" sh -c '[ "$(cat "$1")" = 00001 ] && [ ! -e "$1.tmp" ]' _ "$TMP/sys2/config/migration_state"
end

# ---- an update made with Guest Mode on keeps the guest's profile ----

begin installer_configs_keep_guest_mode
(
    eval "$(extract_fn "$INSTALLER" install_configs | sed "s#/mnt/SDCARD#$TMP/sd#g")"
    sysdir=$TMP/sd/.tmp_update
    mkdir -p "$sysdir/config" "$TMP/sd/Saves/CurrentProfile/config" "$TMP/stub"
    touch "$sysdir/config/configs.pak"
    echo '{}' > "$sysdir/config/keymap.json"
    printf '#!/bin/sh\necho "$*" >> "%s/7z_args"\n' "$TMP" > "$TMP/stub/7z"
    chmod +x "$TMP/stub/7z"
    PATH="$TMP/stub:$PATH"
    cd "$TMP"
    install_configs 0 > /dev/null 2>&1   # Guest Mode off
    install_configs 1 > /dev/null 2>&1
    mkdir -p "$TMP/sd/Saves/MainProfile" # Guest Mode on
    install_configs 0 > /dev/null 2>&1
    install_configs 1 > /dev/null 2>&1
)
check "Guest Mode off: everything extracted (update)" test "$(sed -n 1p "$TMP/7z_args")" = "x -aos $TMP/sd/.tmp_update/config/configs.pak"
check "Guest Mode off: everything extracted (reinstall)" test "$(sed -n 2p "$TMP/7z_args")" = "x -aoa $TMP/sd/.tmp_update/config/configs.pak"
check "Guest Mode on: no GuestProfile (update)" test "$(sed -n 3p "$TMP/7z_args")" = "x -aos $TMP/sd/.tmp_update/config/configs.pak -x!Saves/GuestProfile"
check "Guest Mode on: no GuestProfile (reinstall)" test "$(sed -n 4p "$TMP/7z_args")" = "x -aoa $TMP/sd/.tmp_update/config/configs.pak -x!Saves/GuestProfile"
end

begin installer_keeps_the_x_and_y_choice
# "B button" for X and "A button" for Y are stored as "" by Tweaks: an
# update set them back to Search and GLO
(
    eval "$(extract_fn "$INSTALLER" install_configs | sed "s#/mnt/SDCARD#$TMP/sd#g")"
    sysdir=$TMP/sd/.tmp_update
    mkdir -p "$sysdir/config" "$TMP/stub"
    touch "$sysdir/config/configs.pak"
    printf '{\n    "mainui_button_x": "",\n    "mainui_button_y": ""\n}\n' > "$sysdir/config/keymap.json"
    printf '#!/bin/sh\n:\n' > "$TMP/stub/7z"
    chmod +x "$TMP/stub/7z"
    PATH="$TMP/stub:$PATH"
    cd "$TMP"
    install_configs 0 > /dev/null 2>&1
)
check "X stays on B button" grep -q '"mainui_button_x": ""' "$TMP/sd/.tmp_update/config/keymap.json"
check "Y stays on A button" grep -q '"mainui_button_y": ""' "$TMP/sd/.tmp_update/config/keymap.json"
check "nothing left at the card's root" test ! -e "$TMP/temp_keymap.json"
check "a fresh install gets Search and GLO (default keymap.json)" \
    grep -q '"mainui_button_x": "app:Search"' "$ROOT/static/configs/.tmp_update/config/keymap.json"
end

# ---- Guest profile: the main profile's emulator settings (Veuks) ----

begin guest_copy_settings
GCS="$ROOT/static/build/.tmp_update/script/guest_copy_settings.sh"
S=$TMP/Saves
gcs_tree() { # main and guest folder names
    rm -rf "$S"
    mkdir -p "$S/$1/config/Gambatte" "$S/$1/config/remaps/Gambatte" "$S/$1/saves" "$S/$2/config/Old" "$S/$2/saves"
    echo main > "$S/$1/config/Gambatte/Gambatte.opt"
    echo remap > "$S/$1/config/remaps/Gambatte/Gambatte.rmp"
    echo mainsave > "$S/$1/saves/game.srm"
    echo guestsave > "$S/$2/saves/game.srm"
    echo old > "$S/$2/config/Old/Old.cfg"
}
gcs() { PATH="${1:+$1:}$PATH" SAVES_DIR=$S sh "$GCS" > /dev/null 2>&1; rc=$?; }
gcs_tree CurrentProfile GuestProfile
gcs
check "main profile on: copied (0)" test $rc -eq 0
check "core options and remaps in the Guest" test "$(cat "$S/GuestProfile/config/Gambatte/Gambatte.opt")" = main -a -f "$S/GuestProfile/config/remaps/Gambatte/Gambatte.rmp"
check "the Guest's old settings replaced" test ! -e "$S/GuestProfile/config/Old"
check "the saves stay apart" test "$(cat "$S/GuestProfile/saves/game.srm")" = guestsave -a "$(cat "$S/CurrentProfile/saves/game.srm")" = mainsave
check "no temporary folder left" test ! -e "$S/GuestProfile/config.new" -a ! -e "$S/GuestProfile/config.old"
gcs_tree MainProfile CurrentProfile
gcs
check "Guest on: copied into the current profile" test $rc -eq 0 -a "$(cat "$S/CurrentProfile/config/Gambatte/Gambatte.opt")" = main
check "Guest on: the main profile untouched" test "$(cat "$S/MainProfile/config/Gambatte/Gambatte.opt")" = main
# An update made with the Guest on leaves an empty GuestProfile
gcs_tree MainProfile CurrentProfile
mkdir -p "$S/GuestProfile/config/Default"
gcs
check "a leftover GuestProfile beside MainProfile: the main one's settings, not the Guest's to it" \
    test $rc -eq 0 -a "$(cat "$S/CurrentProfile/config/Gambatte/Gambatte.opt")" = main -a -d "$S/GuestProfile/config/Default" -a ! -e "$S/GuestProfile/config/Gambatte"
rm -rf "$S"; mkdir -p "$S/CurrentProfile/config"
gcs
check "no Guest profile: 1, nothing made" test $rc -eq 1 -a ! -e "$S/GuestProfile"
rm -rf "$S"; mkdir -p "$S/CurrentProfile" "$S/GuestProfile/config/Old"
gcs
check "a main profile without settings: 3, the Guest's as they were" test $rc -eq 3 -a -d "$S/GuestProfile/config/Old"
# A full card: cp fails half way
mkdir -p "$TMP/full" "$TMP/cut"
printf '#!/bin/sh\nmkdir -p "$3/half"\nexit 1\n' > "$TMP/full/cp"
chmod +x "$TMP/full/cp"
gcs_tree CurrentProfile GuestProfile
gcs "$TMP/full"
check "a copy that fails: 2, the Guest's as they were, nothing left" \
    test $rc -eq 2 -a "$(cat "$S/GuestProfile/config/Old/Old.cfg")" = old -a ! -e "$S/GuestProfile/config.new"
# The second rename does not happen: put back
printf '#!/bin/sh\ncase "$1" in *config.new) exit 1 ;; esac\nexec %s "$@"\n' "$(command -v mv)" > "$TMP/cut/mv"
chmod +x "$TMP/cut/mv"
gcs_tree CurrentProfile GuestProfile
gcs "$TMP/cut"
check "the new settings not put in place: the old ones back" \
    test $rc -eq 2 -a "$(cat "$S/GuestProfile/config/Old/Old.cfg")" = old -a ! -e "$S/GuestProfile/config.old"
# Turned off between the two renames, then run again with nothing to copy
gcs_tree CurrentProfile GuestProfile
mv "$S/GuestProfile/config" "$S/GuestProfile/config.old"
mv "$S/CurrentProfile/config" "$TMP/away"
gcs
check "cut off between the renames: the Guest's settings back at the next run" test "$(cat "$S/GuestProfile/config/Old/Old.cfg")" = old
unset -f gcs_tree gcs
end

begin guest_mode_switch_decides_by_the_parked_main_profile
GUEST_APP="$ROOT/static/packages/App/Guest Mode/App/Guest_Mode"
mkdir -p "$TMP/stub"
# jq: -r prints the theme; otherwise the file unchanged
printf '#!/bin/sh\nif [ "$1" = -r ]; then echo "%s/sd/Themes/T/"; else for a; do :; done; cat "$a"; fi\n' "$TMP" > "$TMP/stub/jq"
printf '#!/bin/sh\necho "infoPanel $*" >> "%s/log"\n' "$TMP" > "$TMP/stub/infoPanel"
printf '#!/bin/sh\n:\n' > "$TMP/stub/themeSwitcher"
chmod +x "$TMP"/stub/*
guest_before=:
guest_switch() { # the profiles before (folder=who, ...) -> after, and the status
    rm -rf "$TMP/sd" "$TMP/log"
    mkdir -p "$TMP/sd/App/Guest_Mode/data" "$TMP/sd/Roms" "$TMP/sd/Themes/T"
    for f in launch.sh data/configON.json data/configOFF.json; do
        sed "s#/mnt/SDCARD#$TMP/sd#g; s#/tmp/rtc_available#$TMP/rtc#g" "$GUEST_APP/$f" > "$TMP/sd/App/Guest_Mode/$f"
    done
    touch "$TMP/rtc"
    echo '{"theme":"x"}' > "$TMP/sd/system.json"
    for p; do
        mkdir -p "$TMP/sd/Saves/${p%=*}/lists" "$TMP/sd/Saves/${p%=*}/theme"
        echo "${p#*=}" > "$TMP/sd/Saves/${p%=*}/who"
    done
    $guest_before
    (cd "$TMP/sd/App/Guest_Mode" && PATH="$TMP/stub:$PATH" sh ./launch.sh > /dev/null 2>&1)
    rc=$?
    for d in "$TMP"/sd/Saves/*; do
        [ -d "$d" ] || continue
        w=$(cat "$d/who" 2> /dev/null)
        [ -d "$d/CurrentProfile" ] && w="$w+inside:$(cat "$d/CurrentProfile/who")"
        n=${d##*/}
        case "$n" in GuestProfile-unused-*) n=GuestProfile-unused ;; esac
        echo "$n=$w"
    done | LC_ALL=C sort | tr '\n' ','
    echo "rc=$rc"
}
check "main on: the guest's profile becomes current" \
    test "$(guest_switch CurrentProfile=main GuestProfile=guest)" = "CurrentProfile=guest,MainProfile=main,rc=0"
# "Guest follows main settings" (Tweaks): the copy, only with it on and only
# towards the Guest. The script is a stand-in: it says who is where
guest_follow() { mkdir -p "$TMP/sd/.tmp_update/config" "$TMP/sd/.tmp_update/script"; echo "echo \"copy to \$(cat '$TMP/sd/Saves/GuestProfile/who' 2> /dev/null)\" >> '$TMP/log'" > "$TMP/sd/.tmp_update/script/guest_copy_settings.sh"; }
guest_follow_on() { guest_follow; : > "$TMP/sd/.tmp_update/config/.guestFollowsMain"; }
guest_before=guest_follow_on
guest_switch CurrentProfile=main GuestProfile=guest > /dev/null
check "Guest follows main: the settings copied before the switch" test "$(cat "$TMP/log" 2> /dev/null)" = "copy to guest"
guest_switch CurrentProfile=guest MainProfile=main > /dev/null
check "going back to the main profile: no copy" test ! -e "$TMP/log"
guest_before=guest_follow
guest_switch CurrentProfile=main GuestProfile=guest > /dev/null
check "Guest follows main off: no copy" test ! -e "$TMP/log"
guest_before=:
check "guest on: the owner's profile comes back" \
    test "$(guest_switch CurrentProfile=guest MainProfile=main)" = "CurrentProfile=main,GuestProfile=guest,rc=0"
check "guest on, an empty GuestProfile left by an update: kept aside, nothing nested" \
    test "$(guest_switch CurrentProfile=guest MainProfile=main GuestProfile=empty)" = "CurrentProfile=main,GuestProfile-unused=empty,GuestProfile=guest,rc=0"
check "no guest profile at all: nothing changed" \
    test "$(guest_switch CurrentProfile=main)" = "CurrentProfile=main,rc=1"
check "no guest profile at all: a message" grep -q '^infoPanel --title Guest Mode' "$TMP/log"
# The favourites and recents were removed also when their copy had failed
guest_lists() { echo mine > "$TMP/sd/Roms/favourite.json"; }
guest_no_copy() { guest_lists; rmdir "$TMP/sd/Saves/CurrentProfile/lists"; echo x > "$TMP/sd/Saves/CurrentProfile/lists"; }
guest_no_folder() { guest_lists; rmdir "$TMP/sd/Saves/CurrentProfile/lists"; }
guest_before=guest_lists
check "lists: the profiles change" test "$(guest_switch CurrentProfile=main GuestProfile=guest)" = "CurrentProfile=guest,MainProfile=main,rc=0"
check "lists: put away with the owner's profile" test "$(cat "$TMP/sd/Saves/MainProfile/lists/favourite.json")" = mine -a ! -e "$TMP/sd/Roms/favourite.json"
guest_before=guest_no_folder
guest_switch CurrentProfile=main GuestProfile=guest > /dev/null
check "lists: their folder made when missing" test "$(cat "$TMP/sd/Saves/MainProfile/lists/favourite.json")" = mine
guest_before=guest_no_copy
check "lists not copied: nothing changed" test "$(guest_switch CurrentProfile=main GuestProfile=guest)" = "CurrentProfile=main,GuestProfile=guest,rc=1"
check "lists not copied: still there" test "$(cat "$TMP/sd/Roms/favourite.json" 2> /dev/null)" = mine
check "lists not copied: a message" grep -q '^infoPanel --title Guest Mode' "$TMP/log"
# jq writes nothing (full card): system.json was replaced by an empty file
guest_before=:
printf '#!/bin/sh\nif [ "$1" = -r ]; then echo "%s/sd/Themes/T/"; fi\n' "$TMP" > "$TMP/stub/jq"
guest_switch CurrentProfile=main GuestProfile=guest > /dev/null
check "jq writes nothing: system.json as it was" test "$(cat "$TMP/sd/system.json")" = '{"theme":"x"}'
unset -f guest_switch guest_lists guest_no_copy guest_no_folder
unset guest_before
end

begin update_flag_cleared_after_update
check "installer removes .updateAvailable" \
    sh -c "sed -n '/^run_installation() {/,/^}/p' \"$INSTALLER\" | grep -q 'rm -f /mnt/SDCARD/.tmp_update/.updateAvailable'"
check "OTA check removes it when up to date" \
    sh -c "sed -n '/^main() {/,/^}/p' \"$OTA\" | grep -c 'rm -f \"\$sysdir/.updateAvailable\"' | grep -q '^2$'"
# Run the real check mode: up to date drops the flag, newer release sets it.
eval "$(extract_fn "$OTA" main)"
ip() { echo "1.0.0.0 via 10.0.0.1 dev wlan0 src 10.0.0.2"; }
sysdir=$TMP
touch "$TMP/.updateAvailable"
get_release_info() { return 1; }
(cmd=check; main) > /dev/null 2>&1
check "boot check, up to date: flag removed" test ! -e "$TMP/.updateAvailable"
get_release_info() { return 0; }
(cmd=check; main) > /dev/null 2>&1
check "boot check, newer release: flag set" test -e "$TMP/.updateAvailable"
unset -f ip get_release_info main
end

# ---- cue_gen.sh: one CUE per game, next to its files (#264) ----

CUEGEN="$ROOT/static/build/.tmp_update/script/cue_gen.sh"

begin cue_gen_writes_valid_cues
mkdir -p "$TMP/PS/Alpha Game" "$TMP/PS/Beta Game" "$TMP/SEGACD"
for f in "PS/Flat Game (Track 1).bin" "PS/Flat Game (Track 2).bin" "PS/Flat Game (Track 10).bin" \
    "PS/Alpha Game/Alpha Game.bin" "PS/Beta Game/Beta Game (Track 01).bin" \
    "PS/Beta Game/Beta Game (Track 02).bin" "PS/Hack [T-En] (Track 1).bin" \
    "PS/Hack [T-En] (Track 2).bin" "PS/Novastorm (USA) (Disc 1).bin" \
    "PS/Novastorm (USA) (Disc 2).bin" "SEGACD/Kept (USA) (Track 1).bin" \
    "PS/Region (Track 01) (Japan).bin" "PS/Region (Track 02) (Japan).bin" \
    "PS/Region (Track 01) (USA).bin" "PS/Region (Track 02) (USA).bin"; do
    : > "$TMP/$f"
done
echo ORIGINAL > "$TMP/SEGACD/Kept (USA).cue"
rootdir=$TMP sh "$CUEGEN" "PS SEGACD" > "$TMP/cue_gen.log" 2>&1
cues=$(cd "$TMP" && find PS SEGACD -name '*.cue' | sort | tr '\n' '|')
check "one CUE per game, in the game's folder" test "$cues" = \
    "PS/Alpha Game/Alpha Game.cue|PS/Beta Game/Beta Game.cue|PS/Flat Game.cue|PS/Hack [T-En].cue|PS/Novastorm (USA) (Disc 1).cue|PS/Novastorm (USA) (Disc 2).cue|PS/Region (Japan).cue|PS/Region (USA).cue|SEGACD/Kept (USA).cue|"
check "FILE is the bare file name" grep -q '^FILE "Beta Game (Track 02).bin" BINARY$' "$TMP/PS/Beta Game/Beta Game.cue"
check "no folder in any FILE" test -z "$(grep -h '^FILE "[^"]*/' "$TMP"/PS/*.cue "$TMP"/PS/*/*.cue)"
check "tracks in numeric order (10 after 2)" test "$(grep -o 'TRACK [0-9]*' "$TMP/PS/Flat Game.cue" | tr '\n' ' ')" = "TRACK 01 TRACK 02 TRACK 10 "
check "track 1 is data, the others audio" test "$(grep -o 'TRACK [0-9]* [A-Z0-9/]*' "$TMP/PS/Flat Game.cue" | tr '\n' ' ')" = "TRACK 01 MODE1/2352 TRACK 02 AUDIO TRACK 10 AUDIO "
check "an audio track has its 2 s pregap" test "$(grep -c '^        INDEX 01 00:02:00$' "$TMP/PS/Flat Game.cue")" -eq 2
check "square brackets keep track 1" grep -q '^FILE "Hack \[T-En\] (Track 1).bin" BINARY$' "$TMP/PS/Hack [T-En].cue"
check "each disc gets its own CUE" test "$(grep -c '^FILE' "$TMP/PS/Novastorm (USA) (Disc 2).cue")" -eq 1
check "existing CUE left untouched" test "$(cat "$TMP/SEGACD/Kept (USA).cue")" = ORIGINAL
check "no CUE without a name" test -z "$(find "$TMP" -name '.cue')"
# Region after the track: the four files sort Japan 1, USA 1, Japan 2,
# USA 2 (review of #270 by @yuruyang).
check "region after the track: both tracks in each CUE" test \
    "$(grep -c '^FILE "Region (Track 0[12]) (Japan).bin"' "$TMP/PS/Region (Japan).cue")-$(grep -c '^FILE "Region (Track 0[12]) (USA).bin"' "$TMP/PS/Region (USA).cue")" = 2-2
check "region after the track: nothing skipped" test -z "$(grep '^SKIP' "$TMP/cue_gen.log" | grep -v 'Kept (USA)')"
check "totals reported" grep -q '^8 cue files created$' "$TMP/cue_gen.log"
end

# ---- runtime.sh: LOADING/SAVING screen per Tweaks setting ----

eval "$(extract_fn "$RUNTIME" show_launch_screen)"

begin launch_screen_follows_tweaks_setting
sysdir=$TMP
mkdir -p "$TMP/config/display"
infoPanel() { echo "infoPanel $*" >> "$TMP/calls"; }
bootScreen() { echo "bootScreen $*" >> "$TMP/calls"; }
touch() { echo "touch $*" >> "$TMP/calls"; }
show_launch_screen LOADING; wait
check "no setting: popup with the message, as in Onion" has_line "$TMP/calls" 'infoPanel --message LOADING --persistent --romscreen'
rm -f "$TMP/calls"
echo 1 > "$TMP/config/display/launchScreen"
show_launch_screen SAVING; wait
check "full screen: screenshot without message" has_line "$TMP/calls" 'infoPanel --persistent --romscreen'
check "full screen: dismissed like the popup" has_line "$TMP/calls" 'touch /tmp/dismiss_info_panel'
rm -f "$TMP/calls"
echo 2 > "$TMP/config/display/launchScreen"
show_launch_screen LOADING; wait
check "black: screen cleared, no infoPanel" test "$(cat "$TMP/calls")" = "bootScreen clear"
rm -f "$TMP/calls"
echo 3 > "$TMP/config/display/launchScreen"
show_launch_screen SAVING; wait
check "full popup: message without screenshot" has_line "$TMP/calls" 'infoPanel --message SAVING --persistent'
check "full popup: dismissed like the popup" has_line "$TMP/calls" 'touch /tmp/dismiss_info_panel'
# Saved Games: the GameSwitcher screenshot is not the state being loaded.
rm -f "$TMP/calls"
rm -f "$TMP/config/display/launchScreen"
show_launch_screen LOADING no_screenshot; wait
check "Saved Games, no setting: message without screenshot" test "$(grep -c infoPanel "$TMP/calls")-$(grep -c 'infoPanel --message LOADING --persistent$' "$TMP/calls")" = 1-1
rm -f "$TMP/calls"
echo 0 > "$TMP/config/display/launchScreen"
show_launch_screen LOADING no_screenshot; wait
check "Saved Games, screenshot + message: message only" has_line "$TMP/calls" 'infoPanel --message LOADING --persistent'
rm -f "$TMP/calls"
echo 1 > "$TMP/config/display/launchScreen"
show_launch_screen LOADING no_screenshot; wait
check "Saved Games, screenshot only: black screen" test "$(cat "$TMP/calls")" = "bootScreen clear"
rm -f "$TMP/calls"
echo 2 > "$TMP/config/display/launchScreen"
show_launch_screen LOADING no_screenshot; wait
check "Saved Games, black: still black" test "$(cat "$TMP/calls")" = "bootScreen clear"
rm -f "$TMP/calls"
echo 3 > "$TMP/config/display/launchScreen"
show_launch_screen LOADING no_screenshot; wait
check "Saved Games, message only: unchanged" has_line "$TMP/calls" 'infoPanel --message LOADING --persistent'
# None (robcodedev, beta 6): nothing shown, the screen stays as it was
rm -f "$TMP/calls"
echo 4 > "$TMP/config/display/launchScreen"
show_launch_screen LOADING; wait
show_launch_screen SAVING; wait
show_launch_screen LOADING no_screenshot; wait
check "None: nothing shown, nothing to dismiss (Saved Games too)" test ! -s "$TMP/calls"
check "None in Tweaks, last; the others named by what they show" grep -q '.value_labels = {"Picture + text", "Picture only", "Black", "Text only", "None"}' "$ROOT/src/tweaks/menus.h"
check "None when saving (keymon) and in the GameSwitcher" sh -c "grep -A1 'case 4:' '$ROOT/src/keymon/menuButtonAction.h' | grep -q 'break;' && grep -q 'if (settings.launch_screen == 4)' '$ROOT/src/gameSwitcher/gs_render.h'"
rm -f "$TMP/calls"
echo 0 > "$TMP/config/display/launchScreen"
show_launch_screen LOADING ""; wait
check "empty second argument: screenshot as before" has_line "$TMP/calls" 'infoPanel --message LOADING --persistent --romscreen'
check "LOADING passes the Saved Games choice" grep -q 'show_launch_screen "LOADING" "$launch_screen_shot"' "$RUNTIME"
check "SAVING keeps the screenshot" grep -q '^[[:space:]]*show_launch_screen "SAVING"$' "$RUNTIME"
check "Saved Games: flag from MainUI, not keymon's resume" grep -q '\[ -f /tmp/force_auto_load_state \] && \[ ! -f /tmp/resume_last_game \]' "$RUNTIME"
check "Saved Games: read before the core override removes the flag" test \
    "$(grep -n 'launch_screen_shot="no_screenshot"' "$RUNTIME" | cut -d: -f1)" -lt "$(grep -n 'override_game_core "$romcfgpath"' "$RUNTIME" | cut -d: -f1)"
check "keymon's resume marks itself" grep -q 'temp_flag_set("resume_last_game", true)' "$ROOT/src/common/system/state.h"
check "both screens use it" test "$(grep -c 'show_launch_screen "\(LOADING\|SAVING\)"' "$RUNTIME")" -eq 2
check "no direct LOADING/SAVING infoPanel left" sh -c "! grep -q 'infoPanel --message \"\(LOADING\|SAVING\)\"' \"$RUNTIME\""
unset -f infoPanel bootScreen touch show_launch_screen
end

# The app icons of the theme follow every colour: made by accentgen (a
# stand-in here) in the theme's icons/app, .accent saying their colour
begin accent_app_icons_applied
AC="$ROOT/static/build/.tmp_update/script/accent_color.sh"
RES="$ROOT/static/build/.tmp_update/res/accent"
TH="$TMP/sd/Themes/Silky RedOnion"
IC="$TH/icons/app"
mkdir -p "$TH/skin" "$TMP/sd/Themes/Other/skin" "$TMP/sys/config/display" "$TMP/ov" "$TMP/bin" "$TMP/t"
cp -r "$ROOT/static/build/Themes/Silky RedOnion/icons" "$TH/"
echo mine > "$IC/my own.png"
mkdir -p "$TMP/sd/Themes/Other/icons/app"
echo author > "$TMP/sd/Themes/Other/icons/app/tweaks.png"
{
    echo '#!/bin/sh'
    echo "echo \"\$*\" >> '$TMP/gen_calls'"
    echo "[ -f '$TMP/gen_fail' ] && exit 1"
    echo 'mkdir -p "$6/icons/app"'
    echo 'for f in "$4"/icons/app/*.png; do echo "$1" > "$6/icons/app/${f##*/}"; done'
} > "$TMP/bin/accentgen"
chmod +x "$TMP/bin/accentgen"
ic() { printf '{\n\t"theme":\t"%s/sd/Themes/%s/"\n}\n' "$TMP" "$1" > "$TMP/system.json"; echo "$2" > "$TMP/sys/config/display/accentColor"
    TMPDIR="$TMP/t" SDROOT="$TMP/sd" SYSDIR="$TMP/sys" ACCENT_RES="$RES" OVERRIDES="$TMP/ov" SYSTEM_JSON="$TMP/system.json" ACCENTGEN="$TMP/bin/accentgen" PNGRESIZE=/none PNGSCALE=/none sh "$AC" > /dev/null 2>&1; }
calls() { if [ -f "$TMP/gen_calls" ]; then wc -l < "$TMP/gen_calls" | tr -d ' '; else echo 0; fi; }
iset=$(sed -n '1s/^# set //p' "$RES/icons.txt")
check "shipped red, and marked so" test "$(cat "$ROOT/static/build/Themes/Silky RedOnion/icons/app/.accent")" = "9E2C45 $iset"
ic "Silky RedOnion" 0
check "red: nothing to make" test "$(calls)" -eq 0
ic "Silky RedOnion" 1
check "blue: the icons in blue" test "$(cat "$IC/tweaks.png")" = 1F6AD6
check "marked with the colour and the set" test "$(cat "$IC/.accent")" = "1F6AD6 $iset"
check "an icon that is not the theme's stays" test "$(cat "$IC/my own.png")" = mine
check "nothing left in /tmp" test -z "$(ls "$TMP/t")"
ic "Silky RedOnion" 1
check "every boot: not made again" test "$(calls)" -eq 1
ic Other 2
check "another theme: these follow the colour chosen too" test "$(cat "$IC/tweaks.png")" = "$(sed -n '/^#/d;/./p' "$RES/palette.txt" | sed -n 3p | cut -d' ' -f2)"
check "that theme's own icons as its author made them" test "$(cat "$TMP/sd/Themes/Other/icons/app/tweaks.png")" = author
n=$(calls)
ic Other 2
check "another theme, every boot: not made again" test "$(calls)" -eq "$n"
ic "Silky by DiMo" 0
check "a theme with a colour of its own, red chosen: red, not that one" cmp -s "$ROOT/static/build/Themes/Silky RedOnion/icons/app/tweaks.png" "$IC/tweaks.png"
mv "$TH" "$TMP/away"
ic Other 1
check "Silky RedOnion not on the card: no folder made for it" test ! -e "$TH"
mv "$TMP/away" "$TH"
ic "Silky RedOnion" 1
n=$(calls)
rm -f "$IC/.accent"
ic "Silky RedOnion" 1
check "cut short (no mark): made again" test "$(calls)" -eq $((n + 1))
cp "$ROOT/static/build/Themes/Silky RedOnion/icons/app/"*.png "$ROOT/static/build/Themes/Silky RedOnion/icons/app/.accent" "$IC/"
ic "Silky RedOnion" 1
check "red again after an update: made again" test "$(cat "$IC/tweaks.png")" = 1F6AD6
: > "$TMP/gen_fail"
ic "Silky RedOnion" 2
check "accentgen failing: the icons as they were" test "$(cat "$IC/tweaks.png")" = 1F6AD6
check "and still marked as they are" test "$(cat "$IC/.accent")" = "1F6AD6 $iset"
ic "Silky RedOnion" 0
check "red: the originals back, no program needed" cmp -s "$ROOT/static/build/Themes/Silky RedOnion/icons/app/tweaks.png" "$IC/tweaks.png"
end

begin custom_accent_made_on_the_console
# Tweaks > Look and feel > Custom color... (4.6.2): accentColor 99, the
# colour in accentCustom. accentgen (here a stand-in: the shades worked
# out from the colour, gold's pictures for the pictures) makes its
# pictures in config/accent-custom, kept by updates, only when the colour
# or files.txt's set changes; its shades kept in accentCustomPalette.
AC="$ROOT/static/build/.tmp_update/script/accent_color.sh"
RES="$ROOT/static/build/.tmp_update/res/accent"
RGUI="$TMP/sd/RetroArch/.retroarch/assets/rgui/Onion.cfg"
CD="$TMP/sys/config/accent-custom"
mkdir -p "$TMP/sd/Themes/Silky RedOnion/skin" "$TMP/sd/Themes/Other/skin" "$TMP/sys/config/display" "$TMP/ov" "$TMP/bin" "${RGUI%/*}"
printf 'rgui_title_color = "0xFFc43b59"\n' > "$RGUI"
silky_json() { printf '{\n\t"theme":\t"%s/sd/Themes/%s/"\n}\n' "$TMP" "$1" > "$TMP/system.json"; }
{
    echo '#!/bin/sh'
    echo "echo \"\$*\" >> '$TMP/gen_calls'"
    echo 'if [ "$1" = --palette ]; then'
    echo '    echo "$2 F$(echo "$2" | cut -c2-) 000000"'
    echo '    exit 0'
    echo 'fi'
    echo "[ -f '$TMP/gen_fail' ] && { mkdir -p \"\$6/skin\"; : > \"\$6/skin/half.png\"; exit 1; }"
    echo "mkdir -p \"\$6\" && cp -r '$RES/gold/.' \"\$6/\""
} > "$TMP/bin/accentgen"
chmod +x "$TMP/bin/accentgen"
ac() { SDROOT="$TMP/sd" SYSDIR="$TMP/sys" ACCENT_RES="$RES" OVERRIDES="$TMP/ov" SYSTEM_JSON="$TMP/system.json" ACCENTGEN="$TMP/bin/accentgen" PNGRESIZE=/none PNGSCALE=/none sh "$AC" "$@" > /dev/null 2>&1; }
calls() { if [ -f "$TMP/gen_calls" ]; then wc -l < "$TMP/gen_calls" | tr -d ' '; else echo 0; fi; }
title() { sed -n 's/^rgui_title_color = "\(.*\)"$/\1/p' "$RGUI"; }
set_id=$(sed -n '1s/^# set //p' "$RES/files.txt")
silky_json "Silky RedOnion"
echo 99 > "$TMP/sys/config/display/accentColor"
ac
check "Custom with no colour saved: red" test "$(cat "$TMP/sys/config/display/accentRGB")" = "9E2C45 D65670 782036"
check "and nothing made" test "$(calls)" -eq 0
echo "#zz1234" > "$TMP/sys/config/display/accentCustom"
ac
check "a colour that is not RRGGBB: red" test "$(cat "$TMP/sys/config/display/accentRGB")" = "9E2C45 D65670 782036"
echo 123456 > "$TMP/sys/config/display/accentCustom"
ac
check "Custom: its shades for the programs" test "$(cat "$TMP/sys/config/display/accentRGB")" = "123456 F23456 000000"
check "kept with the colour they are for" test "$(cat "$TMP/sys/config/display/accentCustomPalette")" = "123456 123456 F23456 000000"
check "its pictures made, with the colour and the set they are for" test "$(cat "$CD/.made")" = "123456 $set_id"
check "from the recipe, the theme, red and the editor's sources" grep -qF "123456 $RES/editor/recipe.txt $TMP/sd/Themes/Silky RedOnion $RES/red $RES/editor $CD.new" "$TMP/gen_calls"
check "copied into the overrides as a colour's" cmp -s "$CD/skin/bg-list-s.png" "$TMP/ov/skin/bg-list-s.png"
check "listed as ours" grep -q '^skin/bg-list-s.png$' "$TMP/ov/.accent_files"
check "the RetroArch title in its light shade" test "$(title)" = 0xFFF23456
n=$(calls)
ac
check "every boot: nothing made again" test "$(calls)" -eq "$n"
echo 4 > "$TMP/sys/config/display/themeStyle"
ac
check "a style: its pictures from the Custom ones" cmp -s "$CD/dark/skin/background.png" "$TMP/ov/skin/background.png"
check "still not made again" test "$(calls)" -eq "$n"
echo 0 > "$TMP/sys/config/display/themeStyle"
echo 654321 > "$TMP/sys/config/display/accentCustom"
ac
check "another colour: made again" test "$(cat "$CD/.made")" = "654321 $set_id"
check "its shades" test "$(cat "$TMP/sys/config/display/accentRGB")" = "654321 F54321 000000"
check "the title in the colour before (not in palette.txt) is ours: the new shade" test "$(title)" = 0xFFF54321
check "no folder left half made" test ! -e "$CD.new"
: > "$TMP/gen_fail"
echo ABCDEF > "$TMP/sys/config/display/accentCustom"
ac
check "accentgen failing: red, the old colour's pictures not used" test ! -e "$TMP/ov/skin/bg-list-s.png"
check "red for the RetroArch title" test "$(title)" = 0xFFc43b59
check "the half-made folder removed" test ! -e "$CD.new"
# every game left ran it again, for seconds, with the card full
n=$(calls)
ac
check "failed: not tried again at every return to the menu" test "$(sed -n "$((n + 1)),\$p" "$TMP/gen_calls" | grep -vc -- --palette)" = 0
rm -f "$TMP/gen_fail" "$CUSTOM_FAILED"
check "Tweaks forgets the failure when a colour is chosen" sh -c "sed -n '/^void accent_applyPending/,/^}/p' '$ROOT/src/tweaks/actions.h' | grep -q 'remove(\"/tmp/accent_custom_failed\")'"
ac
check "it worked: the note removed" test ! -e "$CUSTOM_FAILED"
check "the next time it works: made" test "$(cat "$CD/.made")" = "ABCDEF $set_id"
check "and copied" test -e "$TMP/ov/skin/bg-list-s.png"
# cut short after the old folder was removed, before the new one took its
# place: made again
rm -rf "$CD"
n=$(calls)
ac
check "the folder missing: made again" test "$(calls)" -gt "$n" -a -f "$CD/.made"
# a colour of palette.txt without its folder (Scarlet): made the same way
echo 15 > "$TMP/sys/config/display/accentColor"
scarlet=$(grep '^scarlet ' "$RES/palette.txt" | cut -d' ' -f2-)
n=$(calls)
ac
check "Scarlet: its pictures made" test "$(cat "$CD/.made")" = "${scarlet%% *} $set_id"
check "with palette.txt's shades, none worked out" test "$(cat "$TMP/sys/config/display/accentRGB")" = "$scarlet" -a -z "$(sed -n "$((n + 1)),\$p" "$TMP/gen_calls" | grep -- --palette)"
check "Custom's own shades kept" grep -q '^ABCDEF ' "$TMP/sys/config/display/accentCustomPalette"
check "the RetroArch title in its light shade" test "$(title)" = "0xFF$(echo "$scarlet" | cut -d' ' -f2)"
n=$(calls)
ac
check "every boot: not made again" test "$(calls)" -eq "$n"
: > "$TMP/gen_fail"
echo 16 > "$TMP/sys/config/display/accentColor"
ac
check "Forest, accentgen failing: red" test "$(cat "$TMP/sys/config/display/accentRGB")" = "9E2C45 D65670 782036"
rm -f "$TMP/gen_fail" "$CUSTOM_FAILED"
silky_json Other
n=$(calls)
ac
check "Forest with another theme: the programs' colour, nothing made" test "$(cat "$TMP/sys/config/display/accentRGB")" = "$(grep '^forest ' "$RES/palette.txt" | cut -d' ' -f2-)" -a "$(calls)" -eq "$n"
echo 99 > "$TMP/sys/config/display/accentColor"
silky_json "Silky RedOnion"
ac
silky_json Other
n=$(calls)
ac
check "another theme: the programs in the Custom colour" test "$(cat "$TMP/sys/config/display/accentRGB")" = "ABCDEF FBCDEF 000000"
check "no picture made or copied" test "$(calls)" -eq "$n" -a ! -e "$TMP/ov/skin/bg-list-s.png"
# power cut right after the swap: the new pictures and their .made must
# already be on the card (a sync while the new folder is complete)
silky_json "Silky RedOnion"
mkdir -p "$TMP/syncnew"
printf '#!/bin/sh\n[ -f "%s.new/.made" ] && echo new >> "%s/synced_new"\nexit 0\n' "$CD" "$TMP" > "$TMP/syncnew/sync"
chmod +x "$TMP/syncnew/sync"
echo 13579B > "$TMP/sys/config/display/accentCustom"
(PATH="$TMP/syncnew:$PATH"; export PATH; ac)
check "the new pictures on the card before they replace the old ones" grep -q new "$TMP/synced_new"
check "and then in place" test "$(cat "$CD/.made")" = "13579B $set_id"
check "system_skin.sh: the colour last applied's title counts as the accent's" grep -qF 'for _lt in $ACCENT_FORMER_LIGHT $_last; do' "$ROOT/static/build/.tmp_update/script/system_skin.sh"
end

begin retroarch_title_follows_the_accent
# lucas_mb (4.6.0-b2): RetroArch's menu title in the accent colour with
# Silky RedOnion. system_skin.sh gives it the theme's red; accent_color.sh
# turns that into the colour's light shade, red puts it back, a title the
# user set stays, and another theme gets its own title again.
AC="$ROOT/static/build/.tmp_update/script/accent_color.sh"
RES="$ROOT/static/build/.tmp_update/res/accent"
RGUI="$TMP/sd/RetroArch/.retroarch/assets/rgui/Onion.cfg"
mkdir -p "$TMP/sd/Themes/Silky RedOnion/skin" "$TMP/sd/Themes/Other/skin" "$TMP/sys/config/display" "$TMP/ov" "${RGUI%/*}"
printf '{\n\t"theme":\t"%s/sd/Themes/Silky RedOnion/"\n}\n' "$TMP" > "$TMP/system.json"
printf 'rgui_entry_normal_color = "0xFF565a68"\nrgui_title_color = "0xFFc43b59"\nrgui_bg_dark_color = "0xFF000000"\n' > "$RGUI"
ac() { SDROOT="$TMP/sd" SYSDIR="$TMP/sys" ACCENT_RES="$RES" OVERRIDES="$TMP/ov" SYSTEM_JSON="$TMP/system.json" PNGRESIZE=/none PNGSCALE=/none sh "$AC" "$@" > /dev/null 2>&1; }
title() { sed -n 's/^rgui_title_color = "\(.*\)"$/\1/p' "$RGUI"; }
ac
check "red: the theme's red stays" test "$(title)" = 0xFFc43b59
echo 1 > "$TMP/sys/config/display/accentColor"
ac
check "blue: the title in blue's light shade" test "$(title)" = 0xFF4A94FF
check "the other RetroArch colours untouched" sh -c "grep -q '^rgui_entry_normal_color = \"0xFF565a68\"$' '$RGUI' && grep -q '^rgui_bg_dark_color = \"0xFF000000\"$' '$RGUI'"
ac
check "every boot: the same, nothing else" test "$(title)" = 0xFF4A94FF
# blue's light shade before 4.6.0 beta 6 (four colours moved apart then):
# still ours, the new shade
sed -i 's/^rgui_title_color = .*/rgui_title_color = "0xFF5E94F2"/' "$RGUI"
ac
check "a title in blue's shade before beta 6: the new one" test "$(title)" = 0xFF4A94FF
echo 6 > "$TMP/sys/config/display/accentColor"
ac
check "green after blue" test "$(title)" = 0xFF5FB462
echo 0 > "$TMP/sys/config/display/accentColor"
ac
check "red again: the theme's red back" test "$(title)" = 0xFFc43b59
echo 1 > "$TMP/sys/config/display/accentColor"
sed -i 's/^rgui_title_color = .*/rgui_title_color = "0xFF123456"/' "$RGUI"
ac
check "a title the user set stays" test "$(title)" = 0xFF123456
# teal's light shade before beta 6: another theme still finds it the accent's
sed -i 's/^rgui_title_color = .*/rgui_title_color = "0xFF3FA5A0"/' "$RGUI"
# Another theme with a "system" folder (system_skin.sh, then accent_color.sh)
mkdir -p "$TMP/sd/Themes/Other/system" "$TMP/sd/.tmp_update/res/accent"
cp "$RES/palette.txt" "$TMP/sd/.tmp_update/res/accent/"
(SDROOT="$TMP/sd"; . "$ROOT/static/build/.tmp_update/script/system_skin.sh"; apply_system_skin "$TMP/sd/Themes/Other/")
ac "$TMP/sd/Themes/Other/"
# zazzagone (4.6.2): another theme follows the colour chosen too
check "another theme with a system folder: blue too" test "$(title)" = 0xFF4A94FF
echo 0 > "$TMP/sys/config/display/accentColor"
ac "$TMP/sd/Themes/Other/"
check "red there: the theme's red" test "$(title)" = 0xFFc43b59
echo 1 > "$TMP/sys/config/display/accentColor"
# Back to Silky in blue, then a theme without one
ac "$TMP/sd/Themes/Silky RedOnion/"
check "back to Silky RedOnion: blue again" test "$(title)" = 0xFF4A94FF
rm -rf "$TMP/sd/Themes/Other/system"
(SDROOT="$TMP/sd"; . "$ROOT/static/build/.tmp_update/script/system_skin.sh"; apply_system_skin "$TMP/sd/Themes/Other/")
ac "$TMP/sd/Themes/Other/"
check "a theme without one: blue too" test "$(title)" = 0xFF4A94FF
echo 7 > "$TMP/sys/config/display/accentColor"
ac "$TMP/sd/Themes/Other/"
check "gold there: gold's light shade" test "$(title)" = 0xFFC49F3A
echo 0 > "$TMP/sys/config/display/accentColor"
ac "$TMP/sd/Themes/Other/"
check "red there: Onion's purple" test "$(title)" = 0xFF9160fd
ac "$TMP/sd/Themes/Other/"
check "every boot: the same" test "$(title)" = 0xFF9160fd
echo 1 > "$TMP/sys/config/display/accentColor"
sed -i 's/^rgui_title_color = .*/rgui_title_color = "0xFF123456"/' "$RGUI"
ac "$TMP/sd/Themes/Other/"
check "another theme: a title the user set stays" test "$(title)" = 0xFF123456
# Red on a theme without a system folder gives Onion's purple; back on
# Silky RedOnion without the Theme Switcher (no system_skin.sh), the red
# comes back
echo 0 > "$TMP/sys/config/display/accentColor"
sed -i 's/^rgui_title_color = .*/rgui_title_color = "0xFF9160fd"/' "$RGUI"
ac "$TMP/sd/Themes/Silky RedOnion/"
check "Silky RedOnion after another theme's purple: red again" test "$(title)" = 0xFFc43b59
# No theme read (system.json gone): the title left alone
sed -i 's/^rgui_title_color = .*/rgui_title_color = "0xFFc43b59"/' "$RGUI"
mv "$TMP/system.json" "$TMP/system.json.off"
ac
check "no theme read: the title untouched" test "$(title)" = 0xFFc43b59
mv "$TMP/system.json.off" "$TMP/system.json"
end

# Kids Mode read the theme's OSD fonts and battery layout for KidsPlay
# with ten jq runs before every video (about a second on the Mini): now
# one, with the same values and fallbacks (Veuks asked for a faster Kids
# Mode).
# Kids Mode starts again after every game (runtime.sh): each start ran
# jq to check the keymap it had already written and to check the profile's
# preferences before reading them, and every log line forked mkdir,
# dirname and date (Veuks asked for a faster Kids Mode).
begin kids_mode_start_fewer_programs
KL="$ROOT/static/packages/App/Kids Mode/App/KidsMode/kid_mode_loop.sh"
W="$TMP/kstart"; mkdir -p "$W/bin" "$W/logs"
for t in mkdir dirname; do
    printf '#!/bin/sh\necho %s >> "%s/calls"\nexec /usr/bin/%s "$@"\n' "$t" "$W" "$t" > "$W/bin/$t"
    chmod +x "$W/bin/$t"
done
printf '#!/bin/sh\necho jq >> "%s/calls"\nexec %s "$@"\n' "$W" "$(command -v jq)" > "$W/bin/jq"
chmod +x "$W/bin/jq"
{ extract_fn "$KL" log; extract_fn "$KL" load_config_cache; extract_fn "$KL" place_on_card; extract_fn "$KL" apply_keymap_override; extract_fn "$KL" restore_keymap_override; } > "$W/fns.sh"
cat > "$W/run.sh" << EOF
PATH="$W/bin:\$PATH"
logfile="$W/logs/kidsmode.log"
configfile="$W/kidmode.json"
profile_preferences_file="$W/prefs.json"
timer_minutes_file="$W/timer"
backupdir="$W/backup"
keymapcfg="$W/keymap.json"
keymapbackup="$W/backup/keymap.json.backup"
keymapnone="$W/backup/keymap-was-absent"
keymap_checked="$W/keymap_checked"
restart_keymon() { :; }
sync() { :; }
. "$W/fns.sh"
EOF
: > "$W/calls"
sh -c ". '$W/run.sh'; log one; log two"
check "a log line: no mkdir or dirname when the folder is there" test ! -s "$W/calls"
check "and both lines written" test "$(wc -l < "$W/logs/kidsmode.log")" -eq 2
printf '{"timer_minutes": 30, "show_music": false}\n' > "$W/kidmode.json"
printf '{"show_movies": false, "allow_save_states": true, "locked_floor": "games"}\n' > "$W/prefs.json"
: > "$W/calls"
r=$(sh -c ". '$W/run.sh'; load_config_cache; echo \"\$cfg_timer_minutes \$cfg_show_music \$cfg_show_movies \$cfg_allow_save_states \$cfg_locked_floor\"")
check "config and profile read" test "$r" = "30 true false true games"
check "with one jq each (no separate check)" test "$(grep -c jq "$W/calls")" -eq 2
printf '{ broken\n' > "$W/prefs.json"
r=$(sh -c ". '$W/run.sh'; load_config_cache; echo \"\$cfg_show_movies \$cfg_allow_save_states \$cfg_locked_floor\"")
check "a broken profile file: left out, as before" test "$r" = "true false "
printf '{\n    "ingame_single_press": 1,\n    "ingame_long_press": 2\n}\n' > "$W/keymap.json"
sh -c ". '$W/run.sh'; apply_keymap_override"
check "the keymap set while armed" jq -e '.ingame_single_press == 2 and .ingame_long_press == 0' "$W/keymap.json"
: > "$W/calls"
sh -c ". '$W/run.sh'; apply_keymap_override"
check "after a game: already checked, no jq" test "$(grep -c jq "$W/calls")" -eq 0
sh -c ". '$W/run.sh'; restore_keymap_override"
check "disarmed: the keymap back, the check forgotten" sh -c "jq -e '.ingame_single_press == 1' '$W/keymap.json' > /dev/null && test ! -e '$W/keymap_checked'"
end

# play_video waited for the audio server twice before KidsPlay (pgrep and
# a FIFO check each time; nothing between the two uses the audio).
begin kids_mode_audio_server_once
KL="$ROOT/static/packages/App/Kids Mode/App/KidsMode/kid_mode_loop.sh"
fn=$(sed -n '/^play_video() {/,/^}/p' "$KL")
check "play_video: the audio server checked once" test "$(printf '%s\n' "$fn" | grep -c '^ *ensure_audio_server$')" -eq 1
check "and before KidsPlay starts" sh -c 'printf "%s\n" "$1" | awk "/^ *ensure_audio_server\$/ { a = NR } /player_preload=/ { p = NR } END { exit !(a && p && a < p) }"' _ "$fn"
end

# KidsPlay ran under ondemand, which kept the CPU at 600-800 MHz during a
# video: frames dropped and the audio crackled (Veuks). The stock 1200 MHz
# (performance) while playing, the governor it had back after; no overclock.
begin kids_mode_cpu_stock_clock_while_playing
KL="$ROOT/static/packages/App/Kids Mode/App/KidsMode/kid_mode_loop.sh"
W="$TMP/kgov"; mkdir -p "$W"
{ extract_fn "$KL" playback_cpu_start; extract_fn "$KL" playback_cpu_end; } > "$W/fns.sh"
G="$W/governor"
run() { sh -c "cpu_governor_file='$G'; . '$W/fns.sh'; $1"; }
echo ondemand > "$G"
run 'playback_cpu_start; cat "$cpu_governor_file" > "$cpu_governor_file.during"; playback_cpu_end'
check "ondemand: performance while playing" test "$(cat "$G.during")" = performance
check "and ondemand back after" test "$(cat "$G")" = ondemand
echo conservative > "$G"
run 'playback_cpu_start; playback_cpu_end'
check "conservative back after" test "$(cat "$G")" = conservative
echo userspace > "$G"
run 'playback_cpu_start; cat "$cpu_governor_file" > "$cpu_governor_file.during"; playback_cpu_end'
check "a fixed clock (userspace) is left alone" test "$(cat "$G.during") $(cat "$G")" = "userspace userspace"
echo ondemand > "$G"
run 'playback_cpu_start; echo powersave > "$cpu_governor_file"; playback_cpu_end'
check "changed by someone else meanwhile: left as it is" test "$(cat "$G")" = powersave
rm -f "$G"
check "no governor file: nothing fails" run 'playback_cpu_start; playback_cpu_end'
fn=$(sed -n '/^play_video() {/,/^}/p' "$KL")
check "play_video: set before KidsPlay starts" sh -c 'printf "%s\n" "$1" | awk "/^ *playback_cpu_start\$/ { a = NR } /player_preload=/ { p = NR } END { exit !(a && p && a < p) }"' _ "$fn"
check "and put back after it ends" sh -c 'printf "%s\n" "$1" | awk "/wait \"\\\$pid\"/ { w = NR } /^ *playback_cpu_end\$/ { e = NR } END { exit !(w && e && w < e) }"' _ "$fn"
unset -f run
end

# After every kidui run and at every start the launcher rewrote state.json
# with a jq run, almost always with what was already in it.
begin kids_mode_state_save_only_when_changed
KL="$ROOT/static/packages/App/Kids Mode/App/KidsMode/kid_mode_loop.sh"
W="$TMP/kstate"; mkdir -p "$W/bin" "$W/backup" "$W/pos" "$W/videos/Imgs"
# a write is one mv (state.json.tmp to state.json)
printf '#!/bin/sh\necho jq >> "%s/calls"\nexec %s "$@"\n' "$W" "$(command -v mv)" > "$W/bin/mv"
chmod +x "$W/bin/mv"
{ extract_fn "$KL" state_json_safe; extract_fn "$KL" load_state_cache; extract_fn "$KL" state_save; } > "$W/fns.sh"
cat > "$W/run.sh" << EOF
PATH="$W/bin:\$PATH"
statefile="$W/state.json"; state_mirror="$W/mirror"; backupdir="$W/backup"; positions="$W/pos"; videosdir="$W/videos"
. "$W/fns.sh"
EOF
: > "$W/calls"
sh -c ". '$W/run.sh'; state_save games carousel \"/v/a b's.mp4\" /v; state_save games carousel \"/v/a b's.mp4\" /v"
check "a first save written, the same again not" test "$(grep -c jq "$W/calls")" -eq 1
check "with its values" jq -e '.version == 2 and .active_floor == "games" and .last_video == "/v/a b'"'"'s.mp4"' "$W/state.json"
: > "$W/calls"
sh -c ". '$W/run.sh'; load_state_cache; state_save games carousel \"/v/a b's.mp4\" /v; state_save games running \"/v/a b's.mp4\" /v"
check "after loading: unchanged skipped, a change written" test "$(grep -c jq "$W/calls")" -eq 1
check "running on disk" jq -e '.active_mode == "running"' "$W/state.json"
rm -f "$W/state.json"
sh -c ". '$W/run.sh'; state_save games running \"/v/a b's.mp4\" /v; rm -f '$W/state.json'; state_save games running \"/v/a b's.mp4\" /v"
check "a state file gone: written again" test -f "$W/state.json"
rmdir "$W/videos/Imgs"
sh -c ". '$W/run.sh'; load_state_cache; state_save games running \"/v/a b's.mp4\" /v"
check "its folders still made when missing" test -d "$W/videos/Imgs"
printf '{ broken\n' > "$W/state.json"
sh -c ". '$W/run.sh'; load_state_cache; state_save \"\" \"\" \"\" \"\""
check "a broken state file: rewritten" jq -e '.version == 2' "$W/state.json"
end

# Every video start read the theme again: a jq for system.json's theme and
# one for its OSD values, though the theme does not change while armed.
begin kids_mode_theme_osd_kept_in_tmp
KL="$ROOT/static/packages/App/Kids Mode/App/KidsMode/kid_mode_loop.sh"
W="$TMP/kthemec"; mkdir -p "$W/bin" "$W/theme" "$W/prof"
printf '#!/bin/sh\necho jq >> "%s/calls"\nexec %s "$@"\n' "$W" "$(command -v jq)" > "$W/bin/jq"
chmod +x "$W/bin/jq"
{ extract_fn "$KL" theme_osd_values; extract_fn "$KL" load_theme_osd; } > "$W/fns.sh"
cat > "$W/run.sh" << EOF
PATH="$W/bin:\$PATH"
theme_osd_cache="$W/cache"; onion_system_json="$W/system.json"; profile_theme_dir="$W/prof"
. "$W/fns.sh"
EOF
printf '{"theme": "%s/theme/"}\n' "$W" > "$W/system.json"
printf '{"batteryPercentage": {"font": "b.ttf", "size": 20}}\n' > "$W/theme/config.json"
touch -d '-1 hour' "$W/system.json" "$W/theme/config.json"
show='load_theme_osd; printf "%s|%s\n" "$theme_path" "$osd_values" | tr "\037" ,'
: > "$W/calls"
a=$(sh -c ". '$W/run.sh'; $show")
check "first video: the theme read (two jq)" test "$(grep -c jq "$W/calls")" -eq 2
check "its folder and values" sh -c 'case "$1" in "$2/theme/|b.ttf,20,"*) ;; *) exit 1 ;; esac' _ "$a" "$W"
: > "$W/calls"
b=$(sh -c ". '$W/run.sh'; $show")
check "next video: no jq, the same values" sh -c 'test "$(grep -c jq "$1/calls")" -eq 0 && test "$2" = "$3"' _ "$W" "$a" "$b"
printf '{"batteryPercentage": {"font": "c.ttf", "size": 22}}\n' > "$W/theme/config.json"
touch -d '+1 hour' "$W/theme/config.json"
c=$(sh -c ". '$W/run.sh'; $show")
check "the theme's config changed: read again" sh -c 'case "$1" in *"|c.ttf,22,"*) ;; *) exit 1 ;; esac' _ "$c"
printf '{"batteryPercentage": {"size": 30}}\n' > "$W/prof/config.json"
touch -d '+2 hour' "$W/prof/config.json"
c=$(sh -c ". '$W/run.sh'; $show")
check "the profile's config changed: read again" sh -c 'case "$1" in *"|c.ttf,30,"*) ;; *) exit 1 ;; esac' _ "$c"
mkdir -p "$W/theme2"
printf '{"theme": "%s/theme2/"}\n' "$W" > "$W/system.json"
touch -d '+3 hour' "$W/system.json"
c=$(sh -c ". '$W/run.sh'; $show")
check "another theme in system.json: read again, no config there" test "$c" = "$W/theme2/|"
check "dropped when disarmed, at a clean-up and a profile switch" sh -c '
    for f in disarm cmd_cleanup switch_kids_profile; do
        sed -n "/^$f() {/,/^}/p" "$1" | grep -q "theme_osd_cache" || exit 1
    done' _ "$KL"
check "play_video uses it, no jq of its own left" sh -c '
    fn=$(sed -n "/^play_video() {/,/^}/p" "$1")
    printf "%s\n" "$fn" | grep -q "^ *load_theme_osd$" && ! printf "%s\n" "$fn" | grep -q "jq "' _ "$KL"
end

# After kidui, every folder visited had its selection remembered with
# mkdir, three subshells, sha256sum and awk, a file of its own, and the
# whole index rewritten one append at a time; kidui only reads the index.
begin kids_mode_folder_selection_light
KL="$ROOT/static/packages/App/Kids Mode/App/KidsMode/kid_mode_loop.sh"
W="$TMP/kfsel"; mkdir -p "$W/bin" "$W/v/Films" "$W/v/Series/Show"
: > "$W/v/Films/a.mp4"; : > "$W/v/Films/b b.mp4"; : > "$W/v/Series/Show/e1.mp4"
for t in mkdir sha256sum cksum awk mv; do
    printf '#!/bin/sh\necho %s >> "%s/calls"\nexec %s "$@"\n' "$t" "$W" "$(command -v $t)" > "$W/bin/$t"
    chmod +x "$W/bin/$t"
done
{ extract_fn "$KL" remember_folder_selection; extract_fn "$KL" last_folder_selection; } > "$W/fns.sh"
tab=$(printf '\t')
cat > "$W/run.sh" << EOF
PATH="$W/bin:\$PATH"
folder_selections_dir="$W/sel"; folder_selections_index="$W/sel/selections.tsv"
tab_char="$tab"
. "$W/fns.sh"
EOF
: > "$W/calls"
sh -c ". '$W/run.sh'; remember_folder_selection '$W/v/Films' '$W/v/Films/a.mp4'; remember_folder_selection '$W/v/Series' '$W/v/Series/Show'; remember_folder_selection '$W/v/Films' '$W/v/Films/b b.mp4'"
check "the index: one line a folder, the latest last" test "$(cat "$W/sel/selections.tsv")" = "$W/v/Series$tab$W/v/Series/Show
$W/v/Films$tab$W/v/Films/b b.mp4"
check "no sha256sum, cksum or awk, mkdir once" sh -c '! grep -q "sha256sum\|cksum\|awk" "$1" && test "$(grep -c mkdir "$1")" -eq 1' _ "$W/calls"
check "no file of its own per folder" test "$(ls "$W/sel" | wc -l)" -eq 1
: > "$W/calls"
sh -c ". '$W/run.sh'; remember_folder_selection '$W/v/Films' '$W/v/Films/b b.mp4'"
check "the same selection again, already last: not rewritten" test ! -s "$W/calls"
sh -c ". '$W/run.sh'; remember_folder_selection '$W/v/Films' '$W/v/Other/x.mp4'; remember_folder_selection '$W/v/Films' '$W/v/Films/gone.mp4'"
check "a selection outside the folder, or gone: ignored" test "$(wc -l < "$W/sel/selections.tsv")" -eq 2
r=$(sh -c ". '$W/run.sh'; last_folder_selection '$W/v/Films'; last_folder_selection '$W/v/Series'; last_folder_selection '$W/v/None'")
check "last_folder_selection reads the index" test "$r" = "$W/v/Films/b b.mp4
$W/v/Series/Show"
rm "$W/v/Films/b b.mp4"
r=$(sh -c ". '$W/run.sh'; last_folder_selection '$W/v/Films'")
check "and leaves out one deleted since" test -z "$r"
check "the main loop: no tab made with printf" sh -c '! sed -n "/^cmd_run() {/,/^}/p" "$1" | grep -q "tab_char=\"\$(printf"' _ "$KL"
end

# Each start (after every game too) ran programs whose work was already
# done: chmod on FAT, cmp of the shutdown hook, rm and mkdir of what was
# gone or there, two date runs only for a log line.
begin kids_mode_start_no_idle_programs
KL="$ROOT/static/packages/App/Kids Mode/App/KidsMode/kid_mode_loop.sh"
W="$TMP/kidle"; mkdir -p "$W/bin" "$W/app" "$W/sys/startup"
for t in cmp cp rm mkdir chmod date; do
    printf '#!/bin/sh\necho %s >> "%s/calls"\nexec %s "$@"\n' "$t" "$W" "$(command -v $t)" > "$W/bin/$t"
    chmod +x "$W/bin/$t"
done
{ extract_fn "$KL" install_hook; extract_fn "$KL" uptime_cs; } > "$W/fns.sh"
cat > "$W/run.sh" << EOF
PATH="$W/bin:\$PATH"
sysdir="$W/sys"; checkoff_src="$W/app/kidmode_checkoff.sh"; checkoff_dst="$W/sys/checkoff/kidmode_checkoff.sh"
hook_checked="$W/hook_checked"
log() { :; }
. "$W/fns.sh"
EOF
echo 'echo v1' > "$W/app/kidmode_checkoff.sh"; : > "$W/sys/startup/kidmode_boot.sh"
touch -d '-1 hour' "$W/app/kidmode_checkoff.sh"
sh -c ". '$W/run.sh'; install_hook"
check "first start: the hook copied, the old boot hook gone" sh -c 'cmp -s "$1/app/kidmode_checkoff.sh" "$1/sys/checkoff/kidmode_checkoff.sh" && test ! -e "$1/sys/startup/kidmode_boot.sh"' _ "$W"
: > "$W/calls"
sh -c ". '$W/run.sh'; install_hook"
check "the next start: no program run" test ! -s "$W/calls"
rm -f "$W/sys/checkoff/kidmode_checkoff.sh"
sh -c ". '$W/run.sh'; install_hook"
check "the hook removed (disarmed): copied again" test -f "$W/sys/checkoff/kidmode_checkoff.sh"
echo 'echo v2' > "$W/app/kidmode_checkoff.sh"; touch -d '+1 hour' "$W/app/kidmode_checkoff.sh"
sh -c ". '$W/run.sh'; install_hook"
check "the app updated: the new hook copied" grep -q v2 "$W/sys/checkoff/kidmode_checkoff.sh"
rm -f "$W/app/kidmode_checkoff.sh"
check "no hook in the app: fails, as before" sh -c ". '$W/run.sh'; ! install_hook"
: > "$W/calls"
r=$(sh -c ". '$W/run.sh'; uptime_cs; echo \$uptime_cs")
check "uptime in hundredths, without a program" sh -c 'case "$1" in ""|*[!0-9]*) exit 1 ;; esac; test ! -s "$2/calls"' _ "$r" "$W"
check "dropped when disarmed and at the clean-up" sh -c '
    for f in disarm cmd_cleanup; do
        sed -n "/^$f() {/,/^}/p" "$1" | grep -q "hook_checked" || exit 1
    done' _ "$KL"
fn=$(sed -n '/^cmd_run() {/,/^}/p' "$KL")
check "cmd_run: chmod only when not executable" sh -c '! printf "%s\n" "$1" | grep -q "^    chmod a+x" && printf "%s\n" "$1" | grep -q "\[ -x \"\$kidui_bin\" \] ||" && printf "%s\n" "$1" | grep -q "\[ -x \"\$kidsplay_fb_reset\" \]; } ||"' _ "$fn"
check "cmd_run: the start timed without date" sh -c '! printf "%s\n" "$1" | grep -q "startup_.*date +%s"' _ "$fn"
check "top level: mkdir only when a folder is missing" grep -q '^    mkdir -p "\$backupdir" "\$profile_state_dir" "\$positions"' "$KL"
end

# Each start ran four jq on kidmode.json: a validity check, the config,
# the profile's preferences and has("timer_minutes"). Now the config read
# itself is the check, and says whether the timer is there.
begin kids_mode_config_two_jq
KL="$ROOT/static/packages/App/Kids Mode/App/KidsMode/kid_mode_loop.sh"
W="$TMP/kcfg2"; mkdir -p "$W/bin"
printf '#!/bin/sh\necho jq >> "%s/calls"\nexec %s "$@"\n' "$W" "$(command -v jq)" > "$W/bin/jq"
chmod +x "$W/bin/jq"
extract_fn "$KL" load_config_cache > "$W/fns.sh"
cat > "$W/run.sh" << EOF
PATH="$W/bin:\$PATH"
configfile="$W/kidmode.json"; profile_preferences_file="$W/none.json"; timer_minutes_file="$W/timer"
. "$W/fns.sh"
EOF
printf '{"pin_hash": "h", "timer_minutes": 45}\n' > "$W/kidmode.json"
: > "$W/calls"
r=$(sh -c ". '$W/run.sh'; load_config_cache && echo \"\$cfg_pin_hash \$cfg_timer_minutes \$cfg_has_timer \$cfg_fav_shortcut\"")
check "the config read, timer there" test "$r" = "h 45 true false"
check "with one jq" test "$(grep -c jq "$W/calls")" -eq 1
printf '{"pin_plain": "1234"}\n' > "$W/kidmode.json"
r=$(sh -c ". '$W/run.sh'; load_config_cache && echo \"\$cfg_pin_plain \$cfg_timer_minutes \$cfg_has_timer\"")
check "no timer_minutes: said so (0 as before)" test "$r" = "1234 0 false"
for bad in 'null' '[1]' '"x"' '{ broken'; do
    printf '%s\n' "$bad" > "$W/kidmode.json"
    check "not an object ($bad): fails, so it is reset" sh -c ". '$W/run.sh'; ! load_config_cache"
done
rm -f "$W/kidmode.json"
check "missing: fails" sh -c ". '$W/run.sh'; ! load_config_cache"
check "top level: ensure_config only when the read fails" grep -q '^load_config_cache || { ensure_config; load_config_cache || exit 1; }$' "$KL"
check "run: no jq of its own for the timer" sh -c '! grep -q "has(\"timer_minutes\")\x27 \"\$configfile\"" "$1" && grep -q "\[ \"\$cfg_has_timer\" = false \]" "$1"' _ "$KL"
end

# kidmode.json valid but not an object ([] or "x" after a hand edit): the read
# fails (above), but ensure_config only reset invalid JSON, so the second read
# failed too and Kids Mode exited at every start, still on.
begin kids_mode_config_not_an_object_is_reset
KL="$ROOT/static/packages/App/Kids Mode/App/KidsMode/kid_mode_loop.sh"
W="$TMP/kcfg3"; mkdir -p "$W"
{ extract_fn "$KL" ensure_config; extract_fn "$KL" load_config_cache; } > "$W/fns.sh"
cat > "$W/run.sh" << CFG
configfile="$W/kidmode.json"; backupdir="$W/backup"; profile_preferences_file="$W/none.json"; timer_minutes_file="$W/timer"
log() { :; }
. "$W/fns.sh"
CFG
for bad in '[]' '[1]' '"x"' '3' 'null' '{ broken'; do
    printf '%s\n' "$bad" > "$W/kidmode.json"
    check "not an object ($bad): reset, then read" sh -c ". '$W/run.sh'; ensure_config; load_config_cache"
done
printf '{"pin_hash": "h", "timer_minutes": 45}\n' > "$W/kidmode.json"
sh -c ". '$W/run.sh'; ensure_config"
check "an object is left alone" grep -q '"pin_hash": "h"' "$W/kidmode.json"
end

# state.json was written and read with jq: one at each start, one at
# each change (a game or a video started or ended).
begin kids_mode_state_without_jq
KL="$ROOT/static/packages/App/Kids Mode/App/KidsMode/kid_mode_loop.sh"
W="$TMP/kstate2"; mkdir -p "$W/bin" "$W/backup" "$W/pos" "$W/videos/Imgs"
printf '#!/bin/sh\necho jq >> "%s/calls"\nexec %s "$@"\n' "$W" "$(command -v jq)" > "$W/bin/jq"
chmod +x "$W/bin/jq"
{ extract_fn "$KL" state_json_safe; extract_fn "$KL" load_state_cache; extract_fn "$KL" state_save; } > "$W/fns.sh"
tab=$(printf '\t')
cat > "$W/run.sh" << EOF
PATH="$W/bin:\$PATH"
statefile="$W/state.json"; state_mirror="$W/mirror"; backupdir="$W/backup"; positions="$W/pos"; videosdir="$W/videos"
tab_char="$tab"
. "$W/fns.sh"
EOF
show='load_state_cache; printf "%s|%s|%s|%s\n" "$active_floor" "$initial_mode" "$last_video" "$active_folder"'
V="/v/Tom & Jerry's è 1.mp4"
: > "$W/calls"
sh -c ". '$W/run.sh'; state_save videos running \"$V\" /v"
check "written without jq" test ! -s "$W/calls"
check "the same JSON as jq wrote" jq -e --arg v "$V" '. == {version:2,active_floor:"videos",active_mode:"running",last_video:$v,active_folder:"/v"}' "$W/state.json"
r=$(sh -c ". '$W/run.sh'; $show")
check "read back from the /tmp copy, without jq" sh -c 'test "$1" = "videos|running|$2|/v" && test ! -s "$3/calls"' _ "$r" "$V" "$W"
rm -f "$W/mirror"
r=$(sh -c ". '$W/run.sh'; $show")
check "no /tmp copy (after a power cut): read with jq" sh -c 'test "$1" = "videos|running|$2|/v" && test "$(grep -c jq "$3/calls")" -eq 1' _ "$r" "$V" "$W"
: > "$W/calls"
r=$(sh -c ". '$W/run.sh'; $show")
check "and the copy made again for the next start" sh -c 'test "$1" = "videos|running|$2|/v" && test ! -s "$3/calls"' _ "$r" "$V" "$W"
sh -c ". '$W/run.sh'; state_save \"\$@\"" _ games carousel '/v/a"b\c.mp4' /v
check "a name with a quote or backslash: written by jq, valid" jq -e '.last_video == "/v/a\"b\\c.mp4"' "$W/state.json"
r=$(sh -c ". '$W/run.sh'; $show")
check "and read back the same" test "$r" = 'games|carousel|/v/a"b\c.mp4|/v'
sh -c ". '$W/run.sh'; state_save games carousel '/v/a${tab}b.mp4' /v"
check "a tab: written by jq, valid" jq -e '.last_video == "/v/a\tb.mp4"' "$W/state.json"
printf 'partial\n' > "$W/mirror"
sh -c ". '$W/run.sh'; state_save videos carousel /v/x.mp4 /v"
: > "$W/calls"
r=$(sh -c ". '$W/run.sh'; $show")
check "a copy left half written is never used" test "$r" = "videos|carousel|/v/x.mp4|/v"
printf 'games\ncarousel\n/old\n\nend\n' > "$W/mirror"
touch -d '-1 hour' "$W/mirror"
r=$(sh -c ". '$W/run.sh'; $show")
check "a copy older than state.json: state.json read" test "$r" = "videos|carousel|/v/x.mp4|/v"
end

begin kids_mode_theme_osd_one_jq
KL="$ROOT/static/packages/App/Kids Mode/App/KidsMode/kid_mode_loop.sh"
extract_fn "$KL" theme_osd_values > "$TMP/osd.sh"
T="$TMP/osdtheme"; mkdir -p "$T"
printf '{"batteryPercentage":{"font":"f.ttf","size":20,"fixed":true,"textAlign":"right","offsetX":-3,"offsetY":4},"hint":{"font":"h.ttf","size":18}}\n' > "$T/theme.json"
printf '{"batteryPercentage":{"size":22}}\n' > "$T/profile.json"
printf '{"hint":{"font":"only-hint.ttf"}}\n' > "$T/hint.json"
printf '{ broken\n' > "$T/bad.json"
us=$(printf '\037')
v=$(sh -c ". '$TMP/osd.sh'; theme_osd_values '$T/theme.json' '$T/none.json'")
check "all eight from the theme" test "$v" = "f.ttf${us}20${us}h.ttf${us}18${us}true${us}right${us}-3${us}4"
v=$(sh -c ". '$TMP/osd.sh'; theme_osd_values '$T/theme.json' '$T/profile.json'")
check "the profile's config over the theme's" test "$v" = "f.ttf${us}22${us}h.ttf${us}18${us}true${us}right${us}-3${us}4"
v=$(sh -c ". '$TMP/osd.sh'; theme_osd_values '$T/hint.json' ''")
check "fallbacks: hint font for both, 24, false, left, 0" test "$v" = "only-hint.ttf${us}24${us}only-hint.ttf${us}24${us}false${us}left${us}0${us}0"
v=$(sh -c ". '$TMP/osd.sh'; theme_osd_values '$T/bad.json' ''")
check "a broken config: nothing (the defaults stay)" test -z "$v"
check "load_theme_osd (play_video): one jq of its own (system.json), the theme in one call" sh -c "f=\$(sed -n '/^load_theme_osd() {/,/^}/p' '$KL'); test \"\$(echo \"\$f\" | grep -c 'jq ')\" = 1 && test \"\$(echo \"\$f\" | grep -c 'theme_osd_values ')\" = 1"
end

begin kids_mode_video_scaled_with_bilinear
# Veuks: the audio crackled in Kids Mode and not in MiniCinema. KidsPlay
# scaled with bicubic (ffmpeg's default), MiniCinema with bilinear, less
# CPU (robcodedev). Every scale filter of a KidsPlay call names bilinear,
# and the conversion too.
KL="$ROOT/static/packages/App/Kids Mode/App/KidsMode/kid_mode_loop.sh"
check "every scale filter is bilinear" sh -c "grep -o 'scale=[^,\"]*' '$KL' | grep -v 'flags=bilinear' | grep -q . && exit 1; grep -q 'scale=640:480:[^,\"]*flags=bilinear' '$KL'"
check "the video call converts with bilinear" sh -c "grep -A2 '\"\$kidsplay\" -hide_banner' '$KL' | grep -q -- '-sws_flags bilinear'"
check "as MiniCinema's default" grep -q '^    scaler=bilinear$' "$ROOT/static/packages/App/MiniCinema/App/MiniCinema/launch.sh"
end

begin minicinema_deletes_a_folder_left_with_an_empty_imgs
# The browser hides Imgs: a folder whose videos were all deleted looked
# empty, but its empty Imgs made "Delete folder" fail. A non-empty Imgs or
# a link named Imgs still keeps the folder.
ML="$ROOT/static/packages/App/MiniCinema/App/MiniCinema/launch.sh"
sed -n '/^delete_browser_folder() (/,/^)/p' "$ML" > "$TMP/fn.sh"
MEDIA="$TMP/Videos"; APP="$TMP/app"; DELETE_NEXT_FILE="$TMP/none"
mkdir -p "$MEDIA/Show/Imgs" "$MEDIA/Kept/Imgs" "$MEDIA/Link" "$TMP/elsewhere" "$APP/data"
: > "$MEDIA/Kept/Imgs/a.png"
ln -s "$TMP/elsewhere" "$MEDIA/Link/Imgs" 2> /dev/null || : > "$MEDIA/Link/Imgs"
check "a folder with only an empty Imgs is deleted" sh -c ". '$TMP/fn.sh'; MEDIA='$MEDIA' APP='$APP' DELETE_NEXT_FILE='$DELETE_NEXT_FILE'; delete_browser_folder '$MEDIA/Show' && test ! -e '$MEDIA/Show'"
check "a preview still in Imgs keeps it" sh -c ". '$TMP/fn.sh'; MEDIA='$MEDIA' APP='$APP' DELETE_NEXT_FILE='$DELETE_NEXT_FILE'; ! delete_browser_folder '$MEDIA/Kept' 2> /dev/null && test -f '$MEDIA/Kept/Imgs/a.png'"
check "an Imgs link is not followed" sh -c ". '$TMP/fn.sh'; MEDIA='$MEDIA' APP='$APP' DELETE_NEXT_FILE='$DELETE_NEXT_FILE'; ! delete_browser_folder '$MEDIA/Link' 2> /dev/null && test -d '$TMP/elsewhere' && test -d '$MEDIA/Link'"
end

# BusyBox 1.20.2's awk reads -F '\t' as the letter t: the resume index was
# split on "t" and its lines piled up (MiniCinema 1.2.11, robcodedev).
begin minicinema_awk_tab_separator
ML="$ROOT/static/packages/App/MiniCinema/App/MiniCinema/launch.sh"
OLD=$(printf "awk -F '%s'" '\t')
NEW=$(printf 'awk -F "$(printf %s%s%s)"' "'" '\t' "'")
check "no awk -F '\\t' in MiniCinema's launch.sh" sh -c '! grep -qF "$1" "$2"' _ "$OLD" "$ML"
check "a real tab instead" grep -qF "$NEW" "$ML"
end

begin quick_guide_shortcut_pages
# Guilhermecmt's Controls Guide (PR #356) in the Quick Guide: its pages in
# place of the old Shortcuts page (MENU+L1 rewind, off in retroarch.cfg),
# the console keys of the device's own model, the Silky RedOnion copies with
# Onion's beside them for the other themes (system_skin.sh).
QG="$ROOT/static/packages/App/Quick Guide/App/Onion_Manual"
REL="App/PackageManager/data/App/Quick Guide/App/Onion_Manual"
QG_SILKY="$ROOT/static/build/Themes/Silky RedOnion/system/$REL"
QG_DEF="$ROOT/static/build/.tmp_update/res/system-skin-default/$REL"
missing=
for j in "$QG"/images.json "$QG"/images_*.json; do
    for f in $(sed -n 's/.*"path": "\.\/\([^"]*\)".*/\1/p' "$j"); do
        [ -f "$QG/$f" ] || missing="$missing ${j##*/}:$f"
    done
done
check "every page listed is in the package" test -z "$missing"
check "nine pages for each model" sh -c "for m in 283 285 354; do [ \$(grep -c '\"path\"' '$QG/images_'\$m'.json') -eq 9 ] && grep -q \"console_\$m.png\" '$QG/images_'\$m'.json' || exit 1; done"
check "the old Shortcuts page is gone" sh -c "! grep -q 'page3.png' '$QG'/images*.json && [ ! -e '$QG/page3.png' ] && [ ! -e '$QG_SILKY/page3.png' ]"
check "rewind is not shown (off in retroarch.cfg)" grep -q '^rewind_enable = "false"' "$ROOT/static/configs/RetroArch/.retroarch/retroarch.cfg"
nodef=
for f in "$QG_SILKY"/*.png; do
    [ -f "$QG_DEF/${f##*/}" ] || nodef="$nodef ${f##*/}"
done
check "each Silky page has Onion's in the defaults (theme switch)" test -z "$nodef"
check "and the package has the same" sh -c "for f in '$QG_DEF'/*.png; do cmp -s \"\$f\" '$QG'/\"\${f##*/}\" || exit 1; done"
# launch.sh: the model's list, images.json for a model it does not know
mkdir -p "$TMP/qg/App/Onion_Manual"
cp "$QG"/images*.json "$TMP/qg/App/Onion_Manual/"
sed "s|/mnt/SDCARD|$TMP/qg|; s|/tmp/deviceModel|$TMP/qg/deviceModel|g" "$QG/launch.sh" > "$TMP/qg/launch.sh"
printf '#!/bin/sh\necho "$2" > %s/qg/shown\n' "$TMP" > "$TMP/bin/infoPanel" 2> /dev/null || { mkdir -p "$TMP/bin"; printf '#!/bin/sh\necho "$2" > %s/qg/shown\n' "$TMP" > "$TMP/bin/infoPanel"; }
chmod +x "$TMP/bin/infoPanel"
printf '285' > "$TMP/qg/deviceModel"
PATH="$TMP/bin:$PATH" sh "$TMP/qg/launch.sh"
check "Mini Flip: its own list" test "$(cat "$TMP/qg/shown")" = "$TMP/qg/App/Onion_Manual/images_285.json"
printf '999' > "$TMP/qg/deviceModel"
PATH="$TMP/bin:$PATH" sh "$TMP/qg/launch.sh"
check "an unknown model: images.json" test "$(cat "$TMP/qg/shown")" = "$TMP/qg/App/Onion_Manual/images.json"
rm -f "$TMP/qg/deviceModel"
PATH="$TMP/bin:$PATH" sh "$TMP/qg/launch.sh"
check "no model file: images.json" test "$(cat "$TMP/qg/shown")" = "$TMP/qg/App/Onion_Manual/images.json"
end

# ---- script/system_skin.sh: system artwork follows the theme ----

SKIN_SCRIPT="$ROOT/static/build/.tmp_update/script/system_skin.sh"

begin system_skin_follows_theme
SDROOT="$TMP/sd"
. "$SKIN_SCRIPT"
sd=$SDROOT
def="$sd/.tmp_update/res/system-skin-default"
red="$sd/Themes/Red/system"
qg="App/PackageManager/data/App/Quick Guide/App/Onion_Manual/page1.png"
fe="App/PackageManager/data/App/File Explorer (DinguxCommander)/App/Commander_Italic/res/up.png"
pcsx_pkg="App/PackageManager/data/RApp/Sony - PlayStation (PCSX standalone)/RApp/PCSX-ReARMed/skin/skin.txt"
for f in "App/PackageManager/res/bgApp.png" "$qg" "$fe"; do
    mkdir -p "$(dirname "$def/$f")" "$(dirname "$red/$f")" "$(dirname "$sd/$f")"
    echo onion > "$def/$f"
    echo onion > "$sd/$f"
    echo red > "$red/$f"
done
mkdir -p "$sd/App/Onion_Manual" "$sd/Themes/DiMo" "$sd/BIOS/.advance" "$sd/RetroArch/.retroarch/assets/rgui" "$sd/RApp/PCSX-ReARMed/skin"
echo onion > "$sd/App/Onion_Manual/page1.png"
printf 'ui_color menu_item ffffff 000000\nui_color menu_item_select ffffff 7247c2\nui_color backdrop 7247c2 000000\nui_mode custom 7247c2\n' > "$sd/BIOS/.advance/advmenu.rc"
printf 'rgui_entry_normal_color = "0xFF565a68"\nrgui_title_color = "0xFF9160fd"\n' > "$sd/RetroArch/.retroarch/assets/rgui/Onion.cfg"
mkdir -p "$(dirname "$sd/$pcsx_pkg")"
printf 'font=x.ttf\nselection_color=8526eb\n' > "$sd/$pcsx_pkg"
printf 'font=x.ttf\nselection_color=8526eb\n' > "$sd/RApp/PCSX-ReARMed/skin/skin.txt"

apply_system_skin "$sd/Themes/Red/"
check "red: Package Manager artwork replaced" test "$(cat "$sd/App/PackageManager/res/bgApp.png")" = red
check "red: package source replaced" test "$(cat "$sd/$qg")" = red
check "red: installed Quick Guide follows its package" test "$(cat "$sd/App/Onion_Manual/page1.png")" = red
check "red: app that is not installed is not created" test ! -e "$sd/App/Commander_Italic"
check "red: RetroArch title colour" has_line "$sd/RetroArch/.retroarch/assets/rgui/Onion.cfg" 'rgui_title_color = "0xFFc43b59"'
check "red: AdvanceMENU accents" test "$(grep -c 9e2c45 "$sd/BIOS/.advance/advmenu.rc")" -eq 2
check "red: other AdvanceMENU settings untouched" has_line "$sd/BIOS/.advance/advmenu.rc" 'ui_mode custom 7247c2'
check "red: PCSX package and installed menu colour" test "$(grep -c '^selection_color=9e2c45$' "$sd/$pcsx_pkg" "$sd/RApp/PCSX-ReARMed/skin/skin.txt" | grep -c ':1$')" -eq 2
check "red: state remembers the theme" test "$(cat "$sd/.tmp_update/config/.systemSkin")" = "$sd/Themes/Red"

apply_system_skin "$sd/Themes/DiMo/"
check "onion: Package Manager artwork restored" test "$(cat "$sd/App/PackageManager/res/bgApp.png")" = onion
check "onion: installed Quick Guide restored" test "$(cat "$sd/App/Onion_Manual/page1.png")" = onion
check "onion: RetroArch title colour restored" has_line "$sd/RetroArch/.retroarch/assets/rgui/Onion.cfg" 'rgui_title_color = "0xFF9160fd"'
check "onion: AdvanceMENU accents restored" test "$(grep -c 7247c2 "$sd/BIOS/.advance/advmenu.rc")" -eq 3
check "onion: PCSX colour restored" has_line "$sd/RApp/PCSX-ReARMed/skin/skin.txt" 'selection_color=8526eb'
check "onion: state cleared" test ! -e "$sd/.tmp_update/config/.systemSkin"

echo custom > "$sd/App/PackageManager/res/bgApp.png"
apply_system_skin "$sd/Themes/DiMo/"
check "no skin applied: switching between plain themes copies nothing" test "$(cat "$sd/App/PackageManager/res/bgApp.png")" = custom
unset SDROOT
end

begin system_skin_sets_match
theme_system="$ROOT/static/build/Themes/Silky RedOnion/system"
defaults="$ROOT/static/build/.tmp_update/res/system-skin-default"
(cd "$theme_system" && find . -type f | sort) > "$TMP/theme"
(cd "$defaults" && find . -type f | sort) > "$TMP/defaults"
check "every crimson file has an Onion original" cmp -s "$TMP/theme" "$TMP/defaults"
check "the set is not empty" test "$(wc -l < "$TMP/theme")" -gt 30
# The originals must be the files the build ships in those places.
source_of() { # path on the SD card -> source file in this repository
    case "$1" in
    App/PackageManager/res/*) echo "$ROOT/src/packageManager/res/${1##*/}" ;;
    "App/PackageManager/data/App/Activity Tracker/App/PlayActivity/res/"*) echo "$ROOT/src/playActivityUI/res/${1##*/}" ;;
    App/PackageManager/data/*) p=${1#App/PackageManager/data/} && echo "$ROOT/static/packages/$p" ;;
    .tmp_update/res/toggle-on.png | .tmp_update/res/toggle-off.png) echo "$ROOT/static/build/.tmp_update/res/${1##*/}" ;;
    .tmp_update/res/*) [ -f "$ROOT/src/themeSwitcher/res/${1##*/}" ] && echo "$ROOT/src/themeSwitcher/res/${1##*/}" ;;
    esac
}
mismatch=0
while IFS= read -r rel; do
    rel=${rel#./}
    src=$(source_of "$rel")
    [ -n "$src" ] && [ -f "$src" ] || continue # SearchFilter: submodule
    cmp -s "$src" "$defaults/$rel" || { echo "    differs: $rel"; mismatch=1; }
done < "$TMP/defaults"
check "originals match the shipped files" test $mismatch -eq 0
check "themeSwitcher runs the script" grep -q 'system_skin.sh' "$ROOT/src/themeSwitcher/installTheme.h"
end

# ---- script/shellect.sh: START leaves the app without SIGKILL ----

SHELLECT="$ROOT/static/build/.tmp_update/script/shellect.sh"

begin shellect_start_quits_own_terminal_only
extract_fn "$SHELLECT" quit_terminal > "$TMP/quit.sh"
# A terminal stand-in named st that runs its -c string itself: a script with
# a #! line (the kernel names the process after the file). A copy of sh
# named st is not a shell when sh is BusyBox (applet "st" not found).
printf '#!/bin/sh\n[ "$1" = -c ] && eval "$2"\n' > "$TMP/st"
chmod +x "$TMP/st"
# st -e sh script.sh: the menu runs in a shell under the terminal.
"$TMP/st" -c "sh -c 'term_reset() { :; }; . \"$TMP/quit.sh\"; quit_terminal'; echo still-open" > "$TMP/out" 2>&1
rc=$?
check "the menu's own terminal is asked to quit (SIGTERM, 143)" test $rc -eq 143
check "nothing runs after the terminal quits" sh -c "! grep -q still-open '$TMP/out'"
sh -c "term_reset() { :; }; . '$TMP/quit.sh'; quit_terminal"
check "no terminal above: the menu just leaves" test $? -eq 1
check "no name-based kill left (it hit Open MainUI in mainui-test)" sh -c "! grep -v '^[[:space:]]*#' '$SHELLECT' | grep -q pkill"
check "end of input leaves the key loop" grep -q '\[ -n "\$key" \] || exit 1' "$SHELLECT"
check "MENU (a lone Esc) leaves like START" grep -q 'stty min 0 time 1' "$SHELLECT"
check "with -m only Up/Down, A and MENU are accepted" grep -q "A2|B2|\"\$space\"?) ;;" "$SHELLECT"
# (two menus: the terminal's and the new UI's, both with -m)
check "OTA menus leave with MENU only (-m: START ignored)" test "$(grep -c 'shellect.sh -m -s "${3:-1}" -t' "$ROOT/static/build/.tmp_update/script/ota_update.sh")" -eq "$(grep -c 'shellect.sh ' "$ROOT/static/build/.tmp_update/script/ota_update.sh")"
check "OTA menus all go through ota_menu" test "$(grep -c '^	ota_menu "' "$ROOT/static/build/.tmp_update/script/ota_update.sh")" -eq 3
check "with -m MENU returns 2 instead of closing the terminal" grep -q '\[ -z "\$menu_only_exit" \] || { term_reset; exit 2; }' "$SHELLECT"
end

begin all_games_notes_have_the_a_button
# All games' notes in Tweaks (the result of making the list, "Turn All
# games on first.") said "Press A to close" in their text; the other
# dialogs draw their buttons (Rob). A's button is drawn under them now.
AGM="$ROOT/src/tweaks/all_games_menu.h"
check "both notes use the dialog with A's button" test "$(grep -c '__showInfoDialogButton("All games"' "$AGM")" -eq 2
check "no note of All games writes the button in its text" sh -c "! grep -qF '\\nPress A' '$AGM' '$ROOT/src/tweaks/all_games.h'"
check "the note dialog draws A's button alone" grep -q 'if (!_dialog_a_only)' "$ROOT/src/common/theme/render/dialog.h"
end

begin header_path_in_the_title_colour
# The earlier levels of the header's path ("Tweaks >") were a fixed grey:
# foreign on a theme with a strong tint (zazzagone, light green bar, dark
# green titles). Now the title colour, 65% over the bar (path_colour.h).
if cc -std=c99 -w -o "$TMP/test_path_colour" "$ROOT/test/test_path_colour.c" 2> /dev/null; then
    check "test_path_colour passes" sh -c '"$1" > /dev/null' _ "$TMP/test_path_colour"
else
    check "test_path_colour builds (path_colour.h)" false
fi
fn=$(sed -n '/^static int _header_pathPiece(/,/^}/p' "$ROOT/src/common/theme/render/header.h")
check "the path takes the title colour over the bar" sh -c 'printf "%s\n" "$1" | grep -q "header_pathChannel(t.r, b.r)"' _ "$fn"
check "no fixed grey left" sh -c '! printf "%s\n" "$1" | grep -q "{100, 100, 106}"' _ "$fn"
end

# Silky RedOnion's console icons are KyleBing's pictures, as its carousel
# (Amiga500, 4.6.0-b3): an update replaces the files the consoles point to.
# The old ones stay as an icon pack, Silky RedOnion classic.
begin silky_icons_are_kylebing
T="$ROOT/static/build/Themes/Silky RedOnion/icons"
K="$ROOT/static/build/Icons/RedOnion Consoles by KyleBing"
C="$ROOT/static/build/Icons/Silky RedOnion classic"
differ=""; kept=""; same=""
for f in "$K"/*.png; do
    b=${f##*/}
    cmp -s "$f" "$T/$b" || differ="$differ $b"
    [ -f "$C/$b" ] || kept="$kept $b"
    cmp -s "$f" "$C/$b" && same="$same $b"
done
check "the theme's console icons are KyleBing's:$differ" test -z "$differ"
check "the old ones kept as a pack:$kept" test -z "$kept"
check "and they are the old pictures:$same" test -z "$same"
check "the pack says how to have them back" grep -q 'Apply icon pack > Silky RedOnion classic' "$C/README.txt"
for f in allgames.png search.png gametank.png; do
    check "the theme's own $f stays" test -f "$T/$f"
done
check "the classic pack has only console icons" sh -c 'test "$(ls "$1"/*.png | wc -l)" -eq "$(ls "$2"/*.png | wc -l)"' _ "$C" "$K"
end

# Tweaks' busy dialogs ("Making the list...", "Applying tool...") had three
# empty lines under the text for the dots, drawn in the screen's middle: a
# box half the screen high (Amiga500). The dots now go in the box under the
# text, and the box ends under them.
begin busy_dialog_closed_under_the_dots
DH="$ROOT/src/common/theme/render/dialog.h"
# Then no moving dots at all (Amiga500): the box with its text only, as
# Themes' "Installing the theme...".
check "no moving dots in busy or progress dialogs" sh -c "! grep -q '_dialog_dots' '$DH' && ! grep -q 'progress_dot.h' '$DH'"
check "the box closed under its text" grep -q '(buttons ? 22.0 \* g_scale + btn_h : 0) + pad;' "$DH"
check "Tweaks' tools use it" grep -q 'theme_renderDialogBusy(screen, title_str, message_str);' "$ROOT/src/tweaks/tools.h"
check "the GameSwitcher's Saving too, the title alone" grep -q 'theme_renderDialogBusy(screen, "Saving", "");' "$ROOT/src/gameSwitcher/gs_popMenu.h"
check "no text: no empty line" grep -q 'bool no_text = _dialog_busy && (message_str == NULL || !\*message_str);' "$DH"
check "no empty lines under Applying tool" grep -q 'msg_apply\[\] = "Applying tool...";' "$ROOT/src/tweaks/tools.h"
check "the first frame as tall as the others" sh -c "grep -q '_toolDialog(tool_name, msg_apply, true); // its box' '$ROOT/src/tweaks/tools.h' && grep -q '_toolDialog(\"All games\", busy, true); // its box' '$ROOT/src/tweaks/all_games_menu.h'"
end

# Hidden labels blanked the strings of every .lang file (Expert, Games,
# Settings..., the footer's OK, BACK...); Open MainUI uses the same strings
# for page titles, which went too (NanoSwitch). Open MainUI and our apps
# read "hideLabels" from the theme: no language file is changed any more
# (robcodedev's themefix_red.md, 6/12).
begin hidden_labels_leave_languages_alone
check "no strings blanked anywhere" sh -c "! grep -rn --include='*.c' --include='*.h' 'lang_removeIconLabels' '$ROOT/src'"
check "ThemeSwitcher applies a theme without it" sh -c "! grep -q 'json_setString(root, \"15\", \" \")' '$ROOT/src/common/system/lang.h'"
check "our apps read lang/, not the old lang_backup" sh -c "! grep -q 'lang_backup' '$ROOT/src/common/system/lang.h' || ! sed -n '/^bool lang_getFilePath/,/^}/p' '$ROOT/src/common/system/lang.h' | grep -q BACKUP"
check "the footer still hides its hints from the theme" grep -q 'if (!theme()->hideLabels.hints) {' "$ROOT/src/common/theme/render/footer.h"
end

# The installer deleted lang_backup before the migrations ran: the strings
# blanked in a language the user added could not be put back (00035).
begin installer_keeps_lang_backup
check "lang_backup not deleted" sh -c "! grep -q 'rm -rf /mnt/SDCARD/miyoo/app/lang_backup' '$ROOT/static/dist/miyoo/app/.tmp_update/install.sh'"
end


# Migration 00035: the strings hidden labels blanked before 4.6.0 put back
# from lang_backup, only those, only when blank (themefix_red.md).
begin migration_restores_blanked_lang_labels
MIG35="$ROOT/static/build/.tmp_update/script/migration/00035_restore_lang_labels.sh"
L="$TMP/l35/lang"; B="$TMP/l35/lang_backup"
mkdir -p "$L" "$B"
printf '{"lang":"English","0":" ","2":"Juegos","15":" ","88":" ","200":" ","999":"Mine"}\n' > "$L/en.lang"
printf '{"lang":"English","0":"Expert","2":"Games","15":"Settings","88":" ","200":"Kept?","999":"Old"}\n' > "$B/en.lang"
printf '{"lang":"Mine","15":" "}\n' > "$L/my.lang"
printf '{"lang":"Clean","15":"Settings"}\n' > "$L/clean.lang"
printf '{"lang":"Clean","15":"Settings"}\n' > "$B/clean.lang"
printf '{"lang":' > "$L/bad.lang"; printf '{"15":"Settings"}\n' > "$B/bad.lang"
cp "$L/my.lang" "$TMP/l35/my.before"; cp "$L/clean.lang" "$TMP/l35/clean.before"
touch -d '2000-01-01 00:00:00' "$L/clean.lang"
LANG_DIR="$L" LANG_BACKUP="$B" JQ=jq sh "$MIG35"; rc=$?
check "runs to the end" test $rc -eq 0
jq35() { jq -e "$@" > /dev/null; }
check "blanked tab and footer strings back" jq35 '."0" == "Expert" and ."15" == "Settings"' "$L/en.lang"
check "a string blank in the copy too stays blank" jq35 '."88" == " "' "$L/en.lang"
check "a translation the user changed is kept" jq35 '."2" == "Juegos"' "$L/en.lang"
check "another blank string is not one of the 14: left" jq35 '."200" == " "' "$L/en.lang"
check "custom ids kept" jq35 '."999" == "Mine" and .lang == "English"' "$L/en.lang"
check "a language with no copy left as it is" cmp -s "$L/my.lang" "$TMP/l35/my.before"
check "nothing to put back: not written" sh -c "cmp -s '$L/clean.lang' '$TMP/l35/clean.before' && [ -z \"\$(find '$L/clean.lang' -newer '$MIG35')\" ]"
check "a broken file left as it is" test "$(cat "$L/bad.lang")" = '{"lang":'
check "lang_backup kept" test -f "$B/en.lang"
check "no temporary file left" sh -c "! ls '$L'/*.tmp 2> /dev/null | grep -q ."
cp "$L/en.lang" "$TMP/l35/en.after"
LANG_DIR="$L" LANG_BACKUP="$B" JQ=jq sh "$MIG35"
check "a second run changes nothing" cmp -s "$L/en.lang" "$TMP/l35/en.after"
LANG_DIR="$L" LANG_BACKUP="$TMP/l35/none" JQ=jq sh "$MIG35"; rc=$?
check "no lang_backup: nothing to do" test $rc -eq 0
# A write cut short with no error (a full card): the language kept whole
printf '{"lang":"Short","15":" "}\n' > "$L/short.lang"
printf '{"15":"Settings"}\n' > "$B/short.lang"
cp "$L/short.lang" "$TMP/l35/short.before"
cat > "$TMP/l35/jqcut" << 'EOF'
#!/bin/sh
case "$*" in *reduce*) jq "$@" | head -c 12; exit 0 ;; esac
exec jq "$@"
EOF
chmod +x "$TMP/l35/jqcut"
LANG_DIR="$L" LANG_BACKUP="$B" JQ="$TMP/l35/jqcut" sh "$MIG35"
check "a write cut short is not put in place" cmp -s "$L/short.lang" "$TMP/l35/short.before"
check "and its temporary file removed" test ! -e "$L/short.lang.tmp"
end
# Tweaks > Home screen > Manage consoles (robcodedev's plan, Amiga500
# 4.6.0-b3): Games and Expert, each console a switch ("hide" in its
# config.json, manage_consoles.h, tested by test_manage_consoles); All
# games is one of its rows, no longer in Look and feel.
begin manage_consoles_in_tweaks
MM="$ROOT/src/tweaks/main_menu.h"
MC="$ROOT/src/tweaks/manage_consoles_menu.h"
check "Home opens Manage consoles" sh -c "sed -n '/^void menu_homeScreen/,/^}/p' '$MM' | grep -A2 '.label = \"Manage consoles...\"' | grep -q 'action = menu_manageConsoles}'"
check "Home opens Manage apps" sh -c "sed -n '/^void menu_homeScreen/,/^}/p' '$MM' | grep -A2 '.label = \"Manage apps...\"' | grep -q 'action = menu_manageApps}'"
check "Manage apps: Apps and Apps order" sh -c "grep -q '.label = \"Apps...\", .action = menu_manageAppsList' '$MC' && grep -q '.label = \"Apps order...\", .action = menu_orderApps' '$MC'"
check "Manage apps reads App" grep -q 'return kind == MC_APPS ? MC_APP : kind == MC_EXPERT ? MC_RAPP : MC_EMU;' "$MC"
check "Tweaks' switch never hides it" sh -c "sed -n '/^static void _mc_action_toggle/,/^}/p' '$MC' | grep -q 'if (hidden && !mc_mayHide(&_mc_items\[i\], _mc_kind)) {'"
check "Expert only with a system in it" grep -q 'if (mc_scan(MC_RAPP, true, _mc_items, MC_MAX) > 0)' "$MC"
check "Games and Expert" sh -c "grep -q '.label = \"Games consoles...\", .action = menu_manageGames' '$MC' && grep -q '.label = \"Expert consoles...\", .action = menu_manageExpert' '$MC'"
check "a console's switch writes hide" sh -c "sed -n '/^static void _mc_action_toggle/,/^}/p' '$MC' | grep -q 'mc_setHidden(_mc_items\[i\].config, hidden)'"
check "a failed write puts the switch back" sh -c "sed -n '/^static void _mc_action_toggle/,/^}/p' '$MC' | grep -q 'item->value = _mc_items\[i\].hidden ? 0 : 1;'"
check "All games' row makes its list (all_games.sh)" sh -c "sed -n '/^static void _mc_action_allGames/,/^}/p' '$MC' | grep -q 'action_setAllGames(pt);'"
# named as the collection it makes (robcodedev, 6/12)
check "Refresh \"All games\" collection on the Games page" grep -q '.label = "Refresh \\"All games\\" collection",' "$MC"
check "Refresh and Show all consoles above the consoles" sh -c "sed -n '/^static void _mc_build/,/^}/p' '$MC' | awk '/Show all consoles/{s=NR} /ListItem item = \{.item_type = TOGGLE/{if(!f)f=NR} END{exit !(s && f && s < f)}'"
check "Show all consoles asks first" sh -c "sed -n '/^static void _mc_action_showAll/,/^}/p' '$MC' | grep -q '_confirmReset('"
# _confirmReset() leaves the keys off when A says yes, for the reset to
# end with _notifyResetDone(): without it Up and Down did nothing
# afterwards, Tweaks stuck (Amiga500, Mini Plus, 6/12).
check "Show all consoles turns the keys on again" sh -c "sed -n '/^static void _mc_action_showAll/,/^}/p' '$MC' | grep -q '_notifyResetDone(_mc_title());'"
check "All games left out of Look" sh -c "! sed -n '/^void menu_look(/,/^}/p' '$ROOT/src/tweaks/menus.h' | grep -q 'action_setAllGames'"
check "the lists freed with the others" sh -c "grep -q 'list_free(&_menu_manage_list);' '$ROOT/src/tweaks/appstate.h'"
check "the unit test is in the suite" grep -q 'test_manage_consoles' "$ROOT/test/Makefile.unit"
# Moving consoles (Open MainUI rc6's "order", robcodedev's rules 6/12):
# Games order / Expert order, Left and Right move a console one place,
# written at once; Default order asks first and keeps All games first.
check "Games order in Manage consoles" grep -q '.label = "Games order...", .action = menu_orderGames' "$MC"
check "a move writes order for the places that changed" sh -c "sed -n '/^static void _mc_action_move/,/^}/p' '$MC' | grep -q 'mc_setOrder(_mc_items\[i\].config, mc_orderAt(i))'"
check "held at the top: nothing read again" sh -c "sed -n '/^static void _mc_action_move/,/^}/p' '$MC' | grep -q 'if (last < 0) { // held at the top or the bottom'"
check "Default order asks, then turns the keys on" sh -c "sed -n '/^static void _mc_action_defaultOrder/,/^}/p' '$MC' | grep -q '_confirmReset(' && sed -n '/^static void _mc_action_defaultOrder/,/^}/p' '$MC' | grep -q '_notifyResetDone(\"Order\");'"
check "the order page freed with the others" grep -q 'list_free(&_menu_manage_order);' "$ROOT/src/tweaks/appstate.h"
# Pick up (robcodedev, 6/12): A picks a console up, Up and Down carry it,
# A puts it down through the same move, B puts it back; Tweaks' own keys
# come after, and MENU still closes it.
TW="$ROOT/src/tweaks/tweaks.c"
check "order keys before Tweaks' own" sh -c "awk '/mc_orderKeys\(keystate, changed_key, &key_changed\)/{k=NR} /list_keyUp\(menu_stack/{u=NR} END{exit !(k && u && k < u)}' '$TW'"
check "A puts it down through the move" sh -c "sed -n '/^static bool mc_orderKeys/,/^}/p' '$MC' | grep -q '_mc_action_move(row);'"
check "B puts it back" sh -c "sed -n '/^static bool mc_orderKeys/,/^}/p' '$MC' | grep -A1 'SW_BTN_B\] == PRESSED' | grep -q '_mc_pick_end();'"
check "MENU still closes Tweaks" sh -c "sed -n '/^static bool mc_orderKeys/,/^}/p' '$MC' | grep -A1 'key == SW_BTN_MENU' | grep -q 'return false;'"
# Default order at the top (Andy, 6/12), the consoles after it, the
# cursor on the first console; A on Default order is not a pick-up.
check "Default order above the consoles" sh -c "sed -n '/^static void _mc_order_open/,/^}/p' '$MC' | awk '/\\.label = \"Default order\"/{d=NR} /for \\(int i = 0; i < _mc_count; i\\+\\+\\)/{f=NR} END{exit !(d && f && d < f)}'"
check "the cursor on the first console" sh -c "sed -n '/^static void _mc_order_open/,/^}/p' '$MC' | grep -q '_mc_order_show(0);'"
check "A on Default order picks nothing up" sh -c "sed -n '/^static bool mc_orderKeys/,/^}/p' '$MC' | grep -q 'int at = list->active_pos - MC_ORDER_TOP;'"
# Sort A to Z and Z to A under Default order, L1 and R1 carry it to the
# top and the bottom (robcodedev, Open MainUI 1.2.1)
check "three rows above the consoles" grep -q '^#define MC_ORDER_TOP 3$' "$MC"
check "Sort A to Z and Sort Z to A" sh -c "sed -n '/^static void _mc_order_open/,/^}/p' '$MC' | grep -q '.label = \"Sort A to Z\",' && sed -n '/^static void _mc_order_open/,/^}/p' '$MC' | grep -q '.label = \"Sort Z to A\",'"
check "a sort numbers every one by name" sh -c "sed -n '/^static void _mc_sortByName/,/^}/p' '$MC' | grep -q 'mc_numberByName(_mc_items, _mc_count, descending);'"
check "L1 and R1 carry it to the top and the bottom" sh -c "sed -n '/^static bool mc_orderKeys/,/^}/p' '$MC' | grep -q 'int at = ks\[SW_BTN_L1\] == PRESSED ? 0 : _mc_count - 1;'"
# Left on the first console, Right on the last: no move to the other end
# (every console renumbered, some 56 files written)
check "no wrap at the ends" sh -c "sed -n '/^static bool mc_orderKeys/,/^}/p' '$MC' | grep -A2 'at == 0 && ks\[SW_BTN_LEFT\] >= PRESSED' | grep -q 'return true;'"
# Settings order picks up the same way (main_menu.h), its keys also
# before Tweaks' own (test_tweaks_settings_order runs the rest)
check "Settings order keys before Tweaks' own" sh -c "awk '/setorder_pickKey\(order_key\(keystate, changed_key\), &key_changed\)/{k=NR} /list_keyUp\(menu_stack/{u=NR} END{exit !(k && u && k < u)}' '$TW'"
# Left and Right reach it too: the ends stay (no wrap), as in Games order
check "Left and Right go to Settings order" sh -c "sed -n '/^static int order_key/,/^}/p' '$TW' | grep -q 'return ORDER_KEY_LEFT;' && sed -n '/^static int order_key/,/^}/p' '$TW' | grep -q 'return ORDER_KEY_RIGHT;'"
end

# Search left out consoles hidden in Manage consoles and searched All games,
# whose games came twice (robcodedev's plan): SearchFilter skips "hide" and
# "externalcache" (tested there: make -C test test-skip).
begin search_skips_hidden_and_all_games
SF="$ROOT/third-party/SearchFilter/src"
check "hide and externalcache read" sh -c "grep -q 'config.hide = isSet(\"hide\");' '$SF/common/ConfigEmu.hpp' && grep -q 'config.externalcache = isSet(\"externalcache\");' '$SF/common/ConfigEmu.hpp'"
check "skipped before its folders are looked for" sh -c "sed -n '/for (auto &config : configs)/,\$p' '$SF/search/search.hpp' | awk '/if \(searchSkips\(config\)\)/ && !s { s = NR } /fullpath\(emu_path, config.rompath\)/ && !f { f = NR } END { exit !(s && f && s < f) }'"
end

begin icon_pack_redonion_consoles
# KyleBing's console pictures as an icon pack for the Games grid (Tweaks >
# Icons > Apply icon pack), in the build: each picture under a Default
# pack name (else it is never applied), 120x130 as Default's, CC BY 4.0
# credited in the folder.
PACK="$ROOT/static/build/Icons/RedOnion Consoles by KyleBing"
DEF="$ROOT/static/build/Icons/Default"
check "the pack is there" test -d "$PACK"
check "its licence names KyleBing and CC BY 4.0" sh -c 'grep -q KyleBing "$1/LICENSE.txt" && grep -q "CC BY 4.0" "$1/LICENSE.txt"' _ "$PACK"
for f in "$PACK"/*.png; do
    n=${f##*/}
    case "$n" in saturn.png) continue ;; esac  # Default has none: Saturn gets one
    check "$n: a Default icon name" test -f "$DEF/$n"
done
check "about 55 pictures" test "$(ls "$PACK"/*.png | wc -l)" -ge 50
end

begin search_entry_keeps_the_users_keys
# Search's console entry (Emu/SEARCH/config.json) is copied again at each
# update (its install.sh) and after an icon is applied (apply_icons.h):
# the name, hide and order set in Manage consoles went back to the package's.
SI="$ROOT/static/packages/App/Search (Find your games)/App/Search/install.sh"
eval "$(extract_fn "$SI" install_search_config)"
printf '{\n"label":" Search ",\n"icon":"new.png",\n"rompath":"../../App/Search/data"\n}\n' > "$TMP/pkg.json"
printf '{\n"label":"Find",\n"icon":"old.png",\n"hide":1,\n"order":40\n}\n' > "$TMP/emu.json"
JQ=jq install_search_config "$TMP/pkg.json" "$TMP/emu.json"
check "name, hide and order kept" sh -c 'jq -e ".label == \"Find\" and .hide == 1 and .order == 40" "$1" > /dev/null' _ "$TMP/emu.json"
check "the rest from the package" sh -c 'jq -e ".icon == \"new.png\" and .rompath == \"../../App/Search/data\"" "$1" > /dev/null' _ "$TMP/emu.json"
check "no tmp file left" test ! -e "$TMP/emu.json.tmp"
printf '{ broken\n' > "$TMP/emu.json"
JQ=jq install_search_config "$TMP/pkg.json" "$TMP/emu.json"
check "a damaged entry: the package's copy" cmp -s "$TMP/pkg.json" "$TMP/emu.json"
rm -f "$TMP/emu.json"
JQ=jq install_search_config "$TMP/pkg.json" "$TMP/emu.json"
check "no entry yet: the package's copy" cmp -s "$TMP/pkg.json" "$TMP/emu.json"
check "install.sh uses it" grep -q '^    install_search_config \$sysdir/res/search_config.json \$emudir/config.json \$sysdir/config/.search_kept.json$' "$SI"
# A full update removes Emu/SEARCH first (installer remove_old_search): the
# entry kept aside, then put back by install_search_config, the copy gone.
IN="$ROOT/static/dist/miyoo/app/.tmp_update/install.sh"
eval "$(extract_fn "$IN" remove_old_search)"
mkdir -p "$TMP/Emu/SEARCH"
printf '{\n"label":"Find",\n"icon":"old.png",\n"hide":1,\n"order":40\n}\n' > "$TMP/Emu/SEARCH/config.json"
SEARCH_DIR="$TMP/Emu/SEARCH" SEARCH_KEPT="$TMP/kept.json" remove_old_search > /dev/null
check "update: Emu/SEARCH removed, its entry kept" sh -c 'test ! -e "$1" && test -f "$2"' _ "$TMP/Emu/SEARCH" "$TMP/kept.json"
rm -rf "$TMP/Emu/SEARCH" # as the update leaves it
mkdir -p "$TMP/Emu/SEARCH"
JQ=jq install_search_config "$TMP/pkg.json" "$TMP/Emu/SEARCH/config.json" "$TMP/kept.json"
check "update: name, hide and order back" sh -c 'jq -e ".label == \"Find\" and .hide == 1 and .order == 40 and .icon == \"new.png\"" "$1" > /dev/null' _ "$TMP/Emu/SEARCH/config.json"
check "update: the kept copy removed" test ! -e "$TMP/kept.json"
rm -rf "$TMP/Emu/SEARCH"
SEARCH_DIR="$TMP/Emu/SEARCH" SEARCH_KEPT="$TMP/kept.json" remove_old_search > /dev/null
check "no entry before the update: nothing kept" test ! -e "$TMP/kept.json"
AI="$ROOT/src/common/utils/apply_icons.h"
check "an icon applied: the user's keys kept" grep -q '        _copySearchConfig(content);' "$AI"
check "no plain copy over Search's entry" sh -c '! grep -q "cp .*SEARCH_CONFIG_SRC" "$1"' _ "$AI"
end

begin pacman_install_keeps_hide_and_order
# Manage consoles (Tweaks) writes "hide" and "order" in a console's
# config.json; an update reinstalls every package with cp -rf and kept only
# the name and the image folder: a hidden console came back after each OTA.
PACMAN="$ROOT/src/packageManager/script/pacman_install.sh"
eval "$(extract_fn "$PACMAN" get_json_number)"
eval "$(extract_fn "$PACMAN" set_json_number)"
printf '{\n  "label": "SNES",\n  "hidebios": 1,\n  "hide" : 1,\n  "order": 30\n}\n' > "$TMP/user.json"
check "hide read, not hidebios" test "$(get_json_number hide < "$TMP/user.json")" = 1
check "order read" test "$(get_json_number order < "$TMP/user.json")" = 30
printf '{\n  "label": "SNES"\n}\n' > "$TMP/none.json"
check "nothing read when the key is missing" test -z "$(get_json_number hide < "$TMP/none.json")"
printf '{\n  "hide": true\n}\n' > "$TMP/b.json"
check "true read as true" test "$(get_json_number hide < "$TMP/b.json")" = true
# into a package's config.json without the keys
printf '{\n"label":"SNES",\n"hidebios": 0,\n"rompath":"../../Roms/SFC"\n}\n' > "$TMP/config.json"
set_json_number hide 1 "$TMP/config.json"
set_json_number order 30 "$TMP/config.json"
check "added: hide" sh -c 'jq -e ".hide == 1" "$1" > /dev/null' _ "$TMP/config.json"
check "added: order" sh -c 'jq -e ".order == 30" "$1" > /dev/null' _ "$TMP/config.json"
check "the rest kept (hidebios, rompath)" sh -c 'jq -e ".hidebios == 0 and .rompath == \"../../Roms/SFC\" and .label == \"SNES\"" "$1" > /dev/null' _ "$TMP/config.json"
# into one that has them
printf '{\n"label":"SNES",\n"hide": 0,\n"order": 5\n}\n' > "$TMP/config.json"
set_json_number hide 1 "$TMP/config.json"
set_json_number order 30 "$TMP/config.json"
check "replaced: hide and order" sh -c 'jq -e ".hide == 1 and .order == 30" "$1" > /dev/null' _ "$TMP/config.json"
check "no tmp file left" test ! -e "$TMP/config.json.tmp"
fn=$(cat "$PACMAN")
check "the update reads them from the user's file" sh -c 'printf "%s\n" "$1" | grep -q "preserved_hide=\$(get_json_number hide < \"\$config\")"' _ "$fn"
check "and puts them back after the copy" sh -c 'awk "/cp -rf \"\\\$FILE\"/{a=NR} /set_json_number hide \"\\\$preserved_hide\"/{b=NR} /set_json_number order \"\\\$preserved_order\"/{c=NR} END{exit !(a && b > a && c > a)}" "$1"' _ "$PACMAN"
end

begin pacman_install_keeps_flatlist
# Manage consoles > ROM lists (Tweaks, Open MainUI 1.2.1) writes "flatlist"
# in a console's config.json; an update reinstalls the package with cp -rf,
# and a console set to Flat went back to folders after each OTA.
PACMAN="$ROOT/src/packageManager/script/pacman_install.sh"
eval "$(extract_fn "$PACMAN" get_json_number)"
eval "$(extract_fn "$PACMAN" set_json_number)"
printf '{\n  "label": "SNES",\n  "flatlist": 1\n}\n' > "$TMP/user.json"
check "flatlist read" test "$(get_json_number flatlist < "$TMP/user.json")" = 1
printf '{\n"label":"SNES",\n"rompath":"../../Roms/SFC"\n}\n' > "$TMP/config.json"
set_json_number flatlist 1 "$TMP/config.json"
check "put back into the package's file, the rest kept" sh -c 'jq -e ".flatlist == 1 and .rompath == \"../../Roms/SFC\" and .label == \"SNES\"" "$1" > /dev/null' _ "$TMP/config.json"
check "the update reads it from the user's file" grep -q 'preserved_flatlist=$(get_json_number flatlist < "$config")' "$PACMAN"
check "and puts it back after the copy" sh -c 'awk "/cp -rf \"\\\$FILE\"/{a=NR} /set_json_number flatlist \"\\\$preserved_flatlist\"/{b=NR} END{exit !(a && b > a)}" "$1"' _ "$PACMAN"
end

begin pacman_install_keeps_a_label_with_sed_characters
# An update reinstalls each package, then puts the user's console name and
# image folder back with sed: an "&" in the name became the text sed had
# matched, config.json was no longer JSON and Open MainUI left the console
# out (hokuzhiroku, 4.6.0-b2: the whole SNES gone); a "," ended the sed
# command and the name went back to the package's.
PACMAN="$ROOT/src/packageManager/script/pacman_install.sh"
eval "$(extract_fn "$PACMAN" set_json_value)"
# The value is the JSON text get_json_value read (A\\B for A\B): it goes
# back as it was, character for character.
for name in 'Super Nintendo & SFC' 'SNES, Japan' 'A\\B' 'R&D, 1/2' 'x\&y'; do
    printf '{\n"label":"SNES",\n"icon":"../../Icons/Default/sfc.png",\n"rompath":"../../Roms/SFC"\n}\n' > "$TMP/config.json"
    set_json_value label "$name" "$TMP/config.json"
    check "the name \"$name\" is put back as it was" test "$(sed -n 2p "$TMP/config.json")" = "\"label\": \"$name\","
    check "the rest of the file stays (\"$name\")" test "$(sed -n '1p;3,5p' "$TMP/config.json")" = "$(printf '{\n"icon":"../../Icons/Default/sfc.png",\n"rompath":"../../Roms/SFC"\n}')"
done
printf '{\n"imgpath":"../../Roms/SFC/Imgs"\n}\n' > "$TMP/config.json"
set_json_value imgpath "../../Roms/SFC/Boxart" "$TMP/config.json"
check "an image folder is put back as before" grep -q '"imgpath": "../../Roms/SFC/Boxart"' "$TMP/config.json"
# The whole way, as an update does it: read from the user's file, then put
# into the package's. get_json_value cut the name at the first ":" ("Game
# Boy: Color" came back "Game Boy") and at an escaped quote (config.json
# broken, the console out of the menu).
eval "$(extract_fn "$PACMAN" get_json_value)"
for name in 'Game Boy: Color' 'Say \"hi\" games' 'A\\B' 'Super Nintendo & SFC' 'SNES, Japan'; do
    printf '{\n  "label" : "%s",\n  "icon": "a:b"\n}\n' "$name" > "$TMP/user.json"
    printf '{\n"label":"SNES",\n"icon":"a:b"\n}\n' > "$TMP/config.json"
    got=$(get_json_value label < "$TMP/user.json")
    check "the name '$name' is read whole" test "$got" = "$name"
    set_json_value label "$got" "$TMP/config.json"
    check "and comes back as it was ('$name')" test "$(sed -n 2p "$TMP/config.json")" = "\"label\": \"$name\","
done
check "a name not in the file: nothing" test -z "$(printf '{"icon":"a"}\n' | get_json_value label)"
check "the first of two" test "$(printf '"imgpath":"x",\n"imgpath":"y"\n' | get_json_value imgpath)" = x
check "it uses sed -r, as the firmware's BusyBox 1.20.2 (no -E)" sh -c 'extract_fn() { sed -n "/^$2() {/,/^}/p" "$1"; }; extract_fn "$1" get_json_value | grep -q "sed -nr "' _ "$PACMAN"
unset -f set_json_value get_json_value
end

begin app_short_labels_for_the_apps_grid
# Open MainUI 1.2.1's Apps grid shows "labelshort" under each icon (the
# list keeps "label"): the two long RedOnion names get a short one. An
# update keeps the user's "label" with sed: "labelshort" must stay.
PKG="$ROOT/static/packages/App"
check "Battery Monitor's short name" sh -c 'jq -e ".label == \"RedOnion Battery Monitor\" and .labelshort == \"Battery Monitor\"" "$1" > /dev/null' _ "$PKG/RedOnion Battery Monitor/App/BatteryMonitorUI/config.json"
check "OTA Update's short name" sh -c 'jq -e ".label == \"RedOnion OTA Update\" and .labelshort == \"OTA Update\"" "$1" > /dev/null' _ "$PKG/RedOnion OTA update/App/OtaUpdate/config.json"
PACMAN="$ROOT/src/packageManager/script/pacman_install.sh"
eval "$(extract_fn "$PACMAN" get_json_value)"
eval "$(extract_fn "$PACMAN" set_json_value)"
cp "$PKG/RedOnion OTA update/App/OtaUpdate/config.json" "$TMP/config.json"
check "the label read, not the short one" test "$(get_json_value label < "$TMP/config.json")" = "RedOnion OTA Update"
set_json_value label "My updater" "$TMP/config.json"
check "a label put back leaves labelshort" sh -c 'jq -e ".label == \"My updater\" and .labelshort == \"OTA Update\"" "$1" > /dev/null' _ "$TMP/config.json"
unset -f set_json_value get_json_value
end

begin screenscraper_information_title_on_the_left
# Its title was indented for the old terminal: in prompt's message box
# (new UI) it stood alone, off the left edge of the text under it (Andy, 4/12).
SCRAPER_MENU="$ROOT/static/build/.tmp_update/script/scraper/menu.sh"
# (written "Screenscraper_information () {", with a space: not extract_fn's form)
eval "$(sed -n '/^Screenscraper_information () {/,/^}/p' "$SCRAPER_MENU")"
clear() { :; }
press_a() { :; }
Screenscraper_information > "$TMP/ssinfo"
check "both pages are printed" test "$(grep -c 'Screenscraper.fr' "$TMP/ssinfo")" -eq 2
check "the title starts at the left edge, as the lines under it" test "$(grep -c '^= Screenscraper.fr =$' "$TMP/ssinfo")" -eq 2
unset -f clear press_a Screenscraper_information
end

begin scraper_closes_its_own_terminal_only
# The scraper menu closed its terminal with "pkill st", which matched any
# process with "st" in its name (hostapd, installUI).
SCRAPER_MENU="$ROOT/static/build/.tmp_update/script/scraper/menu.sh"
extract_fn "$SCRAPER_MENU" close_terminal > "$TMP/close.sh"
# A terminal stand-in named st that runs its -c string itself: a script with
# a #! line (the kernel names the process after the file). A copy of sh
# named st is not a shell when sh is BusyBox (applet "st" not found).
printf '#!/bin/sh\n[ "$1" = -c ] && eval "$2"\n' > "$TMP/st"
chmod +x "$TMP/st"
"$TMP/st" -c "sh -c '. \"$TMP/close.sh\"; close_terminal'; sleep 1; echo still-open" > "$TMP/out" 2>&1
rc=$?
check "the menu's own terminal is asked to quit (SIGTERM, 143)" test $rc -eq 143
check "nothing runs after the terminal quits" sh -c "! grep -q still-open '$TMP/out'"
sh -c ". '$TMP/close.sh'; close_terminal; echo returned" > "$TMP/out2"
check "no terminal above: nothing killed, it returns" grep -q returned "$TMP/out2"
check "no name-based kill left in the scraper" sh -c "! grep -v '^[[:space:]]*#' \"\$1\"/*.sh | grep -q 'pkill st'" _ "$ROOT/static/build/.tmp_update/script/scraper"
end

# ---- ota_update.sh: "Press A to continue, MENU to exit" ----

OTA_SCRIPT="$ROOT/static/build/.tmp_update/script/ota_update.sh"

begin ota_info_screen_menu_exits
for f in wait_key read_button ask_leave drop_keys keys_red; do eval "$(extract_fn "$OTA_SCRIPT" $f)"; done
eval "$(grep -E '^(ESC|CR)=' "$OTA_SCRIPT")"
NL='
'
YELLOW= NC=
printf ' ' > "$TMP/a"
wait_key "x" < "$TMP/a" > /dev/null
check "A continues" test $? -eq 0
printf 'x\n\033[Ayy ' > "$TMP/other"
wait_key "x" < "$TMP/other" > /dev/null
check "other buttons (START, the D-pad...) are ignored until A" test $? -eq 0
printf '\033' > "$TMP/menu"
out=$(wait_key "x" < "$TMP/menu")
check "MENU (a lone Esc), then nothing: leaves" test $? -eq 1
esc_x=$(printf '\033')
plain=$(printf '%s' "$out" | sed "s/$esc_x\[[0-9;]*m//g")
check "MENU asks first" sh -c 'echo "$1" | grep -q "Exit the updater? START: yes, A: no"' _ "$plain"
check "the buttons in red (START:, A:)" sh -c 'case "$1" in *"$2[31;1mSTART:"*) exit 0 ;; esac; exit 1' _ "$out" "$esc_x"
printf '\033\n' > "$TMP/menu_start"
wait_key "x" < "$TMP/menu_start" > /dev/null
check "MENU, then START: leaves" test $? -eq 1
# Without a terminal the follow-up read takes the next byte: keep MENU
# last in the input, and test "stay" with ask_leave itself.
printf ' ' > "$TMP/a"
ask_leave "q" < "$TMP/a" > /dev/null
check "asked, A: stays" test $? -eq 1
printf 'x\033' > "$TMP/menu_again"
ask_leave "q" < "$TMP/menu_again" > /dev/null
check "asked, MENU again does not answer (end of input: leaves)" test $? -eq 0
wait_key "x" < /dev/null > /dev/null
check "no input (terminal gone) leaves" test $? -eq 1
check "the version screen offers MENU to exit" grep -q 'wait_key "Press A to continue, MENU to exit" || exit 0' "$OTA_SCRIPT"
check "every Press A prompt drops the buttons pressed before" test "$(grep -c 'read -n 1 -s -r -p' "$OTA_SCRIPT")" -eq "$(grep -c 'drop_keys; read -n 1 -s -r -p' "$OTA_SCRIPT")"
check "echo off for the whole updater" grep -q "^	quiet_keys$" "$OTA_SCRIPT"
unset -f wait_key read_button ask_leave drop_keys
unset YELLOW NC
end

begin ota_connection_check_ignores_the_clock
# A device with its clock wrong (no clock battery, no time sync yet) failed
# the check on a working network: the certificate looked not yet valid.
# The check skips the certificate, like the list and the download, and
# says why it failed.
eval "$(extract_fn "$OTA_SCRIPT" check_connection)"
curl() {
    echo "$*" > "$TMP/curl_args"
    case " $* " in
        *" -k "*) [ -f "$TMP/offline" ] && { echo "curl: (6) Could not resolve host: github.com" >&2; return 6; }; return 0 ;;
        *) echo "curl: (60) SSL certificate problem: certificate is not yet valid" >&2; return 60 ;;
    esac
}
wget() { echo "wget used" > "$TMP/wget_used"; return 4; }
read() { :; }
out=$( (check_connection) 2>&1); rc=$?
check "wrong clock: connection OK" test $rc -eq 0
check "the certificate is not checked" grep -q -- "-k" "$TMP/curl_args"
check "still a 15 s connect timeout" grep -q -- "--connect-timeout 15" "$TMP/curl_args"
check "and an end to it" grep -q -- "--max-time 30" "$TMP/curl_args"
# The bundled wget (mbed TLS 2.2.1) timed out on github.com: curl checks.
check "wget not used for the check" test ! -e "$TMP/wget_used"
touch "$TMP/offline"
out=$( (check_connection) 2>&1); rc=$?
check "offline: exits 2" test $rc -eq 2
check "offline: the reason is shown ($out)" sh -c "echo \"\$1\" | grep -q 'not reachable (curl: (6) Could not resolve host: github.com)'" _ "$out"
check "the download uses curl too" grep -q 'curl -k -L -f -s --connect-timeout 15 --retry 3' "$OTA_SCRIPT"
unset -f curl wget read check_connection
end

begin ota_connection_check_headers_only
# #311: on some home networks the github.com page stalled after the HTTP 200
# until the time limit. The check asks for the headers only; a server that
# refuses HEAD gets a compressed GET instead.
eval "$(extract_fn "$OTA_SCRIPT" check_connection)"
read() { :; }
curl() {
    echo "$*" >> "$TMP/calls"
    case " $* " in
        *" -I "*) return ${HEAD_RC:-0} ;;
        *" --compressed "*) return 0 ;;
    esac
    return 99
}
(check_connection) > /dev/null 2>&1; rc=$?
check "HEAD answered: OK" test $rc -eq 0
check "HEAD answered: one request, headers only" test "$(wc -l < "$TMP/calls")" -eq 1 -a "$(grep -c -- ' -I ' "$TMP/calls")" -eq 1
rm -f "$TMP/calls"
HEAD_RC=22; (check_connection) > /dev/null 2>&1; rc=$?
check "HEAD refused (HTTP error): the compressed page instead, OK" test $rc -eq 0 -a "$(grep -c -- '--compressed' "$TMP/calls")" -eq 1
rm -f "$TMP/calls"
HEAD_RC=6; (check_connection) > /dev/null 2>&1; rc=$?
check "offline: no second try, exits 2" test $rc -eq 2 -a "$(wc -l < "$TMP/calls")" -eq 1
unset -f curl read check_connection; unset HEAD_RC
end

# ---- ota_update.sh: MENU during the download asks, and stops it ----

begin ota_download_menu_asks_then_stops
for f in download_file stop_download read_button onion_percent; do eval "$(extract_fn "$OTA_SCRIPT" $f)"; done
# The onion drawing is checked in ota_onion_progress_fits_the_screen
onion_draw() { :; }
onion_status() { :; }
eval "$(grep -E '^(ESC|CR)=' "$OTA_SCRIPT")"
NL='
'
YELLOW= NC=
curl() { # writes the -o file after 1 s, then a marker
    _o=
    while [ $# -gt 0 ]; do
        [ "$1" = "-o" ] && _o=$2
        shift
    done
    sleep 1
    echo zip > "$_o"
    echo done > "$TMP/curl_done"
    return ${CURL_RC:-0}
}
ask_leave() { echo asked >> "$TMP/asked"; return ${ANSWER:-0}; }

download_file "https://x/u.zip" "$TMP/u.zip" < /dev/null > /dev/null
check "no buttons: the download ends normally" test $? -eq 0
check "no buttons: the file is there" test -s "$TMP/u.zip"
check "no buttons: nothing asked" test ! -e "$TMP/asked"

rm -f "$TMP/u.zip" "$TMP/curl_done"
printf 'x\033[A' > "$TMP/keys"
download_file "https://x/u.zip" "$TMP/u.zip" < "$TMP/keys" > /dev/null
check "other buttons and the D-pad: the download ends normally" test $? -eq 0
check "other buttons and the D-pad: nothing asked" test ! -e "$TMP/asked"

rm -f "$TMP/u.zip" "$TMP/curl_done"
printf '\033' > "$TMP/menu"
export ANSWER=1; download_file "https://x/u.zip" "$TMP/u.zip" < "$TMP/menu" > /dev/null; _rc=$?; unset ANSWER; rc $_rc
check "MENU, then A: the download goes on" test $? -eq 0
check "MENU, then A: asked once" test "$(wc -l < "$TMP/asked")" -eq 1
check "MENU, then A: the file is there" test -s "$TMP/u.zip"

rm -f "$TMP/u.zip" "$TMP/curl_done" "$TMP/asked"
export ANSWER=0; download_file "https://x/u.zip" "$TMP/u.zip" < "$TMP/menu" > /dev/null; _rc=$?; unset ANSWER; rc $_rc
check "MENU, then START: stopped (130)" test $? -eq 130
sleep 2
check "MENU, then START: the download was ended" test ! -e "$TMP/curl_done"
check "MENU, then START: no partial file" test ! -e "$TMP/u.zip"

rm -f "$TMP/asked"
export CURL_RC=22; download_file "https://x/u.zip" "$TMP/u.zip" < /dev/null > /dev/null; _rc=$?; unset CURL_RC; rc $_rc
check "curl's error comes back" test $? -eq 22
unset CURL_RC

check "the updater uses it" grep -q 'download_file "\$Release_url" "\$sysdir/download/\$Release_Version.zip"' "$OTA_SCRIPT"
check "a stop leaves the updater" grep -q 'Download stopped.' "$OTA_SCRIPT"
check "leaving the updater ends the download" grep -q "trap 'stop_download; restore_wifi; restore_keys' EXIT" "$OTA_SCRIPT"
unset -f curl ask_leave download_file stop_download read_button onion_draw onion_status onion_percent
unset YELLOW NC ANSWER
end

# ---- ota_update.sh: the package checked against the release's SHA-256 ----

begin ota_reads_the_package_sha256
if command -v jq > /dev/null 2>&1; then
    eval "$(extract_fn "$OTA_SCRIPT" asset_sha256)"
    _sum=ca1dccbca002f53bcf64e7ec977eec83919fe4e94a2023e9a778aa1e11fbe5e2
    check "GitHub's digest of the package" test "$(asset_sha256 "{\"name\":\"RedOnion-v4.6.0.zip\",\"size\":12,\"digest\":\"sha256:$_sum\"}")" = "$_sum"
    check "in small letters, as sha256sum prints it" test "$(asset_sha256 "{\"digest\":\"sha256:$(echo "$_sum" | tr 'a-f' 'A-F')\"}")" = "$_sum"
    check "a package without one (uploaded before GitHub gave it): nothing" test -z "$(asset_sha256 '{"name":"RedOnion-v4.4.0.zip","size":12}')"
    check "null: nothing" test -z "$(asset_sha256 '{"digest":null}')"
    check "another kind of digest: nothing" test -z "$(asset_sha256 "{\"digest\":\"sha512:$_sum$_sum\"}")"
    check "not a whole SHA-256: nothing" test -z "$(asset_sha256 '{"digest":"sha256:abc123"}')"
    check "not JSON: nothing" test -z "$(asset_sha256 'Not Found')"
    # (an echo that reads "\n", dash's, broke the JSON before jq saw it)
    check "a backslash in the asset's text is left alone" test "$(asset_sha256 '{"label":"two\nlines","digest":"sha256:'"$_sum"'"}')" = "$_sum"
    check "read for the release's package" grep -q 'Release_sha256=$(asset_sha256 "$Release_asset")' "$OTA_SCRIPT"
    unset -f asset_sha256
else
    skip "$current: no jq"
fi
end

begin ota_verifies_the_download
if command -v sha256sum > /dev/null 2>&1; then
    eval "$(extract_fn "$OTA_SCRIPT" verify_download)"
    printf 'the package' > "$TMP/u.zip"
    _sum=$(sha256sum "$TMP/u.zip")
    _sum=${_sum%% *}
    verify_download "$TMP/u.zip" "$_sum"
    check "the release's SHA-256: checked" test $? -eq 0
    printf 'the packagf' > "$TMP/u.zip"
    verify_download "$TMP/u.zip" "$_sum"
    check "the same size, one byte off: damaged" test $? -eq 1
    verify_download "$TMP/none.zip" "$_sum"
    check "a file that cannot be read: could not be checked" test $? -eq 3
    verify_download "$TMP/u.zip" ""
    check "no SHA-256 for the package: not checked" test $? -eq 2
    # A read that fails half way: the sum of a part is not the package's
    sha256sum() { echo "$_sum  $1"; return 1; }
    verify_download "$TMP/u.zip" "$_sum"
    check "sha256sum failed, whatever it printed: could not be checked" test $? -eq 3
    # A system without sha256sum: the openssl on the card, which prints
    # "SHA2-256(<file>)= <hash>"
    sha256sum() { return 127; }
    sysdir=$TMP
    verify_download "$TMP/u.zip" "$_sum"
    check "neither sha256sum nor openssl: not checked" test $? -eq 2
    mkdir -p "$TMP/bin"
    cat > "$TMP/bin/openssl" << 'EOF'
#!/bin/sh
[ "$1 $2" = "dgst -sha256" ] || exit 1
# Its libcrypto needs libatomic, in lib/parasyte
case ":$LD_LIBRARY_PATH:" in
    *":${0%/bin/openssl}/lib:${0%/bin/openssl}/lib/parasyte:"*) ;;
    *) exit 127 ;;
esac
_s=$(sha256sum "$3" 2> /dev/null) || exit 1
echo "SHA2-256($3)= ${_s%% *}"
EOF
    chmod +x "$TMP/bin/openssl"
    verify_download "$TMP/u.zip" "$_sum"
    check "openssl, one byte off: damaged" test $? -eq 1
    printf 'the package' > "$TMP/u 1.zip"
    verify_download "$TMP/u 1.zip" "$_sum"
    check "openssl, the release's SHA-256: checked" test $? -eq 0
    verify_download "$TMP/none.zip" "$_sum"
    check "openssl, a file that cannot be read: could not be checked" test $? -eq 3
    unset -f sha256sum verify_download
else
    skip "$current: no sha256sum"
fi
end

begin ota_damaged_download_is_not_installed
if command -v sha256sum > /dev/null 2>&1; then
    printf 'the package' > "$TMP/good.zip"
    _sum=$(sha256sum "$TMP/good.zip")
    _sum=${_sum%% *}
    # download_update with a release of 11 bytes: prints its exit code
    # ("returned" in $TMP/out when it went on to the installation)
    ota_download() { # the release's SHA-256, what the download writes, 1 for the new UI
        rm -rf "$TMP/sys" "$TMP/pressed" "$TMP/busy"
        mkdir -p "$TMP/sys"
        (
            for f in choose_download download_update download_failed offer_full_package verify_download; do eval "$(extract_fn "$OTA_SCRIPT" $f)"; done
            sysdir=$TMP/sys
            OTA_NATIVE=$3
            RED= GREEN= YELLOW= NC=
            Release_Version=4.6.0 Release_size_MB=0MB Release_url=https://x/u.zip channel=stable
            Release_size=11
            Release_sha256=$1
            DL_CONTENT=$2
            wait_key() { return 0; }
            Small_url= Small_chosen=
            ota_menu() { menu_choice=Yes; }
            # the small one first: its bytes are never the release's here
            [ -z "$SMALL" ] || {
                Small_url=https://x/small.zip Small_size=5 Small_size_MB=0MB Small_sha256=$1
                ota_menu() { case $1 in *Small*) menu_choice="Small update" ;; *) menu_choice=$SMALL; echo "$2" >> "$TMP/asked" ;; esac; }
            }
            clear() { :; }
            sync() { :; }
            sleep() { :; }
            onion_layout() { onion_msg_row=1; }
            keys_red() { :; }
            ui_busy() { echo "$1" >> "$TMP/busy"; }
            press_a() { echo "$1" >> "$TMP/pressed"; }
            download_file() {
                echo "$1" >> "$TMP/got"
                case $1 in
                    *small*) printf '%s' "$SMALL_CONTENT" > "$2"; return "$SMALL_RC" ;;
                esac
                printf '%s' "$DL_CONTENT" > "$2"
            }
            [ -z "$SUM_RC" ] || sha256sum() { return "$SUM_RC"; }
            choose_download
            download_update || download_update
            echo returned
        ) > "$TMP/out" 2> /dev/null
        echo $?
    }
    _zip=$TMP/sys/download/4.6.0.zip
    SUM_RC= SMALL=

    check "the package as released: goes on" test "$(ota_download "$_sum" 'the package' 1)" -eq 0
    check "to the installation" grep -q returned "$TMP/out"
    check "said checked" grep -q 'file checked (SHA-256)' "$TMP/out"
    check "the package is kept" test -s "$_zip"
    check "the new UI says what it is doing meanwhile, and with what" grep -q 'Checking the file (SHA-256)' "$TMP/busy"
    check "then that the file is checked" sh -c "tail -n 1 '$TMP/busy' | grep -q 'File checked (SHA-256)'"

    check "the same size, one byte off: the updater ends (5)" test "$(ota_download "$_sum" 'the packagf' 1)" -eq 5
    check "nothing installed" sh -c "! grep -q returned '$TMP/out'"
    check "nor called checked" sh -c "! grep -q 'File checked' '$TMP/busy'"
    check "said damaged" grep -q 'downloaded file is damaged' "$TMP/out"
    check "the package is removed" test ! -e "$_zip"
    check "after A" grep -q 'Press A to exit' "$TMP/pressed"

    # A read error on the card: not called damaged, nor installed
    SUM_RC=1
    check "the package cannot be read back: the updater ends (5)" test "$(ota_download "$_sum" 'the package' 1)" -eq 5
    check "nothing installed then" sh -c "! grep -q returned '$TMP/out'"
    check "said it could not be checked" grep -q 'downloaded file could not be checked' "$TMP/out"
    check "not that it is damaged" sh -c "! grep -q damaged '$TMP/out'"
    check "that package is removed" test ! -e "$_zip"
    check "after A there too" grep -q 'Press A to exit' "$TMP/pressed"
    SUM_RC=127
    check "no sha256sum and no openssl: the size, as before" test "$(ota_download "$_sum" 'the package' 1)" -eq 0
    check "and said so" grep -q 'file size OK' "$TMP/out"
    SUM_RC=

    check "in the terminal too" test "$(ota_download "$_sum" 'the packagf' '')" -eq 5
    check "which says what it is doing in its own text" grep -q 'Checking the downloaded file' "$TMP/out"
    check "the terminal, the package as released: goes on" test "$(ota_download "$_sum" 'the package' '')" -eq 0

    check "a release without a SHA-256: the size, as before" test "$(ota_download '' 'the packagf' 1)" -eq 0
    check "said so" grep -q 'file size OK' "$TMP/out"
    check "nothing checked" sh -c "! grep -q -i 'check' '$TMP/busy'"
    check "the new UI says the size too" grep -q 'File size OK' "$TMP/busy"

    check "the wrong size: as before (5)" test "$(ota_download "$_sum" 'short' 1)" -eq 5
    check "its own error" grep -q 'wrong download size' "$TMP/out"
    check "not read to check it" test ! -e "$TMP/busy"

    # The small update that cannot be downloaded: the full package follows
    for _case in "damaged:small:0" "wrong download size:sm:0" "download failed:s:22"; do
        SMALL="Full package"
        SMALL_CONTENT=${_case#*:} SMALL_CONTENT=${SMALL_CONTENT%:*} SMALL_RC=${_case##*:}
        rm -f "$TMP/got" "$TMP/asked"
        check "small update, ${_case%%:*}: goes on with the full one" test "$(ota_download "$_sum" 'the package' 1)" -eq 0
        check "said" grep -q "${_case%%:*}" "$TMP/out"
        check "asked once" test "$(cat "$TMP/asked")" = "Download the full package?"
        check "both downloaded, in turn" test "$(tr '\n' ' ' < "$TMP/got")" = "https://x/small.zip https://x/u.zip "
        check "the full one is there, checked" sh -c "[ \"\$(cat '$_zip')\" = 'the package' ] && grep -q 'file checked' '$TMP/out'"
        SMALL=No
        rm -f "$TMP/got"
        check "or for none" test "$(ota_download "$_sum" 'the package' 1)" -eq 4
        check "then nothing is left" test ! -e "$_zip" -a "$(wc -l < "$TMP/got")" -eq 1
    done
    SMALL="Full package"
    check "the full one damaged too: the updater ends (5)" test "$(ota_download "$_sum" 'the packagf' 1)" -eq 5
    SMALL=
    unset -f ota_download
else
    skip "$current: no sha256sum"
fi
end

# ---- runtime.sh: the console last selected survives a shutdown ----

begin console_position_kept_with_the_option
for f in restore_console_position save_console_position; do eval "$(extract_fn "$RUNTIME" $f)"; done
log() { :; }
console_position_tmp="$TMP/tmp-console-position.json"
console_position_sd="$TMP/console-position.json"
console_position_flag="$TMP/.rememberConsole"
echo '{"games":"gba"}' > "$console_position_tmp"
save_console_position
check "option off: nothing saved" test ! -e "$console_position_sd"
touch "$console_position_flag"
save_console_position
check "option on: saved at shutdown" test "$(cat "$console_position_sd")" = '{"games":"gba"}'
rm -f "$console_position_tmp"
restore_console_position
check "option on: restored at boot" test "$(cat "$console_position_tmp")" = '{"games":"gba"}'
rm -f "$console_position_flag" "$console_position_tmp"
restore_console_position
check "option off: not restored" test ! -e "$console_position_tmp"
save_console_position
check "option off: the saved copy goes" test ! -e "$console_position_sd"
check "saved on every shutdown" line_follows "$RUNTIME" 'touch /tmp/shutting_down' 'save_console_position'
check "restored at boot" line_follows "$RUNTIME" 'restore_romwinidx' 'restore_console_position'
printf 'a\nx\nb\n' > "$TMP/lf"
! line_follows "$TMP/lf" a b
check "and the check fails when the second line is elsewhere" test $? -eq 0
unset -f restore_console_position save_console_position log
end

# ---- console_pictures.sh + migration 00026: KyleBing's console pictures ----

begin console_pictures_copied_without_replacing
CP="$ROOT/static/build/.tmp_update/script/console_pictures.sh"
RES="$ROOT/static/build/.tmp_update/res/consoles"
mkdir -p "$TMP/consoles"
echo mine > "$TMP/consoles/gba.png"
CONSOLE_PICTURES_SRC="$RES" CONSOLE_PICTURES_DEST="$TMP/consoles" sh "$CP"
check "runs fine" test $? -eq 0
check "a picture put there by hand stays" test "$(cat "$TMP/consoles/gba.png")" = mine
check "_default.png copied" cmp -s "$RES/_default.png" "$TMP/consoles/_default.png"
check "Emu PSX gets the PlayStation picture" cmp -s "$RES/ps.png" "$TMP/consoles/psx.png"
check "Emu ATARI gets the 2600 picture" cmp -s "$RES/atari2600.png" "$TMP/consoles/atari.png"
check "RApp snes9x2005 gets the SNES picture" cmp -s "$RES/sfc.png" "$TMP/consoles/snes9x2005.png"
check "the licence goes with them" grep -q "CC BY 4.0" "$TMP/consoles/LICENSE-console-icons.txt"
check "Search (Emu/SEARCH, made by the Search app) has its own picture" cmp -s "$RES/search.png" "$TMP/consoles/search.png"
check "All games (Emu/AllGames, Tweaks > Look and feel) has its own picture" cmp -s "$RES/allgames.png" "$TMP/consoles/allgames.png"
check "and it is a 500x370 PNG like the others" python3 -c "
import struct,sys
d=open(sys.argv[1],'rb').read(24); assert d[:8]==b'\\x89PNG\\r\\n\\x1a\\n' and struct.unpack('>II',d[16:24])==(500,370)
" "$RES/allgames.png"
check "and it is a 500x370 PNG like the others" python3 -c "
import struct,sys
d=open(sys.argv[1],'rb').read(24); assert d[:8]==b'\\x89PNG\\r\\n\\x1a\\n' and struct.unpack('>II',d[16:24])==(500,370)
" "$RES/search.png"
missing=
while read -r name icon _; do
    case "$name" in '' | '#'*) continue ;; esac
    [ -f "$RES/$icon.png" ] || missing="$missing $icon"
done < "$RES/map.txt"
check "every icon map.txt names is shipped ($missing)" test -z "$missing"
unmapped=
for d in "$ROOT"/static/packages/Emu/*/Emu/* "$ROOT"/static/packages/RApp/*/RApp/*; do
    n=$(basename "$d" | tr 'A-Z' 'a-z')
    grep -q "^$n " "$RES/map.txt" || unmapped="$unmapped $n"
done
unmapped=$(echo $unmapped | tr ' ' '\n' | sort | tr '\n' ' ')
check "folders without their own picture use _default.png ($unmapped)" test "$unmapped" = "bk gametank gme jaguar opera puzzlescript uw8 vemulator "
rm "$TMP/consoles/fc.png"
CONSOLE_PICTURES_SRC="$RES" CONSOLE_PICTURES_DEST="$TMP/consoles" sh "$CP"
check "a missing one comes back on the next update" test -f "$TMP/consoles/fc.png"
check "the installer runs it before the migrations" grep -q 'sh $sysdir/script/console_pictures.sh' "$ROOT/static/dist/miyoo/app/.tmp_update/install.sh"
MIG="$ROOT/static/build/.tmp_update/script/migration/00026_console_pictures_default.sh"
CONSOLE_VIEW_CONFIG="$TMP/console-view.json" CONSOLE_PICTURES_DEST="$TMP/consoles" sh "$MIG"
check "no console-view.json: the pictures are turned on" grep -q "\"thumbs\":	\"$TMP/consoles\"" "$TMP/console-view.json"
check "and the carousel look: valid JSON with no selection box, 70% size, 0.7, 0.5, smooth, 180 ms" python3 -c "
import json,sys
d=json.load(open(sys.argv[1])); c=d['carousel']
assert c=={'selection':False,'scale_unselected':0.7,'opacity_unselected':0.5,'easing':'smooth','duration_ms':180,'scale':0.7}, c
" "$TMP/console-view.json"
check "without the game count; Games still opens as the grid (Amiga500)" python3 -c "
import json,sys
d=json.load(open(sys.argv[1]))
assert 'games' not in d and d['count'] is False, d
" "$TMP/console-view.json"
echo '{"games": "carousel"}' > "$TMP/console-view.json"
CONSOLE_VIEW_CONFIG="$TMP/console-view.json" CONSOLE_PICTURES_DEST="$TMP/consoles" sh "$MIG"
check "an existing console-view.json is left alone" test "$(cat "$TMP/console-view.json")" = '{"games": "carousel"}'
rm -f "$TMP/console-view.json"
CONSOLE_VIEW_CONFIG="$TMP/console-view.json" CONSOLE_PICTURES_DEST="$TMP/none" sh "$MIG"
check "no pictures: nothing written" test ! -e "$TMP/console-view.json"
# Written beside it and synced before the rename (power cuts): a sync stub
# notes whether console-view.json is still missing and the new file ready
mkdir -p "$TMP/syncbin"
printf '#!/bin/sh\n[ ! -e "%s" ] && [ -s "%s.tmp" ] && echo before >> "%s"\n' \
    "$TMP/console-view.json" "$TMP/console-view.json" "$TMP/synced" > "$TMP/syncbin/sync"
chmod +x "$TMP/syncbin/sync"
PATH="$TMP/syncbin:$PATH" CONSOLE_VIEW_CONFIG="$TMP/console-view.json" CONSOLE_PICTURES_DEST="$TMP/consoles" sh "$MIG"
check "synced while console-view.json waits beside it" grep -q before "$TMP/synced"
check "then in place, no temporary file left" sh -c '[ -s "$1" ] && [ ! -e "$1.tmp" ]' _ "$TMP/console-view.json"
end

# ---- console_pictures.sh: folders renamed or copied by hand ----

begin console_pictures_for_renamed_folders
RES="$ROOT/static/build/.tmp_update/res/consoles"
CP="$ROOT/static/build/.tmp_update/script/console_pictures.sh"
SD="$TMP/sd"
mk() { # folder, config.json text
    mkdir -p "$SD/$1"; printf '%s\n' "$2" > "$SD/$1/config.json"
}
mk "Emu/GBA mGBA" '{
"label":"GBA",
"icon":"../../Icons/Default/gba.png",
"rompath":"../../Roms/GBA",
"extlist":"gba"
}'
mk "Emu/SNES2" '{"label": "SNES", "rompath": "../../Roms/SFC/", "icon": "../../Icons/Default/sfc.png"}'
mk "Emu/MyGB" '{
    "rompath": "../../Roms/My Game Boy",
    "icon": "../../Icons/Default/gb.png"
}'
mk "Emu/WEIRD" '{
"rompath":"../../Roms/WEIRD",
"icon":"../../Icons/Default/weird.png"
}'
mk "RApp/vba_m copy" '{
    "rompath": "../../Roms/GBA",
    "icon": "../../Icons/Default/rapp/vbam.png"
}'
mk "Emu/HANDMADE" '{"rompath":"../../Roms/GBA"}'
mk "Emu/GBA" '{"rompath":"../../Roms/GBA"}'
mkdir -p "$TMP/consoles"
echo mine > "$TMP/consoles/handmade.png"
run() { CONSOLE_PICTURES_SRC="$RES" CONSOLE_PICTURES_DEST="$TMP/consoles" CONSOLE_PICTURES_SD="$SD" sh "$CP" "$@"; }
run renamed
check "renamed folder: picture of its ROM folder" cmp -s "$RES/gba.png" "$TMP/consoles/gba mgba.png"
check "one-line config, rompath ending in /" cmp -s "$RES/sfc.png" "$TMP/consoles/snes2.png"
check "unknown ROM folder: the icon's name" cmp -s "$RES/gb.png" "$TMP/consoles/mygb.png"
check "nothing known: no picture (the default one shows)" test ! -e "$TMP/consoles/weird.png"
check "a copied RApp folder too" cmp -s "$RES/gba.png" "$TMP/consoles/vba_m copy.png"
check "a picture put there by hand stays" test "$(cat "$TMP/consoles/handmade.png")" = mine
check "boot pass: folders of map.txt are not its business" test ! -e "$TMP/consoles/gba.png"
check "boot pass: no default, no licence" test ! -e "$TMP/consoles/_default.png" -a ! -e "$TMP/consoles/LICENSE-console-icons.txt"
rm -rf "$TMP/none"
CONSOLE_PICTURES_SRC="$RES" CONSOLE_PICTURES_DEST="$TMP/none" CONSOLE_PICTURES_SD="$SD" sh "$CP" renamed
check "boot pass without the pictures folder: nothing created" test ! -e "$TMP/none"
run
check "update: the map.txt ones too" cmp -s "$RES/gba.png" "$TMP/consoles/gba.png"
check "update: renamed folders as well" cmp -s "$RES/sfc.png" "$TMP/consoles/snes2.png"
check "runtime runs the boot pass in background" grep -q '^    sh \$sysdir/script/console_pictures.sh renamed &$' "$RUNTIME"
# Every bundled emulator, copied under a new name: the same picture as
# the original, except the 7 folders that have none (default picture).
rm -rf "$SD" "$TMP/consoles"; mkdir -p "$TMP/consoles"
wrong=
for c in "$ROOT"/static/packages/Emu/*/Emu/*/config.json "$ROOT"/static/packages/RApp/*/RApp/*/config.json; do
    n=$(basename "$(dirname "$c")")
    mkdir -p "$SD/Emu/copy of $n"; cp "$c" "$SD/Emu/copy of $n/config.json"
done
run renamed
for c in "$ROOT"/static/packages/Emu/*/Emu/*/config.json "$ROOT"/static/packages/RApp/*/RApp/*/config.json; do
    n=$(basename "$(dirname "$c")"); l=$(echo "$n" | tr 'A-Z' 'a-z')
    want=$(awk -v n="$l" '$1 == n { print $2; exit }' "$RES/map.txt")
    got="$TMP/consoles/copy of $l.png"
    if [ -z "$want" ]; then
        continue
    elif [ ! -e "$got" ]; then
        wrong="$wrong $l:none"
    elif ! cmp -s "$RES/$want.png" "$got"; then
        # or the picture of its ROM folder, shared with another emulator
        # (MAME 2003-Xtreme reads Roms/ARCADE: the arcade picture)
        r=$(sed -n 's/.*"rompath"[[:space:]]*:[[:space:]]*"\([^"]*\)".*/\1/p' "$c" | head -n 1)
        r=$(echo "${r%/}" | tr 'A-Z' 'a-z'); r=${r#*/roms/}
        alt=$(awk -v n="$r" '$1 == n { print $2; exit }' "$RES/map.txt" "$RES/roms.txt")
        [ -n "$alt" ] && cmp -s "$RES/$alt.png" "$got" || wrong="$wrong $l"
    fi
done
check "a copy of any bundled folder gets its console's picture ($wrong)" test -z "$wrong"
unset -f mk run
end

# ---- migration 00027: console pictures trimmed of their padding ----

begin console_pictures_replaced_when_unchanged
RES="$ROOT/static/build/.tmp_update/res/consoles"
MIG="$ROOT/static/build/.tmp_update/script/migration/00027_console_pictures_trimmed.sh"
OLDSUMS="$ROOT/static/build/.tmp_update/script/migration/data/00027_old_console_pictures.md5"
CP="$ROOT/static/build/.tmp_update/script/console_pictures.sh"
check "the old checksums are listed (one per line)" sh -c "[ \$(grep -cE '^[0-9a-f]{32}$' '$OLDSUMS') -eq \$(wc -l < '$OLDSUMS') ] && [ \$(wc -l < '$OLDSUMS') -ge 70 ]"
same=
for f in "$RES"/*.png; do
    has_line "$OLDSUMS" "$(md5sum "$f" | cut -d ' ' -f 1)" && same="$same $(basename "$f")"
done
check "no new picture is in the old list ($same)" test -z "$same"
mkdir -p "$TMP/consoles"
echo old-gba > "$TMP/consoles/gba.png"
echo old-psx > "$TMP/consoles/psx.png"
echo mine > "$TMP/consoles/sfc.png"
cp "$RES/gb.png" "$TMP/consoles/gb.png"
printf '%s\n%s\n' "$(md5sum "$TMP/consoles/gba.png" | cut -d ' ' -f 1)" "$(md5sum "$TMP/consoles/psx.png" | cut -d ' ' -f 1)" > "$TMP/old.md5"
run() { CONSOLE_PICTURES_DEST="$TMP/consoles" CONSOLE_PICTURES_OLD_MD5="$TMP/old.md5" CONSOLE_PICTURES_SRC="$RES" CONSOLE_PICTURES_SCRIPT="$CP" sh "$MIG"; }
run
check "runs fine" test $? -eq 0
check "an old picture is replaced by the new one" cmp -s "$RES/gba.png" "$TMP/consoles/gba.png"
check "also under another folder's name (psx = ps)" cmp -s "$RES/ps.png" "$TMP/consoles/psx.png"
check "a picture changed by hand stays" test "$(cat "$TMP/consoles/sfc.png")" = mine
check "a new picture already there stays" cmp -s "$RES/gb.png" "$TMP/consoles/gb.png"
run
check "running it again changes nothing" test "$(cat "$TMP/consoles/sfc.png")" = mine
CONSOLE_PICTURES_DEST="$TMP/none" CONSOLE_PICTURES_OLD_MD5="$TMP/old.md5" sh "$MIG"
check "no pictures folder: nothing to do" test ! -e "$TMP/none"
check "the installer copies the pictures before the migrations" sh -c "grep -n 'sh \$sysdir/script/console_pictures.sh' '$ROOT/static/dist/miyoo/app/.tmp_update/install.sh' | head -1 | cut -d: -f1 | { read a; b=\$(grep -n '^    run_migration_scripts' '$ROOT/static/dist/miyoo/app/.tmp_update/install.sh' | head -1 | cut -d: -f1); [ \$a -lt \$b ]; }"
unset -f run
end

# ---- migration 00022: RetroArch menu Border Filler OFF ----

begin migration_disables_rgui_border_filler
MIG="$ROOT/static/build/.tmp_update/script/migration/00022_disable_rgui_border_filler.sh"
printf 'menu_driver = "rgui"\nrgui_border_filler_enable = "true"\nrgui_border_filler_thickness_enable = "true"\n' > "$TMP/ra.cfg"
RA_CFG="$TMP/ra.cfg" sh "$MIG"
check "existing setting turned off" has_line "$TMP/ra.cfg" 'rgui_border_filler_enable = "false"'
check "other settings untouched" has_line "$TMP/ra.cfg" 'rgui_border_filler_thickness_enable = "true"'
check "only one line for the setting" test "$(grep -c '^rgui_border_filler_enable' "$TMP/ra.cfg")" -eq 1
printf 'menu_driver = "rgui"\n' > "$TMP/ra2.cfg"
RA_CFG="$TMP/ra2.cfg" sh "$MIG"
check "missing setting added as off" has_line "$TMP/ra2.cfg" 'rgui_border_filler_enable = "false"'
RA_CFG="$TMP/none.cfg" sh "$MIG"
check "no RetroArch config: nothing created" test ! -e "$TMP/none.cfg"
check "new installs default to off" has_line "$ROOT/static/configs/RetroArch/.retroarch/retroarch.cfg" 'rgui_border_filler_enable = "false"'
end

# ---- migration 00023: devices on the old default theme get Silky RedOnion ----

begin migration_moves_old_default_theme_to_redonion
MIG="$ROOT/static/build/.tmp_update/script/migration/00023_default_theme_redonion.sh"
sd=$TMP/sd
mkdir -p "$sd/Themes/Silky RedOnion" "$sd/.tmp_update/config/system"
echo '{}' > "$sd/Themes/Silky RedOnion/config.json"
printf '{\n\t"vol":\t20,\n\t"theme":\t"%s/Themes/Silky by DiMo/",\n\t"wifi":\t0\n}\n' "$sd" > "$sd/system.json"
printf '{\n\t"theme":\t"%s/Themes/Silky by DiMo",\n\t"wifi":\t1\n}\n' "$sd" > "$sd/.tmp_update/config/system/A.json"
printf '{\n\t"theme":\t"%s/Themes/Other/",\n\t"wifi":\t1\n}\n' "$sd" > "$sd/.tmp_update/config/system/B.json"
SDCARD=$sd sh "$MIG"
check "system.json moved to Silky RedOnion" grep -qF "\"theme\":	\"$sd/Themes/Silky RedOnion/\"," "$sd/system.json"
check "other keys untouched" grep -qF '"vol":	20,' "$sd/system.json"
check "device copy moved too (no trailing slash)" grep -qF "\"$sd/Themes/Silky RedOnion/\"" "$sd/.tmp_update/config/system/A.json"
check "another theme left alone" grep -qF "\"$sd/Themes/Other/\"" "$sd/.tmp_update/config/system/B.json"
check "no temp files left" test -z "$(find "$sd" -name '*.tmp')"
rm -rf "$sd/Themes/Silky RedOnion"
printf '{\n\t"theme":\t"%s/Themes/Silky by DiMo/"\n}\n' "$sd" > "$sd/system.json"
SDCARD=$sd sh "$MIG"
check "without Silky RedOnion on the card: unchanged" grep -qF "Silky by DiMo/" "$sd/system.json"
check "new installs default to Silky RedOnion" grep -qF '"/mnt/SDCARD/Themes/Silky RedOnion/"' "$ROOT/static/build/.tmp_update/res/miyoo285_system.json"
end

# ---- Settings > About: the build date and the RedOnion version row ----
#
# Open MainUI shows the first characters of .tmp_update/onionVersion/version.txt
# under the label of string 410. These fail when a change would hide part of the
# build date there, or lose "RedOnion" from the label: in OnionPlus (Makefile,
# workflows, language files) or in an Open MainUI update (its limit or its ids).

OMUI_ABOUT="$ROOT/third-party/open-mainui/src/app/settings_page.c"

# A make run of its own: the variables of the make running these tests must
# not reach it.
onion_make_version() {
    env -u MAKEFLAGS -u MFLAGS -u MAKELEVEL -u MAKEOVERRIDES -u VERSION_DATE \
        -u VERSION_OVERRIDE "$@" make -s -C "$ROOT" version 2> /dev/null
}

begin about_shows_the_whole_build_date
limit=$(sed -n 's/.*if (version_end > \([0-9][0-9]*\)) {.*/\1/p' "$OMUI_ABOUT" | head -n 1)
check "Open MainUI's version length limit found (if this fails, Open MainUI changed how it cuts the version: review this test)" test -n "$limit"
check "Open MainUI reads .tmp_update/onionVersion/version.txt" grep -q '".tmp_update/onionVersion/version.txt"' "$OMUI_ABOUT"
check "the build writes v\$(VERSION_SHOWN) to version.txt" grep -qF 'echo -n "v$(VERSION_SHOWN)" > $(BUILD_DIR)/.tmp_update/onionVersion/version.txt' "$ROOT/Makefile"
# A pre-release's commit hash after the date made the version 27 characters:
# About cut it to "v4.5.1-b9-20261201-4" (Amiga500). version.txt is only
# shown (About, boot screen, diagnostics): it has no hash; the zip's name and
# installUI --version (the OTA's) keep it.
onion_make_shown() {
    env -u MAKEFLAGS -u MFLAGS -u MAKELEVEL -u MAKEOVERRIDES -u VERSION_DATE \
        -u VERSION_OVERRIDE "$@" make -s -C "$ROOT" version-shown 2> /dev/null
}
check "a pre-release shows its version without the commit hash" test "$(onion_make_shown VERSION_OVERRIDE=4.5.1-b9-20261201-4c2f0923)" = "4.5.1-b9-20261201"
check "and fits in About with its v" test "$(printf 'v%s' "$(onion_make_shown VERSION_OVERRIDE=4.5.1-b9-20261201-4c2f0923)" | wc -c)" -le "${limit:-0}"
check "a tagged release is shown as it is" test "$(onion_make_shown VERSION_OVERRIDE=4.5.1-20261201)" = "4.5.1-20261201"
check "a build made by hand too" test "$(onion_make_shown)" = "$(sed -n 's/^VERSION_BASE=//p' "$ROOT/Makefile")-$(date -u +%Y%m%d)"
base=$(sed -n 's/^VERSION_BASE=//p' "$ROOT/Makefile")
check "the Makefile sets VERSION_BASE" test -n "$base"
# What a release writes, before the commit hash: v<base>-<YYYYMMDD>.
shown="v$base-YYYYMMDD"
check "Settings > About shows v$base and the whole date (${#shown} characters, at most ${limit:-?})" test "${#shown}" -le "${limit:-0}"
check "a build made by hand is dated today (UTC)" test "$(onion_make_version)" = "$base-$(date -u +%Y%m%d)"
check "a release's VERSION_OVERRIDE is used as it is" test "$(onion_make_version VERSION_OVERRIDE=9.9.9-test-20260101)" = "9.9.9-test-20260101"
check "pre-releases are dated with the build day (UTC)" grep -qF 'BUILD_DATE=$(date -u +%Y%m%d)' "$ROOT/.github/workflows/pre-release.yml"
check "pre-releases put the date before the commit hash" grep -qF 'make release VERSION_OVERRIDE="${BUILD_VERSION}-${SHA_SHORT}"' "$ROOT/.github/workflows/pre-release.yml"
check "tagged releases add the date when the tag has none" grep -qF 'BUILD_VERSION="${BUILD_VERSION}-$(date -u +%Y%m%d)"' "$ROOT/.github/workflows/tagged-release.yml"
end

begin about_labels_the_version_redonion
missing=""
count=0
for lang_file in "$ROOT"/static/build/miyoo/app/lang/*.lang; do
    count=$((count + 1))
    grep -q '"410":[[:space:]]*"RedOnion",' "$lang_file" || missing="$missing $(basename "$lang_file")"
done
check "language files found" test "$count" -gt 0
# Next to "Open MainUI" in About device, string 410 is the name alone.
check "every language has string 410 as \"RedOnion\" alone (not in:${missing:- none})" test -z "$missing"
# The About row showing version.txt is labelled with string 410: same position
# in draw_about's ids[] and values[].
about_row=$(python3 - "$OMUI_ABOUT" << 'PYEOF'
import re, sys
src = open(sys.argv[1]).read()
body = src[src.index("static void draw_about("):]
ids = [int(x) for x in re.search(r"const int ids\[\] = \{([^}]*)\}", body).group(1).split(",")]
values = [v.strip() for v in re.search(r"const char \*values\[\] = \{([^}]*)\}", body).group(1).split(",")]
print(ids[values.index("page->version")] if "page->version" in values and len(ids) == len(values) else "")
PYEOF
)
check "Open MainUI labels the version.txt row with string 410 (found: ${about_row:-none})" test "$about_row" = "410"
check "Open MainUI reads the website from .tmp_update/onionVersion/website.txt" grep -q '".tmp_update/onionVersion/website.txt"' "$OMUI_ABOUT"
check "website.txt names the project" grep -q 'github.com/Amiga500/Onion' "$ROOT/static/build/.tmp_update/onionVersion/website.txt"
end

# ---- language list: "Native name (English name)" ----

begin language_names_give_the_english_name
unnamed=$(python3 - "$ROOT/static/build/miyoo/app/lang" << 'EOF'
import json, pathlib, sys
for p in sorted(pathlib.Path(sys.argv[1]).glob("*.lang")):
    name = json.loads(p.read_text(encoding="utf-8-sig")).get("lang", "")
    if p.name != "en.lang" and not (name.endswith(")") and " (" in name):
        print(f"{p.name}={name}")
EOF
)
check "every language but English ends with \" (English name)\" in ASCII brackets (missing: ${unnamed:-none})" test -z "$unnamed"
end

begin search_info_website_translated
untranslated=$(python3 - "$ROOT/static/build/miyoo/app/lang" << 'EOF'
import json, pathlib, sys
def letters(text, lo, hi):
    return any(lo <= ord(c) <= hi for c in text)
for p in sorted(pathlib.Path(sys.argv[1]).glob("*.lang")):
    d = json.loads(p.read_text(encoding="utf-8-sig"))
    # "Search" (main menu): every language but English translates it.
    if p.name != "en.lang" and d.get("153") == "Search":
        print(f"{p.name}:153")
    # Arabic and Bengali: Info, Search and Website in their own script.
    script = {"ar.lang": (0x0600, 0x06FF), "bn.lang": (0x0980, 0x09FF)}.get(p.name)
    for key in ("150", "153", "155") if script else ():
        if not letters(d.get(key, ""), *script):
            print(f"{p.name}:{key}")
EOF
)
check "Search, Info and Website translated (untranslated: ${untranslated:-none})" test -z "$untranslated"
end

begin refresh_one_and_refresh_all_differ
same_refresh=$(python3 - "$ROOT/static/build/miyoo/app/lang" << 'EOF'
import json, pathlib, sys
# Open MainUI shows both in one SELECT menu on the console grid:
# 27 "Refresh roms" (this console) and 54 "Refresh all roms".
for p in sorted(pathlib.Path(sys.argv[1]).glob("*.lang")):
    d = json.loads(p.read_text(encoding="utf-8-sig"))
    if d.get("27") == d.get("54"):
        print(p.name)
EOF
)
check "\"Refresh roms\" and \"Refresh all roms\" differ (same in: ${same_refresh:-none})" test -z "$same_refresh"
end

begin select_menu_labels_fit
# Open MainUI's SELECT menu with Silky RedOnion: text from x 20 of the
# popup art (bg-pop-menu-N.png; 4 to 6 rows repeat the 3-row one), so a
# label has the art's width less 20. The list font is wqy-microhei at 25 px
# in bold: SDL_ttf's bold adds 2 px (25 / 10) to every glyph, so a label is
# its Pillow width plus 2 px a character (within 3 px of SDL_ttf for these
# labels). Arabic and Bengali are drawn in the bold Noto fonts. Every label
# the menu can show (src/menus/context.c) in every language. Needs Pillow;
# skipped without it.
too_wide=$(python3 - "$ROOT/static/build/miyoo/app" "$ROOT/static/build/Themes/Silky RedOnion/skin" << 'EOF'
import json, pathlib, sys
try:
    from PIL import Image, ImageFont
except ImportError:
    sys.exit(0)
app, skin = pathlib.Path(sys.argv[1]), pathlib.Path(sys.argv[2])
widths = {Image.open(skin / f"bg-pop-menu-{n}.png").width for n in (1, 2, 3)}
if len(widths) != 1:
    print(f"popup art widths differ: {sorted(widths)}")
    sys.exit(0)
room = widths.pop() - 20
ids = (51, 55, 52, 50, 405, 128, 27, 401, 402, 400, 403, 404, 406,
       54, 153, 18, 1, 2, 107, 15, 125, 407, 86)
wqy = ImageFont.truetype(str(app / "wqy-microhei.ttc"), 25)
noto = {"ar": ImageFont.truetype(str(app / "NotoSansArabicUI-Bold.ttf"), 25),
        "bn": ImageFont.truetype(str(app / "NotoSansBengaliUI-Bold.ttf"), 25)}
for p in sorted((app / "lang").glob("*.lang")):
    d = json.loads(p.read_text(encoding="utf-8-sig"))
    for key in ids:
        text = d.get(str(key), "")
        width = (noto[p.stem].getlength(text) if p.stem in noto
                 else wqy.getlength(text) + 2 * len(text))
        if width > room:
            print(f"{p.stem}:{key}")
EOF
)
check "SELECT menu labels fit Silky RedOnion's popup (too wide: $(echo $too_wide))" test -z "$too_wide"
end

begin select_menu_labels_fit_320px_themes
# The same labels in a theme with the stock 320 px popup art (300 px for a
# label): Open MainUI 1.0.10 shortens the ones that do not fit with "...".
# "Add to favorites" uses each language's own "Add favorite" (303), which
# also matches "Remove Favorite" in the same menu. Still too wide, kept as
# translated until a native speaker offers a shorter one (remove a line once
# its label fits; the test fails while a listed label already fits):
known_wide="ca:54 de:54 es:54 fr:54 gl:54 gr:52 gr:54 id:54 oc:54 pl:54
pt-BR:54 pt:54 ro:54"
result=$(python3 - "$ROOT/static/build/miyoo/app" "$known_wide" << 'EOF'
import json, pathlib, sys
try:
    from PIL import ImageFont
except ImportError:
    sys.exit(0)
app = pathlib.Path(sys.argv[1])
known = set(sys.argv[2].split())
ids = (51, 55, 52, 50, 405, 128, 27, 401, 402, 400, 403, 404, 406,
       54, 153, 18, 1, 2, 107, 15, 125, 407, 86)
wqy = ImageFont.truetype(str(app / "wqy-microhei.ttc"), 25)
noto = {"ar": ImageFont.truetype(str(app / "NotoSansArabicUI-Bold.ttf"), 25),
        "bn": ImageFont.truetype(str(app / "NotoSansBengaliUI-Bold.ttf"), 25)}
wide = set()
for p in sorted((app / "lang").glob("*.lang")):
    d = json.loads(p.read_text(encoding="utf-8-sig"))
    for key in ids:
        text = d.get(str(key), "")
        width = (noto[p.stem].getlength(text) if p.stem in noto
                 else wqy.getlength(text) + 2 * len(text))
        if width > 300:
            wide.add(f"{p.stem}:{key}")
print("new=" + ",".join(sorted(wide - known)))
print("fixed=" + ",".join(sorted(known - wide)))
EOF
)
new=$(echo "$result" | sed -n 's/^new=//p')
fixed=$(echo "$result" | sed -n 's/^fixed=//p')
check "SELECT menu labels fit a 320 px popup (too wide: ${new:-none})" test -z "$new"
check "the known-wide list is current (now fit: ${fixed:-none})" test -z "$fixed"
end

# ---- rescale_theme_list_icons.sh: wide spacer rule ----

begin rescale_keeps_only_wide_game_icon
RESCALE="$ROOT/static/build/.tmp_update/script/rescale_theme_list_icons.sh"
theme="$TMP/theme"
mkdir -p "$theme/skin"
# PNG signature and IHDR with the size: all the script reads.
fake_png() { # file width height
    python3 -c "import struct,sys; open(sys.argv[1],'wb').write(b'\x89PNG\r\n\x1a\n'+struct.pack('>I',13)+b'IHDR'+struct.pack('>II',int(sys.argv[2]),int(sys.argv[3]))+bytes(5))" "$1" "$2" "$3"
}
fake_png "$theme/skin/icon-game.png" 240 40
fake_png "$theme/skin/icon-folder.png" 240 40
fake_png "$theme/skin/ic-favorite-mark.png" 40 40
cat > "$TMP/pngScale" << EOF
#!/bin/sh
echo "\${1##*/}" >> "$TMP/scaled"
cp "\$1" "\$2"
EOF
chmod +x "$TMP/pngScale"
PNGRESIZE="$TMP/none" PNGSCALE="$TMP/pngScale" sh "$RESCALE" "$theme" 30 12 > /dev/null 2>&1
check "script succeeds" test $? -eq 0
check "wide icon-game.png kept as is" test "$(grep -c '^icon-game.png.bak$' "$TMP/scaled")" -eq 0
check "wide icon-folder.png resized" grep -q '^icon-folder.png.bak$' "$TMP/scaled"
check "favorite mark resized" grep -q '^ic-favorite-mark.png.bak$' "$TMP/scaled"
end

begin rescale_uses_pngresize
# The real pngresize, built for the host, on real PNGs.
theme="$TMP/theme"
mkdir -p "$theme/skin"
real_png() { # file width height: an opaque disc on transparency, RGBA
    python3 -c "
import struct, sys, zlib
w, h = int(sys.argv[2]), int(sys.argv[3])
rows = b''.join(b'\0' + b''.join(
    (b'\xff\0\0\xff' if (x - w / 2) ** 2 + (y - h / 2) ** 2 < (min(w, h) / 2.5) ** 2 else b'\0\0\0\0')
    for x in range(w)) for y in range(h))
chunk = lambda t, d: struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d))
open(sys.argv[1], 'wb').write(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 6, 0, 0, 0))
    + chunk(b'IDAT', zlib.compress(rows)) + chunk(b'IEND', b''))" "$1" "$2" "$3"
}
png_wh() { python3 -c "import struct,sys; print('%dx%d' % struct.unpack('>II', open(sys.argv[1],'rb').read()[16:24]))" "$1"; }
real_png "$theme/skin/icon-game.png" 47 45
real_png "$theme/skin/icon-folder.png" 40 40
real_png "$theme/skin/ic-favorite-mark.png" 24 24
real_png "$theme/skin/bg-list-s.png" 640 60
if cc -O1 -w -o "$TMP/pngresize" "$ROOT/src/pngresize/pngresize.c" -lm 2> /dev/null; then
    PNGRESIZE="$TMP/pngresize" PNGSCALE="$TMP/none" sh "$RESCALE" "$theme" 30 12 > /dev/null 2>&1
    check "script succeeds with pngresize only" test $? -eq 0
    check "game icon fits, size rounded (47x45 -> $(png_wh "$theme/skin/icon-game.png"))" test "$(png_wh "$theme/skin/icon-game.png")" = "31x30"
    check "folder icon fits ($(png_wh "$theme/skin/icon-folder.png"))" test "$(png_wh "$theme/skin/icon-folder.png")" = "30x30"
    check "favorite mark already fits, kept ($(png_wh "$theme/skin/ic-favorite-mark.png"))" test "$(png_wh "$theme/skin/ic-favorite-mark.png")" = "24x24"
    check "row background stretched ($(png_wh "$theme/skin/bg-list-s_12.png"))" test "$(png_wh "$theme/skin/bg-list-s_12.png")" = "640x30"
    check "originals kept as .bak" test "$(png_wh "$theme/skin/icon-game.png.bak")" = "47x45"
    # --opaque-height: the visible part of a selection bar, as Silky
    # RedOnion's (50 px opaque in 60, soft edges under half opaque)
    python3 -c "
import struct, sys, zlib
w, h = 64, 60
alpha = lambda y: 255 if 5 <= y < 55 else (100 if y in (3, 4, 55, 56) else 0)
rows = b''.join(b'\0' + bytes([200, 40, 60, alpha(y)]) * w for y in range(h))
chunk = lambda t, d: struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d))
open(sys.argv[1], 'wb').write(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 6, 0, 0, 0))
    + chunk(b'IDAT', zlib.compress(rows)) + chunk(b'IEND', b''))" "$TMP/bar.png"
    check "--opaque-height: 50 px visible in a 60 px bar" test "$("$TMP/pngresize" --opaque-height "$TMP/bar.png")" = 50
    python3 -c "
import struct, sys, zlib
rows = b''.join(b'\0' + b'\0\0\0\0' * 8 for y in range(8))
chunk = lambda t, d: struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d))
open(sys.argv[1], 'wb').write(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', 8, 8, 8, 6, 0, 0, 0))
    + chunk(b'IDAT', zlib.compress(rows)) + chunk(b'IEND', b''))" "$TMP/empty.png"
    check "--opaque-height: 0 when nothing is visible" test "$("$TMP/pngresize" --opaque-height "$TMP/empty.png")" = 0
    # --stretch-dir: every master in one run, the same pictures as one by one
    mkdir -p "$TMP/src" "$TMP/dst" "$TMP/one"
    real_png "$TMP/src/a.png" 96 96
    real_png "$TMP/src/b.png" 80 60
    real_png "$TMP/src/.hidden.png" 96 96
    "$TMP/pngresize" --stretch-dir 25 25 "$TMP/src" "$TMP/dst"
    check "--stretch-dir: succeeds" test $? -eq 0
    check "--stretch-dir: every picture at the size asked" test "$(png_wh "$TMP/dst/a.png") $(png_wh "$TMP/dst/b.png")" = "25x25 25x25"
    check "--stretch-dir: names starting with a dot left out" test ! -e "$TMP/dst/.hidden.png"
    "$TMP/pngresize" --quiet --stretch "$TMP/src/b.png" "$TMP/one/b.png" 25 25
    check "--stretch-dir: the same bytes as --stretch" cmp -s "$TMP/one/b.png" "$TMP/dst/b.png"
    echo broken > "$TMP/src/c.png"
    check "--stretch-dir: a damaged picture fails the run" sh -c '! "$1" --stretch-dir 25 25 "$2" "$3" 2> /dev/null' _ "$TMP/pngresize" "$TMP/src" "$TMP/dst"
    check "--opaque-height: a missing file fails" sh -c '! "$1" --opaque-height "$2" 2> /dev/null' _ "$TMP/pngresize" "$TMP/none.png"
else
    check "host C compiler for pngresize" false
fi
end

# ---- rescale_theme_list_icons.sh: a theme file an update replaced ----

begin rescale_takes_new_theme_files
# robcodedev, 4.6.0 beta 5: the .bak made the first time stayed the
# original, so an update's new folder icon was replaced at once by the old
# one, and bg-list-s_N.png was never made again from a new bg-list-s.png.
RESCALE="$ROOT/static/build/.tmp_update/script/rescale_theme_list_icons.sh"
theme="$TMP/theme"
mkdir -p "$theme/skin"
# PNG header with the size, then a tag: tells the pictures apart
tagpng() { # file width height tag
    python3 -c "import struct,sys; open(sys.argv[1],'wb').write(b'\x89PNG\r\n\x1a\n'+struct.pack('>I',13)+b'IHDR'+struct.pack('>II',int(sys.argv[2]),int(sys.argv[3]))+bytes(5)+sys.argv[4].encode())" "$@"
}
# pngScale stand-in: the size asked, then the source's tag
cat > "$TMP/pngScale" << 'EOF'
#!/bin/sh
python3 -c "import struct,sys; d=open(sys.argv[1],'rb').read(); open(sys.argv[2],'wb').write(d[:16]+struct.pack('>II',int(sys.argv[3]),int(sys.argv[4]))+d[24:])" "$1" "$2" "$3" "$4"
EOF
chmod +x "$TMP/pngScale"
tag() { tail -c +30 "$1"; }
rs() { CONSOLE_PICTURES="$TMP/none" PNGRESIZE="$TMP/none" PNGSCALE="$TMP/pngScale" sh "$RESCALE" "$theme" "$@" > /dev/null 2>&1; }
tagpng "$theme/skin/icon-folder.png" 60 60 oldfolder
tagpng "$theme/skin/icon-game.png" 60 60 game
tagpng "$theme/skin/bg-list-s.png" 640 60 oldbar
rs 36 10
check "10 rows: the folder icon made from the theme's" test "$(tag "$theme/skin/icon-folder.png")" = oldfolder
check "and bg-list-s_10.png from its bar" test "$(tag "$theme/skin/bg-list-s_10.png")" = oldbar
# an update: the theme's new pictures over the resized ones
tagpng "$theme/skin/icon-folder.png" 60 60 newfolder
tagpng "$theme/skin/bg-list-s.png" 640 60 newbar
rs 36 10
check "the update's folder icon is the new original" test "$(tag "$theme/skin/icon-folder.png.bak")" = newfolder
check "the icon is made from it, 36 px tall" test "$(tag "$theme/skin/icon-folder.png") $(od -An -tu1 -j20 -N4 "$theme/skin/icon-folder.png" | tr -s ' ')" = "newfolder  0 0 0 36"
check "an icon the update did not change keeps its original" test "$(tag "$theme/skin/icon-game.png.bak")" = game
check "bg-list-s_10.png made again from the new bar" test "$(tag "$theme/skin/bg-list-s_10.png")" = newbar
# back at 6 rows after another update: the new icon, not the .bak's
tagpng "$theme/skin/icon-folder.png" 60 60 newerfolder
rs 60 6
check "6 rows: the update's icon stays" test "$(tag "$theme/skin/icon-folder.png") $(tag "$theme/skin/icon-folder.png.bak")" = "newerfolder newerfolder"
# a theme's own bg-list-s_12.png (never written here) is kept
tagpng "$theme/skin/bg-list-s_12.png" 640 30 themes12
rs 30 12
check "a theme's own bg-list-s_12.png kept" test "$(tag "$theme/skin/bg-list-s_12.png")" = themes12
# one made here, then replaced by hand: kept too
rs 36 10
tagpng "$theme/skin/bg-list-s_10.png" 640 36 mine
tagpng "$theme/skin/bg-list-s.png" 640 60 newestbar
rs 36 10
check "a bg-list-s_10.png replaced by hand is kept" test "$(tag "$theme/skin/bg-list-s_10.png")" = mine
# files from before the record (older versions): left as they were
rm "$theme/skin/.rescaled"
tagpng "$theme/skin/icon-folder.png" 36 36 resizedbefore
rs 36 10
check "without a record the .bak stays the original" test "$(tag "$theme/skin/icon-folder.png.bak")" = newerfolder
unset -f tagpng tag rs
end

# ---- rescale_theme_list_icons.sh: a run cut short keeps the original ----

begin rescale_record_survives_a_cut_run
# review: the file was written before its record line was updated. A
# run cut there (a power cut, a full card) left a stale line, and the next
# run took the resized or half-written icon for the theme's new one: it
# became the .bak, and the icons stayed small (or empty) for good.
RESCALE="$ROOT/static/build/.tmp_update/script/rescale_theme_list_icons.sh"
theme="$TMP/theme"
mkdir -p "$theme/skin"
tagpng() { # file width height tag
    python3 -c "import struct,sys; open(sys.argv[1],'wb').write(b'\x89PNG\r\n\x1a\n'+struct.pack('>I',13)+b'IHDR'+struct.pack('>II',int(sys.argv[2]),int(sys.argv[3]))+bytes(5)+sys.argv[4].encode())" "$@"
}
cat > "$TMP/pngScale" << 'EOF'
#!/bin/sh
python3 -c "import struct,sys; d=open(sys.argv[1],'rb').read(); open(sys.argv[2],'wb').write(d[:16]+struct.pack('>II',int(sys.argv[3]),int(sys.argv[4]))+d[24:])" "$1" "$2" "$3" "$4"
EOF
chmod +x "$TMP/pngScale"
wh() { od -An -tu1 -j16 -N8 "$1" | awk '{ print $4 + 256 * $3 "x" $8 + 256 * $7 }'; }
rs() { CONSOLE_PICTURES="$TMP/none" PNGRESIZE="$TMP/none" PNGSCALE="$TMP/pngScale" sh "$RESCALE" "$theme" "$@" > /dev/null 2>&1; }
tagpng "$theme/skin/icon-folder.png" 60 60 folder
tagpng "$theme/skin/bg-list-s.png" 640 60 bar
rs 36 10
# a full card: the record cannot be written
mkdir "$theme/skin/.rescaled.tmp"
rs 30 12
rmdir "$theme/skin/.rescaled.tmp"
rs 25 14
check "a record that could not be written: the .bak stays the original" test "$(wh "$theme/skin/icon-folder.png.bak")" = 60x60
rs 60 6
check "and 6 rows puts the full icon back" test "$(wh "$theme/skin/icon-folder.png")" = 60x60
# a copy cut short: an empty icon
rs 36 10
: > "$theme/skin/icon-folder.png"
rs 60 6
check "an icon left empty does not become the original" test "$(wh "$theme/skin/icon-folder.png.bak")" = 60x60
check "6 rows puts the full icon back" test "$(wh "$theme/skin/icon-folder.png")" = 60x60
# a damaged record line (a name, no MD5): the script goes on
rs 36 10
grep -v '^skin/bg-list-s_10.png ' "$theme/skin/.rescaled" > "$TMP/rec"
echo "skin/bg-list-s_10.png" >> "$TMP/rec"
cp "$TMP/rec" "$theme/skin/.rescaled"
rs 36 10; rc=$?
check "a record line without its MD5: the script ends normally" test "$rc" -eq 0
unset -f tagpng wh rs
end

# ---- rescale_theme_list_icons.sh: more runs cut short (review) ----

begin rescale_cut_runs_keep_the_theme
# A row bar's resize that failed left the old bar with no record line: it
# was kept from then on as the theme's own. A first .bak cut short replaced
# the theme's icon at 6 rows; an icon line without its MD5, or a file that
# is not a picture, made the resized icon (or the damaged file) the .bak.
RESCALE="$ROOT/static/build/.tmp_update/script/rescale_theme_list_icons.sh"
theme="$TMP/theme"
mkdir -p "$theme/skin"
tagpng() { # file width height tag
    python3 -c "import struct,sys; open(sys.argv[1],'wb').write(b'\x89PNG\r\n\x1a\n'+struct.pack('>I',13)+b'IHDR'+struct.pack('>II',int(sys.argv[2]),int(sys.argv[3]))+bytes(5)+sys.argv[4].encode())" "$@"
}
cat > "$TMP/pngScale" << 'EOS'
#!/bin/sh
[ -f "${0%/*}/fail" ] && exit 1
python3 -c "import struct,sys; d=open(sys.argv[1],'rb').read(); open(sys.argv[2],'wb').write(d[:16]+struct.pack('>II',int(sys.argv[3]),int(sys.argv[4]))+d[24:])" "$1" "$2" "$3" "$4"
EOS
chmod +x "$TMP/pngScale"
wh() { od -An -tu1 -j16 -N8 "$1" | awk '{ print $4 + 256 * $3 "x" $8 + 256 * $7 }'; }
tag() { tail -c +30 "$1"; }
rs() { CONSOLE_PICTURES="$TMP/none" PNGRESIZE="$TMP/none" PNGSCALE="$TMP/pngScale" sh "$RESCALE" "$theme" "$@" > /dev/null 2>&1; }
tagpng "$theme/skin/icon-folder.png" 60 60 folder
tagpng "$theme/skin/bg-list-s.png" 640 60 oldbar
rs 36 10
# 1. an update's new bar, a resize that fails once, then normal runs
tagpng "$theme/skin/bg-list-s.png" 640 60 newbar
: > "$TMP/fail"
rs 36 10
rm -f "$TMP/fail"
rs 36 10
rs 36 10
check "a bar resize that failed once: made again from the new bar" test "$(tag "$theme/skin/bg-list-s_10.png")" = newbar
# 2. a first .bak cut short next to the theme's icon
rm -f "$theme/skin/icon-folder.png"* "$theme/skin/.rescaled"
tagpng "$theme/skin/icon-folder.png" 60 60 folder
printf 'cut' > "$theme/skin/icon-folder.png.bak"
rs 60 6
check "6 rows keeps the theme's icon, not a .bak cut short" test "$(tag "$theme/skin/icon-folder.png")" = folder
rs 36 10
check "the resize makes the .bak again from the theme's icon" test "$(wh "$theme/skin/icon-folder.png.bak")" = 60x60
# 3. an icon line without its MD5
rs 36 10
grep -v '^skin/icon-folder.png ' "$theme/skin/.rescaled" > "$TMP/rec"
echo "skin/icon-folder.png" >> "$TMP/rec"
cp "$TMP/rec" "$theme/skin/.rescaled"
rs 36 10
rs 60 6
check "an icon line without its MD5: the .bak stays the original" test "$(wh "$theme/skin/icon-folder.png.bak")" = 60x60
# 4. a file that is not a picture, 24 bytes or more
rs 36 10
printf 'this is not a picture, it is forty bytes' > "$theme/skin/icon-folder.png"
rs 60 6
check "a file that is not a picture does not become the original" test "$(wh "$theme/skin/icon-folder.png.bak")" = 60x60
check "and 6 rows puts the theme's icon back" test "$(tag "$theme/skin/icon-folder.png")" = folder
unset -f tagpng wh tag rs
end

# ---- Tweaks: a pending icon resize also runs when Tweaks exits ----

begin tweaks_exit_runs_pending_icon_resize
TWEAKS_C="$ROOT/src/tweaks/tweaks.c"
# Leaving Game lists with B, and once more after the main loop (MENU closes
# Tweaks from any menu). The function returns at once when nothing is pending.
calls=$(grep -c 'gamelists_on_menu_exit();' "$TWEAKS_C")
after_loop=$(sed -n '/Clear the screen when exiting/,/settings_save();/p' "$TWEAKS_C" | grep -c 'gamelists_on_menu_exit();')
check "called on B and on exit ($calls calls)" test "$calls" -eq 2
check "called after the main loop, before settings are saved" test "$after_loop" -eq 1
check "does nothing without a pending resize" grep -q 'if (!gamelists_rescale_pending)' "$ROOT/src/tweaks/game_lists.h"
end

# ---- runtime.sh: skip_mi_wait (robcodedev): the driver's 2 s wait skipped ----

eval "$(extract_fn "$RUNTIME" perf_now)"
eval "$(extract_fn "$RUNTIME" perf_begin)"
eval "$(extract_fn "$RUNTIME" perf_end)"
eval "$(extract_fn "$RUNTIME" skip_mi_wait)"

begin skip_mi_wait_runs_the_program_and_logs_it
sysdir="$TMP/sys"
mkdir -p "$sysdir/bin" "$sysdir/config" "$sysdir/logs"
touch "$sysdir/config/.logging"
log() { echo "$*" >> "$TMP/smw_log"; }
skip_mi_wait early
check "missing: the boot goes on" test $? -eq 0
check "missing: said so" grep -q "skip_mi_wait missing" "$TMP/smw_log"
check "missing: no time" test ! -s "$sysdir/logs/timing.log"
printf '#!/bin/sh\necho "ready after 99 ms, 3 open(s)"\n' > "$sysdir/bin/skip_mi_wait"
chmod +x "$sysdir/bin/skip_mi_wait"
skip_mi_wait early
skip_mi_wait launch
check "timing.log has both, with what it said" test "$(grep -Ec '^skip_mi_wait_(early|launch) [0-9]+\.[0-9]+ s \(ready after 99 ms, 3 open\(s\)\)$' "$sysdir/logs/timing.log")" -eq 2
unset -f log
end

begin fast_boot
# robcodedev's fast boot (config/.fastBoot): the functions as they are, with
# the clock, the screen and the card's folder made here
F="$TMP/fast"
rm -rf "$F"
mkdir -p "$F/config" "$F/bin" "$F/tmp" "$F/cpu"
cat > "$F/env.sh" << EOF
sysdir="$F" MODEL_MM=283 MODEL_MMP=354 MODEL_MMF=285 SERIAL_NUMBER=ABC123 RUNTIME="$RUNTIME"
$(sed -n '/^fast_boot_flag=/,/^fast_boot_timer=/p' "$RUNTIME" | sed "s#=/tmp/#=$F/tmp/#")
cpufreq_dir="$F/cpu"
boot_trace() { :; }; perf_begin() { :; }; sync() { [ ! -f "\$fast_boot_try" ] || echo "kept" >> "$F/clock"; }
log() { echo "\$*" >> "$F/log"; }; perf_end() { echo "\$2" >> "$F/log"; }
cpuclock() { echo "\$1" >> "$F/clock"; echo "\$1"; }
read_file_to() { eval "\$1="; [ ! -f "\$2" ] || { read -r _l < "\$2"; eval "\$1=\\\$_l"; }; }
read_mi_fb_resolution() { cat "$F/panel"; }
get_screen_resolution() { echo detected >> "$F/log"; screen_resolution=\$(cat "$F/panel"); fast_boot_save_resolution "\$screen_resolution"; }
fast_boot_set_mode() { :; }
sleep() { command sleep "\${SLEEP:-0.01}"; }
EOF
for fn in fast_boot_begin fast_boot_end fast_boot_resolution_file fast_boot_resolution fast_boot_screen_ready fast_boot_wait_screen fast_boot_save_resolution; do
    extract_fn "$RUNTIME" $fn | sed "s#/tmp/#$F/tmp/#g"
done >> "$F/env.sh"
fast() { # model, commands: a boot
    rm -f "$F/clock" "$F/log" "$F"/tmp/*
    echo ondemand > "$F/cpu/scaling_governor"
    sh -c '. "$1"; DEVICE_ID=$2; eval "$3"; wait' _ "$F/env.sh" "$1" "$2" 2>&1
}
clock() { [ ! -f "$F/clock" ] || tr '\n' ' ' < "$F/clock"; cat "$F/cpu/scaling_governor"; }
echo 640x480 > "$F/panel"
fast 354 'fast_boot_begin; fast_boot_resolution && echo saved; fast_boot_screen_ready; fast_boot_end' > "$F/out"
check "off: nothing done, nothing written" sh -c "test '$(clock)' = ondemand && test ! -s '$F/out' && test -z \"\$(find '$F/config' '$F/tmp' -type f)\""
for want in ":354:1200" "1600:354:1600" "1800:354:1800" "1800:283:1600" "1200:354:1200" "900:354:1200" "x:354:1200"; do
    printf '%s\r\n' "${want%%:*}" > "$F/config/.fastBoot"
    dev=${want#*:}
    fast "${dev%%:*}" 'fast_boot_begin; fast_boot_end; fast_boot_end'
    case "$want" in *:1200) up="" ;; *) up="kept ${want##*:} " ;; esac
    check "\"${want%%:*}\" on ${dev%%:*}: up to ${want##*:}, given back once" test "$(clock)" = "${up}1200 ondemand"
    check "and no mark left" test ! -e "$F/config/.fastBootTry"
done
echo 1600 > "$F/config/.fastBoot"
fast 354 'fast_boot_begin' # and it hangs
check "a boot that hangs at 1600 leaves its mark" test -e "$F/config/.fastBootTry"
fast 354 'fast_boot_begin; cat "$cpufreq_dir/scaling_governor"; fast_boot_end' > "$F/out"
check "the next one starts at 1200" sh -c "test '$(clock)' = '1200 ondemand' && grep -q performance '$F/out'"
check "and so do the others" sh -c "test \"\$(cat '$F/config/.fastBoot')\" = 1200 && test ! -e '$F/config/.fastBootTry'"
echo 1600 > "$F/config/.fastBoot"
SLEEP=0.3 fast 354 'fast_boot_begin; { sleep 3; fast_boot_end; } & fast_boot_timer=$!; fast_boot_end; echo userspace > "$cpufreq_dir/scaling_governor"; cpuclock 1500 > /dev/null; command sleep 0.6'
check "the timer does not touch the clock of a game started before it" test "$(clock)" = "kept 1600 1200 1500 userspace"
fast 354 'fast_boot_resolution || echo none; get_screen_resolution' > "$F/out"
check "first boot: detected and saved for this console" sh -c "grep -q none '$F/out' && test \"\$(cat '$F/config/screen-ABC123')\" = 640x480"
fast 354 'fast_boot_resolution && echo "$screen_resolution"; { command sleep 0.2; fast_boot_wait_screen; echo colours; } & fast_boot_screen_ready' > "$F/out"
check "then read, and checked before the menu" sh -c "test \"\$(tr '\n' ' ' < '$F/out')\" = '640x480 colours ' && ! grep -q detected '$F/log'"
echo 752x560 > "$F/config/screen-ABC123"
fast 354 'fast_boot_resolution; fast_boot_screen_ready'
check "a wrong one is detected again and corrected" sh -c "grep -q detected '$F/log' && test \"\$(cat '$F/config/screen-ABC123')\" = 640x480 && test ! -e '$F/tmp/new_res_available'"
for bad in "" "640x4" "752"; do
    printf '%s' "$bad" > "$F/config/screen-ABC123"
    check "\"$bad\" is not a resolution" test "$(fast 354 'fast_boot_resolution || echo no')" = no
done
echo 640x480 > "$F/config/screen-ABC123"
: > "$F/config/.force640Res"
check ".force640Res: nothing saved is used" test "$(fast 354 'fast_boot_resolution || echo no')" = no
boot_fn=$(sed -n '/^main() {/,/^}/p' "$RUNTIME")
check "the filter, DisplayCal and the Flip's colours wait for the screen" sh -c 'printf "%s\n" "$1" | sed -n "/^    (\$/,/^    ) &\$/p" | sed -n "2,4p" | grep -q "fast_boot_wait_screen"' _ "$boot_fn"
for fn in launch_game launch_kids_mode launch_main_ui sd_card_notice; do
    extract_fn "$RUNTIME" $fn > "$F/fn"
    check "$fn gives the clock back" grep -q "^    fast_boot_end" "$F/fn"
done
check "turned off while booting: no mark" sh -c "awk '/killall -9 runtime.sh/ { k = NR } /fastBootTry/ { t = NR } /umount -r/ { u = NR } END { exit !(k && k < t && t < u) }' '$ROOT/static/build/.tmp_update/bin/shutdown'"
cat > "$F/bin/fbmode" << EOF
#!/bin/sh
[ "\$1" = --probe ] && { cat "$F/probe"; exit 0; }
echo "fbmode \$*" >> "$F/mode"
EOF
chmod +x "$F/bin/fbmode"
{
    echo "sysdir='$F' MODEL_MM=283; log() { :; }; notify_resolution_change() { :; }"
    echo "fbset() { echo \"fbset \$*\" >> '$F/mode'; }"
    for fn in fb_probe_fields fast_boot_set_mode; do extract_fn "$RUNTIME" $fn | sed "s#/tmp/#$F/tmp/#g"; done
} > "$F/mode.sh"
set_mode() { # model, what the screen says
    rm -f "$F/mode"
    touch "$F/tmp/new_res_available" "$F/mode"
    echo "$2" > "$F/probe"
    sh -c '. "$1"; DEVICE_ID=$2; fast_boot_set_mode' _ "$F/mode.sh" "$1"
    tr '\n' ';' < "$F/mode"
}
check "Flip at 752x560: MainUI's mode, without a wait after it" test "$(set_mode 285 "752x560 virtual 752x1680 bpp 32 line_length 3008 pages 3")" = "fbmode 640x480 --pages 3 --preclear --no-clear --timeout 500;"
check "Mini v4 already at 640x480: the mode is set again" test "$(set_mode 283 "640x480 virtual 640x1440 bpp 32 line_length 2560 pages 3")" = "fbset -g 640 480 640 960 32;fbset -g 640 480 640 1440 32;"
unset -f fast clock set_mode
end

begin screen_driver_wait
W="$TMP/fbwait"
rm -rf "$W"
mkdir -p "$W"
{
    # the driver gets ready only once skip_mi_wait has run, or after 20 tries
    echo "sysdir='$W/none'; screen_resolution=; log() { :; }; touch() { :; }"
    echo "sleep() { echo s >> '$W/sleeps'; [ \$(wc -l < '$W/sleeps') -lt 20 ] || ready; }"
    echo "ready() { echo 'Current TimingWidth=640,TimingWidth=480,x' > '$W/mi_fb0'; }"
    echo "skip_mi_wait() { echo \"\$1\" >> '$W/skips'; [ \"\$STUCK\" = 1 ] || ready; }"
    echo "read_dmesg_resolution() { :; }; fast_boot_save_resolution() { :; }"
    for fn in free_fb_driver wait_for_fb_driver read_mi_fb_resolution get_screen_resolution; do
        extract_fn "$RUNTIME" $fn | sed "s#/tmp/#$W/#g; s#/proc/mi_modules/fb/mi_fb0#$W/mi_fb0#"
    done
} > "$W/env.sh"
fbwait() { # driver ready at once: 1, command
    rm -f "$W/mi_fb0" "$W/sleeps" "$W/skips"
    : > "$W/sleeps"
    : > "$W/skips"
    sh -c '. "$1"; [ "$2" = 0 ] || ready; '"$2"' > /dev/null 2>&1; echo "rc $?"' _ "$W/env.sh" "$1"
    echo "$(($(wc -l < "$W/sleeps"))) sleeps, $(($(wc -l < "$W/skips"))) skips"
}
for fn in wait_for_fb_driver get_screen_resolution; do
    check "$fn: a ready driver, nothing to do" test "$(fbwait 1 $fn | tail -1)" = "0 sleeps, 0 skips"
    check "$fn: a held driver is freed at the second try" test "$(fbwait 0 $fn | tail -1)" = "2 sleeps, 1 skips"
    check "$fn: still not ready, tried again" test "$(STUCK=1 fbwait 0 $fn | tail -1)" = "20 sleeps, 4 skips"
done
unset -f fbwait
end

begin preload_retroarch
P="$TMP/preload"
rm -rf "$P"
mkdir -p "$P/.tmp_update" "$P/RetroArch"
echo binary > "$P/RetroArch/retroarch"
{
    echo "sysdir='$P/.tmp_update'"
    echo "sleep() { echo \"sleep \$1\" >> '$P/log'; }"
    echo "pidof() { echo \"pidof \$1\" >> '$P/log'; [ \"\$OPEN\" = \"\$1\" ]; }"
    echo "cat() { echo \"read \$(command cat \"\$1\")\" >> '$P/log'; command cat \"\$1\"; }"
    extract_fn "$RUNTIME" preload_retroarch
} > "$P/env.sh"
preload() { # the program open
    rm -f "$P/log"
    OPEN=$1 sh -c '. "$1"; preload_retroarch' _ "$P/env.sh" > "$P/out" 2>&1
    echo "$?" >> "$P/out"
    tr '\n' ' ' < "$P/log"
}
check "menu open: RetroArch is read, after the menu" test "$(preload MainUI)" = "sleep 4 pidof MainUI read binary "
check "and nothing is printed" test "$(cat "$P/out")" = 0
check "a game open: not read" test "$(preload retroarch)" = "sleep 4 pidof MainUI "
rm -f "$P/RetroArch/retroarch"
preload MainUI > /dev/null
check "no RetroArch: silent" test "$(wc -l < "$P/out")" -eq 1
boot_fn=$(sed -n '/^main() {/,/^}/p' "$RUNTIME")
check "in the background, once, after the boot and before the first menu" sh -c 'printf "%s\n" "$1" | awk "/perf_end boot / { b = NR } /^ *preload_retroarch &\$/ { p = NR; n++ } /preload_retroarch/ { c++ } /while true/ { w = NR } END { exit !(b && b < p && p < w && n == 1 && c == 1) }"' _ "$boot_fn"
unset -f preload
end

begin skip_mi_wait_places_in_the_boot
in_order() { # numbers, each present and higher than the one before
    _io_last=0
    for _io_n in "$@"; do
        [ "$_io_n" -gt "$_io_last" ] || return 1
        _io_last=$_io_n
    done
}
line_of() { printf '%s\n' "$1" | grep -n "^ *$2" | sed -n "${3:-1}p" | cut -d: -f1 | grep . || echo 0; }
init_fn=$(extract_fn "$RUNTIME" init_system)
boot_fn=$(sed -n '/^main() {/,/^}/p' "$RUNTIME")
check "the LCD's 0.25 s in one piece" test "$(line_of "$init_fn" 'sleep 0.25')" -eq $(($(line_of "$init_fn" 'cat /proc/ls') + 1))
audio=$(line_of "$init_fn" start_audioserver)
check "audioserver starts in init_system ($audio), which has no call: too early, its open clears the flag again" sh -c 'test "$2" -gt 0 && ! printf "%s\n" "$1" | grep -q "^ *skip_mi_wait"' _ "$init_fn" "$audio"
init=$(line_of "$boot_fn" init_system)
early=$(line_of "$boot_fn" 'skip_mi_wait early &')
charge=$(line_of "$boot_fn" chargingState)
screen=$(line_of "$boot_fn" 'bootScreen "Boot"')
start=$(line_of "$boot_fn" 'run_scripts_in "\$sysdir/startup"')
launch=$(line_of "$boot_fn" 'skip_mi_wait launch$')
kids=$(line_of "$boot_fn" launch_kids_mode)
game=$(line_of "$boot_fn" 'state_change check_game')
menu=$(line_of "$boot_fn" 'state_change check_main_ui')
check "in the background before the charging screen; waited for before Kids Mode, a game and MainUI ($init $early $charge $screen $start $launch $kids $game $menu)" in_order "$init" "$early" "$charge" "$screen" "$start" "$launch" "$kids" "$game" "$menu"
clock=$(line_of "$init_fn" update_time)
res=$(line_of "$init_fn" "fast_boot_resolution || get_screen_resolution")
settings=$(line_of "$init_fn" load_settings)
places=$(line_of "$init_fn" restore_romwinidx)
check "positions and time while the screen gets ready ($settings $places $clock $res)" in_order "$settings" "$places" "$clock" "$res"
check "the time set once" test "$(grep -c '^ *update_time$' "$RUNTIME")" -eq 1
check "twice only" test "$(grep -c '^ *skip_mi_wait [el]' "$RUNTIME")" -eq 2
check "the charging screen uses the state read early" sh -c 'printf "%s\n" "$1" | grep -q "if \[ \"\$is_charging\" = 1 \]; then" && ! printf "%s\n" "$1" | grep -q "axp 0"' _ "$boot_fn"
check "warmup is gone" sh -c '! grep -q "bin/warmup" "$1"' _ "$RUNTIME"
unset -f line_of in_order
end

# ---- runtime.sh: read_charging_state (robcodedev) ----

eval "$(extract_fn "$RUNTIME" read_charging_state)"

begin read_charging_state_from_the_axp
DEVICE_ID=354 MODEL_MMF=285 MODEL_MM=283 HAS_AXP=1
axp() { echo "Read /dev/i2c-1-34 reg 0, read value:$AXP_REG0"; }
AXP_REG0=15; read_charging_state
check "bit 2 set: charging (0x15 -> $is_charging)" test "$is_charging" = 1
AXP_REG0=11; read_charging_state
check "bit 2 clear: not charging (0x11 -> $is_charging)" test "$is_charging" = 0
axp() { :; }
read_charging_state
check "no answer: unknown, not an error ('$is_charging')" test -z "$is_charging"
axp() { echo "axp read error"; }
read_charging_state
check "no colon in the answer: unknown ('$is_charging')" test -z "$is_charging"
DEVICE_ID=999 HAS_AXP=0; is_charging=1
read_charging_state
check "model without either: unknown ('$is_charging')" test -z "$is_charging"
unset -f axp
end

begin arcade_cores_ignore_power_as_r3
# The power button reaches RetroArch as R3, which the FB Alpha / FinalBurn
# cores use for Diagnostic: turning the console off during a game opened the
# test menu, still on screen after power on. Every core of the family ships
# a remap that unbinds R3, as CPS-2 has since Onion 4.1.
remaps="$ROOT/static/configs/Saves/CurrentProfile/config/remaps"
for core in "FB Alpha 2012" "FB Alpha 2012 CPS-1" "FB Alpha 2012 CPS-2" \
    "FB Alpha 2012 CPS-3" "FB Alpha 2012 Neo Geo" "FinalBurn Neo"; do
    check "$core: R3 unbound" has_line "$remaps/$core/$core.rmp" 'input_player1_btn_r3 = "-1"'
done
cores="$ROOT/static/build/RetroArch/.retroarch/cores"
for info in "$cores"/fbalpha2012*_libretro.info "$cores"/fbneo_libretro.info; do
    name=$(sed -n 's/^corename = "\(.*\)"$/\1/p' "$info")
    check "remap folder matches the core name: $name" test -f "$remaps/$name/$name.rmp"
done
begin wifi_starts_with_power_save_on
# Power save off kept the radio awake while idle: a Mini Plus in the menu
# with Wi-Fi connected drained about 20% faster and ran warm. Wi-Fi now
# starts with power save on, as Onion's stock MainUI ran with it, unless a
# file-transfer service is on (wifi_power_save_follows_transfer_services).
eval "$(extract_fn "$NETWORK" wifi_on)"
log() { :; }
sleep() { :; }
ifconfig() { :; }
udhcpc() { :; }
miyoodir_saved=${miyoodir-}
netscript_saved=${netscript-}
miyoodir=$TMP
netscript=$TMP/netscript
mkdir -p "$TMP/app" "$netscript"
printf '#!/bin/sh\n' > "$TMP/app/wpa_supplicant"
printf '#!/bin/sh\necho "$*" >> "%s/ps"\n' "$TMP" > "$netscript/wifi_power_save.sh"
chmod +x "$TMP/app/wpa_supplicant" "$netscript/wifi_power_save.sh"
wifi_on > /dev/null 2>&1
check "wifi_on sets power save by the services" has_line "$TMP/ps" "auto"
check "the OTA's Wi-Fi start does the same" grep -qF 'wifi_power_save.sh auto' "$OTA"
check "no script hardcodes power save" sh -c "! grep -rq 'set power_save o' \"$ROOT/static/build\" --exclude=wifi_power_save.sh"
miyoodir=$miyoodir_saved
netscript=$netscript_saved
unset -f log sleep ifconfig udhcpc wifi_on
end

begin pdf_reader_hint_says_menu_closes_a_pdf
# The list's "START to exit" made people think START also closes a PDF, but
# inside the Green reader MENU does (START toggles a view option), and some
# forced a shutdown. The PDF Reader passes its own hint; other callers (the
# video player) keep the default.
SEL="$ROOT/static/build/.tmp_update/script/file_selector.sh"
mkdir -p "$TMP/media"
: > "$TMP/media/a.pdf"
printf '#!/bin/sh\nwhile [ $# -gt 0 ]; do [ "$1" = -b ] && printf %%s "$2" > "%s/hint"; shift; done\necho "[ ] a.pdf"\n' "$TMP" > "$TMP/shellect"
chmod +x "$TMP/shellect"
sed "s#/mnt/SDCARD/.tmp_update/script/shellect.sh#$TMP/shellect#" "$SEL" > "$TMP/sel.sh"
sh "$TMP/sel.sh" "Videos" "$TMP/media" "pdf" > /dev/null 2>&1
check "default hint kept" has_line "$TMP/hint" "Start: Exit      A: Open"
check "the choice is written" grep -q "/a.pdf" "$TMP/media/.selected.pls"
sh "$TMP/sel.sh" "PDF Reader" "$TMP/media" "pdf" "Menu: Close PDF   Start: Exit   A: Open" > /dev/null 2>&1
check "a caller's hint is shown" has_line "$TMP/hint" "Menu: Close PDF   Start: Exit   A: Open"
check "the PDF Reader passes the MENU hint" grep -qF '"pdf" "Menu: Close PDF   Start: Exit   A: Open"' "$ROOT/static/packages/App/PDF Reader (Green)/App/Green/launch.sh"
end

begin media_apps_keys_do_what_the_list_says
# PDF Reader and Video Player end to end, with the real launch.sh,
# file_selector.sh and shellect.sh in a pseudo terminal. A fake "st" types
# the keys the device's terminal sends: A is a space, START a newline, MENU a
# lone Esc, the D-pad Esc [ A..D. The PDF reader and the player are stubs
# that note the file and return at once, like MENU closing a PDF.
# The hint says "A: open, START: exit": START used to reopen the last file,
# because the terminal now ends with 143, not 137, and the last choice was
# still on disk, so the only way out was to power off.
if command -v python3 > /dev/null 2>&1; then
    SD="$TMP/sd"
    mkdir -p "$SD/.tmp_update/script" "$SD/.tmp_update/bin/green" "$SD/Media/PDF" "$SD/Media/Videos" "$TMP/sys"
    sed "s#/mnt/SDCARD#$SD#g" "$ROOT/static/build/.tmp_update/script/file_selector.sh" > "$SD/.tmp_update/script/file_selector.sh"
    cp "$ROOT/static/build/.tmp_update/script/shellect.sh" "$SD/.tmp_update/script/shellect.sh"
    chmod +x "$SD/.tmp_update/script/file_selector.sh" "$SD/.tmp_update/script/shellect.sh"
    : > "$SD/Media/PDF/a.pdf"
    : > "$SD/Media/PDF/b.pdf"
    : > "$SD/Media/Videos/a.mp4"
    # The interpreter in the #! line itself (not env): quit_terminal looks for
    # a parent process named "st", and env would leave it named python3.
    {
        printf '#!%s\n' "$(command -v python3)"
        cat << 'EOF'
# st -q -e command...: run it in a pty and type the next scene's keys.
import fcntl, os, pty, select, signal, struct, sys, termios, time
args = sys.argv[1:]
while args and args[0] in ("-q", "-e"):
    args = args[1:]
d = os.environ["FAKE_ST"]
n = int(open(d + "/scene").read()) + 1 if os.path.exists(d + "/scene") else 1
open(d + "/scene", "w").write(str(n))
if not os.path.exists(f"{d}/keys.{n}"):
    sys.exit(137)  # out of scenes: stop a launcher that would loop
keys = open(f"{d}/keys.{n}").read().split()
send = {"A": b" ", "START": b"\n", "MENU": b"\x1b", "UP": b"\x1b[A", "DOWN": b"\x1b[B"}
pid, fd = pty.fork()
if pid == 0:
    # Ignored when the tests run in background: the list then outlived this
    # terminal and read from nothing for hours.
    signal.signal(signal.SIGHUP, signal.SIG_DFL)
    os.execvp(args[0], args)
fcntl.ioctl(fd, termios.TIOCSWINSZ, struct.pack("HHHH", 24, 80, 0, 0))
def pump(t):
    end = time.time() + t
    while time.time() < end:
        r, _, _ = select.select([fd], [], [], 0.05)
        if r:
            try:
                os.read(fd, 4096)
            except OSError:
                return
pump(1.0)
for k in keys:
    os.write(fd, send[k])
    pump(0.6)
while True:
    done, status = os.waitpid(pid, os.WNOHANG)
    if done:
        break
    pump(0.1)
sys.exit(os.waitstatus_to_exitcode(status) & 0xFF)
EOF
    } > "$SD/.tmp_update/bin/st"
    chmod +x "$SD/.tmp_update/bin/st"
    printf '#!/bin/sh\necho "$1" >> "%s/opened"\n' "$TMP" > "$SD/.tmp_update/bin/green/green"
    printf '#!/bin/sh\nfor a; do last=$a; done\necho "$last" >> "%s/played"\nls "%s" > "%s/flags_while_playing"\n' "$TMP" "$TMP" "$TMP" > "$SD/.tmp_update/bin/ffplay"
    chmod +x "$SD/.tmp_update/bin/green/green" "$SD/.tmp_update/bin/ffplay"
    PDF_LAUNCH="$ROOT/static/packages/App/PDF Reader (Green)/App/Green/launch.sh"
    VID_LAUNCH="$ROOT/static/packages/App/Video Player (FFplay)/App/FFplay/launch.sh"
    sed -e "s#/mnt/SDCARD#$SD#g" "$PDF_LAUNCH" > "$TMP/pdf.sh"
    sed -e "s#/mnt/SDCARD#$SD#g" -e "s#/sys/devices/system/cpu/cpu0/cpufreq/scaling_governor#$TMP/sys/governor#g" -e "s#/tmp/stay_awake#$TMP/stay_awake#g" -e "s#/tmp/video_playing#$TMP/video_playing#g" "$VID_LAUNCH" > "$TMP/video.sh"
    export FAKE_ST="$TMP/st"
    # The terminal list (the new UI draws it with prompt: see
    # file_selector_native_lists below)
    export LIST_TERMINAL=1
    scenes() { # keys for each time the list opens
        rm -rf "$FAKE_ST" "$TMP/opened" "$TMP/played"
        mkdir -p "$FAKE_ST"
        i=0
        for s; do
            i=$((i + 1))
            echo "$s" > "$FAKE_ST/keys.$i"
        done
    }
    lists_shown() { cat "$FAKE_ST/scene"; }

    # Open a.pdf (the list starts with ../), close it, then START.
    scenes "DOWN A" "START"
    with_limit 30 sh "$TMP/pdf.sh" > /dev/null 2>&1
    check "PDF: A opens the file under the cursor" test "$(cat "$TMP/opened" 2> /dev/null)" = "$SD/Media/PDF/a.pdf"
    check "PDF: START in the list leaves the app (no reopening)" test "$(lists_shown)" = 2

    # MENU in the list leaves too.
    scenes "MENU"
    with_limit 30 sh "$TMP/pdf.sh" > /dev/null 2>&1
    check "PDF: MENU in the list leaves the app" sh -c "test ! -f '$TMP/opened' && test \"\$(cat '$FAKE_ST/scene')\" = 1"

    # Two PDFs in a row, then START.
    scenes "DOWN A" "DOWN DOWN A" "START"
    with_limit 30 sh "$TMP/pdf.sh" > /dev/null 2>&1
    check "PDF: the second choice opens the second file" test "$(sed -n 2p "$TMP/opened")" = "$SD/Media/PDF/b.pdf"
    check "PDF: then START leaves" test "$(lists_shown)" = 3

    # Video Player: same list, same keys.
    scenes "DOWN A" "START"
    with_limit 30 sh "$TMP/video.sh" > /dev/null 2>&1
    check "Video: A plays the file under the cursor" test "$(cat "$TMP/played" 2> /dev/null)" = "$SD/Media/Videos/a.mp4"
    check "Video: START in the list leaves the app" test "$(lists_shown)" = 2
    # #350: while playing only video_playing (no sleep timer); stay_awake
    # would keep the video running in standby (POWER, Flip lid closed).
    check "Video: video_playing set while the video plays" grep -q "^video_playing$" "$TMP/flags_while_playing"
    check "Video: no stay_awake while the video plays" sh -c "! grep -q ^stay_awake\$ '$TMP/flags_while_playing'"
    check "Video: video_playing removed after the video" test ! -e "$TMP/video_playing"
    unset FAKE_ST
    unset -f scenes lists_shown
else
    skip "PDF / video viewer key tests (python3 not installed)"
fi
unset LIST_TERMINAL
end

begin file_selector_native_lists
# The new UI: file_selector.sh with SHELLECT_NATIVE, the list drawn by
# prompt (a stand-in answering from a list: the index, 255 for B).
SD="$TMP/sd"
mkdir -p "$SD/Media/PDF/Manuals" "$TMP/bin"
: > "$SD/Media/PDF/a.pdf"; : > "$SD/Media/PDF/b.pdf"; : > "$SD/Media/PDF/Manuals/m.pdf"
mkdir -p "$SD/Media/PDF/.state_seen"; : > "$SD/Media/PDF/.state_seen/b.pdf._seen"
{
    echo '#!/bin/sh'
    echo "for a; do printf '<%s>' \"\$a\"; done >> '$TMP/args'; echo >> '$TMP/args'"
    echo "n=\$(cat '$TMP/n' 2> /dev/null || echo 0); n=\$((n + 1)); echo \$n > '$TMP/n'"
    echo "a=\$(sed -n \"\${n}p\" '$TMP/answers')"
    # like the real prompt: the index in --index-file (-1 for B, menu)
    echo 'f=; while [ $# -gt 0 ]; do [ "$1" = --index-file ] && f=$2; shift; done'
    echo 'case $a in 255) i=-1 ;; 254) i=menu ;; *) i=$a ;; esac'
    echo '[ -n "$f" ] && echo "$i" > "$f"'
    echo 'exit $a'
} > "$TMP/bin/prompt"
chmod +x "$TMP/bin/prompt"
sed -e "s#/mnt/SDCARD/.tmp_update/script/shellect.sh#$TMP/shellect.sh#" "$ROOT/static/build/.tmp_update/script/file_selector.sh" > "$TMP/fs.sh"
sed -e "s#/mnt/SDCARD/.tmp_update/bin/prompt#$TMP/bin/prompt#" "$ROOT/static/build/.tmp_update/script/shellect.sh" > "$TMP/shellect.sh"
chmod +x "$TMP/shellect.sh"
fs_run() { # answers...
    rm -f "$TMP/args" "$TMP/n" "$SD/Media/PDF/.selected.pls"
    printf '%s\n' "$@" > "$TMP/answers"
    SHELLECT_NATIVE=1 sh "$TMP/fs.sh" "PDF Reader" "$SD/Media/PDF" "pdf"
}
# ../ is first, as in the terminal. Manuals/ (1), then B in it (255):
# back in PDF, then b.pdf (seen) (3)
fs_run 1 255 3
check "the app before the folder in the header" grep -q '<-p><PDF Reader><-t><PDF>' "$TMP/args"
check "folders, names, (seen) after an opened one" grep -q '<../><Manuals/><a.pdf><b.pdf (seen)>' "$TMP/args"
check "B in a folder: back up" test "$(sed -n 3p "$TMP/args" | grep -c '<-t><PDF>')" -eq 1
check "the file chosen, without (seen)" test "$(cat "$SD/Media/PDF/.selected.pls")" = "$SD/Media/PDF/b.pdf"
fs_run 255
check "B in the first folder: leaves, nothing chosen" test ! -f "$SD/Media/PDF/.selected.pls"
fs_run 2
check "a new one opened: seen next time" test -f "$SD/Media/PDF/.state_seen/a.pdf._seen"
# ../ above the first folder (0), then B: leaves (it went on up to / and
# looped there); the answers end with a choice that would be taken if not
fs_run 0 255 2
check "above the first folder, B leaves" test ! -f "$SD/Media/PDF/.selected.pls"
check "and asks no more ($(cat "$TMP/n"))" test "$(cat "$TMP/n")" -eq 2
end

begin release_named_redonion_with_onionplus_copy
# The project is RedOnion. Updaters before the rename (the older betas)
# select an asset containing "OnionPlus-v", so every release also carries
# the same zip under that name; ota_update.sh takes either.
PRE="$ROOT/.github/workflows/pre-release.yml"
TAGGED="$ROOT/.github/workflows/tagged-release.yml"
check "the Makefile names the zip RedOnion" has_line "$ROOT/Makefile" "TARGET=RedOnion"
check "release tag and title are RedOnion" sh -c "grep -qF 'RELEASE_TAG=RedOnion-v' '$PRE' && grep -qF 'RELEASE_TITLE=RedOnion V' '$PRE'"
check "the release zip is RedOnion-v" grep -qF 'ZIP_NAME=RedOnion-v${BUILD_VERSION}-${SHA_SHORT}.zip' "$PRE"
check "an OnionPlus-v copy is made" grep -qF 'cp "release/${ZIP_NAME}" "release/${LEGACY_ZIP_NAME}"' "$PRE"
check "the copy keeps the same version" grep -qF 'LEGACY_ZIP_NAME=OnionPlus-v${BUILD_VERSION}-${SHA_SHORT}.zip' "$PRE"
check "both zips are published" sh -c "grep -qF 'release/\${{ env.ZIP_NAME }}' '$PRE' && grep -qF 'release/\${{ env.LEGACY_ZIP_NAME }}' '$PRE'"
check "tagged releases carry both too" sh -c "grep -qF 'release/RedOnion-v' '$TAGGED' && grep -qF 'release/OnionPlus-v' '$TAGGED'"
check "the updater takes both names" has_line "$OTA" 'PACKAGE_PREFIXES="RedOnion-v OnionPlus-v"'
end

begin netplay_runs_with_power_save_off
# With power save on, a ping to an idle Mini Plus averaged 40 ms with peaks
# of 220 ms (3.5 ms, max 15 with it off). Netplay turns it off right before
# each RetroArch launch (after any Wi-Fi restart, which resets it to on) and
# Netplay.sh turns it on again when the session ends.
PS="$ROOT/static/build/.tmp_update/script/network/wifi_power_save.sh"
NETPLAY_DIR="$ROOT/static/build/.tmp_update/script/netplay"
NETPLAY="$ROOT/static/build/App/romscripts/Netplay.sh"
launches=0
unguarded=0
for f in "$NETPLAY_DIR"/*.sh; do
    n=$(grep -c '^[[:space:]]*HOME=/mnt/SDCARD/RetroArch \./retroarch ' "$f")
    launches=$((launches + n))
    bad=$(awk '
        /^[[:space:]]*#/ || /^[[:space:]]*$/ { next }
        /^[[:space:]]*HOME=\/mnt\/SDCARD\/RetroArch \.\/retroarch / {
            if (prev !~ /wifi_power_save\.sh" off$/) n++
        }
        { prev = $0 }
        END { print n + 0 }' "$f")
    unguarded=$((unguarded + bad))
done
check "every netplay script launches RetroArch (8 launches)" [ "$launches" -eq 8 ]
check "each launch turns power save off first" [ "$unguarded" -eq 0 ]
check "Netplay.sh hands power save back to the services at the end" sh -c \
    "grep -v '^[[:space:]]*\$' \"$NETPLAY\" | tail -n 2 | tr '\n' ' ' | grep -q '^\"\\\$sysdir/script/network/wifi_power_save.sh\" auto netplay_end \$'"
check "only netplay turns power save off" sh -c \
    "! grep -rl 'wifi_power_save.sh\" off' \"$ROOT/static/build\" | grep -v '/script/netplay/'"
check "the helper is executable" [ -x "$PS" ]

mkdir -p "$TMP/sys/bin" "$TMP/net/wlan0"
printf '#!/bin/sh\necho "$*" >> "%s/iw"\necho "$LD_LIBRARY_PATH" > "%s/ld"\n' "$TMP" "$TMP" > "$TMP/sys/bin/iw"
chmod +x "$TMP/sys/bin/iw"
sysdir="$TMP/sys" WIFI_NET_DIR="$TMP/net" sh "$PS" off
check "off: iw sets wlan0 power save off" has_line "$TMP/iw" "dev wlan0 set power_save off"
check "iw finds its libraries" grep -q "$TMP/sys/lib/parasyte" "$TMP/ld"
rm -f "$TMP/iw"
sysdir="$TMP/sys" WIFI_NET_DIR="$TMP/net" sh "$PS" on
check "on: iw sets wlan0 power save on" has_line "$TMP/iw" "dev wlan0 set power_save on"
check "an absent wlan1 is left alone" sh -c "! grep -q wlan1 \"$TMP/iw\""
rm -f "$TMP/iw"
sysdir="$TMP/sys" WIFI_NET_DIR="$TMP/net" sh "$PS" maybe 2> /dev/null
check "a wrong argument fails" [ $? -eq 2 ]
check "and runs nothing" [ ! -e "$TMP/iw" ]
rmdir "$TMP/net/wlan0"
sysdir="$TMP/sys" WIFI_NET_DIR="$TMP/net" sh "$PS" off
check "Wi-Fi off: nothing to do, no error" [ $? -eq 0 ]
check "and iw is not called" [ ! -e "$TMP/iw" ]
end

begin wifi_power_save_follows_transfer_services
# With power save on, FTP transfers from a phone stuttered and new files
# took about a minute to show (Reddit, beta 10). Power save is now off while
# a file-transfer service is on in Tweaks > Network, on once they are all
# off or paused for a game.
PS="$ROOT/static/build/.tmp_update/script/network/wifi_power_save.sh"
mkdir -p "$TMP/ps/bin" "$TMP/ps/config" "$TMP/ps/net/wlan0"
printf '#!/bin/sh\necho "$*" > "%s/ps/iw"\n' "$TMP" > "$TMP/ps/bin/iw"
chmod +x "$TMP/ps/bin/iw"
ps_auto() {
    rm -f "$TMP/ps/iw"
    sysdir="$TMP/ps" WIFI_NET_DIR="$TMP/ps/net" SERVICES_PAUSED_FLAG="$TMP/ps/paused" sh "$PS" auto
    cat "$TMP/ps/iw" 2> /dev/null
}
check "no service on: power save on" [ "$(ps_auto)" = "dev wlan0 set power_save on" ]
for service in ftp ssh http smbd telnet; do
    : > "$TMP/ps/config/.${service}State"
    check "$service on: power save off" [ "$(ps_auto)" = "dev wlan0 set power_save off" ]
    mv "$TMP/ps/config/.${service}State" "$TMP/ps/config/.${service}State_"
    check "$service switched off in Tweaks (.${service}State_): on again" [ "$(ps_auto)" = "dev wlan0 set power_save on" ]
done
: > "$TMP/ps/config/.ntpState"
: > "$TMP/ps/config/.authftpState"
check "time sync and service passwords do not count" [ "$(ps_auto)" = "dev wlan0 set power_save on" ]
: > "$TMP/ps/config/.ftpState"
: > "$TMP/ps/paused"
check "services paused for a game: on" [ "$(ps_auto)" = "dev wlan0 set power_save on" ]
rm -f "$TMP/ps/paused"
check "game over, FTP back: off" [ "$(ps_auto)" = "dev wlan0 set power_save off" ]
rmdir "$TMP/ps/net/wlan0"
check "Wi-Fi off: iw is not called" [ -z "$(ps_auto)" ]

# Where it is called
check "a service toggled in Tweaks sets it" sh -c \
    "sed -n '/^        ftp | telnet | http | ssh | smbd)/,/^            ;;/p' \"$NETWORK\" | sed -n '/toggle)/,/;;/p' | grep -qF 'wifi_power_save.sh auto'"
check "disableall sets it" sh -c "extract_fn() { sed -n \"/^\$2() {/,/^}/p\" \"\$1\"; }; extract_fn \"$NETWORK\" disable_all_services | grep -qF 'wifi_power_save.sh auto'"
check "services started after Wi-Fi or a game set it" sh -c "sed -n '/^start_services_outside_game() {/,/^}/p' \"$NETWORK\" | grep -qF 'wifi_power_save.sh auto'"
check "a game that pauses the services sets it" sh -c "grep -A12 ': > /tmp/services_paused_in_game' \"$RUNTIME\" | grep -qF 'wifi_power_save.sh auto'"

unset -f ps_auto
end

begin wifi_power_save_turned_off_in_tweaks
# Some routers, netplay and weak signals do badly with power save, and the
# only way to turn it off was to switch FTP on (Discord, December 2026).
# "Wi-Fi power save" in Tweaks > Network, on by default, leaves the flag
# .wifiPowerSaveOff when turned off: auto is then always off.
PS="$ROOT/static/build/.tmp_update/script/network/wifi_power_save.sh"
mkdir -p "$TMP/pso/bin" "$TMP/pso/config" "$TMP/pso/net/wlan0" "$TMP/pso/net/wlan1"
printf '#!/bin/sh\necho "$*" >> "%s/pso/iw"\n' "$TMP" > "$TMP/pso/bin/iw"
chmod +x "$TMP/pso/bin/iw"
pso() {
    rm -f "$TMP/pso/iw"
    sysdir="$TMP/pso" WIFI_NET_DIR="$TMP/pso/net" SERVICES_PAUSED_FLAG="$TMP/pso/paused" sh "$PS" "$1"
    tr '\n' ' ' < "$TMP/pso/iw" 2> /dev/null
}
check "the option on (no flag), no service: on" [ "$(pso auto)" = "dev wlan0 set power_save on dev wlan1 set power_save on " ]
: > "$TMP/pso/config/.wifiPowerSaveOff"
check "the option off: auto is off" [ "$(pso auto)" = "dev wlan0 set power_save off dev wlan1 set power_save off " ]
: > "$TMP/pso/paused"
check "the option off, services paused for a game: still off" [ "$(pso auto)" = "dev wlan0 set power_save off dev wlan1 set power_save off " ]
rm -f "$TMP/pso/paused"
: > "$TMP/pso/config/.ftpState"
check "the option off, FTP on: off" [ "$(pso auto)" = "dev wlan0 set power_save off dev wlan1 set power_save off " ]
rm -f "$TMP/pso/config/.wifiPowerSaveOff"
check "the option on again, FTP on: off (as before)" [ "$(pso auto)" = "dev wlan0 set power_save off dev wlan1 set power_save off " ]
rm -f "$TMP/pso/config/.ftpState"
check "the option on again, no service: on" [ "$(pso auto)" = "dev wlan0 set power_save on dev wlan1 set power_save on " ]

# Tweaks writes the flag the script reads, and applies it at once.
TWEAKS_NET="$ROOT/src/tweaks/network.h"
check "Tweaks has the row" grep -qF '.label = "Wi-Fi power save"' "$TWEAKS_NET"
check "Tweaks writes .wifiPowerSaveOff" grep -qF '".wifiPowerSaveOff"' "$TWEAKS_NET"
check "Tweaks runs wifi_power_save.sh auto" grep -qF '/wifi_power_save.sh auto' "$TWEAKS_NET"
check "the row can be found by search" grep -qF '{"Wi-Fi power save", "System > Network",' "$ROOT/src/tweaks/settings_search.h"

unset -f pso
end

begin update_cleanup_keeps_ssh_host_key
# The update cleanup in miyoo/app/MainUI removed .tmp_update/etc, so dropbear
# generated a new host key on every update and SSH/SFTP clients warned (#292).
mainui="${ROOT:-$(cd "$(dirname "$0")/.." && pwd)}/static/dist/miyoo/app/MainUI"
cleanup=$(grep -e '-maxdepth 0' "$mainui")
mkdir -p "$TMP/sys/etc/dropbear" "$TMP/sys/bin" "$TMP/sys/config" "$TMP/sys/onionVersion"
echo key > "$TMP/sys/etc/dropbear/dropbear_ed25519_host_key"
(cd "$TMP/sys" && eval "$cleanup")
check "the SSH host key survives" test -f "$TMP/sys/etc/dropbear/dropbear_ed25519_host_key"
check "config and onionVersion survive" test -d "$TMP/sys/config" -a -d "$TMP/sys/onionVersion"
check "old system files are removed" test ! -e "$TMP/sys/bin"
end

begin update_trigger_leaves_the_reboot_to_the_clean_shutdown
# The trigger (miyoo/app/MainUI) runs the installer's updater; install.sh
# reboots through bin/shutdown, which kills updater first. The trigger
# must not reboot plainly then, before the card is unmounted.
mainui="${ROOT:-$(cd "$(dirname "$0")/.." && pwd)}/static/dist/miyoo/app/MainUI"
mkdir -p "$TMP/stub"
for c in reboot sleep; do
    printf '#!/bin/sh\necho "%s $*" >> "%s/log"\n' "$c" "$TMP" > "$TMP/stub/$c"
    chmod +x "$TMP/stub/$c"
done
trigger_run() { # clean|plain|missing|empty: the trigger run on a stand-in card
    rm -rf "$TMP/sd" "$TMP/_shutdown" "$TMP/log"
    mkdir -p "$TMP/sd/miyoo/app/.tmp_update" "$TMP/sd/.tmp_update/bin" "$TMP/sd/.tmp_update/config"
    sed -e "s#/mnt/SDCARD#$TMP/sd#g" -e "s#/tmp/_shutdown#$TMP/_shutdown#g" "$mainui" > "$TMP/sd/miyoo/app/MainUI"
    if [ "$1" != missing ]; then
        echo : > "$TMP/sd/miyoo/app/.tmp_update/install.sh"
        touch "$TMP/sd/miyoo/app/.tmp_update/onion.pak"
    fi
    [ "$1" != empty ] || : > "$TMP/sd/miyoo/app/.tmp_update/install.sh"
    # The installer's updater: with the clean shutdown, bin/shutdown has
    # copied itself to /tmp/_shutdown and killed updater
    if [ "$1" = clean ]; then
        printf '#!/bin/sh\necho updater >> "%s/log"\ntouch "%s/_shutdown"\nexit 137\n' "$TMP" "$TMP"
    else
        printf '#!/bin/sh\necho updater >> "%s/log"\n' "$TMP"
    fi > "$TMP/sd/miyoo/app/.tmp_update/updater"
    chmod +x "$TMP/sd/miyoo/app/.tmp_update/updater"
    PATH="$TMP/stub:$PATH" sh "$TMP/sd/miyoo/app/MainUI" > /dev/null 2>&1
    tr '\n' ',' < "$TMP/log"
}
check "clean shutdown started: wait for it, plain reboot only after 30 s" \
    test "$(trigger_run clean)" = "updater,sleep 30,reboot ,sleep 10,"
check "no clean shutdown (failed installation): plain reboot at once" \
    test "$(trigger_run plain)" = "updater,reboot ,sleep 10,"
check "installer files missing: reboot and stop" \
    test "$(trigger_run missing)" = "reboot ,sleep 10,"
check "installer files missing: the installed system is left alone" \
    test -d "$TMP/sd/.tmp_update/bin"
check "an empty install.sh (a copy cut short): the same" \
    test "$(trigger_run empty)" = "reboot ,sleep 10," -a -d "$TMP/sd/.tmp_update/bin"
unset -f trigger_run
end

# ---- an update with the changed files only (tools/delta/make_delta.py) ----

INSTALLER="$ROOT/static/dist/miyoo/app/.tmp_update/install.sh"

begin delta_check_accepts_only_the_right_system
D="$TMP/new/miyoo/app/.tmp_update"
mkdir -p "$D/delta" "$TMP/sd/.tmp_update/onionVersion" "$TMP/sd/.tmp_update/bin" "$TMP/sd/.tmp_update/lib" \
    "$TMP/sd/RetroArch" "$TMP/sd/App/PackageManager/data"
echo v1.0-20260101 > "$TMP/sd/.tmp_update/onionVersion/version.txt"
echo 1.22 > "$TMP/sd/RetroArch/onion_ra_version.txt"
echo ra > "$TMP/sd/RetroArch/retroarch"; echo ra > "$TMP/sd/RetroArch/retroarch_miyoo354"
echo ui-old > "$TMP/sd/.tmp_update/bin/installUI"; echo prog > "$TMP/sd/.tmp_update/bin/a b"; echo lib > "$TMP/sd/.tmp_update/lib/x.so"; echo l2 > "$TMP/sd/.tmp_update/lib/y.so"
(cd "$TMP/sd" && md5sum ".tmp_update/bin/a b") > "$D/delta/md5.txt"
printf '4 .tmp_update/lib/x.so\n3 .tmp_update/lib/y.so\n' > "$D/delta/sizes.txt"
echo sys > "$D/delta/updater.system"; echo pak > "$D/delta/onion.pak"; echo inst > "$D/install.sh"
: > "$D/delta/removed.txt"
info() { # the package's list and info, as make_delta.py writes them
    rm -f "$D/delta/info" "$D/delta/installer.md5"
    (cd "$D" && find . -type f -exec md5sum {} +) > "$TMP/installer.md5"
    mv "$TMP/installer.md5" "$D/delta/installer.md5"
    printf 'from=1.0-20260101\nto=1.1-20260202\nra=1.22\nbuild=%s %s\nneed_kb=%s\ninstaller=%s\n' \
        "$(echo ui-old | md5sum | cut -d ' ' -f 1)" "$(echo ui-new | md5sum | cut -d ' ' -f 1)" "${1-1}" \
        "$(md5sum < "$D/delta/installer.md5" | cut -d ' ' -f 1)" > "$D/delta/info"
}
info
dv() { # prints the status and the first line of the reason
    (
        sysdir=$D DELTA_DIR=$D/delta DELTA_ROOT=$TMP/sd CORE_PACKAGE_FILE=$D/onion.pak
        eval "$(extract_fn "$INSTALLER" delta_value)"
        eval "$(extract_fn "$INSTALLER" delta_verify)"
        delta_verify > "$TMP/dv.log" 2>&1
        _r=$?
        echo "$_r ${delta_reason%%\\n*}"
    )
}
case "$(dv)" in "0 "*) r=0 ;; *) r=1; cat "$TMP/dv.log" ;; esac
check "the right system" test $r = 0
echo v0.9-20251201 > "$TMP/sd/.tmp_update/onionVersion/version.txt"
check "another version" test "$(dv)" = "1 This small update is only for"
echo v1.1-20260202 > "$TMP/sd/.tmp_update/onionVersion/version.txt"
check "already installed" test "$(dv)" = "1 RedOnion 1.1-20260202"
rm -f "$TMP/sd/.tmp_update/onionVersion/version.txt"
check "no version at all" test "$(dv)" = "1 This small update is only for"
echo v1.0-20260101 > "$TMP/sd/.tmp_update/onionVersion/version.txt"
echo ui-other > "$TMP/sd/.tmp_update/bin/installUI"
check "another build of the same version and day" test "$(dv)" = "1 This card has another build of"
rm "$TMP/sd/.tmp_update/bin/installUI"
check "an unknown build" test "$(dv)" = "1 This card has another build of"
echo ui-new > "$TMP/sd/.tmp_update/bin/installUI"
case "$(dv)" in "0 "*) r=0 ;; *) r=1 ;; esac
check "the new one's, after a power cut: accepted" test $r = 0
echo ui-old > "$TMP/sd/.tmp_update/bin/installUI"
DIFFERENT="1 Some RedOnion files are missing or"
echo gorp > "$TMP/sd/.tmp_update/bin/a b"
check "a program of the same size, different" test "$(dv)" = "$DIFFERENT"
check "named in the log" grep -q 'bin/a b' "$TMP/dv.log"
echo prog > "$TMP/sd/.tmp_update/bin/a b"
rm "$TMP/sd/.tmp_update/lib/y.so"
check "a library missing" test "$(dv)" = "$DIFFERENT"
check "named in the log too" grep -q 'lib/y.so' "$TMP/dv.log"
rm "$TMP/sd/.tmp_update/lib/x.so"
check "all the libraries missing" test "$(dv)" = "$DIFFERENT"
echo lib > "$TMP/sd/.tmp_update/lib/x.so"; echo l2 > "$TMP/sd/.tmp_update/lib/y.so"
echo 1.21 > "$TMP/sd/RetroArch/onion_ra_version.txt"
check "another RetroArch" test "$(dv)" = "$DIFFERENT"
echo 1.22 > "$TMP/sd/RetroArch/onion_ra_version.txt"
info 99999999999
check "no room" test "$(dv)" = "1 Not enough free space on the SD card."
info ""
check "no size: damaged" test "$(dv)" = "1 This update package is damaged."
DAMAGED="1 This update package is damaged."
for f in delta/onion.pak delta/md5.txt delta/sizes.txt delta/removed.txt delta/updater.system install.sh; do
    info
    cp "$D/$f" "$TMP/was"
    if [ -s "$D/$f" ]; then : > "$D/$f"; else echo x > "$D/$f"; fi
    check "$f empty or different: damaged" test "$(dv)" = "$DAMAGED"
    rm "$D/$f"
    check "$f missing: damaged" test "$(dv)" = "$DAMAGED"
    mv "$TMP/was" "$D/$f"
done
info
head -n 2 "$D/delta/installer.md5" > "$TMP/was"; mv "$TMP/was" "$D/delta/installer.md5"
check "its list cut short: damaged" test "$(dv)" = "$DAMAGED"
rm "$D/delta/installer.md5"
check "its list missing: damaged" test "$(dv)" = "$DAMAGED"
info
grep -v installer "$D/delta/info" > "$TMP/was"; mv "$TMP/was" "$D/delta/info"
check "info cut short: damaged" test "$(dv)" = "$DAMAGED"
info
case "$(dv)" in "0 "*) r=0 ;; *) r=1 ;; esac
check "whole again: accepted" test $r = 0
unset -f info dv
end

begin delta_test_says_why_and_never_installs
mkdir -p "$TMP/sd"
dt() { # the installer's own test mode, with a verdict: prints the output, then the status
    (
        DELTA_ROOT=$TMP/sd
        eval "$(extract_fn "$INSTALLER" delta_test)"
        eval "delta_verify() { delta_reason='One.\\nTwo.'; echo detail; return $1; }"
        delta_test
        echo "rc $?"
    )
}
check "accepted: nothing to say" test "$(dt 0)" = "rc 0"
check "refused: why, on its lines" test "$(dt 1 | tr '\n' '|')" = "One.|Two.|rc 1|"
check "the details in the log" grep -q detail "$TMP/sd/.tmp_update/logs/delta_check.log"
check "before main, and it leaves" sh -c "sed -n '/= \"--delta-test\" \]/,/^main\$/p' '$INSTALLER' | tr -d ' ' | tr '\n' '|' | grep -q 'delta_test|exit\$?|fi|'"
unset -f dt
end

# ---- ota_update.sh: the small update (changed files only) ----

begin ota_finds_the_small_update_for_the_installed_version
if command -v jq > /dev/null 2>&1; then
    for f in find_small_update asset_sha256; do eval "$(extract_fn "$OTA_SCRIPT" $f)"; done
    sysdir=$TMP
    mkdir -p "$TMP/onionVersion"
    _s1=$(printf '%064d' 1) _s2=$(printf '%064d' 2)
    small_asset() { printf '{"name":"%s","size":%s,"digest":"sha256:%s","browser_download_url":"https://x/%s"}' "$1" "$2" "$3" "$1"; }
    Release_assets_info="{\"body\":\"two\\nlines\",\"assets\":[$(small_asset RedOnion-v2.0-b1-20260202-abcdef01.zip 500000000 "$_s1"),$(small_asset RedOnion-update-1.0-20260101-to-2.0-b1-20260202.zip 23000000 "$_s2"),$(small_asset RedOnion-update-1.1-20260110-to-2.0-b1-20260202.zip 9000000 "$_s1"),$(small_asset RedOnion-update-1.2-20260112-to-1.9-20260120.zip 9000000 "$_s1"),$(small_asset RedOnion-update-1.3-20260113-to-2.0-b1-20260202.zip 900000000 "$_s1")]}"
    Release_FullVersion=2.0-b1-20260202-abcdef01 Release_size=500000000
    fs() { printf '%s' "$1" > "$TMP/onionVersion/version.txt"; find_small_update > "$TMP/out" 2>&1; }
    fs v1.0-20260101
    check "found" test "$?|$Small_url" = "0|https://x/RedOnion-update-1.0-20260101-to-2.0-b1-20260202.zip"
    check "its size" test "$Small_size $Small_size_MB" = "23000000 21MB"
    check "its own SHA-256" test "$Small_sha256" = "$_s2"
    check "told" grep -q 'Small update: 21MB' "$TMP/out"
    fs v1.1-20260110
    check "each version its own" test "$Small_size" = 9000000
    fs v1.0-20260102
    check "none for this version" test "$?|$Small_url" = "1|"
    fs v1.0
    check "not by the start of a version" test -z "$Small_url"
    fs v1.2-20260112
    check "one to another version: no" test -z "$Small_url"
    fs v1.3-20260113
    check "larger than the full package: no" test -z "$Small_url"
    _info=$Release_assets_info
    Release_assets_info=$(printf '%s' "$_info" | sed 's/"browser_download_url"/"other"/g')
    fs v1.0-20260101
    check "without its address: none" test "$?|$Small_url" = "1|"
    Release_assets_info=$_info
    rm "$TMP/onionVersion/version.txt"
    find_small_update > /dev/null 2>&1
    check "no version on the card: no" test "$?|$Small_url" = "1|"
    unset -f find_small_update asset_sha256 small_asset fs
    unset Release_assets_info Release_FullVersion Release_size Small_url Small_size Small_size_MB Small_sha256 Small_chosen
else
    skip "$current: jq not installed"
fi
end

begin ota_small_or_full_is_a_choice
# main's steps from the choice to the installation, with the real functions
# but the download, 7z and the screen: prints what was done
flow() { # small update there (1/), the menus' answers (one a line), what the check returns, its reason
    rm -rf "$TMP/sys" "$TMP/log" "$TMP/out"
    mkdir -p "$TMP/sys/download"
    printf '%s\n' "$2" > "$TMP/answers"
    CHECK_RC=$3 CHECK_WHY=$4
    export CHECK_RC CHECK_WHY
    (
        for f in check_available_space choose_download check_small_update offer_full_package; do eval "$(extract_fn "$OTA_SCRIPT" $f)"; done
        sysdir=$TMP/sys YELLOW= NC= RED= GREEN= OTA_NATIVE=1
        Release_Version=2.0 Release_url=full Release_size=500 Release_size_MB=500MB Release_sha256=sumfull
        Small_url= Small_chosen=
        [ -z "$1" ] || { Small_url=small Small_size=20971520 Small_size_MB=20MB Small_sha256=sumsmall; }
        mount() { echo "/dev/mmcblk0p1 on /mnt/SDCARD type vfat (rw)"; }
        df() { printf 'Filesystem 1M-blocks Used Available Use%% Mounted on\n%s 9 9 %s 9%% /mnt/SDCARD\n' "$2" "${FREE:-5000}"; }
        press_a() { cp "$TMP/out" "$TMP/screen"; echo "end" >> "$TMP/log"; }
        clear() { : > "$TMP/out"; }
        ui_busy() { :; }
        wait_key() { # what is on the screen then
            cp "$TMP/out" "$TMP/screen"
            [ ! -f "$TMP/leave" ]
        }
        ota_menu() {
            echo "menu [$1] $2" >> "$TMP/log"
            menu_choice=$(head -n 1 "$TMP/answers")
            sed -i 1d "$TMP/answers"
        }
        download_update() {
            [ "$Mychoice" = Yes ] || exit 4
            echo "get $Release_url $Release_size $Release_sha256" >> "$TMP/log"
            echo "Download done"
            : > "$sysdir/download/$Release_Version.zip"
        }
        7z() { # x -aoa -o<dir> zip files
            [ "$CHECK_RC" != broken ] || return 2
            _d=${3#-o}/miyoo/app/.tmp_update
            mkdir -p "$_d"
            echo "extract to ${3#-o"$TMP/sys/"}" >> "$TMP/log"
            if [ "$CHECK_RC" = old ]; then
                echo "echo INSTALLED >> '$TMP/log'" > "$_d/install.sh"
            else
                echo "[ \"\$1\" = --delta-test ] && echo test >> '$TMP/log'; echo \"\$CHECK_WHY\"; exit \$CHECK_RC" > "$_d/install.sh"
            fi
        }
        check_available_space
        choose_download
        download_update
        check_small_update || download_update
        echo "apply $Release_url" >> "$TMP/log"
    ) >> "$TMP/out" 2>&1
    echo "rc $?" >> "$TMP/log"
}
steps() { grep -v '^menu\|^extract' "$TMP/log" | tr '\n' '|'; }
flow "" Yes 0
check "no small update: the question as before" grep -qF 'menu [No\nYes] Download 2.0 (500MB)?' "$TMP/log"
check "and the full package, not checked" test "$(steps)" = "get full 500 sumfull|apply full|rc 0|"
flow "" No 0
check "No: nothing" test "$(steps)" = "rc 4|"
flow 1 "Small update (20MB)" 0
check "both offered, with their sizes" grep -qF 'menu [No\nSmall update (20MB)\nFull package (500MB)] Download 2.0?' "$TMP/log"
check "the small one: its own size and SHA-256, checked, then installed" test "$(steps)" = "get small 20971520 sumsmall|test|apply small|rc 0|"
check "looked at in a folder of its own" grep -q '^extract to download/check$' "$TMP/log"
check "which goes" test ! -e "$TMP/sys/download/check"
check "the package stays, to be installed" test -f "$TMP/sys/download/2.0.zip"
flow 1 "Full package (500MB)" 0
check "the full one: no check" test "$(steps)" = "get full 500 sumfull|apply full|rc 0|"
flow 1 No 0
check "neither" test "$(steps)" = "rc 4|"
flow 1 "" 0
check "nothing chosen (B)" test "$(steps)" = "rc 4|"
flow 1 "Small update (20MB)
Full package (500MB)" 1 "Some files are different."
check "refused: the full package instead" test "$(steps)" = "get small 20971520 sumsmall|test|get full 500 sumfull|apply full|rc 0|"
check "says why" grep -q 'Some files are different.' "$TMP/screen"
check "and that nothing was changed" grep -q 'Nothing was changed' "$TMP/screen"
check "and only that" test "$(grep -c 'Download done' "$TMP/screen")" = 0
check "asked, with its size" grep -qF 'menu [No\nFull package (500MB)] Download the full package?' "$TMP/log"
flow 1 "Small update (20MB)
No" 1 Why.
check "refused, and no to the full one: nothing installed" test "$(steps)" = "get small 20971520 sumsmall|test|rc 4|"
check "the refused package is not left" test ! -e "$TMP/sys/download/2.0.zip"
flow 1 "Small update (20MB)
No" broken
check "one that cannot be opened: the same" test "$(steps)" = "get small 20971520 sumsmall|rc 4|"
check "with a reason" grep -q 'could not be read' "$TMP/screen"
flow 1 "Small update (20MB)
No" old
check "an installer without the test is never started" test "$(steps)" = "get small 20971520 sumsmall|rc 4|"
# With little room on the card
SMALL_STEPS="get small 20971520 sumsmall|test|apply small|rc 0|"
FREE=999
flow "" Yes 0
check "no room, no small update: it ends" test "$(steps)" = "end|rc 1|"
check "as before" grep -q 'Available space is insufficient' "$TMP/screen"
FREE=160
flow 1 "Small update (20MB)" 0
check "room for the small one" test "$(steps)" = "$SMALL_STEPS"
check "the full one is not offered" grep -qF 'menu [No\nSmall update (20MB)] Download 2.0?' "$TMP/log"
flow 1 "Small update (20MB)" 1 "Some files are different."
check "refused: no full package to go on with" test "$(steps)" = "get small 20971520 sumsmall|test|end|rc 1|"
check "both told" sh -c "grep -q 'Some files are different' '$TMP/screen' && grep -q 'needs 1000 MB' '$TMP/screen'"
FREE=159
flow 1 "Small update (20MB)" 0
check "not even for the small one: it ends" test "$(steps)" = "end|rc 1|"
FREE=1000
flow 1 "Full package (500MB)" 0
check "room for both: both" test "$(steps)" = "get full 500 sumfull|apply full|rc 0|"
unset FREE SMALL_STEPS
: > "$TMP/leave"
flow 1 "Small update (20MB)" 0
check "leaving before the choice" test "$(steps)" = "rc 0|"
rm "$TMP/leave"
check "main: found, chosen, downloaded, checked, installed" sh -c "sed -n '/^main() {/,/^}/p' '$OTA_SCRIPT' | grep -v '#' | tr -d '\t' | tr '\n' '|' | grep -qF 'find_small_update|check_available_space|choose_download|download_update || download_update|check_small_update || download_update|apply_update|'"
unset -f flow steps
unset CHECK_RC CHECK_WHY
end

begin delta_check_answers_the_trigger
# delta_check and delta_full_there, with the screen and the check stood in
mkdir -p "$TMP/new" "$TMP/sd/.tmp_update/logs"
dc() { # what delta_verify returns: prints the status, then what was shown
    (
        sysdir=$TMP/new DELTA_ROOT=$TMP/sd
        for f in delta_no_system delta_check; do eval "$(extract_fn "$INSTALLER" $f | sed "s#/tmp/dismiss_info_panel#$TMP/dismiss#g")"; done
        infoPanel() { case "$*" in *--ok*) echo "$4" > "$TMP/shown" ;; esac; }
        eval "delta_verify() { delta_reason=Why.; return $1; }"
        rm -f "$TMP/shown"
        delta_check
        echo "$? $(cat "$TMP/shown" 2> /dev/null)"
    )
}
awk 'BEGIN { for (i = 0; i < 100; i++) print "# the installed system" }' > "$TMP/sd/.tmp_update/runtime.sh"
check "accepted: 42" test "$(dc 0)" = "42 "
check "refused: 1, why, and what became of the system" test "$(dc 1)" = '1 Why.\n \nThe installed system was not changed.'
printf '#!/bin/sh\ncd /mnt/SDCARD/miyoo/app\n./MainUI\n' > "$TMP/sd/.tmp_update/runtime.sh"
check "accepted over the full package's boot script" test "$(dc 0)" = "42 "
case "$(dc 1)" in 44*"full package"*"copy the full package again."*) r=0 ;; *) r=1 ;; esac
check "refused over it: 44, and what to do" test $r = 0
rm "$TMP/sd/.tmp_update/runtime.sh"
case "$(dc 1)" in 44*) r=0 ;; *) r=1 ;; esac
check "no boot script at all: the same" test $r = 0
if command -v 7z > /dev/null 2>&1; then
    eval "$(extract_fn "$INSTALLER" delta_full_there)"
    sysdir_was=$sysdir; sysdir=$TMP/new
    delta_full_there; check "no full package" test $? != 0
    awk 'BEGIN { for (i = 0; i < 20000; i++) print i * 7919 }' > "$TMP/f"
    7z a "$TMP/new/onion.pak" "$TMP/f" > /dev/null
    delta_full_there; check "a full package, whole" test $? = 0
    head -c 9000 "$TMP/new/onion.pak" > "$TMP/cut"; mv "$TMP/cut" "$TMP/new/onion.pak"
    delta_full_there; check "one cut short" test $? != 0
    sysdir=$sysdir_was
    unset -f delta_full_there
else
    skip "$current: 7z not installed"
fi
unset -f dc
end

begin delta_trigger_keeps_the_installed_system
mainui="$ROOT/static/dist/miyoo/app/MainUI"
mkdir -p "$TMP/stub"
for c in reboot sleep sync; do printf '#!/bin/sh\nexit 0\n' > "$TMP/stub/$c"; chmod +x "$TMP/stub/$c"; done
dt() { # the check's status, what else to do to the card before the start
    rm -rf "$TMP/sd"
    A="$TMP/sd/miyoo/app/.tmp_update"; S="$TMP/sd/.tmp_update"
    mkdir -p "$A/delta" "$A/bin" "$S/bin" "$S/res" "$S/onionVersion" "$TMP/sd/miyoo354/app"
    sed "s#/mnt/SDCARD#$TMP/sd#g" "$mainui" > "$TMP/sd/miyoo/app/MainUI"
    echo old > "$S/bin/tweaks"; echo old > "$S/bin/prompt"; echo old > "$S/res/pic"; echo old > "$S/updater"
    echo v1.0 > "$S/onionVersion/version.txt"; : > "$TMP/sd/miyoo354/app/MainUI"
    echo from=1.0 > "$A/delta/info"; echo pak > "$A/delta/onion.pak"; echo new > "$A/bin/prompt"
    printf '#!/bin/sh\n[ "$1" != --delta-check ] || exit %s\n' "$1" > "$A/install.sh"
    printf '#!/bin/sh\n: > "%s/sd/installer_ran"\n' "$TMP" > "$A/updater"; chmod +x "$A/updater"
    eval "$2"
    PATH="$TMP/stub:$PATH" sh "$TMP/sd/miyoo/app/MainUI" > /dev/null 2>&1
}
dt 42
check "accepted: the installer runs" test -f "$TMP/sd/installer_ran"
check "the system's files stay" test "$(cat "$S/bin/tweaks" "$S/res/pic" | tr '\n' ' ')" = "old old "
check "the installer's files over them" test "$(cat "$S/bin/prompt")" = new
check "the installer's updater in place" grep -q installer_ran "$S/updater"
check "the package in place" test -f "$S/delta/onion.pak" -a -f "$S/install.sh" -a -f "$S/delta/info"
check "the version before, for the migrations" test "$(cat "$S/onionVersion/previous_version.txt")" = 1.0
check "nothing left to start it twice" test ! -e "$A"
dt 1
check "refused: the installer does not run" test ! -e "$TMP/sd/installer_ran"
check "refused: the system is as it was" test "$(cat "$S/bin/tweaks" "$S/bin/prompt" "$S/updater" | tr '\n' ' ')" = "old old old "
check "refused: the installer is gone" test ! -e "$A" -a ! -e "$TMP/sd/miyoo/app/MainUI" -a ! -e "$TMP/sd/miyoo354/app/MainUI"
check "no copy left" test ! -e "$S/update.new"
dt 42 'mkdir -p "$S/delta" "$S/update.new"; echo 2 > "$S/delta/tries"; : > "$S/update.new/half"'
check "nothing of an attempt before" test -f "$TMP/sd/installer_ran" -a ! -e "$S/delta/tries" -a ! -e "$S/half" -a ! -e "$S/update.new"
printf '#!/bin/sh\n/bin/cp "$@"\nexit 1\n' > "$TMP/stub/cp"; chmod +x "$TMP/stub/cp"
dt 42
check "a copy that fails: the system as it was" test "$(cat "$S/bin/tweaks" "$S/bin/prompt" "$S/updater" | tr '\n' ' ')" = "old old old "
check "and the installer gone" test ! -e "$TMP/sd/installer_ran" -a ! -e "$A" -a ! -e "$S/delta" -a ! -e "$S/update.new" -a ! -e "$S/install.sh"
rm "$TMP/stub/cp"
dt 0
check "0 is not a yes: an install.sh cut short says nothing" test ! -e "$TMP/sd/installer_ran" -a -f "$S/res/pic" -a ! -e "$A"
dt 42 ': > "$A/install.sh"'
check "an empty install.sh: nothing is done" test ! -e "$TMP/sd/installer_ran" -a -f "$S/res/pic" -a ! -e "$TMP/sd/miyoo/app/MainUI"
dt 42 'rm "$A/delta/info"'
check "without delta/info: never the full installation" test ! -e "$TMP/sd/installer_ran" -a -f "$S/res/pic" -a -f "$S/bin/tweaks" -a ! -e "$TMP/sd/miyoo/app/MainUI"
dt 43 'echo full > "$A/onion.pak"'
check "the full package there too: the full installation" test -f "$TMP/sd/installer_ran" -a ! -e "$S/res/pic" -a ! -e "$S/delta" -a -f "$S/onion.pak"
dt 42 'echo cut > "$A/onion.pak"'
check "a full pak that is not whole goes" test -f "$TMP/sd/installer_ran" -a -f "$S/res/pic" -a ! -e "$S/onion.pak"
dt 44
check "no system to go back to: it says so again at the next start" test ! -e "$TMP/sd/installer_ran" -a -f "$A/delta/info" -a -f "$TMP/sd/miyoo/app/MainUI"
unset -f dt
end

begin delta_installation_never_resets
D="$TMP/sd/.tmp_update"
mkdir -p "$D/delta" "$D/config" "$TMP/sd/App/PackageManager/data/App/Old one/App" "$TMP/sd/App/Mine" "$TMP/sd/.tmp_update/mainui-test" "$TMP/sd/Roms"
printf 'from=1.0\nto=1.1\n' > "$D/delta/info"
# run_installation up to the first file extracted, on the stand-in card
eval "$(extract_fn "$INSTALLER" run_installation | sed -e "s#/mnt/SDCARD#$TMP/sd#g" -e "s#/tmp/.update_msg#$TMP/msg#g" \
    -e '/^    # Saves kept by a reinstall/,$d'; echo '}')"
(
    sysdir=$D DELTA_DIR=$D/delta RA_PACKAGE_FILE=$TMP/none
    eval "$(extract_fn "$INSTALLER" delta_update | head -n 1)"
    killall() { :; }; installUI() { :; }; sleep() { :; }; sync() { :; }
    backup_system() { :; }; remove_configs() { : > "$TMP/configs_removed"; }; drastic_saves() { :; }; remove_old_search() { :; }
    installUI() { [ ! -e "$D/.installFailed" ] || : > "$TMP/shown_failed"; }
    : > "$D/.installFailed"
    run_installation 1 0 > /dev/null 2>&1
    echo "$reset_configs $system_only" > "$TMP/mode"
    run_installation 0 1 > /dev/null 2>&1
    echo "$reset_configs $system_only" >> "$TMP/mode"
)
check "asked to reset or for the system only: an update" test "$(tr '\n' ',' < "$TMP/mode")" = "0 0,0 0,"
check "a failure before is not shown again" test ! -e "$TMP/shown_failed" -a ! -e "$D/.installFailed"
check "apps kept" test -d "$TMP/sd/App/Mine" -a ! -e "$TMP/configs_removed"
check "packages kept" test -d "$TMP/sd/App/PackageManager/data"

# The files the new version does not have, and the folders
mkdir -p "$TMP/sd/App/PackageManager/data/Emu/Gone/Roms/SYS" "$TMP/sd/App/PackageManager/data/Emu/Kept/Roms/SYS" \
    "$TMP/sd/App/PackageManager/data/Emu/Mine/Roms" "$TMP/sd/Roms/SYS"
: > "$TMP/sd/App/PackageManager/data/Emu/Mine/Roms/added"
: > "$TMP/sd/App/PackageManager/data/App/Old one/App/f"; : > "$D/gone"; : > "$D/config/mine"
: > "$TMP/sd/Roms/game"; : > "$TMP/outside"; : > "$D/mainui-test/DISABLED"
printf '%s\n' "App/PackageManager/data/App/Old one/App/f" .tmp_update/gone .tmp_update/config/mine Roms/game \
    ".tmp_update/../../outside" "$TMP/outside" "" App/PackageManager/data/Emu/Gone/Roms/SYS/ App/PackageManager/data/Emu/Gone/Roms/ \
    App/PackageManager/data/Emu/Mine/Roms/ App/PackageManager/data/Emu/Gone/ App/PackageManager/data/Emu/Mine/ Roms/SYS/ \
    > "$D/delta/removed.txt"
eval "$(extract_fn "$INSTALLER" delta_remove)"
eval "$(extract_fn "$INSTALLER" delta_finish)"
eval "$(extract_fn "$INSTALLER" delta_value)"
delta_update() { [ -f "$DELTA_DIR/info" ]; }
DELTA_DIR=$D/delta DELTA_ROOT=$TMP/sd
echo x > "$D/Enter search term....png"; echo ".tmp_update/Enter search term....png" >> "$D/delta/removed.txt"
printf '%s\n' ".tmp_update/x/.." "../outside" >> "$D/delta/removed.txt"
delta_remove
check "a name with dots in it" test ! -e "$D/Enter search term....png"
check "removed, with its empty folders" test ! -e "$D/gone" -a ! -e "$TMP/sd/App/PackageManager/data/App/Old one" -a -d "$TMP/sd/App/PackageManager/data"
check "a package with only empty folders goes" test ! -e "$TMP/sd/App/PackageManager/data/Emu/Gone" -a -d "$TMP/sd/App/PackageManager/data/Emu/Kept/Roms/SYS"
check "a folder with something in it stays, and those outside the system" test -f "$TMP/sd/App/PackageManager/data/Emu/Mine/Roms/added" -a -d "$TMP/sd/Roms/SYS"
check "nothing else" test -f "$D/config/mine" -a -f "$TMP/sd/Roms/game" -a -f "$TMP/outside"
check "Open MainUI tried again, as after the full package" test ! -e "$D/mainui-test/DISABLED"

# updater is the installer's until the end
echo installer > "$D/updater"; echo system > "$D/delta/updater.system"
sysdir_was=$sysdir; sysdir=$D
mkdir -p "$TMP/sd/miyoo/app/.tmp_update/bin" "$D/update.new"
delta_finish
check "nothing left by a power cut" test ! -e "$TMP/sd/miyoo/app/.tmp_update" -a ! -e "$D/update.new"
check "the system's updater at the end" test "$(cat "$D/updater")" = system -a ! -e "$D/delta"
delta_finish; delta_remove
check "the full package: neither does anything" test "$(cat "$D/updater")" = system
sysdir=$sysdir_was
check "updater not in install_core's removal" sh -c "sed -n '/^install_core() {/,/^}/p' '$INSTALLER' | grep -A1 'delta_update || rm -f' | grep -q 'sysdir/updater'"
check "put back before install.sh goes" sh -c "sed -n '/^cleanup() {/,/^}/p' '$INSTALLER' | awk '/delta_finish/ { a = NR } /install.sh/ { b = NR } END { exit !(a && b && a < b) }'"
check "no MENU choice: before detectKey" sh -c "sed -n '/^main() {/,/^}/p' '$INSTALLER' | awk '/if delta_update/ { a = NR } /detectKey 1/ { b = NR } END { exit !(a && b && a < b) }'"

# Asked from the third time
mkdir -p "$D/delta"; : > "$D/delta/info"
eval "$(extract_fn "$INSTALLER" delta_start)"
poweroff() { : > "$TMP/off"; } # never the PC's
asked=0; prompt() { asked=$((asked + 1)); return 0; }
CORE_PACKAGE_FILE=$D/delta/onion.pak; : > "$CORE_PACKAGE_FILE"
RA_PACKAGE_FILE=$TMP/sd/retroarch.pak RA_PACKAGE_VERSION_FILE=$TMP/sd/ra_package_version.txt install_ra=1
echo cut > "$RA_PACKAGE_FILE"; echo 9.9 > "$RA_PACKAGE_VERSION_FILE"
delta_start > /dev/null; rm "$D/delta/tries"
check "a retroarch.pak left by a full package never replaces RetroArch" test "$install_ra" = 0 -a ! -e "$RA_PACKAGE_FILE" -a ! -e "$RA_PACKAGE_VERSION_FILE"
delta_start > /dev/null; delta_start > /dev/null; check "twice without asking" test $asked = 0
delta_start > /dev/null; check "the third asks" test $asked = 1
# What is offered. The answer is always the first, "Try again": the other one
# would turn off the PC the tests run on.
prompt() { shift 3; echo "$*" > "$TMP/ask"; return 0; }
MODEL_MM=283
DEVICE_ID=354; delta_start > /dev/null
check "to turn off too, where it can" test "$(cat "$TMP/ask")" = "Try again Turn off"
DEVICE_ID=283; delta_start > /dev/null
check "the Mini cannot: not offered" test "$(cat "$TMP/ask")" = "Try again"
# Every file installed (the pak goes then): RedOnion can start without the
# step that stops. Answered on the Mini, that has no "Turn off".
rm "$CORE_PACKAGE_FILE"
delta_start > /dev/null
check "all installed: RedOnion can start" test $? = 0 -a "$(cat "$TMP/ask")" = "Try again Start RedOnion"
prompt() { return 1; }
delta_start > /dev/null
check "chosen: the installation is not run again" test $? = 1
prompt() { return 255; }
delta_start > /dev/null
check "no answer: tried again" test $? = 0
prompt() { shift 3; echo "$*" > "$TMP/ask"; return 0; }
DEVICE_ID=354; delta_start > /dev/null
check "and to turn off, where it can" test "$(cat "$TMP/ask")" = "Try again Start RedOnion Turn off"
check "then the installer goes and the system's updater is back" sh -c "sed -n '/^main() {/,/^}/p' '$INSTALLER' | tr -d ' \n' | grep -qF 'if!delta_start;thenrm-f\$sysdir/.updateAvailablecleanupreturnfi'"
check "never turned off without being asked to" test ! -e "$TMP/off"
unset MODEL_MM DEVICE_ID CORE_PACKAGE_FILE
unset -f poweroff
unset -f run_installation delta_remove delta_finish delta_value delta_update delta_start prompt
unset DELTA_DIR DELTA_ROOT RA_PACKAGE_FILE RA_PACKAGE_VERSION_FILE install_ra
end

begin installer_files_are_on_the_card_before_the_package_goes
mkdir -p "$TMP/sd/RetroArch"
for f in install_core:CORE_PACKAGE_FILE install_retroarch:RA_PACKAGE_FILE; do
    (
        eval "$(extract_fn "$INSTALLER" ${f%:*} | sed "s#/mnt/SDCARD#$TMP/sd#g")"
        sysdir=$TMP/sd CORE_PACKAGE_FILE=$TMP/sd/core RA_PACKAGE_FILE=$TMP/sd/ra RA_PACKAGE_VERSION_FILE=$TMP/sd/rav
        : > "$CORE_PACKAGE_FILE"; : > "$RA_PACKAGE_FILE"
        delta_update() { return 1; }
        delta_remove() { :; }; apps_choices_save() { :; }; apps_choices_restore() { :; }; maybe_remove_retroarch() { :; }
        unzip_progress() { echo extracted >> "$TMP/${f%:*}"; }
        sync() { echo sync >> "$TMP/${f%:*}"; }
        rm() { case "$*" in *"$TMP/sd/core"* | *"$TMP/sd/ra") echo gone >> "$TMP/${f%:*}" ;; esac; }
        ${f%:*} msg > /dev/null
    )
    check "${f%:*}" test "$(tr '\n' ' ' < "$TMP/${f%:*}")" = "extracted sync gone "
done
end

begin make_delta_holds_only_the_changed_files
if command -v 7z > /dev/null 2>&1 && command -v python3 > /dev/null 2>&1; then
    MD="$ROOT/tools/delta/make_delta.py"
    rel() { # folder version ra_version
        _p="$TMP/$1"; _i="$_p/zip/miyoo/app/.tmp_update"
        mkdir -p "$_p/core/.tmp_update/bin" "$_p/core/.tmp_update/lib" "$_p/core/.tmp_update/onionVersion" "$_p/core/.tmp_update/config" \
            "$_p/core/App/PackageManager/data/App/P" "$_p/core/Themes/T/icons" "$_p/ra/RetroArch/.retroarch" "$_i/bin" "$_p/zip/RetroArch" "$_p/zip/.tmp_update" "$_p/zip/Themes"
        echo "v$2" > "$_p/core/.tmp_update/onionVersion/version.txt"
        for _f in updater runtime.sh bin/same bin/bftpdutmp bin/7z lib/l.so; do echo "$_f" > "$_p/core/.tmp_update/$_f"; done
        echo "$1" > "$_p/core/.tmp_update/bin/diff"
        echo red > "$_p/core/Themes/T/icons/.accent"; echo i > "$_p/core/Themes/T/icons/same.png"
        echo "$3" > "$_p/ra/RetroArch/onion_ra_version.txt"
        echo "$1" > "$_p/ra/RetroArch/retroarch"; echo "$1" > "$_p/ra/RetroArch/.retroarch/retroarch.cfg"
        cp "$INSTALLER" "$_i/install.sh"; echo inst > "$_i/updater"; echo inst7z > "$_i/bin/7z"; echo "ui $1" > "$_i/bin/installUI"
        echo trigger > "$_p/zip/miyoo/app/MainUI"; echo stub > "$_p/zip/.tmp_update/updater"; echo "stub $1" > "$_p/zip/.tmp_update/runtime.sh"
        echo t > "$_p/zip/Themes/same.zip"
    }
    pack() { # folder
        (cd "$TMP/$1/core" && 7z a "$TMP/$1/zip/miyoo/app/.tmp_update/onion.pak" . > /dev/null)
        (cd "$TMP/$1/ra" && 7z a "$TMP/$1/zip/RetroArch/retroarch.pak" . > /dev/null)
        (cd "$TMP/$1/zip" && 7z a -tzip "$TMP/$1.zip" . > /dev/null)
    }
    made() { # old new: the package made, extracted in $TMP/d (its onion.pak in $TMP/dc)
        rm -rf "$TMP/out" "$TMP/d" "$TMP/dc"
        python3 -I "$MD" "$TMP/$1.zip" "$TMP/$2.zip" "$TMP/out" > "$TMP/made.log" 2>&1 || return 1
        7z x -o"$TMP/d" "$TMP"/out/*.zip > /dev/null && 7z x -o"$TMP/dc" "$TMP/d/miyoo/app/.tmp_update/delta/onion.pak" > /dev/null
    }
    rel a 1.0-20260101 1.22; rel b 1.1-20260202 1.22; rel c 1.2-20260303 1.23
    echo x > "$TMP/a/core/.tmp_update/bin/Removed"; echo x > "$TMP/a/core/.tmp_update/bin/Case"; echo x > "$TMP/b/core/.tmp_update/bin/case"
    echo x > "$TMP/a/core/App/PackageManager/data/App/P/gone"; echo x > "$TMP/a/core/.tmp_update/config/gone"
    echo n > "$TMP/b/core/Themes/T/icons/new.png"; echo n > "$TMP/b/zip/Themes/new.zip"
    mkdir -p "$TMP/a/core/App/PackageManager/data/Emu/Gone/Roms/S" "$TMP/a/core/App/PackageManager/data/Emu/Kept/Roms/S" "$TMP/a/core/.tmp_update/config/dir" \
        "$TMP/a/core/Mine/Dir" "$TMP/b/core/App/PackageManager/data/Emu/kept/Roms/S" "$TMP/b/core/App/PackageManager/data/Emu/New/Roms/N" "$TMP/b/zip/Roms/NEW" "$TMP/c/ra/RetroArch/empty"
    for _r in a b c; do pack $_r; done
    made a b; check "made" test $? = 0
    check "its name is not taken by the old updaters" test -f "$TMP/out/RedOnion-update-1.0-20260101-to-1.1-20260202.zip"
    check "the changed system files, and those the installer replaces" test "$(cd "$TMP/dc" && find . -type f | LC_ALL=C sort | tr '\n' ' ')" = \
        "./.tmp_update/bin/7z ./.tmp_update/bin/case ./.tmp_update/bin/diff ./.tmp_update/onionVersion/version.txt ./.tmp_update/runtime.sh ./Themes/T/icons/.accent ./Themes/T/icons/new.png "
    I="$TMP/d/miyoo/app/.tmp_update"
    check "the system's updater apart" test "$(cat "$I/updater" "$I/delta/updater.system" | tr '\n' ' ')" = "inst updater "
    check "only the new loose files, no boot stubs" test "$(ls -A "$TMP/d" "$TMP/d/Themes" | tr '\n' ' ')" = "$TMP/d: Roms Themes miyoo  $TMP/d/Themes: new.zip "
    check "a new empty folder, of the system and loose" test -d "$TMP/dc/App/PackageManager/data/Emu/New/Roms/N" -a -d "$TMP/d/Roms/NEW"
    check "removed: not the settings, nor a name that changed case" test "$(grep -v '/$' "$I/delta/removed.txt" | tr '\n' ' ')" = ".tmp_update/bin/Removed App/PackageManager/data/App/P/gone "
    P=App/PackageManager/data/Emu/Gone
    check "then the folders, the inner first" test "$(grep '/$' "$I/delta/removed.txt" | tr '\n' ' ')" = "$P/Roms/S/ $P/Roms/ $P/ "
    check "checked on the card: the programs not in it, but the record of the FTP logins" test "$(cut -c35- "$I/delta/md5.txt" | tr '\n' ' ')" = ".tmp_update/bin/same "
    check "and the libraries" test "$(cat "$I/delta/sizes.txt")" = "9 .tmp_update/lib/l.so"
    check "every file of the installer in its list" test "$(cut -c35- "$I/delta/installer.md5" | tr '\n' ' ')" = \
        "bin/7z bin/installUI delta/md5.txt delta/onion.pak delta/removed.txt delta/sizes.txt delta/updater.system install.sh updater "
    check "the two builds" test "$(sed -n 's/^build=//p' "$I/delta/info")" = "$(echo ui a | md5sum | cut -d ' ' -f 1) $(echo ui b | md5sum | cut -d ' ' -f 1)"
    check "which is right" sh -c "cd '$I' && md5sum -c delta/installer.md5 > /dev/null 2>&1"
    check "and is known by info" test "$(sed -n 's/^installer=//p' "$I/delta/info")" = "$(md5sum < "$I/delta/installer.md5" | cut -d ' ' -f 1)"
    check "never where the full package's is" test ! -e "$I/onion.pak"
    made b c
    check "RetroArch when its version changes, never its settings" test "$(cd "$TMP/dc/RetroArch" && find . -type f | LC_ALL=C sort | tr '\n' ' ')" = "./onion_ra_version.txt ./retroarch "
    check "and its new empty folders" test -d "$TMP/dc/RetroArch/empty"
    check "the version before in info" test "$(sed -n 's/^ra=//p' "$I/delta/info")" = 1.22
    made a a; check "the same version twice: refused" test $? != 0
    echo old > "$TMP/c/zip/miyoo/app/.tmp_update/install.sh"; rm "$TMP/c.zip"; pack c
    made b c; check "a new release whose installer cannot: refused" test $? != 0
    check "nothing left behind" test -z "$(ls -A "$TMP/out")"
    unset -f rel pack made
else
    skip "the package with the changed files only (no 7z or python3)"
fi
end

begin cores_have_systemid
# The GameSwitcher sends RetroArch GET_STATUS, answered with the core's
# systemid: a core whose .info had none crashed RetroArch with error 139 (#283).
cores="${ROOT:-$(cd "$(dirname "$0")/.." && pwd)}/static/build/RetroArch/.retroarch/cores"
missing=""
for so in "$cores"/*_libretro.so; do
    grep -q '^systemid = "..*"' "${so%.so}.info" 2> /dev/null || missing="$missing ${so##*/}"
done
check "every core shipped has a systemid${missing:+:$missing}" test -z "$missing"
end

begin migration_renames_the_old_ota_app_label
# A package update keeps the label already installed: "Onion OTA update"
# stayed in Apps on installs from before the rename. Only that is changed.
MIG25="$ROOT/static/build/.tmp_update/script/migration/00025_ota_app_redonion_label.sh"
printf '{\n\t"label": "Onion OTA update",\n\t"launch": "launch.sh"\n}\n' > "$TMP/old.json"
OTA_APP_CONFIG="$TMP/old.json" sh "$MIG25"
check "old default renamed" grep -q '"label": "RedOnion OTA update"' "$TMP/old.json"
check "the rest kept" grep -q '"launch": "launch.sh"' "$TMP/old.json"
printf '{\n\t"label": "My updater",\n\t"launch": "launch.sh"\n}\n' > "$TMP/mine.json"
OTA_APP_CONFIG="$TMP/mine.json" sh "$MIG25"
check "a name the user chose is kept" grep -q '"label": "My updater"' "$TMP/mine.json"
OTA_APP_CONFIG="$TMP/none.json" sh "$MIG25"; rc=$?
check "no app: nothing to do" test $rc -eq 0 -a ! -e "$TMP/none.json"
end

begin migration_app_labels_from_the_ui_review
# A package update keeps the label already installed: the new names from
# the UI review reach the old defaults only, a name the user gave stays.
MIG30="$ROOT/static/build/.tmp_update/script/migration/00030_app_labels.sh"
printf '{\n\t"label": "RedOnion OTA update",\n\t"launch": "launch.sh"\n}\n' > "$TMP/ota.json"
printf '{\n\t"label":"Display Calibration",\n\t"launch": "launch.sh"\n}\n' > "$TMP/suite.json"
OTA_APP_CONFIG="$TMP/ota.json" SUITE_APP_CONFIG="$TMP/suite.json" sh "$MIG30"
check "OTA: title case" grep -q '"label": "RedOnion OTA Update"' "$TMP/ota.json"
check "Display Calibration: 240p Test Suite" grep -q '"label": "240p Test Suite"' "$TMP/suite.json"
check "the rest kept" grep -q '"launch": "launch.sh"' "$TMP/suite.json"
printf '{\n\t"label": "My updater"\n}\n' > "$TMP/mine.json"
OTA_APP_CONFIG="$TMP/mine.json" SUITE_APP_CONFIG="$TMP/none.json" sh "$MIG30"; rc=$?
check "a name the user chose is kept, no app is nothing to do" test $rc -eq 0 -a ! -e "$TMP/none.json" -a "$(grep -c 'My updater' "$TMP/mine.json")" = 1
check "the packages ship the new names" sh -c "grep -q '\"RedOnion OTA Update\"' '$ROOT/static/packages/App/RedOnion OTA update/App/OtaUpdate/config.json' && grep -q '\"240p Test Suite\"' '$ROOT/static/packages/App/240p Test Suite (Screen test patterns)/App/240pSuite/config.json'"
end

begin migration_adds_core_systemid
mig="${ROOT:-$(cd "$(dirname "$0")/.." && pwd)}/static/build/.tmp_update/script/migration/00024_core_info_systemid.sh"
mkdir -p "$TMP/cores"
printf 'corename = "GW"\nsystemname = "Handheld Electronic"' > "$TMP/cores/gw_libretro.info"
printf 'systemid = "game_boy_advance"\n' > "$TMP/cores/gpsp_libretro.info"
touch "$TMP/cores/core_info.cache"
CORES_DIR="$TMP/cores" sh "$mig"
CORES_DIR="$TMP/cores" sh "$mig"
check "gw gets a systemid" has_line "$TMP/cores/gw_libretro.info" 'systemid = "handheld_electronic"'
check "added once" test "$(grep -c systemid "$TMP/cores/gw_libretro.info")" = 1
check "the last line stays intact" has_line "$TMP/cores/gw_libretro.info" 'systemname = "Handheld Electronic"'
check "a core with a systemid is left alone" test "$(cat "$TMP/cores/gpsp_libretro.info")" = 'systemid = "game_boy_advance"'
check "the core info cache is removed" test ! -e "$TMP/cores/core_info.cache"
end

begin installer_version_ignores_files
# Like get_version in ota_update.sh (#297): unquoted, [:alpha:] matched a file
# named a, l, p, h or : in the current directory and v4.4.0 read as 0004000000.
eval "$(extract_fn "$INSTALLER" version)"
mkdir -p "$TMP/glob" && touch "$TMP/glob/a"
check "letters dropped with a file named a in the directory" test "$(cd "$TMP/glob" && version v4.4.0)" = 4004000000
unset -f version
end

begin migration_saved_games_overwrite_default
mig="$ROOT/static/build/.tmp_update/script/migration/00028_saved_games_overwrite_default.sh"
GM="$TMP/cfg/game-menu.json"
run_mig() { GAME_MENU_CONFIG="$GM" JQ=jq sh "$mig"; }
rm -rf "$TMP/cfg"
run_mig
check "no game-menu.json: created with overwrite" test "$(jq -r .saved_games.resume_mode "$GM")" = overwrite
printf '{\n\t"games":\t{\n\t\t"reset":\tfalse\n\t},\n\t"saved_games":\t{\n\t\t"layout":\t"overlay"\n\t}\n}\n' > "$GM"
run_mig
check "other keys kept, overwrite added" test "$(jq -c . "$GM")" = '{"games":{"reset":false},"saved_games":{"layout":"overlay","resume_mode":"overwrite"}}'
check "written with tabs, as cJSON does" grep -q '^	"games":' "$GM"
echo '{"saved_games": {"resume_mode": "swap"}}' > "$GM"
run_mig
check "a choice already there stays (swap)" test "$(jq -r .saved_games.resume_mode "$GM")" = swap
echo '{"saved_games": {"resume_mode": "backup"}}' > "$GM"
run_mig
check "a choice already there stays (backup)" test "$(jq -r .saved_games.resume_mode "$GM")" = backup
echo '{"roms": {"reset": false}}' > "$GM"
run_mig
check "no saved_games section: added" test "$(jq -c .saved_games "$GM")" = '{"resume_mode":"overwrite"}'
printf '{\n// mine\n"saved_games": {}\n}\n' > "$GM"
run_mig
check "a file with comments is left alone" grep -q '// mine' "$GM"
echo '{"saved_games": 5}' > "$GM"
run_mig
check "a saved_games that is not an object is left alone" test "$(cat "$GM")" = '{"saved_games": 5}'
check "no temporary file left" test ! -e "$GM.tmp"
# Both writes are synced before the rename (power cuts): a sync stub notes
# whether the new file is ready beside the old content (or no file yet)
mkdir -p "$TMP/syncbin"
printf '#!/bin/sh\n[ -s "%s.tmp" ] && { [ ! -e "%s" ] || ! grep -q overwrite "%s"; } && echo before >> "%s"\n' \
    "$GM" "$GM" "$GM" "$TMP/synced" > "$TMP/syncbin/sync"
chmod +x "$TMP/syncbin/sync"
rm -f "$GM" "$TMP/synced"
PATH="$TMP/syncbin:$PATH" run_mig
check "new file: synced while it waits beside" grep -q before "$TMP/synced"
check "then in place" test "$(jq -r .saved_games.resume_mode "$GM")" = overwrite
echo '{"roms": {"reset": false}}' > "$GM"; rm -f "$TMP/synced"
PATH="$TMP/syncbin:$PATH" run_mig
check "key added: synced while it waits beside" grep -q before "$TMP/synced"
check "then in place, no temporary file left" sh -c '[ "$(jq -r .saved_games.resume_mode "$1")" = overwrite ] && [ ! -e "$1.tmp" ]' _ "$GM"
end
# ---- review fixes: MainUI crash loop ----

eval "$(extract_fn "$RUNTIME" read_file_to)"
eval "$(extract_fn "$RUNTIME" mainui_check_crash_loop)"

mainui_env() {
    sysdir="$TMP/sys"
    MAINUI_HANDOFF_DIR="$TMP/tmp"
    MAINUI_CRASH_COUNT="$TMP/tmp/mainui_quick_exits"
    MAINUI_START_STAMP="$TMP/tmp/mainui_started"
    MAINUI_CRASH_LIMIT=3
    MAINUI_QUICK_CS=300
    DEVICE_ID=354
    mainui_mode=clean
    mkdir -p "$sysdir/mainui-test/stock" "$MAINUI_HANDOFF_DIR"
    printf '#!/bin/sh\n' > "$sysdir/mainui-test/stock/MainUI-354-clean"
    chmod +x "$sysdir/mainui-test/stock/MainUI-354-clean"
    panel_calls=0
}
command -v log > /dev/null 2>&1 || log() { :; }
sync() { :; }
sleep() { :; }
infoPanel() { panel_calls=$((panel_calls + 1)); }

begin mainui_crash_loop_falls_back
mainui_env
mainui_check_crash_loop 50
mainui_check_crash_loop 80
check "two quick exits: still Open MainUI" test ! -e "$sysdir/mainui-test/DISABLED"
check "counted" test "$(cat "$MAINUI_CRASH_COUNT")" = 2
mainui_check_crash_loop 10
check "the third: the stock MainUI" test -e "$sysdir/mainui-test/DISABLED"
check "the user is told once" test $panel_calls -eq 1
check "the count is cleared" test ! -e "$MAINUI_CRASH_COUNT"
end

begin mainui_crash_loop_long_session_resets
mainui_env
mainui_check_crash_loop 50
mainui_check_crash_loop 50
mainui_check_crash_loop 5000
mainui_check_crash_loop 50
mainui_check_crash_loop 50
check "a session that lasted starts the count over" test ! -e "$sysdir/mainui-test/DISABLED"
check "no message" test $panel_calls -eq 0
end

begin mainui_crash_loop_requested_exits_not_counted
mainui_env
for f in "$sysdir/cmd_to_run.sh" "$MAINUI_HANDOFF_DIR/cmd_to_run.sh" \
    "$sysdir/.runGameSwitcher" "$MAINUI_HANDOFF_DIR/.offOrder"; do
    touch "$f"
    mainui_check_crash_loop 10
    mainui_check_crash_loop 10
    mainui_check_crash_loop 10
    rm -f "$f"
done
check "exits asked for (game, app, GameSwitcher, shutdown) are not crashes" \
    test ! -e "$sysdir/mainui-test/DISABLED"
check "and leave no count" test ! -e "$MAINUI_CRASH_COUNT"
end

begin runtime_numbers_with_a_leading_zero
# Counters and settings read from files go into $(( )), where 08 or 09 is a
# syntax error that ends runtime.sh (updater then reboots) and 010 is 8.
# Each is run in a subshell: "goes on" is printed only if it was not ended.
eval "$(extract_fn "$RUNTIME" read_file_to)"
(
    eval "$(extract_fn "$RUNTIME" mainui_check_crash_loop)"
    sysdir=$TMP/sys MAINUI_HANDOFF_DIR=$TMP/tmp MAINUI_CRASH_COUNT=$TMP/tmp/mainui_quick_exits
    MAINUI_START_STAMP=$TMP/tmp/mainui_started MAINUI_CRASH_LIMIT=3 MAINUI_QUICK_CS=300
    DEVICE_ID=354 mainui_mode=clean
    mkdir -p "$sysdir/mainui-test/stock" "$MAINUI_HANDOFF_DIR"
    printf '#!/bin/sh\n' > "$sysdir/mainui-test/stock/MainUI-354-clean"
    chmod +x "$sysdir/mainui-test/stock/MainUI-354-clean"
    log() { :; }; sync() { :; }; sleep() { :; }; infoPanel() { :; }
    echo 08 > "$MAINUI_CRASH_COUNT"
    (mainui_check_crash_loop 10; echo goes on) 2> /dev/null > "$TMP/mc_out"
)
check "MainUI quick exits 08: counted as 9, the stock MainUI" sh -c '[ "$(cat "$1")" = "goes on" ] && [ -e "$2" ]' _ \
    "$TMP/mc_out" "$TMP/sys/mainui-test/DISABLED"
(
    eval "$(extract_fn "$RUNTIME" kids_mode_check_crash_loop)"
    kids_mode_armed() { return 0; }
    kids_mode_cleanup_if_disarmed() { :; }
    log() { :; }; sync() { :; }; infoPanel() { :; }
    KIDS_CRASH_COUNT=$TMP/kids_quick_exits KIDS_CRASH_LIMIT=20 KIDS_QUICK_CS=300 KIDS_MODE_FLAG=$TMP/kidmode
    echo 010 > "$KIDS_CRASH_COUNT"
    (kids_mode_check_crash_loop 10; echo goes on) 2> /dev/null > "$TMP/kids_out"
    echo "$(cat "$TMP/kids_out") $(cat "$KIDS_CRASH_COUNT")" > "$TMP/kids_res"
)
check "Kids Mode quick exits 010: 11, not 9" test "$(cat "$TMP/kids_res")" = "goes on 11"
(
    eval "$(extract_fn "$RUNTIME" boot_trace_start)"
    boot_trace() { :; }
    mkdir -p "$TMP/logs"
    echo 09 > "$TMP/logs/boot_count"
    (boot_trace_start "$TMP/logs"; echo goes on) 2> /dev/null > "$TMP/bt_out"
)
check "boot count 09: the next is 10" test "$(cat "$TMP/bt_out") $(cat "$TMP/logs/boot_count")" = "goes on 10"
(
    eval "$(extract_fn "$RUNTIME" low_battery_shutdown_due | sed "s#/tmp/percBat#$TMP/percBat#g")"
    DEVICE_ID=354 MODEL_MM=283 HAS_AXP=0
    mkdir -p "$TMP/bat/config/battery"
    sysdir=$TMP/bat
    echo 9 > "$TMP/percBat"
    echo 08 > "$TMP/bat/config/battery/exitAt"
    (low_battery_shutdown_due && echo due; echo goes on) 2> /dev/null | tr '\n' ' ' > "$TMP/lb_out"
)
check "low battery exit at 08, battery 9: still due" test "$(cat "$TMP/lb_out")" = "due goes on "
(
    eval "$(extract_fn "$RUNTIME" restore_display_colours)"
    MI_DISP_NODE=$TMP/mi_disp0
    : > "$MI_DISP_NODE"
    DEVICE_ID=285 MODEL_MM=283
    log() { :; }
    sysjson_get() { case "$1" in lumination) echo 08 ;; hue) echo 09 ;; saturation) echo 010 ;; contrast) echo 0 ;; esac; }
    (restore_display_colours; echo goes on) 2> /dev/null > "$TMP/csc_out"
)
check "display colours 08, 09, 010: as 8, 9, 10" test "$(cat "$TMP/mi_disp0") $(cat "$TMP/csc_out")" = "csc 0 3 30 45 43 50 0 0 goes on"
end

begin guest_mode_load_time_with_a_leading_zero
# Guest Mode's loadTime.sh, as runtime.sh's update_time: a leading 0 in
# addHours or currentTime.txt was octal in $(( )), 08 a syntax error that
# ended the script before the time was set.
GUEST_LOAD="$ROOT/static/packages/App/Guest Mode/App/Guest_Mode/loadTime.sh"
gl_run() { # currentTime.txt, addHours -> the time set
    rm -rf "$TMP/gl"; mkdir -p "$TMP/gl/Saves/CurrentProfile/saves" "$TMP/gl/.tmp_update/config/startup"
    printf '%b' "$1" > "$TMP/gl/Saves/CurrentProfile/saves/currentTime.txt"
    printf '%b' "$2" > "$TMP/gl/.tmp_update/config/startup/addHours"
    { echo 'date() { echo "$*"; }'; sed "s#/mnt/SDCARD#$TMP/gl#g" "$GUEST_LOAD"; } | sh 2> /dev/null
}
check "valid: time + hours" test "$(gl_run '1000\n' '2\n')" = "+%s -s @8200"
check "addHours 08: 8 hours" test "$(gl_run '1000\n' '08\n')" = "+%s -s @29800"
check "addHours -08" test "$(gl_run '100000\n' '-08\n')" = "+%s -s @71200"
check "currentTime.txt 0900: 900" test "$(gl_run '0900\n' '0\n')" = "+%s -s @900"
unset -f gl_run
end

begin recent_lists_kept_when_the_merge_fails
# check_hide_recents merges Recents into its hidden copy (or back) through a
# temporary file. The list it came from was removed even when head's write
# or the rename failed (a full or read-only card): the recent games lost.
eval "$(extract_fn "$RUNTIME" check_hide_recents)"
hr_env() { # .showRecents: on or off
    rm -rf "$TMP/hr"; mkdir -p "$TMP/hr/config"
    sysdir=$TMP/hr
    recentlist=$TMP/hr/recentlist.json recentlist_hidden=$TMP/hr/recentlist-hidden.json
    recentlist_temp=$TMP/hr/recentlist-temp.json
    [ "$1" = on ] && touch "$sysdir/config/.showRecents"
    printf 'A\nB\n' > "$recentlist"
    printf 'C\n' > "$recentlist_hidden"
}
hr_lists() { echo "$(cat "$recentlist" 2> /dev/null | tr '\n' ' ')| $(cat "$recentlist_hidden" 2> /dev/null | tr '\n' ' ')| $([ -e "$recentlist_temp" ] && echo temp left)"; }
sync() { echo . >> "$TMP/syncs"; }
hr_env off; check_hide_recents
check "synced before the rename and after" test "$(wc -l < "$TMP/syncs")" -eq 2
rm -f "$TMP/syncs"; hr_env off; check_hide_recents sync_follows
check "the caller syncs next: once, before the rename" test "$(wc -l < "$TMP/syncs")" -eq 1
check "hidden: merged into the hidden list, Recents gone" test "$(hr_lists)" = "| A B C | "
hr_env on; check_hide_recents
check "shown: merged back, the hidden list gone" test "$(hr_lists)" = "A B C | | "
hr_env off; seq 1 300 > "$recentlist"; check_hide_recents
check "at most 200 lines" test "$(wc -l < "$recentlist_hidden")" -eq 200
hr_env off; (mv() { return 1; }; check_hide_recents)
check "hidden, the rename refused: both lists kept, no temporary left" test "$(hr_lists)" = "A B | C | "
hr_env on; (mv() { return 1; }; check_hide_recents)
check "shown, the rename refused: both lists kept" test "$(hr_lists)" = "A B | C | "
hr_env off; (head() { command head "$@" > /dev/null; return 1; }; check_hide_recents)
check "hidden, the write failed (full card): both lists kept" test "$(hr_lists)" = "A B | C | "
hr_env on; (head() { command head "$@" > /dev/null; return 1; }; check_hide_recents)
check "shown, the write failed: both lists kept" test "$(hr_lists)" = "A B | C | "
unset -f hr_env hr_lists sync
end

begin recent_lists_merged_without_repeated_games
# A game started again added a second line to the hidden Recents: many starts
# of one game pushed the others past the 200th line.
eval "$(extract_fn "$RUNTIME" check_hide_recents | sed "s#/tmp/launch_alt#$TMP/hu/launch_alt#g")"
hu_line() { printf '{"label":"%s","launch":"/mnt/SDCARD/Emu/%s/launch.sh","rompath":"/mnt/SDCARD/Roms/%s.gba","type":5}\n' "$1" "${2:-GBA}" "$1"; }
hu_env() {
    rm -rf "$TMP/hu"; mkdir -p "$TMP/hu/config"
    sysdir=$TMP/hu
    recentlist=$TMP/hu/recentlist.json recentlist_hidden=$TMP/hu/recentlist-hidden.json
    recentlist_temp=$TMP/hu/recentlist-temp.json
    { hu_line A; hu_line B; hu_line 'C & D (U) [!]'; } > "$recentlist_hidden"
}
hu_labels() { sed 's/^{"label": *"\([^"]*\)".*/\1/' "$recentlist_hidden" | tr '\n' '|'; }
sync() { :; }
hu_env; hu_line B > "$recentlist"; check_hide_recents
check "a game started again: first, and once" test "$(hu_labels)" = "B|A|C & D (U) [!]|"
hu_env; hu_line 'C & D (U) [!]' > "$recentlist"; check_hide_recents
check "a name with signs too" test "$(hu_labels)" = "C & D (U) [!]|A|B|"
hu_env; hu_line E > "$recentlist"; check_hide_recents
check "a new game: first, the others stay" test "$(hu_labels)" = "E|A|B|C & D (U) [!]|"
hu_env; hu_line B MGBA > "$recentlist"; check_hide_recents
check "the same ROM in another emulator is another entry" test "$(hu_labels)" = "B|A|B|C & D (U) [!]|"
hu_env; printf '{"label": "B", "launch": "/mnt/SDCARD/Emu/GBA/launch.sh", "rompath": "/mnt/SDCARD/Roms/B.gba"}\n' > "$recentlist"; check_hide_recents
check "written with spaces: the same game" test "$(hu_labels)" = "B|A|C & D (U) [!]|"
hu_env; { hu_line A; echo '{"label":"x"}'; echo '{"label":"x"}'; } > "$recentlist"; check_hide_recents
check "lines without a ROM are left alone" test "$(hu_labels)" = "A|x|x|B|C & D (U) [!]|"
hu_env; i=0; while [ $i -lt 210 ]; do hu_line A > "$recentlist"; check_hide_recents; i=$((i + 1)); done
check "one game started 210 times: the others are still there" test "$(hu_labels)" = "A|B|C & D (U) [!]|"
# Y, then back: Game List Options removes the first line
hu_env; cp "$recentlist_hidden" "$TMP/hu/before"; hu_line B > "$recentlist"; : > "$TMP/hu/launch_alt"; check_hide_recents
sed '1d' "$recentlist_hidden" > "$TMP/hu/after"
check "Y on a recent game, then back: it stays in Recents" cmp -s "$TMP/hu/before" "$TMP/hu/after"
rm -f "$TMP/hu/launch_alt"; hu_line A > "$recentlist"; { hu_line B; cat "$TMP/hu/before"; } > "$recentlist_hidden"; check_hide_recents
check "Y, then the game: once from the next start on" test "$(hu_labels)" = "A|B|C & D (U) [!]|"
unset -f hu_line hu_env hu_labels sync
end

begin mainui_crash_loop_stock_crashing_too
mainui_env
: > "$sysdir/mainui-test/DISABLED"
mainui_check_crash_loop 10
mainui_check_crash_loop 10
mainui_check_crash_loop 10
rc=$?
check "the stock MainUI crashing too: reported" test $rc -ne 0
check "no second message" test $panel_calls -eq 0
end

begin mainui_crash_loop_without_stock_binary
mainui_env
rm -f "$sysdir/mainui-test/stock/MainUI-354-clean"
mainui_check_crash_loop 10
mainui_check_crash_loop 10
mainui_check_crash_loop 10
check "nothing to fall back to: Open MainUI stays" test ! -e "$sysdir/mainui-test/DISABLED"
end

begin mainui_crash_loop_unknown_run_time
mainui_env
mainui_check_crash_loop ""
mainui_check_crash_loop ""
mainui_check_crash_loop ""
check "no run time measured: not taken for a crash" test ! -e "$sysdir/mainui-test/DISABLED"
end

# Open MainUI ending to start again (language change): it leaves
# mainui-return.json, written during that session, and no command.
begin mainui_crash_loop_own_restart_not_counted
mainui_env
for i in 1 2 3; do
    touch -t 202001010000 "$MAINUI_START_STAMP"
    : > "$MAINUI_HANDOFF_DIR/mainui-return.json"
    mainui_check_crash_loop 10
    rm -f "$MAINUI_HANDOFF_DIR/mainui-return.json"
done
check "Open MainUI starting itself again is not a crash" test ! -e "$sysdir/mainui-test/DISABLED"
check "and leaves no count" test ! -e "$MAINUI_CRASH_COUNT"
end

# A return file older than this start: MainUI ended before it took it.
begin mainui_crash_loop_stale_return_file_counted
mainui_env
: > "$MAINUI_HANDOFF_DIR/mainui-return.json"
touch -t 202001010000 "$MAINUI_HANDOFF_DIR/mainui-return.json"
for i in 1 2 3; do
    : > "$MAINUI_START_STAMP"
    mainui_check_crash_loop 10
done
check "a return file left from before does not hide a crash loop" test -e "$sysdir/mainui-test/DISABLED"
end

# ---- Kids Mode's loop coming back at once while on ----
# Its script damaged or kidmode.json unreadable: runtime.sh started it again
# at once, forever, with no launcher (no PIN gesture) and the same at every
# boot. Three quick returns in a row turn it off, as MainUI's brake does.
eval "$(extract_fn "$RUNTIME" kids_mode_check_crash_loop)"
kids_env() {
    mainui_env
    KIDS_MODE_FLAG="$TMP/sd/.kidmode"
    KIDS_CRASH_COUNT="$TMP/tmp/kidsmode_quick_exits"
    KIDS_CRASH_LIMIT=3
    KIDS_QUICK_CS=300
    mkdir -p "$TMP/sd"
    touch "$KIDS_MODE_FLAG"
    cleanups=0
}
kids_mode_armed() { [ -f "$KIDS_MODE_FLAG" ]; }
kids_mode_cleanup_if_disarmed() { cleanups=$((cleanups + 1)); }

begin kids_mode_crash_loop_turns_it_off
kids_env
kids_mode_check_crash_loop 5
kids_mode_check_crash_loop 8
check "two quick returns: still on" test -f "$KIDS_MODE_FLAG"
check "counted" test "$(cat "$KIDS_CRASH_COUNT")" = 2
kids_mode_check_crash_loop 3
check "the third: Kids Mode turned off (MainUI next)" test ! -e "$KIDS_MODE_FLAG"
check "what it locked put back" test $cleanups -eq 1
check "the user is told once" test $panel_calls -eq 1
check "the count is cleared" test ! -e "$KIDS_CRASH_COUNT"
end

begin kids_mode_crash_loop_normal_returns_not_counted
kids_env
for f in "$sysdir/cmd_to_run.sh" "$MAINUI_HANDOFF_DIR/cmd_to_run.sh" "$MAINUI_HANDOFF_DIR/.offOrder"; do
    touch "$f"
    kids_mode_check_crash_loop 10
    kids_mode_check_crash_loop 10
    kids_mode_check_crash_loop 10
    rm -f "$f"
done
check "a game to run or a shutdown is not a crash" test -f "$KIDS_MODE_FLAG"
kids_mode_check_crash_loop 10
kids_mode_check_crash_loop 10
kids_mode_check_crash_loop 6000
kids_mode_check_crash_loop 10
kids_mode_check_crash_loop 10
check "a session that lasted starts the count over" test -f "$KIDS_MODE_FLAG"
rm -f "$KIDS_MODE_FLAG"
kids_mode_check_crash_loop 10
kids_mode_check_crash_loop 10
kids_mode_check_crash_loop 10
check "turned off by the parent: nothing counted, no message" sh -c "test ! -e '$KIDS_CRASH_COUNT' && test $panel_calls -eq 0"
end
unset -f kids_env kids_mode_armed kids_mode_cleanup_if_disarmed

unset -f sync sleep infoPanel


begin migration_game_info_auto_scroll_default
mig="$ROOT/static/build/.tmp_update/script/migration/00029_game_info_auto_scroll_default.sh"
GI="$TMP/cfg/.gameInfoAutoScroll"
run_mig() { GAME_INFO_SCROLL_CONFIG="$GI" sh "$mig"; }
rm -rf "$TMP/cfg"
run_mig
check "no file (Off, or never set): on at 2000 ms, 20 px/s" test "$(cat "$GI")" = "2000,20"
echo "500,75" > "$GI"
run_mig
check "the user's delay and speed stay" test "$(cat "$GI")" = "500,75"
: > "$GI"
run_mig
check "an empty file (Open MainUI's defaults) stays" test ! -s "$GI"
check "not in configs.pak's files: an update would add it back after Off" test ! -e "$ROOT/static/configs/.tmp_update/config/.gameInfoAutoScroll"
check "the format Tweaks writes and reads (delay,speed)" grep -q 'gamelists_write_pair(GAMELISTS_INFO_SCROLL_PATH' "$ROOT/src/tweaks/game_lists_core.h"
check "the next migration number" test "$(ls "$ROOT/static/build/.tmp_update/script/migration/" | grep -c '^00029_')" -eq 1
rm -rf "$TMP/cfg"
end

# ---- Backup app (App/Backup/launch.sh) ----
#
# The functions are loaded from the app itself (BACKUP_NO_MAIN skips its
# menu). The tests that make and restore zips need a 7-Zip on the PC
# (7zz, 7z or 7za, or BACKUP_TEST_7Z); without one they are skipped.

BACKUP_APP="$ROOT/static/packages/App/Backup (Saves and settings)/App/Backup/launch.sh"
backup_load() { # SD folder
    BACKUP_SD=$1 BACKUP_NO_MAIN=1 BACKUP_7Z=${BACKUP_TEST_7Z:-7z}
    export BACKUP_SD BACKUP_NO_MAIN BACKUP_7Z
    . "$BACKUP_APP"
    LOG=$TMP/backup.log
}
not_allowed() { ! allowed_path "$1"; }
not_guest_archive() { ! archive_guest_mode_on "$1"; }
zip_line_is() { # zip file, path in it, its one line
    [ -f "$1" ] && test "$("$BACKUP_TEST_7Z" x -so "$1" "$2" 2> /dev/null)" = "$3"
}
backup_7z=${BACKUP_TEST_7Z:-$(command -v 7zz || command -v 7z || command -v 7za)}

begin backup_restore_tells_keymon_to_read_the_settings
backup_load "$TMP/sd"
BACKUP_SETTINGS_CHANGED=$TMP/settings_changed
SETTINGS_CHANGED=$BACKUP_SETTINGS_CHANGED
mkdir -p "$TMP/sd/.tmp_update/config"
check_archive() { :; }
archive_guest_mode_on() { return 1; }
guest_mode_on() { return 1; }
make_backup() { BACKUP_FILE=$TMP/before.zip; return 0; }
restore_flag_pairs() { :; }
archive_paths() { :; }
fake7z() { return "${FAKE7Z_RC:-0}"; }
Z7=fake7z
export FAKE7Z_RC=2; restore_backup "$TMP/old.zip"; _rc=$?; unset FAKE7Z_RC; rc $_rc
check "extraction failed: keymon not told" test ! -e "$TMP/settings_changed"
export FAKE7Z_RC=0; restore_backup "$TMP/old.zip"; _rc=$?; unset FAKE7Z_RC; rc $_rc
check "restored: keymon reads the settings again" test -e "$TMP/settings_changed"
check "and the restart message no longer warns about volume or brightness" sh -c "! grep -q \"Don't change the volume\" '$BACKUP_APP'"
unset -f check_archive archive_guest_mode_on guest_mode_on make_backup restore_flag_pairs archive_paths fake7z
end

begin backup_restore_needs_room_for_new_files
backup_load "$TMP/sd"
SETTINGS_CHANGED=$TMP/settings_changed
mkdir -p "$TMP/sd/Saves/CurrentProfile/saves" "$TMP/sd/Backups"
echo old > "$TMP/sd/Saves/CurrentProfile/saves/there.srm"
check_archive() { :; }
archive_guest_mode_on() { return 1; }
guest_mode_on() { return 1; }
make_backup() { BACKUP_FILE=$TMP/sd/Backups/before.zip; : > "$BACKUP_FILE"; return 0; }
restore_flag_pairs() { :; }
archive_paths() { :; }
fake7z() {
    case $1 in
        l) printf 'Path = Saves\nFolder = +\nSize = 0\n\nPath = Saves/CurrentProfile/saves/there.srm\nFolder = -\nSize = 900000000\n\nPath = Saves/CurrentProfile/saves/new.srm\nFolder = -\nSize = 20000000\n\nPath = Saves/CurrentProfile/saves/tiny.srm\nFolder = -\nSize = 10\n' ;;
        x) echo extracted >> "$TMP/x" ;;
    esac
}
Z7=fake7z
check "new files only, each at least a cluster" test "$(restore_new_kb "$TMP/old.zip")" = $((19552 + 32))
free_kb() { echo 10000; }
restore_backup "$TMP/old.zip"
check "too little room: not restored" test $? -eq 1 -a ! -e "$TMP/x"
check "says so" sh -c 'printf "%s" "$1" | grep -q "Nothing was restored"' _ "$RESTORE_ERROR"
check "the copy made before is not kept" test ! -e "$TMP/sd/Backups/before.zip"
free_kb() { echo 30000; }
restore_backup "$TMP/old.zip"
check "room enough (the file written over not counted): restored" test $? -eq 0 -a -e "$TMP/x"
unset -f check_archive archive_guest_mode_on guest_mode_on make_backup restore_flag_pairs archive_paths fake7z free_kb
end

begin backup_allowed_paths
backup_load "$TMP/sd"
for p in Saves Saves/CurrentProfile/saves/Pokemon.srm Saves/GuestProfile/states/x.state0 \
    .tmp_update .tmp_update/config .tmp_update/config/.logging .tmp_update/config/system/abc.json \
    system.json RetroArch RetroArch/.retroarch RetroArch/.retroarch/retroarch.cfg \
    Emu/NDS/backup/Mario.dsv Emu/NDS/savestates/Mario_0.dss Emu/NDS/config/drastic.cfg \
    Emu/NDS/resources/settings.json Roms Roms/favourite.json "Roms/recentlist-hidden.json"; do
    check "allowed: $p" allowed_path "$p"
done
for p in "" /etc/passwd ../x Saves/../.tmp_update/runtime.sh Saves/./x .tmp_update/runtime.sh \
    .tmp_update/bin/7z RetroArch/retroarch RetroArch/.retroarch/cores/x.so Emu/GBA/launch.sh \
    Emu/NDS/launch.sh Roms/GBA/game.gba Roms/GBA/x.json Roms/game.gba App/Tweaks/launch.sh BIOS/gba_bios.bin; do
    check "refused: '$p'" not_allowed "$p"
done
end

begin backup_labels_and_list
backup_load "$TMP/sd"
check "plain" test "$(backup_label RedOnion_backup_2026-11-10_09-30-15.zip)" = "2026-11-10 09:30:15"
check "before restore" test "$(backup_label RedOnion_backup_2026-11-10_09-30-15_before-restore.zip)" = "2026-11-10 09:30:15 (before restore)"
check "same second" test "$(backup_label RedOnion_backup_2026-11-10_09-30-15_2.zip)" = "2026-11-10 09:30:15 (2)"
mkdir -p "$TMP/sd/Backups"
for f in RedOnion_backup_2026-01-02_10-00-00.zip RedOnion_backup_2026-11-10_09-30-15.zip \
    RedOnion_backup_2025-12-31_23-59-59.zip .RedOnion_backup_2026-12-01_00-00-00.zip.part \
    other.zip RedOnion_backup_notes.txt; do
    : > "$TMP/sd/Backups/$f"
done
check "newest first, only finished backups" test "$(list_backups | tr '\n' ' ')" = \
    "RedOnion_backup_2026-11-10_09-30-15.zip RedOnion_backup_2026-01-02_10-00-00.zip RedOnion_backup_2025-12-31_23-59-59.zip "
end

begin backup_saves_of_the_ports
backup_load "$TMP/sd"
G=Roms/PORTS/Games
for p in "Doom (PrBoom)/prbmsav0.dsg" "Doom (PrBoom)/.prboom/prboom.cfg" "Duke/save0001.esv" "Mario64/sm64_save_file.bin" \
    "Cave Story/profile.dat" "Cave Story/profile2.dat" "Vvvvvv/.local/share/VVVVVV/saves/qsave.vvv" "Quake/id1/s0.sav" \
    "Quake/id1/config.cfg" "Sonic Mania/SaveData.bin" "Sonic Mania/Settings.ini" "OpenTyrian/tyrian.sav" "Diablo/single_0.sv" \
    "OutRun/hiscores.xml"; do
    check "saved: $p" is_port_save "$G/$p"
    check "and written back" allowed_path "$G/$p"
done
for p in "Doom (PrBoom)/doom1.wad" "Doom (PrBoom)/prboom" "Quake/id1/pak0.pak" "x/autosave.sh" "x/lib/libsave.so" "x/libsave.so.1" \
    "x/save.py" "x/.hidden/run.sh" "x/._save.dat" "x/.DS_Store" "x/music.ogg" "save.txt"; do
    check "left out: $p" sh -c '! . "$0"; is_port_save "$1" && exit 1; allowed_path "$1" && exit 1; exit 0' "$BACKUP_APP" "$G/$p"
done
check "no way out of the folder" not_allowed "$G/x/../../../../.tmp_update/save"
end

begin backup_groups_of_the_items
backup_load "$TMP/sd"
group_is() { test "$(path_group "$1")" = "$2"; }
while read -r g p; do
    check "$p: $g" group_is "$p" "$g"
    check "$p may go back" allowed_path "$p"
done << 'EOF'
g Saves/CurrentProfile/saves/gpSP/a.srm
s Saves/CurrentProfile/states/a.state0
l Saves/CurrentProfile/lists/content_history.lpl
l Saves/CurrentProfile/play_activity/play_activity_db.sqlite
c Saves/CurrentProfile/config/remaps/x.rmp
c Saves/CurrentProfile/theme/currentTheme
p Saves/GuestProfile/saves/a.srm
p Saves/KidsMode/timer_state.txt
g Emu/NDS/backup/Mario.dsv
s Emu/NDS/savestates/Mario_0.dss
c Emu/NDS/config/drastic.cfg
l Saves/Common/battery_logs/battery_logs.sqlite
l Roms/favourite.json
l Roms/SFC/.romoverrides.json
l Roms/PORTS/Shortcuts/.romoverrides.json
g Roms/PORTS/Games/Quake/id1/s0.sav
g RApp/PCSX-ReARMed/.pcsx/memcards/card1.mcd
s RApp/PCSX-ReARMed/.pcsx/sstates/x.000
c RApp/PCSX-ReARMed/.pcsx/pcsx.cfg
g RApp/PICO/cdata/x.p8d.txt
g Roms/PICO/cdata/x.p8d.txt
s Saves/CurrentProfile/States/a.state0
c App/RedAmp/data/settings.ini
c App/MiniCinema/resume/index.tsv
c system.json
c .tmp_update/config/.logging
EOF
for p in 'Saves/*' 'Saves/CurrentProfile/saves/a?.srm' Saves/currentprofile/states/x saves/CurrentProfile/x \
    Roms/PICO/x.p8 Roms/SFC/sub/.romoverrides.json App/RedAmp/launch.sh App/RedAmp/data/x.sh RApp/PCSX-ReARMed/pcsx \
    RApp/PCSX-ReARMed/.pcsx/x RApp/PICO/launch.sh App/MiniCinema/minicinema; do
    check "still refused: $p" not_allowed "$p"
done
unset -f group_is
end

begin backup_items_only_what_exists
mkdir -p "$TMP/sd/Saves/CurrentProfile/saves" "$TMP/sd/.tmp_update/config" "$TMP/sd/Roms/GBA"
: > "$TMP/sd/Roms/favourite.json"
: > "$TMP/sd/Roms/GBA/list.json"
backup_load "$TMP/sd"
check "existing items, top Roms json only" test "$(backup_items | tr '\n' ' ')" = "Saves/CurrentProfile/saves .tmp_update/config Roms/favourite.json "
mkdir -p "$TMP/sd/Saves/CurrentProfile/romScreens"
head -c 300000 /dev/urandom > "$TMP/sd/Saves/CurrentProfile/romScreens/big.png"
head -c 20000 /dev/urandom > "$TMP/sd/Saves/CurrentProfile/saves/a.srm"
kb=$(items_kb Saves)
check "size without the screenshots ($kb KiB)" test "$kb" -ge 16 -a "$kb" -lt 100
rm -rf "$TMP/sd"
mkdir -p "$TMP/sd"
check "nothing there: no items" test -z "$(backup_items)"
end

# The screens, with the menus answered from a list: ui_choose gives the next
# answer and notes its title and choices; ui_info notes its title.
backup_ui_stubs() { # answers...
    echo "$*" | tr ' ' '\n' > "$TMP/answers"
    : > "$TMP/ui"
    ui_choose() {
        printf 'CHOOSE %s | %s\n' "$1" "$(shift 2; echo "$*")" >> "$TMP/ui"
        a=$(head -n 1 "$TMP/answers")
        sed -i 1d "$TMP/answers"
        return "${a:-255}"
    }
    ui_info() { printf 'INFO %s\n' "$1" >> "$TMP/ui"; }
    # the switches wanted, or B
    ui_checks() {
        printf 'CHECKS %s | %s | %s\n' "$1" "$2" "$(shift 2; echo "$*" | tr '\n' ' ')" >> "$TMP/ui"
        CHECKS=$(head -n 1 "$TMP/answers")
        sed -i 1d "$TMP/answers"
        [ -n "$CHECKS" ] && [ "$CHECKS" != B ]
    }
    ui_busy() { printf 'BUSY %s\n' "$1" >> "$TMP/ui"; }
    ui_busy_end() { :; }
}

begin backup_delete_screen
SD=$TMP/sd
mkdir -p "$SD/Backups"
: > "$SD/Backups/RedOnion_backup_2026-01-01_10-00-00.zip"
: > "$SD/Backups/RedOnion_backup_2026-02-01_10-00-00.zip"
backup_load "$SD"
backup_ui_stubs 1 0
screen_delete
check "list titled" grep -q "^CHOOSE DELETE A BACKUP | 2026-02-01 10:00:00 2026-01-01 10:00:00$" "$TMP/ui"
check "cancel keeps it" test -f "$SD/Backups/RedOnion_backup_2026-01-01_10-00-00.zip"
backup_ui_stubs 1 1
screen_delete
check "asked first" grep -q "^CHOOSE DELETE A BACKUP | Cancel Delete$" "$TMP/ui"
check "the second one deleted" test ! -e "$SD/Backups/RedOnion_backup_2026-01-01_10-00-00.zip"
check "the other kept" test -f "$SD/Backups/RedOnion_backup_2026-02-01_10-00-00.zip"
backup_ui_stubs 255
screen_delete
check "B on the list: nothing asked" test "$(grep -c CHOOSE "$TMP/ui")" -eq 1
rm -f "$SD/Backups/"*
backup_ui_stubs
screen_delete
check "none: says so" grep -q "^INFO DELETE A BACKUP$" "$TMP/ui"
end

# A small SD card: saves, settings and lists, and things a backup leaves out.
backup_fake_sd() { # folder
    mkdir -p "$1/Saves/CurrentProfile/saves/gpSP" "$1/Saves/CurrentProfile/states" \
        "$1/Saves/CurrentProfile/romScreens" "$1/Saves/CurrentProfile/config/remaps" \
        "$1/.tmp_update/config/system" "$1/.tmp_update/bin" "$1/RetroArch/.retroarch" \
        "$1/Roms/GBA" "$1/Emu/NDS/backup" "$1/Emu/NDS/config" "$1/BIOS"
    echo "save 1" > "$1/Saves/CurrentProfile/saves/gpSP/Pokemon Emerald (USA).srm"
    echo "state 1" > "$1/Saves/CurrentProfile/states/game.state0"
    echo "screen" > "$1/Saves/CurrentProfile/romScreens/game.png"
    echo "1700000000" > "$1/Saves/CurrentProfile/saves/currentTime.txt"
    echo "remap" > "$1/Saves/CurrentProfile/config/remaps/x.rmp"
    : > "$1/.tmp_update/config/.logging"
    echo '{"vol": 10}' > "$1/.tmp_update/config/system/OLD.json"
    echo "binary" > "$1/.tmp_update/bin/tool"
    echo '{"vol": 15, "theme": "a"}' > "$1/system.json"
    echo 'video_smooth = "true"' > "$1/RetroArch/.retroarch/retroarch.cfg"
    echo '{"fav": 1}' > "$1/Roms/favourite.json"
    echo "rom" > "$1/Roms/GBA/game.gba"
    echo "nds save" > "$1/Emu/NDS/backup/Mario.dsv"
    echo "cfg" > "$1/Emu/NDS/config/drastic.cfg"
    mkdir -p "$1/.tmp_update/config/syncthing/index"
    echo "key 1" > "$1/.tmp_update/config/syncthing/key.pem"
    echo "db" > "$1/.tmp_update/config/syncthing/index/000001.log"
    echo "bios" > "$1/BIOS/bios.bin"
}

if [ -z "$backup_7z" ]; then
    skip "backup zip tests: no 7-Zip on this PC (set BACKUP_TEST_7Z)"
else
    BACKUP_TEST_7Z=$backup_7z

    begin backup_make_and_restore
    SD=$TMP/sd
    backup_fake_sd "$SD"
    backup_load "$SD"
    read_uuid() { echo DEVICE1; }
    mkdir -p "$SD/Backups"
    : > "$SD/Backups/.RedOnion_backup_2026-01-01_10-00-00.zip.part"
    : > "$SD/.tmp_update/config/theme-applied-ABC"
    make_backup ""
    rc=$?
    check "made" test $rc -eq 0
    check "a part file left by a cut-short backup is removed" test ! -e "$SD/Backups/.RedOnion_backup_2026-01-01_10-00-00.zip.part"
    check "in Backups" test -f "$BACKUP_FILE" -a "$(dirname "$BACKUP_FILE")" = "$SD/Backups"
    check "no part file left" test -z "$(ls -A "$SD/Backups" | grep part)"
    paths=$(archive_paths "$BACKUP_FILE")
    for p in "Saves/CurrentProfile/saves/gpSP/Pokemon Emerald (USA).srm" Saves/CurrentProfile/states/game.state0 \
        Saves/CurrentProfile/config/remaps/x.rmp .tmp_update/config/.logging system.json \
        RetroArch/.retroarch/retroarch.cfg Roms/favourite.json Emu/NDS/backup/Mario.dsv Emu/NDS/config/drastic.cfg; do
        check "has $p" sh -c 'printf "%s\n" "$1" | { while IFS= read -r l; do [ "$l" = "$2" ] && exit 0; done; exit 1; }' _ "$paths" "$p"
    done
    for p in Saves/CurrentProfile/romScreens/game.png Saves/CurrentProfile/saves/currentTime.txt \
        Roms/GBA/game.gba .tmp_update/bin/tool BIOS/bios.bin .tmp_update/config/syncthing/key.pem \
        .tmp_update/config/syncthing/index/000001.log; do
        check "not $p" sh -c 'printf "%s\n" "$1" | { while IFS= read -r l; do [ "$l" = "$2" ] && exit 1; done; exit 0; }' _ "$paths" "$p"
    done
    check "every path may go back" check_archive "$BACKUP_FILE"
    first=$BACKUP_FILE

    # Things change, then the backup goes back.
    echo "save 2" > "$SD/Saves/CurrentProfile/saves/gpSP/Pokemon Emerald (USA).srm"
    rm -f "$SD/.tmp_update/config/.logging"
    echo '{"vol": 3, "theme": "b"}' > "$SD/system.json"
    echo "new" > "$SD/Saves/CurrentProfile/saves/new.srm"
    restore_backup "$first"
    rc=$?
    check "restored" test $rc -eq 0
    check "save back" test "$(cat "$SD/Saves/CurrentProfile/saves/gpSP/Pokemon Emerald (USA).srm")" = "save 1"
    check "flag back" test -f "$SD/.tmp_update/config/.logging"
    check "system.json back" test "$(cat "$SD/system.json")" = '{"vol": 15, "theme": "a"}'
    check "and this device's boot copy" test "$(cat "$SD/.tmp_update/config/system/DEVICE1.json")" = '{"vol": 15, "theme": "a"}'
    check "a file not in the backup stays" test "$(cat "$SD/Saves/CurrentProfile/saves/new.srm")" = new
    check "the ROM is untouched" test "$(cat "$SD/Roms/GBA/game.gba")" = rom
    check "the theme's icons are applied again at the next boot" test ! -e "$SD/.tmp_update/config/theme-applied-ABC"
    before=$(list_backups | grep _before-restore)
    check "the state before was backed up" test -n "$before"
    check "with the changed save" zip_line_is "$SD/Backups/$before" "Saves/CurrentProfile/saves/gpSP/Pokemon Emerald (USA).srm" "save 2"
    end

    begin backup_restore_screen
    SD=$TMP/sd
    backup_fake_sd "$SD"
    backup_load "$SD"
    read_uuid() { echo DEVICE1; }
    printf '#!/bin/sh\necho "$*" > "%s/shutdown_args"\n' "$TMP" > "$SD/.tmp_update/bin/shutdown"
    chmod +x "$SD/.tmp_update/bin/shutdown"
    backup_ui_stubs
    screen_backup
    check "backup done shown" grep -q "^INFO BACKUP DONE$" "$TMP/ui"
    echo "save 2" > "$SD/Saves/CurrentProfile/saves/gpSP/Pokemon Emerald (USA).srm"
    backup_ui_stubs 0 0 1
    screen_restore
    check "restore cancelled: save unchanged" test "$(cat "$SD/Saves/CurrentProfile/saves/gpSP/Pokemon Emerald (USA).srm")" = "save 2"
    check "list titled RESTORE" grep -q "^CHOOSE RESTORE | [0-9-]* [0-9:]*$" "$TMP/ui"
    backup_ui_stubs 0 1 1
    screen_restore
    check "restored" test "$(cat "$SD/Saves/CurrentProfile/saves/gpSP/Pokemon Emerald (USA).srm")" = "save 1"
    check "restart offered" grep -q "^CHOOSE RESTORE DONE | Restart now Later$" "$TMP/ui"
    check "Later: no restart" test ! -e "$TMP/shutdown_args"
    (backup_ui_stubs 0 1 0; screen_restore)
    check "Restart now: clean reboot" test "$(cat "$TMP/shutdown_args" 2> /dev/null)" = "-r"
    end

    # What was never in a backup before, and a profile that is not the current
    backup_more_sd() { # folder, after backup_fake_sd
        mkdir -p "$1/Roms/PORTS/Games/Quake/id1" "$1/Roms/SFC" "$1/RApp/PCSX-ReARMed/.pcsx/memcards" "$1/App/RedAmp/data" \
            "$1/Saves/GuestProfile/saves" "$1/Saves/GuestProfile/states" "$1/Saves/CurrentProfile/lists" "$1/Saves/KidsProfile/Main/states"
        echo "quake save" > "$1/Roms/PORTS/Games/Quake/id1/s0.sav"
        echo "pak" > "$1/Roms/PORTS/Games/Quake/id1/pak0.pak"
        echo '{"n": 1}' > "$1/Roms/SFC/.romoverrides.json"
        echo "card" > "$1/RApp/PCSX-ReARMed/.pcsx/memcards/card1.mcd"
        echo "vol=1" > "$1/App/RedAmp/data/settings.ini"
        echo "guest save" > "$1/Saves/GuestProfile/saves/g.srm"
        echo "guest state" > "$1/Saves/GuestProfile/states/g.state0"
        echo "kid state" > "$1/Saves/KidsProfile/Main/states/k.state0"
        echo "history" > "$1/Saves/CurrentProfile/lists/h.lpl"
    }
    in_zip() { # zip, path
        archive_paths "$1" | { while IFS= read -r l; do [ "$l" = "$2" ] && exit 0; done; exit 1; }
    }
    not_in_zip() { ! in_zip "$1" "$2"; }
    has_line_text() { test "$(cat "$1" 2> /dev/null)" = "$2"; }

    begin backup_everything_has_the_ports_and_the_apps
    SD=$TMP/sd
    backup_fake_sd "$SD"
    backup_more_sd "$SD"
    backup_load "$SD"
    make_backup ""
    check "made" test $? -eq 0
    for p in Roms/PORTS/Games/Quake/id1/s0.sav Roms/SFC/.romoverrides.json RApp/PCSX-ReARMed/.pcsx/memcards/card1.mcd \
        App/RedAmp/data/settings.ini Saves/GuestProfile/saves/g.srm Saves/GuestProfile/states/g.state0 \
        Saves/KidsProfile/Main/states/k.state0 Saves/CurrentProfile/lists/h.lpl; do
        check "has $p" in_zip "$BACKUP_FILE" "$p"
    done
    check "not the port's data" not_in_zip "$BACKUP_FILE" Roms/PORTS/Games/Quake/id1/pak0.pak
    check "every path may go back" check_archive "$BACKUP_FILE"
    check "no note left on the card" test ! -e "$SD/Saves/.backup_info"
    check "all the groups in it" test "$(archive_groups "$BACKUP_FILE")" = gsclp
    rm -rf "$SD/App/RedAmp" "$SD/Roms/PORTS/Games/Quake/id1/s0.sav" "$SD/Roms/SFC/.romoverrides.json"
    restore_backup "$BACKUP_FILE"
    check "restored" test $? -eq 0
    check "the port's save back" has_line_text "$SD/Roms/PORTS/Games/Quake/id1/s0.sav" "quake save"
    check "the names of the games back" test -s "$SD/Roms/SFC/.romoverrides.json"
    check "no half RedAmp where it is not installed" test ! -e "$SD/App/RedAmp"
    check "the note not written back" test ! -e "$SD/Saves/.backup_info"
    end

    begin backup_of_some_groups_only
    SD=$TMP/sd
    backup_fake_sd "$SD"
    backup_more_sd "$SD"
    backup_load "$SD"
    backup_ui_stubs 10000
    screen_choose_backup
    zip=$SD/Backups/$(list_backups)
    check "the five groups offered, all on" grep -q "^CHECKS CHOOSE WHAT TO BACK UP | 11111 | Game saves Save states Settings Favorites and play time Guest and Kids Mode Back up now " "$TMP/ui"
    check "game saves only, said in its name" sh -c 'case "$1" in *_only-saves.zip) ;; *) exit 1 ;; esac' _ "$zip"
    check "and in the list" sh -c 'case "$1" in *" (saves only)") ;; *) exit 1 ;; esac' _ "$(backup_label "${zip##*/}")"
    for p in "Saves/CurrentProfile/saves/gpSP/Pokemon Emerald (USA).srm" Emu/NDS/backup/Mario.dsv \
        Roms/PORTS/Games/Quake/id1/s0.sav RApp/PCSX-ReARMed/.pcsx/memcards/card1.mcd; do
        check "has $p" in_zip "$zip" "$p"
    done
    for p in Saves/CurrentProfile/states/game.state0 system.json .tmp_update/config/.logging Roms/favourite.json \
        Saves/GuestProfile/saves/g.srm Saves/CurrentProfile/config/remaps/x.rmp; do
        check "not $p" not_in_zip "$zip" "$p"
    done
    check "one group in it" test "$(archive_groups "$zip")" = g
    check "the next backup is of everything again" test "$BACKUP_GROUPS" = gsclp
    rm -f "$zip"
    backup_ui_stubs 00000 B
    screen_choose_backup
    check "nothing on: said, and asked again with them off" sh -c 'grep -q "^INFO CHOOSE WHAT TO BACK UP$" "$1" && grep -q "^CHECKS CHOOSE WHAT TO BACK UP | 00000 " "$1"' _ "$TMP/ui"
    check "B: nothing made" test -z "$(list_backups)"
    backup_ui_stubs 10111
    screen_choose_backup
    zip=$SD/Backups/$(list_backups)
    check "without the save states: named partial" sh -c 'case "$1" in *_partial.zip) ;; *) exit 1 ;; esac' _ "$zip"
    check "Guest's saves in it" in_zip "$zip" Saves/GuestProfile/saves/g.srm
    check "not Guest's save states" not_in_zip "$zip" Saves/GuestProfile/states/g.state0
    check "nor the kids'" not_in_zip "$zip" Saves/KidsProfile/Main/states/k.state0
    end

    begin restore_of_some_groups_only
    SD=$TMP/sd
    backup_fake_sd "$SD"
    backup_more_sd "$SD"
    backup_load "$SD"
    read_uuid() { echo DEVICE1; }
    make_backup ""
    srm="$SD/Saves/CurrentProfile/saves/gpSP/Pokemon Emerald (USA).srm"
    echo "save 2" > "$srm"
    echo "state 2" > "$SD/Saves/CurrentProfile/states/game.state0"
    echo '{"vol": 3}' > "$SD/system.json"
    rm -f "$SD/.tmp_update/config/.logging"
    : > "$SD/.tmp_update/config/.logging_"
    : > "$SD/.tmp_update/config/theme-applied-ABC"
    echo "guest save 2" > "$SD/Saves/GuestProfile/saves/g.srm"
    echo "quake save 2" > "$SD/Roms/PORTS/Games/Quake/id1/s0.sav"
    backup_ui_stubs 0 2 10000 1
    screen_restore
    check "offers what the backup holds" grep -q "^CHECKS CHOOSE WHAT TO RESTORE | 11111 | Game saves " "$TMP/ui"
    check "no restart asked for saves" sh -c 'grep -q "^INFO RESTORE DONE$" "$1" && ! grep -q "Restart now" "$1"' _ "$TMP/ui"
    check "the save back" has_line_text "$srm" "save 1"
    check "the port's too" has_line_text "$SD/Roms/PORTS/Games/Quake/id1/s0.sav" "quake save"
    check "the save state as it was" has_line_text "$SD/Saves/CurrentProfile/states/game.state0" "state 2"
    check "the settings as they were" has_line_text "$SD/system.json" '{"vol": 3}'
    check "the switches as they were" test -e "$SD/.tmp_update/config/.logging_" -a ! -e "$SD/.tmp_update/config/.logging"
    check "no device settings written" test ! -e "$SD/.tmp_update/config/system/DEVICE1.json"
    check "the theme's icons left" test -e "$SD/.tmp_update/config/theme-applied-ABC"
    check "Guest's save as it was" has_line_text "$SD/Saves/GuestProfile/saves/g.srm" "guest save 2"
    before=$SD/Backups/$(list_backups | grep _before-restore)
    check "what was written over is in the copy" in_zip "$before" "Saves/CurrentProfile/saves/gpSP/Pokemon Emerald (USA).srm"
    check "and only that" not_in_zip "$before" system.json
    # a card with none of it: nothing to copy first, restored all the same
    first=$SD/Backups/$(list_backups | grep -v _before)
    rm -rf "$SD/Roms/favourite.json" "$SD/Roms/SFC/.romoverrides.json" "$SD/Saves/CurrentProfile/lists" "$before"
    RESTORE_GROUPS=l
    restore_backup "$first"
    check "nothing written over: restored" test $? -eq 0 -a -s "$SD/Roms/favourite.json" -a -s "$SD/Saves/CurrentProfile/lists/h.lpl"
    check "no empty copy made" test -z "$(list_backups | grep _before)"
    end

    begin backup_without_the_other_profiles_knows_guest_mode
    SD=$TMP/sd
    backup_fake_sd "$SD"
    mkdir -p "$SD/Saves/MainProfile/saves"
    echo main > "$SD/Saves/MainProfile/saves/m.srm"
    backup_load "$SD"
    BACKUP_GROUPS=g
    make_backup _only-saves
    BACKUP_GROUPS=gsclp
    guest=$BACKUP_FILE
    check "the main profile left out" not_in_zip "$guest" Saves/MainProfile/saves/m.srm
    # Guest Mode off: the guest's saves must not go over the main ones
    rm -rf "$SD/Saves/CurrentProfile"
    mv "$SD/Saves/MainProfile" "$SD/Saves/CurrentProfile"
    restore_backup "$guest"
    check "refused" test $? -eq 1
    check "says why" sh -c 'printf "%s" "$1" | grep -q "made in Guest Mode"' _ "$RESTORE_ERROR"
    check "main profile untouched" test ! -e "$SD/Saves/CurrentProfile/saves/gpSP"
    end

    begin backup_read_back_before_it_is_kept
    SD=$TMP/sd
    backup_fake_sd "$SD"
    backup_load "$SD"
    printf '#!/bin/sh\n[ "$1" = t ] && exit 2\nexec "%s" "$@"\n' "$BACKUP_TEST_7Z" > "$TMP/bad7z"
    chmod +x "$TMP/bad7z"
    Z7=$TMP/bad7z
    make_backup ""
    check "it does not read back: not made" test $? -eq 2
    check "says so" sh -c 'printf "%s" "$1" | grep -q "did not read back"' _ "$BACKUP_ERROR"
    check "nothing kept" test -z "$(ls -A "$SD/Backups")"
    end

    begin backup_read_back_from_the_card_itself
    SD=$TMP/sd
    backup_fake_sd "$SD"
    backup_load "$SD"
    DROP_CACHES=$TMP/drop
    printf '#!/bin/sh\n[ "$1" = t ] && cp "%s" "%s"\nexec "%s" "$@"\n' "$TMP/drop" "$TMP/drop_at_test" "$BACKUP_TEST_7Z" > "$TMP/seen7z"
    chmod +x "$TMP/seen7z"
    Z7=$TMP/seen7z
    make_backup ""
    check "made" test $? -eq 0
    check "the copy in memory dropped before the test" has_line_text "$TMP/drop_at_test" 3
    end

    begin backup_of_a_port_with_thousands_of_files
    SD=$TMP/sd
    backup_fake_sd "$SD"
    backup_load "$SD"
    G=$SD/Roms/PORTS/Games/Big
    mkdir -p "$G/.data"
    n=0
    while [ $n -lt 6000 ]; do
        : > "$G/.data/a file $n"
        n=$((n + 1))
    done
    dd if=/dev/zero of="$G/big.sav" bs=1024 count=4200 2> /dev/null
    dd if=/dev/zero of="$G/small.sav" bs=1024 count=4000 2> /dev/null
    free_kb() { echo 999999; }
    BACKUP_GROUPS=g
    from=$(date +%s)
    make_backup _only-saves
    rc=$?
    took=$(($(date +%s) - from))
    BACKUP_GROUPS=gsclp
    check "made" test $rc -eq 0
    check "without waiting for each file ($took s)" test $took -lt 12
    check "all of them in it" test "$(archive_paths "$BACKUP_FILE" | grep -c '/\.data/a file ')" -eq 6000
    check "a save of 4000 KB too" in_zip "$BACKUP_FILE" Roms/PORTS/Games/Big/small.sav
    check "over 4 MB: the game's data" not_in_zip "$BACKUP_FILE" Roms/PORTS/Games/Big/big.sav
    end

    begin restore_says_what_is_not_installed
    SD=$TMP/sd
    backup_fake_sd "$SD"
    backup_more_sd "$SD"
    backup_load "$SD"
    make_backup ""
    all=$BACKUP_FILE
    (cd "$SD" && "$BACKUP_TEST_7Z" a -tzip "Backups/${PREFIX}2020-01-01_10-00-00.zip" RApp/PCSX-ReARMed/.pcsx/memcards) > /dev/null 2>&1
    rm -rf "$SD/RApp" "$SD/App/RedAmp"
    restore_backup "$all"
    check "the rest restored" test $? -eq 0
    check "what was left out is told" test "$RESTORE_SKIPPED" = "RedAmp, PCSX"
    kept=$(list_backups)
    restore_backup "$SD/Backups/${PREFIX}2020-01-01_10-00-00.zip"
    check "nothing but the missing program's: not done" test $? -eq 1
    check "says why" sh -c 'printf "%s" "$1" | grep -q "not installed" && printf "%s" "$1" | grep -q PCSX' _ "$RESTORE_ERROR"
    check "no copy made for nothing" test "$(list_backups)" = "$kept"
    ui_info() { printf 'INFO %s\n' "$1" >> "$TMP/ui"; }
    rm -f "$all" "$SD/Backups/"*_before-restore.zip
    backup_ui_stubs 0 1
    screen_restore
    check "nothing written: no DONE" sh -c 'grep -q "^INFO RESTORE FAILED$" "$1" && ! grep -q "RESTORE DONE" "$1"' _ "$TMP/ui"
    end

    begin restore_choice_of_a_damaged_backup
    SD=$TMP/sd
    backup_fake_sd "$SD"
    backup_load "$SD"
    mkdir -p "$SD/Backups"
    : > "$SD/Backups/${PREFIX}2020-01-01_10-00-00.zip"
    backup_ui_stubs 0 2
    screen_restore
    check "no page of switches with none" sh -c '! grep -q "^CHECKS" "$1"' _ "$TMP/ui"
    check "says it" grep -q "^INFO RESTORE FAILED$" "$TMP/ui"
    end

    begin restore_leaves_the_other_save_states
    SD=$TMP/sd
    backup_fake_sd "$SD"
    backup_more_sd "$SD"
    mkdir -p "$SD/Saves/GuestProfile-unused-20261201-100000/states" "$SD/Saves/KidsMode/profile-parked-states"
    echo old > "$SD/Saves/GuestProfile-unused-20261201-100000/states/u.state0"
    echo old > "$SD/Saves/KidsMode/profile-parked-states/p.state0"
    dd if=/dev/zero of="$SD/Saves/GuestProfile/states/big.state0" bs=1024 count=2000 2> /dev/null
    backup_load "$SD"
    make_backup ""
    echo "guest state 2" > "$SD/Saves/GuestProfile/states/g.state0"
    echo "guest save 2" > "$SD/Saves/GuestProfile/saves/g.srm"
    RESTORE_GROUPS=p
    restore_backup "$BACKUP_FILE"
    check "the other profiles restored" test $? -eq 0
    check "Guest's save back" has_line_text "$SD/Saves/GuestProfile/saves/g.srm" "guest save"
    check "Guest's save state, not in the copy, as it was" has_line_text "$SD/Saves/GuestProfile/states/g.state0" "guest state 2"
    before=$SD/Backups/$(list_backups | grep _before-restore)
    check "the copy says what it has" sh -c 'case "$1" in *" (before restore) (profiles only)") ;; *) exit 1 ;; esac' _ "$(backup_label "${before##*/}")"
    check "nor the ones put aside" not_in_zip "$before" Saves/GuestProfile-unused-20261201-100000/states/u.state0
    check "by Kids Mode either" not_in_zip "$before" Saves/KidsMode/profile-parked-states/p.state0
    BACKUP_GROUPS=p
    check "their size not asked for" test "$(items_kb Saves/GuestProfile)" -lt 1000
    BACKUP_GROUPS=gsclp
    check "and with them it is" test "$(items_kb Saves/GuestProfile)" -ge 2000
    end

    begin backup_warns_about_the_passwords
    SD=$TMP/sd
    backup_fake_sd "$SD"
    backup_load "$SD"
    ui_checks() { CHECKS=$NEXT; }
    ui_busy() { :; }
    ui_busy_end() { :; }
    ui_info() { printf '%s\n' "$2" > "$TMP/info"; }
    NEXT=00100
    mkdir -p "$SD/RetroArch/.retroarch"
    echo '{ "screenscraper_username": "me", "screenscraper_password": "" }' > "$SD/.tmp_update/config/scraper.json"
    printf 'cheevos_password = ""\ncheevos_token = ""\n' > "$SD/RetroArch/.retroarch/retroarch.cfg"
    echo onion > "$SD/.tmp_update/config/.password.txt"
    screen_choose_backup
    check "no password set: not said" sh -c '! grep -q "do not share it" "$1"' _ "$TMP/info"
    echo '{ "screenscraper_password": "abc" }' > "$SD/.tmp_update/config/scraper.json"
    screen_choose_backup
    check "ScreenScraper's in it: said" grep -q "do not share it" "$TMP/info"
    check "and not shown" sh -c '! grep -q abc "$1"' _ "$TMP/info"
    rm -f "$SD/.tmp_update/config/scraper.json"
    printf 'cheevos_token = "abc"\n' > "$SD/RetroArch/.retroarch/retroarch.cfg"
    screen_choose_backup
    check "RetroAchievements' too" grep -q "do not share it" "$TMP/info"
    rm -f "$SD/RetroArch/.retroarch/retroarch.cfg"
    echo mine > "$SD/.tmp_update/config/.password.txt"
    screen_choose_backup
    check "the network's too" grep -q "do not share it" "$TMP/info"
    NEXT=10000
    screen_choose_backup
    check "with game saves only: not said" sh -c '! grep -q "do not share it" "$1"' _ "$TMP/info"
    end

    begin backup_restore_keeps_the_clock
    SD=$TMP/sd
    backup_fake_sd "$SD"
    backup_load "$SD"
    mkdir -p "$TMP/old/Saves/CurrentProfile/saves"
    echo "1000" > "$TMP/old/Saves/CurrentProfile/saves/currentTime.txt"
    echo "old save" > "$TMP/old/Saves/CurrentProfile/saves/old.srm"
    (cd "$TMP/old" && "$BACKUP_TEST_7Z" a -tzip "$TMP/old.zip" Saves > /dev/null 2>&1)
    restore_backup "$TMP/old.zip"
    check "restored" test $? -eq 0
    check "its save written" test "$(cat "$SD/Saves/CurrentProfile/saves/old.srm")" = "old save"
    check "its saved clock not written back" test "$(cat "$SD/Saves/CurrentProfile/saves/currentTime.txt")" = 1700000000
    end

    begin backup_restore_leaves_syncthing_alone
    SD=$TMP/sd
    backup_fake_sd "$SD"
    backup_load "$SD"
    mkdir -p "$TMP/old/.tmp_update/config/syncthing" "$TMP/old/Saves/CurrentProfile/saves"
    echo "key 0" > "$TMP/old/.tmp_update/config/syncthing/key.pem"
    echo "old save" > "$TMP/old/Saves/CurrentProfile/saves/old.srm"
    (cd "$TMP/old" && "$BACKUP_TEST_7Z" a -tzip "$TMP/old.zip" Saves .tmp_update > /dev/null 2>&1)
    restore_backup "$TMP/old.zip"
    check "a backup with Syncthing's folder still goes back" test $? -eq 0
    check "its save written" test "$(cat "$SD/Saves/CurrentProfile/saves/old.srm")" = "old save"
    check "Syncthing's keys left as they are" test "$(cat "$SD/.tmp_update/config/syncthing/key.pem")" = "key 1"
    end

    begin backup_restore_puts_tweaks_switches_back
    SD=$TMP/sd
    backup_fake_sd "$SD"
    backup_load "$SD"
    # Now: logging on, SSH off, the panel on (not in the backup).
    : > "$SD/.tmp_update/config/.sshState_"
    : > "$SD/.tmp_update/config/.osdPanel"
    echo "secret" > "$SD/.tmp_update/config/.password.txt"
    # The backup: logging off, SSH on.
    rm -rf "$TMP/old"
    mkdir -p "$TMP/old/.tmp_update/config/system"
    : > "$TMP/old/.tmp_update/config/.logging_"
    : > "$TMP/old/.tmp_update/config/.sshState"
    echo "old" > "$TMP/old/.tmp_update/config/.password.txt"
    : > "$TMP/old/.tmp_update/config/system/.keep"
    rm -f "$TMP/old.zip"
    (cd "$TMP/old" && "$BACKUP_TEST_7Z" a -tzip "$TMP/old.zip" .tmp_update > /dev/null 2>&1)
    restore_backup "$TMP/old.zip"
    check "restored" test $? -eq 0
    check "logging off as in the backup" test -f "$SD/.tmp_update/config/.logging_" -a ! -e "$SD/.tmp_update/config/.logging"
    check "SSH on as in the backup" test -f "$SD/.tmp_update/config/.sshState" -a ! -e "$SD/.tmp_update/config/.sshState_"
    check "an option the backup does not have is left" test -f "$SD/.tmp_update/config/.osdPanel"
    check "other dot files only written back" test "$(cat "$SD/.tmp_update/config/.password.txt")" = "old"
    check "and logged" grep -q "Removed .logging (the backup has .logging_)" "$LOG"
    end

    begin backup_restore_needs_a_whole_safety_copy
    SD=$TMP/sd
    backup_fake_sd "$SD"
    backup_load "$SD"
    rm -rf "$TMP/old"
    mkdir -p "$TMP/old/Saves/CurrentProfile/saves"
    echo "old save" > "$TMP/old/Saves/CurrentProfile/saves/old.srm"
    rm -f "$TMP/old.zip"
    (cd "$TMP/old" && "$BACKUP_TEST_7Z" a -tzip "$TMP/old.zip" Saves > /dev/null 2>&1)
    # 7z could not read some current files: the copy is made, but not whole.
    make_backup() {
        mkdir -p "$SD/Backups"
        BACKUP_FILE="$SD/Backups/partial.zip"
        : > "$BACKUP_FILE"
        printf 'WARNING: errno=5 : Input/output error\nSaves/CurrentProfile/saves/bad.srm\n' >> "$LOG"
        return 1
    }
    printf 'WARNING: errno=5 : Input/output error\nan older run\n' >> "$LOG"
    restore_backup "$TMP/old.zip"
    check "asked first" test $? -eq 2
    check "nothing written" test ! -e "$SD/Saves/CurrentProfile/saves/old.srm"
    check "the unread file named (this run's)" test "$RESTORE_UNREAD" = "Saves/CurrentProfile/saves/bad.srm"
    check "the partial copy kept for the answer" test "$RESTORE_PARTIAL" = "$SD/Backups/partial.zip" -a -e "$SD/Backups/partial.zip"
    restore_cancel
    check "Cancel: the partial copy removed" test ! -e "$SD/Backups/partial.zip"
    restore_backup "$TMP/old.zip"
    : > "$TMP/backups_made"
    make_backup() { echo again >> "$TMP/backups_made"; return 1; }
    restore_backup "$TMP/old.zip" 1
    check "Restore anyway" test $? -eq 0
    check "written" test "$(cat "$SD/Saves/CurrentProfile/saves/old.srm")" = "old save"
    check "with the copy made before, not a second one" test ! -s "$TMP/backups_made"
    check "which is kept" test -e "$SD/Backups/partial.zip"
    check "the screen asks" grep -q '"Cancel" "Restore anyway"' "$BACKUP_APP"
    check "and names the file only" grep -q 'unread="\\n${RESTORE_UNREAD##\*/}"' "$BACKUP_APP"
    end

    begin backup_restore_refuses_foreign_paths
    SD=$TMP/sd
    backup_fake_sd "$SD"
    backup_load "$SD"
    mkdir -p "$TMP/evil/Emu/GBA"
    echo "evil" > "$TMP/evil/Emu/GBA/launch.sh"
    (cd "$TMP/evil" && "$BACKUP_TEST_7Z" a -tzip "$TMP/evil.zip" Emu > /dev/null 2>&1)
    restore_backup "$TMP/evil.zip"
    check "refused" test $? -ne 0
    check "says which file" sh -c 'printf "%s" "$1" | grep -q "Emu/GBA"' _ "$RESTORE_ERROR"
    check "nothing written" test ! -e "$SD/Emu/GBA/launch.sh"
    check "no backup made for it" test -z "$(list_backups)"
    echo "not a zip" > "$TMP/broken.zip"
    restore_backup "$TMP/broken.zip"
    check "a damaged file is refused" test $? -ne 0 -a -n "$RESTORE_ERROR"
    end

    begin backup_restore_keeps_guest_mode
    SD=$TMP/sd
    backup_fake_sd "$SD"
    backup_load "$SD"
    make_backup ""
    normal=$BACKUP_FILE
    mkdir -p "$SD/Saves/MainProfileOld"
    : > "$SD/Saves/MainProfileOld/x"
    make_backup ""
    check "a folder only starting with MainProfile is not Guest Mode" not_guest_archive "$BACKUP_FILE"
    rm -rf "$SD/Saves/MainProfileOld"
    mv "$SD/Saves/CurrentProfile" "$SD/Saves/MainProfile"
    mkdir -p "$SD/Saves/CurrentProfile/saves"
    restore_backup "$normal"
    check "Guest Mode on, backup without it: refused" test $? -ne 0
    check "says to turn it off" sh -c 'printf "%s" "$1" | grep -q "Turn Guest Mode off"' _ "$RESTORE_ERROR"
    check "main profile untouched" test ! -e "$SD/Saves/CurrentProfile/saves/gpSP"
    make_backup ""
    guest=$BACKUP_FILE
    rm -rf "$SD/Saves/CurrentProfile"
    mv "$SD/Saves/MainProfile" "$SD/Saves/CurrentProfile"
    restore_backup "$guest"
    check "Guest Mode off, backup with it: refused" test $? -ne 0
    check "says to turn it on" sh -c 'printf "%s" "$1" | grep -q "Turn Guest Mode on"' _ "$RESTORE_ERROR"
    end

    begin backup_not_enough_space_or_7z_error
    SD=$TMP/sd
    backup_fake_sd "$SD"
    backup_load "$SD"
    free_kb() { echo 100; }
    make_backup ""
    check "no space: not made" test $? -eq 2
    check "says so" sh -c 'printf "%s" "$1" | grep -q "Not enough space"' _ "$BACKUP_ERROR"
    check "no file" test -z "$(ls -A "$SD/Backups")"
    backup_load "$SD"
    BACKUP_7Z=false
    Z7=false
    make_backup ""
    check "7z fails: not made" test $? -eq 2
    check "nothing left behind" test -z "$(ls -A "$SD/Backups")"
    end
fi

# ---- Green: light copies of heavy manuals (bin/green/green) ----
begin "green_light_copy_of_heavy_manuals"
GD="$TMP/sd/.tmp_update/bin/green"
mkdir -p "$GD" "$TMP/sd/.tmp_update/config" "$TMP/t" "$TMP/manuals"
cp "$ROOT/static/build/.tmp_update/bin/green/green" "$GD/green"
printf '#!/bin/sh\necho "$*" >> "%s/opened"\n' "$TMP" > "$GD/green.bin"
# pdflight stub: MODE ok (2 pages), skip (exit 3), fail (exit 1), slow.
cat > "$GD/pdflight" << STUB
#!/bin/sh
echo "\$*" >> "$TMP/calls"
echo "reduce=\$GREEN_JPX_REDUCE pages=\$GREEN_CACHE_PAGES" > "$TMP/pdflight_env"
mode=\$(cat "$TMP/mode")
[ "\$mode" = skip ] && exit 3
[ "\$mode" = unreadable ] && exit 4
echo "pages 2"
[ "\$mode" = torn ] && { printf 'page 1/'; sleep 1; echo '2'; }
echo "page 1/2"
[ "\$mode" = slow ] && { echo partial > "\$3"; sleep 30; }
[ "\$mode" = fail ] && { echo partial > "\$3"; exit 1; }
sleep 2
echo light > "\$3"
echo "page 2/2"
exit 0
STUB
mkdir -p "$TMP/sd/.tmp_update/bin"
cat > "$TMP/sd/.tmp_update/bin/infoPanel" << STUB
#!/bin/sh
echo "\$4" >> "$TMP/panel"
while [ ! -f "$TMP/t/dismiss_info_panel" ]; do sleep 0.1; done
STUB
# detectKey stub: B "held" once while $TMP/holdB exists.
cat > "$TMP/sd/.tmp_update/bin/detectKey" << STUB
#!/bin/sh
[ "\$1" = 29 ] && [ -f "$TMP/holdB" ] && { rm -f "$TMP/holdB"; exit 0; }
exit 1
STUB
chmod +x "$GD/green" "$GD/green.bin" "$GD/pdflight" "$TMP/sd/.tmp_update/bin/infoPanel" "$TMP/sd/.tmp_update/bin/detectKey"
green() { PDFLIGHT_TMP="$TMP/t" sh "$GD/green" "$@"; }
calls() { [ -f "$TMP/calls" ] && wc -l < "$TMP/calls" | tr -d ' ' || echo 0; }
M="$TMP/manuals"
echo scan > "$M/Metroid.pdf"

echo ok > "$TMP/mode"
green "$M/Metroid.pdf"
check "heavy manual: light copy made with --auto" has_line "$TMP/calls" "--auto $M/Metroid.pdf $M/.light/Metroid.pdf.tmp"
check "heavy manual: Green opens the light copy" test "$(tail -n 1 "$TMP/opened")" = "$M/.light/Metroid.pdf"
check "light copy in place, no .tmp left" sh -c 'test "$(cat "$1/.light/Metroid.pdf")" = light && test ! -e "$1/.light/Metroid.pdf.tmp"' _ "$M"
check "progress shown page by page" grep -q 'Page 1 of 2' "$TMP/panel"
check "progress: the time left" grep -q 'Less than a minute left' "$TMP/panel"
check "progress: B to open it now" grep -q 'Hold B to open it now' "$TMP/panel"
left=$(pgrep -f "$TMP/sd/.tmp_update/bin/infoPanel" | wc -l)
check "progress panel closed" test "$left" -eq 0
check "original untouched" test "$(cat "$M/Metroid.pdf")" = scan
check "pdflight reads JPEG2000 at half size" test "$(cat "$TMP/pdflight_env")" = "reduce=1 pages=8"
printf '#!/bin/sh\necho "reduce=$GREEN_JPX_REDUCE pages=$GREEN_CACHE_PAGES mb=$GREEN_CACHE_MB" > "%s/green_env"\n' "$TMP" > "$TMP/envbin"
cp "$GD/green.bin" "$TMP/green.bin.keep"
cp "$TMP/envbin" "$GD/green.bin"
chmod +x "$GD/green.bin"
green "$M/Metroid.pdf"
check "Green gets robcodedev's settings" test "$(cat "$TMP/green_env")" = "reduce=2 pages=8 mb=20"
cp "$TMP/green.bin.keep" "$GD/green.bin"
chmod +x "$GD/green.bin"
green "$M/Metroid.pdf"
check "second time: no new copy, light copy opened" sh -c 'test "$(wc -l < "$1/calls")" -eq 1 && test "$(tail -n 1 "$1/opened")" = "$2/.light/Metroid.pdf"' _ "$TMP" "$M"
touch -t 203001010000 "$M/Metroid.pdf"
green "$M/Metroid.pdf"
check "a PDF dated years after its copy (wrong clock) is not made again" sh -c 'test "$(wc -l < "$1/calls")" -eq 1 && test "$(tail -n 1 "$1/opened")" = "$2/.light/Metroid.pdf"' _ "$TMP" "$M"
echo "a replaced, bigger scan" > "$M/Metroid.pdf"
touch -t 201001010000 "$M/Metroid.pdf"
green "$M/Metroid.pdf"
check "a replaced original (another size) is made light again" test "$(calls)" -eq 2
check "the copy notes the size of its original" test "$(cat "$M/.light/Metroid.pdf.size")" = "$(wc -c < "$M/Metroid.pdf" | tr -d ' ')"

echo text > "$M/Text.pdf"
echo skip > "$TMP/mode"
green "$M/Text.pdf"
check "not worth it: original opened" test "$(tail -n 1 "$TMP/opened")" = "$M/Text.pdf"
check "not worth it: noted, no copy" sh -c 'test -f "$1/.light/Text.pdf.skip" && test ! -e "$1/.light/Text.pdf"' _ "$M"
green "$M/Text.pdf"
check "not worth it: not tried again" test "$(calls)" -eq 3

echo scan > "$M/Bad.pdf"
echo fail > "$TMP/mode"
green "$M/Bad.pdf"
check "pdflight fails: original opened" test "$(tail -n 1 "$TMP/opened")" = "$M/Bad.pdf"
check "pdflight fails: no copy left behind" sh -c 'test ! -e "$1/.light/Bad.pdf" && test ! -e "$1/.light/Bad.pdf.tmp" && test ! -e "$1/.light/Bad.pdf.size"' _ "$M"
check "pdflight fails (memory, card full): tried again next time" sh -c 'test -f "$1/.light/Bad.pdf.fail" && test ! -e "$1/.light/Bad.pdf.skip"' _ "$M"
green "$M/Bad.pdf"
check "fails a second time: then noted" sh -c 'test -f "$1/.light/Bad.pdf.skip" && test ! -e "$1/.light/Bad.pdf.fail"' _ "$M"
before=$(calls)
green "$M/Bad.pdf"
check "and not tried at every opening" test "$(calls)" -eq "$before"
echo scan > "$M/Broken.pdf"
echo unreadable > "$TMP/mode"
green "$M/Broken.pdf"
check "a PDF pdflight cannot read: noted at once" test -f "$M/.light/Broken.pdf.skip"
echo scan > "$M/Full.pdf"
echo ok > "$TMP/mode"
mkdir -p "$TMP/dfbin"
printf '#!/bin/sh\necho "Filesystem 1K-blocks Used Available Use%% Mounted on"\necho "/dev/mmcblk0p1 1000 990 10 99%% /mnt/SDCARD"\n' > "$TMP/dfbin/df"
chmod +x "$TMP/dfbin/df"
before=$(calls)
_saved_path=$PATH; PATH="$TMP/dfbin:$PATH"; green "$M/Full.pdf"; _rc=$?; PATH=$_saved_path; rc $_rc
check "card full: the original, no copy tried" sh -c 'test "$(tail -n 1 "$1/opened")" = "$2/Full.pdf" && test "$(wc -l < "$1/calls")" -eq "$3"' _ "$TMP" "$M" "$before"

echo scan > "$M/Off.pdf"
touch "$TMP/sd/.tmp_update/config/.noPdfLight"
before=$(calls)
green "$M/Off.pdf"
check "switched off in Tweaks: original, no copy" sh -c 'test "$(tail -n 1 "$1/opened")" = "$2/Off.pdf" && test "$(wc -l < "$1/calls")" -eq "$3"' _ "$TMP" "$M" "$before"
rm -f "$TMP/sd/.tmp_update/config/.noPdfLight"

green "$M/.light/Metroid.pdf"
check "a light copy itself opens as it is" test "$(tail -n 1 "$TMP/opened")" = "$M/.light/Metroid.pdf"
green
check "no file: Green as it was" test "$(tail -n 1 "$TMP/opened")" = ""
green "$M/missing.pdf"
check "missing file: passed to Green" test "$(tail -n 1 "$TMP/opened")" = "$M/missing.pdf"

echo scan > "$M/Torn.pdf"
echo torn > "$TMP/mode"
green "$M/Torn.pdf"
check "a half-written progress line does not stop it" test "$(tail -n 1 "$TMP/opened")" = "$M/.light/Torn.pdf"

echo scan > "$M/Skip.pdf"
echo slow > "$TMP/mode"
( sleep 2; touch "$TMP/holdB" ) &
green "$M/Skip.pdf"
check "B held: the original opened now" test "$(tail -n 1 "$TMP/opened")" = "$M/Skip.pdf"
check "B held: no copy, no note, offered again" sh -c 'test ! -e "$1/.light/Skip.pdf" && test ! -e "$1/.light/Skip.pdf.tmp" && test ! -e "$1/.light/Skip.pdf.skip"' _ "$M"
left=$(pgrep -f "$GD/pdflight" | wc -l)
check "B held: pdflight stopped" test "$left" -eq 0

echo scan > "$M/Slow.pdf"
echo slow > "$TMP/mode"
PDFLIGHT_TMP="$TMP/t" sh "$GD/green" "$M/Slow.pdf" &
gpid=$!
sleep 2
kill -TERM $gpid
wait $gpid
check "stopped while making it: Green not opened" test "$(tail -n 1 "$TMP/opened")" != "$M/Slow.pdf"
check "stopped while making it: no partial copy" sh -c 'test ! -e "$1/.light/Slow.pdf.tmp" && test ! -e "$1/.light/Slow.pdf"' _ "$M"
left=$(pgrep -f "$GD/pdflight" | wc -l)
check "stopped while making it: pdflight ended" test "$left" -eq 0
pkill -f "$TMP/sd/.tmp_update/bin/infoPanel" 2> /dev/null
end

# ---- Kids Mode (App/KidsMode): in place of MainUI while armed ----

KIDS_APP="$ROOT/static/packages/App/Kids Mode/App/KidsMode"
KIDS_LOOP="$KIDS_APP/kid_mode_loop.sh"
KEYMON_C="$ROOT/src/keymon/keymon.c"

begin kids_mode_review_fixes
# Double press off while armed; the timer kept outside the app folder;
# a game that is not RetroArch ended with its children
for fn in place_on_card apply_keymap_override set_timer_minutes kill_tree; do
    eval "$(extract_fn "$KIDS_LOOP" $fn)"
done
backupdir=$TMP/km
keymapcfg=$TMP/keymap.json
keymapbackup=$backupdir/keymap.json.backup
keymapnone=$backupdir/keymap-was-absent
timer_backup=$backupdir/timer_minutes.txt
restart_keymon() { :; }
log() { :; }
update_remaining_now() { :; }
config_merge() { echo "merge $*" >> "$TMP/merges"; }
printf '{"ingame_single_press": 1, "ingame_long_press": 1, "ingame_double_press": 3}\n' > "$keymapcfg"
if command -v jq > /dev/null; then
    apply_keymap_override
    check "double press off while armed" test "$(jq -c '[.ingame_single_press, .ingame_long_press, .ingame_double_press]' "$keymapcfg")" = "[2,0,0]"
    check "the parent's keymap kept for the unlock" test "$(jq .ingame_double_press "$keymapbackup")" = 3
else
    skip "Kids Mode keymap override test (jq not installed)"
fi
rm -f "$keymapcfg" "$keymapbackup"
apply_keymap_override
check "no keymap before: the one written has the double press off" grep -q '"ingame_double_press": 0' "$keymapcfg"
set_timer_minutes 45
check "the timer is copied outside the app folder" test "$(cat "$timer_backup")" = 45
# The restore at the start of a run, as an update leaves kidmode.json
restore=$(sed -n '/# The same update took the play timer with it/,/^        fi$/p' "$KIDS_LOOP")
configfile=$TMP/kidmode.json
printf '{"pin_hash": ""}\n' > "$configfile"
rm -f "$TMP/merges"
if command -v jq > /dev/null; then
    # The start reads kidmode.json first (load_config_cache: cfg_has_timer)
    eval "$(extract_fn "$KIDS_LOOP" load_config_cache)"
    profile_preferences_file=$TMP/no-prefs.json
    timer_minutes_file=$TMP/timer_minutes_now
    load_config_cache
    eval "$restore"
    check "after an update: the timer comes back" grep -q 'timer_minutes = \$m' "$TMP/merges"
    printf '{"timer_minutes": 10}\n' > "$configfile"
    rm -f "$TMP/merges"
    load_config_cache
    eval "$restore"
    check "a timer in kidmode.json is left as it is" test ! -e "$TMP/merges"
else
    skip "Kids Mode timer restore test (jq not installed)"
fi
# kill_tree: launch.sh and the emulator under the shell of cmd_to_run.sh
sh -c 'sh -c "sleep 30 & sleep 30 & wait" & wait' &
top=$!
sleep 0.3
kill_tree $top
sleep 0.3
left=$(pgrep -P $top 2> /dev/null; for c in $(pgrep -P $top 2> /dev/null); do pgrep -P $c; done)
check "the whole tree is ended" sh -c '! kill -0 "$1" 2> /dev/null' _ $top
check "nothing left under it${left:+: $left}" test -z "$left"
unset -f place_on_card apply_keymap_override set_timer_minutes kill_tree restart_keymon log update_remaining_now config_merge
end

begin kids_mode_app_gone_gives_the_saves_back
# Armed, then App/KidsMode removed (Reinstall, deleted on a computer): the
# parent's saves were left parked in Saves/KidsMode
eval "$(extract_fn "$RUNTIME" kids_mode_restore_parked_saves | sed "s#/mnt/SDCARD#$TMP/sd#g")"
eval "$(extract_fn "$RUNTIME" kids_mode_cleanup_if_disarmed | sed "s#/mnt/SDCARD#$TMP/sd#g")"
log() { :; }
kids_mode_loop=$TMP/sd/App/KidsMode/kid_mode_loop.sh
mkdir -p "$TMP/sd/Saves/KidsMode/profile-parked-saves" "$TMP/sd/Saves/KidsMode/profile-parked-states" \
    "$TMP/sd/Saves/CurrentProfile/saves" "$TMP/sd/Saves/CurrentProfile/states"
echo parent > "$TMP/sd/Saves/KidsMode/profile-parked-saves/Tetris.srm"
echo parent > "$TMP/sd/Saves/KidsMode/profile-parked-states/Tetris.state.auto"
echo child > "$TMP/sd/Saves/CurrentProfile/saves/Tetris.srm"
echo Guest > "$TMP/sd/Saves/KidsMode/source_profile.txt"
touch "$TMP/sd/.kidmode" "$TMP/sd/Saves/KidsMode/profile_isolation_active" "$TMP/sd/Saves/KidsMode/retroarch.cfg.backup"
kids_mode_cleanup_if_disarmed
check "the parent's save is back" test "$(cat "$TMP/sd/Saves/CurrentProfile/saves/Tetris.srm")" = parent
check "the parent's state is back" test -f "$TMP/sd/Saves/CurrentProfile/states/Tetris.state.auto"
check "the child's save kept in KidsProfile/Guest" test "$(cat "$TMP/sd/Saves/KidsProfile/Guest/saves/Tetris.srm")" = child
check "nothing parked any more" test ! -e "$TMP/sd/Saves/KidsMode/profile-parked-saves" -a ! -e "$TMP/sd/Saves/KidsMode/profile-parked-states"
check ".kidmode removed" test ! -e "$TMP/sd/.kidmode"
check "the other marks stay for the app's own cleanup" test -f "$TMP/sd/Saves/KidsMode/retroarch.cfg.backup"
rm -rf "$TMP/sd/Saves/KidsMode/profile-parked-"*
kids_mode_cleanup_if_disarmed
check "nothing parked: nothing changes" test "$(cat "$TMP/sd/Saves/CurrentProfile/saves/Tetris.srm")" = parent
unset -f kids_mode_restore_parked_saves kids_mode_cleanup_if_disarmed log
end

begin kids_mode_runtime_in_place_of_mainui
sysdir=$TMP
eval "$(extract_fn "$RUNTIME" kids_mode_armed | sed "s#/mnt/SDCARD/.kidmode#$TMP/.kidmode#")"
eval "$(extract_fn "$RUNTIME" check_main_ui)"
eval "$(extract_fn "$RUNTIME" check_switcher)"
kids_mode_loop=$TMP/loop.sh
launch_kids_mode() { echo kids >> "$TMP/calls"; }
launch_main_ui() { echo mainui >> "$TMP/calls"; }
launch_switcher() { echo switcher >> "$TMP/calls"; }
check_off_order() { :; }
log() { :; }
sync() { :; }
check_main_ui
check "not armed: MainUI" test "$(cat "$TMP/calls")" = mainui
: > "$TMP/.kidmode"
check_main_ui
check "armed, Kids Mode not installed: MainUI" test "$(tail -n 1 "$TMP/calls")" = mainui
: > "$kids_mode_loop"
check_main_ui
check "armed: Kids Mode in place of MainUI" test "$(tail -n 1 "$TMP/calls")" = kids
echo game > "$sysdir/cmd_to_run.sh"
: > "$TMP/calls"
check_main_ui
check "a game to launch: neither (launch_game runs it)" test ! -s "$TMP/calls"
: > "$sysdir/.runGameSwitcher"
check_switcher
check "armed: never the GameSwitcher (the parent's recent games)" sh -c 'test ! -s "$1/calls" && test ! -e "$1/.runGameSwitcher"' _ "$TMP"
rm -f "$TMP/.kidmode"
: > "$sysdir/.runGameSwitcher"
check_switcher
check "not armed: the GameSwitcher as before" test "$(cat "$TMP/calls")" = switcher
boot=$(sed -n '/^main() {/,/^}/p' "$RUNTIME")
check "at boot: Kids Mode first, then a game it left (no startup app)" sh -c 'printf "%s\n" "$1" | awk "/if kids_mode_armed; then/ { k = NR } k && /launch_kids_mode/ && !l { l = NR } l && /state_change check_game/ && !g { g = NR } /startup_app=/ { a = NR } END { exit !(k && l > k && g > l && a > g) }"' _ "$boot"
unset -f launch_kids_mode launch_main_ui launch_switcher check_off_order log sync check_main_ui check_switcher kids_mode_armed
end

begin sd_read_only_no_relaunch_loop
# A read-only card: cmd_to_run.sh can't be removed when an app or a game
# ends, so check_game would start it again at once, forever. Instead: a
# message, then the console turns off.
sysdir="$TMP/sys"; mkdir -p "$sysdir"
eval "$(extract_fn "$RUNTIME" kids_mode_armed | sed "s#/mnt/SDCARD/.kidmode#$TMP/.kidmode#")"
eval "$(extract_fn "$RUNTIME" check_switcher)"
eval "$(extract_fn "$RUNTIME" sd_read_only_stop)"
rm -f "$TMP/.kidmode" "$sysdir/.runGameSwitcher" /tmp/quick_switch
check_off_order() { :; }
log() { :; }
sync() { :; }
infoPanel() { echo "panel $2" >> "$TMP/calls"; }
shutdown() { echo shutdown >> "$TMP/calls"; }
echo app > "$sysdir/cmd_to_run.sh"
: > "$TMP/calls"
check_switcher
check "writable card: the command goes, nothing shown" sh -c 'test ! -e "$1/cmd_to_run.sh" && test ! -s "$2"' _ "$sysdir" "$TMP/calls"
echo app > "$sysdir/cmd_to_run.sh"
rm() { return 1; } # read-only: nothing can be removed
check_switcher
unset -f rm
check "read-only card: the message, then the console turns off" test "$(tr '\n' ' ' < "$TMP/calls")" = "panel SD card is read-only shutdown "
: > "$TMP/calls"
: > "$sysdir/.runGameSwitcher"
check_switcher() { :; }
eval "$(extract_fn "$RUNTIME" check_switcher)"
launch_switcher() { echo switcher >> "$TMP/calls"; }
check_switcher
check "the GameSwitcher keeps the command on purpose: no message" test "$(cat "$TMP/calls")" = switcher
rm -f "$sysdir/.runGameSwitcher"
msg=$(sed -n 's/.*infoPanel --title "SD card is read-only" --message "\(.*\)" --ok$/\1/p' "$RUNTIME")
check "the message fits infoPanel (under 256 chars)" test ${#msg} -gt 0 -a ${#msg} -lt 256
long=$(printf '%s' "$msg" | sed 's/\\n/\n/g' | awk 'length > 38' | head -n 1)
check "lines of 38 characters or less ($long)" test -z "$long"
# over 6 lines (INFOPANEL_DIALOG_MAX_LINES) it was the full page with
# B CANCEL and A OK instead of the dialog with OK alone (--ok)
check "6 lines at most: the dialog, OK alone" test "$(printf '%s' "$msg" | sed 's/\\n/\n/g' | wc -l)" -le 5
unset -f check_off_order log sync infoPanel shutdown launch_switcher check_switcher sd_read_only_stop kids_mode_armed
end

begin kids_mode_runtime_starts_the_launcher
sysdir=$TMP
mkdir -p "$sysdir/bin"
eval "$(extract_fn "$RUNTIME" launch_kids_mode)"
eval "$(extract_fn "$RUNTIME" fb_probe_fields)"
log() { :; }
start_audioserver() { echo audio >> "$TMP/calls"; }
notify_resolution_change() { echo notified >> "$TMP/calls"; }
kids_mode_loop=$TMP/loop.sh
printf 'echo "$KIDSMODE_HOST $1" > "%s/loop"\n' "$TMP" > "$kids_mode_loop"
launch_kids_mode
check "started as the host, to run" test "$(cat "$TMP/loop")" = "runtime run"
check "audio server up" grep -q audio "$TMP/calls"
printf '#!/bin/sh\n[ "$1" = --probe ] && { echo "$PROBE"; exit 0; }\necho "$*" >> "%s/fbmode"\n' "$TMP" > "$sysdir/bin/fbmode"
chmod +x "$sysdir/bin/fbmode"
check "640x480 devices: no mode change" test ! -e "$TMP/fbmode"
: > $TMP/new_res_available
eval "$(extract_fn "$RUNTIME" launch_kids_mode | sed "s#/tmp/new_res_available#$TMP/new_res_available#")"
export PROBE="640x480 virtual 640x1440 bpp 32 line_length 2560 pages 3"; launch_kids_mode; _rc=$?; unset PROBE; rc $_rc
check "752x560 devices, MainUI's 3 pages: two 640x480 pages" sh -c 'grep -q "^640x480 --pages 2 " "$1/fbmode" && grep -q notified "$1/calls"' _ "$TMP"
: > "$TMP/fbmode"
export PROBE="640x480 virtual 640x960 bpp 32 line_length 2560 pages 2"; launch_kids_mode; _rc=$?; unset PROBE; rc $_rc
check "already two 640x480 pages: left alone" test ! -s "$TMP/fbmode"
rm -f $TMP/new_res_available
unset -f launch_kids_mode fb_probe_fields log start_audioserver notify_resolution_change
cd "$ROOT" # launch_kids_mode goes to $sysdir, removed by end
end

begin kids_mode_loop_hands_games_to_runtime
sysdir=$TMP
game_handoff_file=$TMP/handoff
reset_cfg=$TMP/reset.cfg
eval "$(extract_fn "$KIDS_LOOP" run_game_cmd)"
eval "$(extract_fn "$KIDS_LOOP" finish_game_handoff)"
eval "$(extract_fn "$KIDS_LOOP" strip_reset_appendconfig)"
wait_for_game_environment() { echo prepared >> "$TMP/calls"; }
allow_onion_battery_warning_for_game() { echo battery >> "$TMP/calls"; }
log() { :; }
printf './retroarch -v --appendconfig "%s" -L core.so "$1"\n' "$reset_cfg" > "$TMP/launch.sh"
printf 'LD_PRELOAD=/mnt/SDCARD/miyoo/lib/libpadsp.so "%s" "%s/Roms/GBA/game.gba"\n' "$TMP/launch.sh" "$TMP" > "$sysdir/cmd_to_run.sh"
: > "$reset_cfg"
(run_game_cmd; echo "returned" > "$TMP/returned")
check "the script ends, for runtime.sh to launch the game" test ! -e "$TMP/returned"
check "the game stays in cmd_to_run.sh" grep -q game.gba "$sysdir/cmd_to_run.sh"
check "its launch script remembered" test "$(cat "$game_handoff_file")" = "$TMP/launch.sh"
check "set up first, Onion's battery warning back for the game" test "$(cat "$TMP/calls")" = "prepared
battery"
finish_game_handoff
check "back from it: handled" test $? -eq 0
check "Start over taken out of the launch script again" sh -c '! grep -q appendconfig "$1/launch.sh"' _ "$TMP"
check "and its file removed" test ! -e "$reset_cfg"
finish_game_handoff
check "no game handed over: nothing to do" test $? -eq 1
check "back from a game: the launcher on it, not resuming a video" sh -c "sed -n '/^cmd_run() {/,/^}/p' '$KIDS_LOOP' | awk '/load_state_cache/ { l = NR } /if finish_game_handoff; then/ { f = NR } /initial_mode=carousel/ { c = NR } /initial_mode\" = running/ && !r { r = NR } END { exit !(l && f > l && c > f && r > c) }'"
unset -f run_game_cmd finish_game_handoff strip_reset_appendconfig wait_for_game_environment allow_onion_battery_warning_for_game log
end

# Turned off during a game, Kids Mode started the last video, then the game
# with no carousel in between (Veuks): cmd_run's part that resumes, run with
# each state a power off leaves
begin kids_mode_resumes_what_was_on_screen
sysdir=$TMP
videosdir=$TMP/v
last_game_file=$TMP/last_game
last_artwork_file=$TMP/none
mkdir -p "$TMP/v" "$TMP/Roms"
: > "$TMP/v/film.mp4"; : > "$TMP/Roms/a.gb"; : > "$TMP/launch.sh"
printf '%s\n' "$TMP/launch.sh" "$TMP/Roms/a.gb" > "$last_game_file"
{
    echo 'kids_resume() {'
    awk '/^    # Resume only what was genuinely running/ { on = 1 } on && /^    while \[ -f "\$flagfile" \]; do/ { exit } on' "$KIDS_LOOP"
    echo '}'
} > "$TMP/resume.sh"
check "the part is found" sh -c 'grep -q play_video "$1" && grep -q run_game_cmd "$1"' _ "$TMP/resume.sh"
. "$TMP/resume.sh"
timer_remaining() { echo "$_left"; }
log() { :; }
state_save() { :; }
build_game_cmd() { :; }
is_game_cmd() { :; }
play_video() { printf 'video '; }
run_game_cmd() { printf game; exit 0; } # the script ends: runtime.sh runs it
resumed() { # floor, mode, cmd_to_run.sh left (y)
    rm -f "$TMP/cmd_to_run.sh"
    [ "$3" != y ] || echo game > "$TMP/cmd_to_run.sh"
    (active_floor=$1 initial_mode=$2 last_video=$TMP/v/film.mp4 active_folder=; kids_resume; printf carousel)
}
_left=30
check "off during a game: the game" test "$(resumed games running y)" = game
check "the same with cmd_to_run.sh gone already" test "$(resumed games running)" = game
check "off during a video: the video, then the carousel" test "$(resumed videos running)" = "video carousel"
check "off in the carousel: the carousel" test "$(resumed games carousel)$(resumed videos carousel)" = carouselcarousel
_left=0
check "no play time left: the carousel" test "$(resumed games running y)$(resumed videos running)" = carouselcarousel
unset -f kids_resume timer_remaining log state_save build_game_cmd is_game_cmd play_video run_game_cmd resumed
end

begin kids_mode_loop_writes_games_as_mainui
sysdir=$TMP
miyoodir=/mnt/SDCARD/miyoo
reset_cfg=$TMP/kidmode_reset.cfg
eval "$(extract_fn "$KIDS_LOOP" build_game_cmd | sed "s#/tmp/reset_game#$TMP/reset_game#g")"
eval "$(extract_fn "$KIDS_LOOP" strip_reset_appendconfig)"
mkdir -p "$TMP/Roms/GBA" "$TMP/Emu/GBA/.game_config"
echo rom > "$TMP/Roms/GBA/game.gba"
printf './retroarch -v --appendconfig "%s" -L core.so "$1"\n' "$reset_cfg" > "$TMP/Emu/GBA/launch.sh"
build_game_cmd "$TMP/Emu/GBA/launch.sh" "$TMP/Emu/GBA/../../Roms/GBA/game.gba"
check "as MainUI writes it (runtime.sh picks the core)" test "$(cat "$sysdir/cmd_to_run.sh")" = "LD_PRELOAD=/mnt/SDCARD/miyoo/lib/libpadsp.so \"$TMP/Emu/GBA/launch.sh\" \"$TMP/Roms/GBA/game.gba\""
check "no reset flag to resume" test ! -e "$TMP/reset_game"
check "an older version's Start over taken out of the launch script" sh -c '! grep -q appendconfig "$1"' _ "$TMP/Emu/GBA/launch.sh"
build_game_cmd "$TMP/Emu/GBA/launch.sh" "$TMP/Roms/GBA/game.gba" fresh
check "Start over: Onion's reset-game flag (runtime.sh adds /tmp/reset.cfg)" test -e "$TMP/reset_game"
check "runtime.sh still knows that flag" grep -q 'if \[ -f /tmp/reset_game \]; then' "$RUNTIME"
check "and takes the flag away if the game does not use it" sh -c "sed -n '/^finish_game_handoff() {/,/^}/p' '$KIDS_LOOP' | grep -q '/tmp/reset_game'"
unset -f build_game_cmd strip_reset_appendconfig
end

begin kids_mode_loop_leaves_shutdown_to_runtime
eval "$(extract_fn "$KIDS_LOOP" check_off_order | sed -e "s#/tmp/.offOrder#$TMP/.offOrder#" -e "s#/tmp/shutting_down#$TMP/shutting_down#")"
stop_ticker() { echo ticker-stopped >> "$TMP/calls"; }
log() { :; }
(check_off_order End; echo continued > "$TMP/cont")
check "no shutdown asked: carries on" test -e "$TMP/cont"
rm -f "$TMP/cont"
: > "$TMP/.offOrder"
(check_off_order End; echo continued > "$TMP/cont")
check "shutdown: play time saved, the script ends (runtime.sh shuts down)" sh -c 'test ! -e "$1/cont" && grep -q ticker-stopped "$1/calls"' _ "$TMP"
check "it no longer shuts down by itself" sh -c "! sed -n '/^check_off_order() {/,/^}/p' '$KIDS_LOOP' | grep -q '^ *shutdown\$'"
unset -f check_off_order stop_ticker log
end

# The shutdown screen was drawn in the dark: keymon turns the backlight off
# when POWER goes down in Kids Mode, nobody turned it on again (Veuks)
begin kids_mode_shutdown_screen_is_lit
sysdir=$TMP
kids_mode_loop=$TMP/loop.sh
: > "$kids_mode_loop"
eval "$(extract_fn "$RUNTIME" kids_mode_armed | sed "s#/mnt/SDCARD/.kidmode#$TMP/.kidmode#")"
eval "$(extract_fn "$RUNTIME" kids_mode_light_off_screen | sed "s#/sys/class/pwm/pwmchip0/pwm0/duty_cycle#$TMP/light#")"
eval "$(extract_fn "$RUNTIME" check_off_order | sed "s#/tmp/#$TMP/#g")"
save_console_position() { :; }
save_settings() { :; }
save_romwinidx() { :; }
run_scripts_in() { :; }
sysjson_get() { echo "$_level"; }
bootScreen() { command sleep 0.3; cat "$TMP/light" > "$TMP/while_drawn"; echo "$1" > "$TMP/screen"; }
sleep() { :; }
shutdown() { cat "$TMP/light" > "$TMP/at_shutdown"; }
: > "$TMP/.offOrder"
: > "$TMP/.kidmode"
_level=10
echo 0 > "$TMP/light"; check_off_order End
check "Kids Mode: dark while it is drawn, then lit as set" test "$(cat "$TMP/screen" "$TMP/while_drawn" "$TMP/at_shutdown" | tr '\n' ' ')" = "End 0 100 "
_level=
echo 0 > "$TMP/light"; check_off_order End
check "the level can't be read: lit all the same" test "$(cat "$TMP/at_shutdown")" = 35
rm -f "$TMP/.kidmode"
echo 42 > "$TMP/light"; check_off_order End
wait
check "not Kids Mode: the backlight is left alone" test "$(cat "$TMP/at_shutdown")" = 42
check "during a game keymon draws it, and lights it" sh -c 'sed -n "/^void deepsleep(void)/,/^}/p" "$1" | grep -A5 "showBootScreen(\"End_Save\");" | grep -A1 "if (kidsmode_active())" | grep -q "display_setBrightness(settings.brightness);"' _ "$KEYMON_C"
unset -f kids_mode_armed kids_mode_light_off_screen check_off_order save_console_position save_settings save_romwinidx run_scripts_in sysjson_get bootScreen sleep shutdown
end

begin kids_mode_loop_redonion_hooks
sysdir=$TMP
checkoff_src="$KIDS_APP/kidmode_checkoff.sh"
checkoff_dst=$TMP/checkoff/kidmode_checkoff.sh
hook_checked=$TMP/hook_checked
eval "$(extract_fn "$KIDS_LOOP" install_hook)"
log() { :; }
mkdir -p "$TMP/startup"
: > "$TMP/startup/kidmode_boot.sh"
install_hook
check "the standalone boot hook goes" test ! -e "$TMP/startup/kidmode_boot.sh"
check "the shutdown hook installed" cmp -s "$checkoff_src" "$checkoff_dst"
check "run only when runtime.sh starts it" grep -q '\[ "$kids_host" = runtime \] || exit 0' "$KIDS_LOOP"
check "no separate keymon any more" sh -c "! grep -q 'bin/keymon\|killall keymon' '$KIDS_LOOP'"
check "keymon reads the keymap again instead" sh -c "sed -n '/^restart_keymon() {/,/^}/p' '$KIDS_LOOP' | grep -q 'touch /tmp/settings_changed'"
check "keymon's Kids Mode flag set while it runs, removed when it ends" sh -c "grep -q 'touch \"\$kidsmode_active_flag\"' '$KIDS_LOOP' && sed -n '/^disarm() {/,/^}/p' '$KIDS_LOOP' | grep -q kidsmode_active_flag"
check "the loop lock released when the script ends" grep -q '^trap release_loop_lock EXIT' "$KIDS_LOOP"
check "the Apps entry only arms (runtime.sh starts the launcher)" sh -c "grep -q '\[ -f /mnt/SDCARD/.kidmode \] && exit 0' '$KIDS_APP/launch.sh' && ! grep -q 'kid_mode_loop.sh run' '$KIDS_APP/launch.sh'"
unset -f install_hook log
end

begin kids_mode_video_overlay
# Parent Menu > Other options > Video overlay: kidui keeps the choice in
# Saves/KidsMode/video_overlay, kid_mode_loop.sh hands its PNG to KidsPlay
# as VC_OVERLAY, for videos only (Veuks).
sed -n '/# The video overlay (Parent Menu > Other options/,/^    theme_config=/p' "$KIDS_LOOP" | sed '$d' > "$TMP/overlay_block.sh"
check "the overlay block is found" test -s "$TMP/overlay_block.sh"
overlay_for() { # media_kind, choice (or "none")
    (
        appdir="$TMP/kapp" backupdir="$TMP/ksaves" media_kind=$1
        log() { :; }
        mkdir -p "$appdir/overlays" "$backupdir"
        : > "$appdir/overlays/lcd_grid_fine.png"; : > "$appdir/overlays/scanlines_light.png"
        rm -f "$backupdir/video_overlay"
        [ "$2" = none ] || echo "$2" > "$backupdir/video_overlay"
        . "$TMP/overlay_block.sh"
        echo "${video_overlay:-none}"
    )
}
check "Off (no file): none" test "$(overlay_for video none)" = none
check "LCD grid: lcd_grid_fine.png" test "$(overlay_for video lcd_grid)" = "$TMP/kapp/overlays/lcd_grid_fine.png"
check "Scanlines: scanlines_light.png" test "$(overlay_for video scanlines)" = "$TMP/kapp/overlays/scanlines_light.png"
check "not for music" test "$(overlay_for audio lcd_grid)" = none
check "an unknown choice: none" test "$(overlay_for video ../../etc/passwd)" = none
rm -f "$TMP/kapp/overlays/lcd_grid_fine.png"
check "a missing PNG: none" test "$( ( appdir="$TMP/kapp" backupdir="$TMP/ksaves" media_kind=video; log() { :; }; echo lcd_grid > "$backupdir/video_overlay"; . "$TMP/overlay_block.sh"; echo "${video_overlay:-none}" ) )" = none
check "passed to KidsPlay for videos" grep -q 'VC_OVERLAY="$video_overlay"' "$KIDS_LOOP"
check "only once (the video call, not the audio one)" test "$(grep -c 'VC_OVERLAY=' "$KIDS_LOOP")" -eq 1
check "the two PNGs ship with Kids Mode" sh -c "test -s '$KIDS_APP/overlays/lcd_grid_fine.png' && test -s '$KIDS_APP/overlays/scanlines_light.png'"
check "kidui writes the names the loop reads" sh -c "grep -q 'lcd_grid\\\\n' '$ROOT/src/kidsMode/videoui.c' && grep -q 'scanlines\\\\n' '$ROOT/src/kidsMode/videoui.c' && grep -q 'Saves/KidsMode/video_overlay' '$ROOT/src/kidsMode/videoui.c'"
check "KidsPlay reads VC_OVERLAY for videos only" sh -c "grep -q 'if (!kp.audio_only)' '$ROOT/src/kidsMode/kidsplay-src/kidsplay_ui.inc' && grep -q 'kp_load_screen_overlay(getenv(\"VC_OVERLAY\"))' '$ROOT/src/kidsMode/kidsplay-src/kidsplay_ui.inc'"
unset -f overlay_for
end

begin kids_mode_checkoff_saves_play_time
sed -e "s#/mnt/SDCARD/.kidmode#$TMP/.kidmode#" -e "s#/tmp/kidsmode_timer_used#$TMP/used#" \
    -e "s#/mnt/SDCARD/Saves/KidsMode#$TMP/saves#" "$KIDS_APP/kidmode_checkoff.sh" > "$TMP/off.sh"
mkdir -p "$TMP/saves"
printf '2026-11-12\n100\n300\n' > "$TMP/saves/timer_state.txt"
echo 640 > "$TMP/used"
sh "$TMP/off.sh"
check "not armed: nothing written" test "$(sed -n 2p "$TMP/saves/timer_state.txt")" = 100
: > "$TMP/.kidmode"
sh "$TMP/off.sh"
check "armed: the time used saved, the extra time kept" sh -c 'test "$(sed -n 2,3p "$1")" = "640
300"' _ "$TMP/saves/timer_state.txt"
echo "" > "$TMP/used"
sh "$TMP/off.sh"
check "no counter: left alone" test "$(sed -n 2p "$TMP/saves/timer_state.txt")" = 640
end

begin kids_mode_binaries_stripped
# Veuks' release workflow strips them; the repository's copies were not.
for f in bin/kidsplay bin/fb_reset lib/libminivsync.so; do
    check "$f: no debug symbols (.symtab)" sh -c '! grep -q "\.symtab" "$1"' _ "$KIDS_APP/$f"
done
end

begin kids_mode_balanced_decoding
# MiniCinema 1.2.4's Balanced in KidsPlay (robcodedev): fast decoding and
# the loop filter skipped on non-reference frames at every size, all
# frames above 720p, for video only. The binary is built from it: "+fast"
# is only in the decoder options this code sets.
KP="$ROOT/src/kidsMode/kidsplay-src/ffplay.c"
KB="$ROOT/static/packages/App/Kids Mode/App/KidsMode/bin/kidsplay"
sed -n '/^static int stream_component_open/,/avcodec_open2(avctx/p' "$KP" > "$TMP/open.c"
check "video only" grep -q 'if (avctx->codec_type == AVMEDIA_TYPE_VIDEO) {' "$TMP/open.c"
check "loop filter: noref, all above 720p" grep -q 'av_dict_set(&opts, "skip_loop_filter", big ? "all" : "noref", 0);' "$TMP/open.c"
check "fast decoding at every size" grep -q 'av_dict_set(&opts, "flags2", "+fast", 0);' "$TMP/open.c"
check "no frame skipped on purpose" sh -c "! grep -q 'skip_frame' '$TMP/open.c'"
check "kidsplay built with it" sh -c "strings '$KB' | grep -q '^+fast$'"
end

begin kids_mode_audio_ahead_of_video
# MiniCinema 1.2.9's audio side in KidsPlay (robcodedev): 16 decoded audio
# frames instead of 9, and the audio decoder at high priority, so video
# decoding does not starve the sound (Veuks). The binary is built from it.
KP="$ROOT/src/kidsMode/kidsplay-src/ffplay.c"
KB="$ROOT/static/packages/App/Kids Mode/App/KidsMode/bin/kidsplay"
check "16 decoded audio frames" grep -q '^#define SAMPLE_QUEUE_SIZE 16$' "$KP"
sed -n '/^static int audio_thread(void \*arg)/,/^    do {/p' "$KP" > "$TMP/audio_thread.c"
check "audio thread at high priority, before decoding" grep -q 'SDL_SetThreadPriority(SDL_THREAD_PRIORITY_HIGH)' "$TMP/audio_thread.c"
check "kidsplay built with it" sh -c "strings '$KB' | grep -q 'KidsPlay audio thread priority'"
end

begin kids_mode_parent_menu_pill_not_theme_coloured
# The timer pill's fill is fixed: its text must be too, or a theme with dark
# text hides it (zazzagone, 4.6.0-b3).
fn=$(sed -n '/^static void renderMenu(List \*list, int remaining)/,/^}/p' "$ROOT/src/kidsMode/videoui.c")
check "the pill's text not in a theme colour" sh -c '! printf "%s\n" "$1" | grep -q "chip_font, theme()"' _ "$fn"
check "the pill's text in its fixed colour" sh -c 'printf "%s\n" "$1" | grep -q "KIDS_PILL_TEXT_R"' _ "$fn"
check "the pill placed left of the theme's battery" sh -c 'printf "%s\n" "$1" | grep -q "right = kids_pill_right("' _ "$fn"
end

begin kids_mode_huge_covers_left_out
# A 4000x3000 PNG cover took kidui to 81 MB on a Mini Plus (stability
# review b3): every cover goes through the size check (artwork_size.h).
fn=$(sed -n '/^static SDL_Surface \*loadArtworkImage(const char \*path)/,/^}/p' "$ROOT/src/kidsMode/videoui.c")
check "the loader reads the PNG size first" sh -c 'printf "%s\n" "$1" | grep -q "artwork_size_ok(head, n, &w, &h)"' _ "$fn"
check "a large cover is read a row at a time, not left out" sh -c 'printf "%s\n" "$1" | grep -q "= loadLargeArtwork(path);"' _ "$fn"
fn=$(sed -n '/^static SDL_Surface \*prepareArtwork(int index)/,/^}/p' "$ROOT/src/kidsMode/videoui.c")
check "covers opened through the size check" sh -c 'printf "%s\n" "$1" | grep -q "loadArtworkImage(imgpath)"' _ "$fn"
check "no cover opened without it" sh -c '! printf "%s\n" "$1" | grep -q "IMG_Load("' _ "$fn"
end

begin kids_mode_covers_hint_png_only
# kidui shows PNG covers only (the Mini's image library cannot open JPEG),
# up to 8192 a side (artwork_large.h): the hint in every Imgs says so, and
# the README, which said JPG was accepted and nothing about the size.
for f in "$ROOT/static/packages/App/Kids Mode/Media/KidsMode"/*/*/Imgs/ADD_COVERS_HERE.txt; do
    check "${f#$ROOT/}: PNG only" grep -q 'Covers must be PNG files' "$f"
    check "${f#$ROOT/}: 8192 at most" grep -q 'up to 8192 x 8192 pixels' "$f"
done
KIDS_README="$ROOT/static/packages/App/Kids Mode/App/KidsMode/README.md"
check "the README: PNG only" grep -q 'Covers must be PNG files' "$KIDS_README"
check "the README: 8192 at most" grep -q 'up to 8192 × 8192 pixels' "$KIDS_README"
check "the README: no JPG cover in its examples" sh -c '! grep -q "[.]jpg" "$1"' _ "$KIDS_README"
check "8192 is what the reader takes" grep -q 'define ARTWORK_LARGE_SIDE 8192u' "$ROOT/src/kidsMode/artwork_large.h"
end

begin kids_mode_keymon_behaviour_only_while_armed
check "Kids Mode known by its /tmp flag" grep -q 'return temp_flag_get("kidsmode");' "$KEYMON_C"
fn=$(sed -n '/^void suspend_exec(int timeout)/,/^}/p' "$KEYMON_C")
check "suspend: the LCD controller kept on in Kids Mode only" sh -c 'printf "%s\n" "$1" | grep -q "if (!kids)" && printf "%s\n" "$1" | grep -c "if (!kids)" | grep -q 3' _ "$fn"
check "POWER: a dimmed Kids Mode screen only wakes" grep -q 'else if (kids_dimmed_at_power_press)' "$KEYMON_C"
check "VOL+ does not unmute in Kids Mode" grep -q 'if (settings.mute && kidsmode_active())' "$KEYMON_C"
check "no MENU+B blue light toggle in Kids Mode" grep -q 'kidsmode_active()) {' "$KEYMON_C"
check "a playing video is not inactivity" grep -q 'temp_flag_get("kidsmode_media_playing")' "$KEYMON_C"
begin disp_csc_reset_uses_mainui_formulas
CSCR="$ROOT/static/build/.tmp_update/script/disp_csc_reset.sh"
mkdir -p "$TMP/bin"
printf '#!/bin/sh\nexec %s "$@"\n' "$(command -v jq)" > "$TMP/bin/jq"
chmod +x "$TMP/bin/jq"
sed -e "s#/appconfigs/system.json#$TMP/system.json#" -e "s#/proc/mi_modules/mi_disp/mi_disp0#$TMP/mi_disp0#g" \
    -e "s#/tmp/deviceModel#$TMP/deviceModel#g" \
    -e "s#^export PATH=.*#export PATH=\"$TMP/bin:\$PATH\"#" "$CSCR" > "$TMP/cscr.sh"
echo '{"lumination": 7, "hue": 10, "saturation": 12, "contrast": 15}' > "$TMP/system.json"
: > "$TMP/mi_disp0"
printf 285 > "$TMP/deviceModel"
sh "$TMP/cscr.sh" > /dev/null 2>&1
check "same values as Settings > Display and the Flip at boot" test "$(cat "$TMP/mi_disp0")" = "csc 0 3 60 50 42 60 0 0"
# No lumination: the model's default (10 on the Mini+ and Flip, 7 on the Mini)
echo '{"hue": 10, "saturation": 12, "contrast": 15}' > "$TMP/system.json"
for m in 285:45 354:45 283:42 none:42; do
    if [ "${m%%:*}" = none ]; then rm -f "$TMP/deviceModel"; else printf '%s' "${m%%:*}" > "$TMP/deviceModel"; fi
    : > "$TMP/mi_disp0"
    sh "$TMP/cscr.sh" > /dev/null 2>&1
    check "no lumination on model ${m%%:*}: its default" test "$(cat "$TMP/mi_disp0")" = "csc 0 3 60 50 ${m##*:} 60 0 0"
done
rm -f "$TMP/deviceModel"
fl=$(sed -n '/^restore_display_colours() {/,/^}/p' "$RUNTIME" | grep -o 'csc 0 3 [^>]*')
check "runtime.sh's formulas are the same" test "$fl" = 'csc 0 3 $(((_c + 15) * 2)) $((_h * 5)) $((_l + 35)) $((_s * 5)) 0 0" '
end

begin disp_csc_reset_repairs_lost_colour_processing
CSCR="$ROOT/static/build/.tmp_update/script/disp_csc_reset.sh"
mkdir -p "$TMP/bin"
sed -e "s#^export sysdir=.*#export sysdir=\"$TMP\"#" -e "s#/proc/mi_modules/mi_disp/mi_disp0#$TMP/mi_disp0#g" \
    -e "s#^export PATH=.*#export PATH=\"$TMP/bin:\$PATH\"#" "$CSCR" > "$TMP/cscr.sh"
printf '#!/bin/sh\necho "killall $*" >> "%s/calls"\n[ "$*" = "-0 disp_init" ] && [ -e "%s/di_running" ] && exit 0\n[ "$1" = -0 ] && exit 1\nexit 0\n' "$TMP" "$TMP" > "$TMP/bin/killall"
printf '#!/bin/sh\necho disp_init >> "%s/calls"\nsleep 0.3\necho " Interface DevTiming CscMatrix Luma" >> "%s/mi_disp0"\n' "$TMP" "$TMP" > "$TMP/bin/disp_init"
chmod +x "$TMP/bin/killall" "$TMP/bin/disp_init"
echo " Interface DevTiming CscMatrix Luma" > "$TMP/mi_disp0"
sh "$TMP/cscr.sh" --repair > /dev/null
check "colour processing there: nothing done" sh -c 'test $? -eq 0 && test ! -e "$1/calls"' _ "$TMP"
echo " DevStatus IrqNum" > "$TMP/mi_disp0"
out=$(sh "$TMP/cscr.sh" --repair)
rc=$?
check "lost: /dev/l (l) and an old disp_init stopped, disp_init started" test "$(cat "$TMP/calls")" = "killall -0 disp_init
killall -2 l
killall -9 disp_init
killall -0 l
killall -0 l
disp_init"
check "and waited until it is back" sh -c 'test $1 -eq 0 && grep -q CscMatrix "$2/mi_disp0"' _ "$rc" "$TMP"
check "each step's time said (for the log)" sh -c 'printf "%s" "$1" | grep -q "/dev/l stopped (.* -> .* s)" && printf "%s" "$1" | grep -q "CSC section back (.* -> .* s)"' _ "$out"
check "no colours written to the CSC-less node in --repair mode" sh -c '! grep -q "^csc " "$1/mi_disp0"' _ "$TMP"
: > "$TMP/calls"
printf '#!/bin/sh\necho disp_init >> "%s/calls"\n' "$TMP" > "$TMP/bin/disp_init"
echo " DevStatus IrqNum" > "$TMP/mi_disp0"
sh "$TMP/cscr.sh" --repair > /dev/null
check "not back after 3 s: said so" test $? -eq 1
echo " DevStatus IrqNum" > "$TMP/mi_disp0"
: > "$TMP/calls"
: > "$TMP/di_running"
( sleep 0.2; echo " Interface DevTiming CscMatrix Luma" >> "$TMP/mi_disp0" ) &
out=$(sh "$TMP/cscr.sh" --repair)
wait
check "a disp_init already setting it up (PICO-8 exiting): waited for, nothing restarted" sh -c 'test "$(cat "$1/calls")" = "killall -0 disp_init" && printf "%s" "$2" | grep -q "already running"' _ "$TMP" "$out"
rm -f "$TMP/di_running"
rm -f "$TMP/mi_disp0"
: > "$TMP/calls"
printf '#!/bin/sh\necho disp_init >> "%s/calls"\nsleep 0.3\necho " Interface DevTiming CscMatrix Luma" >> "%s/mi_disp0"\n' "$TMP" "$TMP" > "$TMP/bin/disp_init"
sh "$TMP/cscr.sh" --repair > /dev/null
rc=$?
check "mi_disp0 gone after a game: repaired the same way" sh -c 'test $1 -eq 0 && grep -q "^disp_init$" "$2/calls" && grep -q CscMatrix "$2/mi_disp0"' _ "$rc" "$TMP"
end

begin runtime_leaves_display_repair_to_mainui
# runtime.sh no longer repairs the display after games (robcodedev): Open
# MainUI and DisplayCal run disp_csc_reset.sh --repair when they need it.
check "no repair after games or the game menu" sh -c "! grep -qE 'repair_display|display_repair.log|display_has_csc' '$RUNTIME'"
check "disp_csc_reset.sh keeps its --repair branch (Open MainUI checks for it)" grep -q '"$1" = "--repair"' "$ROOT/static/build/.tmp_update/script/disp_csc_reset.sh"
end

begin displaycal_applied_at_boot_and_after_blue_light
BLUE_LIGHT="$ROOT/static/build/.tmp_update/script/blue_light.sh"
DISPLAYCAL="$ROOT/static/packages/App/DisplayCal/App/DisplayCal/launch.sh"
boot=$(sed -n '/^main() {/,/^}/p' "$RUNTIME")
check "boot: DisplayCal --apply when the app is installed" sh -c 'printf "%s\n" "$1" | grep -q "sh /mnt/SDCARD/App/DisplayCal/launch.sh --apply"' _ "$boot"
check "boot: after /tmp/deviceSN and the Blue Light Filter, before the boot screen" sh -c 'printf "%s\n" "$1" | grep -n -e "> /tmp/deviceSN" -e "blue_light.sh enable$" -e "DisplayCal/launch.sh --apply" -e "bootScreen \"Boot\"" | cut -d: -f1 | tr "\n" " " | awk "{exit !(NF == 4 && \$1 < \$2 && \$2 < \$3 && \$3 < \$4)}"' _ "$boot"
check "boot: the filter and DisplayCal in one background job" sh -c 'printf "%s\n" "$1" | sed -n "/^    (\$/,/^    ) &\$/p" | grep -q -e "blue_light.sh check\$" && printf "%s\n" "$1" | sed -n "/^    (\$/,/^    ) &\$/p" | grep -q "DisplayCal/launch.sh --apply"' _ "$boot"
# disable_blue_light_filter, with the display node and the app in $TMP
eval "$(extract_fn "$BLUE_LIGHT" disable_blue_light_filter | sed "s#/proc/mi_modules/mi_disp/mi_disp0#$TMP/node#")"
check_disp_init() { :; }
usleep() { :; }
sysdir=$TMP
mkdir -p "$TMP/config/display"
echo 8421504 > "$TMP/config/display/blueLightRGB"
blf_key_on=$TMP/blfOn
blf_key_on_user=$TMP/blfOnUser
displaycal_launcher=$TMP/displaycal.sh
printf 'if [ -e "%s/blfOn" ]; then echo "$* with the filter flag" >> "%s/calls"; else echo "$*" >> "%s/calls"; fi\n' "$TMP" "$TMP" "$TMP" > "$displaycal_launcher"
: > "$blf_key_on"; : > "$blf_key_on_user"
disable_blue_light_filter > /dev/null
check "filter off: DisplayCal --apply once, after the flag is gone" test "$(cat "$TMP/calls")" = "--apply"
rm -f "$displaycal_launcher" "$TMP/calls"
: > "$blf_key_on"
disable_blue_light_filter > /dev/null
check "filter off without DisplayCal: nothing else run" test ! -e "$TMP/calls"
unset -f disable_blue_light_filter check_disp_init usleep
# DisplayCal's own --apply: this device's profile, B G R order, nothing with the filter on
mkdir -p "$TMP/dc"
printf 'R=120\nG=130\nB=140\nW=0\n' > "$TMP/dc/cal-0abc.cfg"
echo 0abc > "$TMP/sn"
: > "$TMP/dcnode"
DISPLAYCAL_CFGDIR=$TMP/dc DISPLAYCAL_NODE=$TMP/dcnode DISPLAYCAL_SERIAL_FILE=$TMP/sn DISPLAYCAL_BLF_FLAG=$TMP/blf SERIAL_NUMBER= sh "$DISPLAYCAL" --apply
check "DisplayCal --apply writes this device's profile (B G R)" test "$(cat "$TMP/dcnode")" = "colortemp 0 0 0 0 140 130 120"
: > "$TMP/dcnode"; : > "$TMP/blf"
DISPLAYCAL_CFGDIR=$TMP/dc DISPLAYCAL_NODE=$TMP/dcnode DISPLAYCAL_SERIAL_FILE=$TMP/sn DISPLAYCAL_BLF_FLAG=$TMP/blf SERIAL_NUMBER= sh "$DISPLAYCAL" --apply
check "DisplayCal --apply: nothing while the filter is on" test ! -s "$TMP/dcnode"
rm -f "$TMP/blf"; echo 0def > "$TMP/sn"
DISPLAYCAL_CFGDIR=$TMP/dc DISPLAYCAL_NODE=$TMP/dcnode DISPLAYCAL_SERIAL_FILE=$TMP/sn DISPLAYCAL_BLF_FLAG=$TMP/blf SERIAL_NUMBER= sh "$DISPLAYCAL" --apply
check "DisplayCal --apply: nothing without a profile for this device" sh -c 'test ! -s "$1"' _ "$TMP/dcnode"
end

begin kids_mode_files_are_replaced_whole
# /tmp is another filesystem: "mv" from there deleted the file on the card and
# copied over it. With the card full, retroarch.cfg, kidmode.json, keymap.json
# or system.json was left cut short.
eval "$(extract_fn "$KIDS_LOOP" place_on_card)"
echo old > "$TMP/card.cfg"; echo new > "$TMP/made"
place_on_card "$TMP/made" "$TMP/card.cfg"
check "replaced" test "$(cat "$TMP/card.cfg")" = new
check "nothing left behind" test ! -e "$TMP/made" -a ! -e "$TMP/card.cfg.tmp"
(
    cp() { printf 'ne' > "$2"; return 1; } # the card is full
    echo newer > "$TMP/made"
    place_on_card "$TMP/made" "$TMP/card.cfg" && echo ok > "$TMP/said_ok"
)
check "full card: the file is as it was" test "$(cat "$TMP/card.cfg")" = new
check "full card: it says so" test ! -e "$TMP/said_ok"
check "full card: no cut copy left" test ! -e "$TMP/card.cfg.tmp"
echo new > "$TMP/made"; : > "$TMP/written"
(
    cp() { echo x >> "$TMP/written"; }
    place_on_card "$TMP/made" "$TMP/card.cfg"
)
check "the same content: nothing written" test ! -s "$TMP/written"
check "no file made in /tmp moved over one on the card" sh -c '! grep -nE "mv -f \"\\\$(tmpcfg|tmpprefs|tmpra|tmpkm|sorted_favorites|theme_tmp)\"" "$1"' _ "$KIDS_LOOP"
unset -f place_on_card
end

begin kids_mode_gambatte_remaps_survive_a_cut
# The remaps put back and the power lost before the mark was removed: the
# next unlock deleted them, with nothing left to put back.
backupdir=$TMP/gb; current_profile=$TMP/gbp
gambatte_remap_dir=$current_profile/config/remaps/Gambatte
gambatte_remap_backup=$backupdir/gambatte-remaps.backup
gambatte_remap_absent=$backupdir/gambatte-remaps.was-absent
gambatte_remap_active=$backupdir/gambatte-remaps.active
for f in apply_gambatte_remap_lock restore_gambatte_remap_lock patch_gambatte_remap_file; do
    eval "$(extract_fn "$KIDS_LOOP" $f)"
done
log() { :; }
sync() { :; }
mkdir -p "$backupdir" "$gambatte_remap_dir"
echo 'input_player1_btn_r2 = "5"' > "$gambatte_remap_dir/Gambatte.rmp"
cp "$gambatte_remap_dir/Gambatte.rmp" "$TMP/gb.rmp"
: > "$gambatte_remap_active"
restore_gambatte_remap_lock
check "the user's remaps are still there" cmp -s "$TMP/gb.rmp" "$gambatte_remap_dir/Gambatte.rmp"
: > "$gambatte_remap_active"
apply_gambatte_remap_lock
check "armed again: kept before locking" cmp -s "$TMP/gb.rmp" "$gambatte_remap_backup/Gambatte.rmp"
restore_gambatte_remap_lock
check "and back at the unlock" cmp -s "$TMP/gb.rmp" "$gambatte_remap_dir/Gambatte.rmp"
unset -f apply_gambatte_remap_lock restore_gambatte_remap_lock patch_gambatte_remap_file log sync
end

begin kids_mode_retroarch_backup_is_whole
# A backup cut short by a power loss was trusted for good.
for f in place_on_card ra_lock_keys restore_ra_state_bindings; do eval "$(extract_fn "$KIDS_LOOP" $f)"; done
eval "$(sed -n '/^apply_ra_lock() {/,/RetroArch kiosk lock applied/p' "$KIDS_LOOP"; echo '}')"
allow_states=1
backupdir=$TMP/rab; mkdir -p "$backupdir"
racfg=$TMP/ra.cfg; rabackup=$backupdir/retroarch.cfg.backup
printf 'menu_driver = "rgui"\nvideo_smooth = "false"\n' > "$racfg"; cp "$racfg" "$TMP/ra.orig"
log() { :; }
sync() { echo sync >> "$TMP/ra.syncs"; }
(
    cp() { command cp "$1" "$2"; case "$2" in "$backupdir"*) printf m > "$2"; exit 9 ;; esac; } # power lost
    apply_ra_lock
)
check "a cut copy does not count as the backup" test ! -e "$rabackup"
check "and retroarch.cfg is not locked yet" cmp -s "$racfg" "$TMP/ra.orig"
apply_ra_lock
check "the next start keeps the whole file" cmp -s "$rabackup" "$TMP/ra.orig"
unset -f place_on_card ra_lock_keys restore_ra_state_bindings apply_ra_lock log sync
end

begin kids_mode_power_cut_at_every_step
# Main/Guest switch, start and unlock with the power lost before each command
# that changes the card: the kid played on the parent's saves, and profiles,
# favourites or theme ended in the other profile's place (kids_power_cut.sh).
if command -v jq > /dev/null 2>&1; then
    kpc() { # scenario, stale
        ( sh "$ROOT/test/kids_power_cut.sh" "$KIDS_LOOP" "$TMP/kpc-$1" "$1" $2 > "$TMP/kpc-$1.log" 2>&1; echo $? > "$TMP/kpc-$1.rc" ) &
    }
    kpc switch; kpc switchback; kpc arm Guest; kpc unlock; kpc unlockg
    wait
    for sc in switch switchback arm unlock unlockg; do
        check "$(tail -n 1 "$TMP/kpc-$sc.log")" test "$(cat "$TMP/kpc-$sc.rc")" = 0
    done
    unset -f kpc
else
    skip "$current: no jq"
fi
end

begin kids_mode_saves_swap_survives_an_interruption
backupdir=$TMP/Saves/KidsMode
current_profile=$TMP/Saves/CurrentProfile
kids_profile=$TMP/Saves/KidsProfile/Main
source_profile=Main
isolated_subdirs="saves states romScreens"
profile_isolation_marker=$backupdir/profile_isolation_active
eval "$(extract_fn "$KIDS_LOOP" apply_profile_isolation)"
eval "$(extract_fn "$KIDS_LOOP" restore_profile_isolation)"
log() { :; }
kids_sd() { # a parent's and a kid's saves, nothing swapped
    rm -rf "$TMP/Saves"
    mkdir -p "$current_profile/saves" "$current_profile/states" "$kids_profile/saves"
    echo parent > "$current_profile/saves/p.srm"
    echo parent > "$current_profile/states/p.state"
    echo kid > "$kids_profile/saves/k.srm"
}
parent_back() {
    [ "$(cat "$current_profile/saves/p.srm" 2> /dev/null)" = parent ] &&
        [ "$(cat "$current_profile/states/p.state" 2> /dev/null)" = parent ] &&
        [ ! -e "$current_profile/saves/k.srm" ]
}
kids_sd
apply_profile_isolation
check "armed: the kid's saves in CurrentProfile" test "$(cat "$current_profile/saves/k.srm")" = kid
check "the parent's put away" test "$(cat "$backupdir/profile-parked-saves/p.srm")" = parent
restore_profile_isolation
check "unarmed: the parent's back" parent_back
check "the kid's kept for next time" test "$(cat "$kids_profile/saves/k.srm")" = kid
check "nothing left parked" sh -c '! ls "$1"/profile-parked-* > /dev/null 2>&1' _ "$backupdir"
# Cut short after the parent's saves were put away (the old code deleted them)
kids_sd
mkdir -p "$backupdir"
mv "$current_profile/saves" "$backupdir/profile-parked-saves"
apply_profile_isolation
check "an interrupted swap is finished: the parent's saves still parked" test "$(cat "$backupdir/profile-parked-saves/p.srm")" = parent
check "and the kid's in CurrentProfile" test "$(cat "$current_profile/saves/k.srm")" = kid
restore_profile_isolation
check "then put back as usual" parent_back
# Cut short after the kid's saves came in, before the marker
kids_sd
mkdir -p "$backupdir"
mv "$current_profile/saves" "$backupdir/profile-parked-saves"
mv "$kids_profile/saves" "$current_profile/saves"
apply_profile_isolation
restore_profile_isolation
check "cut short later: everything back" parent_back
check "the kid's saves kept" test "$(cat "$kids_profile/saves/k.srm")" = kid
# Put back cut short: the marker is still there, one folder already back
kids_sd
apply_profile_isolation
mv "$current_profile/saves" "$kids_profile/saves"
mv "$backupdir/profile-parked-saves" "$current_profile/saves"
apply_profile_isolation
check "armed again after a cut restore: the kid's saves, not the parent's" test "$(cat "$current_profile/saves/k.srm")" = kid
restore_profile_isolation
check "and the parent's back after it" parent_back
# Restored twice, or never swapped: nothing moves
kids_sd
restore_profile_isolation
check "never swapped: nothing moved" parent_back
check "the kid's saves left alone" test "$(cat "$kids_profile/saves/k.srm")" = kid
unset -f apply_profile_isolation restore_profile_isolation log kids_sd parent_back
end

begin kids_mode_cleaned_up_when_kidmode_deleted_from_a_computer
# runtime.sh at boot: only with .kidmode gone and something of Kids Mode left
eval "$(extract_fn "$RUNTIME" kids_mode_cleanup_if_disarmed | sed "s#/mnt/SDCARD#$TMP#g")"
eval "$(extract_fn "$RUNTIME" kids_mode_restore_parked_saves | sed "s#/mnt/SDCARD#$TMP#g")"
log() { :; }
sysdir=$TMP
kids_mode_loop=$TMP/loop.sh
printf 'echo "$KIDSMODE_HOST $1" >> "%s/calls"\n' "$TMP" > "$kids_mode_loop"
mkdir -p "$TMP/Saves/KidsMode"
kids_mode_cleanup_if_disarmed
check "nothing of Kids Mode left: not run" test ! -e "$TMP/calls"
: > "$TMP/Saves/KidsMode/retroarch.cfg.backup"
: > "$TMP/.kidmode"
kids_mode_cleanup_if_disarmed
check "still armed: not run" test ! -e "$TMP/calls"
rm -f "$TMP/.kidmode"
kids_mode_cleanup_if_disarmed
check ".kidmode gone, its RetroArch backup left: cleanup run" test "$(cat "$TMP/calls")" = "runtime cleanup"
rm -f "$TMP/calls" "$TMP/Saves/KidsMode/retroarch.cfg.backup"
mkdir -p "$TMP/Saves/KidsMode/profile-parked-saves"
kids_mode_cleanup_if_disarmed
check "the parent's saves still parked: cleanup run" test "$(cat "$TMP/calls")" = "runtime cleanup"
rm -f "$TMP/calls" "$kids_mode_loop"
kids_mode_cleanup_if_disarmed
check "Kids Mode not installed: nothing to run" test ! -e "$TMP/calls"
check "at boot, before Kids Mode or a startup app" sh -c "awk '/^    kids_mode_cleanup_if_disarmed\$/ && !c { c = NR } /^    if kids_mode_armed; then\$/ && !k { k = NR } END { exit !(c && k > c) }' '$RUNTIME'"
unset -f kids_mode_cleanup_if_disarmed kids_mode_restore_parked_saves log
# Kids Mode's own cleanup: what an unlock puts back
backupdir=$TMP/Saves/KidsMode
flagfile=$TMP/.kidmode
current_profile=$TMP/Saves/CurrentProfile
kids_profile=$TMP/Saves/KidsProfile/Main
source_profile=Main
isolated_subdirs="saves states romScreens"
profile_isolation_marker=$backupdir/profile_isolation_active
game_environment_marker=$backupdir/game_environment_ready
racfg=$TMP/retroarch.cfg; rabackup=$backupdir/retroarch.cfg.backup
keymapcfg=$TMP/keymap.json; keymapbackup=$backupdir/keymap.json.backup; keymapnone=$backupdir/keymap-was-absent
blfscript=$TMP/blue_light.sh; blfbackup=$backupdir/blue_light.sh.backup
gambatte_remap_dir=$current_profile/config/remaps/Gambatte
gambatte_remap_backup=$backupdir/gambatte-remaps.backup
gambatte_remap_absent=$backupdir/gambatte-remaps.was-absent
gambatte_remap_active=$backupdir/gambatte-remaps.active
onion_battery_display_flag=$TMP/hasBatteryDisplay; onion_battery_display_marker=$TMP/hbd_created
legacy_battery_warning_flag=$TMP/.noBatteryWarning; legacy_battery_warning_marker=$backupdir/no_battery_warning.created
kidsmode_active_flag=$TMP/kidsmode; checkoff_dst=$TMP/kidmode_checkoff.sh
timesup_since_file=$TMP/ts; timesup_resume_file=$TMP/tr
for f in place_on_card ra_lock_keys cmd_cleanup restore_ra_lock restore_gambatte_remap_lock restore_blf_lock restore_profile_isolation restore_onion_battery_warning restore_keymap_override; do
    eval "$(extract_fn "$KIDS_LOOP" $f | sed 's#/tmp/kidsmode_ra_lock_checked#'"$TMP"'/ra_checked#')"
done
log() { :; }
sync() { :; }
restart_keymon() { :; }
infoPanel() { echo "$*" > "$TMP/panel"; }
# Kids Mode armed, then .kidmode deleted from a computer
rm -rf "$TMP/Saves"; mkdir -p "$backupdir/profile-parked-saves" "$current_profile/saves" "$kids_profile"
echo 'kiosk_mode_enable = "false"' > "$rabackup"; echo 'kiosk_mode_enable = "true"' > "$racfg"
echo parent-keys > "$keymapbackup"; echo kid-keys > "$keymapcfg"
echo parent > "$backupdir/profile-parked-saves/p.srm"
echo kid > "$current_profile/saves/k.srm"
: > "$profile_isolation_marker"; : > "$game_environment_marker"; : > "$checkoff_dst"
: > "$legacy_battery_warning_flag"; : > "$legacy_battery_warning_marker"
: > "$flagfile"
cmd_cleanup
check "armed: cleanup does nothing" has_line "$racfg" 'kiosk_mode_enable = "true"'
rm -f "$flagfile"
cmd_cleanup
check "RetroArch's config back" has_line "$racfg" 'kiosk_mode_enable = "false"'
check "the keymap back" test "$(cat "$keymapcfg")" = parent-keys
check "the parent's saves back" test "$(cat "$current_profile/saves/p.srm")" = parent
check "the kid's kept for next time" test "$(cat "$kids_profile/saves/k.srm")" = kid
check "Onion's battery warning back" test ! -e "$legacy_battery_warning_flag"
check "shutdown hook and markers gone" sh -c 'test ! -e "$1" && test ! -e "$2" && test ! -e "$3"' _ "$checkoff_dst" "$game_environment_marker" "$profile_isolation_marker"
check "a message says so" grep -q "Turned off from a computer" "$TMP/panel"
: > "$game_environment_marker"
cmd_cleanup "why" "Kids Mode is incomplete"
check "its own words when the app is incomplete" grep -q "Kids Mode is incomplete" "$TMP/panel"
check "and the same cleanup" test ! -e "$game_environment_marker"
unset -f place_on_card ra_lock_keys cmd_cleanup restore_ra_lock restore_gambatte_remap_lock restore_blf_lock restore_profile_isolation restore_onion_battery_warning restore_keymap_override log sync restart_keymon infoPanel
check "the parent's profile is read for cleanup too (Guest stays Guest)" sh -c "sed -n '/^detect_source_profile() {/,/^}/p' '$KIDS_LOOP' | grep -q 'cleanup'"
check "kid_mode_loop.sh has the cleanup command" sh -c "grep -q '^    cleanup)\$' '$KIDS_LOOP'"
check "an incomplete app puts back what Kids Mode locked, not only the flag" sh -c "sed -n '/^cmd_run() {/,/^}/p' '$KIDS_LOOP' | sed -n '/runtime incomplete/,/return 1/p' | grep -q 'cmd_cleanup '"
check "a profile switch stops when the parked saves cannot go back" sh -c "sed -n '/^switch_kids_profile() {/,/^}/p' '$KIDS_LOOP' | grep -q 'if ! restore_profile_isolation; then'"
check "no video is started once the play time is over" sh -c "sed -n '/PLAY | RESTART)/,/play_video/p' '$KIDS_LOOP' | grep -q 'timer_remaining.* = \"0\" \] && continue'"
end

begin blue_light_no_second_disp_init_after_a_repair
BLF="$ROOT/static/build/.tmp_update/script/blue_light.sh"
REC="$ROOT/static/build/.tmp_update/script/screen_recorder.sh"
eval "$(extract_fn "$BLF" check_disp_init | sed "s#/proc/mi_modules/mi_disp/mi_disp0#$TMP/mi_disp0#")"
sysdir=$TMP
mkdir -p "$TMP/bin"
printf '#!/bin/sh\necho started >> "%s/started"\n' "$TMP" > "$TMP/bin/disp_init"; chmod +x "$TMP/bin/disp_init"
pgrep() { [ "$L_RUNNING" = 1 ]; }
killall() { [ "$DI_RUNNING" = 1 ]; }
sleep() { :; }
: > "$TMP/mi_disp0"
export L_RUNNING=1 DI_RUNNING=0; check_disp_init; _rc=$?; unset L_RUNNING DI_RUNNING; rc $_rc; wait
check "/dev/l running: none started" test ! -e "$TMP/started"
export L_RUNNING=0 DI_RUNNING=1; check_disp_init; _rc=$?; unset L_RUNNING DI_RUNNING; rc $_rc; wait
check "disp_init running in its place (after a repair): none started" test ! -e "$TMP/started"
export L_RUNNING=0 DI_RUNNING=0; check_disp_init; _rc=$?; unset L_RUNNING DI_RUNNING; rc $_rc; wait
check "neither running: disp_init started" test "$(cat "$TMP/started" 2> /dev/null)" = started
rm -f "$TMP/started" "$TMP/mi_disp0"
export L_RUNNING=0 DI_RUNNING=1; check_disp_init; _rc=$?; unset L_RUNNING DI_RUNNING; rc $_rc; wait
check "mi_disp0 gone: started, as before" test -e "$TMP/started"
unset -f check_disp_init
rm -f "$TMP/started"
eval "$(extract_fn "$REC" check_disp_init)"
export L_RUNNING=0 DI_RUNNING=1; check_disp_init; _rc=$?; unset L_RUNNING DI_RUNNING; rc $_rc; wait
check "screen recorder: none started with disp_init running" test ! -e "$TMP/started"
export L_RUNNING=0 DI_RUNNING=0; check_disp_init; _rc=$?; unset L_RUNNING DI_RUNNING; rc $_rc; wait
check "screen recorder: started when neither runs" test -e "$TMP/started"
unset -f check_disp_init pgrep killall sleep
end

begin kids_mode_favorites_sorted_with_an_app_among_them
favfile=$TMP/favourite.json
backupdir=$TMP/Saves/KidsMode
favorites_signature_file=$backupdir/favorites_repaired.cksum
eval "$(extract_fn "$KIDS_LOOP" place_on_card)"
eval "$(extract_fn "$KIDS_LOOP" repair_onion_favorites_if_needed)"
eval "$(extract_fn "$KIDS_LOOP" favorites_signature)"
repair_favourites() { :; }
log() { echo "$*" >> "$TMP/log"; }
tools() { :; } # Onion's favfix: nothing to repair here
printf '%s\n' '{"label":"Zelda","rompath":"/mnt/SDCARD/Roms/GBA/z.gba"}' \
    '{"label":"Kids App","launch":"/mnt/SDCARD/App/KidsMode/launch.sh"}' \
    '{"label":"alpha","rompath":"/mnt/SDCARD/Roms/GB/a.gb"}' > "$favfile"
repair_onion_favorites_if_needed
check "with an app among them, all favorites sorted A-Z" test "$(jq -r .label "$favfile" | tr '\n' ,)" = "alpha,Kids App,Zelda,"
check "the app kept" grep -q KidsMode "$favfile"
check "the log says sorted" grep -q "sorted A-Z" "$TMP/log"
unset -f place_on_card repair_onion_favorites_if_needed favorites_signature repair_favourites log tools
end

begin kids_mode_unlock_keeps_retroarch_changes_made_meanwhile
racfg=$TMP/retroarch.cfg
backupdir=$TMP/Saves/KidsMode
rabackup=$backupdir/retroarch.cfg.backup
cfg_allow_save_states=false
log() { :; }
eval "$(extract_fn "$KIDS_LOOP" place_on_card)"
eval "$(extract_fn "$KIDS_LOOP" ra_lock_keys)"
eval "$(extract_fn "$KIDS_LOOP" restore_ra_state_bindings)"
eval "$(sed -n '/^apply_ra_lock() {/,/RetroArch kiosk lock applied/p' "$KIDS_LOOP"; echo '}')"
eval "$(extract_fn "$KIDS_LOOP" restore_ra_lock)"
printf '%s\n' 'video_scale = "3"' 'kiosk_mode_enable = "false"' 'settings_show_video = "true"' \
    'input_reset_btn = "2"' 'menu_driver = "rgui"' > "$racfg"
mkdir -p "$backupdir"
apply_ra_lock
check "armed: kiosk on" has_line "$racfg" 'kiosk_mode_enable = "true"'
# Meanwhile (a RetroArch update, say): one setting changed, one added
sed -i 's/^video_scale = "3"$/video_scale = "4"/' "$racfg"
echo 'new_option = "x"' >> "$racfg"
restore_ra_lock
check "unlocked: kiosk back as it was" has_line "$racfg" 'kiosk_mode_enable = "false"'
check "a menu setting back" has_line "$racfg" 'settings_show_video = "true"'
check "a hotkey back" has_line "$racfg" 'input_reset_btn = "2"'
check "a setting Kids Mode added and was not there: out" sh -c "! grep -q '^input_menu_toggle_btn' '$racfg'"
check "a change made meanwhile kept" has_line "$racfg" 'video_scale = "4"'
check "a setting added meanwhile kept" has_line "$racfg" 'new_option = "x"'
check "each locked setting once" test "$(grep -c '^kiosk_mode_enable' "$racfg")" = 1
check "the backup gone" test ! -e "$rabackup"
rm -f "$racfg"; echo 'kiosk_mode_enable = "false"' > "$rabackup"
restore_ra_lock
check "retroarch.cfg gone meanwhile: the backup put back whole" has_line "$racfg" 'kiosk_mode_enable = "false"'
unset -f place_on_card ra_lock_keys restore_ra_state_bindings apply_ra_lock restore_ra_lock log
end

begin displaycal_apply_skips_neutral_and_too_dark
DISPLAYCAL="$ROOT/static/packages/App/DisplayCal/App/DisplayCal/launch.sh"
mkdir -p "$TMP/dc"; echo 0abc > "$TMP/sn"
dc_apply() { : > "$TMP/dcnode"; DISPLAYCAL_CFGDIR=$TMP/dc DISPLAYCAL_NODE=$TMP/dcnode DISPLAYCAL_SERIAL_FILE=$TMP/sn DISPLAYCAL_BLF_FLAG=$TMP/blf SERIAL_NUMBER= sh "$DISPLAYCAL" --apply 2> /dev/null; }
printf 'R=128\nG=128\nB=128\nW=0\n' > "$TMP/dc/cal-0abc.cfg"
dc_apply
check "a neutral profile: nothing written at boot" sh -c 'test ! -s "$1"' _ "$TMP/dcnode"
printf 'R=0\nG=0\nB=0\nW=0\n' > "$TMP/dc/cal-0abc.cfg"
dc_apply; rc=$?
check "a black profile (total under 70): refused" test "$rc" = 2
check "and nothing written" sh -c 'test ! -s "$1"' _ "$TMP/dcnode"
printf 'R=30\nG=20\nB=20\nW=0\n' > "$TMP/dc/cal-0abc.cfg"
dc_apply
check "a dark one at the limit (70) is written" test "$(cat "$TMP/dcnode")" = "colortemp 0 0 0 0 20 20 30"
unset -f dc_apply
end

# ---- scraper/clean_media.sh: media of deleted games ----

CLEAN_MEDIA="$ROOT/static/build/.tmp_update/script/scraper/clean_media.sh"
cm_sd() { # a console with games still there, one deleted game, a hidden one
    R=$TMP/Roms
    mkdir -p "$R/GB/Imgs" "$R/GB/media/box2dfront" "$R/GB/media/screenshot" \
        "$R/GB/media/videos" "$R/GB/Manuals" "$R/GB/Zelda" "$R/GB/.disc"
    touch "$R/GB/Tetris (World).gb" "$R/GB/Zelda/Links Awakening.gb" "$R/GB/Sonic v1.1.zip"
    touch "$R/GB/Imgs/Tetris (World).png" "$R/GB/Imgs/links awakening.png" \
        "$R/GB/Imgs/Sonic v1.1.png" "$R/GB/Imgs/Zelda.png" "$R/GB/Imgs/Mario.png" "$R/GB/Imgs/.keep"
    touch "$R/GB/media/box2dfront/Mario.png" "$R/GB/media/screenshot/Mario-1.png" \
        "$R/GB/media/screenshot/Tetris (World)-1.png" "$R/GB/media/videos/Mario.mp4" \
        "$R/GB/media/.gameinfo_none" "$R/GB/Manuals/Mario.pdf" "$R/GB/Manuals/Tetris (World).pdf"
}

begin clean_media_lists_only_media_of_deleted_games
cm_sd
out=$(sh "$CLEAN_MEDIA" "$R/GB" | sed "s|$R/||" | sort | tr '\n' '|')
check "Mario's cover, box, screenshot, video and manual listed" \
    test "$out" = "GB/Imgs/Mario.png|GB/Manuals/Mario.pdf|GB/media/box2dfront/Mario.png|GB/media/screenshot/Mario-1.png|GB/media/videos/Mario.mp4|"
check "a listing deletes nothing" test -f "$R/GB/Imgs/Mario.png"
end

begin clean_media_delete_keeps_what_games_use
cm_sd
sh "$CLEAN_MEDIA" --delete "$R/GB" > /dev/null
check "Mario's media deleted" test ! -e "$R/GB/Imgs/Mario.png" -a ! -e "$R/GB/media/videos/Mario.mp4" -a ! -e "$R/GB/Manuals/Mario.pdf"
check "a ROM's cover kept" test -f "$R/GB/Imgs/Tetris (World).png"
check "a cover in another case kept (ROM in a subfolder)" test -f "$R/GB/Imgs/links awakening.png"
check "a name with dots kept" test -f "$R/GB/Imgs/Sonic v1.1.png"
check "folder art kept" test -f "$R/GB/Imgs/Zelda.png"
check "a gallery picture of a ROM kept" test -f "$R/GB/media/screenshot/Tetris (World)-1.png"
check "hidden files kept" test -f "$R/GB/Imgs/.keep" -a -f "$R/GB/media/.gameinfo_none"
check "ROMs untouched" test -f "$R/GB/Tetris (World).gb" -a -f "$R/GB/Zelda/Links Awakening.gb"
end

begin clean_media_skips_console_without_games
mkdir -p "$TMP/Roms/GBA/Imgs" && touch "$TMP/Roms/GBA/Imgs/Waiting.png"
out=$(sh "$CLEAN_MEDIA" --delete "$TMP/Roms/GBA/")
check "reported as skipped" test "$out" = "skip: $TMP/Roms/GBA"
check "its covers kept (ROMs not copied yet)" test -f "$TMP/Roms/GBA/Imgs/Waiting.png"
end

begin clean_media_several_consoles
cm_sd
mkdir -p "$R/MD/Imgs" && touch "$R/MD/Sonic.md" "$R/MD/Imgs/Sonic.png" "$R/MD/Imgs/Mario.png"
out=$(sh "$CLEAN_MEDIA" "$R"/*/ | sed "s|$R/||" | grep -c "Mario")
check "each console checked on its own (Mario on GB and MD)" test "$out" -eq 6
check "MD's Sonic kept" sh -c '! sh "$1" "$2" | grep -q Sonic' _ "$CLEAN_MEDIA" "$R/MD"
end

begin clean_media_keeps_media_named_in_the_game_lists
# A hand-made or imported list may name a cover unlike its ROM: it was
# listed as left behind and deleted.
cm_sd
cat > "$R/GB/miyoogamelist.xml" <<'XML'
<?xml version="1.0"?>
<gameList>
  <game>
    <path>./Tetris (World).gb</path>
    <name>Tetris</name>
    <image>./Imgs/tetris-cover.png</image>
  </game>
  <game><path>./Sonic v1.1.zip</path><image>./Imgs/Sonic &amp; Knuckles.png</image><image>./Imgs/Tom&apos;s.png</image></game>
</gameList>
XML
printf '<gameList><game><path>./Zelda</path><video>./media/videos/zelda-intro.mp4</video><manual>/mnt/SDCARD/Roms/GB/Manuals/LA manual.pdf</manual></game></gameList>\n' > "$R/GB/gamelist.xml"
touch "$R/GB/Imgs/tetris-cover.png" "$R/GB/Imgs/Sonic & Knuckles.png" "$R/GB/Imgs/Tom's.png" \
    "$R/GB/media/videos/zelda-intro.mp4" "$R/GB/Manuals/LA manual.pdf"
out=$(sh "$CLEAN_MEDIA" "$R/GB" | sed "s|$R/||" | sort | tr '\n' '|')
check "only Mario's media listed ($out)" \
    test "$out" = "GB/Imgs/Mario.png|GB/Manuals/Mario.pdf|GB/media/box2dfront/Mario.png|GB/media/screenshot/Mario-1.png|GB/media/videos/Mario.mp4|"
sh "$CLEAN_MEDIA" --delete "$R/GB" > /dev/null
check "a cover named in miyoogamelist.xml kept" test -f "$R/GB/Imgs/tetris-cover.png"
check "names with &amp; and &apos; kept" test -f "$R/GB/Imgs/Sonic & Knuckles.png" -a -f "$R/GB/Imgs/Tom's.png"
check "a video and a manual named in gamelist.xml kept" test -f "$R/GB/media/videos/zelda-intro.mp4" -a -f "$R/GB/Manuals/LA manual.pdf"
check "Mario's cover still deleted" test ! -e "$R/GB/Imgs/Mario.png"
printf '<gameList><game><image>./Imgs/A &amp;amp; B.png</image></game></gameList>\n' > "$R/GB/gamelist.xml"
eval "$(extract_fn "$CLEAN_MEDIA" listed_media)"
out=$(listed_media "$R/GB" | tail -n 1)
check "an entity decoded once (&amp;amp; is &amp;: $out)" test "$out" = "./Imgs/A &amp; B.png"
unset -f listed_media
# BusyBox awk reads "name (" as a function call: no such concatenation
check "no 'name (' in listed_media's awk (BusyBox)" sh -c '! sed -n "/^listed_media()/,/^}/p" "$1" | sed 1d | grep -v "^[[:space:]]*#" | grep -E "[A-Za-z0-9_\"] \(" | grep -vE "\b(if|for|while|else|function)\b \("' _ "$CLEAN_MEDIA"
end

begin clean_media_skips_a_console_it_could_not_read
# find skipped a folder it could not read (an SD card error) and went on:
# its games were missing from the list and their covers listed, then
# deleted. Here find reads everything but exits 1 for one folder.
cm_sd
mkdir -p "$TMP/bin"
real_find=$(command -v find)
printf '#!/bin/sh\n"%s" "$@"\nrc=$?\ncase "$1" in "$CM_FIND_FAIL") exit 1 ;; esac\ncase "$1 $*" in "$CM_FIND_FAIL_DIRS "*"( -type d )"*) exit 1 ;; esac\nexit $rc\n' "$real_find" > "$TMP/bin/find"
chmod +x "$TMP/bin/find"
out=$(CM_FIND_FAIL="$R/GB" PATH="$TMP/bin:$PATH" sh "$CLEAN_MEDIA" --delete "$R/GB")
check "reported as skipped ($out)" test "$out" = "skip: $R/GB (read error)"
check "nothing deleted" test -f "$R/GB/Imgs/Mario.png"
R2=$TMP/Roms
mkdir -p "$R2/ARCADE/Imgs" "$R2/MAME2003" "$TMP/RApp/mame2003"
printf '{"rompath":"../../Roms/MAME2003","imgpath":"../../Roms/ARCADE/Imgs"}\n' > "$TMP/RApp/mame2003/config.json"
touch "$R2/ARCADE/sf2.zip" "$R2/MAME2003/mslug.zip" "$R2/ARCADE/Imgs/mslug.png" "$R2/ARCADE/Imgs/gone.png"
out=$(CM_FIND_FAIL="$R2/MAME2003" PATH="$TMP/bin:$PATH" sh "$CLEAN_MEDIA" --delete "$R2/ARCADE")
check "a shared folder not read: skipped ($out)" test "$out" = "skip: $R2/ARCADE (read error)"
check "its covers kept" test -f "$R2/ARCADE/Imgs/mslug.png" -a -f "$R2/ARCADE/Imgs/gone.png"
out=$(PATH="$TMP/bin:$PATH" sh "$CLEAN_MEDIA" "$R2/ARCADE" | sed "s|$R2/||")
check "read normally: cleaned as before ($out)" test "$out" = "ARCADE/Imgs/gone.png"
# Only the folders pass fails: "Vol. 1" would be taken for a file
mkdir -p "$R/GB/Vol. 1" && touch "$R/GB/Vol. 1/game.gb" "$R/GB/Imgs/Vol. 1.png"
out=$(CM_FIND_FAIL_DIRS="$R/GB" PATH="$TMP/bin:$PATH" sh "$CLEAN_MEDIA" --delete "$R/GB")
check "folders pass not read: skipped ($out)" test "$out" = "skip: $R/GB (read error)"
check "folder art kept" test -f "$R/GB/Imgs/Vol. 1.png"
check "the Scraper menu counts the consoles not checked" grep -q 'grep -c "^skip: .\* (read error)\$"' "$ROOT/static/build/.tmp_update/script/scraper/menu.sh"
end

begin clean_media_keeps_covers_shared_with_another_console
# MAME 2003 (RApp) lists Roms/MAME2003 with its covers in Roms/ARCADE/Imgs
R=$TMP/Roms
mkdir -p "$R/ARCADE/Imgs" "$R/MAME2003/Neo" "$TMP/RApp/mame2003" "$TMP/Emu/ARCADE"
printf '{\n"rompath":"../../Roms/MAME2003",\n"imgpath":"../../Roms/ARCADE/Imgs/"\n}\n' > "$TMP/RApp/mame2003/config.json"
printf '{"rompath":"../../Roms/ARCADE","imgpath":"../../Roms/ARCADE/Imgs"}\n' > "$TMP/Emu/ARCADE/config.json"
touch "$R/ARCADE/sf2.zip" "$R/MAME2003/mslug.zip" "$R/MAME2003/Neo/kof98.zip"
touch "$R/ARCADE/Imgs/sf2.png" "$R/ARCADE/Imgs/mslug.png" "$R/ARCADE/Imgs/Neo.png" \
    "$R/ARCADE/Imgs/kof98.png" "$R/ARCADE/Imgs/gone.png"
out=$(sh "$CLEAN_MEDIA" "$R/ARCADE" | sed "s|$R/||" | tr '\n' '|')
check "only the cover of a game in neither folder listed" test "$out" = "ARCADE/Imgs/gone.png|"
rm "$TMP/RApp/mame2003/config.json"
out=$(sh "$CLEAN_MEDIA" "$R/ARCADE" | grep -c "mslug")
check "without the MAME 2003 config its covers count as deleted games" test "$out" -eq 1
end

begin scraper_press_a_waits_for_a_only
# "Press A to continue" went on with any button: a D-pad press (or the
# console resting on its buttons) skipped the message. Only A (a space)
# ends it now, or the end of input (the terminal closed).
SCRAPER_MENU="$ROOT/static/build/.tmp_update/script/scraper/menu.sh"
eval "$(extract_fn "$SCRAPER_MENU" press_a)"
eval "$(extract_fn "$SCRAPER_MENU" keys_red)"
noansi() { sed "s/$(printf '\033')\[[0-9;]*m//g"; }
# press_a needs read -n (the console's ash has it; dash, the usual sh of a
# PC, does not): run it with a shell that has it, not with the one that
# happens to run this file.
pa_sh=
for _s in sh bash "busybox sh"; do
    if (printf 'x' | $_s -c 'IFS= read -n 1 -r _k') > /dev/null 2>&1; then
        pa_sh=$_s
        break
    fi
done
pa_run() { # input, then what follows press_a in the same shell
    printf "$1" | $pa_sh -c 'for f in keys_red press_a; do eval "$(sed -n "/^$f() {/,/^}/p" "$1")"; done; press_a "Press A"; '"$2" _ "$SCRAPER_MENU" | noansi
}
if [ -n "$pa_sh" ]; then
    out=$(pa_run '\033[B\033[Dx\n z' 'cat')
    check "D-pad, a letter and START ignored, A goes on ($pa_sh)" test "$out" = "Press Az"
    out=$(pa_run 'abc' 'echo "|end"')
    check "no A before the end of input: no hang ($pa_sh)" test "$out" = "Press A|end"
else
    skip "press_a tests (no shell with read -n: sh, bash or busybox)"
fi
out=$(keys_red "Press A to continue, MENU to exit" | sed "s/$(printf '\033')\[31;1m/<R>/g; s/$(printf '\033')\[0m/<\/R>/g")
check "the buttons in red, as in the menus ($out)" test "$out" = "Press <R>A</R> to continue, <R>MENU</R> to exit"
out=$(set -f; keys_red "Press A" > /dev/null; case $- in *f*) echo off ;; *) echo on ;; esac)
check "keys_red leaves a script's set -f as it was ($out)" test "$out" = off
out=$(set +f; keys_red "Press A" > /dev/null; case $- in *f*) echo off ;; *) echo on ;; esac)
check "keys_red leaves globbing on when it was ($out)" test "$out" = on
unset -f pa_run
for f in "$SCRAPER_MENU" "$ROOT/static/build/.tmp_update/script/scraper/scrap_screenscraper.sh" "$ROOT/static/build/.tmp_update/script/ota_update.sh"; do
    check "no any-key prompt left in ${f##*/}" sh -c '! grep -q "read -n 1 -s -r -p" "$1"' _ "$f"
done
end

begin shellect_native_mode_answers_like_the_terminal
SHL="$ROOT/static/build/.tmp_update/script/shellect.sh"
mkdir -p "$TMP/bin"
{
    echo '#!/bin/sh'
    echo "for a; do printf '<%s>' \"\$a\"; done >> '$TMP/args'; echo >> '$TMP/args'"
    # like the real prompt: the index in --index-file (-1 for B, menu);
    # FAKE_IDX for an index the exit status cannot hold
    echo 'f=; while [ $# -gt 0 ]; do [ "$1" = --index-file ] && f=$2; shift; done'
    echo 'a=${FAKE_RC:-0}; case $a in 255) i=-1 ;; 254) i=menu ;; *) i=$a ;; esac'
    echo '[ -n "$FAKE_IDX" ] && i=$FAKE_IDX'
    echo '[ -n "$f" ] && [ -z "$FAKE_NO_ANSWER" ] && echo "$i" > "$f"'
    echo 'exit $a'
} > "$TMP/bin/prompt"
chmod +x "$TMP/bin/prompt"
sed "s#/mnt/SDCARD/.tmp_update/bin/prompt#$TMP/bin/prompt#" "$SHL" > "$TMP/shellect.sh"
r=$(printf 'One\nTwo\nBack' | SHELLECT_NATIVE=1 SHELLECT_PARENT=Scraper FAKE_RC=1 sh "$TMP/shellect.sh" -t "--== MAIN MENU ==--" -b x -s 2)
check "A on the second item: its text" test "$r" = Two
check "the path, the title in sentence case, the start item" grep -q "<-p><Scraper><-t><Main menu><-s><1><--index-file><[^>]*><One><Two><Back>" "$TMP/args"
r=$(printf 'One\nBack' | SHELLECT_NATIVE=1 FAKE_RC=255 sh "$TMP/shellect.sh" -t "--== X ==--")
check "B: the menu's Back item" test "$r" = Back
r=$(printf 'One\nTwo' | SHELLECT_NATIVE=1 FAKE_RC=255 sh "$TMP/shellect.sh" -t "--== X ==--")
check "B without a Back item: nothing" test -z "$r"
printf 'Yes\nNo' | SHELLECT_NATIVE=1 FAKE_RC=254 sh "$TMP/shellect.sh" -m -t x > /dev/null
check "MENU with -m: exit 2" test $? -eq 2
# More than 254 items (a big PDF or video folder): the exit status wraps
# at 256 and 254/255 are MENU and B, so the index comes from the file.
big=$(i=1; while [ $i -le 300 ]; do echo "file$i"; i=$((i + 1)); done)
r=$(printf '%s' "$big" | SHELLECT_NATIVE=1 FAKE_RC=4 FAKE_IDX=260 sh "$TMP/shellect.sh" -t x)
check "item 261 of 300: itself, not item 5 ($r)" test "$r" = file261
r=$(printf '%s' "$big" | SHELLECT_NATIVE=1 FAKE_RC=254 FAKE_IDX=254 sh "$TMP/shellect.sh" -m -t x)
check "item 255: itself, not MENU ($r, rc $?)" test "$r" = file255
r=$(printf '%s' "$big" | SHELLECT_NATIVE=1 FAKE_RC=255 FAKE_IDX=255 sh "$TMP/shellect.sh" -t x)
check "item 256: itself, not B ($r)" test "$r" = file256
r=$(printf 'One\nBack' | SHELLECT_NATIVE=1 FAKE_NO_ANSWER=1 sh "$TMP/shellect.sh" -t x)
rc=$?
check "prompt gave no answer: as B (Back), exit 3 ($r, $rc)" sh -c 'test "$1" -eq 3 && test "$2" = Back' _ "$rc" "$r"
r=$(printf 'One\nTwo' | SHELLECT_NATIVE=1 FAKE_NO_ANSWER=1 sh "$TMP/shellect.sh" -t x)
check "no answer and no Back item: nothing chosen ($r)" test -z "$r"
check "no index file left behind" sh -c '! ls /tmp/shellect_index.* > /dev/null 2>&1'
end

begin scraper_long_scraping_warning
# Before the long jobs (all the roms of a console, all favorites, all
# consoles): a warning that A starts and MENU cancels. Not for one game.
SCRAPER_MENU="$ROOT/static/build/.tmp_update/script/scraper/menu.sh"
noansi() { sed "s/$(printf '\033')\[[0-9;]*m//g"; }
lw_sh=
for _s in sh bash "busybox sh"; do
    if (printf 'x' | $_s -c 'IFS= read -n 1 -r _k') > /dev/null 2>&1; then
        lw_sh=$_s
        break
    fi
done
lw_run() { # input, background (true/false), args...
    _in=$1 _bg=$2
    shift 2
    printf "$_in" | ScrapeInBackground=$_bg $lw_sh -c 'clear() { :; }; stty() { :; }; for f in keys_red Long_Scraping_Warning; do eval "$(sed -n "/^$f() {/,/^}/p" "$1")"; done; shift; Long_Scraping_Warning "$@"; echo "|rc=$?"' _ "$SCRAPER_MENU" "$@" | noansi
}
if [ -n "$lw_sh" ]; then
    out=$(lw_run ' ' false "SCRAPE ALL GB ROMS")
    check "A starts it ($lw_sh)" sh -c 'printf "%s" "$1" | grep -q "|rc=0$"' _ "$out"
    check "the title" sh -c 'printf "%s" "$1" | grep -q -- "--== SCRAPE ALL GB ROMS ==--"' _ "$out"
    check "the warning" sh -c 'printf "%s" "$1" | grep -q "Long scraping sessions are not recommended:"' _ "$out"
    check "MENU stops it, in the foreground" sh -c 'printf "%s" "$1" | grep -q "You can stop at any time with MENU."' _ "$out"
    check "the keys" sh -c 'printf "%s" "$1" | grep -q "Press A to start, MENU to cancel."' _ "$out"
    check "what to do if it freezes" sh -c 'printf "%s" "$1" | grep -q "If it freezes, hold POWER for at least 10 seconds" && printf "%s" "$1" | grep -q "^until the device turns off.$"' _ "$out"
    out=$(lw_run '\033[Bx\n' false "SCRAPE ALL CONSOLES" "12 consoles to scrape: this may take hours.")
    check "other keys don't start it, end of input: 1" sh -c 'printf "%s" "$1" | grep -q "|rc=1$"' _ "$out"
    check "the first line (the count)" sh -c 'printf "%s" "$1" | grep -q "^12 consoles to scrape: this may take hours.$"' _ "$out"
    out=$(lw_run ' ' true "SCRAPE ALL FAVORITES")
    check "in the background: MENU doesn't stop it" sh -c 'printf "%s" "$1" | grep -q "It runs in the background once this menu closes." && ! printf "%s" "$1" | grep -q "stop at any time"' _ "$out"
else
    skip "Long_Scraping_Warning tests (no shell with read -n)"
fi
unset -f lw_run
fn() { sed -n "/^$1 *()/,/^}/p" "$SCRAPER_MENU"; }
check "all the roms of a console: the warning, not for one game" sh -c 'printf "%s" "$1" | grep -q "\"\$onerom\" != 1" && printf "%s" "$1" | grep -q "Long_Scraping_Warning \"SCRAPE ALL"' _ "$(fn Launch_Scraping)"
check "all favorites: the warning, after Wi-Fi" sh -c 'printf "%s" "$1" | grep -A1 "^ *Batch_Prepare" | grep -q "Long_Scraping_Warning \"SCRAPE ALL FAVORITES\""' _ "$(fn Scrape_Favorites)"
check "all consoles: the warning, after Wi-Fi" sh -c 'printf "%s" "$1" | grep -A2 "^ *Batch_Prepare" | grep -q "Long_Scraping_Warning \"SCRAPE ALL CONSOLES\""' _ "$(fn Scrape_All_Consoles)"
check "all consoles: no second confirmation" sh -c '! printf "%s" "$1" | grep -q "shellect"' _ "$(fn Scrape_All_Consoles)"
end

begin shellect_only_a_confirms
# Right (Esc [ C, "C2" in shellect's key case) and "l" confirmed like A: a
# D-pad press could run the highlighted item ("Delete 14 files").
SH_SELECT="$ROOT/static/build/.tmp_update/script/shellect.sh"
check "Right does not confirm" sh -c '! grep -qE "^[[:space:]]*[^#]*C2[|)]" "$1"' _ "$SH_SELECT"
check "A (space) still confirms" grep -q '^[[:space:]]*"\$space"?) # A' "$SH_SELECT"
end

begin ota_onion_progress_fits_the_screen
# The download shows an onion filling up. It must fit the terminal with 4
# free rows under it (MENU question, result or error + "Press A"), or the
# messages scroll it off the top.
OTA_SCRIPT="$ROOT/static/build/.tmp_update/script/ota_update.sh"
for f in onion_layout onion_draw onion_status onion_percent; do eval "$(extract_fn "$OTA_SCRIPT" $f)"; done
stty() { [ "$1" = size ] && echo "$FAKE_SIZE"; }
FAKE_SIZE="29 53"; onion_layout
check "Miyoo 29x53: a 20-row onion" test "$onion_rows" -eq 20
check "Miyoo 29x53: 4 rows under it end on the last row" test $((onion_msg_row + 3)) -eq 29
FAKE_SIZE="40 53"; onion_layout
check "taller screen: at most 4 more rows" test "$onion_rows" -eq 22
check "taller screen: rows left free" test $((onion_msg_row + 3)) -le 40
FAKE_SIZE="25 63"; onion_layout
check "16 px font, 25x63: the tall onion, 16 rows" test "$onion_tall" -eq 1 -a "$onion_rows" -eq 16
check "25x63: 4 rows under it end on the last row" test $((onion_msg_row + 3)) -eq 25
drawn=$(onion_draw 50 | sed "s/$(printf '\033')\[[0-9]*;1H/\n/g; s/$(printf '\033')\[[0-9;]*[mK]//g" | grep -c .)
check "25x63: the onion draws its 16 rows ($drawn)" test "$drawn" -eq 16
FAKE_SIZE="24 53"; onion_layout
check "short screen: the compact onion" test "$onion_tall" -eq 0 -a "$onion_rows" -eq 12
check "short screen: still fits" test $((onion_msg_row + 3)) -le 24
FAKE_SIZE=""; onion_layout
check "no stty: the Miyoo size" test "$onion_lines" -eq 29 -a "$onion_cols" -eq 53
FAKE_SIZE="29 53"; onion_layout
esc=$(printf '\033') # not \x1b in sed: GNU only
drawn=$(onion_draw 50 | sed "s/${esc}\[[0-9]*;1H/\n/g; s/${esc}\[[0-9;]*[mK]//g" | grep -c .)
check "the onion draws all its rows ($drawn)" test "$drawn" -eq 20
half=$(onion_draw 50 | sed "s/${esc}\[[0-9]*;1H/\n/g; s/${esc}\[[0-9;]*[mK]//g" | grep -c '#')
full=$(onion_draw 100 | sed "s/${esc}\[[0-9]*;1H/\n/g; s/${esc}\[[0-9;]*[mK]//g" | grep -c '#')
check "50% fills about half its body ($half of $full rows)" test "$half" -ge $((full / 2 - 1)) -a "$half" -le $((full / 2 + 1))
check "0% is empty" test "$(onion_draw 0 | grep -c '#')" -eq 0
# BusyBox awk reads "name (" as a function call: no such concatenation
check "no 'name (' in the onion's awk (BusyBox)" sh -c '! sed -n "/^onion_draw()/,/^}/p" "$1" | sed 1d | grep -v "^[[:space:]]*#" | grep -E "[A-Za-z0-9_\"] \(" | grep -vE "\b(if|for|while|else)\b \("' _ "$OTA_SCRIPT"
out=$(onion_status 5242880 10485760 | sed "s/${esc}\[[0-9;]*[HK]//g")
check "status: percent and MB ($out)" sh -c 'echo "$1" | grep -q "50%   5.0 / 10.0 MB"' _ "$out"
# bytes * 100 passed 2^31 after 21 MB: a 32-bit shell went negative
onion_percent 214748365 432013312; check "percent past 21 MB: 49 ($onion_pct)" test "$onion_pct" -eq 49
onion_percent 432013312 432013312; check "percent at the end: 100 ($onion_pct)" test "$onion_pct" -eq 100
onion_percent 500000000 432013312; check "percent never over 100 ($onion_pct)" test "$onion_pct" -eq 100
onion_percent 0 432013312; check "percent at the start: 0 ($onion_pct)" test "$onion_pct" -eq 0
onion_percent 1000 x; check "size not a number: 0 ($onion_pct)" test "$onion_pct" -eq 0
onion_percent 1000 ""; check "no size: 0 ($onion_pct)" test "$onion_pct" -eq 0
onion_percent 500 900; check "size under 1 KB: 0 ($onion_pct)" test "$onion_pct" -eq 0
onion_percent 1048576 4194304; check "returns 0 below 100 %" test $? -eq 0
check "no bytes * 100 in the updater" sh -c '! grep -nE "(done|\\\$1) \\* 100" "$1"' _ "$OTA_SCRIPT"
unset -f stty onion_layout onion_draw onion_status onion_percent
end

begin low_battery_shutdown_rechecks_the_battery
# keymon's "Low battery: save and quit" leaves /tmp/.lowBat; runtime.sh shut
# down after every later game exit, even after a charge. Now it checks the
# battery first.
RT="$ROOT/static/build/.tmp_update/runtime.sh"
eval "$(sed -n '/^low_battery_shutdown_due() {/,/^}/p' "$RT" | sed "s#/tmp/percBat#$TMP/percBat#; s#/sys/devices/gpiochip0/gpio/gpio59/value#$TMP/gpio59#")"
sysdir=$TMP; mkdir -p "$TMP/config/battery"; MODEL_MM=283
axp() { echo "0:$FAKE_AXP"; }
not_due() { ! low_battery_shutdown_due; }
DEVICE_ID=354; HAS_AXP=1; FAKE_AXP=70
echo 4 > "$TMP/percBat"
check "Plus at 4 %, default level, not charging: shut down" low_battery_shutdown_due
echo 6 > "$TMP/percBat"
check "6 %: still within 2 % of the level" low_battery_shutdown_due
echo 30 > "$TMP/percBat"
check "charged to 30 % since: no shutdown" not_due
echo 4 > "$TMP/percBat"; FAKE_AXP=74
check "on the charger: no shutdown" not_due
FAKE_AXP=70; echo 15 > "$TMP/config/battery/exitAt"; echo 14 > "$TMP/percBat"
check "level 15 %, at 14 %: shut down" low_battery_shutdown_due
rm -f "$TMP/percBat"
check "no reading: shut down, as before" low_battery_shutdown_due
DEVICE_ID=283; HAS_AXP=0; echo 1 > "$TMP/gpio59"; echo 3 > "$TMP/percBat"
check "Mini on the charger (gpio59): no shutdown" not_due
echo 0 > "$TMP/gpio59"
check "Mini off the charger at 3 %: shut down" low_battery_shutdown_due
check "the game exit uses it" grep -q "if low_battery_shutdown_due; then" "$RT"
unset -f axp not_due low_battery_shutdown_due; unset sysdir
end


# Open MainUI 1.2.0's page headers: the badge behind their icon was the
# theme's red whatever the accent (Amiga500); the icons (white, or the
# consoles' own colours) stay as they are
begin header_badge_follows_the_accent
RES="$ROOT/static/build/.tmp_update/res/accent"
check "the badge is in the accent set" grep -q '^skin/header-badge.png$' "$RES/files.txt"
for c in $(sed '/^# made/,$d; /^#/d' "$RES/palette.txt" | cut -d' ' -f1); do
    [ "$c" = red ] && continue
    check "the badge in $c" test -f "$RES/$c/skin/header-badge.png"
done
check "the header icons are not recoloured" sh -c "! grep -q '^skin/header/' '$RES/files.txt'"
# The main menu's "RedOnion" sat 4 px above the middle of the pages'
# headers (badge y 14-45): moving to a page, it jumped (robcodedev)
if command -v python3 > /dev/null 2>&1 && python3 -c 'import PIL' 2> /dev/null; then
    for f in "$ROOT/static/build/Themes/Silky RedOnion/skin/miyoo-topbar.png" "$RES"/*/skin/miyoo-topbar.png; do
        check "the logo in the headers' middle (${f#$ROOT/})" python3 -c '
import sys
from PIL import Image
b = Image.open(sys.argv[1]).convert("RGBA").split()[3].getbbox()
sys.exit(0 if b and b[1] == 10 and b[3] == 32 else 1)' "$f"
    done
fi
end

# The ScreenScraper login was typed on the terminal's keyboard (X to show
# it, a hidden Enter key): "how the heck do you hit enter?" (MeowMan).
# kbinput now, and a cancelled one keeps the value instead of emptying it.
begin scraper_login_on_redonion_keyboard
SCRAPER_MENU="$ROOT/static/build/.tmp_update/script/scraper/menu.sh"
mkdir -p "$TMP/kb/bin"
eval "$(extract_fn "$SCRAPER_MENU" ui_readline | sed "s#/tmp/readline.txt#$TMP/kb/readline.txt#g")"
# a kbinput that prints what it was given and answers as told
cat > "$TMP/kb/bin/kbinput" << 'EOF2'
#!/bin/sh
echo "$@" > "$KB_ARGS"
[ "$KB_CANCEL" = 1 ] && exit 1
printf '\n\nRESULT:\n%s\n' "$KB_VALUE"
EOF2
chmod +x "$TMP/kb/bin/kbinput"
sysdir="$TMP/kb" SCRAPER_NATIVE=1 KB_ARGS="$TMP/kb/args" KB_VALUE=newuser ui_readline "Enter your ScreenScraper username." "username: " olduser 1
check "the typed value is kept" test "$(cat "$TMP/kb/readline.txt")" = newuser
check "the keyboard starts with the username, titled" test "$(cat "$TMP/kb/args")" = "-i olduser -t SCREENSCRAPER USERNAME"
sysdir="$TMP/kb" SCRAPER_NATIVE=1 KB_ARGS="$TMP/kb/args" KB_CANCEL=1 ui_readline "Enter your ScreenScraper password." "password: " secret
check "cancelled: the password stays" test "$(cat "$TMP/kb/readline.txt")" = secret
check "the password is not shown on the keyboard" test "$(cat "$TMP/kb/args")" = "-i  -t SCREENSCRAPER PASSWORD"
sysdir="$TMP/kb" SCRAPER_NATIVE=1 KB_ARGS="$TMP/kb/args" KB_VALUE= ui_readline "Enter your ScreenScraper username." "username: " olduser 1
check "an emptied value is empty" test -z "$(cat "$TMP/kb/readline.txt")"
check "no terminal for it any more" sh -c "! sed -n '/^ui_readline() {/,/^}/p' '$SCRAPER_MENU' | sed -n '/SCRAPER_NATIVE/,/^    fi/p' | grep -q 'bin/st'"
check "the account menu passes the current values" sh -c "grep -q 'ui_readline \"Enter your ScreenScraper username.\" \"username: \" \"\$userSS\" 1' '$SCRAPER_MENU' && grep -q 'ui_readline \"Enter your ScreenScraper password.\" \"password: \" \"\$passSS\"' '$SCRAPER_MENU'"
# "Username : x" over "Password: y" (Amiga500): the same "Name: value",
# and the choice still recognised
check "Username: as Password:" sh -c "grep -q 'Screenscraper information\\\\nUsername: \$userSS\\\\n' '$SCRAPER_MENU' && grep -q '^				\*Username:\\\\ \*)' '$SCRAPER_MENU'"
case "Username: someone" in *Username:\ *) _m=1 ;; *) _m=0 ;; esac
check "the menu line still picks Username" test "$_m" = 1
unset -f ui_readline
end

# Tweaks > Look and feel > Notes under the list, off: the game options
# (prompt) still showed the box (Amiga500)
# Kids Mode's PIN boxes as Clock's (Amiga500): rounded, the active one in
# the accent with arrows, LEFT/RIGHT in the footer instead of a help line
begin kids_pin_boxes_as_clock
VUI="$ROOT/src/kidsMode/videoui.c"
check "rounded PIN boxes" sh -c "sed -n '/^static void renderPin/,/^}/p' '$VUI' | grep -q 'ui_fillRoundRect'"
check "the active box in the selection's accent" sh -c "sed -n '/^static void renderPin/,/^}/p' '$VUI' | grep -q 'ui_accent()'"
check "arrows up and down on the active box" sh -c "sed -n '/^static void renderPin/,/^}/p' '$VUI' | grep -q 'pinArrow(.*true, ' && sed -n '/^static void renderPin/,/^}/p' '$VUI' | grep -q 'pinArrow(.*false, '"
check "no help line, < > MOVE in the footer" sh -c "! grep -q 'UP / DOWN changes' '$VUI' && sed -n '/^static void renderPin/,/^}/p' '$VUI' | grep -q 'theme_renderStandardHintNav(screen, \"OK\", \"BACK\", \"MOVE\")'"
end

# Header badges with an icon, not the title's first letter, on Kids
# Mode's PIN screens and GLO (Amiga500)
begin header_icons_pin_and_game_options
check "PIN screens: the kid icon" grep -q '{" pin", "kid"}' "$ROOT/src/common/theme/render/header.h"
check "Game options: the pad icon" grep -q '{"game options", "pad"}' "$ROOT/src/common/theme/render/header.h"
check "the titles they match" sh -c "grep -q 'strncpy(pin_title, \"Enter PIN\"' '$ROOT/src/kidsMode/videoui.c' && grep -q 'prompt -t \"Game options\"' '$ROOT/static/build/.tmp_update/script/game_list_options.sh'"
end

# The PIN digit centred between its arrows (Amiga500): placed by its own
# drawing, not by the font's line, which keeps room for g, p, y under it
begin kids_pin_digit_centred
VUI="$ROOT/src/kidsMode/videoui.c"
check "the glyph's metrics" sh -c "sed -n '/^static int pinInkOffset/,/^}/p' '$VUI' | grep -q 'TTF_GlyphMetrics'"
check "the digit drawn by them" sh -c "sed -n '/^static void renderPin/,/^}/p' '$VUI' | grep -q 'box_cy - pinInkOffset('"
end

# Kids Mode's lists follow Tweaks' "Notes under the list" (Amiga500)
begin kids_mode_follows_the_note_box_setting
check "kidui reads Tweaks' setting" grep -q 'theme_listSetNoteBox(!config_flag_get(".tweaksNoteBoxOff"));' "$ROOT/src/kidsMode/videoui.c"
end

# Kids Mode's screens with no button to show draw no footer: it stood as
# an empty grey bar (Amiga500)
begin kids_no_empty_footer
VUI="$ROOT/src/kidsMode/videoui.c"
check "No favorite games yet: no footer" sh -c "! sed -n '/^static void renderEmpty/,/^}/p' '$VUI' | grep -q 'theme_renderFooter'"
check "Time's up: no footer" sh -c "! sed -n '/^static void renderTimesUp/,/^}/p' '$VUI' | grep -q 'theme_renderFooter'"
end

# Kids Mode's parent menu: SELECT INFO in the footer, the timer in a header
# pill, where it no longer runs into the hints (Amiga500)
begin kids_menu_select_info_timer_in_header
VUI="$ROOT/src/kidsMode/videoui.c"
check "SELECT INFO when the row has a note" sh -c "sed -n '/^static void renderMenu/,/^}/p' '$VUI' | grep -q 'renderFooterHints(hints, footerShowsInfo(list) ? 4 : 3)'"
check "the SELECT pill in Kids Mode's hints" sh -c "sed -n '/^static int renderFooterHints/,/^}/p' '$VUI' | grep -q '_footer_drawSelect'"
check "the timer in the header's pill" sh -c "sed -n '/^static void renderMenu/,/^}/p' '$VUI' | grep -q 'ui_fillRoundRect(screen, pill'"
end

# Kids Mode's Controls & tips: "< > PAGE" in the footer (Amiga500)
begin kids_help_page_hint
check "LEFT/RIGHT shown" sh -c "sed -n '/^static void renderHelp/,/^}/p' '$ROOT/src/kidsMode/videoui.c' | grep -q 'theme_renderStandardHintNav(screen, \"OK\", \"BACK\", \"PAGE\")'"
end

# infoPanel --auto with one page draws no footer: no button to press,
# only an empty grey bar (Amiga500)
begin infopanel_auto_no_empty_footer
check "the footer only waiting for a button or with pages" grep -q '(wait_confirm || g_images_paths_count > 1)) {' "$ROOT/src/infoPanel/infoPanel.c"
end

# Kids Mode's Visible media folders: every row with a note, SELECT opens
# it (Amiga500)
begin kids_media_folders_notes
VUI="$ROOT/src/kidsMode/videoui.c"
check "no row without a note" sh -c "! grep -q 'list_addItem(&category_list' '$VUI'"
check "SELECT opens it" grep -q 'info_return = SCREEN_CATEGORIES;' "$VUI"
check "the list under the note" grep -q 'renderSettingsList(&category_list, "Visible media folders");' "$VUI"
end

# Start Kids Mode: Profile and Play timer with a note, SELECT INFO in the
# footer (Amiga500)
begin kids_start_notes
VUI="$ROOT/src/kidsMode/videoui.c"
check "no row without a note" sh -c "! grep -q 'list_addItem(&profile_list' '$VUI'"
check "SELECT opens it" grep -q 'info_return = SCREEN_PICKPROFILE;' "$VUI"
check "SELECT INFO in its footer" sh -c "sed -n '/^static void renderPickProfile/,/^}/p' '$VUI' | grep -q 'renderFooterHints(hints, footerShowsInfo(list) ? 4 : 3)'"
end

# Kids Mode's Visible media folders, Carousel settings and Other options
# with an icon in the header's badge, not V, C, O (Amiga500)
begin header_icons_kids_lists
H="$ROOT/src/common/theme/render/header.h"
check "media folders: film" grep -q '{"media folders", "film"}' "$H"
check "carousel and other options: kid" grep -q '{"carousel", "kid"}, {"other options", "kid"}' "$H"
end

# Kids Mode writes "Off", as Tweaks, not "OFF" (Amiga500)
begin kids_off_sentence_case
check "no OFF shown" sh -c "! grep -n '\"OFF\|OFF:' '$ROOT/src/kidsMode/videoui.c'"
end

# Open MainUI's switches (Settings > Wi-Fi...) "On"/"Off", as Tweaks and
# the language file's own 114 "Off" (Amiga500)
begin lang_en_on_off
for f in "$ROOT/static/build/miyoo/app/lang/en.lang" "$ROOT/static/build/miyoo/app/lang/en.lang.short"; do
    check "${f##*/}: 104 On" grep -qE '^	"104": +"On",$' "$f"
    check "${f##*/}: 105 Off" grep -qE '^	"105": +"Off",$' "$f"
done
end

# Kids Mode's rows that open a page end with "...": the list draws them
# with Tweaks' ">" (Amiga500)
begin kids_page_rows_chevron
VUI="$ROOT/src/kidsMode/videoui.c"
for l in "Carousel settings" "Other options" "Media folders"; do
    check "$l..." grep -q "\.label = \"$l\.\.\.\"," "$VUI"
done
check "the note's title without the dots" grep -q 'ui_pageTitle(list_currentItem(info_list)->label' "$VUI"
end

# infoPanel --card (Random Game): header, image and text side by side,
# A/B/X in the footer, X exits with 2 (Amiga500)
begin infopanel_card
IP="$ROOT/src/infoPanel"
check "--card read" grep -q 'strcmp(argv\[i\], "--card") == 0' "$IP/infoPanel.c"
check "--a-label and --x-label read" sh -c "grep -q '\"--a-label\"' '$IP/infoPanel.c' && grep -q '\"--x-label\"' '$IP/infoPanel.c'"
check "the card drawn before the other modes" grep -q 'int code = card_run(title_str, image_path, message_str,' "$IP/infoPanel.c"
check "A 0, X 2, B 255" sh -c "grep -q '#define CARD_EXIT_A 0' '$IP/card.h' && grep -q '#define CARD_EXIT_X 2' '$IP/card.h' && grep -q '#define CARD_EXIT_CANCEL 255' '$IP/card.h'"
check "header, panel, footer" sh -c "grep -q 'theme_renderHeader(screen, title, false)' '$IP/card.h' && grep -q 'ui_fillRoundRect(screen, panel' '$IP/card.h' && grep -q 'theme_renderStandardHintX(screen, a_label' '$IP/card.h'"
end

# Random Game on infoPanel's card, X picks another game (Amiga500)
begin random_game_card
RS="$ROOT/static/packages/App/Random Game/App/RandomGamePicker/random.sh"
check "the card, A PLAY, X ANOTHER" grep -q 'infoPanel -t "Random Game" -i "$imgpath" -m "$emuname\\n$label" --card --a-label PLAY --x-label ANOTHER' "$RS"
check "X (2) picks again" grep -q '\[ $retcode -eq 2 \] || break' "$RS"
end

# Its Recents entry, from randomGamePicker's "key=value" lines: a name with
# a key's word in it ("Space launch") made it four lines, an "=" cut it
# ("E=mc2" became "E"), a " or \ left it broken JSON.
begin random_game_recents_entry_whole
RS="$ROOT/static/packages/App/Random Game/App/RandomGamePicker/random.sh"
if command -v jq > /dev/null; then
    SD="$TMP/sd"; mkdir -p "$SD/.tmp_update/config" "$SD/Roms/GBA/Imgs" "$TMP/bin"
    : > "$SD/.tmp_update/config/.showRecents"
    sed "s|/mnt/SDCARD|$SD|g" "$RS" > "$TMP/random.sh"
    rom="$SD/Roms/GBA/E=mc2 Space launch path img.gba"
    img="$SD/Roms/GBA/Imgs/E=mc2 Space launch path img.png"; : > "$img"
    label='Say "Hi" E=mc2 \ launch'
    printf '#!/bin/sh\nprintf "emu=%%s\\nlabel=%%s\\npath=%%s\\nimg=%%s\\nlaunch=%%s\\n" GBA "$RG_LABEL" "$RG_ROM" "$RG_IMG" "%s/Emu/GBA/launch.sh"\n' "$SD" > "$TMP/bin/randomGamePicker"
    printf '#!/bin/sh\nexit 0\n' > "$TMP/bin/infoPanel"
    chmod +x "$TMP/bin/randomGamePicker" "$TMP/bin/infoPanel"
    RG_LABEL="$label" RG_ROM="$rom" RG_IMG="$img" PATH="$TMP/bin:$PATH" sh "$TMP/random.sh" > /dev/null 2>&1
    L="$SD/Roms/recentlist.json"
    check "one line, JSON" sh -c 'test "$(wc -l < "$1")" -eq 1 && head -n 1 "$1" | jq -e . > /dev/null' _ "$L"
    check "the name whole" test "$(head -n 1 "$L" | jq -r .label 2> /dev/null)" = "$label"
    check "the game's path whole" test "$(head -n 1 "$L" | jq -r .rompath 2> /dev/null)" = "$rom"
    check "its picture" test "$(head -n 1 "$L" | jq -r .imgpath 2> /dev/null)" = "$img"
    check "its launch" test "$(head -n 1 "$L" | jq -r .launch 2> /dev/null)" = "$SD/Emu/GBA/launch.sh"
else
    skip "jq not installed"
fi
end

# The battery in every new-look app's header, as Tweaks, Clock and SD Card
# Doctor (Amiga500); the installer alone runs before batmon
begin header_battery_everywhere
check "no app header without the battery" sh -c "! grep -rn 'cui_header(.*, *-1);' '$ROOT/src' --include=*.c --include=*.h | grep -v 'src/installUI/'"
end

# The keyboard's footer says what A does: types the key (Amiga500)
begin keyboard_a_types
KB="$ROOT/third-party/SearchFilter/src/kbinput/keyboard.hpp"
if [ -f "$KB" ]; then
    check "A Type, not Enter" grep -q '{res\[RES_BUTTON_A\], "Type", "A"},' "$KB"
fi
end

# One EXIT on the main page of AudioTune and SD Card Doctor: B; SELECT+START
# shown where B goes back (Amiga500)
begin one_exit_hint
check "AudioTune" grep -q 'if (page!=PAGE_HOME) {' "$ROOT/src/audiotune/audiotune.c"
check "SD Card Doctor" grep -q 'if (page!=PAGE_MAIN) {' "$ROOT/src/sdcarddoctor/sdcarddoctor.c"
end

# The FAT check report says its keys once, in the help line under the panel
# as on every page, not again inside the panel (Andy)
begin fat_report_hint_once
SDD="$ROOT/src/sdcarddoctor/sdcarddoctor.c"
check "A and B not in the help line: the buttons under it say them" test "$(grep -c 'A: SAVE REPORT  UP/DOWN: SCROLL' "$SDD")" = 0
check "the help line only says how to scroll" grep -q 'footer(c,"UP/DOWN: SCROLL");return;' "$SDD"
check "fsck's lines right under the panel's rule" grep -q 'label(c,35,218+i\*18,fat_ui_lines\[line\],1,WHITE);' "$SDD"
end

# AudioTune's version "v0.2.9", as SD Card Doctor, Button Lab, DisplayCal
begin audiotune_version_lower_v
check "v, not V" grep -q '^#define VERSION "v[0-9]' "$ROOT/src/audiotune/audiotune.c"
end

# SD Card Doctor's menu descriptions in sentence case, as Tweaks' (Amiga500)
begin sdcarddoctor_descriptions_sentence_case
check "a capital first" grep -q 'descs\[\]={"Samples key files","Reads every file","Read · write","Folder sizes","Asks before changing"}' "$ROOT/src/sdcarddoctor/sdcarddoctor.c"
end

# DisplayCal's reference pictures named in sentence case, as its tabs
begin displaycal_reference_sentence_case
check "Color bars..." grep -q '"Color bars", "White gray", "Gray ramp", "Natural", "Top bar"' "$ROOT/src/displaycal/displaycal_gui.c"
end

# Button Lab says each thing once: the count in the middle, "Press any
# button" in the middle (Amiga500)
begin buttonlab_no_repeats
BL="$ROOT/src/buttonlab/buttonlab.c"
check "no count chip in the header" sh -c "! grep -q 'count_chip' '$BL'"
check "no second press hint" sh -c "! grep -q '\"Press a button\"' '$BL'"
check "the count in the middle" grep -q 'snprintf(tmp,sizeof(tmp),"%02d / 15",n);' "$BL"
end

# DisplayCal: R, G, B white on the selected (accent) card (Amiga500)
begin displaycal_letters_on_accent
check "white when selected" grep -q 'ui_text(36,y+10,"R",2,selected?fg:px(255,40,40));' "$ROOT/src/displaycal/displaycal_gui.c"
end

# DisplayCal: the battery in its header, its status chip left of it, as
# the other apps (Amiga500)
begin displaycal_header_battery
DC="$ROOT/src/displaycal/displaycal_gui.c"
check "reads batmon's level" grep -q 'xopen("/tmp/percBat",0,0)' "$DC"
check "the chip left of it" grep -q 'if(pct>=0){battery_draw(right,pct);right-=ui_text_width("100%",0)+36;}' "$DC"
end

# Button Lab's messages in sentence case; titles and buttons in capitals
begin buttonlab_sentence_case
check "Buttons tested / Test complete" grep -q '"Test complete" : "Buttons tested"' "$ROOT/src/buttonlab/buttonlab.c"
end

# DisplayCal's messages under the cards in sentence case (Amiga500)
begin displaycal_messages_sentence_case
DC="$ROOT/src/displaycal/displaycal_gui.c"
check "no message in capitals" sh -c "! grep -qE '\"(BLF ACTIVE|RGB TOO DARK|DISP CSC|RGB PROC|OUTPUT RGB|DISP UNAVAILABLE|SDK FAILED|MAINUI VALUES)' '$DC'"
check "Output RGB" grep -q '"Output RGB"' "$DC"
end

# Backup's description short enough for the Apps list, which cut
# "...restore saves and settings" (Amiga500)
begin backup_description_fits
check "Back up saves and settings" grep -q '"description": "Back up saves and settings"' "$ROOT/static/packages/App/Backup (Saves and settings)/App/Backup/config.json"
end

# AudioTune's messages, names and help lines in sentence case; titles,
# the quick-access tiles' names, chips and buttons in capitals (Amiga500)
begin audiotune_sentence_case
AT="$ROOT/src/audiotune/audiotune.c"
check "test names" grep -q '"Music demo", "Bass 400 Hz", "Mid 1000 Hz", "Treble 4 kHz",' "$AT"
check "profiles" grep -q '"Flat", "Presence", "Full", "Clear", "Warm", "Bright", "Custom"' "$AT"
check "EQ bands in Hz, kHz" grep -q '{"250 Hz", "500 Hz", "1 kHz", "4 kHz", "8 kHz"}' "$AT"
check "On, not ON" sh -c "! grep -q '\"ON\"' '$AT'"
check "status" grep -q '"Sound system ready"' "$AT"
check "help line" grep -q '"UP/DOWN: choose    A: open    START: music"' "$AT"
check "titles kept" sh -c "grep -q '\"AUDIO OUTPUT\"' '$AT' && grep -q '\"QUICK ACCESS\"' '$AT'"
end

# Seven apps carry their icon as Icons/Default/app/<name>.png and point to
# it, so an icon pack can give them its own by name; "icon.png" could not
# tell them apart (Amiga500)
begin app_icons_by_name
for e in "AudioTune|AudioTune|audiotune" "Button Lab|ButtonLab|buttonlab" "DisplayCal|DisplayCal|displaycal" \
    "MiniCinema|MiniCinema|minicinema" "Mixtape|Mixtape|mixtape" "RedAmp|RedAmp|redamp" "SD Card Doctor|SDCardDoctor|sdcarddoctor"; do
    pkg=${e%%|*}; rest=${e#*|}; sub=${rest%%|*}; name=${rest#*|}
    d="$ROOT/static/packages/App/$pkg"
    check "$pkg: Icons/Default/app/$name.png" test -f "$d/Icons/Default/app/$name.png"
    check "$pkg: config.json points to it" grep -q "\"icon\": *\"/mnt/SDCARD/Icons/Default/app/$name.png\"" "$d/App/$sub/config.json"
done
end

# Silky RedOnion's app icons in RedOnion's red, also for the seven apps
# that had their own (Amiga500)
begin silky_app_icons
T="$ROOT/static/build/Themes/Silky RedOnion/icons/app"
for n in audiotune buttonlab displaycal minicinema mixtape redamp sdcarddoctor; do
    check "$n.png in the theme" test -f "$T/$n.png"
done
end

# Silky RedOnion's SELECT menus (bg-pop-menu-1..6): Classic keeps the
# theme's own, rounded at the bottom-right corner only; Tinted and Focus
# have them rounded at every corner, as their bottom bar, for every colour
# (Amiga500)
begin silky_pop_menu_round_corners
if command -v python3 > /dev/null 2>&1 && python3 -c 'import PIL' 2> /dev/null; then
    check "Classic: only the bottom-right corner see-through" python3 -I -c '
import sys
from PIL import Image
for n in range(1, 7):
    im = Image.open(sys.argv[1] + "/bg-pop-menu-%d.png" % n).convert("RGBA"); w, h = im.size
    a = [im.getpixel(p)[3] for p in ((0, 0), (w - 1, 0), (0, h - 1), (w - 1, h - 1))]
    if a[0] == 0 or a[1] == 0 or a[2] == 0 or a[3] != 0:
        sys.exit(1)
' "$ROOT/static/build/Themes/Silky RedOnion/skin"
    check "Tinted and Focus: four see-through corners, every colour" python3 -I -c '
import sys, os
from PIL import Image
res = sys.argv[1]
names = [l.split()[0] for l in open(res + "/palette.txt").read().split("# made")[0].splitlines() if l.strip() and not l.startswith("#")]
for style in ("tinted", "focus"):
    listed = open(res + "/files-%s.txt" % style).read().split()
    for n in range(1, 7):
        rel = "skin/bg-pop-menu-%d.png" % n
        if rel not in listed:
            sys.exit(1)
        for name in names:
            im = Image.open("%s/%s/%s/%s" % (res, name, style, rel)).convert("RGBA"); w, h = im.size
            if any(im.getpixel(p)[3] for p in ((0, 0), (w - 1, 0), (0, h - 1), (w - 1, h - 1))):
                sys.exit(1)
' "$ROOT/static/build/.tmp_update/res/accent"
else
    skip "silky_pop_menu_round_corners: no python3 with PIL"
fi
end

# The accent colours apart from each other: teal and cyan, orange and coral,
# gold and olive, blue and navy were nearly the same (Andy). Closest pair in
# OKLab 0.060 now, 0.043 before; white text on each at 4.5:1 or more.
begin accent_colours_apart
if command -v python3 > /dev/null 2>&1; then
    check "no two colours closer than 0.055 in OKLab, white text 4.5:1" python3 -I -c '
import sys, math, itertools
def lin(c):
    c /= 255
    return c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4
def rgb(h):
    return [lin(int(h[i:i + 2], 16)) for i in (0, 2, 4)]
def oklab(h):
    r, g, b = rgb(h)
    l = (0.4122214708 * r + 0.5363325363 * g + 0.0514459929 * b) ** (1 / 3)
    m = (0.2119034982 * r + 0.6806995451 * g + 0.1073969566 * b) ** (1 / 3)
    s = (0.0883024619 * r + 0.2817188376 * g + 0.6299787005 * b) ** (1 / 3)
    return (0.2104542553 * l + 0.7936177850 * m - 0.0040720468 * s,
            1.9779984951 * l - 2.4285922050 * m + 0.4505937099 * s,
            0.0259040371 * l + 0.7827717662 * m - 0.8086757660 * s)
def contrast(h):
    r, g, b = rgb(h)
    return 1.05 / (0.2126 * r + 0.7152 * g + 0.0722 * b + 0.05)
acc = [l.split()[1] for l in open(sys.argv[1]) if l.strip() and not l.startswith("#")]
if len(acc) != 23 or min(contrast(a) for a in acc) < 4.5:
    sys.exit(1)
if min(math.dist(oklab(a), oklab(b)) for a, b in itertools.combinations(acc, 2)) < 0.055:
    sys.exit(1)
# the eight of 4.6.2 farther than that from all the others
if min(math.dist(oklab(a), oklab(b)) for a in acc[15:] for b in acc if a != b) < 0.08:
    sys.exit(1)
' "$ROOT/static/build/.tmp_update/res/accent/palette.txt"
else
    skip "accent_colours_apart: no python3"
fi
end

# Silky RedOnion's large selected row (bg-list-l.png) as tall as the large
# rows, 90 px: at 94 Open MainUI's Apps list cut its bottom corners, and
# RedOnion's apps shrank it to 90 (review)
begin silky_large_bar_fits_the_row
if command -v python3 > /dev/null 2>&1 && python3 -c 'import PIL' 2> /dev/null; then
    check "the theme's and every colour's bg-list-l.png are 640x90" python3 -I -c '
import sys
from PIL import Image
res, theme = sys.argv[1], sys.argv[2]
names = [l.split()[0] for l in open(res + "/palette.txt").read().split("# made")[0].splitlines() if l.strip() and not l.startswith("#")]
# red is the theme itself: no folder of its own
paths = [theme + "/skin/bg-list-l.png"] + ["%s/%s/skin/bg-list-l.png" % (res, n) for n in names if n != "red"]
for p in paths:
    if Image.open(p).size != (640, 90):
        sys.exit(1)
' "$ROOT/static/build/.tmp_update/res/accent" "$ROOT/static/build/Themes/Silky RedOnion"
else
    skip "silky_large_bar_fits_the_row: no python3 with PIL"
fi
end

# Silky RedOnion's folder icon: the line folder had shrunk to 42x36 of its
# 60x60, very small at 10 rows (robcodedev); drawn again at 50x42
# (tools/icons/folder_icon.py), as the filled folder before it.
begin silky_folder_icon_size
FI="$ROOT/static/build/Themes/Silky RedOnion/skin/icon-folder.png"
box=$(python3 -c "
import sys
from PIL import Image
im = Image.open(sys.argv[1]).convert('RGBA')
b = im.split()[3].point(lambda v: 255 if v > 20 else 0).getbbox()
print(im.size[0], im.size[1], b[2] - b[0], b[3] - b[1])
" "$FI" 2> /dev/null)
set -- $box
check "60x60, as before" test "${1:-0}x${2:-0}" = 60x60
check "the folder at least 48 px wide" test "${3:-0}" -ge 48
check "and at least 40 px tall" test "${4:-0}" -ge 40
end

# Silky RedOnion's preview background (the gradient behind a list's
# picture) is drawn from y 60; Open MainUI 1.2.0 rc9 lets a tall one run on
# beneath the footer. At 364 px it stopped at y 424 and the footer showed
# the plain background under it on the right.
begin silky_preview_bg_reaches_the_bottom
PB="$ROOT/static/build/Themes/Silky RedOnion/skin/preview-bg.png"
size=$(python3 -c "
import sys
from PIL import Image
im = Image.open(sys.argv[1]).convert('RGBA')
w, h = im.size
rows = set(im.crop((0, y, w, y + 1)).tobytes() for y in range(h))
print(w, h, len(rows))
" "$PB" 2> /dev/null)
set -- $size
check "256 px wide, as before" test "${1:-0}" -eq 256
check "from y 60 to the bottom of the 480 px screen" test $((60 + ${2:-0})) -ge 480
check "the same gradient on every row" test "${3:-0}" -eq 1
end

# RedOnion's own lists (Tweaks, prompt, Kids Mode) draw preview-bg.png too,
# and do not draw the footer again on every list redraw: the 420 px picture
# is cut at the list's bottom, or it covered the footer.
begin list_preview_bg_cut_at_the_list
LH="$ROOT/src/common/theme/render/list.h"
fn=$(sed -n '/^void theme_renderListCustom/,/^}/p' "$LH")
check "the picture's room ends at the list's bottom" sh -c 'printf "%s\n" "$1" | grep -q "preview_bg_room = params.dim.y + params.dim.h - scaled_60;"' _ "$fn"
check "a taller picture is cut to it" sh -c 'printf "%s\n" "$1" | grep -q "preview_bg_src.h = preview_bg_room;"' _ "$fn"
check "the blit takes the cut part" sh -c 'printf "%s\n" "$1" | grep -q "SDL_BlitSurface(preview_bg, &preview_bg_src, screen, &preview_bg_rect);"' _ "$fn"
check "no whole-picture blit left" sh -c '! printf "%s\n" "$1" | grep -q "SDL_BlitSurface(preview_bg, NULL,"' _ "$fn"
# the rest beneath the footer, as Open MainUI 1.2.0 rc9 (render/footer.h,
# test_footer_layout): the list says when there is a rest, every time
check "the list tells the footer when the picture runs on below it" sh -c 'printf "%s\n" "$1" | grep -q "footer_preview_bg = preview_bg_room >= 0 && preview_bg_src.h > preview_bg_room;"' _ "$fn"
check "and that there is none, in a list without a picture" sh -c 'printf "%s\n" "$1" | grep -A1 -q "if (params.preview_bg)" && printf "%s\n" "$1" | grep -q "        footer_preview_bg = false;"' _ "$fn"
for prog in tweaks/tweaks.c prompt/prompt.c; do
    check "$prog draws the footer again when that changes" sh -c 'grep -q "if (footer_preview_bg != footer_preview_shown" "$1" && grep -q "footer_preview_shown = footer_preview_bg;" "$1"' _ "$ROOT/src/$prog"
done
end

# Every console package's icon has one in Silky RedOnion: Saturn had none
# and used the Default pack's (Amiga500)
begin silky_console_icons_complete
T="$ROOT/static/build/Themes/Silky RedOnion/icons"
missing=""
for f in "$ROOT"/static/packages/Emu/*/Icons/Default/*.png; do
    [ -f "$T/${f##*/}" ] || missing="$missing ${f##*/}"
done
check "no console icon missing from the theme:$missing" test -z "$missing"
end

# infoPanel --card leaves on SIGTERM as the other modes: it loops on
# appstate.h's quit, which the signal handler sets (Amiga500)
begin infopanel_card_signal
check "no local quit in card_run" sh -c "! sed -n '/^static int card_run/,/^}/p' '$ROOT/src/infoPanel/card.h' | grep -q 'bool quit'"
check "the shared one" grep -q '#include "appstate.h"' "$ROOT/src/infoPanel/card.h"
end

# DisplayCal shows no battery for batmon's 500 (charging, plain Mini), as
# the other apps; it showed 100% (Amiga500)
begin displaycal_battery_charging
check "over 100: none" grep -q 'return (i && v<=100)?v:-1;' "$ROOT/src/displaycal/displaycal_gui.c"
end

# The "< >" of Themes and Activity Tracker in an accent pill as the other
# footer buttons and the shared footer's: it was grey (Amiga500). The word
# is PAGE everywhere (Themes said BROWSE: Amiga500, one word for all).
# batmon notes the play time every few minutes of a game, so a power loss
# costs the last minutes only (the SQL is in test_playactivity_close.c)
begin play_time_noted_during_a_game
BM="$ROOT/src/batmon/batmon.c"
check "every 5 minutes" grep -q '^#define PLAY_CHECKPOINT_S 300$' "$ROOT/src/batmon/batmon.h"
check "only with a game on, not in standby" grep -qF 'if (is_suspended || access(GAME_RUNNING_FILE, F_OK) != 0)' "$BM"
check "in the background" grep -qF 'playActivity checkpoint > /dev/null 2>&1 &' "$BM"
check "playActivity knows it" grep -q 'strcmp(argv\[i\], "checkpoint")' "$ROOT/src/playActivity/playActivity.c"
end

begin footer_arrows_accent
# Activity Tracker has them on a game's page, where they go to the next game.
for f in "themeSwitcher/themeSwitcher.c PAGE" "playActivityUI/playActivityUI.c GAME"; do
    word=${f#* }
    f=${f% *}
    check "$f: no grey arrows pill" sh -c "! grep -q 'cui_rrect(&c, hx, 442, 36, 24, 6, CUI_TRACK)' '$ROOT/src/$f'"
    check "$f: accent pill" grep -q 'cui_rrect(&c, hx, 441, 40, 26, 13, CUI_ACCENT)' "$ROOT/src/$f"
    check "$f: < > $word" grep -q 'cui_text(&c, hx + 47, 454, "'$word'", 20, CUI_WHITE, CUI_LEFT);' "$ROOT/src/$f"
done
check "no BROWSE left" sh -c "! grep -rq '\"BROWSE\"' '$ROOT/src'"
end

# Clock's MOVE and CHANGE arrows in an accent pill too, as the other
# footers' arrows: they were grey (Amiga500)
begin clock_footer_arrows_accent
check "no grey arrows pill" sh -c "! grep -q 'cui_rrect(c, x, cy - 12, 36, 24, 6, CUI_TRACK)' '$ROOT/src/clock/main.c'"
check "accent pill" grep -q 'cui_rrect(c, x, cy - 13, 40, 26, 13, CUI_ACCENT)' "$ROOT/src/clock/main.c"
end

# Silky RedOnion's styles (Tweaks > Look and feel > Theme style): Classic
# is the theme's own pictures; Tinted and Focus are made for every colour,
# red too, and listed for accent_color.sh. Tinted: background, bars and
# cards lean to the accent. Focus: the accent on the selected card only, the
# others' icons grey (Amiga500)
begin theme_styles_generated
if command -v python3 > /dev/null 2>&1 && python3 -c 'import PIL' 2> /dev/null; then
    check "Tinted and Focus for every colour" python3 -I -c '
import sys, os
from PIL import Image
root = sys.argv[1]
res = root + "/static/build/.tmp_update/res/accent"
neutral = root + "/tools/accent/neutral/skin/"
bad = []
def lean(px, base, acc):
    d = [p - q for p, q in zip(px, base)]
    dm, am = sum(d) / 3, sum(acc) / 3
    return d != [0, 0, 0] and sum((u - dm) * (v - am) for u, v in zip(d, acc)) > 0
for style in ("tinted", "focus"):
    if not os.path.isfile(res + "/files-%s.txt" % style):
        bad.append("files-%s.txt missing" % style)
for line in open(res + "/palette.txt").read().split("# made")[0].splitlines():
    if not line.strip() or line.startswith("#"):
        continue
    name, acc = line.split()[:2]
    acc = [int(acc[i:i + 2], 16) for i in (0, 2, 4)]
    am = sum(acc) / 3
    for style in ("tinted", "focus"):
        d = "%s/%s/%s/skin/" % (res, name, style)
        try:
            n = Image.open(d + "ic-app-n.png").convert("RGBA")
            f = Image.open(d + "ic-app-f.png").convert("RGBA")
            bg = Image.open(d + "background.png").convert("RGB")
            bar = Image.open(d + "tips-bar-bg.png").convert("RGBA")
        except OSError:
            bad.append(name + " " + style + " missing")
            continue
        if style == "tinted":
            for what, px, base in (("background", bg.getpixel((5, 5)), (28, 28, 30)),
                                   ("bar", bar.getpixel((320, 30))[:3], (39, 39, 39)),
                                   ("card", n.getpixel((20, 240))[:3], (39, 39, 39))):
                if not lean(px, base, acc):
                    bad.append("%s tinted %s %s" % (name, what, px))
        else:
            icon = max((p for p in f.getdata() if p[3] > 200), key=lambda p: max(p[:3]) - min(p[:3]))
            if not lean(icon[:3], [sum(icon[:3]) / 3] * 3, acc):
                bad.append("%s focus: selected icon %s" % (name, icon[:3]))
            if max(max(p[:3]) - min(p[:3]) for p in n.getdata() if p[3] > 40) > 12:
                bad.append("%s focus: a colour on the card not selected" % name)
            if sum(f.getpixel((20, 240))[:3]) <= sum(n.getpixel((20, 240))[:3]):
                bad.append("%s focus: selected card not lighter" % name)
print(bad)
sys.exit(1 if bad else 0)
' "$ROOT"
    check "Classic: the theme keeps its own background and cards" python3 -I -c '
import sys
from PIL import Image
theme, neutral = sys.argv[1], sys.argv[2]
for rel in ("background.png", "ic-app-n.png", "ic-app-f.png"):
    if list(Image.open(theme + rel).convert("RGBA").getdata()) != list(Image.open(neutral + rel).convert("RGBA").getdata()):
        sys.exit(1)
' "$ROOT/static/build/Themes/Silky RedOnion/skin/" "$ROOT/tools/accent/neutral/skin/"
else
    skip "theme_styles_generated: no python3 with PIL"
fi
end

# A fourth style, Minimal (Amiga500): the home cards taken away, the icons
# alone on one flat very dark accent (4.6.2; Tinted's background before), a
# faint rounded halo behind the selected one. For every colour, from Tweaks
begin theme_style_minimal
RES="$ROOT/static/build/.tmp_update/res/accent"
check "listed for accent_color.sh" test -f "$RES/files-minimal.txt"
if command -v python3 > /dev/null 2>&1 && python3 -c 'import PIL' 2> /dev/null; then
    check "no card, the icon in the colour, a halo on the selected" python3 -I -c '
import sys
from PIL import Image
res = sys.argv[1]
for line in open(res + "/palette.txt").read().split("# made")[0].splitlines():
    if not line.strip() or line.startswith("#"):
        continue
    name, acc = line.split()[:2]
    acc = [int(acc[i:i + 2], 16) for i in (0, 2, 4)]
    d = "%s/%s/minimal/skin/" % (res, name)
    n = Image.open(d + "ic-app-n.png").convert("RGBA")
    f = Image.open(d + "ic-app-f.png").convert("RGBA")
    # where the card was (no icon there): see-through; on the selected, a faint light
    if n.getpixel((20, 240))[3] != 0:
        sys.exit("%s: card left on ic-app-n" % name)
    p = f.getpixel((20, 240))
    if not (0 < p[3] < 60 and min(p[:3]) > 200):
        sys.exit("%s: no halo on ic-app-f %s" % (name, p))
    # the icon: its most coloured opaque pixel leans to the accent
    icon = max((q for q in n.getdata() if q[3] > 200), key=lambda q: max(q[:3]) - min(q[:3]))
    m = sum(icon[:3]) / 3
    if sum((u - m) * (v - sum(acc) / 3) for u, v in zip(icon[:3], acc)) <= 0:
        sys.exit("%s: icon not in the colour %s" % (name, icon))
    # the background one flat colour, dark for the white text
    colours = Image.open(d + "background.png").convert("RGB").getcolors()
    if colours is None or len(colours) != 1 or max(colours[0][1]) > 75:
        sys.exit("%s: background not one dark colour" % name)
    # the bar can be seen: the Look editor takes its colour from the middle
    if Image.open(d + "tips-bar-bg.png").convert("RGBA").getpixel((320, 30))[3] == 0:
        sys.exit("%s: no bottom bar" % name)
' "$RES"
else
    skip "theme_style_minimal: no python3 with PIL"
fi
check "accent_color.sh: 3 is Minimal" grep -q '3) _style=minimal ;;' "$ROOT/static/build/.tmp_update/script/accent_color.sh"
check "Tweaks: Minimal the fourth value" grep -q '{"Classic", "Tinted", "Focus", "Minimal",' "$ROOT/src/tweaks/menus.h"
end

# Three more styles (Amiga500, 4.6.0-b3, picked from ten previews): Dark
# (black, dark cards, the selected one outlined in the accent), Gradient
# (the accent fading into black, faint white cards) and Soft (cards of
# tinted glass on a glow of the accent; until 4.6.2 Minimal's icons on
# Gradient's background). Made by tools/accent/gen_accent.py.
begin theme_styles_dark_gradient_soft
RES="$ROOT/static/build/.tmp_update/res/accent"
AC="$ROOT/static/build/.tmp_update/script/accent_color.sh"
for st in dark gradient soft; do
    check "$st listed for accent_color.sh" test -f "$RES/files-$st.txt"
    missing=""
    for c in $(sed '/^# made/,$d; /^#/d' "$RES/palette.txt" | cut -d' ' -f1); do
        while read -r f; do
            case "$f" in '' | \#*) continue ;; esac
            [ -f "$RES/$c/$st/$f" ] || missing="$missing $c/$st/$f"
        done < "$RES/files-$st.txt"
    done
    check "$st: every picture for every colour:$missing" test -z "$missing"
done
check "accent_color.sh: 4 Dark, 5 Gradient, 6 Soft" sh -c "grep -q '4) _style=dark ;;' '$AC' && grep -q '5) _style=gradient ;;' '$AC' && grep -q '6) _style=soft ;;' '$AC'"
labels=$(sed -n 's/.*value_labels = {\("Classic", "Tinted".*\)},$/\1/p' "$ROOT/src/tweaks/menus.h")
own=$(sed -n 's/^#define LOOK_OWN_NAMES //p' "$ROOT/src/tweaks/look_parts.h")
names=$(sed -n '/LOOK_STYLE_NAMES\[LOOK_STYLES\]/,/};/s/^    LOOK_OWN_NAMES, \(.*\)};$/\1/p' "$ROOT/src/tweaks/look_parts.h")
check "Tweaks: the editor's names, in its order" test -n "$names" -a "$labels" = "$own, $names"
check "Tweaks keeps all of them" sh -c "sed -n '/^void action_setThemeStyle/,/^}/p' '$ROOT/src/tweaks/actions.h' | grep -q 'value >= LOOK_STYLES'"
check "the generator makes them" grep -q 'STYLES = ("tinted", "focus", "minimal", "dark", "gradient", "soft")' "$ROOT/tools/accent/gen_accent.py"
# the note fits its buffer (STR_MAX, 256): a longer one was cut
check "the Theme style note fits in 255 bytes" sh -c "sed -n '/\.label = \"Theme style\"/,/Silky RedOnion.\");/p' '$ROOT/src/tweaks/menus.h' | sed -n '/^ *\"/p' | sed 's/^ *\"//; s/\");\$//; s/\"\$//; s/\\\\n\$/ /' | tr -d '\n' | awk '{ exit !(length(\$0) <= 255) }'"
if command -v python3 > /dev/null 2>&1 && python3 -c 'import PIL' 2> /dev/null; then
    check "Dark black, Gradient lit by the accent at the top, Soft in the middle" python3 -I -c '
import sys
from PIL import Image
res = sys.argv[1]
for line in open(res + "/palette.txt").read().split("# made")[0].splitlines():
    if not line.strip() or line.startswith("#"):
        continue
    name, acc = line.split()[:2]
    acc = [int(acc[i:i + 2], 16) for i in (0, 2, 4)]
    if Image.open("%s/%s/dark/skin/background.png" % (res, name)).convert("RGB").getpixel((320, 240)) != (0, 0, 0):
        sys.exit("%s: dark background not black" % name)
    for st in ("gradient", "soft"):
        # stored upside down: turned as MainUI does when it loads it
        bg = Image.open("%s/%s/%s/skin/background.png" % (res, name, st)).convert("RGB").transpose(Image.ROTATE_180)
        top, bottom = bg.getpixel((320, 0 if st == "gradient" else 184)), bg.getpixel((320, 479))
        if sum(top) <= sum(bottom) + 30:
            sys.exit("%s %s: not lighter there" % (name, st))
        m = sum(top) / 3
        if sum((u - m) * (v - sum(acc) / 3) for u, v in zip(top, acc)) <= 0:
            sys.exit("%s %s: top not in the colour %s" % (name, st, top))
' "$RES"
    # Until 4.6.2 Soft had Gradient's background and Minimal's cards, and
    # Minimal had Tinted's background and bars: another name, the same look
    check "no two styles with the same background or the same cards" python3 -I -c '
import sys
from PIL import Image
res = sys.argv[1]
styles = ("tinted", "focus", "minimal", "dark", "gradient", "soft")
for line in open(res + "/palette.txt").read().split("# made")[0].splitlines():
    if not line.strip() or line.startswith("#"):
        continue
    name = line.split()[0]
    for rel in ("background", "ic-game-n", "ic-game-f"):
        seen = {}
        for st in styles:
            px = Image.open("%s/%s/%s/skin/%s.png" % (res, name, st, rel)).convert("RGBA").tobytes()
            if px in seen:
                sys.exit("%s: %s the same in %s and %s" % (name, rel, seen[px], st))
            seen[px] = st
' "$RES"
else
    skip "theme_styles_dark_gradient_soft: no python3 with PIL"
fi
end

# Tweaks > Look and feel > Theme style: accent_color.sh copies the style's
# pictures (Tinted, Focus) over the colour's, red too; Classic and other
# themes keep the theme's own; a user's own picture stays (Amiga500)
begin theme_style_follows_tweaks
AC="$ROOT/static/build/.tmp_update/script/accent_color.sh"
RES="$ROOT/static/build/.tmp_update/res/accent"
mkdir -p "$TMP/sd/Themes/Silky RedOnion/skin" "$TMP/sd/Themes/Other/skin" "$TMP/sys/config/display" "$TMP/ov"
printf '{\n\t"theme":\t"%s/sd/Themes/Silky RedOnion/"\n}\n' "$TMP" > "$TMP/system.json"
ac() { SDROOT="$TMP/sd" SYSDIR="$TMP/sys" ACCENT_RES="$RES" OVERRIDES="$TMP/ov" SYSTEM_JSON="$TMP/system.json" PNGRESIZE=/none PNGSCALE=/none sh "$AC" "$@"; }
echo 1 > "$TMP/sys/config/display/accentColor"
echo 2 > "$TMP/sys/config/display/themeStyle"
ac
check "blue Focus: the style's cards over the colour's" cmp -s "$TMP/ov/skin/ic-app-n.png" "$RES/blue/focus/skin/ic-app-n.png"
check "and its background and bar" sh -c "cmp -s '$TMP/ov/skin/background.png' '$RES/blue/focus/skin/background.png' && cmp -s '$TMP/ov/skin/tips-bar-bg.png' '$RES/blue/focus/skin/tips-bar-bg.png'"
check "the colour's other pictures still there" cmp -s "$TMP/ov/skin/bg-list-s.png" "$RES/blue/skin/bg-list-s.png"
check "the style in the state" sh -c "head -n 1 '$TMP/ov/.accent_files' | grep -q '^Silky RedOnion|blue|focus|'"
check "listed as ours" grep -q '^skin/background.png$' "$TMP/ov/.accent_files"
echo 0 > "$TMP/sys/config/display/accentColor"
echo 1 > "$TMP/sys/config/display/themeStyle"
ac
check "red Tinted: the style's pictures" cmp -s "$TMP/ov/skin/ic-app-f.png" "$RES/red/tinted/skin/ic-app-f.png"
check "and no colour copies (red is the theme's)" test ! -e "$TMP/ov/skin/bg-list-s.png"
echo 0 > "$TMP/sys/config/display/themeStyle"
ac
check "Classic: the style's pictures removed" sh -c "test ! -e '$TMP/ov/skin/background.png' && test ! -e '$TMP/ov/skin/ic-app-f.png'"
mkdir -p "$TMP/ov/skin"
echo mine > "$TMP/ov/skin/background.png"
echo 2 > "$TMP/sys/config/display/themeStyle"
ac
check "a user's own background stays" grep -q mine "$TMP/ov/skin/background.png"
check "the other pictures of the style copied" cmp -s "$TMP/ov/skin/ic-app-n.png" "$RES/red/focus/skin/ic-app-n.png"
check "the user's not listed" sh -c "! grep -q '^skin/background.png$' '$TMP/ov/.accent_files'"
rm -f "$TMP/ov/skin/background.png"
ac "$TMP/sd/Themes/Other/"
check "another theme: Classic, the copies removed" test ! -e "$TMP/ov/skin/ic-app-n.png"
echo 20 > "$TMP/sys/config/display/themeStyle"
ac
check "an unknown style: Classic" test ! -e "$TMP/ov/skin/ic-app-n.png"
# A full card: cp leaves a cut file and fails. Never left there: it was
# taken for the user's own picture and stayed for good
ac_real_cp=$(command -v cp)
mkdir -p "$TMP/fullbin"
cat > "$TMP/fullbin/cp" << EOF
#!/bin/sh
for a; do
    case "\$a" in
        -r) exit_now=1 ;;
        */ic-app-n.png | */bg-list-s.png | */tips-bar-bg.png) cut=\$a ;;
    esac
    last=\$a
done
if [ "\$exit_now" = 1 ]; then # one good, one cut, then full
    $ac_real_cp "\$2/ic-game-n.png" "\$3/skin/" 2> /dev/null
    [ -f "\$2/ic-app-f.png" ] && printf cut > "\$3/skin/ic-app-f.png"
    [ -f "\$2/bg-list-s.png" ] && printf cut > "\$3/skin/bg-list-s.png"
    exit 1
fi
[ -n "\$cut" ] || exec $ac_real_cp "\$@"
[ -d "\$last" ] && last=\$last\${cut##*/}
printf cut > "\$last"
exit 1
EOF
chmod +x "$TMP/fullbin/cp"
ac_cut() { find "$TMP/ov/skin" -type f -size -4c | wc -l | tr -d ' '; }
for parts in "" "2 2 0000 0000 0000 000000 0"; do
    rm -rf "$TMP/ov"
    mkdir -p "$TMP/ov"
    echo 1 > "$TMP/sys/config/display/accentColor"
    echo 2 > "$TMP/sys/config/display/themeStyle"
    rm -f "$TMP/sys/config/display/lookParts"
    [ -z "$parts" ] || echo "$parts" > "$TMP/sys/config/display/lookParts"
    PATH="$TMP/fullbin:$PATH" ac 2> /dev/null
    check "a full card (parts '$parts'): no cut picture left" test "$(ac_cut)" = 0
    check "the ones that fitted are there" cmp -s "$TMP/ov/skin/ic-game-n.png" "$RES/blue/$([ -z "$parts" ] && echo focus || echo tinted)/skin/ic-game-n.png"
    echo 3 > "$TMP/sys/config/display/accentColor"
    ac
    check "with room again, the next colour is complete" cmp -s "$TMP/ov/skin/ic-app-n.png" "$RES/teal/$([ -z "$parts" ] && echo focus || echo tinted)/skin/ic-app-n.png"
    check "its selection too" cmp -s "$TMP/ov/skin/bg-list-s.png" "$RES/teal/skin/bg-list-s.png"
done
rm -f "$TMP/sys/config/display/lookParts"
# The power lost while a picture is copied (the colour's, one by one, when the
# user has a picture of their own)
rm -rf "$TMP/ov"; mkdir -p "$TMP/ov/skin" "$TMP/cutbin"
echo mine > "$TMP/ov/skin/Empty.png"
printf '#!/bin/sh\nfor a; do case "$a" in */bg-list-s.png) for last; do :; done; printf cut > "$last"; kill -9 $PPID; exit ;; esac; done\nexec %s "$@"\n' "$ac_real_cp" > "$TMP/cutbin/cp"
chmod +x "$TMP/cutbin/cp"
echo 1 > "$TMP/sys/config/display/accentColor"
(PATH="$TMP/cutbin:$PATH" ac) > /dev/null 2>&1
check "power lost in a copy: it was cut" test "$(cat "$TMP/ov/skin/bg-list-s.png" 2> /dev/null)" = cut
ac
check "and whole at the next start" cmp -s "$TMP/ov/skin/bg-list-s.png" "$RES/blue/skin/bg-list-s.png"
check "the user's own picture kept" test "$(cat "$TMP/ov/skin/Empty.png")" = mine
check "the pictures flushed before the mark that says they are there" sh -c "grep -B1 '^rm -f \"\\\$LIST.busy\"' '$AC' | grep -q '^sync'"
unset -f ac_cut
unset ac_real_cp
end

# Tweaks > Look > Theme style: Classic, Tinted, Focus, saved in
# display/themeStyle and applied with the colour; Tweaks draws its new
# background at once (Amiga500)
begin tweaks_theme_style
M="$ROOT/src/tweaks/menus.h"
A="$ROOT/src/tweaks/actions.h"
# Custom color... (4.6.2) between them, next to the colour it makes
check "the option, after Accent color" sh -c "sed -n '/^void menu_look(/,/^}/p' '$M' | grep -A2 'item_accentColor(' | grep -q 'item_themeStyle('"
check "its values" grep -q '{"Classic", "Tinted", "Focus"' "$M"
check "greyed out with another theme" sh -c "grep -A6 '\.label = \"Theme style\"' '$M' | grep -q 'disabled = !accent_themeIsSilky()'"
check "saved where accent_color.sh reads it" sh -c "sed -n '/^void action_setThemeStyle/,/^}/p' '$A' | grep -q 'config_setNumber(\"display/themeStyle\"' && grep -q 'config/display/themeStyle' '$ROOT/static/build/.tmp_update/script/accent_color.sh'"
check "applied with the colour, not at every step" sh -c "sed -n '/^void action_setThemeStyle/,/^}/p' '$A' | grep -q 'accent_pending = true' && ! sed -n '/^void action_setThemeStyle/,/^}/p' '$A' | grep -q 'accent_color.sh'"
check "the background loaded again once applied" sh -c "sed -n '/^void accent_applyPending/,/^}/p' '$A' | grep -q '_background_loaded = false'"
end

# Package Manager: B with changes not applied dropped them without a word
# (the header's "N changes" lost to one key); now it asks, in the box of
# "Leave without changes?", shared in canvas_ui.h (Amiga500)
begin pm_b_asks_before_discarding
KH="$ROOT/src/packageManager/keystateHandler.h"
PR="$ROOT/src/packageManager/render.h"
check "B with changes asks first" sh -c "grep -A3 'else if (!\*apply_changes && changesTotal() > 0) {' '$KH' | grep -q 'if (confirmDiscard(keystate))'"
check "the question says how many, A DISCARD and B KEEP" sh -c "sed -n '/^bool confirmDiscard/,/^}/p' '$PR' | grep -q 'Discard %d changes?' && sed -n '/^bool confirmDiscard/,/^}/p' '$PR' | grep -q '\"KEEP\", \"DISCARD\"'"
check "the same box as Leave without changes?" sh -c "sed -n '/^bool confirmDoNothing/,/^}/p' '$PR' | grep -q 'pm_confirm(' && sed -n '/^static bool pm_confirm/,/^}/p' '$PR' | grep -q 'cui_confirmBox(&c, title, text, b_label, a_label);'"
check "the box in canvas_ui.h" grep -q '^static inline void cui_confirmBox(CuiCanvas \*c, const char \*title, const char \*text,' "$ROOT/src/common/theme/render/canvas_ui.h"
end

# Clock: B or MENU with the time changed left without saving at once; now
# they ask (cui_confirmBox): A leaves, B or MENU stays (Amiga500)
begin clock_b_asks_before_discarding
CM="$ROOT/src/clock/main.c"
check "B and MENU ask when the time changed" sh -c "grep -A7 'case SW_BTN_MENU:' '$CM' | grep -q 'if (changed) {' && grep -A7 'case SW_BTN_MENU:' '$CM' | grep -q 'asking = true;'"
check "while asking, A leaves and B stays" sh -c "grep -A8 'if (asking) {' '$CM' | grep -q 'if (event.key.keysym.sym == SW_BTN_A)' && grep -A8 'if (asking) {' '$CM' | grep -q 'asking = false;'"
check "the question drawn over the screen" grep -q 'cui_confirmBox(&c, "Discard the new time?"' "$CM"
end

# Look and feel > SELECT INFO in the footer, a switch before Notes under
# the list: off, the hint is never shown (config/.tweaksInfoHintOff);
# SELECT still opens the note (a tester; Amiga500)
begin tweaks_info_hint_option
M="$ROOT/src/tweaks/menus.h"
check "a switch, from the flag" sh -c "grep -A4 '\.label = \"SELECT INFO in the footer\"' '$M' | grep -q 'value = !config_flag_get(\".tweaksInfoHintOff\")'"
check "before Notes under the list" sh -c "[ \$(grep -n '\"SELECT INFO in the footer\"' '$M' | cut -d: -f1) -lt \$(grep -n '\"Notes under the list\"' '$M' | cut -d: -f1) ]"
check "the switch writes the flag and draws the footer again" sh -c "sed -n '/^void action_setInfoHint/,/^}/p' '$ROOT/src/tweaks/actions.h' | grep -q 'config_flag_set(\".tweaksInfoHintOff\", !on);' && sed -n '/^void action_setInfoHint/,/^}/p' '$ROOT/src/tweaks/actions.h' | grep -q 'footer_changed = true;'"
check "Tweaks follows it" sh -c "grep -A2 'int info_now = list_hasInfoNote(menu_stack\[menu_level\]) &&' '$ROOT/src/tweaks/tweaks.c' | grep -q '!config_flag_get(\".tweaksInfoHintOff\")'"
# The game menu (GLO) and the other list prompts, and Kids Mode, drew SELECT
# INFO with the switch off (Amiga500, on the Mini Plus)
check "prompt (GLO) follows it" sh -c "grep -A1 'int info_now = list_hasInfoNote(&list)' '$ROOT/src/prompt/prompt.c' | grep -q '!config_flag_get(\".tweaksInfoHintOff\")'"
check "Kids Mode follows it" grep -q 'return list_hasInfoNote(list) && !config_flag_get(".tweaksInfoHintOff");' "$ROOT/src/kidsMode/videoui.c"
check "Kids Mode: no footer counts the note alone" sh -c "! grep -q 'list_hasInfoNote(list) ? ' '$ROOT/src/kidsMode/videoui.c'"
check "the note says where it applies" sh -c "grep -A8 '\.label = \"SELECT INFO in the footer\"' '$M' | grep -q 'GLO'"
end

begin prompt_follows_the_note_box_setting
check "prompt reads Tweaks' setting" grep -q 'theme_listSetNoteBox(!config_flag_get(".tweaksNoteBoxOff"));' "$ROOT/src/prompt/prompt.c"
check "the same flag as Tweaks" grep -q 'theme_listSetNoteBox(!config_flag_get(".tweaksNoteBoxOff"));' "$ROOT/src/tweaks/tweaks.c"
end

# On-screen texts written like the rest of RedOnion (Amiga500): "Name:"
# with no space before the colon
begin on_screen_texts
SCR="$ROOT/static/build/.tmp_update/script/scraper"
check "Successfully scraped: (the three scrapers)" sh -c "[ \$(grep -c '^echo \"Successfully scraped: ' '$SCR/scrap_screenscraper.sh' '$SCR/scrap_retroarch.sh' '$SCR/scrap_launchbox.sh' | grep -c ':1$') -eq 3 ]"
check "Battery Monitor's names" sh -c "! grep -q '\"[A-Z]* :\"' '$ROOT/src/batteryMonitorUI/batteryMonitorUI.c'"
check "no ADDITIONNAL (Ports)" sh -c "! grep -rq 'ADDITIONNAL' '$ROOT/static' '$ROOT/src'"
# American English, as color, favorite, center: "canceled" (Kids Mode and
# ScummVM wrote it so; Tweaks, Easy Netplay, Battery Monitor and SD Card
# Doctor "Cancelled")
check "Canceled on screen" sh -c "! grep -rn -i '\"[^\"]*cancelled[^\"]*\"' '$ROOT/src' '$ROOT/static' --include=*.c --include=*.h --include=*.sh | grep -v -e 'LOG(' -e printf_debug | grep -q ."
check "ROMs in Tweaks' tools, brackets for parens" sh -c "grep -q 'Show full arcade names\",' '$ROOT/src/tweaks/menus.h' && grep -q 'rename the ROM files' '$ROOT/src/tweaks/menus.h' && grep -q '(removes brackets, rankings' '$ROOT/src/tweaks/menus.h'"
end

# Battery Monitor's texts were 15 and 12 px, and the graph's names and
# level axis 14 px in its background picture (Amiga500): 16, as every
# RedOnion app
begin battery_monitor_text_16
BM="$ROOT/src/batteryMonitorUI/batteryMonitorUI.c"
BH="$ROOT/src/batteryMonitorUI/batteryMonitorUI.h"
check "the text size is the apps' smallest" grep -q '^#define TEXT_FONT_SIZE 16$' "$BH"
check "both text fonts open at it" sh -c "[ \$(grep -c 'TTF_OpenFont(.*TEXT_FONT_SIZE)' '$BM') -eq 4 ]"
check "no 12 or 15 px font left" sh -c "! grep -q 'TTF_OpenFont(.*, 1[25])' '$BM'"
check "the graph's names drawn, not in the picture" sh -c "grep -q 'renderText(\"SESSION:\"' '$BM' && grep -q 'renderTextAlignRight(\"BEST:\"' '$BM'"
check "the lines under the graph 20 px apart" sh -c "grep -q '^#define LABEL_SESSION_Y 433$' '$BH' && grep -q '^#define LABEL_CURRENT_Y 453$' '$BH'"
check "the dialogs' notes wrapped to their box" grep -q 'wrapDialogText(mf, lines\[i\].text, inner_w,' "$BM"
check "the dialogs' notes 24 px apart" grep -q '^#define BM_DIALOG_LINE_H 24$' "$BM"
check "the green notice's text clear of its frame" grep -q 'col_green, bx, 46, tw + 30);' "$BM"
BG_SRC="$ROOT/src/batteryMonitorUI/res/background.png"
BG_PKG="$ROOT/static/packages/App/RedOnion Battery Monitor/App/BatteryMonitorUI/res/background.png"
check "the package's background is the source's (the build copies it over)" cmp -s "$BG_SRC" "$BG_PKG"
if command -v python3 > /dev/null 2>&1 && python3 -c 'import PIL' 2> /dev/null; then
    check "no names nor level axis left in the picture" python3 -c '
import sys
from PIL import Image
px = Image.open(sys.argv[1]).convert("RGB").load()
for x0, y0, x1, y1 in ((0, 66, 26, 345), (10, 436, 90, 468), (536, 436, 586, 468)):
    if len({px[x, y] for x in range(x0, x1 + 1) for y in range(y0, y1 + 1)}) != 1:
        sys.exit(1)' "$BG_SRC"
fi
end

# ---- update_networking.sh: no Play Activity resume behind the GameSwitcher ----

eval "$(extract_fn "$NETWORK" lowest_pid_named)"
eval "$(extract_fn "$NETWORK" play_activity_resume)"

begin time_sync_resume_skipped_behind_the_gameswitcher
proc_dir="$TMP/proc"
sysdir="$TMP/sd"
mkdir -p "$proc_dir/700" "$sysdir"
echo retroarch > "$proc_dir/700/comm"
playActivity() { echo "$*" >> "$TMP/pa"; }
play_activity_resume
check "game running: resumed" test "$(cat "$TMP/pa")" = "resume"
rm -f "$TMP/pa"
touch "$sysdir/.runGameSwitcher"
mkdir -p "$proc_dir/710"
echo gameSwitcher > "$proc_dir/710/comm"
play_activity_resume
check "GameSwitcher in front: not resumed" test ! -e "$TMP/pa"
rm -rf "$proc_dir/710"
play_activity_resume
check "flag left over, no GameSwitcher: resumed" test "$(cat "$TMP/pa")" = "resume"
unset -f playActivity
unset proc_dir
end

# ---- Scraper menu: "Delete media of deleted games" from the main menu ----
# Its two choices are Option6/Option7 of Menu_Main. Handled in Menu_Config,
# whose Option6 is "Back to Main Menu" and Option7 the Game Info media
# settings, those two started the media cleaning instead.

begin scraper_menu_clean_media_in_main_menu
menu_fn() { sed -n "/^$1 *()/,/^}/p" "$SCRAPER_MENU"; }
check "configuration: Back still goes to the main menu" sh -c 'printf "%s" "$1" | grep -qF "\"\$Option6\") Menu_Main ;;"' _ "$(menu_fn Menu_Config)"
check "main menu: one console" sh -c 'printf "%s" "$1" | grep -qF "\"\$Option6\") Clean_Media \"/mnt/SDCARD/Roms/\$CurrentSystem\" ;;"' _ "$(menu_fn Menu_Main)"
check "configuration: all consoles" sh -c 'printf "%s" "$1" | grep -qF "\"\$Option10\") Clean_Media all ;;"' _ "$(menu_fn Menu_Config)"
check "main menu: not all consoles" sh -c '! printf "%s" "$1" | grep -q "Clean_Media all"' _ "$(menu_fn Menu_Main)"
end

# ---- Scraper main menu: this game's commands only (zazzagone) ----
# The game's and its console's commands, then Configuration and Exit. The
# long jobs (all favorites, all consoles, media of all consoles) moved to
# Configuration: a wrong press could start hours of scraping. "Delete
# cover" was an empty item without a cover, and an empty choice (MENU)
# matched it: "Removed" for a file that wasn't there.

begin scraper_main_menu_game_commands_first
menu_fn() { sed -n "/^$1 *()/,/^}/p" "$SCRAPER_MENU"; }
# shellect stub: saves the items, answers with what mm_pick set (once)
# (it runs in $(...): the answer is a file, used once)
{ menu_fn Menu_Main; menu_fn Menu_Config; } | sed "s|/mnt/SDCARD/.tmp_update/script/shellect.sh|mm_shellect|" > "$TMP/mm.sh"
mm_shellect() { cat > "$TMP/items"; cat "$TMP/pick" 2> /dev/null; rm -f "$TMP/pick"; }
mm_pick() { printf '%s' "$1" > "$TMP/pick"; }
clear() { :; }
Launch_Scraping() { echo "scrape $onerom" >> "$TMP/calls"; }
Clean_Media() { echo "clean $1" >> "$TMP/calls"; }
Delete_Game_Media() { echo delete_media >> "$TMP/calls"; }
Game_Has_Media() { [ -f "$TMP/has_media" ]; }
Scrape_Favorites() { echo favorites >> "$TMP/calls"; }
Scrape_All_Consoles() { echo all_consoles >> "$TMP/calls"; }
Menu_Config_BackgroundScraping() { echo background >> "$TMP/calls"; Mychoice="Exit"; }
. "$TMP/mm.sh"
CurrentSystem=CPS1 romname=dino.zip romNameNoExtension=dino
touch "$TMP/has_media"
: > "$TMP/calls"; mm_pick ""; Menu_Main
items=$(tr '\n' '|' < "$TMP/items")
check "main: game, its media, console, Configuration, Exit ($items)" test "$items" = "Scrape current rom: dino.zip|Delete cover and media: dino|Scrape all CPS1 roms|Delete media of deleted games: CPS1|Configuration|Exit|"
check "MENU (empty choice) with media: nothing done" test ! -s "$TMP/calls"
: > "$TMP/calls"; mm_pick "Delete cover and media: dino"; Menu_Main
check "Delete cover and media runs" test "$(cat "$TMP/calls")" = delete_media
rm "$TMP/has_media"
: > "$TMP/calls"; mm_pick ""; Menu_Main
items=$(tr '\n' '|' < "$TMP/items")
check "no media: no Delete item ($items)" sh -c 'case "$1" in *"Delete cover"*) exit 1 ;; esac' _ "$items"
check "MENU without media: nothing run" test ! -s "$TMP/calls"
: > "$TMP/calls"; mm_pick "Scrape current rom: dino.zip"; Menu_Main
check "this game still scraped" test "$(cat "$TMP/calls")" = "scrape 1"
: > "$TMP/calls"; mm_pick "Scrape all favorites"; Menu_Main
check "from a console list: no Scrape all favorites" test ! -s "$TMP/calls"
glo_tab=2; : > "$TMP/calls"; mm_pick "Scrape all favorites"; Menu_Main
items=$(tr '\n' '|' < "$TMP/items")
check "from Favorites: Scrape all favorites after the console ($items)" test "$items" = "Scrape current rom: dino.zip|Scrape all CPS1 roms|Scrape all favorites|Delete media of deleted games: CPS1|Configuration|Exit|"
check "from Favorites: it runs" test "$(cat "$TMP/calls")" = favorites
unset glo_tab
check "the game list options pass their tab on" grep -q '^export glo_tab="\$current_tab"' "$ROOT/static/build/.tmp_update/script/game_list_options.sh"
: > "$TMP/calls"; mm_pick ""; Menu_Config
items=$(tr '\n' '|' < "$TMP/items")
check "configuration: the long jobs before Back ($items)" sh -c 'case "$1" in *"|Scrape all favorites|Scrape all consoles|Delete media of deleted games: all consoles|Back|") exit 0 ;; esac; exit 1' _ "$items"
for job in "Scrape all favorites:favorites" "Scrape all consoles:all_consoles" "Delete media of deleted games: all consoles:clean all"; do
    : > "$TMP/calls"; mm_pick "${job%:*}"; Menu_Config
    check "configuration: ${job%:*}" test "$(cat "$TMP/calls")" = "${job##*:}"
done
# A submenu that leaves Mychoice set to "Exit" no longer makes the
# main menu's later tests exit: one case, decided before the call.
: > "$TMP/calls"; mm_pick "Toggle background scraping"; ( Menu_Config; echo returned >> "$TMP/calls" )
check "configuration: a submenu's choice doesn't leak ($(tr '\n' ' ' < "$TMP/calls"))" test "$(tr '\n' ' ' < "$TMP/calls")" = "background returned "
unset -f mm_shellect mm_pick clear Launch_Scraping Delete_Game_Media Game_Has_Media Clean_Media Scrape_Favorites Scrape_All_Consoles Menu_Config_BackgroundScraping Menu_Main Menu_Config
check "shellect: red cursor" grep -q "esc SGR 31 1; printf '>'" "$ROOT/static/build/.tmp_update/script/shellect.sh"
check "shellect: red title" grep -qF "esc SGR 31 1; printf '%s' \"\$msg\"; esc SGR 0 0" "$ROOT/static/build/.tmp_update/script/shellect.sh"
# The keys at the bottom: the key red, its action normal, same text
SHELLECT="$ROOT/static/build/.tmp_update/script/shellect.sh"
esc_c=$(printf '\033')
eval "$(extract_fn "$SHELLECT" esc)"
eval "$(extract_fn "$SHELLECT" keys_print)"
kp_marked() { keys_print "$1" | sed "s/$esc_c\[31;1m/<R>/g; s/$esc_c\[0;0m/<\/R>/g"; }
check "keys: Menu/A" test "$(kp_marked "Menu: Exit      A: Validate")" = "<R>Menu:</R> Exit      <R>A:</R> Validate"
check "keys: three keys, two-word action" test "$(kp_marked "Menu: Close PDF   Start: Exit   A: Open")" = "<R>Menu:</R> Close PDF   <R>Start:</R> Exit   <R>A:</R> Open"
check "keys: no key, as it is" test "$(kp_marked "no keys here")" = "no keys here"
unset -f esc keys_print kp_marked
end

# ---- Scraper: "Delete cover and media" finds all of this game's media ----
# "Delete cover" removed Imgs/<game>.png only: the Game Info media,
# screenshots and manual stayed (zazzagone).

begin scraper_game_media_files
eval "$(sed -n '/^Game_Media_Files ()/,/^}/p' "$SCRAPER_MENU")"
eval "$(sed -n '/^Game_Has_Media ()/,/^}/p' "$SCRAPER_MENU")"
ROMS_DIR=$TMP/Roms CurrentSystem=CPS1
r=$ROMS_DIR/CPS1
mkdir -p "$r/Imgs" "$r/Manuals" "$r/media/box2dfront" "$r/media/screenshot" "$r/media/videos"
romNameNoExtension="Dino [!] (World)"
for f in "Imgs/Dino [!] (World).png" "Manuals/Dino [!] (World).pdf" "media/box2dfront/Dino [!] (World).png" \
    "media/screenshot/Dino [!] (World)-1.png" "media/screenshot/Dino [!] (World)-2.png" "media/videos/Dino [!] (World).mp4" \
    "Imgs/Dino [!] (World) 2.png" "Imgs/Dino x.png" "media/screenshot/Dino [!] (World)-a.png" "Imgs/Dino [!] (World)-.png"; do
    touch "$r/$f"
done
out=$(Game_Media_Files | sed "s|^$r/||" | sort | tr '\n' '|')
check "cover, manual, media, numbered screenshots; not other games ($out)" test "$out" = "Imgs/Dino [!] (World).png|Manuals/Dino [!] (World).pdf|media/box2dfront/Dino [!] (World).png|media/screenshot/Dino [!] (World)-1.png|media/screenshot/Dino [!] (World)-2.png|media/videos/Dino [!] (World).mp4|"
Game_Has_Media; check "the menu sees its media" test $? -eq 0
for only in "Imgs/Solo.png" "Manuals/Solo.pdf" "media/videos/Solo.mp4"; do
    rm -rf "$TMP/solo"; mkdir -p "$TMP/solo/CPS1/$(dirname "$only")"; touch "$TMP/solo/CPS1/$only"
    ( ROMS_DIR=$TMP/solo romNameNoExtension=Solo; Game_Has_Media ); check "the menu sees only $only" test $? -eq 0
done
romNameNoExtension="Nothing"
check "a game without media: nothing" test -z "$(Game_Media_Files)"
Game_Has_Media; check "the menu sees none" test $? -eq 1
romNameNoExtension=
check "no game name: nothing" test -z "$(Game_Media_Files)"
unset -f Game_Media_Files Game_Has_Media; unset ROMS_DIR CurrentSystem romNameNoExtension
check "menu: Delete cover and media runs Delete_Game_Media" grep -qF '"$Option3") Delete_Game_Media ;;' "$SCRAPER_MENU"
end

# ---- Scraper menu: "Scrape all favorites" ----

begin scraper_favorites_list
eval "$(sed -n '/^Favorites_List ()/,/^}/p' "$SCRAPER_MENU")"
cat > "$TMP/fav.json" << 'FAVEOF'
{"label":"Metroid","launch":"/mnt/SDCARD/Emu/GBA/launch.sh","type":5,"rompath":"/mnt/SDCARD/Emu/GBA/../../Roms/GBA/Metroid Fusion (USA).gba"}
{"label":"Kids Mode","launch":"/mnt/SDCARD/App/KidsMode/launch.sh","type":5,"rompath":"/mnt/SDCARD/App/KidsMode/launch.sh"}
{"label":"Sonic","launch":"/mnt/SDCARD/Emu/MD/launch.sh","type":5,"rompath":"/mnt/SDCARD/Roms/MD/Sega/Sonic [!].md"}
{"label":"No path","launch":"/mnt/SDCARD/Emu/GB/launch.sh","type":5}
FAVEOF
tab=$(printf '\t')
check "games only, console and file name" test "$(Favorites_List "$TMP/fav.json")" = "GBA${tab}Metroid Fusion (USA).gba
MD${tab}Sonic [!].md"
check "no file: nothing" test -z "$(Favorites_List "$TMP/none.json")"
check "the account question once (scrap_screenscraper.sh)" grep -q 'SCRAPER_NO_ACCOUNT_PROMPT' "$SCRAPER_SS"
for sc in screenscraper launchbox retroarch; do
    check "progress under the $sc title" grep -q 'echo -e "$SCRAPER_PROGRESS' "$ROOT/static/build/.tmp_update/script/scraper/scrap_$sc.sh"
done
check "configuration menu: shown and handled" sh -c "grep -q 'Option8=\"Scrape all favorites\"' '$SCRAPER_MENU' && grep -q '\"\$Option8\") Scrape_Favorites ;;' '$SCRAPER_MENU'"
end

# ---- Scraper menu: "Scrape all consoles" ----

begin scraper_consoles_list
eval "$(sed -n '/^Consoles_List ()/,/^}/p' "$SCRAPER_MENU")"
R="$TMP/Roms"
mkdir -p "$R/GBA/Imgs" "$R/MD/Sega" "$R/SFC/Imgs" "$R/PS/media/box3d" "$R/MYSTERY" "$R/FC" "$R/PICO"
: > "$R/GBA/Metroid.gba"
: > "$R/MD/Sega/Sonic.md"                 # one folder down
: > "$R/SFC/Imgs/Mario.png"               # covers only
: > "$R/SFC/SFC_cache6.db"                # and the list cache
: > "$R/SFC/miyoogamelist.xml"
: > "$R/PS/media/box3d/Crash.png"         # Game Info media only
: > "$R/MYSTERY/game.bin"                 # not a console the scraper knows
: > "$R/FC/.hidden"
: > "$R/PICO/celeste.p8.png"              # PICO-8 carts are PNG files
check "consoles with games, known to the scraper" test "$(SCRAPER_DIR="$(dirname "$SCRAPER_SS")" Consoles_List "$R" | tr '\n' ' ')" = "GBA MD PICO "
check "no Roms folder: nothing" test -z "$(SCRAPER_DIR="$(dirname "$SCRAPER_SS")" Consoles_List "$TMP/none")"
check "configuration menu: shown and handled" sh -c "grep -q 'Option9=\"Scrape all consoles\"' '$SCRAPER_MENU' && grep -q '\"\$Option9\") Scrape_All_Consoles ;;' '$SCRAPER_MENU'"
check "asks before starting" grep -q 'SCRAPE ALL CONSOLES' "$SCRAPER_MENU"
end

# ---- System log snapshot: network services as Tweaks has them ----

begin snapshot_netserv_status
eval "$(extract_fn "$ROOT/static/build/.tmp_update/script/diagnostics/util_snapshot.sh" get_netserv_status)"
log() { :; }
sysdir=$TMP
mkdir -p "$sysdir/config"
touch "$sysdir/config/.sshState" "$sysdir/config/.ftpState_" "$sysdir/config/.syncthingState"
out=$(get_netserv_status)
check "a service switched on is Enabled" sh -c 'printf "%s\n" "$1" | grep -q "^ssh: *Enabled$"' _ "$out"
check "one switched off is Disabled" sh -c 'printf "%s\n" "$1" | grep -q "^ftp: *Disabled$"' _ "$out"
check "one never switched is Disabled" sh -c 'printf "%s\n" "$1" | grep -q "^hotspot: *Disabled$"' _ "$out"
check "Syncthing is listed" sh -c 'printf "%s\n" "$1" | grep -q "^syncthing: *Enabled$"' _ "$out"
check "each service once" test "$(printf '%s\n' "$out" | cut -d: -f1 | sort | uniq -d)" = ""
unset -f get_netserv_status log
end

# ---- Netplay.sh: MENU during the set-up, and the CPU governor ----

begin netplay_menu_cancel_and_governor
NP="$ROOT/static/build/App/romscripts/Netplay.sh"
np_sh=$(command -v bash || echo sh) # Netplay.sh uses == (ash with bash extensions)
mkdir -p "$TMP/stub" "$TMP/sd/script/netplay" "$TMP/sd/script/network"
sed -e "s#/sys/devices/system/cpu/cpu0/cpufreq/scaling_governor#$TMP/gov#g" \
    -e "s#^sysdir=.*#sysdir=$TMP/sd#" -e "s#LD_PRELOAD=[^ ]* ##" "$NP" > "$TMP/Netplay.sh"
# prompt answers from a file, one line per call
cat > "$TMP/stub/prompt" << 'STUB'
#!/bin/sh
n=$(head -n 1 "$NP_ANSWERS"); sed -i 1d "$NP_ANSWERS"; exit $n
STUB
# A session killed by MENU: hostapd and tcpsvd are left running
printf '#!/bin/sh\ntouch "$NP_RUN/hostapd" "$NP_RUN/tcpsvd"\n' > "$TMP/sd/script/netplay/easy-netplay_server.sh"
printf '#!/bin/sh\necho cleanup >> "$NP_RUN/log"; rm -f "$NP_RUN/hostapd" "$NP_RUN/tcpsvd"\n' > "$TMP/sd/script/network/hotspot_cleanup.sh"
printf '#!/bin/sh\n:\n' > "$TMP/sd/script/network/wifi_power_save.sh"
printf '#!/bin/sh\n[ -e "$NP_RUN/$1" ]\n' > "$TMP/stub/pgrep"
printf '#!/bin/sh\nshift; rm -f "$NP_RUN/$1"\n' > "$TMP/stub/killall"
printf '#!/bin/sh\ntouch "$NP_RUN/network_changed"\n' > "$TMP/stub/touch_nc"
chmod +x "$TMP"/stub/* "$TMP"/sd/script/*/*
sed -i "s#touch /tmp/network_changed#touch \"\$NP_RUN/network_changed\"#g" "$TMP/Netplay.sh"
np_run() { # answers...
    rm -rf "$TMP/run"; mkdir -p "$TMP/run"
    printf '%s\n' "$@" > "$TMP/answers"
    echo performance > "$TMP/gov"
    NP_ANSWERS="$TMP/answers" NP_RUN="$TMP/run" PATH="$TMP/stub:$PATH" \
        $np_sh "$TMP/Netplay.sh" /mnt/SDCARD/Roms/SFC/Mario.sfc "" > /dev/null 2>&1
    np_rc=$?
}
# A game menu script exits non-zero to go back to the list: 0 started the
# game after B (the same bug as the Clock's Set time).
np_run 255
check "B at the first question: ondemand" test "$(cat "$TMP/gov")" = ondemand
check "B at the first question: back to the list" test "$np_rc" -ne 0
np_run 0 255
check "B at the second question: ondemand" test "$(cat "$TMP/gov")" = ondemand
check "B at the second question: back to the list" test "$np_rc" -ne 0
np_run 0 1
check "after a session: back to the list" test "$np_rc" -ne 0
check "host killed by MENU: hotspot cleaned up" test "$(cat "$TMP/run/log" 2> /dev/null)" = cleanup
check "no hostapd, no tcpsvd left" test ! -e "$TMP/run/hostapd" -a ! -e "$TMP/run/tcpsvd"
check "a network check is asked for" test -e "$TMP/run/network_changed"
check "after a session: ondemand" test "$(cat "$TMP/gov")" = ondemand
# A user hotspot running while Standard Netplay is used is left alone
printf '#!/bin/sh\ntouch "$NP_RUN/hostapd"\n' > "$TMP/sd/script/netplay/standard-netplay.sh"
chmod +x "$TMP/sd/script/netplay/standard-netplay.sh"
np_run 0 0
check "Standard Netplay: the user's hotspot stays" test -e "$TMP/run/hostapd" -a ! -e "$TMP/run/log"
# A joining Pokemon client killed by MENU leaves its FTP server
printf '#!/bin/sh\ntouch "$NP_RUN/tcpsvd"\n' > "$TMP/sd/script/netplay/easy-netplay_client_pokemon.sh"
chmod +x "$TMP/sd/script/netplay/easy-netplay_client_pokemon.sh"
sed -i "s#\$sysdir/script/netplay/easy-netplay_client_pokemon.sh#$TMP/sd/script/netplay/easy-netplay_client_pokemon.sh#" "$TMP/Netplay.sh"
rm -rf "$TMP/run"; mkdir -p "$TMP/run"; printf '1\n2\n' > "$TMP/answers"
NP_ANSWERS="$TMP/answers" NP_RUN="$TMP/run" PATH="$TMP/stub:$PATH" \
    $np_sh "$TMP/Netplay.sh" /mnt/SDCARD/Roms/GB/Red.gb "" > /dev/null 2>&1
check "client: its FTP server is stopped" test ! -e "$TMP/run/tcpsvd"
unset -f np_run
end

# ---- netplay: the appended configuration is never saved into retroarch.cfg ----

begin netplay_override_not_saved_on_exit
for f in netplay_override.cfg easynetplay_override.cfg; do
    check "$f: config_save_on_exit = false" grep -q '^config_save_on_exit = "false"$' "$ROOT/static/build/RetroArch/.retroarch/$f"
done
end

# ---- Easy Netplay: what a cookie may name, consoles without netplay, CPU speed ----

begin easy_netplay_cookie_and_cores
NPD="$ROOT/static/build/.tmp_update/script/netplay"
for f in easy-netplay_client.sh easy-netplay_client_pokemon.sh; do
    eval "$(extract_fn "$NPD/$f" cookie_paths_ok)"
    cp_ok() { core=$1; rom=$2; cookie_paths_ok; }
    C=/mnt/SDCARD/RetroArch/.retroarch/cores
    check "$f: a core and a game" cp_ok "$C/tgbdual_libretro.so" "/mnt/SDCARD/Roms/GB/Pokemon Red.gb"
    check "$f: a game in a sub-folder" cp_ok "$C/snes9x2005_libretro.so" "/mnt/SDCARD/Roms/SFC/RPG/Chrono... Trigger.sfc"
    ! cp_ok /mnt/SDCARD/.tmp_update/runtime.sh "/mnt/SDCARD/Roms/GB/a.gb"
    check "$f: no core elsewhere" test $? -eq 0
    ! cp_ok "/mnt/SDCARD/.tmp_update/x_libretro.so" "/mnt/SDCARD/Roms/GB/a.gb"
    check "$f: no core outside cores/" test $? -eq 0
    ! cp_ok "$C/../../../.tmp_update/x_libretro.so" "/mnt/SDCARD/Roms/GB/a.gb"
    check "$f: no .. in the core" test $? -eq 0
    ! cp_ok "$C/x_libretro.so" "/mnt/SDCARD/Roms/../.tmp_update/runtime.sh"
    check "$f: no .. in the ROM" test $? -eq 0
    ! cp_ok "$C/x_libretro.so" "/mnt/SDCARD/.tmp_update/runtime.sh"
    check "$f: no ROM outside Roms/" test $? -eq 0
    ! cp_ok "$C/none" "/mnt/SDCARD/Roms/NDS/a.nds"
    check "$f: no core named none" test $? -eq 0
    # #370: the host sends the game as Open MainUI's lists spell it
    eval "$(extract_fn "$NPD/$f" rom_under_roms)"
    check "$f: Emu/<console>/../../Roms is the game under Roms" test "$(rom_under_roms "/mnt/SDCARD/Emu/FC/../../Roms/FC/Super Mario Bros (U).nes")" = "/mnt/SDCARD/Roms/FC/Super Mario Bros (U).nes"
    check "$f: and is accepted" cp_ok "$C/fceumm_libretro.so" "$(rom_under_roms "/mnt/SDCARD/Emu/FC/../../Roms/FC/Super Mario Bros (U).nes")"
    check "$f: a path under Roms unchanged" test "$(rom_under_roms "/mnt/SDCARD/Roms/SFC/RPG/a.sfc")" = "/mnt/SDCARD/Roms/SFC/RPG/a.sfc"
    for r in "/mnt/SDCARD/Emu/FC/../../../.tmp_update/runtime.sh" "/mnt/SDCARD/Emu/../../Roms/FC/a.nes" "/mnt/SDCARD/Emu/./../../Roms/FC/a.nes" "/mnt/SDCARD/Emu/FC/../../Roms/../.tmp_update/runtime.sh" "/mnt/SDCARD/Emu/FC/x/../../Roms/FC/a.nes"; do
        ! cp_ok "$C/fceumm_libretro.so" "$(rom_under_roms "$r")"
        check "$f: still refused: $r" test $? -eq 0
    done
    unset -f cookie_paths_ok cp_ok rom_under_roms
done

# Host: a console without netplay stops before anything is set up
eval "$(extract_fn "$NPD/easy-netplay_server.sh" Get_NetplayCore)"
sysdir=$TMP/sd
mkdir -p "$sysdir/config"
cp "$ROOT/static/build/.tmp_update/config/netplay_cores.conf" "$sysdir/config/"
build_infoPanel_and_log() { echo "$1|$2" >> "$TMP/panels"; }
sleep() { :; }
cookie_rom_path="/mnt/SDCARD/Roms/NDS/Mario Kart DS.nds" cookie_core_path=x
netplaycore=
Get_NetplayCore
check "NDS: Get_NetplayCore fails" test $? -eq 1
check "NDS: says not compatible" grep -q "^Netplay impossible|NDS not compatible" "$TMP/panels"
cookie_rom_path="/mnt/SDCARD/Roms/SFC/Mario.sfc" netplaycore=
Get_NetplayCore
check "SFC: the table's core, full path" test "$netplaycore" = /mnt/SDCARD/RetroArch/.retroarch/cores/snes9x2005_libretro.so
check "SFC: 1500 MHz" test "$cpuspeed" = 1500
check "lets_go asks before the hotspot" sh -c 'sed -n "/^lets_go() {/,/^}/p" "$1" | grep -n "Get_NetplayCore\|hotspot_create" | head -n 1 | grep -q "Get_NetplayCore || exit"' _ "$NPD/easy-netplay_server.sh"
unset -f Get_NetplayCore build_infoPanel_and_log sleep

# The speed goes into the cookie, and into the core's folder on the client
eval "$(extract_fn "$NPD/easy-netplay_server.sh" create_cookie_info | sed "s#/mnt/SDCARD/RetroArch/retroarch.cookie#$TMP/cookie#")"
log() { :; }
xcrc() { echo 1234; }
netplaycore=$TMP/core.so cookie_rom_path=$TMP/rom.sfc cpuspeed=1500
: > "$netplaycore"; : > "$cookie_rom_path"
create_cookie_info
check "the cookie has the speed" grep -q '^\[cpuspeed\]: 1500$' "$TMP/cookie"
{ echo "[core]: /mnt/SDCARD/RetroArch/.retroarch/cores/snes9x2005_libretro.so"; echo "[rom]: /mnt/SDCARD/Roms/SFC/Mario.sfc"; echo "[cpuspeed]: 1500"; } > "$TMP/cookie.client"
eval "$(extract_fn "$NPD/easy-netplay_client.sh" rom_under_roms)"
eval "$(extract_fn "$NPD/easy-netplay_client.sh" read_cookie | sed "s#/mnt/SDCARD/RetroArch/retroarch.cookie.client#$TMP/cookie.client#")"
url_encode() { echo "$*"; }
core= rom= cpuspeed= core_config_folder=
read_cookie
check "client: speed kept" test "$cpuspeed" = 1500
check "client: the core's folder" test "$core_config_folder" = "Snes9x 2005"
sed -i 's#Roms/SFC#Roms/FC#' "$TMP/cookie.client"
cpuspeed= ; read_cookie
check "client: no folder, no speed" test -z "$cpuspeed"
sed -i 's#^\[rom\]: /mnt/SDCARD/Roms/FC/#[rom]: /mnt/SDCARD/Emu/FC/../../Roms/FC/#' "$TMP/cookie.client"
read_cookie
check "client: the game read under Roms (#370)" test "$rom" = /mnt/SDCARD/Roms/FC/Mario.sfc
check "host FTP is read-only" sh -c '! grep -n "ftpd -w" "$1"' _ "$NPD/easy-netplay_server.sh"
unset -f create_cookie_info read_cookie rom_under_roms log xcrc url_encode
end

# ---- Pokemon trade (GB/GBC): the client's save is never lost, cookies, TGB Dual ----

begin pokemon_trade_saves_and_cookies
NPD="$ROOT/static/build/.tmp_update/script/netplay"
SRV="$NPD/easy-netplay_server_pokemon.sh"
CLI="$NPD/easy-netplay_client_pokemon.sh"
sysdir=$TMP/sd
mkdir -p "$sysdir/script/network" "$TMP/t"
: > "$sysdir/script/network/hotspot_cleanup.sh"
pk_stubs() {
    build_infoPanel_and_log() { echo "$1|$2" >> "$TMP/panels"; }
    log() { :; }
    pkill() { :; }
    killall() { :; }
    restore_ftp() { :; }
    disable_flag() { :; }
    sync() { :; }
    sleep() { :; }
}
# A. host cleanup: a played session whose save did not go back keeps it
eval "$(extract_fn "$SRV" cleanup | sed "s#/tmp/#$TMP/t/#g; s#/mnt/SDCARD/RetroArch/#$TMP/ra/#g")"
host_cleanup() { # session_ran returned
    printf 'client save' > "$TMP/client_client.srm"
    ( pk_stubs; save_new_path=$TMP/client_client.srm CurDate=20261120 session_ran=$1 client_save_returned=$2 cleanup ) > /dev/null 2>&1
}
host_cleanup 1 ""
check "played, not returned: kept with a date" test -f "$TMP/client_client.srm_20261120" -a ! -f "$TMP/client_client.srm"
rm -f "$TMP"/client_client.srm*
host_cleanup 1 1
check "played and returned: removed" test ! -e "$TMP/client_client.srm" -a ! -e "$TMP/client_client.srm_20261120"
host_cleanup "" ""
check "never played: removed" test ! -e "$TMP/client_client.srm" -a ! -e "$TMP/client_client.srm_20261120"
mkdir -p "$TMP/ra"; : > "$TMP/ra/retroarch.cookie"; : > "$TMP/ra/retroarch.cookie.client"; : > "$TMP/ra/retroarch.cookie_old"
host_cleanup "" ""
check "host cleanup removes the cookies" test -z "$(ls "$TMP/ra")"
check "lets_go marks the session after RetroArch" sh -c 'sed -n "/^lets_go() {/,/^}/p" "$1" | grep -A1 "^	start_retroarch$" | grep -q "session_ran=1"' _ "$SRV"
unset -f cleanup host_cleanup
for w in "$SRV:client_wait_for_save_return" "$CLI:wait_for_save_return"; do
    check "${w##*:}: waits 5 minutes" sh -c 'sed -n "/^$2() {/,/^}/p" "$1" | grep -q "counter -ge 300"' _ "${w%%:*}" "${w##*:}"
done

# B. host sync_file: the client's cookie never moves the host's own
if command -v bash > /dev/null; then
    cat > "$TMP/sf.sh" << 'SF'
. "$TMP/fns.sh"
build_infoPanel_and_log() { echo "$1|$2" >> "$TMP/panels"; }
log() { :; }; sleep() { :; }; url_encode() { echo "$*"; }
cleanup() { echo CLEANUP >> "$TMP/panels"; exit 0; }
notify_peer() { :; }
curl() {
    case "$1" in
    -I) [ -n "$REMOTE" ] && printf 'Content-Length: %s\n' "$(printf %s "$REMOTE" | wc -c)" ;;
    -o) [ -n "$REMOTE" ] && printf %s "$REMOTE" > "$2" ;;
    esac
}
client_ip=192.168.100.101
sync_file "Cookie" "$TMP/ra/retroarch.cookie" 0 0 -f -m
SF
    { extract_fn "$SRV" sync_file; extract_fn "$SRV" checksum_func; extract_fn "$SRV" checksize_func; } > "$TMP/fns.sh"
    rm -rf "$TMP/ra" "$TMP/panels"; mkdir -p "$TMP/ra"; printf 'host cookie' > "$TMP/ra/retroarch.cookie"
    TMP=$TMP REMOTE="client cookie" bash "$TMP/sf.sh" > /dev/null 2>&1
    check "the host's cookie stays" test "$(cat "$TMP/ra/retroarch.cookie")" = "host cookie"
    check "the client's is .client" test "$(cat "$TMP/ra/retroarch.cookie.client" 2> /dev/null)" = "client cookie"
    check "no _old" test ! -e "$TMP/ra/retroarch.cookie_old"
    # The client's FTP does not answer; a cookie of an earlier session is there
    rm -f "$TMP/panels"; printf 'old partner' > "$TMP/ra/retroarch.cookie.client"
    TMP=$TMP REMOTE="" bash "$TMP/sf.sh" > /dev/null 2>&1
    check "nothing fetched: no 'synced'" sh -c '! grep -q "Cookie synced" "$1"' _ "$TMP/panels"
    check "nothing fetched: the session stops" grep -q CLEANUP "$TMP/panels"
    check "the old cookie is not used" test ! -e "$TMP/ra/retroarch.cookie.client"
    check "a different ROM of the client is the one cloned" sh -c 'sed -n "/^sync_file() {/,/^}/p" "$1" | grep -A1 "^				rom=\$file_path$" | grep -q "client_rom=\$file_path"' _ "$SRV"
else
    skip "Pokemon host sync_file tests (bash not installed)"
fi

# C. client: the wait starts at 0, whatever hotspot_join.sh left in counter
eval "$(extract_fn "$CLI" wait_for_save_return | sed "s#/tmp/#$TMP/t/#g")"
rm -f "$TMP/panels"
(
    pk_stubs
    notify_peer() { :; }
    cleanup() { echo CLEANUP >> "$TMP/panels"; exit 0; }
    n=0
    sleep() { n=$((n + 1)); [ $n -eq 40 ] && touch "$TMP/t/ready_to_send"; }
    counter=25 save_file_matched=$TMP/s.srm SaveFromGambatte=0
    wait_for_save_return
) > /dev/null 2>&1
check "client: 40 s later the host is still waited for" sh -c '! grep -q "CLEANUP\|didn.t ready up" "$1"' _ "$TMP/panels"

# C2. client: only this session's save, and only once it is all here
eval "$(extract_fn "$CLI" wait_for_whole_file)"
srm_back() { # what the host does at each second -> the save on the card after
    mkdir -p "$TMP/t" "$TMP/card"
    printf 'before the trade' > "$TMP/card/s.srm"
    : > "$TMP/t/ready_to_send"
    rm -f "$TMP/panels"
    (
        pk_stubs
        notify_peer() { :; }
        cleanup() { exit 0; }
        mv() { :; }
        n=0
        sleep() { n=$((n + 1)); host_step $n; }
        save_file_matched=$TMP/card/s.srm SaveFromGambatte=0
        wait_for_save_return
    ) > /dev/null 2>&1
    rm -f "$TMP/t/ready_to_send"
    cat "$TMP/card/s.srm"
}
host_step() { case $1 in 5) printf half > "$TMP/t/s.srm_rcvd" ;; 6) printf 'half and the rest' > "$TMP/t/s.srm_rcvd" ;; esac; }
check "client: the save is taken once whole" test "$(srm_back)" = "half and the rest"
check "client: said merged" grep -q "merged successfully" "$TMP/panels"
printf 'an earlier session' > "$TMP/t/s.srm_rcvd"
host_step() { :; }
check "client: nothing came back: the save on the card stays" test "$(srm_back)" = "before the trade"
check "client: said failed" grep -q "Failed to merge" "$TMP/panels"
check "client: cleanup removes the received file" sh -c 'sed -n "/^cleanup() {/,/^}/p" "$1" | grep -q "rm -f \"/tmp/.(basename"' _ "$CLI"
unset -f wait_for_save_return wait_for_whole_file srm_back host_step

# D. client: a TGB Dual save replaced by the Gambatte one comes back
S=$TMP/saves
eval "$(extract_fn "$CLI" backup_and_send_save | sed "s#/tmp/#$TMP/t/#g; s#/mnt/SDCARD/Saves/CurrentProfile/saves#$S#g")"
eval "$(extract_fn "$CLI" cleanup | sed "s#/tmp/#$TMP/t/#g; s#/mnt/SDCARD/RetroArch/#$TMP/ra/#g")"
mkdir -p "$S/Gambatte" "$S/TGB Dual"
printf 'gambatte' > "$S/Gambatte/Blue.srm"; printf 'tgb dual 40 hours' > "$S/TGB Dual/Blue.srm"
(
    pk_stubs
    check_stop() { :; }; confirm_join_panel() { :; }; curl() { :; }; url_encode() { echo "$*"; }; is_running() { false; }
    client_rom_filename_NoExt=Blue CurDate=20261120
    backup_and_send_save
    [ "$(cat "$S/TGB Dual/Blue.srm")" = gambatte ] && echo used > "$TMP/during"
    cleanup
) > /dev/null 2>&1
check "client: Gambatte save used for the session" test -f "$TMP/during"
check "client: the TGB Dual save is back" test "$(cat "$S/TGB Dual/Blue.srm")" = "tgb dual 40 hours"
check "client: no dated copy left" test ! -e "$S/TGB Dual/Blue.srm_20261120"
unset -f backup_and_send_save cleanup

# E. host: the client's cookie names the game it downloads; only a game under Roms
eval "$(extract_fn "$SRV" rom_under_roms)"
eval "$(extract_fn "$SRV" client_rom_ok)"
eval "$(extract_fn "$SRV" client_read_cookie | sed "s#/mnt/SDCARD/RetroArch/retroarch.cookie.client#$TMP/pk.cookie#")"
pk_read() { # rom line -> client_rom, or STOP
    printf '[core]: /x_libretro.so\n[rom]: %s\n' "$1" > "$TMP/pk.cookie"
    (
        pk_stubs
        url_encode() { echo "$*"; }
        notify_stop() { echo STOP; exit 0; }
        client_read_cookie
        echo "$client_rom"
    ) 2> /dev/null
}
check "host: a game under Roms" test "$(pk_read "/mnt/SDCARD/Roms/GB/Pokemon Red.gb")" = "/mnt/SDCARD/Roms/GB/Pokemon Red.gb"
check "host: Emu/<console>/../../Roms is the game under Roms" test "$(pk_read "/mnt/SDCARD/Emu/GB/../../Roms/GB/Pokemon Red.gb")" = "/mnt/SDCARD/Roms/GB/Pokemon Red.gb"
for r in /mnt/SDCARD/.tmp_update/runtime.sh "/mnt/SDCARD/Roms/../.tmp_update/runtime.sh" "/mnt/SDCARD/Roms/GB/.." "/mnt/SDCARD/Emu/GB/../../Roms/../.tmp_update/x" "/mnt/SDCARD/Emu/GB/../../../.tmp_update/x" /mnt/SDCARD/Roms/a.gb; do
    check "host: refused: $r" test "$(pk_read "$r")" = STOP
done
unset -f rom_under_roms client_rom_ok client_read_cookie pk_read pk_stubs
end

# ---- Pokemon trade (GBA) host: the auto state is put away only after a session ----

begin pokemon_gba_host_autostate
GBA="$ROOT/static/build/.tmp_update/script/netplay/easy-netplay_server_pokemon_GBA.sh"
ST=$TMP/states/gpSP
mkdir -p "$ST" "$TMP/sd/script/network"
: > "$TMP/sd/script/network/hotspot_create.sh"; : > "$TMP/sd/script/network/hotspot_cleanup.sh"
eval "$(extract_fn "$GBA" cleanup | sed "s#/tmp/#$TMP/#g; s#/mnt/SDCARD/Saves/CurrentProfile/states/gpSP#$ST#g")"
eval "$(extract_fn "$GBA" lets_go | sed "s#/mnt/SDCARD/Saves/CurrentProfile/states/gpSP#$ST#g")"
gba_run() { # retroarch_runs
    : > "$ST/Emerald.state.auto"
    (
        sysdir=$TMP/sd host_rom=/x/Emerald.gba host_rom_filename_NoExt=Emerald CurDate=20261120
        build_infoPanel_and_log() { :; }; log() { :; }; pkill() { :; }; restore_ftp() { :; }; disable_flag() { :; }; sync() { :; }
        pressMenu2Kill() { :; }; start_ftp() { :; }; ready_up() { :; }; stripped_game_names() { :; }
        wait_for_client() { [ "$1" = ok ] || cleanup; }
        confirm_join_panel() { :; }
        start_retroarch() { :; }
        if [ "$1" = 1 ]; then wait_for_client() { :; }; fi
        lets_go
    ) > /dev/null 2>&1
}
gba_run 0
check "nobody joined: the auto state stays" test -f "$ST/Emerald.state.auto"
rm -f "$ST"/*
gba_run 1
check "after a session: put away with a date" test -f "$ST/Emerald.state.auto_20261120" -a ! -f "$ST/Emerald.state.auto"
unset -f cleanup lets_go gba_run
# The joining console: its own auto state was loaded over the traded save
GBC="$ROOT/static/build/.tmp_update/script/netplay/easy-netplay_client_pokemon_GBA.sh"
eval "$(extract_fn "$GBC" lets_go | sed "s#/mnt/SDCARD/Saves/CurrentProfile/states/gpSP#$ST#g")"
: > "$TMP/sd/script/network/hotspot_join.sh"
gbc_run() { # host_ready
    rm -f "$ST"/*; : > "$ST/Emerald (U) [!].state.auto"
    (
        sysdir=$TMP/sd client_rom=/x/y.gba client_rom_filename_NoExt="Emerald (U) [!]"
        eval "$(grep '^CurDate=' "$GBC")"
        build_infoPanel_and_log() { :; }; pkill() { :; }; pressMenu2Kill() { :; }; start_ftp() { :; }
        stripped_game_names() { :; }; confirm_join_panel() { :; }; start_retroarch() { :; }
        cleanup() { exit; }
        if [ "$1" = 1 ]; then wait_for_host() { :; }; else wait_for_host() { cleanup; }; fi
        lets_go
    ) > /dev/null 2>&1
}
gbc_run 0
check "joining, the host never ready: the auto state stays" test -f "$ST/Emerald (U) [!].state.auto"
gbc_run 1
check "joining, after a session: put away with a date" test "$(ls "$ST" | grep -c '^Emerald (U) \[!\]\.state\.auto_20[0-9_]*$')$(ls "$ST" | wc -l | tr -d ' ')" = 11
unset -f lets_go gbc_run
# The launcher keeps gpSP for a game with a gpSP save and no gpSP state
GL="$ROOT/static/packages/Emu/Nintendo - GBA (gpSP)/Emu/GBA/launch.sh"
gl_core() { # files...
    rm -rf "$TMP/g"; mkdir -p "$TMP/g/saves/gpSP" "$TMP/g/states/mGBA" "$TMP/g/states/gpSP" "$TMP/g/cfg"
    for f in "$@"; do : > "$TMP/g/$f"; done
    (
        save_dir=$TMP/g/saves state_dir=$TMP/g/states romname=Emerald
        config_dir=$TMP/g/none/.game_config auto_core_marker=$TMP/g/none/.game_config/marker
        gpsp_state="$state_dir/gpSP/$romname.state.auto" mgba_state="$state_dir/mGBA/$romname.state.auto"
        eval "$(sed -n '/^default_core=gpsp/,/^fi$/p' "$GL")"
        echo "$default_core"
        eval "$(sed -n '/^default_core=gpsp/,/^fi$/p' "$GL")"
        echo "$default_core" > "$TMP/g/second"
    )
}
check "mGBA state only: mGBA" test "$(gl_core states/mGBA/Emerald.state.auto)" = mgba
# the marker's folder did not exist yet: never marked, never back to gpSP
check "only once: then gpSP (Restore default core)" test "$(cat "$TMP/g/second")" = gpsp
check "mGBA state and a gpSP save: gpSP" test "$(gl_core states/mGBA/Emerald.state.auto saves/gpSP/Emerald.srm)" = gpsp
unset -f gl_core
end

# ---- runtime.sh launch_game: a ROM with $ in its name ----
# cmd_to_run.sh gets its $ escaped (\$) so the shell does not expand them.
# Resumed at boot, the escaped command came back: the path then had a
# backslash the file name does not have ("File not found"), and the $ was
# escaped a second time (stability review; v5-alpha 9806c469).
begin launch_game_dollar_escaped_once
lg_dollar=$(sed -n '/^launch_game() {/,/^}/p' "$RUNTIME" | sed -n '/# Handle dollar sign/,/^        fi$/p')
lg_unescape=$(sed -n '/^launch_game() {/,/^}/p' "$RUNTIME" | grep -A2 'An earlier launch escaped the \$' | grep "case \"\$rompath\"")
sysdir=$TMP
rompath='/mnt/SDCARD/Roms/GBA/Ca$h Game.gba'
printf '%s\n' 'LD_PRELOAD=x ./retroarch -v -L "core" "/mnt/SDCARD/Roms/GBA/Ca$h Game.gba"' > "$TMP/cmd_to_run.sh"
eval "$lg_dollar"
check "first launch: the \$ escaped" test "$(cat "$TMP/cmd_to_run.sh")" = 'LD_PRELOAD=x ./retroarch -v -L "core" "/mnt/SDCARD/Roms/GBA/Ca\$h Game.gba"'
# resumed at boot: the path read back from the escaped command
rompath='/mnt/SDCARD/Roms/GBA/Ca\$h Game.gba'
eval "$lg_unescape"
check "resumed: the path is the file's" test "$rompath" = '/mnt/SDCARD/Roms/GBA/Ca$h Game.gba'
eval "$lg_dollar"
check "resumed: escaped once, not twice" test "$(cat "$TMP/cmd_to_run.sh")" = 'LD_PRELOAD=x ./retroarch -v -L "core" "/mnt/SDCARD/Roms/GBA/Ca\$h Game.gba"'
check "and the shell runs it with the real name" test "$(sh -c "printf '%s' \"/mnt/SDCARD/Roms/GBA/Ca\\\$h Game.gba\"")" = '/mnt/SDCARD/Roms/GBA/Ca$h Game.gba'
unset lg_dollar lg_unescape
end

# ---- runtime.sh create_swap: an incomplete swap file is made again ----
# It was made only when missing: a first creation cut short (power lost
# during the 128 MB dd) left a file swapon refused on every boot, and on
# a nearly full card the dd filled it to the last cluster (stability
# review; v5-alpha 9806c469).
begin create_swap_rebuilds_an_incomplete_file
eval "$(extract_fn "$RUNTIME" create_swap | sed "s|/mnt/SDCARD/cachefile|$TMP/cachefile|g")"
log() { :; }
swapon() { :; }
cs_made=0
dd() { # writing: a file with "Z" (whole) or "z" (cut short); reading: the signature
    case "$*" in
        *of=*)
            cs_made=$((cs_made + 1))
            for a; do case "$a" in of=*) cs_out=${a#of=} ;; esac; done
            if [ -n "$CS_FULL" ]; then printf z > "$cs_out"; return 1; fi
            printf Z > "$cs_out"
            ;;
        *skip=4086*)
            for a; do case "$a" in if=*) cs_in=${a#if=} ;; esac; done
            grep -q SIG "$cs_in" 2> /dev/null && printf SWAPSPACE2
            ;;
    esac
}
mkswap() { printf SIG >> "$1"; }
CS_FREE=500000
df() { printf 'Filesystem 1K-blocks Used Available Use%% Mounted on\n/dev/mmcblk0p1 1000000 1 %s 1%% /mnt/SDCARD\n' "$CS_FREE"; }
stat() { grep -q Z "$3" 2> /dev/null && echo 134217728 || echo 4096; }
printf z > "$TMP/cachefile" # cut short at its first creation
create_swap
wait
check "a file cut short: made again" test "$cs_made" = 1
check "complete now" test "$(cat "$TMP/cachefile")" = ZSIG
cs_made=0
create_swap
wait
check "a complete one: left alone" test "$cs_made" = 0
rm -f "$TMP/cachefile"
CS_FULL=1
create_swap
wait
check "dd failing (card full): no partial file kept" test ! -e "$TMP/cachefile" -a ! -e "$TMP/cachefile.tmp"
unset CS_FULL
cs_made=0 CS_FREE=100000
create_swap
wait
check "less than 128 MB free: nothing written, at any boot" test "$cs_made" = 0
CS_FREE="?"
create_swap
wait
check "free space not known: tried as before" test "$cs_made" = 1
unset cs_made cs_out cs_in CS_FREE
unset -f create_swap log swapon dd mkswap stat df
end

# ---- runtime.sh: check_hide_recents (the list moved between its two files) ----
begin hide_recents_replaces_the_list_in_one_step
eval "$(extract_fn "$RUNTIME" check_hide_recents)"
check "the merged list is written next to the lists, on the card" sh -c "sed -n 's/^recentlist_temp=//p' '$RUNTIME' | grep -q '^/mnt/SDCARD/Roms/recentlist-temp.json$'"
# The game menu (every time it opens) and Random Game rewrite it the same way
# (v5-alpha c3b51baf)
for f in "$ROOT/static/build/.tmp_update/script/game_list_options.sh" "$ROOT/static/packages/App/Random Game/App/RandomGamePicker/random.sh"; do
    check "${f##*/} too" sh -c "sed -n 's/^recentlist_temp=//p' \"\$1\" | grep -q '^/mnt/SDCARD/Roms/recentlist-temp.json$'" _ "$f"
done
sysdir="$TMP/sys"; mkdir -p "$sysdir/config" "$TMP/Roms"
recentlist="$TMP/Roms/recentlist.json"; recentlist_hidden="$TMP/Roms/recentlist-hidden.json"; recentlist_temp="$TMP/Roms/recentlist-temp.json"
syncs=0
sync() { # what is on the card at the first flush
    syncs=$((syncs + 1))
    [ $syncs -eq 1 ] && at_first_sync="$(cat "$recentlist_temp" 2> /dev/null | tr '\n' ' ')|$(cat "$recentlist_hidden" 2> /dev/null | tr '\n' ' ')"
    return 0
}
printf 'new\n' > "$recentlist"; printf 'old\n' > "$recentlist_hidden"
check_hide_recents # Recents hidden: the list moves to the hidden file
check "hidden: merged, newest first" test "$(tr '\n' ' ' < "$recentlist_hidden")" = "new old "
check "the visible list is gone" test ! -e "$recentlist"
check "flushed before the rename: the whole new list aside, the old one still in place" test "$at_first_sync" = "new old |old "
check "nothing left aside" test ! -e "$recentlist_temp"
: > "$sysdir/config/.showRecents"
syncs=0
check_hide_recents # Recents shown: it comes back
check "shown: the list is back" test "$(tr '\n' ' ' < "$recentlist")" = "new old "
check "and the hidden one is gone" test ! -e "$recentlist_hidden"
unset -f sync check_hide_recents
end

# ---- runtime.sh: startup/ and checkoff/ scripts ----
begin run_scripts_in_runs_names_with_spaces
eval "$(extract_fn "$RUNTIME" run_scripts_in)"
mkdir -p "$TMP/startup/my scripts"
printf 'echo plain >> "%s/ran"\n' "$TMP" > "$TMP/startup/plain.sh"
printf 'echo spaced >> "%s/ran"\n' "$TMP" > "$TMP/startup/my scripts/second one.sh"
printf 'cat > /dev/null\necho reader >> "%s/ran"\n' "$TMP" > "$TMP/startup/reader.sh"
printf 'echo no >> "%s/ran"\n' "$TMP" > "$TMP/startup/notes.txt"
run_scripts_in "$TMP/startup" < /dev/null
check "a plain script runs" grep -q '^plain$' "$TMP/ran"
check "one with spaces in its name and folder runs" grep -q '^spaced$' "$TMP/ran"
check "a script reading its input does not stop the others" test "$(sort "$TMP/ran" | tr '\n' ' ')" = "plain reader spaced "
run_scripts_in "$TMP/none"
check "a missing folder: nothing run, no error" test "$(wc -l < "$TMP/ran")" -eq 3
unset -f run_scripts_in
end

# ---- runtime.sh: temporary copies of settings saves, removed at boot ----
begin clean_temp_saves_looks_in_config_folders
eval "$(extract_fn "$RUNTIME" clean_temp_saves)"
C="$TMP/.tmp_update/config"
mkdir -p "$C/battery" "$C/startup" "$C/filebrowser/theme/img"
: > "$TMP/system.json"; : > "$TMP/system.json.tmp.123.0"
: > "$C/keymap.json"; : > "$C/keymap.json.tmp.45.1"
: > "$C/battery/warnAt"; : > "$C/battery/warnAt.tmp.45.2"
: > "$C/startup/tab.tmp.9.0"
: > "$C/filebrowser/theme/img/logo.tmp.png"
clean_temp_saves "$TMP"
check "system.json's is removed" test ! -e "$TMP/system.json.tmp.123.0"
check "config's is removed" test ! -e "$C/keymap.json.tmp.45.1"
check "those in config's folders too" sh -c "! ls '$C'/battery/*.tmp.* '$C'/startup/*.tmp.* 2> /dev/null | grep -q ."
check "the settings stay" test -e "$TMP/system.json" -a -e "$C/keymap.json" -a -e "$C/battery/warnAt"
check "deeper files are left alone" test -e "$C/filebrowser/theme/img/logo.tmp.png"
unset -f clean_temp_saves
end

# ---- reset_list.sh (after importing Ports or ScummVM games) ----
begin reset_list_makes_no_missing_file
RESET_LIST="$ROOT/static/build/.tmp_update/script/reset_list.sh"
mkdir -p "$TMP/appconfigs" "$TMP/tmp" "$TMP/Roms/PORTS"
sed -e "s|/tmp/state.json|$TMP/tmp/state.json|g" -e "s|/appconfigs/|$TMP/appconfigs/|g" "$RESET_LIST" > "$TMP/reset_list.sh"
: > "$TMP/Roms/PORTS/PORTS_cache6.db"
sh "$TMP/reset_list.sh" "$TMP/Roms/PORTS" 2> /dev/null
check "no romwinidx.json: none made" test ! -e "$TMP/appconfigs/romwinidx.json"
check "no state.json: none made" test ! -e "$TMP/tmp/state.json"
check "the list cache is still removed" test ! -e "$TMP/Roms/PORTS/PORTS_cache6.db"
printf '{\n\t"list":\t[{\n\t\t\t"title":\t1,\n\t\t\t"type":\t1,\n\t\t\t"currpos":\t7,\n\t\t\t"pagestart":\t4,\n\t\t\t"pageend":\t9\n\t\t}]\n}\n' > "$TMP/tmp/state.json"
printf '{\n\t"other":\t1\n}\n' > "$TMP/appconfigs/romwinidx.json"
sh "$TMP/reset_list.sh" "$TMP/Roms/PORTS" 2> /dev/null
check "an existing state.json is still reset" grep -q '"currpos":	0,' "$TMP/tmp/state.json"
check "an existing romwinidx.json is kept" grep -q '"other":	1' "$TMP/appconfigs/romwinidx.json"
# Open MainUI writes romwinidx.json on one line: the import of Ports emptied
# it, and every console lost its place in its list. Only the Ports entry goes.
if command -v jq > /dev/null; then
    P=/mnt/SDCARD/Emu/PORTS/../../Roms/PORTS/Shortcuts
    printf '{"list":[{"rompath":"/mnt/SDCARD/Emu/GBA/../../Roms/GBA","currpos":12,"pagestart":10,"pageend":15},{"rompath":"%s","currpos":3,"pagestart":0,"pageend":5},{"rompath":"/mnt/SDCARD/Emu/SFC/../../Roms/SFC","currpos":4,"pagestart":0,"pageend":5}]}\n' "$P" > "$TMP/appconfigs/romwinidx.json"
    RESET_LIST_JQ=jq sh "$TMP/reset_list.sh" "$P" 2> /dev/null
    check "one line: the other consoles keep their place" sh -c 'jq -e ".list | length == 2" "$1" > /dev/null && jq -e ".list[0].currpos == 12 and .list[1].rompath == \"/mnt/SDCARD/Emu/SFC/../../Roms/SFC\"" "$1" > /dev/null' _ "$TMP/appconfigs/romwinidx.json"
    check "the Ports entry is gone" sh -c '! grep -q PORTS "$1"' _ "$TMP/appconfigs/romwinidx.json"
    check "no temp file left" test ! -e "$TMP/appconfigs/romwinidx.json.tmp"
    printf '{"list":[{"rompath":"/mnt/SDCARD/Roms/X' > "$TMP/appconfigs/romwinidx.json"
    RESET_LIST_JQ=jq sh "$TMP/reset_list.sh" "$P" 2> /dev/null
    check "a file jq cannot read is left as it is" test "$(cat "$TMP/appconfigs/romwinidx.json")" = '{"list":[{"rompath":"/mnt/SDCARD/Roms/X'
    check "the device's jq by default" grep -q 'RESET_LIST_JQ:-/mnt/SDCARD/.tmp_update/bin/jq' "$RESET_LIST"
else
    skip "jq not installed"
fi
end

# The console stayed on the MIYOO logo for minutes once and every log was
# in /tmp, lost when it was turned off: runtime.sh now writes each boot
# step to logs/boot_trace.txt, the boot before kept with its number.
begin boot_trace_keeps_the_steps
eval "$(extract_fn "$RUNTIME" boot_trace_start)"
eval "$(extract_fn "$RUNTIME" boot_trace)"
L="$TMP/logs"
boot_trace_start "$L"
boot_trace "model 354"
check "first boot numbered 1" sh -c 'head -1 "$1" | grep -q "^boot 1$"' _ "$L/boot_trace.txt"
check "the steps with the uptime" sh -c 'grep -q "^[0-9][0-9]*\.[0-9]* runtime.sh started$" "$1" && grep -q "^[0-9][0-9]*\.[0-9]* model 354$" "$1"' _ "$L/boot_trace.txt"
boot_trace_file=""
boot_trace "after the boot screen"
check "nothing written once stopped" sh -c '! grep -q "after the boot screen" "$1"' _ "$L/boot_trace.txt"
boot_trace_start "$L"
check "the boot before kept" sh -c 'head -1 "$1" | grep -q "^boot 1$" && grep -q "model 354" "$1"' _ "$L/boot_trace.prev.txt"
check "this boot numbered 2" sh -c 'head -1 "$1" | grep -q "^boot 2$"' _ "$L/boot_trace.txt"
echo "x" > "$L/boot_count"
boot_trace_start "$L"
check "a damaged counter starts again" sh -c 'head -1 "$1" | grep -q "^boot 1$"' _ "$L/boot_trace.txt"
main_body=$(sed -n '/^main() {/,/^}/p' "$RUNTIME")
check "main starts the trace first" sh -c 'printf "%s\n" "$1" | sed -n 2p | grep -q "boot_trace_start \"\$sysdir/logs\""' _ "$main_body"
check "the trace ends after the boot screen" sh -c 'printf "%s\n" "$1" | grep -A3 "^ *bootScreen \"Boot\"$" | grep -q "^    boot_trace_file=\"\""' _ "$main_body"
check "clear_logs leaves the trace" sh -c '! sed -n "/^clear_logs() {/,/^}/p" "$1" | grep -q "boot_trace"' _ "$RUNTIME"
unset -f boot_trace_start boot_trace; unset boot_trace_file main_body
end

# SSH found off after a reboot (17/12/2026): the reboot cleared the network
# log of the boot that failed. clear_logs keeps it as update_networking.prev.log.
begin clear_logs_keeps_the_previous_network_log
eval "$(extract_fn "$RUNTIME" clear_logs)"
sysdir=$TMP
mkdir -p "$TMP/logs"
echo "SSH: old boot" > "$TMP/logs/update_networking.log"
echo "old runtime" > "$TMP/logs/runtime.log"
(clear_logs)
check "the old network log kept" grep -q "SSH: old boot" "$TMP/logs/update_networking.prev.log"
check "no network log for the new boot yet" test ! -e "$TMP/logs/update_networking.log"
check "other logs still cleared" test ! -e "$TMP/logs/runtime.log"
echo "SSH: newer boot" > "$TMP/logs/update_networking.log"
(clear_logs)
check "replaced by the next boot" grep -q "SSH: newer boot" "$TMP/logs/update_networking.prev.log"
(clear_logs)
check "a boot without a network log keeps the last one" grep -q "SSH: newer boot" "$TMP/logs/update_networking.prev.log"
unset -f clear_logs
end

# Resuming a game from the GameSwitcher rewrote cmd_to_run.sh in place: on
# a quick switch the shell is still running the old one and could read the
# new one on from the middle (stability review; v5-alpha ba86c834).
begin resume_writes_cmd_to_run_in_one_step
ST="$ROOT/src/common/system/state.h"
rg_body=$(sed -n '/^void resumeGame(int index)/,/^}/p' "$ST")
check "resumeGame found" test -n "$rg_body"
check "cmd_to_run.sh written through a rename" sh -c 'printf "%s\n" "$1" | grep -q "if (!file_atomic_write(CMD_TO_RUN_PATH, LaunchCommand, strlen(LaunchCommand))) {"' _ "$rg_body"
check "rewritten in place only if that fails" sh -c 'printf "%s\n" "$1" | grep -A1 "file_atomic_write(CMD_TO_RUN_PATH" | grep -q "file_put_sync(fp, CMD_TO_RUN_PATH"' _ "$rg_body"
unset rg_body
end

# After a standby (the GameSwitcher is only stopped) SDL's clock is hours
# ahead, and the frame loop went through every missed frame without
# sleeping (stability review; v5-alpha ba86c834).
begin gameswitcher_time_after_standby
GSC="$ROOT/src/gameSwitcher/gameSwitcher.c"
check "the time owed is capped right after it is added" sh -c 'grep -A6 "appState.acc_ticks += ticks - appState.last_ticks;" "$1" | grep -A1 "if (appState.acc_ticks > 10 \* appState.time_step)" | grep -q "appState.acc_ticks = appState.time_step;"' _ "$GSC"
end

# POWER with the volume or brightness bar on screen: the bar went into the
# screenshot taken before the power-off, and its thread went on drawing on
# the framebuffer while the screen went off for standby (stability review;
# v5-alpha ba86c834).
begin osd_bar_hidden_before_standby_and_shutdown
KM="$ROOT/src/keymon/keymon.c"
ds_body=$(sed -n '/^void deepsleep(void)/,/^}/p' "$KM")
se_body=$(sed -n '/^void suspend_exec(int timeout)/,/^}/p' "$KM")
check "power-off: the bar hidden before the pulse and the screenshot" sh -c 'printf "%s\n" "$1" | grep -A1 "^    osd_hideBar();$" | grep -q "^    short_pulse();$"' _ "$ds_body"
check "standby: the bar hidden first" sh -c 'printf "%s\n" "$1" | grep -v "^ *//" | sed -n 3p | grep -q "^    osd_hideBar();$"' _ "$se_body"
unset ds_body se_body
end

# Open MainUI 1.2.1 sorts Apps by name, or by "order" (Manage apps): the
# tools that sorted them by moving their folders on the card are gone.
begin no_app_sort_tools
check "no Sort apps tool in Tweaks" \
    sh -c '! grep -q "sort_apps\|app_sorter" "$1" "$2" "$3"' _ \
    "$ROOT/src/tweaks/tools_defs.h" "$ROOT/src/tweaks/tools.h" "$ROOT/src/tweaks/menus.h"
check "app_sorter.sh is gone" test ! -e "$ROOT/static/build/.tmp_update/script/app_sorter.sh"
end

# Tweaks › Reset… and "Delete all recordings": after A, "Resetting..." and
# then "Done" were drawn over the confirmation, whose box and buttons showed
# under them (the screen with the confirmation was copied into the saved
# background). The saved background is now put back first.
begin tweaks_reset_messages_over_the_screen_before
RS="$ROOT/src/tweaks/reset.h"
cr_body=$(sed -n '/^bool _confirmAction(/,/^}/p' "$RS")
check "the saved background is taken once, before the question" sh -c 'test "$(printf "%s\n" "$1" | grep -c "SDL_BlitSurface(screen, NULL, background_cache, NULL);")" = 1' _ "$cr_body"
check "after A it is put back before what is being done is said" sh -c 'printf "%s\n" "$1" | grep -B1 "theme_renderDialog(screen, title_str, busy_str, false);" | grep -q "SDL_BlitSurface(background_cache, NULL, screen, NULL);"' _ "$cr_body"
unset cr_body
end

# Mini v4 (752x560): the backgrounds Tweaks saves under a dialog (reset,
# tools, icon packs) were 640x480, so the strips right of 640 and below 480
# were not put back and went darker at each redraw (dialog audit).
begin tweaks_dialog_backgrounds_whole_screen
check "no 640x480 saved background left in Tweaks" sh -c '! grep -n "SDL_CreateRGBSurface(SDL_HWSURFACE, 640, 480" "$1"/reset.h "$1"/tools.h "$1"/icons.h' _ "$ROOT/src/tweaks"
check "the screen's size instead" sh -c 'test "$(cat "$1"/reset.h "$1"/tools.h "$1"/icons.h | grep -c "SDL_CreateRGBSurface(SDL_HWSURFACE, g_display.width, g_display.height, 32, 0, 0, 0, 0);")" = 3' _ "$ROOT/src/tweaks"
end

# infoPanel's plain messages were one line on a whole page with a header
# and a footer; they are now in the dialog box of the other confirmations,
# over the screen that was shown (dialog_mode.h, test_infopanel_dialog.c).
begin infopanel_plain_messages_in_the_dialog
check "the dialog decision used" grep -q "infoPanel_useDialog(title_str, message_str, is_persistent)" "$ROOT/src/infoPanel/infoPanel.c"
check "the shown screen read before init()" sh -c 'grep -n "infoPanel_captureShownPage\|^    init(INIT_ALL);" "$1" | head -2 | tail -1 | grep -q "init(INIT_ALL)"' _ "$ROOT/src/infoPanel/infoPanel.c"
check "drawn as a dialog, with buttons only when waiting" grep -q "int dlg_buttons = infoPanel_dialogButtons(wait_confirm, ok_only);" "$ROOT/src/infoPanel/infoPanel.c"
check "B and A for a question" grep -q "dlg_buttons == INFOPANEL_BUTTONS_B_A);" "$ROOT/src/infoPanel/infoPanel.c"
check "exit codes kept (B/MENU 255, A 0)" grep -q "return canceled ? 255 : EXIT_SUCCESS;" "$ROOT/src/infoPanel/infoPanel.c"
end

# Game core with no core for the format said "Game core (.zip)" and "Not
# available for this game (.zip files)": the format twice and no reason.
begin game_core_not_available_text
check "the new text" grep -qF 'infoPanel --title "Game core" --message "No core to choose for\n.$ext files on this console" --auto' "$ROOT/static/build/.tmp_update/script/game_list_options.sh"
check "the old text gone" sh -c '! grep -q "Not available for this game" "$1"' _ "$ROOT/static/build/.tmp_update/script/game_list_options.sh"
end

# Game core on a format no core takes read the 110 cores again each time
# (4-5 s of black screen): nothing was saved for it. An empty list is.
begin game_core_no_core_list_saved
check "an empty list kept when no core matches" grep -q '\[ -f "\$single_ext_cache_path" \] || : > "\$single_ext_cache_path"' "$ROOT/static/build/.tmp_update/script/game_list_options.sh"
check "after the loop that fills it" sh -c 'grep -A3 "done < \$ext_cache_path" "$1" | grep -q ": > \"\$single_ext_cache_path\""' _ "$ROOT/static/build/.tmp_update/script/game_list_options.sh"
end

# NanoSwitch's hint font is size 1 (its footer picture has the words):
# text that must be read in it was gone. Below 12 it is used at 20
# (readable_hint.h, test_readable_hint.c, resource_getReadableHintFont).
begin hint_text_readable_with_hidden_hints
DIALOG_H="$ROOT/src/common/theme/render/dialog.h"
RES_H="$ROOT/src/common/theme/resources.h"
if cc -std=c99 -w -o "$TMP/test_readable_hint" "$ROOT/test/test_readable_hint.c" 2> /dev/null; then
    check "test_readable_hint passes" sh -c '"$1" > /dev/null' _ "$TMP/test_readable_hint"
else
    check "test_readable_hint builds (readable_hint.h)" false
fi
fn=$(sed -n '/^TTF_Font \*resource_getReadableHintFont(void)/,/^}/p' "$RES_H")
check "the getter sized by hint_readableSize" sh -c 'printf "%s\n" "$1" | grep -q "hint_readableSize(theme()->hint.size)"' _ "$fn"
fn=$(sed -n '/^static SDL_Surface \*_dialog_label(const char \*text, SDL_Color color)/,/^}/p' "$DIALOG_H")
check "dialog buttons: the readable hint font" sh -c 'printf "%s\n" "$1" | grep -q "resource_getReadableHintFont()"' _ "$fn"
fn=$(sed -n '/^static void drawVideoDurationOnCard(const char \*source, int right_x,/,/^}/p' "$ROOT/src/kidsMode/videoui.c")
check "Kids Mode video lengths: the readable hint font" sh -c 'printf "%s\n" "$1" | grep -q "resource_getReadableHintFont()"' _ "$fn"
check "GameSwitcher hardcore note: the readable hint font" grep -q 'note = TTF_RenderUTF8_Blended(resource_getReadableHintFont(), note_text,' "$ROOT/src/gameSwitcher/gs_render.h"
check "GameSwitcher hardcore note: smaller when wider than the screen" grep -q 'if (note != NULL && note->w > g_display.width - (int)(32.0 \* g_scale)) {' "$ROOT/src/gameSwitcher/gs_render.h"
end

# Themes hide their key icons (transparent; Analogue and M: 640 px wide,
# which left the dialogs with no buttons at all) or draw them low in a bigger
# square: the buttons use the icon's visible part, or a drawn key
# (icon_box.h, test_icon_box.c).
begin dialog_keys_with_any_theme_icon
DIALOG_H="$ROOT/src/common/theme/render/dialog.h"
if cc -std=c99 -w -o "$TMP/test_icon_box" "$ROOT/test/test_icon_box.c" 2> /dev/null; then
    check "test_icon_box passes" sh -c '"$1" > /dev/null' _ "$TMP/test_icon_box"
else
    check "test_icon_box builds (icon_box.h)" false
fi
check "buttons whatever the icons' size" grep -q '^    bool buttons = show_hint;$' "$DIALOG_H"
fn=$(sed -n '/^static void _dialog_button(SDL_Surface \*screen, SDL_Rect r, SDL_Surface \*button,/,/^}/p' "$DIALOG_H")
check "the icon's visible part, when it fits" sh -c 'printf "%s\n" "$1" | grep -q "icon_fitsButton(b, r.w / 3"' _ "$fn"
check "otherwise a drawn key" sh -c 'printf "%s\n" "$1" | grep -q "_dialog_drawKey(screen, key, x, cy, key_d)"' _ "$fn"
check "B and A named (swapped with Swap A/B in menus)" grep -q '_dialog_label_cancel, true, swapab_letter(SW_BTN_B));' "$DIALOG_H"
end

# RetroRama's selection picture is a marker with a see-through middle: the
# selected row's text was white (made for the fallback accent) on the
# list's beige. It takes the list's colour then (selection_text.h).
begin selection_text_on_a_see_through_selection
UNI_H="$ROOT/src/common/theme/render/unified.h"
LIST_H="$ROOT/src/common/theme/render/list.h"
if cc -std=c99 -w -o "$TMP/test_selection_text" "$ROOT/test/test_selection_text.c" 2> /dev/null; then
    check "test_selection_text passes" sh -c '"$1" > /dev/null' _ "$TMP/test_selection_text"
else
    check "test_selection_text builds (selection_text.h)" false
fi
fn=$(sed -n '/^static inline SDL_Color ui_onSelection(void)/,/^}/p' "$UNI_H")
check "ui_onSelection decides with selection_textOnList" sh -c 'printf "%s\n" "$1" | grep -q "selection_textOnList(s->w, s->h, count, a)"' _ "$fn"
check "the selected row's name, description and chevron use it" test "$(grep -c 'ui_onSelection()' "$LIST_H")" -ge 3
check "no row text left on ui_onAccent" sh -c '! grep -q "active_pos ? ui_onAccent()" "$1"' _ "$LIST_H"
check "the selected row's icon too" sh -c 'sed -n "/^static inline SDL_Color ui_iconColour(bool selected)/,/^}/p" "$1" | grep -q "return ui_onSelection();"' _ "$UNI_H"
end

# The GameSwitcher's pop menu (START) is drawn on a fixed dark panel: its
# rows took the theme's list colours (dark on dark with NanoSwitch, Analogue
# Blanche, System 9, RetroRama), and its size from bg-pop-menu pictures that
# some themes make full screen (M, RetroRama, GBMini).
begin pop_menu_on_its_dark_panel
POP_H="$ROOT/src/common/theme/render/pop_menu.h"
UNI_H="$ROOT/src/common/theme/render/unified.h"
if cc -std=c99 -w -o "$TMP/test_pop_menu_size" "$ROOT/test/test_pop_menu_size.c" 2> /dev/null; then
    check "test_pop_menu_size passes" sh -c '"$1" > /dev/null' _ "$TMP/test_pop_menu_size"
else
    check "test_pop_menu_size builds (pop_menu_size.h)" false
fi
check "a full screen picture not used for the size" grep -q 'if (bg && !popmenu_pictureSizeUsable(bg->w, bg->h, size, g_scale))' "$POP_H"
check "the rows drawn as on a dark list" line_follows "$POP_H" "ui_setOnDarkPanel(true);" "theme_renderListCustom(screen, list, params);"
check "and back after" line_follows "$POP_H" "theme_renderListCustom(screen, list, params);" "ui_setOnDarkPanel(false);"
check "a dark list on the panel" sh -c 'sed -n "/^static inline bool ui_darkList(void)/,/^}/p" "$1" | grep -q "if (_ui_on_dark_panel)"' _ "$UNI_H"
check "the rows' text colour from ui_listText" grep -q 'const SDL_Color list_color = ui_listText();' "$ROOT/src/common/theme/render/list.h"
end

# Kids Mode drew words on the theme's background or on its own fixed boxes
# in the footer's colours (hint, currentpage), which many themes make the
# background's own: invisible with NanoSwitch, PAC-MIYOO, 3DS mini...
begin kids_mode_colours_with_any_theme
V="$ROOT/src/kidsMode/videoui.c"
check "the footer hint colour only in the footer" test "$(grep -c 'theme()->hint.color' "$V")" -eq 1
check "the carousel timer in the battery's colour" grep -q 'COLOR_WARNING_RED : theme()->batteryPercentage.color;' "$V"
check "accent words through helpAccent" sh -c '! grep -q "accentColor(), g_display.width\|getFontBigValue(), accentColor()" "$1"' _ "$V"
check "the unlock bar through helpAccent" sh -c '! grep -q "fillRect(0, 0, w, 6, accentHex());" "$1"' _ "$V"
check "white on the fixed boxes and the black card" grep -q 'SDL_Color fallback_color = COLOR_WHITE;' "$V"
check "the active PIN digit in the accent's text colour" grep -q 'getFontBigValue(), active ? ui_onAccent() : COLOR_WHITE, 0);' "$V"
end

# Random Game's card wrote the console grey and the game white straight on
# the theme's background: not there on a light theme (NanoSwitch, Analogue
# Blanche, System 9, GBMini).
begin random_game_card_on_any_background
C="$ROOT/src/infoPanel/card.h"
check "the console in ui_secondary" grep -q 'card_text(screen, sub_font, sub, x, y, ui_secondary());' "$C"
check "the name white only on a dark list" grep -q 'ui_darkList() ? (SDL_Color){255, 255, 255} : theme()->list.color);' "$C"
end

# A switch turned on, on the selected row: its track was always white, so
# white on a light selection (Analogue Blanche, NanoSwitch, System 9).
begin switch_on_the_selection_readable
check "the track in ui_onSelection when selected" grep -q 'track = selected ? ui_onSelection() : accent;' "$ROOT/src/common/theme/render/unified.h"
end

# The progress dialog's dots were the theme's picture on the dark panel:
# dark or missing with 7 themes. They are drawn (progress_dot.h).
begin progress_dots_drawn
DIALOG_H="$ROOT/src/common/theme/render/dialog.h"
if cc -std=c99 -w -o "$TMP/test_progress_dot" "$ROOT/test/test_progress_dot.c" 2> /dev/null; then
    check "test_progress_dot passes" sh -c '"$1" > /dev/null' _ "$TMP/test_progress_dot"
else
    check "test_progress_dot builds (progress_dot.h)" false
fi
check "no theme picture for the dots" sh -c '! grep -q "resource_getSurface(PROGRESS_DOT)" "$1"' _ "$DIALOG_H"
# The dots are gone from the dialogs now (Amiga500, busy_dialog_closed_under_the_dots).
end

# In standby, POWER held 5 s kills the app. In Kids Mode the app is kidui:
# killed three times, the launcher took it for a broken interface and
# disarmed Kids Mode, without the PIN (stability review b3).
begin kids_mode_no_kill_from_standby
KM="$ROOT/src/keymon/keymon.c"
check "the 5 s POWER kill only outside Kids Mode" grep -q 'if (!kids && ++repeat_power >= REPEAT_SEC(5)) {' "$KM"
check "no other way to set killexit" test "$(grep -c 'killexit = 1;' "$KM")" = 1
end

# Screenshot as missing cover: Off / Missing only / Keep updated (Rob,
# Reddit). Covers made here carry a PNG text chunk; with Keep updated only
# those follow the latest picture, never scraped or hand-made covers.
begin screenshot_cover_keep_updated
SH="$ROOT/src/common/system/screenshot.h"
GL="$ROOT/src/tweaks/game_lists.h"
check "an existing cover only when ours and kept updated" grep -q 'romscreen_cover_shouldWrite(there,' "$SH"
check "ours: read from the file's head" grep -q 'there && _screenshot_coverIsOurs(cover),' "$SH"
check "the mode from its own flag" grep -q 'config_flag_get(ROMSCREEN_COVER_UPDATE_FLAG)))' "$SH"
check "covers written with the mark" grep -q 'ROMSCREEN_COVER_TEXT);' "$SH"
check "the text chunk set before png_write_info" sh -c 'grep -n "png_set_text(png_ptr, info_ptr, &chunk, 1);\|png_write_info(png_ptr, info_ptr);" "$1" | tail -2 | head -1 | grep -q png_set_text' _ "$SH"
check "Tweaks: three values" grep -q '.value_max = GAMELISTS_COVER_UPDATED,' "$GL"
check "Tweaks: Keep updated sets the second flag" grep -q 'config_flag_set(ROMSCREEN_COVER_UPDATE_FLAG, mode == GAMELISTS_COVER_UPDATED);' "$GL"
end

# PC Tools: Favorites Editor (robcodedev) on the SD card, opened on a PC.
# Shipped as given (version 1.2), in a folder of its own with every file
# of its repository (robcodedev); it must stay offline.
begin pc_tools_favorites_editor
PCT="$ROOT/static/build/PC Tools"
FE="$PCT/Favorites Editor"
check "the editor is there" test -s "$FE/onionos-favorites-editor.html"
check "its GPL-3.0 license next to it" grep -q 'GNU GENERAL PUBLIC LICENSE' "$FE/LICENSE"
check "its README and screenshot, as in its repository" sh -c '[ -s "$1/README.md" ] && [ -s "$1/screendump.png" ]' _ "$FE"
check "nothing else in its folder" test "$(LC_ALL=C ls "$FE" | tr '\n' ' ')" = "LICENSE README.md onionos-favorites-editor.html screendump.png "
check "no copy left in PC Tools itself" sh -c '[ ! -e "$1/Favorites Editor.html" ] && [ ! -e "$1/Favorites Editor LICENSE.txt" ]' _ "$PCT"
check "a README saying how to use it" grep -q 'Favorites Editor/onionos-favorites-editor.html' "$PCT/README.txt"
check "no network: connect-src 'none'" grep -q "connect-src 'none'" "$FE/onionos-favorites-editor.html"
end

# Migration 00038: an update adds the folder but leaves the two files of
# the editor's old place; they go, only when the new folder is there.
begin migration_00038_pc_tools_favorites_editor_folder
MIG="$ROOT/static/build/.tmp_update/script/migration/00038_pc_tools_favorites_editor_folder.sh"
check "only one migration 00038" test "$(ls "$ROOT/static/build/.tmp_update/script/migration/" | grep -c '^00038_')" -eq 1
SD=$TMP/sd
mkdir -p "$SD/PC Tools/Favorites Editor"
echo old > "$SD/PC Tools/Favorites Editor.html"
echo old > "$SD/PC Tools/Favorites Editor LICENSE.txt"
echo mine > "$SD/PC Tools/notes.txt"
SDCARD="$SD" sh "$MIG"
check "without the new folder's editor the old one stays" test -f "$SD/PC Tools/Favorites Editor.html"
echo new > "$SD/PC Tools/Favorites Editor/onionos-favorites-editor.html"
SDCARD="$SD" sh "$MIG"
check "exits 0" test $? -eq 0
check "the old editor and its license go" sh -c '[ ! -e "$1/Favorites Editor.html" ] && [ ! -e "$1/Favorites Editor LICENSE.txt" ]' _ "$SD/PC Tools"
check "the new folder and other files stay" sh -c '[ -f "$1/Favorites Editor/onionos-favorites-editor.html" ] && [ -f "$1/notes.txt" ]' _ "$SD/PC Tools"
rm -rf "$SD"
SDCARD="$SD" sh "$MIG"
check "no PC Tools at all: nothing to do, exits 0" test $? -eq 0
end
begin migration_00039_renamed_apps_new_labels
MIG="$ROOT/static/build/.tmp_update/script/migration/00039_renamed_apps_new_labels.sh"
check "only one migration 00039" test "$(ls "$ROOT/static/build/.tmp_update/script/migration/" | grep -c '^00039_')" -eq 1
SD=$TMP/sd
mkdir -p "$SD/App/BatteryMonitorUI" "$SD/App/240pSuite" "$SD/App/OtaUpdate" "$SD/App/DisplayCal"
printf '{\n\t"label":\t"Battery Monitor",\n\t"launch":\t"launch.sh"\n}\n' > "$SD/App/BatteryMonitorUI/config.json"
printf '{\n"label":"Display Calibration",\n"launch":"launch.sh"\n}\n' > "$SD/App/240pSuite/config.json"
printf '{\n\t"label": "Onion OTA update",\n\t"launch": "launch.sh"\n}\n' > "$SD/App/OtaUpdate/config.json"
printf '{\n"label":"Display Calibration"\n}\n' > "$SD/App/DisplayCal/config.json"
SDCARD="$SD" sh "$MIG"
check "exits 0" test $? -eq 0
check "Battery Monitor gets its new name" grep -q '"label":	"RedOnion Battery Monitor",' "$SD/App/BatteryMonitorUI/config.json"
check "the 240p Test Suite is no longer called Display Calibration" grep -q '"label":"240p Test Suite",' "$SD/App/240pSuite/config.json"
check "Onion's OTA name becomes the new one" grep -q '"label": "RedOnion OTA Update",' "$SD/App/OtaUpdate/config.json"
check "the rest of config.json stays" grep -q '"launch":	"launch.sh"' "$SD/App/BatteryMonitorUI/config.json"
check "Rob's Display Calibration is not touched" grep -q '"label":"Display Calibration"' "$SD/App/DisplayCal/config.json"
check "no temporary file left" test -z "$(find "$SD" -name '*.tmp')"
printf '{\n\t"label": "RedOnion OTA update"\n}\n' > "$SD/App/OtaUpdate/config.json"
printf '{\n"label":"My battery"\n}\n' > "$SD/App/BatteryMonitorUI/config.json"
SDCARD="$SD" sh "$MIG"
check "RedOnion 4.5.1's OTA name becomes the new one" grep -q '"label": "RedOnion OTA Update"' "$SD/App/OtaUpdate/config.json"
check "a name the user chose stays" grep -q '"label":"My battery"' "$SD/App/BatteryMonitorUI/config.json"
# The new file is synced before it replaces config.json (FAT, power cuts):
# a sync stub notes what is on the card when it is called
mkdir -p "$TMP/syncbin"
printf '#!/bin/sh\n[ -s "%s.tmp" ] && grep -q "Display Calibration" "%s" && echo before >> "%s"\n' \
    "$SD/App/240pSuite/config.json" "$SD/App/240pSuite/config.json" "$TMP/synced" > "$TMP/syncbin/sync"
chmod +x "$TMP/syncbin/sync"
printf '{\n"label":"Display Calibration"\n}\n' > "$SD/App/240pSuite/config.json"
PATH="$TMP/syncbin:$PATH" SDCARD="$SD" sh "$MIG"
check "synced while the new file waits and the old one is still in place" grep -q before "$TMP/synced"
check "then renamed" grep -q '"label":"240p Test Suite"' "$SD/App/240pSuite/config.json"
rm -rf "$SD"
SDCARD="$SD" sh "$MIG"
check "apps not installed: nothing to do, exits 0" test $? -eq 0
end


# The description under a row's name in a large list (Tweaks > Icons >
# Edit app icon) was in the theme's grid colour, also on the selection.
begin large_list_description_readable
check "the description's colour as the small list's" grep -q 'i == list->active_pos ? ui_onSelection() : ui_secondary(), offset_x,' "$ROOT/src/common/theme/render/list.h"
check "not in the grid colour" sh -c '! grep -q "item->description, grid_color" "$1"' _ "$ROOT/src/common/theme/render/list.h"
end

# The header's title ended at 540 px whatever the theme's battery: a wider
# battery (a percentage beside the icon) went under it (title_edge.h).
begin header_title_before_the_battery
HEADER_H="$ROOT/src/common/theme/render/header.h"
if cc -std=c99 -w -o "$TMP/test_title_edge" "$ROOT/test/test_title_edge.c" 2> /dev/null; then
    check "test_title_edge passes" sh -c '"$1" > /dev/null' _ "$TMP/test_title_edge"
else
    check "test_title_edge builds (title_edge.h)" false
fi
check "the edge from header_titleRight" grep -q '_header_edge = header_titleRight(' "$HEADER_H"
check "540 only as the fallback" sh -c '[ "$(grep -c "540.0 \\* g_scale" "$1")" = 1 ]' _ "$HEADER_H"
end

# prompt's message in the theme's grid colour: the background's own with
# Onion Boy, Analogue, Analogue Blanche (prompt_colour.h).
# prompt's choices from the command line: one of 256 characters or more
# (a long ROM name) was copied without its end (prompt_args.h).
begin prompt_switches_in_a_list
if cc -std=c99 -w -fsanitize=address -o "$TMP/test_prompt_checks" "$ROOT/test/test_prompt_checks.c" 2> /dev/null ||
    cc -std=c99 -w -o "$TMP/test_prompt_checks" "$ROOT/test/test_prompt_checks.c" 2> /dev/null; then
    check "test_prompt_checks passes" sh -c '"$1" > /dev/null' _ "$TMP/test_prompt_checks"
else
    check "test_prompt_checks builds (prompt_checks.h)" false
fi
check "A on a switch does not answer the prompt" sh -c "grep -A3 'keystate\[SW_BTN_A\] == RELEASED &&\$' '$ROOT/src/prompt/prompt.c' | grep -q 'list_activateItem(&list)'"
check "written only when a button is chosen, not on B or MENU" grep -q 'if (checks_file\[0\] && return_code >= 0 && !menu_exit)' "$ROOT/src/prompt/prompt.c"
end

begin prompt_command_line_args
# with AddressSanitizer where the compiler has it: a choice left without
# its end is read past its buffer, which only shows there
if cc -std=c99 -w -fsanitize=address -o "$TMP/test_prompt_args" "$ROOT/test/test_prompt_args.c" 2> /dev/null ||
    cc -std=c99 -w -o "$TMP/test_prompt_args" "$ROOT/test/test_prompt_args.c" 2> /dev/null; then
    check "test_prompt_args passes" sh -c '"$1" > /dev/null' _ "$TMP/test_prompt_args"
else
    check "test_prompt_args builds (prompt_args.h)" false
fi
check "the choices copied with prompt_argCopy" grep -q 'pargs\[pargc\] = prompt_argCopy(argv\[i\], STR_MAX);' "$ROOT/src/prompt/prompt.c"
check "every option's value read with prompt_optionValue" sh -c "! grep -q 'argv\[++i\]' '$ROOT/src/prompt/prompt.c' && test \$(grep -c 'prompt_optionValue(argc, argv, &i)' '$ROOT/src/prompt/prompt.c') -eq 7"
# no choices: OK and Cancel were the language's strings (freed by
# lang_free) or constants, and freed with the others at the end: a crash
check "OK and Cancel by default are copies, as every freed choice" sh -c "! grep -q '= (char \*)lang_get(LANG_OK' '$ROOT/src/prompt/prompt.c' && grep -q 'prompt_argCopy(lang_get(LANG_OK, LANG_FALLBACK_OK), STR_MAX)' '$ROOT/src/prompt/prompt.c' && grep -q 'prompt_argCopy(lang_get(LANG_CANCEL, LANG_FALLBACK_CANCEL), STR_MAX)' '$ROOT/src/prompt/prompt.c'"
end

begin prompt_message_readable
if cc -std=c99 -w -o "$TMP/test_prompt_colour" "$ROOT/test/test_prompt_colour.c" 2> /dev/null; then
    check "test_prompt_colour passes" sh -c '"$1" > /dev/null' _ "$TMP/test_prompt_colour"
else
    check "test_prompt_colour builds (prompt_colour.h)" false
fi
check "the message's colour chosen with prompt_messageUsesGrid" grep -q 'prompt_messageUsesGrid(ui_luma(theme()->grid.color), ui_listBackgroundLuma())' "$ROOT/src/prompt/prompt.c"
end

# A profile switch made inside Kids Mode stayed after the unlock: the parent
# found the guest's profile (empty GameSwitcher and Activity Tracker, its
# theme) with no Guest Mode app to go back. Leaving goes back to the
# profile Kids Mode was armed from.
begin kids_mode_leaves_in_the_entry_profile
KL="$ROOT/static/packages/App/Kids Mode/App/KidsMode/kid_mode_loop.sh"
W="$TMP/kentry"; SV="$W/sd/Saves"
mkdir -p "$SV/CurrentProfile/lists" "$SV/MainProfile/lists" "$SV/MainProfile/theme" "$SV/KidsMode" "$W/sd/Roms" "$W/sd/App/Guest_Mode/data"
echo guest > "$SV/CurrentProfile/who"; echo main > "$SV/MainProfile/who"
echo '{"main":1}' > "$SV/MainProfile/lists/favourite.json"
echo "/T/NanoSwitch/" > "$SV/MainProfile/theme/currentTheme"
echo '{"guest":1}' > "$W/sd/Roms/favourite.json"
printf '{"theme": "/T/Silky/"}\n' > "$W/sd/system.json"
echo off > "$W/sd/App/Guest_Mode/data/configOFF.json"
echo Main > "$SV/KidsMode/entry_profile.txt"
{
    echo 'log() { echo "$*" >> "$W/log"; }'
    extract_fn "$KL" undo_interrupted_profile_switch
    extract_fn "$KL" return_to_entry_profile
} > "$W/fn.sh"
run_rep() { # source profile
    W="$W" source_profile=$1 current_profile="$SV/CurrentProfile" \
        entry_profile_file="$SV/KidsMode/entry_profile.txt" \
        source_profile_file="$SV/KidsMode/source_profile.txt" \
        onion_system_json="$W/sd/system.json" \
        sh -c ". '$W/fn.sh'; return_to_entry_profile"
}
run_rep Guest
check "the entry profile is the current one again" test "$(cat "$SV/CurrentProfile/who")" = main
check "the guest's profile parked as GuestProfile" test "$(cat "$SV/GuestProfile/who" 2> /dev/null)" = guest
check "no MainProfile left" test ! -e "$SV/MainProfile"
check "the guest's lists kept in its profile" grep -q guest "$SV/GuestProfile/lists/favourite.json"
check "the entry profile's lists in Roms" grep -q main "$W/sd/Roms/favourite.json"
check "its theme in system.json" grep -q '"/T/NanoSwitch/"' "$W/sd/system.json"
check "the guest's theme saved in its profile" grep -q Silky "$SV/GuestProfile/theme/currentTheme"
check "Guest Mode's icon set to off" test "$(cat "$W/sd/App/Guest_Mode/config.json" 2> /dev/null)" = off
check "the origin marker says Main" test "$(cat "$SV/KidsMode/source_profile.txt" 2> /dev/null)" = Main
check "the entry marker is gone" test ! -e "$SV/KidsMode/entry_profile.txt"
echo Main > "$SV/KidsMode/entry_profile.txt"
run_rep Main
check "already in the entry profile: nothing moved" sh -c 'test "$(cat "$1/CurrentProfile/who")" = main && test -d "$1/GuestProfile"' _ "$SV"
check "disarm goes back after the kid's saves are back" sh -c 'sed -n "/^disarm() {/,/^}/p" "$1" | awk "/restore_profile_isolation/{a=NR} /return_to_entry_profile/{b=NR} END{exit !(a && b > a)}"' _ "$KL"
check "the clean-up from a computer too" sh -c 'sed -n "/^cmd_clean""up() {/,/^}/p" "$1" | grep -q return_to_entry_profile' _ "$KL"
check "arm keeps the profile before the picker" line_follows "$KL" "printf '%s\\n' \"\$source_profile\" > \"\$entry_profile_file\"" "if ! pick_start_session; then"
# Power lost while going back (stability review b3): the marker stays until
# the end, and the clean-up at the next boot finishes the swap.
rm -rf "$SV" "$W/sd/Roms"/*.json "$W/sd/App/Guest_Mode/config.json"
mkdir -p "$SV/CurrentProfile/lists" "$SV/MainProfile/lists" "$SV/MainProfile/theme" "$SV/KidsMode"
echo guest > "$SV/CurrentProfile/who"; echo main > "$SV/MainProfile/who"
echo '{"main":1}' > "$SV/MainProfile/lists/favourite.json"
echo Main > "$SV/KidsMode/entry_profile.txt"
# the power goes at the last step (themeSwitcher)
W="$W" source_profile=Guest current_profile="$SV/CurrentProfile" \
    entry_profile_file="$SV/KidsMode/entry_profile.txt" \
    source_profile_file="$SV/KidsMode/source_profile.txt" \
    onion_system_json="$W/sd/system.json" \
    sh -c ". '$W/fn.sh'; themeSwitcher() { exit 9; }; return_to_entry_profile" 2> /dev/null
check "cut short: the entry marker is still there" test -f "$SV/KidsMode/entry_profile.txt"
run_rep Guest
check "next boot: finished, marker gone" sh -c 'test ! -e "$1/KidsMode/entry_profile.txt" && test "$(cat "$1/CurrentProfile/who")" = main' _ "$SV"
check "next boot: the entry profile's lists in Roms" grep -q main "$W/sd/Roms/favourite.json"
# cut between the two moves: no CurrentProfile
rm -rf "$SV"
mkdir -p "$SV/MainProfile/lists" "$SV/GuestProfile/lists" "$SV/KidsMode"
echo main > "$SV/MainProfile/who"; echo guest > "$SV/GuestProfile/who"
echo Main > "$SV/KidsMode/entry_profile.txt"
run_rep Guest
check "no CurrentProfile: the entry profile put in place" test "$(cat "$SV/CurrentProfile/who" 2> /dev/null)" = main
check "the guest's stays parked" sh -c 'test "$(cat "$1/GuestProfile/who")" = guest && test ! -e "$1/MainProfile"' _ "$SV"
check "and the marker gone" test ! -e "$SV/KidsMode/entry_profile.txt"
check "the boot clean-up runs while the marker is there" grep -q '^        entry_profile.txt; do$' "$ROOT/static/build/.tmp_update/runtime.sh"
end

# Tweaks > Advanced > Volume: the volume without the volume buttons (a
# Mini Plus whose buttons broke, asked on Reddit).
begin tweaks_volume_without_buttons
TM="$ROOT/src/tweaks/menus.h"; TA="$ROOT/src/tweaks/actions.h"
if cc -std=c99 -w -o "$TMP/test_tweaks_volume" "$ROOT/test/test_tweaks_volume.c" 2> /dev/null; then
    check "test_tweaks_volume passes" sh -c '"$1" > /dev/null' _ "$TMP/test_tweaks_volume"
else
    check "test_tweaks_volume builds (volume_item.h)" false
fi
check "Advanced has a Volume row" sh -c 'sed -n "/^void menu_advanced(void \*_)/,/^}/p" "$1" | grep -q "\.label = \"Volume\","' _ "$TM"
check "it shows the volume now (keymon's)" sh -c 'sed -n "/^void menu_advanced(void \*_)/,/^}/p" "$1" | grep -q "_tweaks_volume_item->value = tweaks_volumeNow();"' _ "$TM"
fn=$(sed -n '/^void action_setVolume(void \*pt)/,/^}/p' "$TA")
check "applied at once" sh -c 'printf "%s\n" "$1" | grep -q "setVolume(tweaks_volumeToApply(volume, settings.mute));"' _ "$fn"
check "saved at once, keymon told" sh -c 'printf "%s\n" "$1" | grep -q "settings_saveSystemProperty(\"vol\", volume);"' _ "$fn"
check "Tweaks' exit save does not undo a later volume key" sh -c 'printf "%s\n" "$1" | grep -q "__settings.volume = volume;"' _ "$fn"
check "the row follows the volume keys" sh -c 'sed -n "/^static bool tweaks_followKeymon/,/^}/p" "$1" | grep -q "_tweaks_volume_item->value = tweaks_volumeNow();"' _ "$TA"
end

# A dialog without buttons ("Done", "LOADING", "State saved") was a 500 px
# box with one short word: it is now as wide as its text, 240..500 px
# (dialog_width.h, test_dialog_width.c). With buttons it stays 500 px.
# Notices with nothing to cancel ("Kids Mode could not start", "Port not
# started"...) showed B CANCEL and A OK: with --ok infoPanel draws A's
# button alone, centred (robcodedev, 10/12/2026). Netplay's infoPanel
# questions read the exit code (B = cancel) and keep both buttons.
begin infopanel_notices_have_ok_alone
PK="$ROOT/static/packages"
check "infoPanel reads --ok" grep -q 'strcmp(argv\[i\], "--ok") == 0' "$ROOT/src/infoPanel/infoPanel.c"
check "with --ok the dialog has A alone" grep -q "theme_renderDialogOk(screen" "$ROOT/src/infoPanel/infoPanel.c"
for spec in \
    "static/build/.tmp_update/runtime.sh|Kids Mode could not start" \
    "static/build/.tmp_update/runtime.sh|SD card is read-only" \
    "static/build/.tmp_update/runtime.sh|Open MainUI could not start" \
    "static/packages/App/Gallery (Screenshot viewer)/App/Screenshots_Viewer/launch.sh|No screenshots found" \
    "static/packages/App/Gallery (Screenshot viewer)/App/Screenshots_Viewer/launch.sh|An error occurred" \
    "static/packages/App/Guest Mode/App/Guest_Mode/launch.sh|No guest profile found" \
    "static/packages/Emu/Ports Collection/Emu/PORTS/launch.sh|Port not started" \
    "static/packages/RApp/PICO-8 (PICO-8 standalone)/RApp/PICO-8/launch.sh|PICO-8 binaries not found" \
    "static/packages/App/Backup (Saves and settings)/App/Backup/launch.sh|--title \"\$1\" --message \"\$2\""; do
    f=${spec%%|*}
    t=${spec#*|}
    check "notice with OK alone: $t" sh -c 'grep -F "infoPanel" "$1" | grep -F -- "$2" | grep -q -- " --ok$"' _ "$ROOT/$f" "$t"
done
for f in "$ROOT"/static/build/.tmp_update/script/netplay/*.sh; do
    check "Netplay question keeps B and A: ${f##*/}" sh -c '! grep -q "infoPanel -t \"\$title\" -m \"\$message\" --ok" "$1"' _ "$f"
done
end

begin dialog_box_fits_its_text
DIALOG_H="$ROOT/src/common/theme/render/dialog.h"
if cc -std=c99 -w -o "$TMP/test_dialog_width" "$ROOT/test/test_dialog_width.c" 2> /dev/null; then
    check "test_dialog_width passes" sh -c '"$1" > /dev/null' _ "$TMP/test_dialog_width"
else
    check "test_dialog_width builds (dialog_width.h)" false
fi
check "the width computed from the title and the text, 240 px at least" grep -q "box_w = dialog_boxWidth(title ? title->w : 0, textbox ? textbox->w : 0, pad," "$DIALOG_H"
check "the minimum" grep -q "(int)(240.0 \* g_scale), box_w, buttons);" "$DIALOG_H"
check "the inside width follows the box" line_follows "$DIALOG_H" "(int)(240.0 * g_scale), box_w, buttons);" "inner_w = box_w - 2 * pad;"
check "A's button alone is centred (dialog_buttonAX with _dialog_a_only)" grep -q "dialog_buttonAX(box.x, box_w, pad, bw, gap, _dialog_a_only)" "$DIALOG_H"
check "the text still fitted to the 500 px box" sh -c 'grep -n "box_w = dialog_boxWidth\|theme_textboxSurfaceFit(message_str" "$1" | head -1 | grep -q theme_textboxSurfaceFit' _ "$DIALOG_H"
# Kids Mode's "Start over?" drew its title and the item's name over blank
# lines of a dialog, at places taken from pop-bg.png and the old 450 px
# width: they missed the new box, and a theme without pop-bg.png crashed.
begin kids_mode_start_over_standard_dialog
so_body=$(sed -n '/^static void renderConfirmRestart(/,/^}/p' "$ROOT/src/kidsMode/videoui.c")
check "the function found" test -n "$so_body"
check "the dialog's own title" sh -c 'printf "%s\n" "$1" | grep -qF "theme_renderDialog(screen, \"Start over?\", message, true);"' _ "$so_body"
check "nothing drawn from pop-bg.png" sh -c '! printf "%s\n" "$1" | grep -q "POP_BG\|pop_bg"' _ "$so_body"
check "no text drawn over the dialog" sh -c '! printf "%s\n" "$1" | grep -q "drawText\|drawSlantedText"' _ "$so_body"
check "no blank lines kept for drawn text" sh -c '! printf "%s\n" "$1" | grep -qF "\" \\n"' _ "$so_body"
check "the name measured against the dialog's text width" sh -c 'printf "%s\n" "$1" | grep -q "w <= theme_dialogTextWidth()"' _ "$so_body"
check "the dialog uses the same width" grep -q "int inner_w = theme_dialogTextWidth();" "$ROOT/src/common/theme/render/dialog.h"
unset so_body
# The confirm box of the apps drawn on a 640x480 canvas (Package Manager,
# Activity Tracker, Clock, progressUI's "Stop now?") drawn as the standard
# dialog (theme/render/dialog.h): 66 % backdrop, a box as tall as its text,
# the title in capitals, the message cut into lines, two buttons alike with
# a thin white outline; progressUI used its own copy (Amiga500)
begin confirm_box_as_the_standard_dialog
CU="$ROOT/src/common/theme/render/canvas_ui.h"
PU="$ROOT/src/progressUI/progressUI.c"
CB="sed -n '/^static inline void cui_confirmBox/,/^}/p' '$CU'"
check "backdrop 66 % black" sh -c "$CB | grep -q 'cui_mix(c->px\[y \* c->pitch + x\], 0, 0xAA / 255.0f)'"
check "the box centred, as tall as its text" sh -c "$CB | grep -q 'int bh = pad + (title_h ? title_h + 10 : 0) + line_count \* line_h + 22 + btn_h + pad;' && $CB | grep -q 'int bx = (CUI_W - bw) / 2, by = (CUI_H - bh) / 2;'"
check "the title in capitals" sh -c "$CB | grep -q \"title\[n\] - 32\""
check "the message cut into lines, light grey" sh -c "$CB | grep -q 'cui_wrap(text, size, inner_w, lines, 5)' && $CB | grep -q 'CUI_RGB(200, 200, 206)'"
check "both buttons with a 2 px white outline, no red" sh -c "$CB | grep -q 'cui_rrect(c, x + 2, y + 2, btn_w - 4, btn_h - 4, 8, CUI_PANEL);' && ! $CB | grep -q 'CUI_BAD\|CUI_TRACK'"
check "progressUI asks with the same box" sh -c "grep -q 'cui_confirmBox(c, \"Stop now?\", \"What is done so far is kept.\", \"CONTINUE\", \"STOP\");' '$PU' && ! grep -q 'STOP NOW?' '$PU'"
# Themes' "Loading themes..." and "Installing the theme..." were one line
# of big text on a whole page; they are in the dialog box now (no buttons),
# over the theme's details when installing (cui_noticeBox, canvas_ui.h).
begin themes_messages_in_the_dialog
TS="$ROOT/src/themeSwitcher/themeSwitcher.c"
CU="$ROOT/src/common/theme/render/canvas_ui.h"
nb_body=$(sed -n '/^static inline void cui_noticeBox(/,/^}/p' "$CU")
check "the notice box: 66 % backdrop" sh -c 'printf "%s\n" "$1" | grep -q "cui_mix(c->px\[y \* c->pitch + x\], 0, 170 / 255.0f)"' _ "$nb_body"
check "the notice box: as wide as its text (240-500 px), radius 16, panel colour, centred" sh -c 'printf "%s\n" "$1" | grep -q "bw = dialog_noticeWidth(cui_text_width(up, 24), cui_text_width(text, 18));" && printf "%s\n" "$1" | grep -q "cui_rrect(c, bx, by, bw, bh, 16, CUI_PANEL);" && printf "%s\n" "$1" | grep -q "bx = (CUI_W - bw) / 2, by = (CUI_H - bh) / 2;"' _ "$nb_body"
check "the notice box: title in capitals, message grey" sh -c 'printf "%s\n" "$1" | grep -q "title\[n\] - 32" && printf "%s\n" "$1" | grep -q "CUI_RGB(200, 200, 206)"' _ "$nb_body"
tm_body=$(sed -n '/^static void drawThemesMessage(/,/^}/p' "$TS")
check "the message in the box" sh -c 'printf "%s\n" "$1" | grep -q "cui_noticeBox(&c, \"Themes\", message);"' _ "$tm_body"
check "no line of big text left" sh -c '! printf "%s\n" "$1" | grep -q "cui_text(&c, 320, 240, message, 22"' _ "$tm_body"
check "Loading themes... on the empty page" grep -q 'drawThemesMessage(video, screen, "Loading themes...", false);' "$TS"
check "Installing the theme... over the details" grep -q 'drawThemesMessage(video, screen, "Installing the theme...", true);' "$TS"
unset nb_body tm_body
end

# SD Card Doctor: short notices ("LOW BATTERY", "REPORT SAVED", "MOVE
# BLOCKED"...) and the yes/no questions were in the side panel, much bigger
# than their text. Now in the box of dialog.h (66 % darker screen, 500 px,
# radius 16, B / A buttons with a 2 px white outline) over the screen B goes
# back to; texts, safety lines and keys as before (Amiga500).
begin sdcarddoctor_notices_in_dialog_box
SDCD="$ROOT/src/sdcarddoctor/sdcarddoctor.c"
sdcd_draw=$(sed -n '/^static void draw_screen(Canvas \*c) {/,/^}/p' "$SDCD")
sdcd_box=$(sed -n '/^static void dialog_box(/,/^}/p' "$SDCD")
sdcd_btn=$(sed -n '/^static void dlg_button(/,/^}/p' "$SDCD")
check "draw_screen and the box found" sh -c 'test -n "$1" && test -n "$2" && test -n "$3"' _ "$sdcd_draw" "$sdcd_box" "$sdcd_btn"
check "the screen 66 % darker, a 500 px box with radius 16" sh -c 'grep -q "^#define DLG_W 500$" "$2" && printf "%s\n" "$1" | grep -qF "cui_mix(c->pixels[y*c->pitch+x],0,0.66f)" && printf "%s\n" "$1" | grep -qF "cui_rrect(CUI(c),bx,by,DLG_W,h,16,CUI_PANEL);"' _ "$sdcd_box" "$SDCD"
check "buttons with a 2 px white outline" sh -c 'printf "%s\n" "$1" | grep -qF "cui_rrect(cc,x,y,w,h,10,CUI_WHITE);" && printf "%s\n" "$1" | grep -qF "cui_rrect(cc,x+2,y+2,w-4,h-4,8,CUI_PANEL);"' _ "$sdcd_btn"
check "no side panel for notices and questions any more" sh -c '! grep -q "modal_side" "$1"' _ "$SDCD"
check "a notice over the screen B goes back to" sh -c 'printf "%s\n" "$1" | grep -qF "draw_under(c,notice_back);" && printf "%s\n" "$1" | grep -qF "dialog_box(c,notice_title,notice_body,NULL,\"BACK\",NULL);"' _ "$sdcd_draw"
check "each question over its B screen" sh -c 'for u in PAGE_SPEED_MENU PAGE_CLEAN_LIST PAGE_DIAGNOSTICS PAGE_FAT_CHECK_RESULT PAGE_REPAIR_MENU; do printf "%s\n" "$1" | grep -qF "draw_under(c,$u);" || exit 1; done; grep -qF "draw_under(c,PAGE_REPAIR_MENU);" "$2"' _ "$sdcd_draw" "$SDCD"
check "the safety texts word for word" sh -c 'for t in "CREATE A 32 MB TEMPORARY FILE. TEST WRITE SPEED, FLUSH DATA, VERIFY CONTENTS, THEN REMOVE THE FILE." "WRITE TEST REQUIRES 160 MB FREE AND SAFE BATTERY" "REVIEW THE SELECTED ITEM BEFORE PROCEEDING." "QUARANTINE IS REVERSIBLE - DOES NOT FREE SPACE" "SAVE A SMALL DIAGNOSTIC TEXT REPORT IN APP/SDCARDDOCTOR/REPORTS ON THIS SD CARD?" "OPT IN WRITE - NO AUTOMATIC REPORT SAVING" "READ ONLY FSCK.FAT -N. THIS DOES NOT REPAIR FILES. CHECKING A MOUNTED CARD MAY SHOW FALSE ERRORS AND MAY TAKE TIME." "DO NOT TREAT LIVE RESULTS AS AN OFFLINE REPAIR PLAN" "SAVE THE READ-ONLY FAT CHECK RESULTS IN APP/SDCARDDOCTOR/REPORTS? THIS IS AN OPTIONAL WRITE." "ONLY SAVES AFTER CONFIRMATION - NO REPAIR" "REPAIR ONLY OFFLINE. BACK UP YOUR FILES, UNMOUNT THE CARD ON A COMPUTER, AND RUN FSCK.FAT -N BEFORE MAKING CHANGES." "ON-DEVICE WRITING FSCK IS DISABLED FOR SAFETY"; do grep -qF "$t" "$1" || exit 1; done' _ "$SDCD"
check "B still goes back where it went" sh -c 'grep -qF "case PAGE_CONFIRM_FILE:page=PAGE_CLEAN_LIST;break;" "$1" && grep -qF "case PAGE_REPORT_CONFIRM:page=PAGE_DIAGNOSTICS;break;" "$1" && grep -qF "case PAGE_FAT_REPORT_CONFIRM:page=PAGE_FAT_CHECK_RESULT;break;" "$1" && grep -qF "case PAGE_SPEED_CONFIRM:case PAGE_SPEED_RESULT:page=PAGE_SPEED_MENU;break;" "$1" && grep -qF "case PAGE_NOTICE:page=notice_back;break;" "$1"' _ "$SDCD"
unset SDCD sdcd_draw sdcd_box sdcd_btn
# Battery Monitor's confirmations (calibration, shutdown voltage, capacity
# while charging, counter to 100 %, battery test) were square boxes with an
# accent frame and the [A] button on the left: they now look like the
# system's dialogs (common/theme/render/dialog.h): 66 % black backdrop, a
# box 500 px wide with radius 16 and fill (46,46,49), title on the left,
# message wrapped, B on the left and A on the right with a white outline.
begin battery_monitor_confirmations_look_like_dialogs
BM="$ROOT/src/batteryMonitorUI/batteryMonitorUI.c"
bm_dlg=$(sed -n '/^static void drawConfirmDialog(/,/^}/p' "$BM")
bm_btn=$(sed -n '/^static void drawDialogButton(/,/^}/p' "$BM")
check "one drawing for all the confirmations" test -n "$bm_dlg"
check "500 px wide, radius 16, fill as the dialog" sh -c 'grep -q "^#define BM_DIALOG_W 500$" "$1" && printf "%s\n" "$2" | grep -q "fillRoundRect(box, 16, SDL_MapRGB(screen->format, 46, 46, 49));"' _ "$BM" "$bm_dlg"
check "66 % black backdrop" sh -c 'printf "%s\n" "$1" | grep -q "SDL_SetAlpha(dim, SDL_SRCALPHA, 0xAA);"' _ "$bm_dlg"
check "the message wrapped to the box" sh -c 'printf "%s\n" "$1" | grep -q "wrapDialogText(mf, lines\[i\].text, inner_w,"' _ "$bm_dlg"
check "B on the left, A on the right" sh -c 'test "$(printf "%s\n" "$1" | grep "drawDialogButton" | sed -n "1s/.*\"B\".*/B/p;2s/.*\"A\".*/A/p" | tr -d "\n")" = BA' _ "$bm_dlg"
check "buttons outlined in white, 2 px" sh -c 'printf "%s\n" "$1" | grep -q "fillRoundRect(r, 10, SDL_MapRGB(screen->format, 255, 255, 255));" && printf "%s\n" "$1" | grep -q "r.x + 2, r.y + 2, r.w - 4, r.h - 4}, 8, SDL_MapRGB(screen->format, 46, 46, 49)"' _ "$bm_btn"
check "all five confirmations use it" test "$(grep -c "drawConfirmDialog(\"" "$BM")" = 4 -a "$(grep -c "drawConfirmDialog(voff_title" "$BM")" = 1
check "no old square confirmation box left" test "$(grep -c "dimScreen(190)" "$BM")" = 1
check "safety notes kept" sh -c 'for s in "console off at 15-20 %, with no save and no warning." "which reads too high while charging." "On a battery that is not full, the percentage reads too high." "3. Charge to 100% without unplugging (Correction: In progress)." "Clock & brightness restored. Turn Wi-Fi off for accuracy."; do grep -qF "$s" "$1" || exit 1; done' _ "$BM"
unset bm_dlg bm_btn
# prompt --dialog: the Scraper's "Start" "Cancel" before a long scraping was
# a list on a whole page; it is the dialog box of the other confirmations.
# Exit codes as the list's: A the first option (0), B and MENU 255. Opt-in:
# OTA's "No" "Yes" (No selected) and other two-option questions keep the list.
begin prompt_dialog_two_choices
PD_C="$TMP/prompt_dialog_test.c"
cat > "$PD_C" <<'C'
#include <stdio.h>
#include "prompt_dialog.h"
int main(void)
{
    int bad = 0;
    bad |= !prompt_useDialog(true, 2, true, false, false);
    bad |= prompt_useDialog(false, 2, true, false, false); /* not asked */
    bad |= prompt_useDialog(true, 3, true, false, false);  /* 3 options */
    bad |= prompt_useDialog(true, 1, true, false, false);
    bad |= prompt_useDialog(true, 2, false, false, false); /* no message */
    bad |= prompt_useDialog(true, 2, true, true, false);   /* -i */
    bad |= prompt_useDialog(true, 2, true, false, true);   /* -r */
    bad |= prompt_dialogCode(true) != 0;
    bad |= (prompt_dialogCode(false) & 0xff) != 255;
    return bad;
}
C
if cc -w -I"$ROOT/src/prompt" -o "$TMP/prompt_dialog_test" "$PD_C" 2> /dev/null; then
    check "dialog only when asked, two options, a message, no -i/-r; A 0, B 255" "$TMP/prompt_dialog_test"
else
    check "host C compiler for prompt_dialog.h" false
fi
P_C="$ROOT/src/prompt/prompt.c"
check "--dialog parsed" grep -q 'strcmp(argv\[i\], "--dialog") == 0' "$P_C"
check "the decision used" grep -q "prompt_useDialog(dialog_asked, pargc, strlen(message_str) > 0, has_info, required)" "$P_C"
check "A returns the dialog's code" grep -q "return_code = dialog ? prompt_dialogCode(true) : list_currentItem(&list)->action_id;" "$P_C"
check "drawn as a dialog, B's word left, A's right" grep -q "pargs\[1\], pargs\[0\]);" "$P_C"
check "the dialog takes the button words" grep -q "^void theme_renderDialogAsk(" "$ROOT/src/common/theme/render/dialog.h"
check "Scraper's Start/Cancel uses it" grep -qF 'prompt --dialog -p Scraper -t "$_t" -m "$_m" "Start" "Cancel"' "$ROOT/static/build/.tmp_update/script/scraper/menu.sh"
check "OTA does not" sh -c '! grep -q -- "--dialog" "$1"' _ "$ROOT/static/build/.tmp_update/script/ota_update.sh"
unset PD_C P_C
end

# ---- runtime.sh: save_settings (the per-device copy of system.json) ----
begin save_settings_flushes_before_the_rename
eval "$(extract_fn "$RUNTIME" read_file_to)"
eval "$(extract_fn "$RUNTIME" system_json_whole)"
eval "$(extract_fn "$RUNTIME" save_settings | sed "s|/mnt/SDCARD/system.json|$TMP/system.json|g")"
device_settings="$TMP/device.json"
syncs=0
sync() { # what is on the "card" when it is flushed
    syncs=$((syncs + 1))
    at_sync="$(cat "$device_settings.tmp" 2> /dev/null)|$(cat "$device_settings" 2> /dev/null)"
    return 0
}
printf '{\n\t"vol":\t10\n}\n' > "$TMP/system.json"
save_settings
check "first copy made" test "$(cat "$device_settings")" = "$(cat "$TMP/system.json")"
printf '{\n\t"vol":\t12\n}\n' > "$TMP/system.json"
syncs=0
old=$(printf '{\n\t"vol":\t10\n}')
new=$(printf '{\n\t"vol":\t12\n}')
save_settings
check "changed: copied" test "$(cat "$device_settings")" = "$new"
check "flushed once, the new data in the sibling and the old copy still in place" test "$syncs:$at_sync" = "1:$new|$old"
check "no sibling left" test ! -e "$device_settings.tmp"
syncs=0
inode=$(ls -i "$device_settings")
save_settings
check "unchanged: nothing written, nothing flushed" test "$syncs:$(ls -i "$device_settings")" = "0:$inode"
# A copy cut short (power lost, card full): the old copy stays whole
printf '{\n\t"vol":\t14\n}\n' > "$TMP/system.json"
cp() { printf '{"vo' > "$3"; return 1; }
save_settings
unset -f cp
check "a copy cut short: the old copy stays" test "$(cat "$device_settings")" = "$new"
rm -f "$device_settings.tmp"
unset -f sync save_settings system_json_whole
end

# ---- runtime.sh: a system.json cut short or overwritten is not saved over the per-device copy ----
begin save_settings_keeps_the_copy_from_a_broken_system_json
eval "$(extract_fn "$RUNTIME" read_file_to)"
eval "$(extract_fn "$RUNTIME" system_json_whole)"
eval "$(extract_fn "$RUNTIME" save_settings | sed "s|/mnt/SDCARD/system.json|$TMP/system.json|g")"
device_settings="$TMP/device.json"
good=$(printf '{\n\t"vol":\t10,\n\t"theme":\t"/mnt/SDCARD/Themes/X/"\n}')
printf '%s\n' "$good" > "$device_settings"
printf '{\n\t"vol":\t10,\n\t"the' > "$TMP/system.json"      # cut short
save_settings
check "a system.json cut short: the copy stays" test "$(cat "$device_settings")" = "$good"
printf '{{{ not json at all\n\001\002' > "$TMP/system.json"   # junk
save_settings
check "junk: the copy stays" test "$(cat "$device_settings")" = "$good"
: > "$TMP/system.json"                                         # empty
save_settings
check "empty: the copy stays" test "$(cat "$device_settings")" = "$good"
head -c 200 /dev/zero > "$TMP/system.json"                     # zeros
save_settings
check "zeros: the copy stays" test "$(cat "$device_settings")" = "$good"
printf '{\n\t"vol":\t12\n}\n' > "$TMP/system.json"
save_settings
check "a whole one is still copied" test "$(cat "$device_settings")" = "$(printf '{\n\t"vol":\t12\n}')"
# Whole files as a Windows editor saves them: line ends "\r\n", a BOM first
printf '{\r\n\t"vol":\t13\r\n}\r\n' > "$TMP/system.json"
save_settings
check "line ends \\r\\n: copied" grep -q '"vol":.13' "$device_settings"
printf '\357\273\277{"vol":14} \n\n' > "$TMP/system.json"
save_settings
check "a BOM first, spaces last: copied" grep -q '"vol":14' "$device_settings"
unset -f save_settings system_json_whole
end

# ---- runtime.sh load_settings: a broken system.json is put back from a whole copy, or the defaults ----
begin load_settings_repairs_a_broken_system_json
eval "$(extract_fn "$RUNTIME" read_file_to)"
eval "$(extract_fn "$RUNTIME" replace_file_safely)"
eval "$(extract_fn "$RUNTIME" system_json_whole)"
mkdir -p "$TMP/sd/res" "$TMP/sd/config/system"
sysdir="$TMP/sd"; DEVICE_ID=354
device_settings="$TMP/sd/config/system/dev.json"
# load_settings up to the /appconfigs link, on the test card
part=$(sed -n '/^load_settings() {/,/^}/p' "$RUNTIME" | sed -n '4,/# link \/appconfigs\/system.json/p' |
    sed "s#/mnt/SDCARD/#$TMP/sd/#g; s#/appconfigs/#$TMP/appconfigs/#g")
defaults='{"vol":5,"theme":"default"}'
echo "$defaults" > "$TMP/sd/res/miyoo354_system.json"
mine='{"vol":8,"theme":"/mnt/SDCARD/Themes/Silky/"}'
junk=$(printf '{{{ not json at all')
# A whole copy and a broken system.json: the copy comes back
echo "$mine" > "$device_settings"; echo "$junk" > "$TMP/sd/system.json"
eval "$part"
check "broken system.json, whole copy: the copy is put back" test "$(cat "$TMP/sd/system.json")" = "$mine"
# A broken copy (an older build saved it) and a whole system.json: system.json stays
echo "$junk" > "$device_settings"; echo "$mine" > "$TMP/sd/system.json"
eval "$part"
check "broken copy: the whole system.json stays" test "$(cat "$TMP/sd/system.json")" = "$mine"
# Both broken: the model's defaults
echo "$junk" > "$device_settings"; printf '{"vol":8,"the' > "$TMP/sd/system.json"
eval "$part"
check "both broken: the defaults" test "$(cat "$TMP/sd/system.json")" = "$defaults"
# No copy and an empty system.json: the defaults
rm -f "$device_settings"; : > "$TMP/sd/system.json"
eval "$part"
check "no copy, empty system.json: the defaults" test "$(cat "$TMP/sd/system.json")" = "$defaults"
# A whole one saved on Windows stays as it is
printf '{"vol":8,"theme":"x"}\r\n' > "$TMP/sd/system.json"; win=$(cat "$TMP/sd/system.json")
eval "$part"
check "line ends \\r\\n: system.json stays" test "$(cat "$TMP/sd/system.json")" = "$win"
check "no temporary left" test ! -e "$TMP/sd/system.json.tmp"
unset -f system_json_whole replace_file_safely
unset sysdir DEVICE_ID device_settings part
end

# ---- bin/shutdown: a broken system.json is not moved over the per-device copy ----
begin shutdown_keeps_the_copy_from_a_broken_system_json
SD_SH="$ROOT/static/build/.tmp_update/bin/shutdown"
eval "$(extract_fn "$SD_SH" system_json_whole)"
check "the same check as runtime.sh (indent aside)" test "$(extract_fn "$SD_SH" system_json_whole | sed 's/^[[:space:]]*//')" = "$(extract_fn "$RUNTIME" system_json_whole | sed 's/^[[:space:]]*//')"
read_uuid() { echo dev; }
mkdir -p "$TMP/sd/.tmp_update/config/system"
# The block of bin/shutdown that moves system.json, on the test card
part=$(sed -n '/^\tif \[ -f \/mnt\/SDCARD\/system.json \]/,/^\tfi$/p' "$SD_SH" | sed "s#/mnt/SDCARD/#$TMP/sd/#g")
check "the block is found" test -n "$part"
copy="$TMP/sd/.tmp_update/config/system/dev.json"
mine='{"vol":7,"theme":"/mnt/SDCARD/Themes/Silky/"}'
echo "$mine" > "$copy"
printf '{{{ not json at all\n\001\002' > "$TMP/sd/system.json"
eval "$part"
check "junk: the copy stays" test "$(cat "$copy")" = "$mine"
printf '{"vol":7,"the' > "$TMP/sd/system.json"
eval "$part"
check "cut short: the copy stays" test "$(cat "$copy")" = "$mine"
: > "$TMP/sd/system.json"
eval "$part"
check "empty: the copy stays" test "$(cat "$copy")" = "$mine"
new='{"vol":9,"theme":"/mnt/SDCARD/Themes/Silky/"}'
echo "$new" > "$TMP/sd/system.json"
eval "$part"
check "whole: moved over the copy" test "$(cat "$copy")" = "$new" -a ! -e "$TMP/sd/system.json"
unset -f system_json_whole read_uuid
unset SD_SH part copy mine new
end

# ---- runtime.sh load_settings: /appconfigs/system.json becomes the link ----

begin load_settings_links_system_json
mkdir -p "$TMP/appconfigs" "$TMP/sd"
echo '{"vol":5}' > "$TMP/sd/system.json"
link_part=$(sed -n '/^load_settings() {/,/^}/p' "$RUNTIME" | sed -n '/# link \/appconfigs\/system.json/,/ln -s/p' |
    sed "s#/appconfigs/#$TMP/appconfigs/#g; s#/mnt/SDCARD/#$TMP/sd/#g")
echo '{"vol":20}' > "$TMP/appconfigs/system.json"   # a regular file
eval "$link_part"
check "a regular file is replaced by the link" test -L "$TMP/appconfigs/system.json"
check "the link points to the card" test "$(readlink "$TMP/appconfigs/system.json")" = "$TMP/sd/system.json"
eval "$link_part"
check "a link already there stays a link" test "$(readlink "$TMP/appconfigs/system.json")" = "$TMP/sd/system.json"
end

# ---- installer: only the RetroArch configuration moved by this run is put back ----

begin installer_restores_only_its_own_ra_cfg
IN="$ROOT/static/dist/miyoo/app/.tmp_update/install.sh"
eval "$(extract_fn "$IN" install_retroarch | sed "s#/mnt/SDCARD/#$TMP/sd/#g")"
eval "$(extract_fn "$IN" restore_ra_config | sed "s#/mnt/SDCARD/#$TMP/sd/#g")"
mkdir -p "$TMP/sd/RetroArch/.retroarch" "$TMP/sd/Backup"
echo live > "$TMP/sd/RetroArch/.retroarch/retroarch.cfg"
echo "user's old copy" > "$TMP/sd/Backup/retroarch.cfg"
# An update that does not install RetroArch
( ra_cfg_saved=; restore_ra_config > /dev/null )
check "no RetroArch this time: the live cfg stays" test "$(cat "$TMP/sd/RetroArch/.retroarch/retroarch.cfg")" = live
check "and the user's copy stays" test -f "$TMP/sd/Backup/retroarch.cfg"
# An update that installs RetroArch
(
    RA_PACKAGE_FILE=$TMP/ra.zip; : > "$RA_PACKAGE_FILE"
    maybe_remove_retroarch() { :; }; unzip_progress() { :; }
    install_retroarch "x" > /dev/null
    restore_ra_config > /dev/null
)
check "with RetroArch: the live cfg comes back" test "$(cat "$TMP/sd/RetroArch/.retroarch/retroarch.cfg")" = live
# The power goes after the old RetroArch was removed: the next run, which
# knows nothing of the first, has no cfg to save and puts that one back
(
    RA_PACKAGE_FILE=$TMP/ra.zip; : > "$RA_PACKAGE_FILE"
    maybe_remove_retroarch() { rm -f "$TMP/sd/RetroArch/.retroarch/retroarch.cfg"; exit; }; unzip_progress() { :; }
    install_retroarch "x" > /dev/null
)
(
    RA_PACKAGE_FILE=$TMP/ra.zip
    maybe_remove_retroarch() { :; }; unzip_progress() { :; }
    install_retroarch "x" > /dev/null
    restore_ra_config > /dev/null
)
check "interrupted, then installed: the live cfg comes back" test "$(cat "$TMP/sd/RetroArch/.retroarch/retroarch.cfg" 2> /dev/null)" = live
check "the user's own copy is still there" test "$(cat "$TMP/sd/Backup/retroarch.cfg")" = "user's old copy"
check "nothing left behind" test "$(ls "$TMP/sd/Backup")" = retroarch.cfg
unset -f install_retroarch restore_ra_config
end

# The version file of RetroArch comes out of its package before the two
# programs: with the power lost in between it was "up to date" without them.
begin installer_retroarch_up_to_date_needs_its_programs
IN="$ROOT/static/dist/miyoo/app/.tmp_update/install.sh"
eval "$(extract_fn "$IN" check_install_ra | sed "s#/mnt/SDCARD/#$TMP/sd/#g")"
eval "$(extract_fn "$IN" version)"
RA_VERSION_FILE=$TMP/v1 RA_PACKAGE_VERSION_FILE=$TMP/v2 RA_PACKAGE_FILE=$TMP/ra.pak
echo 1.0.2 > "$TMP/v1"; echo 1.0.2 > "$TMP/v2"; : > "$TMP/ra.pak"
mkdir -p "$TMP/sd/RetroArch"; echo x > "$TMP/sd/RetroArch/retroarch"; echo x > "$TMP/sd/RetroArch/retroarch_miyoo354"
ira() { install_ra=1; check_install_ra > /dev/null; echo "$install_ra"; }
check "complete and up to date: not again" test "$(ira)" = 0
rm "$TMP/sd/RetroArch/retroarch_miyoo354"
check "a program missing: installed" test "$(ira)" = 1
: > "$TMP/sd/RetroArch/retroarch_miyoo354"
check "a program empty: installed" test "$(ira)" = 1
rm "$TMP/ra.pak"
check "no package: nothing to install" test "$(ira)" = 0
unset -f check_install_ra version ira
unset RA_VERSION_FILE RA_PACKAGE_VERSION_FILE RA_PACKAGE_FILE install_ra
end

# DraStic from before Onion 4.3 (Emu/NDS): the old folder, with its saves,
# was removed also when copying them had failed (full card).
begin drastic_migration_keeps_the_saves
MIG="$ROOT/static/build/.tmp_update/script/migration/00017_drastic_migration.sh"
mkdir -p "$TMP/stub"
dmi_run() { # 1: the archive can be made
    rm -rf "$TMP/sd"; mkdir -p "$TMP/sd/Emu/NDS/backup" "$TMP/sd/Emu/NDS/savestates" "$TMP/sd/Roms/NDS" \
        "$TMP/sd/Saves/CurrentProfile/states/Drastic" "$TMP/sd/App/PackageManager/data/Emu/Nintendo - DS (Drastic)/Emu/NDSnew"
    echo old > "$TMP/sd/Emu/NDS/backup/Mario Kart (U) [!].dsv"; echo old > "$TMP/sd/Emu/NDS/backup/Zelda.dsv"
    echo old > "$TMP/sd/Emu/NDS/savestates/Zelda_0.dss"
    echo now > "$TMP/sd/Saves/CurrentProfile/states/Drastic/Zelda.dsv"
    printf '#!/bin/sh\nexit %s\n' "$((1 - $1))" > "$TMP/stub/7z"; chmod +x "$TMP/stub/7z"
    sed "s#/mnt/SDCARD#$TMP/sd#g; s#/tmp/.update_msg#$TMP/msg#" "$MIG" > "$TMP/mig.sh"
    PATH="$TMP/stub:$PATH" sh "$TMP/mig.sh" > /dev/null 2>&1
}
DN=$TMP/sd/Saves/CurrentProfile/states/Drastic
dmi_run 1
check "the saves are copied" test "$(cat "$DN/Mario Kart (U) [!].dsv" "$DN/Zelda_0.dss")" = "$(printf 'old\nold')"
check "one DraStic already uses is not replaced" test "$(cat "$DN/Zelda.dsv")" = now
check "the old folder goes" test ! -d "$TMP/sd/Emu/NDS"
dmi_run 0
check "no archive (full card): the old folder stays" test -f "$TMP/sd/Emu/NDS/backup/Zelda.dsv"
unset -f dmi_run
end

# ---- clean_media.sh: games hidden with GLO keep their media ----

begin clean_media_keeps_media_of_hidden_games
cm_sd
mkdir -p "$R/GB/.hidden/Pokemon Red (USA)" "$R/GB/RPG/.hidden/Final Quest Vol. 1"
touch "$R/GB/.hidden/Pokemon Red (USA)/Pokemon Red (USA).gb" "$R/GB/RPG/.hidden/Final Quest Vol. 1/disc.cue"
touch "$R/GB/Imgs/Pokemon Red (USA).png" "$R/GB/Manuals/Pokemon Red (USA).pdf" \
    "$R/GB/media/box2dfront/Pokemon Red (USA).png" "$R/GB/Imgs/Final Quest Vol. 1.png"
sh "$CLEAN_MEDIA" --delete "$R/GB" > /dev/null
check "a hidden game's cover, manual and media stay" \
    test -f "$R/GB/Imgs/Pokemon Red (USA).png" -a -f "$R/GB/Manuals/Pokemon Red (USA).pdf" -a -f "$R/GB/media/box2dfront/Pokemon Red (USA).png"
check "one hidden in a sub-folder, a name with a dot" test -f "$R/GB/Imgs/Final Quest Vol. 1.png"
check "a deleted game's media still go" test ! -e "$R/GB/Imgs/Mario.png"
end

# ---- Random Game: starts the game it shows when there is no recent list yet ----

begin random_game_without_recent_list
RG="$ROOT/static/packages/App/Random Game/App/RandomGamePicker/random.sh"
mkdir -p "$TMP/stub" "$TMP/Roms" "$TMP/sys/config"
sed -e "s#/mnt/SDCARD/Roms/#$TMP/Roms/#g; s#/tmp/recentlist-temp.json#$TMP/rl.tmp#; s#^sysdir=.*#sysdir=$TMP/sys#" "$RG" > "$TMP/random.sh"
printf '#!/bin/sh\nprintf "emu=Game Boy\\nlabel=Tetris\\npath=/mnt/SDCARD/Roms/GB/Tetris.gb\\nimg=\\nlaunch=/mnt/SDCARD/Emu/GB/launch.sh\\n"\n' > "$TMP/stub/randomGamePicker"
printf '#!/bin/sh\nexit 0\n' > "$TMP/stub/infoPanel"
chmod +x "$TMP"/stub/*
PATH="$TMP/stub:$PATH" sh "$TMP/random.sh" > /dev/null 2>&1
check "no recent list: random.sh ends with 0 (the game starts)" test $? -eq 0
check "the hidden recent list now has the game" grep -q '"rompath":"/mnt/SDCARD/Roms/GB/Tetris.gb"' "$TMP/Roms/recentlist-hidden.json"
PATH="$TMP/stub:$PATH" sh "$TMP/random.sh" > /dev/null 2>&1
check "the next one is added on top" test "$(wc -l < "$TMP/Roms/recentlist-hidden.json")" -eq 2
end

# ---- runtime.sh update_time: sessions cut by a power loss are dropped first ----

begin update_time_drops_open_sessions_first
echo "3.20 1.00" > "$TMP/uptime"
eval "$(extract_fn "$RUNTIME" update_time | sed "s#/mnt/SDCARD/#$TMP/sd/#g; s#/proc/uptime#$TMP/uptime#")"
for rtc in 1700000000 3; do
    (
        log() { :; }; touch() { :; }
        playActivity() { echo "playActivity $*" >> "$TMP/calls"; }
        date() { case "$1" in +%s) [ $# -eq 1 ] && echo "$rtc" ;; esac; [ "$2" = -s ] && echo "date -s" >> "$TMP/calls"; return 0; }
        sysdir=$TMP/sys
        update_time
    ) > /dev/null 2>&1
    check "clock $rtc: drop_open is the first call" test "$(head -n 1 "$TMP/calls")" = "playActivity drop_open"
    if [ $rtc -gt 15 ]; then
        check "RTC: the clock is left alone" sh -c '! grep -q "date -s" "$1"' _ "$TMP/calls"
    else
        check "no RTC: the clock is set back" grep -q "date -s" "$TMP/calls"
    fi
    rm -f "$TMP/calls"
done
unset -f update_time
end

# ---- Fable's review of the new UI (wip/new-ui) ----

begin scraper_native_b_stops_the_scraper_at_once
# B on the progress screen: the scraper gets TERM (its trap writes the Game
# Info descriptions waiting) and the menu goes on, even while the scraper
# writes nothing (a download, a quota wait): in a pipe it went on until
# its next line and died of SIGPIPE, skipping the trap.
SCRAPER_MENU="$ROOT/static/build/.tmp_update/script/scraper/menu.sh"
mkdir -p "$TMP/bin"
# the progress screen: reads up to the game, then B (not two lines: one of the
# shell's own, before the trap was set, and the scraper was stopped too soon)
printf '#!/bin/sh\nwhile read -r _l; do case $_l in "@@item "*) exit 2 ;; esac; done\nexit 2\n' > "$TMP/bin/progressUI"
{
    echo '#!/bin/sh'
    echo "trap 'echo flushed > \"$TMP/flushed\"; exit 1' TERM PIPE" # both, as the scraper's
    echo 'echo "@@item 1 Game"'
    echo 'while :; do sleep 1; done'
} > "$TMP/scraper"
chmod +x "$TMP/bin/progressUI" "$TMP/scraper"
start=$(date +%s)
(
    for f in child_pids kill_tree stop_scraper run_scraper; do
        eval "$(extract_fn "$SCRAPER_MENU" $f)"
    done
    scraper_tips() { echo "@@tip x"; }
    ui_scraper_label() { echo Test; }
    close_terminal() { echo closed > "$TMP/closed"; }
    SCRAPER_NATIVE=1 PATH="$TMP/bin:$PATH"
    run_scraper "$TMP/scraper" GB
) > /dev/null 2>&1 &
rs_pid=$!
n=0
while kill -0 $rs_pid 2> /dev/null && [ $n -lt 40 ]; do sleep 0.5; n=$((n + 1)); done
kill -0 $rs_pid 2> /dev/null && kill -9 $rs_pid 2> /dev/null
took=$(($(date +%s) - start))
check "back from the scraper in seconds ($took s)" test $took -le 10
check "the scraper's TERM trap ran (pending descriptions written)" test -f "$TMP/flushed"
check "stopped with B: no next source" test -f "$TMP/closed"
check "no fifo left" sh -c '! ls /tmp/scraper_progress.* > /dev/null 2>&1'
check "and when the progress screen goes away: the PIPE trap too" grep -q "HUP INT TERM PIPE" "$ROOT/static/build/.tmp_update/script/scraper/scrap_screenscraper.sh"
end

# B while a download is stuck (Wi-Fi gone): ash runs the TERM trap only once
# the command in progress ends, and run_scraper then waited for it with no
# limit, the screen gone and no key working, for as long as curl or wget
# hung. The scraper's own processes are stopped too, then the trap runs.
begin scraper_b_stops_a_stuck_download
SCRAPER_MENU="$ROOT/static/build/.tmp_update/script/scraper/menu.sh"
mkdir -p "$TMP/bin"
printf '#!/bin/sh\nwhile read -r _l; do case $_l in "@@item "*) exit 2 ;; esac; done\nexit 2\n' > "$TMP/bin/progressUI"
{
    echo '#!/bin/sh'
    echo "trap 'echo flushed > \"$TMP/flushed\"; exit 1' TERM PIPE" # both, as the scraper's
    echo 'echo "@@item 1 Game"'
    # a download that never ends, in a $(...) as the scraper's curl
    echo 'api_result=$(sleep 60)'
} > "$TMP/scraper"
chmod +x "$TMP/bin/progressUI" "$TMP/scraper"
start=$(date +%s)
(
    for f in child_pids kill_tree stop_scraper run_scraper; do
        eval "$(extract_fn "$SCRAPER_MENU" $f)"
    done
    scraper_tips() { echo "@@tip x"; }
    ui_scraper_label() { echo Test; }
    close_terminal() { echo closed > "$TMP/closed"; }
    SCRAPER_NATIVE=1 PATH="$TMP/bin:$PATH"
    run_scraper "$TMP/scraper" GB
) > /dev/null 2>&1 &
rs_pid=$!
n=0
while kill -0 $rs_pid 2> /dev/null && [ $n -lt 40 ]; do sleep 0.5; n=$((n + 1)); done
kill -0 $rs_pid 2> /dev/null && kill -9 $rs_pid 2> /dev/null
took=$(($(date +%s) - start))
check "back from the scraper in seconds, not when the download ends ($took s)" test $took -le 10
check "the scraper's TERM trap ran (pending descriptions written)" test -f "$TMP/flushed"
check "stopped with B: no next source" test -f "$TMP/closed"
end

# The same for all favorites and all consoles: they ran as "loop |
# progressUI", and B left the loop going until its stuck download ended
# (SIGPIPE at its next line, the TERM trap skipped). Now through a fifo, the
# scraper stopped with its trap, and no next game started.
begin scraper_b_stops_a_batch_stuck_download
SCRAPER_MENU="$ROOT/static/build/.tmp_update/script/scraper/menu.sh"
mkdir -p "$TMP/bin"
rm -f "$TMP/flushed" "$TMP/second"
printf '#!/bin/sh\nwhile read -r _l; do case $_l in "@@item "*) exit 2 ;; esac; done\nexit 2\n' > "$TMP/bin/progressUI"
{
    echo '#!/bin/sh'
    echo "trap 'echo flushed > \"$TMP/flushed\"; exit 1' TERM PIPE" # both, as the scraper's
    echo 'echo "@@item 1 Game"'
    echo 'api_result=$(sleep 60)'
} > "$TMP/scraper"
chmod +x "$TMP/bin/progressUI" "$TMP/scraper"
start=$(date +%s)
(
    for f in child_pids kill_tree stop_scraper run_batch_progress; do
        eval "$(extract_fn "$SCRAPER_MENU" $f)"
    done
    Test_Loop() {
        echo "@@total 2"
        "$TMP/scraper"
        echo second > "$TMP/second"
    }
    PATH="$TMP/bin:$PATH"
    run_batch_progress Favorites Test_Loop
) > /dev/null 2>&1 &
rs_pid=$!
n=0
while kill -0 $rs_pid 2> /dev/null && [ $n -lt 40 ]; do sleep 0.5; n=$((n + 1)); done
kill -0 $rs_pid 2> /dev/null && kill -9 $rs_pid 2> /dev/null
took=$(($(date +%s) - start))
check "back from the batch in seconds, not when the download ends ($took s)" test $took -le 10
check "the scraper's TERM trap ran (pending descriptions written)" test -f "$TMP/flushed"
check "no next game started after B" test ! -f "$TMP/second"
check "favorites and all consoles both go through it" sh -c 'grep -q "^        run_batch_progress Favorites Favorites_Loop\$" "$1" && grep -q "^        run_batch_progress \"All consoles\" Consoles_Loop\$" "$1" && ! grep -q "_Loop < /dev/null 2>&1 | progressUI" "$1"' _ "$SCRAPER_MENU"
end

begin scraper_native_menu_on_the_account_question
# MENU there killed the main shell while the question ran in a subshell
# ("(onerom=0; Launch_Scraping;)"), which went on to scrape over MainUI.
SCRAPER_MENU="$ROOT/static/build/.tmp_update/script/scraper/menu.sh"
q=$(sed -n '/Native_Account_Question() {/,/^    }/p' "$SCRAPER_MENU")
check "asked with -m (MENU comes back as exit 2)" sh -c 'printf "%s" "$1" | grep -q "shellect.sh -m -t \"--== ADD A SCREENSCRAPER ACCOUNT? ==--\""' _ "$q"
check "exit 2: the scraper leaves" sh -c 'printf "%s" "$1" | grep -qF "[ \$? -eq 2 ] && exit 0"' _ "$q"
end

begin menu_leaves_only_after_its_press
# keystate[MENU] == RELEASED is also the state of every idle key: as an exit
# test it closed Activity Tracker and Battery Monitor on any button.
for f in "$ROOT/src/batteryMonitorUI/batteryMonitorUI.c" "$ROOT/src/playActivityUI/playActivityUI.c"; do
    check "${f##*/}: no exit on a bare MENU == RELEASED" sh -c '! grep -qF "|| keystate[SW_BTN_MENU] == RELEASED" "$1"' _ "$f"
    check "${f##*/}: MENU's press is seen first" grep -q "menu_armed = true" "$f"
done
check "prompt: MENU's release only after its press (menu_seen)" grep -q "!menu_combo && menu_seen" "$ROOT/src/prompt/prompt.c"
end

# The scraper's sources run one after the other; each progress screen is
# told the next one enabled (progressUI -n), so its last screen says A NEXT
# / B STOP instead of "A CLOSE", which went on to the next source as if the
# scraping started over (AyeChihuahua, 4.5.1 beta 9). A single game: none.
begin scraper_next_source
SCRAPER_MENU="$ROOT/static/build/.tmp_update/script/scraper/menu.sh"
eval "$(extract_fn "$SCRAPER_MENU" scraper_next_after)"
Launchbox_enabled=true Retroarch_enabled=true
check "after ScreenScraper: LaunchBox" test "$(scraper_next_after screenscraper)" = LaunchBox
check "after LaunchBox: RetroArch" test "$(scraper_next_after launchbox)" = RetroArch
check "after RetroArch: none" test -z "$(scraper_next_after retroarch)"
Launchbox_enabled=false
check "LaunchBox off: RetroArch after ScreenScraper" test "$(scraper_next_after screenscraper)" = RetroArch
Retroarch_enabled=false
check "both off: none" test -z "$(scraper_next_after screenscraper)"
Launchbox_enabled=true
check "one game: none" test -z "$(onerom=Game.zip scraper_next_after screenscraper)"
check "run_scraper tells progressUI" grep -q 'progressUI .*\${SCRAPER_NEXT:+-n "\$SCRAPER_NEXT"}' "$SCRAPER_MENU"
unset Launchbox_enabled Retroarch_enabled
end

begin prompt_long_messages_and_long_lists
P="$ROOT/src/prompt/prompt.c"
# -m was cut at 255 bytes; the scraper's warnings run to 300+
check "the message holds 2 KB" grep -qF "char message_str[2048]" "$P"
check "and is copied to its own size" grep -qF "strncpy(message_str, value, sizeof(message_str) - 1);" "$P"
check "--index-file: the choice past 254 items" grep -qF '"--index-file"' "$P"
check "MENU written as menu (254 can be an item)" grep -qF 'fprintf(fp, "menu' "$P"
end

begin progressui_task_ends_early_and_nostop
PU="$ROOT/src/progressUI/progressUI.c"
check "an early end shows where it stopped" grep -qF '"Ended at %d of %d"' "$PU"
check "100% only when every item was reached" grep -qF "bool complete = !finished || total <= 0 || item >= total;" "$PU"
check "SIGTERM (SDL_QUIT) does not close a nostop task" grep -qF "event.type == SDL_QUIT && (!nostop || finished)" "$PU"
end

begin ota_extraction_does_not_depend_on_the_screen
OTA="$ROOT/static/build/.tmp_update/script/ota_update.sh"
ax=$(sed -n '/apply_extract() { # zip/,/^	}/p' "$OTA")
check "7z writes to a log, not into progressUI" sh -c 'printf "%s" "$1" | grep -qF "runtime.sh > /tmp/ota_7z.log 2>&1"' _ "$ax"
check "the old result removed first" sh -c 'printf "%s\n" "$1" | grep -q "rm -f /tmp/ota_7z_rc$"' _ "$ax"
check "the screen follows the log" sh -c 'printf "%s" "$1" | grep -qF "tail -c +\$((_shown + 1)) /tmp/ota_7z.log"' _ "$ax"
# Run: 7z's percentage as the bar, the file under it, not the scraper's
# FOUND / NOT FOUND / ALREADY THERE (all 0 while it worked, beta 6)
mkdir -p "$TMP/otax/bin" "$TMP/otax/sys/bin"
cat > "$TMP/otax/bin/7z" << 'EOF'
#!/bin/sh
echo "$*" > "$OTAX/args"
case "$*" in *-bsp1*)
    printf '  0%%\010\010\010\010    \010\010\010\010 35%% 120 - miyoo/app/skin/a.png'
    sleep 1
    printf '\010\010\010\010 80%% 900 - .tmp_update/bin/keymon\n'
    [ -n "$FAKE7Z_RC" ] && echo "ERROR: Disk full : miyoo/app/MainUI" ;;
esac
exit "${FAKE7Z_RC:-0}"
EOF
printf '#!/bin/sh\ncat > "%s/otax/screen"\n' "$TMP" > "$TMP/otax/sys/bin/progressUI"
chmod +x "$TMP/otax/bin/7z" "$TMP/otax/sys/bin/progressUI"
(
    OTAX="$TMP/otax" PATH="$TMP/otax/bin:$PATH" sysdir="$TMP/otax/sys" Release_Version=4.5.1-b7
    export OTAX
    eval "$ax"
    apply_extract "$TMP/otax/RedOnion.zip"
    echo "rc=$?" > "$TMP/otax/result"
) > /dev/null 2>&1
check "the extraction ends well" grep -q "^rc=0$" "$TMP/otax/result"
check "7z asked for its percentage and the files" grep -q -- "-bsp1 -bb1" "$TMP/otax/args"
check "a bar of 100 steps" grep -q "^@@total 100$" "$TMP/otax/screen"
check "35%: the file under the bar" grep -q "^@@item 36 miyoo/app/skin/a.png$" "$TMP/otax/screen"
check "80%: the next one" grep -q "^@@item 81 .tmp_update/bin/keymon$" "$TMP/otax/screen"
check "done: the bar full" grep -q "^@@item 101 Done$" "$TMP/otax/screen"
(
    OTAX="$TMP/otax" PATH="$TMP/otax/bin:$PATH" sysdir="$TMP/otax/sys" Release_Version=4.5.1-b7 FAKE7Z_RC=2
    export OTAX FAKE7Z_RC
    eval "$ax"
    apply_extract "$TMP/otax/RedOnion.zip"
    echo "rc=$?" > "$TMP/otax/result"
) > /dev/null 2>&1
check "7z's error shown in the log box" grep -q "^ERROR: Disk full : miyoo/app/MainUI$" "$TMP/otax/screen"
check "a failed extraction: 7z's result, the bar not filled" sh -c 'grep -q "^rc=2$" "$1/result" && ! grep -q "^@@item 101" "$1/screen"' _ "$TMP/otax"
check "no temporary files left" sh -c '! ls /tmp/ota_7z.log /tmp/ota_7z_rc > /dev/null 2>&1'
PU="$ROOT/src/progressUI/progressUI.c"
check "progressUI: the counts only for the scraper (-c) or once one came" grep -qF "static bool counts = false;" "$PU"
check "without counts: DONE, ELAPSED and TIME LEFT" sh -c 'grep -qF "panel(c, 20, 192, \"DONE\"" "$1" && grep -qF "\"ELAPSED\"" "$1"' _ "$PU"
check "the scraper's screens ask for the counts (run_scraper, run_batch_progress)" test "$(grep -c 'progressUI -t Scraper -i image -c ' "$ROOT/static/build/.tmp_update/script/scraper/menu.sh")" -eq 2
check "no terminal lines in the native download" grep -qF 'if [ -z "$OTA_NATIVE" ]; then' "$OTA"
end

begin install_tips_in_a_random_order
# The tips come in a new random order at each installation (the logo and
# the welcome first); the installer's last screen goes on in the same order.
IUI="$ROOT/src/installUI/installUI.c"
INS="$ROOT/static/dist/miyoo/app/.tmp_update/install.sh"
check "the order is shuffled from a seed" grep -q "static void buildSlideOrder(int num_slides, unsigned int seed)" "$IUI"
check "the seed is kept with the position" grep -qF 'config_setNumber("slideSeed", seed);' "$IUI"
check "each installation starts a new order (both places)" test "$(grep -c 'rm -f $sysdir/config/currentSlide $sysdir/config/slideSeed' "$INS")" -eq 2
check "the dots are drawn by installUI, not in the pictures" grep -q "draw_dots(&c, current_slide);" "$IUI"
end

begin themes_previews_any_png_and_bicubic
# Paletted previews (PAC-MIYOO, Super Onion Entertainment System) were black:
# SoftStretch needs one format on both sides. Now any PNG is blitted to
# 32-bit first, and scaled with a bicubic filter (robcodedev).
TS="$ROOT/src/themeSwitcher/themeSwitcher.c"
check "no SoftStretch on the preview any more" sh -c '! grep -q "SDL_SoftStretch(preview" "$1"' _ "$TS"
check "the preview is blitted to 32-bit first" grep -qF "SDL_BlitSurface(preview, NULL, rgb, NULL);" "$TS"
check "scaled with Catmull-Rom (a = -0.5)" grep -qF "const float a = -0.5f;" "$TS"
end

begin backup_on_the_progress_screen
# robcodedev: a progress meter in Backup. With BACKUP_PROGRESS (the app's
# screens) 7z runs on progressUI: its percentage as the bar, the file under
# it; the result and the log are as before, and without it nothing changes.
mkdir -p "$TMP/bin" "$TMP/sd/Saves/CurrentProfile/saves"
echo data > "$TMP/sd/Saves/CurrentProfile/saves/a.srm"
# 7z as p7zip draws its progress: the line redrawn with backspaces
cat > "$TMP/bin/fake7z" << 'EOF'
#!/bin/sh
echo "$*" >> "$FAKE_ARGS"
case "$*" in *-bsp1*)
    printf '  0%%\010\010\010\010    \010\010\010\010 40%% 1 + Saves/CurrentProfile/saves/a.srm'
    sleep 1
    printf '\010\010\010\010 90%% 2 + system.json\n' ;;
esac
for a; do case $a in *.part) echo zip > "$a" ;; esac; done
exit "${FAKE7Z_RC:-0}"
EOF
printf '#!/bin/sh\ncat >> "%s/screen"\n' "$TMP" > "$TMP/bin/progressUI"
chmod +x "$TMP/bin/fake7z" "$TMP/bin/progressUI"
(
    BACKUP_SD="$TMP/sd" BACKUP_NO_MAIN=1 BACKUP_7Z="$TMP/bin/fake7z"
    export BACKUP_SD BACKUP_NO_MAIN BACKUP_7Z FAKE_ARGS="$TMP/args" PATH="$TMP/bin:$PATH"
    . "$ROOT/static/packages/App/Backup (Saves and settings)/App/Backup/launch.sh"
    LOG=$TMP/log
    free_kb() { echo 999999; }
    BACKUP_PROGRESS=1 BACKUP_TITLE="Backing up your saves and settings"
    make_backup ""
    echo "rc=$? file=${BACKUP_FILE##*/}" > "$TMP/result"
    BACKUP_PROGRESS=
    make_backup _plain
    echo "rc=$?" >> "$TMP/result"
) > /dev/null 2>&1
check "the backup is made ($(head -n 1 "$TMP/result"))" grep -q "^rc=0 file=RedOnion_backup_" "$TMP/result"
check "the title on the progress screen" grep -q "^@@title Backing up your saves and settings$" "$TMP/screen"
check "percentages as the bar, the file under it" grep -q "^@@item 41 Saves/CurrentProfile/saves/a.srm$" "$TMP/screen"
check "the next one too" grep -q "^@@item 91 system.json$" "$TMP/screen"
check "done: the bar full" grep -q "^@@item 101 Done$" "$TMP/screen"
check "cannot be cut, closes by itself" sh -c 'grep -q "^@@nostop$" "$1" && grep -q "^@@autoclose$" "$1"' _ "$TMP/screen"
check "7z's output still in the log" grep -q "system.json" "$TMP/log"
check "without the screen: as before (-bd, no progress)" sh -c 'sed -n 3p "$1" | grep -q -- " -bd$"' _ "$TMP/args"
check "read back on the progress screen too" grep -q "^@@title Checking the backup$" "$TMP/screen"
check "and the second backup made too" grep -q "^rc=0$" "$TMP/result"
check "no temporary files left" sh -c '! ls /tmp/backup_7z.log /tmp/backup_7z_rc > /dev/null 2>&1'
end

# ---- the filter's own rows out of the game lists (UI review, 4.5.1) ----

if ! command -v python3 > /dev/null 2>&1 || ! python3 -c 'import sqlite3' 2> /dev/null; then
    skip glo_filter_rows_dropped "python3 with sqlite3"
else
begin glo_filter_rows_dropped
# "~Filter", "~Refresh roms" and "~Clear filter" are commands of the old
# List shortcuts app; a set filter keeps "~Filter: keyword", its mark.
for fn in filter_drop_rows clear_filter filter_roms; do
    eval "$(extract_fn "$GLO" $fn)"
done
log() { :; }
sqlite3() { python3 -c 'import sqlite3,sys; c=sqlite3.connect(sys.argv[1]); c.executescript(sys.argv[2]); c.commit()' "$@"; }
rows() { python3 -c 'import sqlite3,sys; print("|".join(r[0] for r in sqlite3.connect(sys.argv[1]).execute("SELECT disp FROM GBA_roms ORDER BY id")))' "$TMP/Roms/GBA/GBA_cache6.db"; }
newdb() { # rows: disp=path ...
    rm -f "$TMP/Roms/GBA/GBA_cache6.db"
    sqlite3 "$TMP/Roms/GBA/GBA_cache6.db" "CREATE TABLE GBA_roms (id INTEGER PRIMARY KEY AUTOINCREMENT, disp TEXT, path TEXT);"
    for r; do
        sqlite3 "$TMP/Roms/GBA/GBA_cache6.db" "INSERT INTO GBA_roms (disp, path) VALUES ('${r%%=*}', '${r#*=}');"
    done
}
emupath=$TMP/Emu/GBA
romroot=$TMP/Roms/GBA
mkdir -p "$emupath" "$romroot"
R=$romroot
# clearing a filter: the tool put "~Filter" and "~Refresh roms" back
filter() { :; }
newdb "Zelda=$R/Zelda.gba" "~Filter=$R/~Filter.miyoocmd" "~Refresh roms=$R/~Refresh roms.miyoocmd"
clear_filter
check "cleared: the tool's rows dropped, the games stay" test "$(rows)" = "Zelda"
# setting one: its mark stays, Clear filter and Refresh roms go
filter() { echo zelda > "$emupath/active_filter"; : > "$romroot/~Clear filter.miyoocmd"; }
newdb "Zelda=$R/Zelda.gba" "~Filter: zelda=$R/~Filter.miyoocmd" "~Clear filter=$R/~Clear filter.miyoocmd" "~Refresh roms=$R/~Refresh roms.miyoocmd"
filter_roms
check "set: the ~Filter: keyword row stays, the others go" test "$(rows)" = "Zelda|~Filter: zelda"
check "set: its Clear filter command removed (GLO's Clear filter clears it)" test ! -e "$romroot/~Clear filter.miyoocmd"
# the keyboard left empty or cancelled with no filter: as cleared
rm -f "$emupath/active_filter"
filter() { :; }
newdb "Zelda=$R/Zelda.gba" "~Filter=$R/~Filter.miyoocmd" "~Refresh roms=$R/~Refresh roms.miyoocmd"
filter_roms
check "no filter after the keyboard: as cleared" test "$(rows)" = "Zelda"
# a game whose name starts with ~ is a game, not a command
newdb "~Filter=$R/~Filter.gba" "~Refresh roms=$R/~Refresh roms.zip"
clear_filter
check "a game named like a command stays (not a .miyoocmd)" test "$(rows)" = "~Filter|~Refresh roms"
# the List shortcuts app still installed: its rows stay
: > "$romroot/~Filter.miyoocmd"
newdb "Zelda=$R/Zelda.gba" "~Filter=$R/~Filter.miyoocmd" "~Refresh roms=$R/~Refresh roms.miyoocmd"
clear_filter
check "the app still installed: nothing dropped" test "$(rows)" = "Zelda|~Filter|~Refresh roms"
rm -f "$romroot/~Filter.miyoocmd"
# no cache: nothing to do
rm -f "$TMP/Roms/GBA/GBA_cache6.db"
( clear_filter ); rc=$?
check "no cache: nothing done, no error" test $rc -eq 0 -a ! -e "$TMP/Roms/GBA/GBA_cache6.db"
unset -f sqlite3 rows newdb filter log filter_drop_rows clear_filter filter_roms
end
fi

begin migration_removes_list_shortcuts
# Installed: filters set are cleared first (the uninstall drops the rows
# that mark them), then its uninstall, then the app is gone.
MIG31="$ROOT/static/build/.tmp_update/script/migration/00031_remove_list_shortcuts.sh"
mkdir -p "$TMP/sd/App/Filter" "$TMP/sd/Emu/GBA" "$TMP/sd/Emu/SNES" "$TMP/sd/RApp/PS" "$TMP/sd/.tmp_update/bin"
echo zelda > "$TMP/sd/Emu/GBA/active_filter"
echo ff > "$TMP/sd/RApp/PS/active_filter"
printf '#!/bin/sh\necho "$*" >> "%s/calls"\n' "$TMP" > "$TMP/sd/.tmp_update/bin/filter"
chmod +x "$TMP/sd/.tmp_update/bin/filter"
SDROOT="$TMP/sd" sh "$MIG31"
check "the set filters cleared, then the uninstall" test "$(tr '\n' '|' < "$TMP/calls")" = "clear_filter $TMP/sd/Emu/GBA|clear_filter $TMP/sd/RApp/PS|uninstall_filter|"
check "the app removed" test ! -e "$TMP/sd/App/Filter"
rm -f "$TMP/calls"
SDROOT="$TMP/sd" sh "$MIG31"; rc=$?
check "not installed: nothing done" test $rc -eq 0 -a ! -e "$TMP/calls"
# The uninstall failed (a filter that cannot run): its command files and
# rows go anyway, the games' rows stay.
mkdir -p "$TMP/sd/App/Filter" "$TMP/sd/Roms/GBA" "$TMP/sd/Roms/SNES"
printf '#!/bin/sh\nexit 139\n' > "$TMP/sd/.tmp_update/bin/filter"
touch "$TMP/sd/Roms/GBA/~Filter.miyoocmd" "$TMP/sd/Roms/GBA/~Refresh roms.miyoocmd" "$TMP/sd/Roms/GBA/zelda.gba"
printf '#!/bin/sh\necho "$*" >> "%s/sql"\n' "$TMP" > "$TMP/sqlite3"
chmod +x "$TMP/sqlite3"
echo x > "$TMP/sd/Roms/GBA/GBA_cache6.db"
SDROOT="$TMP/sd" PATH="$TMP:$PATH" sh "$MIG31"
check "uninstall failed: its command files removed" test ! -e "$TMP/sd/Roms/GBA/~Filter.miyoocmd" -a ! -e "$TMP/sd/Roms/GBA/~Refresh roms.miyoocmd"
check "a game stays" test -e "$TMP/sd/Roms/GBA/zelda.gba"
check "their rows only, and only in that list" sh -c "test \"\$(wc -l < '$TMP/sql')\" -eq 1 && grep -q 'GBA_cache6.db DELETE FROM \"GBA_roms\" WHERE path LIKE .%.miyoocmd. AND disp IN' '$TMP/sql'"
check "the app removed all the same" test ! -e "$TMP/sd/App/Filter"
check "the package is no longer built" sh -c "! grep -q 'List shortcuts (Filter+Refresh)/App/Filter' '$ROOT/Makefile' && grep -q 'rm -rf \$(BUILD_DIR)/App/Filter' '$ROOT/Makefile' && test ! -e '$ROOT/static/packages/App/List shortcuts (Filter+Refresh)'"
end

begin clock_unhandled_key_keeps_the_redraw
check "the default case does not clear dirty" sh -c '! sed -n "/default:/,/break;/p" "$1" | grep -q "dirty = false"' _ "$ROOT/src/clock/main.c"
check "dirty is cleared only after drawing" test "$(grep -c "dirty = false" "$ROOT/src/clock/main.c")" -eq 1
end

# ---- "Wi-Fi" in Open MainUI's Settings (robcodedev, 28/11: the label comes
# from the translation files, "131": "WIFI"; RedOnion writes Wi-Fi) ----

begin lang_wifi_label
for f in "$ROOT"/static/build/miyoo/app/lang/*.lang; do
    check "${f##*/}: \"131\" is Wi-Fi" grep -Eq '^[[:space:]]*"131": "Wi-Fi",$' "$f"
done
# The netplay scripts' panels, left out of a6adab48
for f in "$ROOT"/static/build/.tmp_update/script/netplay/easy-netplay_server_pokemon.sh \
    "$ROOT"/static/build/.tmp_update/script/netplay/standard-netplay.sh; do
    check "${f##*/}: Wi-Fi on its panels" sh -c '! grep -E "build_infoPanel_and_log .*(WIFI|Wifi|WiFi)" "$1"' _ "$f"
done
end

# Messages in sentence case, capitals only for footer words and titles
# (RedOnion UI guide; examples sent to robcodedev, 28/11)
begin lang_en_sentence_case
EN="$ROOT/static/build/miyoo/app/lang/en.lang"
check "139: Reset Bluetooth service" grep -q '^	"139": "Reset Bluetooth service",$' "$EN"
check "142: Bluetooth not ready" grep -q '^	"142": "Bluetooth not ready",$' "$EN"
check "154: no capital in the middle of the sentence" grep -q '^	"154": "Could not connect.\\nCheck the password\\nor restart the router.",$' "$EN"
# Open MainUI 1.2.0 spells them so in its built-in English (robcodedev)
check "417: Previous session" grep -q '^	"417": "Previous session",$' "$EN"
check "418: Auto save" grep -q '^	"418": "Auto save",$' "$EN"
end

# Open MainUI 1.2.2: its new texts in every language, and 78 a plain note,
# since it is also under the question of Hide.
begin lang_open_mainui_122_texts
for LANG_FILE in "$ROOT"/static/build/miyoo/app/lang/*.lang; do
    LANG_NAME=${LANG_FILE##*/}
    for TEXT_ID in 419 420 421 422 424 425 426; do
        check "$LANG_NAME: $TEXT_ID" grep -q "^[[:space:]]*\"$TEXT_ID\": \"[^\"\\\\]*[^ \"\\\\]\",*\$" "$LANG_FILE"
    done
    check "$LANG_NAME: 423 on two lines" grep -q '^[[:space:]]*"423": "[^"\\]*[^"\\]\\n[^"\\]*[^"\\]",$' "$LANG_FILE"
    check "$LANG_NAME: 78 does not speak of clearing a list" sh -c '[ "$(grep -c "^[[:space:]]*\"78\": .*\(aus dieser\|Limpiar rec\|Limpar rec\|Effacer la liste\|da questa lista\|清除最近\|Ачысціць\)" "$1")" -eq 0 ]' _ "$LANG_FILE"
done
end

# Settings icons a theme lacks: made by themeSettingsIcons when a theme is
# applied, not by Open MainUI (robcodedev, 28/11). The program itself is
# tested in test_theme_settings_icons.c.
# Tweaks > Look > Hints and notes > Notes under the list: the note box can be turned
# off (config/.tweaksNoteBoxOff); on by default, as since beta 6 (Amiga500).
begin tweaks_note_box_optional
LR="$ROOT/src/common/theme/render/list.h"
TM="$ROOT/src/tweaks/menus.h"
check "the box is drawn only when it is on" grep -q 'if (_list_note_box && list_small && !params.stretch_y' "$LR"
check "on unless the flag is there" grep -q 'theme_listSetNoteBox(!config_flag_get(".tweaksNoteBoxOff"));' "$ROOT/src/tweaks/tweaks.c"
check "the option writes the flag and applies it at once" sh -c "sed -n '/^void action_setNoteBox/,/^}/p' '$ROOT/src/tweaks/actions.h' | grep -q 'config_flag_set(\".tweaksNoteBoxOff\", !on);' && sed -n '/^void action_setNoteBox/,/^}/p' '$ROOT/src/tweaks/actions.h' | grep -q 'theme_listSetNoteBox(on);'"
check "shown in Hints and notes, from the flag" sh -c "sed -n '/^void menu_hintsNotes(/,/^}/p' '$TM' | grep -A3 '\"Notes under the list\"' | grep -q 'value = !config_flag_get(\".tweaksNoteBoxOff\")'"
end

# The note box's type: 18 (16 was too small), two lines in its 50 px
begin tweaks_note_box_type_size
LR="$ROOT/src/common/theme/render/list.h"
check "the note box's font is 18" grep -q '_list_note_font = theme_loadFont(theme()->path, theme()->list.font, 18);' "$LR"
check "the box is still 50 px high (two lines of 18 take 44)" grep -q 'SDL_Rect box = {12.0 \* g_scale, 366.0 \* g_scale, params.dim.w - 24.0 \* g_scale, 50.0 \* g_scale};' "$LR"
end

# A wrapped dialog's paragraphs (the SELECT notes in Tweaks) as far apart
# as its title from its text, not a whole empty line of text
begin dialog_paragraph_gap
TB="$ROOT/src/common/theme/render/textbox.h"
check "an empty line leaves the gap set for the call" grep -q 'int paragraph_spacing = _textbox_paragraph > 0 ? _textbox_paragraph : (int)(0.5 \* font_lineskip);' "$TB"
check "the wrapped textbox sets it to TEXTBOX_PARAGRAPH_GAP" sh -c "sed -n '/^SDL_Surface \*theme_textboxSurfaceWrap/,/^}/p' '$TB' | grep -q '_textbox_paragraph = TEXTBOX_PARAGRAPH_GAP \* g_scale;'"
check "and back to the default after" sh -c "sed -n '/^SDL_Surface \*theme_textboxSurfaceWrap/,/^}/p' '$TB' | grep -q '_textbox_paragraph = 0;'"
end

# The SELECT window's title on the left like its text, 4 px further from it
begin dialog_info_title_left
DG="$ROOT/src/common/theme/render/dialog.h"
check "the title is not centred" sh -c "! grep -q '(inner_w - title->w) / 2' '$DG'"
check "it starts where the text does" grep -q 'SDL_Rect r = {box.x + pad, y};' "$DG"
check "an info note's title 14 px from its text, others 10" grep -q 'int title_gap = (_dialog_wrap ? 14.0 : 10.0) \* g_scale;' "$DG"
check "the box is measured with the same gap" grep -q 'int box_h = pad + (title ? title->h + title_gap : 0)' "$DG"
check "and the text placed with it" grep -q 'y += title->h + title_gap;' "$DG"
end

# The SELECT window's text in the list font, plain (the title font is bold
# italic on Silky; the LIST resource is bold)
begin dialog_info_text_plain
TB="$ROOT/src/common/theme/render/textbox.h"
fn=$(sed -n '/^SDL_Surface \*theme_textboxSurfaceWrap/,/^}/p' "$TB")
check "starts from the list font at its size" sh -c "printf '%s' \"\$1\" | grep -q 'plain = theme_loadFont(theme()->path, theme()->list.font, size);'" _ "$fn"
check "smaller sizes from the same font" sh -c "printf '%s' \"\$1\" | grep -q 'theme_loadFont(theme()->path, theme()->list.font, size);'" _ "$fn"
check "not the title font" sh -c "! printf '%s' \"\$1\" | grep -qF -e 'theme()->title.font' -e 'resource_getFont(TITLE)'" _ "$fn"
check "not the bold LIST resource" sh -c "! printf '%s' \"\$1\" | grep -q 'resource_getFont(LIST)'" _ "$fn"
end

# The selected row as high with the note box (rows of 50) as without (rows of
# 56, pill 3 px in at the top and bottom): 50 px on every page
begin list_pill_height_with_note
LR="$ROOT/src/common/theme/render/list.h"
check "rows of 50 with the note box" sh -c "grep -A2 'if (with_note) {' '$LR' | grep -q 'item_bg_size.h = 50.0 \* g_scale;'"
check "small rows of 56 otherwise" grep -q 'item_bg_size = {0, 0, params.dim.w, (list_small ? 56.0 : 90.0) \* g_scale};' "$LR"
check "the pill fills a 50 px row, 3 px in on a 56 px one" grep -q 'vpad = with_note ? 0 : 3.0 \* g_scale;' "$LR"
check "pill height is the row minus the gaps" grep -q 'params.dim.w - 2 \* inset, item_bg_size.h - 2 \* vpad};' "$LR"
end

# The new look's rounded shapes (switches, selection, dialogs) with smooth
# corners: their edge pixels blended by coverage (round_aa.h, unit tested)
begin round_shapes_smooth
UH="$ROOT/src/common/theme/render/unified.h"
fn=$(sed -n '/^static inline void ui_fillRoundRect/,/^}/p' "$UH")
check "unified.h uses round_aa.h" grep -q '#include "round_aa.h"' "$UH"
check "the corners blended by their coverage" sh -c "printf '%s' \"\$1\" | grep -q 'int cov = roundAA_coverage(r.w, r.h, radius, x, y);'" _ "$fn"
check "on 32-bit surfaces" sh -c "printf '%s' \"\$1\" | grep -q 'screen->format->BytesPerPixel == 4'" _ "$fn"
check "all four corners" test "$(printf '%s' "$fn" | grep -c 'ui_blendPixel(screen, ')" -eq 4
end

# ---- screen_recorder.sh: a recording follows the screen mode (#353) ----
REC="$ROOT/static/build/.tmp_update/script/screen_recorder.sh"
for fn in ffmpeg_running fb_geometry start_ffmpeg stop_ffmpeg_wait follow_geometry rec_profile rec_fps rec_size rec_output_args; do
    eval "$(extract_fn "$REC" $fn)"
done

# The red recording icon: imgpop (a prebuilt) draws at fixed 640x480
# places, so on a 752x560 panel (Mini v4, Mini Flip) it was never seen
# (zazzagone). Not started there; Tweaks does not offer the option.
begin recorder_indicator_only_on_640x480
W="$TMP/recind"; mkdir -p "$W/bin"
printf '#!/bin/sh\necho "$*" >> "%s/calls"\n' "$W" > "$W/bin/imgpop"
chmod +x "$W/bin/imgpop"
run_ind() { # resolution file content (empty: no file), model (empty: no file)
    rm -f "$W/calls" "$W/res" "$W/model"
    [ -n "$1" ] && echo "$1" > "$W/res"
    [ -n "$2" ] && printf '%s' "$2" > "$W/model"
    (
        eval "$(extract_fn "$REC" indicator_fits)" 2> /dev/null
        eval "$(extract_fn "$REC" show_indicator)"
        PATH="$W/bin:$PATH" screen_resolution_file="$W/res" device_model_file="$W/model" rec_icon=icon.png
        show_indicator
        wait
    )
}
run_ind 752x560
check "752x560: no icon drawn" test ! -s "$W/calls"
run_ind 640x480
check "640x480: drawn as before" grep -q "^10000 0 icon.png 155 442$" "$W/calls"
run_ind ""
check "no resolution file: 640x480, drawn" test -s "$W/calls"
run_ind 640x480 285
check "Mini Flip (285) with a 640x480 file: no icon (Machiavallian)" test ! -s "$W/calls"
run_ind 640x480 354
check "Mini Plus: drawn" test -s "$W/calls"
check "Tweaks offers the option only on a 640-wide panel, not on the Flip" sh -c 'grep -A2 "^        if (DISPLAY_WIDTH == 640 && DEVICE_ID != MIYOO285)$" "$1" | grep -q list_addItemWithInfoNote && grep -A4 "^        if (DISPLAY_WIDTH == 640 && DEVICE_ID != MIYOO285)$" "$1" | grep -q "Indicator icon"' _ "$ROOT/src/tweaks/menus.h"
end

begin recorder_reads_the_framebuffer_geometry
sysdir=$TMP
mkdir -p "$sysdir/bin"
printf '#!/bin/sh\necho "752x560 virtual 752x1120 bpp 32 line_length 3008 pages 2"\n' > "$sysdir/bin/fbmode"
chmod +x "$sysdir/bin/fbmode"
check "size, depth and line length from fbmode --probe" test "$(fb_geometry)" = "752x560 32 3008"
rm "$sysdir/bin/fbmode"
fbset() { printf 'mode "640x480-60"\n    geometry 640 480 640 960 32\nendmode\n'; }
check "without fbmode, from fbset" test "$(fb_geometry)" = "640x480 32"
unset -f fbset
end

begin recorder_new_file_never_overwrites
cd "$TMP" || exit 1
date() { echo 20261128170000; }
ffmpeg() { for a; do last=$a; done; : > "$last"; }
start_ffmpeg; wait
start_ffmpeg; wait
start_ffmpeg; wait
check "first file named after the time" test -f 20261128170000.mp4
check "a second one in the same second gets _2" test -f 20261128170000_2.mp4
check "and a third _3" test -f 20261128170000_3.mp4
unset -f date ffmpeg
cd "$ROOT" || exit 1
end

# follow_geometry with its helpers replaced: fb_geometry answers from a list
# (one reading per call, in a subshell, so counted in a file), sleep counts
# the rounds and ends the recording after the last one.
rec_follow() { # readings... ; sets $restarts and $stops
    active_file=$TMP/active; lock_file=$TMP/lock; follow_pid_file=$TMP/follow.pid
    rec_cpu_keep() { :; }
    : > "$active_file"
    printf '%s\n' "$@" > "$TMP/readings"
    echo 0 > "$TMP/n"
    : > "$TMP/calls"
    fb_geometry() {
        n=$(($(cat "$TMP/n") + 1)); echo $n > "$TMP/n"
        sed -n "${n}p" "$TMP/readings"
    }
    ffmpeg_running() { return 0; }
    stop_ffmpeg_wait() { echo stop >> "$TMP/calls"; }
    start_ffmpeg() { echo start >> "$TMP/calls"; }
    sleep() { [ "$(cat "$TMP/n")" -ge "$(wc -l < "$TMP/readings")" ] && rm -f "$active_file"; return 0; }
    follow_geometry
    restarts=$(grep -c start "$TMP/calls")
    stops=$(grep -c stop "$TMP/calls")
    unset -f fb_geometry ffmpeg_running stop_ffmpeg_wait start_ffmpeg sleep rec_cpu_keep
}

begin recorder_restarts_once_on_a_mode_change
# start 640, two rounds alike, the game at 752 (read twice: settled), stays
rec_follow "640x480 32 2560" "640x480 32 2560" "640x480 32 2560" \
    "752x560 32 3008" "752x560 32 3008" "752x560 32 3008" "752x560 32 3008"
check "the file closed once" test "$stops" -eq 1
check "and a new one started once" test "$restarts" -eq 1
end

begin recorder_ignores_an_unsettled_reading
# 752 for one reading only, then back: no new file
rec_follow "640x480 32 2560" "752x560 32 3008" "640x480 32 2560" "640x480 32 2560"
check "nothing restarted" test "$restarts" -eq 0
end

begin recorder_follows_there_and_back
rec_follow "640x480 32 2560" "752x560 32 3008" "752x560 32 3008" \
    "640x480 32 2560" "640x480 32 2560"
check "one file for the game, one after it" test "$restarts" -eq 2
end

begin recorder_leaves_it_to_a_toggle_in_progress
active_file=$TMP/active; lock_file=$TMP/lock
: > "$lock_file"
rec_follow "640x480 32 2560" "752x560 32 3008" "752x560 32 3008"
check "no restart while the lock is held" test "$restarts" -eq 0
rm -f "$lock_file"
end

begin recorder_follower_started_and_lock_free
check "a recording starts the follower" grep -q '"$sysdir/script/screen_recorder.sh" follow </dev/null >/dev/null 2>&1 &' "$REC"
check "the follower does not take the toggle's lock at start" grep -q 'if \[ "$1" != "follow" \]; then' "$REC"
check "toggle starts ffmpeg through start_ffmpeg" sh -c "sed -n '/^toggle_ffmpeg() {/,/^}/p' '$REC' | grep -q '^        start_ffmpeg$'"
end

# Recording profiles and frame rate (robcodedev's measurements): the
# original recorder captured ~9.6 frames a second, 60-70 % of the video's
# frames being copies. Tweaks > Screen recorder > Profile / Frame rate.
begin recorder_profiles_and_frame_rate
sysdir=$TMP
mkdir -p "$TMP/config"
check "no setting: Native fast" test "$(rec_profile)" = 1
for p in 0 1 2 3; do
    echo $p > "$TMP/config/recProfile"
    check "profile $p kept" test "$(rec_profile)" = $p
done
echo 7 > "$TMP/config/recProfile"
check "a damaged setting: Native fast" test "$(rec_profile)" = 1
check "Auto: High quality 25 fps" test "$(rec_fps 0)" = 25
check "Auto: Native fast 15 fps" test "$(rec_fps 1)" = 15
check "Auto: Balanced 20 fps" test "$(rec_fps 2)" = 20
check "Auto: Performance 25 fps" test "$(rec_fps 3)" = 25
echo 30 > "$TMP/config/recFps"
check "a chosen rate wins over the profile's" test "$(rec_fps 1)" = 30
echo 0 > "$TMP/config/recFps"
check "0 is Auto" test "$(rec_fps 2)" = 20
echo 12 > "$TMP/config/recFps"
check "an unknown rate is Auto" test "$(rec_fps 1)" = 15
check "Balanced: 75 % of 640x480" test "$(rec_size 2 "640x480 32 2560")" = 480:360
check "Performance: half of 640x480" test "$(rec_size 3 "640x480 32 2560")" = 320:240
check "Balanced on 752x560, even" test "$(rec_size 2 "752x560 32 3008")" = 564:420
check "Performance on 752x560" test "$(rec_size 3 "752x560 32 3008")" = 376:280
G="640x480 32 2560"
check "High quality" test "$(rec_output_args 0 "$G")" = "-fps_mode passthrough -vf vflip,hflip,format=yuv420p -c:v libx264 -preset ultrafast -tune zerolatency -threads 2 -crf 23"
check "Native fast" test "$(rec_output_args 1 "$G")" = "-fps_mode passthrough -vf vflip,hflip,format=yuv420p -c:v libx264 -preset ultrafast -tune zerolatency -threads 1 -qp 28 -x264-params me=dia:subme=0:merange=4"
check "Balanced: scaled before the turn" test "$(rec_output_args 2 "$G")" = "-fps_mode passthrough -vf scale=480:360,vflip,hflip,format=yuv420p -c:v libx264 -preset ultrafast -tune zerolatency -threads 1 -qp 28 -x264-params me=dia:subme=0:merange=4"
check "Performance" test "$(rec_output_args 3 "$G")" = "-fps_mode passthrough -vf scale=320:240,vflip,hflip,format=yuv420p -c:v libx264 -preset ultrafast -tune zerolatency -threads 1 -qp 30 -x264-params me=dia:subme=0:merange=4"
# start_ffmpeg: the rate at the input (capture), the options after it
rm -f "$TMP/config/recFps"; echo 2 > "$TMP/config/recProfile"
cd "$TMP" || exit 1
fb_geometry() { echo "640x480 32 2560"; }
date() { echo 20261201170000; }
ffmpeg() { echo "$*" > "$TMP/args"; }
eval "$(extract_fn "$REC" start_ffmpeg)" # rec_follow's stand-in removed it
start_ffmpeg; wait
check "ffmpeg: the profile's rate at the input, its options after" test "$(cat "$TMP/args")" = "-f fbdev -nostdin -framerate 20 -i /dev/fb0 -fps_mode passthrough -vf scale=480:360,vflip,hflip,format=yuv420p -c:v libx264 -preset ultrafast -tune zerolatency -threads 1 -qp 28 -x264-params me=dia:subme=0:merange=4 20261201170000.mp4"
check "no bitrate cap any more" sh -c '! grep -q maxrate "$1"' _ "$REC"
unset -f fb_geometry date ffmpeg
eval "$(extract_fn "$REC" fb_geometry)"
cd "$ROOT" || exit 1
end

# CPU boost: 1600 MHz while recording, kept when a game sets its own clock,
# then back to what the system or the game asked for last.
begin recorder_cpu_boost
REC="$ROOT/static/build/.tmp_update/script/screen_recorder.sh"
for fn in rec_boost_on rec_cpu_overridden rec_cpu_faster rec_cpu_boost rec_cpu_keep rec_cpu_restore stop_follower; do
    eval "$(extract_fn "$REC" $fn)"
done
sysdir=$TMP; mkdir -p "$TMP/config"
rec_cpu_file=$TMP/cpu; gov_file=$TMP/gov; active_file=$TMP/active; follow_pid_file=$TMP/follow.pid
# cpuclock: prints the clock, or sets it (userspace) as the real one does
echo 1200 > "$TMP/mhz"
cpuclock() {
    [ -f "$TMP/unsupported" ] && { echo "This tool is only for Miyoo Mini"; return 1; }
    if [ $# -eq 1 ]; then echo userspace > "$gov_file"; echo "$1" > "$TMP/mhz"; echo "$1"; return 0; fi
    cat "$TMP/mhz"
}
echo ondemand > "$gov_file"
rec_cpu_boost
check "boost: 1600 MHz" test "$(cat "$TMP/mhz")" = 1600
check "boost: what was there kept" test "$(cat "$rec_cpu_file")" = "ondemand 1200"
: > "$active_file"
rec_cpu_keep
check "nobody changed it: left alone" test "$(cat "$rec_cpu_file")" = "ondemand 1200"
# a game starts and sets its clock
echo userspace > "$gov_file"; echo 1300 > "$TMP/mhz"
rec_cpu_keep
check "a game's clock: boosted again" test "$(cat "$TMP/mhz")" = 1600
check "and the game's clock is the one to go back to" test "$(cat "$rec_cpu_file")" = "userspace 1300"
rec_cpu_restore
check "stop: the game's clock" test "$(cat "$TMP/mhz")" = 1300
check "the saved state removed" test ! -e "$rec_cpu_file"
# back to a governor
echo ondemand > "$gov_file"; echo 1200 > "$TMP/mhz"
rec_cpu_boost
echo ondemand > "$gov_file"
rec_cpu_keep
check "the governor set back by the system: boosted again" test "$(cat "$TMP/mhz")" = 1600
rec_cpu_restore
check "stop: the governor back" test "$(cat "$gov_file")" = ondemand
# recording stopped meanwhile: no boost again
rec_cpu_boost
rm -f "$active_file"
echo ondemand > "$gov_file"; echo 1200 > "$TMP/mhz"
rec_cpu_keep
check "stopped: not boosted again" test "$(cat "$TMP/mhz")" = 1200
rm -f "$rec_cpu_file"
# boost off: the clock is not touched
: > "$TMP/config/.recCpuBoostOff"
rec_cpu_boost
check "off: not touched" test "$(cat "$TMP/mhz")" = 1200
check "off: nothing to restore" test ! -e "$rec_cpu_file"
rec_cpu_restore
check "off: restore does nothing" test "$(cat "$gov_file")" = ondemand
rm -f "$TMP/config/.recCpuBoostOff"
# a model cpuclock does not know
: > "$TMP/unsupported"
rec_cpu_boost
check "unknown model: nothing saved, nothing set" test ! -e "$rec_cpu_file"
rm -f "$TMP/unsupported"
check "overridden: another governor" rec_cpu_overridden ondemand 1600
check "overridden: another clock" rec_cpu_overridden userspace 1200
check "not overridden: the boost's" sh -c "$(extract_fn "$REC" rec_cpu_overridden); ! rec_cpu_overridden userspace 1599"
# the follower is stopped before the clock goes back
sh -c 'sleep 30' & spid=$!
echo $spid > "$follow_pid_file"
stop_follower
sleep 0.2
check "the follower stopped" sh -c '! kill -0 "$1" 2> /dev/null' _ $spid
check "its pid file removed" test ! -e "$follow_pid_file"
check "stop: follower, then the clock, then ffmpeg" sh -c "sed -n '/^toggle_ffmpeg() {/,/^}/p' '$REC' | grep -A2 'stop_follower' | tr -d ' \n' | grep -q 'stop_followerrec_cpu_restorepkill-2'"
check "start: the boost, put back when ffmpeg fails" sh -c "sed -n '/^toggle_ffmpeg() {/,/^}/p' '$REC' | grep -q '^        rec_cpu_boost$' && sed -n '/^toggle_ffmpeg() {/,/^}/p' '$REC' | grep -B3 '            return 1' | grep -q rec_cpu_restore"
check "hardkill: follower and clock first" sh -c "sed -n '/^hardkill_ffmpeg() {/,/^}/p' '$REC' | tr -d ' \n' | grep -q '{stop_followerrec_cpu_restorekillall-2'"
check "the follower keeps the boost" sh -c "sed -n '/^follow_geometry() {/,/^}/p' '$REC' | grep -q '^        rec_cpu_keep$'"
check "no fixed 1200 MHz at the stop" sh -c '! grep -q "cpuclock 1200" "$1"' _ "$REC"
unset -f cpuclock rec_boost_on rec_cpu_overridden rec_cpu_boost rec_cpu_keep rec_cpu_restore stop_follower
end

# Tweaks > Screen recorder: the profile, the frame rate and the CPU boost,
# saved where screen_recorder.sh reads them.
begin recorder_cpu_boost_leaves_standby_alone
# keymon's standby sets powersave (system_powersave_on) and the follower is
# not stopped (ppid 1): it took powersave for "someone else set the CPU",
# boosted over it and put powersave back at the stop.
REC="$ROOT/static/build/.tmp_update/script/screen_recorder.sh"
for fn in rec_cpu_overridden rec_cpu_keep rec_cpu_restore; do
    eval "$(extract_fn "$REC" $fn)"
done
rec_cpu_file=$TMP/cpu; gov_file=$TMP/gov; active_file=$TMP/active
powersave_state_file=$TMP/powersave_state
cpuclock() {
    if [ $# -eq 1 ]; then echo userspace > "$gov_file"; echo "$1" > "$TMP/mhz"; echo "$1"; return 0; fi
    cat "$TMP/mhz"
}
: > "$active_file"
echo "ondemand 1200" > "$rec_cpu_file"
# standby: keymon saved its state and set powersave
echo "1600 userspace" > "$powersave_state_file"
echo powersave > "$gov_file"; echo 400 > "$TMP/mhz"
rec_cpu_keep
check "standby: not boosted" test "$(cat "$TMP/mhz")" = 400
check "standby: powersave left on" test "$(cat "$gov_file")" = powersave
check "standby: the state to go back to kept" test "$(cat "$rec_cpu_file")" = "ondemand 1200"
# powersave without keymon's file (written after the governor): same
rm -f "$powersave_state_file"
rec_cpu_keep
check "powersave: not boosted" test "$(cat "$TMP/mhz")" = 400
check "powersave: not taken as the state to go back to" test "$(cat "$rec_cpu_file")" = "ondemand 1200"
# woken up: keymon put back userspace 1600, the stop goes back to ondemand
echo userspace > "$gov_file"; echo 1600 > "$TMP/mhz"
rec_cpu_keep
rec_cpu_restore
check "after the standby, the stop: ondemand" test "$(cat "$gov_file")" = ondemand
unset -f cpuclock rec_cpu_overridden rec_cpu_keep rec_cpu_restore
unset powersave_state_file
end

begin recorder_ffmpeg_gone_puts_the_cpu_back
# ffmpeg ended by itself (card full, write error, a restart that failed):
# the follower left with the CPU at 1600 MHz and its files behind; the next
# recording then saved 1600 as the clock to go back to.
REC="$ROOT/static/build/.tmp_update/script/screen_recorder.sh"
for fn in rec_boost_on rec_cpu_overridden rec_cpu_boost rec_cpu_keep rec_cpu_restore follow_geometry; do
    eval "$(extract_fn "$REC" $fn)"
done
sysdir=$TMP; mkdir -p "$TMP/config"
rec_cpu_file=$TMP/cpu; gov_file=$TMP/gov; active_file=$TMP/active
follow_pid_file=$TMP/follow.pid; lock_file=$TMP/lock
cpuclock() {
    if [ $# -eq 1 ]; then echo userspace > "$gov_file"; echo "$1" > "$TMP/mhz"; echo "$1"; return 0; fi
    cat "$TMP/mhz"
}
sleep() { :; }
fb_geometry() { echo 640x480; }
ffmpeg_running() { false; }
echo ondemand > "$gov_file"; echo 1200 > "$TMP/mhz"
rec_cpu_boost
: > "$active_file"
follow_geometry
check "ffmpeg gone: the governor back" test "$(cat "$gov_file")" = ondemand
check "ffmpeg gone: nothing left to restore" test ! -e "$rec_cpu_file"
check "ffmpeg gone: no longer recording" test ! -e "$active_file"
check "ffmpeg gone: no pid file left" test ! -e "$follow_pid_file"
# a state saved and never put back: a new boost does not replace it
echo ondemand > "$gov_file"; echo 1200 > "$TMP/mhz"
rec_cpu_boost
rec_cpu_boost
check "boost twice: the first state kept" test "$(cat "$rec_cpu_file")" = "ondemand 1200"
rec_cpu_restore
check "and put back" test "$(cat "$gov_file")" = ondemand
# ffmpeg does not start: the lock stayed, no recording until the next boot
eval "$(extract_fn "$REC" toggle_ffmpeg)"
for fn in pgrep; do eval "$fn() { return 1; }"; done
for fn in sync show_countdown short_vibration pulse_display show_indicator start_ffmpeg; do eval "$fn() { :; }"; done
killall() { echo "$*" > "$TMP/killed"; }
echo 1 > "$TMP/config/recCountdown"; : > "$lock_file"
rc=0; toggle_ffmpeg || rc=$?
check "ffmpeg never started: said so" test "$rc" = 1
check "ffmpeg never started: the lock is gone" test ! -e "$lock_file"
check "ffmpeg never started: no REC mark left" grep -q imgpop "$TMP/killed"
check "ffmpeg never started: not recording" test ! -e "$active_file"
unset -f toggle_ffmpeg pgrep sync show_countdown short_vibration pulse_display show_indicator start_ffmpeg killall
unset -f cpuclock sleep fb_geometry ffmpeg_running rec_boost_on rec_cpu_overridden rec_cpu_boost rec_cpu_keep rec_cpu_restore follow_geometry
end

begin recorder_cpu_boost_never_slows_down
# The boost set 1600 MHz over any other clock, also a faster one: a game
# at 1800 MHz (keymon's CPU clock hotkey, a core's cpuclock.txt) recorded
# at 1600.
REC="$ROOT/static/build/.tmp_update/script/screen_recorder.sh"
for fn in rec_boost_on rec_cpu_overridden rec_cpu_faster rec_cpu_boost rec_cpu_keep rec_cpu_restore; do
    eval "$(extract_fn "$REC" $fn)"
done
sysdir=$TMP; mkdir -p "$TMP/config"
rec_cpu_file=$TMP/cpu; gov_file=$TMP/gov; active_file=$TMP/active
cpuclock() {
    if [ $# -eq 1 ]; then echo userspace > "$gov_file"; echo "$1" > "$TMP/mhz"; echo "$1"; return 0; fi
    cat "$TMP/mhz"
}
echo userspace > "$gov_file"; echo 1800 > "$TMP/mhz"
rec_cpu_boost
check "start at 1800: left at 1800" test "$(cat "$TMP/mhz")" = 1800
: > "$active_file"
rec_cpu_keep
check "while recording: still 1800" test "$(cat "$TMP/mhz")" = 1800
rec_cpu_restore
check "stop: 1800" test "$(cat "$TMP/mhz")" = 1800
# a game raises the clock during the recording
echo ondemand > "$gov_file"; echo 1200 > "$TMP/mhz"
rec_cpu_boost
echo userspace > "$gov_file"; echo 1700 > "$TMP/mhz"
rec_cpu_keep
check "raised by the game: left at 1700" test "$(cat "$TMP/mhz")" = 1700
check "and 1700 is the clock to go back to" test "$(cat "$rec_cpu_file")" = "userspace 1700"
# and lowered again: boosted
echo 1300 > "$TMP/mhz"
rec_cpu_keep
check "lowered by the game: boosted" test "$(cat "$TMP/mhz")" = 1600
rec_cpu_restore
check "stop: the game's last clock" test "$(cat "$TMP/mhz")" = 1300
unset -f cpuclock rec_boost_on rec_cpu_overridden rec_cpu_faster rec_cpu_boost rec_cpu_keep rec_cpu_restore
end

begin recorder_flashes_the_panel_at_start_and_stop
# The panel's colour pulse (mi_disp, not in the video) came only with the
# countdown on: with it off (the default) nothing on screen said that the
# recording had started or stopped. One pulse each time now; the vibration
# is as it was.
REC="$ROOT/static/build/.tmp_update/script/screen_recorder.sh"
eval "$(extract_fn "$REC" pulse_display)"
sysdir=$TMP; mkdir -p "$TMP/config"
# each write is a command to mi_disp: caught through a pipe here (a file
# behind /dev/stdout would be emptied by each one)
disp_proc=/dev/stdout
check_disp_init() { :; }
usleep() { :; }
pulse_display 1 | cat > "$TMP/disp"
check "one pulse: 20 colour steps" test "$(wc -l < "$TMP/disp")" -eq 20
check "it goes to the pulse colour" grep -q "colortemp 0 0 0 0 200 200 200" "$TMP/disp"
check "and back to the panel's" test "$(tail -n 1 "$TMP/disp")" = "colortemp 0 0 0 0 128 128 128"
# The pulse ends on the neutral 128s: DisplayCal's calibration, written at
# boot, was gone until a reboot (review). Put back after it, as the
# filter does when it fades out; not when the filter is on (it owns the
# colours then; DisplayCal's --apply skips too) and not when nothing was
# written.
displaycal_launcher="$TMP/displaycal.sh"
printf '#!/bin/sh\necho "$1" >> "%s/dc_applied"\n' "$TMP" > "$displaycal_launcher"
rm -f "$TMP/dc_applied"
pulse_display 1 > /dev/null
check "after a pulse DisplayCal's calibration is put back" test "$(cat "$TMP/dc_applied" 2> /dev/null)" = "--apply"
rm -f "$TMP/dc_applied"
pulse_display 0 > /dev/null
check "no pulse: not applied" test ! -e "$TMP/dc_applied"
unset displaycal_launcher
pulse_display 0 | cat > "$TMP/disp"
check "no count: nothing written" test "$(wc -l < "$TMP/disp")" -eq 0
TOGGLE=$(sed -n '/^toggle_ffmpeg() {/,/^}/p' "$REC")
check "stop: always one pulse" sh -c 'printf "%s\n" "$1" | sed -n "/stop_follower/,/rm -f \"\$active_file\"/p" | grep -q "^        show_countdown 1$"' _ "$TOGGLE"
check "stop: no branch on the countdown left" sh -c '! printf "%s\n" "$1" | grep -q "show_countdown 0"' _ "$TOGGLE"
check "start without countdown: a pulse after the short vibration" sh -c 'printf "%s\n" "$1" | grep -A1 "short_vibration &" | grep -q "pulse_display 1"' _ "$TOGGLE"
check "the countdown pulses through pulse_display" sh -c "sed -n '/^show_countdown() {/,/^}/p' '$REC' | grep -q 'pulse_display \"\$count\"'"
unset -f check_disp_init usleep pulse_display
unset disp_proc
end

begin recorder_tweaks_options
TW="$ROOT/src/tweaks"
check "Profile: the four, Native fast by default" sh -c 'grep -q "\.value_labels = {\"High quality\", \"Native fast\", \"Balanced\", \"Performance\"}," "$1/menus.h" && sed -n "/^int value_recProfile/,/^}/p" "$1/actions.h" | grep -q "return 1;"' _ "$TW"
check "Profile saved in recProfile" sh -c 'sed -n "/^void action_setRecProfile/,/^}/p" "$1" | grep -q "config_setNumber(\"recProfile\""' _ "$TW/actions.h"
check "Frame rate: Auto and the five" sh -c 'grep -q "\.value_labels = {\"Auto\", \"10 fps\", \"15 fps\", \"20 fps\", \"25 fps\", \"30 fps\"}," "$1/menus.h" && grep -q "rec_fps_values\[\] = {0, 10, 15, 20, 25, 30};" "$1/actions.h"' _ "$TW"
check "Frame rate saved in recFps" sh -c 'sed -n "/^void action_setRecFps/,/^}/p" "$1" | grep -q "config_setNumber(\"recFps\", rec_fps_values\[i\]);"' _ "$TW/actions.h"
check "CPU boost: on unless .recCpuBoostOff" sh -c 'grep -q "\.value = !config_flag_get(\".recCpuBoostOff\")," "$1/menus.h" && grep -q "config_flag_set(\".recCpuBoostOff\", ((ListItem \*)pt)->value == 0);" "$1/actions.h"' _ "$TW"
check "room for the three new items" grep -q 'list_createWithSticky(10, "Screen recorder");' "$TW/menus.h"
check "the script reads the same names" sh -c 'grep -q "config/recProfile" "$1" && grep -q "config/recFps" "$1" && grep -q "config/.recCpuBoostOff" "$1"' _ "$ROOT/static/build/.tmp_update/script/screen_recorder.sh"
end

# Silky RedOnion's context menu backgrounds for 1 to 6 items: 385 wide, 60 px
# more per item (MainUI falls back to the 3-item one, robcodedev)
begin silky_pop_menu_backgrounds
SK="$ROOT/static/build/Themes/Silky RedOnion/skin"
png_wh() { od -An -tu1 -j16 -N8 "$1" | awk '{ print $3 * 256 + $4 "x" $7 * 256 + $8 }'; }
for n in 1 2 3 4 5 6; do
    check "bg-pop-menu-$n.png is 385x$((70 + 60 * (n - 1)))" test "$(png_wh "$SK/bg-pop-menu-$n.png" 2>/dev/null)" = "385x$((70 + 60 * (n - 1)))"
done
end

# The selected row drawn with the theme's own picture, as MainUI does (Rob);
# the drawn pill only without one (fitting tested in test_selection_fit.c)
begin list_selection_theme_picture
LR="$ROOT/src/common/theme/render/list.h"
UH="$ROOT/src/common/theme/render/unified.h"
check "list.h asks for the picture at the row's size" grep -q 'ui_selectionPicture(!list_small, params.dim.w, item_bg_size.h, &sel_crop);' "$LR"
check "and draws the pill only without it" sh -c "grep -A16 'SDL_Surface \*sel_pic = ui_selectionPicture' '$LR' | grep -q 'ui_fillRoundRect(screen, pill'"
check "bg-list-l for large rows, bg-list-s otherwise" sh -c "grep -q 'large ? resource_getSurface(BG_LIST_L) : NULL' '$UH' && grep -q 'src = resource_getSurface(BG_LIST_S);' '$UH'"
check "fitted by selectionFit" grep -q 'int crop_y = selectionFit(first, count, h, &zy);' "$UH"
check "rows that show counted by selectionRows (a faint shadow does not count)" grep -q 'selectionRows(row_alpha, s->h, first, count);' "$UH"
check "the pill while Tweaks previews an accent" grep -q 'if (_ui_accent_preview || w <= 1 || h <= 1)' "$UH"
check "made again when the accent changes the pictures" sh -c "sed -n '/^static inline void ui_resetColors/,/^}/p' '$UH' | grep -q '_ui_selectionFree();'"
end

begin theme_settings_icons_wired
IT="$ROOT/src/themeSwitcher/installTheme.h"
INST="$ROOT/static/dist/miyoo/app/.tmp_update/install.sh"
check "themeSwitcher runs it for the theme being applied" grep -q 'BIN_DIR "/themeSettingsIcons \\"%s\\"", theme_path' "$IT"
check "after the accent colour (its copies count as the theme's own)" sh -c "awk '/accent_color.sh/ { a = NR } /themeSettingsIcons/ { b = NR } END { exit !(a && b && a < b) }' '$IT'"
check "a full update reapplies the theme (themeSwitcher --update)" grep -q 'themeSwitcher --update' "$INST"
check "a system-only update runs it too" sh -c "grep -A3 'a system-only one here' '$INST' | grep -q 'bin/themeSettingsIcons'"
check "it is built with the other programs" grep -q '^	themeSettingsIcons \\$' "$ROOT/Makefile"
end

begin retroarch_network_commands
RC="$TMP/retroarch.cfg"
eval "$(extract_fn "$RUNTIME" force_retroarch_cfg | sed "s#/tmp/#$TMP/#g; s#/mnt/SDCARD/RetroArch/.retroarch/retroarch.cfg#$RC#")"
sysdir="$TMP/sys"
mkdir -p "$sysdir/script"
printf '#!/bin/sh\necho patched >> "%s/calls"\ncat "$1" >> "%s"\n' "$TMP" "$RC" > "$sysdir/script/patch_ra_cfg.sh"
chmod +x "$sysdir/script/patch_ra_cfg.sh"
grep() { echo grep >> "$TMP/calls"; command grep "$@"; }
ra_calls() { : > "$TMP/calls"; force_retroarch_cfg; tr '\n' ' ' < "$TMP/calls"; }
printf 'video_vsync = "true"\nnetwork_cmd_enable = "true"\n' > "$RC"
check "the last line, as shipped: the file is not searched" test -z "$(ra_calls)"
printf 'a = "1"\n  network_cmd_enable="true" \nvideo_vsync = "true"\n' > "$RC"
check "anywhere else, as RetroArch saves it: found, nothing patched" test "$(ra_calls)" = "grep "
printf 'a = "1"\nnetwork_cmd_enable = "false"\n' > "$RC"
check "off: patched" test "$(ra_calls)" = "grep patched "
check "then found at the end" test -z "$(ra_calls)"
printf 'a = "1"\n#network_cmd_enable = "true"\n' > "$RC"
check "commented out: patched" test "$(ra_calls)" = "grep patched "
printf 'a = "1"\nx_network_cmd_enable = "true"\n' > "$RC"
check "another setting's name: patched" test "$(ra_calls)" = "grep patched "
rm -f "$RC"
check "no file: patched" test "$(ra_calls 2> /dev/null)" = "grep patched "
unset -f grep
check "the shipped file ends with the setting" test "$(tail -n 1 "$ROOT/static/configs/RetroArch/.retroarch/retroarch.cfg")" = 'network_cmd_enable = "true"'
unset -f force_retroarch_cfg ra_calls
end

begin launch_command_logged
eval "$(extract_fn "$RUNTIME" read_file_to)"
sysdir="$TMP/sys"
mkdir -p "$sysdir/config"
printf 'LD_PRELOAD=x "/mnt/SDCARD/Emu/GBA/launch.sh" "/mnt/SDCARD/Roms/GBA/A game.zip"\n' > "$sysdir/cmd_to_run.sh"
_block=$(sed -n '/^    # Prevent quick switch loop$/,/^    fi$/p' "$RUNTIME" | sed "s#/tmp/#$TMP/#g")
log() { echo call >> "$TMP/calls"; echo -e "$*" >> "$TMP/log"; }
: > "$TMP/quick_switch"
: > "$TMP/force_auto_load_state"
eval "$_block"
check "the two flags are removed" test ! -e "$TMP/quick_switch" -a ! -e "$TMP/force_auto_load_state"
check "logging off: nothing logged" test ! -e "$TMP/log"
: > "$sysdir/config/.logging"
eval "$_block"
check "logging on: the command is logged whole" grep -qF "$(cat "$sysdir/cmd_to_run.sh")" "$TMP/log"
check "under its heading" grep -q -e '----- COMMAND:' "$TMP/log"
check "in one call" test "$(grep -c call "$TMP/calls")" = 1
unset -f read_file_to log
unset _block _launch_log_cmd
end

# #354: RetroArch 1.22 saves mGBA.rmp without `input_player1_btn_l3 = "-1"`,
# then MENU presses L. runtime.sh puts the lines back before each launch.
begin remap_menu_power_kept_disabled
eval "$(extract_fn "$RUNTIME" remap_keep_disabled)"
RM="$TMP/remaps354"
mkdir -p "$RM/mGBA" "$RM/FinalBurn Neo" "$RM/Gambatte"
# as RetroArch 1.22 writes it on exit: the two lines gone
printf 'input_libretro_device_p1 = "1"\ninput_remap_port_p1 = "0"\n' > "$RM/mGBA/mGBA.rmp"
# a game remap, no newline at the end
printf 'input_player1_btn_a = "8"' > "$RM/mGBA/Game.rmp"
# the user gave R3 a button: kept
printf 'input_player1_btn_r3 = "0"\n' > "$RM/FinalBurn Neo/FinalBurn Neo.rmp"
printf 'input_player1_btn_a = "8"\n' > "$RM/Gambatte/Gambatte.rmp"
remap_keep_disabled "$RM"
remap_keep_disabled "$RM"
check "mGBA: MENU (L3) disabled again" grep -q '^input_player1_btn_l3 = "-1"$' "$RM/mGBA/mGBA.rmp"
check "mGBA: POWER (R3) disabled again" grep -q '^input_player1_btn_r3 = "-1"$' "$RM/mGBA/mGBA.rmp"
check "mGBA: the other lines kept" grep -q '^input_remap_port_p1 = "0"$' "$RM/mGBA/mGBA.rmp"
check "twice: written once" test "$(grep -c btn_l3 "$RM/mGBA/mGBA.rmp")" = 1
check "a game remap too, on its own line" sh -c "grep -q '^input_player1_btn_a = \"8\"$' '$RM/mGBA/Game.rmp' && grep -q '^input_player1_btn_l3 = \"-1\"$' '$RM/mGBA/Game.rmp'"
check "a button the user remapped is kept" test "$(cat "$RM/FinalBurn Neo/FinalBurn Neo.rmp")" = 'input_player1_btn_r3 = "0"'
check "FinalBurn Neo: L3 left alone, as shipped" sh -c "! grep -q btn_l3 '$RM/FinalBurn Neo/FinalBurn Neo.rmp'"
check "other cores untouched" test "$(cat "$RM/Gambatte/Gambatte.rmp")" = 'input_player1_btn_a = "8"'
# RetroArch's own lines count with any blanks before the "="; a longer name,
# a commented line and one with no "=" do not.
printf 'input_player1_btn_l3="4"\ninput_player1_btn_r3 \t = "5"\n' > "$RM/mGBA/Blanks.rmp"
printf '#input_player1_btn_l3 = "4"\ninput_player1_btn_r3_axis = "5"\ninput_player1_btn_r3\n' > "$RM/mGBA/Other.rmp"
: > "$RM/mGBA/Empty.rmp"
printf 'input_player1_btn_r3 = "7"' > "$RM/mGBA/Last line.rmp"
cp "$RM/mGBA/Blanks.rmp" "$TMP/blanks.before"
remap_keep_disabled "$RM"
check "blanks before the =: both kept" cmp -s "$RM/mGBA/Blanks.rmp" "$TMP/blanks.before"
check "other lines do not count: both added" test "$(grep -c '^input_player1_btn_[lr]3 = "-1"$' "$RM/mGBA/Other.rmp")" = 2
check "an empty file gets the two lines" test "$(cat "$RM/mGBA/Empty.rmp")" = 'input_player1_btn_l3 = "-1"
input_player1_btn_r3 = "-1"'
check "a last line without a newline is read" test "$(cat "$RM/mGBA/Last line.rmp")" = 'input_player1_btn_r3 = "7"
input_player1_btn_l3 = "-1"'
# Nothing to repair, the case of nearly every launch: no program is started.
check "nothing missing: no program started" test -z "$(PATH=/nonexistent; remap_keep_disabled "$RM" 2>&1)"
check "called before the launch" sh -c "grep -A1 '^ *force_retroarch_cfg\$' '$RUNTIME' | grep -q 'remap_keep_disabled /mnt/SDCARD/Saves/CurrentProfile/config/remaps'"
SR="$ROOT/static/configs/Saves/CurrentProfile/config/remaps"
check "the list matches the shipped remaps" sh -c "cd '$SR' && grep -l 'btn_[lr]3 = \"-1\"' */*.rmp | grep -v scummvm | while read f; do for b in l3 r3; do grep -q \"btn_\$b = \\\"-1\\\"\" \"\$f\" || continue; d=\${f%%/*}; sed -n '/^remap_keep_disabled() {/,/^}/p' '$RUNTIME' | grep -q \"\\\"\$d:[^\\\"]*\$b\" || exit 1; done; done"
unset -f remap_keep_disabled
end

# Search's keyboard screen in the accent from Tweaks, not always red
# (reading the file tested in test_search_accent.c)
begin search_keyboard_follows_accent
DH="$ROOT/third-party/SearchFilter/src/common/display.hpp"
check "Display reads the accent" grep -q 'accent_rgb_load(ACCENT_RGB_FILE)' "$DH"
check "frame and selection take it" grep -q 'COLOR_FRAME = COLOR_SELECTED = {(Uint8)(accent >> 16)' "$DH"
end

# The shut-down and saving screens in the accent colour (Andy: the power
# icon stayed red with blue); the boot logo and charging animation stay red
begin accent_shutdown_screens
RES="$ROOT/static/build/.tmp_update/res/accent"
for f in Screen_Off Screen_Off_Save splash-saving; do
    check "$f listed" grep -q "^skin/extra/$f.png\$" "$RES/files.txt"
    for c in blue purple teal pink orange green gold graphite coral brown olive cyan navy fuchsia; do
        check "$f in $c" test -s "$RES/$c/skin/extra/$f.png"
    done
done
check "charging animation left red" sh -c "! grep -q '^skin/extra/chargingState' '$RES/files.txt'"
end

# installUI's tips in the accent colour (Andy: red icons and words during
# the update with blue chosen); the pixel mapping in test_accent_recolour.c
begin install_tips_follow_accent
IU="$ROOT/src/installUI/installUI.c"
check "the tip is recoloured when loaded" sh -c "sed -n '/^SDL_Surface \*_loadSlide(int index)/,/^}/p' '$IU' | grep -q 'accent_recolourSurface(s);'"
check "the logo picture is not" sh -c "! grep -B2 -A2 'waitingBG.png' '$IU' | grep -q accent_recolour"
end

# The update's summary short enough for the theme's full font size (Andy:
# the text before the download was tiny; the URL alone shrank it to 14 px)
begin ota_summary_short
OTA="$ROOT/static/build/.tmp_update/script/ota_update.sh"
eval "$(sed -n '/^	ui_battery() {/,/^	}/p' "$OTA")"
eval "$(sed -n '/^	ui_message() {/,/^	}/p' "$OTA")"
ESC=$(printf '\033')
ui_screen="$TMP/screen.txt"
PERCBAT="$TMP/percBat"
G="${ESC}[1;32m" R="${ESC}[1;31m" N="${ESC}[0m"
# What ota_update.sh's echo -n/-e/-ne print on the console, written with
# printf: dash's echo (Ubuntu's sh, the CI runner's) prints "-e" as text
# (Guilhermecmt, #360). echo -ne joins its arguments with a space.
summary() {
    printf '%s' "Retrieving release information... "
    printf '%s\n' "${G}DONE${N}"
    printf '\n\n %s\n  Version: RedOnion-v4.5.1-b2-20261120-ec94ce86 \n %s\n' \
        "${R}======= Installed Version ========${N}" \
        "${R}==================================${N}"
    printf '\n\n %s\n  Version: RedOnion-v4.5.1-b9-20261129-32510455 \n  Channel: beta \n  Size:    186MB \n  Date:    2026-11-29T20:14:02Z \n  URL:     https://github.com/Amiga500/Onion/releases/download/x/RedOnion-v4.5.1-b9.zip \n %s\n\n\n' \
        "${R}======== Online Version  =========${N}" \
        "${R}==================================${N}"
    printf '%s\n\n' "${G}Update available!${N}"
}
summary > "$ui_screen"
echo 64 > "$PERCBAT"
printf '%s\n' "Installed Version: RedOnion-v4.5.1-b2-20261120-ec94ce86" \
    "Online Version: RedOnion-v4.5.1-b9-20261129-32510455" "Channel: beta" "Size: 186MB" \
    "Date: 2026-11-29  20:14:02" "Battery: 64%" "Update available!" > "$TMP/want.txt"
ui_message > "$TMP/got.txt"
check "the summary in 7 short lines" cmp -s "$TMP/got.txt" "$TMP/want.txt"
check "no URL" sh -c "! grep -q github '$TMP/got.txt'"
echo 7 > "$PERCBAT"
check "low battery: a warning" test "$(ui_message | grep '^Battery')" = "Battery: 7% - charge before updating"
echo 500 > "$PERCBAT"
check "charging" test "$(ui_message | grep '^Battery')" = "Battery: charging"
rm -f "$PERCBAT"
check "no battery reading: no line" test "$(ui_message | grep -c '^Battery')" = 0
check "on the left, as the choices" grep -q 'prompt" -t "Update" --left -m' "$OTA"
check "prompt: every message on the left unless --center" sh -c "grep -q '    bool message_left = true;' '$ROOT/src/prompt/prompt.c' && grep -q 'strcmp(argv\[i\], \"--center\") == 0' '$ROOT/src/prompt/prompt.c'"
check "every update screen on the left (Reboot, errors, Yes/No)" sh -c "! grep 'bin/prompt\" -t \"Update\"' '$OTA' | grep -v -- '--left'"
check "prompt knows --left" sh -c "grep -q 'strcmp(argv\[i\], \"--left\") == 0' '$ROOT/src/prompt/prompt.c' && grep -q 'message_left ? ALIGN_LEFT : ALIGN_CENTER' '$ROOT/src/prompt/prompt.c' && grep -q 'message_left ? (int)(20.0 \* g_scale)' '$ROOT/src/prompt/prompt.c'"
# other messages keep their lines
printf '%s\n' "Error: download failed (curl error 6)." "Check the Wi-Fi connection and try again." > "$ui_screen"
check "an error message unchanged" test "$(ui_message)" = "$(printf '%s\n' "Error: download failed (curl error 6)." "Check the Wi-Fi connection and try again.")"
printf 'Channel: beta\n' > "$ui_screen"
check "a channel line alone is kept" test "$(ui_message)" = "Channel: beta"
unset -f ui_message ui_battery summary
unset PERCBAT
end

# The search field's selected text: highlight 10 px above and under the
# letters (it was 10 above "mar" and 20 under: a fixed 50 px). Drawing
# code (SDL): checked here by its source, measured on the Mini Plus
begin search_selection_even_margins
IF="$ROOT/third-party/SearchFilter/src/kbinput/inputfield.hpp"
check "one height for every word, inside the field" grep -q 'fieldSelectionRows(&selrect.y, &selrect.h);' "$IF"
check "as far from the field's top as from its bottom" sh -c "grep -q 'y = FIELD_Y + FIELD_SELECTION_GAP;' '$IF' && grep -q 'h = FIELD_H - 2 \* FIELD_SELECTION_GAP;' '$IF'"
check "the letters centred by the capitals' band, not the font's box" grep -q 'int text_y = fieldTextTop(display->fonts.display, inner_rect.getCenterY(), text_surface->h);' "$IF"
check "8 px left and right of the letters" sh -c "grep -q 'ink_left - srcrect.x - 8;' '$IF' && grep -q 'ink_right - srcrect.x + 1 + 8;' '$IF'"
check "rounded and smooth, as the menus' selection" grep -q 'fillRoundRectSmooth(selrect, 10, display->COLOR_SELECTED);' "$IF"
# SearchFilter keeps a copy of round_aa.h (tested in test_round_aa.c)
check "its round_aa.h is the same as RedOnion's" sh -c "sed -n '/^static inline int roundAA_coverage/,/^}/p' '$ROOT/src/common/theme/render/round_aa.h' > '$TMP/a'; sed -n '/^static inline int roundAA_coverage/,/^}/p' '$ROOT/third-party/SearchFilter/src/common/round_aa.h' > '$TMP/b'; test -s '$TMP/a' && cmp -s '$TMP/a' '$TMP/b'"
check "no rounded shape left without smooth edges" sh -c "! grep -rn 'fillRoundRect(' '$ROOT/third-party/SearchFilter/src' --include=*.hpp | grep -v 'void ' | grep -v '        fillRoundRect(rect, r, color);'"
check "footer buttons: the letter centred on its drawn rows" grep -q 'blit(b, {x + w / 2 - (l + r + 1) / 2, cy - (t + bt + 1) / 2});' "$ROOT/third-party/SearchFilter/src/common/display.hpp"
end

# DisplayCal's panels, pills and knobs with smooth edges, as the other apps
# (coverage tested in test_round_aa.c; drawing measured on the Mini Plus)
begin displaycal_smooth_shapes
DC="$ROOT/src/displaycal/displaycal_gui.c"
check "rounded boxes blend their corners" sh -c "sed -n '/^static void round_fill(/,/^}/p' '$DC' | grep -q 'alpha_pixel(x+xx,y+yy,c,roundAA_coverage(w,h,rad,xx,yy));'"
check "circles are rounded boxes" sh -c "sed -n '/^static void disk(/,/^}/p' '$DC' | grep -q 'round_fill(cx-r,cy-r,2\*r+1,2\*r+1,r,c);'"
end

# progressUI (scraper, update download): the small texts raised, 12/14 px
# were hard to read on the device (Andy). Drawing code: checked by source,
# seen on the Mini Plus
begin progress_screen_text_sizes
PU="$ROOT/src/progressUI/progressUI.c"
check "panel label and its line at the shared sizes" sh -c "grep -q 'cui_text(c, x + 14, 204, label, CUI_LABEL_SIZE,' '$PU' && grep -q 'cui_text(c, x + 14, 257, sub, CUI_DETAIL_SIZE,' '$PU'"
check "status line 18" grep -q 'cui_text(c, 20, 151, fitted, 18,' "$PU"
check "the task's lines 20 px apart, in a taller box" sh -c "grep -q 'cui_text(c, 32, 297 + i \* 20, fitted, CUI_HELP_SIZE,' '$PU' && grep -q 'cui_rrect(c, 20, 282, 600, 88, 10,' '$PU'"
check "the note at the help size" grep -q 'cui_text(c, 32, 396, fitted, CUI_HELP_SIZE,' "$PU"
check "the task's lines tidied (test_progress_log_tidy.c)" grep -q '^    log_tidy(line);' "$PU"
check "no 12 px text left on the main screen" sh -c "! sed -n '/^static void panel(/,/^    cui_rect(c, 0, 428/p' '$PU' | grep -q ', 12, CUI_'"
end

# The new-look apps' status chip and long buttons larger (12 and 14 px were
# hard to read: Andy); the right-aligned hints use the same width
begin canvas_chip_and_pill_sizes
CU="$ROOT/src/common/theme/render/canvas_ui.h"
check "the smallest text 16; chip at it, pill 16, labels 16, details 17" sh -c "grep -q '^#define CUI_MIN_SIZE 16$' '$CU' && grep -q '^#define CUI_CHIP_SIZE CUI_MIN_SIZE$' '$CU' && grep -q '^#define CUI_PILL_SIZE 16$' '$CU' && grep -q '^#define CUI_LABEL_SIZE CUI_MIN_SIZE$' '$CU' && grep -q '^#define CUI_DETAIL_SIZE 17$' '$CU' && grep -q '^#define CUI_HELP_SIZE 16$' '$CU'"
check "no app text under the smallest size (canvas apps; DisplayCal, Battery Monitor, Kids Mode have their own)" sh -c "! grep -rnE 'cui_(text|fit|text_width)\\([^;]*, ?(1[0-5]|[0-9])[,)]' '$ROOT/src' --include=*.c --include=*.h | grep -v 'src/displaycal\\|batteryMonitor\\|kidsMode'"
check "the chip drawn at its size" grep -q 'cui_text(c, right - w / 2, cy, up, CUI_CHIP_SIZE, col, CUI_CENTER);' "$CU"
check "the pill drawn at its size" grep -q 'cui_text(c, x + w / 2, cy, button, CUI_PILL_SIZE, CUI_WHITE, CUI_CENTER);' "$CU"
check "no hint width worked out with the old 14" sh -c "! grep -rn 'cui_text_width(\"S[A-Z+]*\", *14)' '$ROOT/src'"
end

# Package Manager: L1/R1 and the counts line larger (12 and 15 px were hard
# to read: Andy); measured on the Mini Plus, 8 px above the footer
begin package_manager_small_texts
PMR="$ROOT/src/packageManager/render.h"
check "L1 and R1 at the label size" sh -c "grep -q 'cui_text(c, 25, y, \"L1\", CUI_LABEL_SIZE,' '$PMR' && grep -q 'cui_text(c, 615, y, \"R1\", CUI_LABEL_SIZE,' '$PMR'"
check "the counts at the detail size" grep -q 'const int size = CUI_DETAIL_SIZE;' "$PMR"
check "ThemeSwitcher: THEME and the details at the shared sizes" sh -c "grep -q 'cui_text(&c, x, 88, \"THEME\", CUI_LABEL_SIZE,' '$ROOT/src/themeSwitcher/themeSwitcher.c' && test \$(grep -c ', CUI_DETAIL_SIZE, CUI_GREY, CUI_LEFT);' '$ROOT/src/themeSwitcher/themeSwitcher.c') -ge 3"
check "ThemeSwitcher footer: A, B, then the arrows" sh -c "sed -n '/A and B first, then the arrows/,/\"PAGE\"/p' '$ROOT/src/themeSwitcher/themeSwitcher.c' | awk '/\"B\", \"EXIT\"/{b=NR} /\"PAGE\"/{r=NR} END{exit !(b && r && b < r)}'"
check "Clock footer: START, B, then the arrows" sh -c "sed -n '/the buttons first, then the arrows/,/CHANGE/p' '$ROOT/src/clock/main.c' | awk '/\"B\", \"CANCEL\"/{b=NR} /MOVE/{m=NR} END{exit !(b && m && b < m)}'"
check "Play Activity: the details at the detail size" grep -q 'cui_text(&c, 164, cy + 17, details, CUI_DETAIL_SIZE, CUI_GREY, CUI_LEFT);' "$ROOT/src/playActivityUI/playActivityUI.c"
check "Play Activity footer: A, SELECT, L R, B" sh -c "sed -n '/the order and the consoles;/,/pages\[24\]/p' '$ROOT/src/playActivityUI/playActivityUI.c' | awk '/\"A\", \"OPEN\"/{a=NR} /\"SELECT\"/{s=NR} /\"L R\"/{l=NR} /\"B\", \"EXIT\"/{b=NR} END{exit !(a && a < s && s < l && l < b)}'"
check "Play Activity, a game's page: X, B, then the arrows" sh -c "sed -n '/^static void renderGamePage/,/^}/p' '$ROOT/src/playActivityUI/playActivityUI.c' | awk '/\"X\", \"REMOVE\"/{x=NR} /\"B\", \"BACK\"/{b=NR} /\"GAME\"/{p=NR} END{exit !(x && x < b && b < p)}'"
check "Clock: the labels over the digits at the label size" grep -q 'cui_text(c, cx, top - 22, labels\[i\], CUI_LABEL_SIZE, CUI_GREY, CUI_CENTER);' "$ROOT/src/clock/main.c"
end

# The sleep timer counts from now while a Wi-Fi transfer runs (deciding it
# is tested in test_net_activity.c): keymon reads /proc/net/dev at each check
begin sleep_timer_waits_for_transfers
KM="$ROOT/src/keymon/keymon.c"
check "the bytes read at each check" grep -q 'net_now = netActivity_bytes(buf, NET_ACTIVITY_IFACE);' "$KM"
check "a transfer restarts the count" sh -c "grep -A1 'if (netActivity_busy(net_before, net_now))' '$KM' | grep -q 'hibernate_start = ticks;'"
check "before the sleep timer is checked" sh -c "awk '/netActivity_busy\\(net_before, net_now\\)/{a=NR} /ticks - hibernate_start > hibernate_time/{b=NR} END{exit !(a && b && a < b)}' '$KM'"
end

# A standby with RedAmp playing (stay_awake) powers off after the music
# ends: keymon reads the flag again (the poll's wait: test_suspend_timer.c)
begin standby_power_off_after_the_music
KM="$ROOT/src/keymon/keymon.c"
check "the asked wait is kept" sh -c "grep -q 'const int asked_timeout = timeout;' '$KM' && grep -q 'waiting_for_player = asked_timeout != -1;' '$KM'"
check "the poll checks for the player" grep -q 'suspendTimer_pollMs(timeout, getMilliseconds() - suspend_start,' "$KM"
check "released: the wait starts then" sh -c "grep -A4 'if (waiting_for_player && !temp_flag_get(\"stay_awake\")) {' '$KM' | grep -q 'timeout = asked_timeout;' && grep -A5 'if (waiting_for_player && !temp_flag_get(\"stay_awake\")) {' '$KM' | grep -q 'suspend_start = getMilliseconds();'"
check "still playing: no power-off, it waits on (it powered off after 5 s)" sh -c "grep -A4 'Still playing: keep waiting, no power-off' '$KM' | grep -q 'if (waiting_for_player && DEVICE_ID != MIYOO285)' && grep -A5 'Still playing: keep waiting, no power-off' '$KM' | grep -q 'continue;'"
check "the Flip still reads its lid while it waits (no timeout there: no power-off)" sh -c "grep -q 'bool timed_out = timeout != -1 &&' '$KM'"
check "before the Flip's lid and the power-off" sh -c "awk '/waiting_for_player && !temp_flag_get/{a=NR} /Check lid state on flip devices before shutdown/{b=NR} END{exit !(a && b && a < b)}' '$KM'"
end

# After an OTA the card is unmounted before the reboot (a plain reboot left
# its FAT dirty: the SD card check notice at the next start)
begin ota_reboot_unmounts_the_card
OTA="$ROOT/static/build/.tmp_update/script/ota_update.sh"
SD="$ROOT/static/build/.tmp_update/bin/shutdown"
check "the update ends with the clean shutdown" sh -c "grep -A10 'press_a \"Press A to reboot\"' '$OTA' | grep -q '\"\$sysdir/bin/shutdown\" -r'"
check "a plain reboot only after it (it doesn't come back)" sh -c "grep -A10 'press_a \"Press A to reboot\"' '$OTA' | awk '/bin\\/shutdown\" -r/{a=NR} /^[[:space:]]*reboot\$/{b=NR} END{exit !(a && b && a < b)}'"
check "bin/shutdown ignores the terminal's SIGHUP" grep -q "trap '' HUP TERM" "$SD"
check "and unmounts the card" grep -q 'umount -r /mnt/SDCARD' "$SD"
end

# The update's screens write their own output nowhere: progressUI's SDL
# lines ("vtpath = /dev/vc/2"...) went into the text of the last question
# (seen on the Mini Plus), and "Update applied" was cut off
begin ota_screens_output_not_in_the_text
OTA="$ROOT/static/build/.tmp_update/script/ota_update.sh"
check "both progressUI calls silenced" test "$(grep -c 'bin/progressUI" -t Update -i down > /dev/null 2>&1$' "$OTA")" = 2
check "no screen program left writing into the text" sh -c "! grep -E '\"\\\$sysdir/bin/(progressUI|infoPanel|prompt)\"' '$OTA' | grep -v '> /dev/null'"
end

# The descriptions on the right of Tweaks' main menu at 19 px (17 was a
# little small: Andy); drawing code, checked by its source
begin tweaks_descriptions_19
check "the description font at 19" grep -q 'theme_loadFont(theme()->path, theme()->list.font, 19.0 \* g_scale);' "$ROOT/src/common/theme/render/list.h"
end

# The volume bar in the accent's light colour, read at each key (a change
# in Tweaks shows without a restart); brightness white, mute grey
begin volume_bar_in_the_accent
OSD="$ROOT/src/common/system/osd.h"
check "the panel's volume is the accent's light one, mute grey, read now" sh -c "sed -n '/^static uint32_t osd_volumeColor(int volume, bool mute, bool panel)/,/^}/p' '$OSD' | tail -n 6 | tr -s ' \\n' ' ' | grep -qF 'if (mute) return OSD_MUTE_ACCENT_COLOR; uint32_t light = accent_rgb_now(ACCENT_LIGHT); return panel ? light : osd_edge_accent(light); }'"
check "and the mute's colour is grey" grep -q '^#define OSD_MUTE_ACCENT_COLOR OSD_COLOR_GREY$' "$OSD"
check "Onion's green and red with another theme, and on the edge bar" sh -c "f=\$(sed -n '/^static uint32_t osd_volumeColor(int volume, bool mute, bool panel)/,/^}/p' '$OSD'); echo \"\$f\" | grep -A2 'if (!osd_volume_in_accent(accent_themeActive_now(), !config_flag_get(OSD_VOLUME_ONION_FLAG)))' | grep -q 'return OSD_MUTE_ON_COLOR;' && echo \"\$f\" | grep -q 'return OSD_VOLUME_COLOR;'"
check "brightness stays white" grep -q '^#define OSD_BRIGHTNESS_COLOR OSD_COLOR_WHITE$' "$OSD"
end

# The GameSwitcher closed with MENU: the game resumed before
# .runGameSwitcher was removed (after Play Activity, the PNG and 200 ms),
# and MENU pressed again then did nothing (AP, Mini Flip).
# The flag now goes first, and keymon's new GameSwitcher waits for the old
# one to exit (at most 3 s) so two never run together.
begin gameswitcher_menu_again_right_after_closing
GS_OVL="$ROOT/src/gameSwitcher/gs_overlay.h"
KEYMON_MENU="$ROOT/src/keymon/menuButtonAction.h"
resume_body=$(sed -n '/^void overlay_resume(void)/,/^}/p' "$GS_OVL")
flag_line=$(printf '%s\n' "$resume_body" | grep -n 'remove("/mnt/SDCARD/.tmp_update/.runGameSwitcher");' | cut -d: -f1)
unpause_line=$(printf '%s\n' "$resume_body" | grep -n 'retroarch_unpause();' | cut -d: -f1)
check "resume: the flag is removed before the game resumes" sh -c '[ -n "$1" ] && [ -n "$2" ] && [ "$1" -lt "$2" ]' _ "$flag_line" "$unpause_line"
gs_cmd=$(sed -n '/^#define GS_OVERLAY_START_CMD/,/&"$/p' "$KEYMON_MENU" | grep -o '"[^"]*"' | sed 's/^"//; s/"$//' | tr -d '\n')
check "in the background" sh -c 'case "$1" in *") &") exit 0 ;; esac; exit 1' _ "$gs_cmd"
check "keymon starts the GameSwitcher with it" sh -c "sed -n '/^void action_RA_gameSwitcher(void)/,/^}/p' '$KEYMON_MENU' | grep -q 'system(GS_OVERLAY_START_CMD);'"
mkdir -p "$TMP/gsbin"
# pidof: the old GameSwitcher is there for the first N calls
cat > "$TMP/gsbin/pidof" <<'STUB'
#!/bin/sh
n=$(cat "$GS_T/pidof_n" 2>/dev/null || echo 0)
n=$((n + 1)); echo $n > "$GS_T/pidof_n"
[ "$n" -le "$(cat "$GS_T/alive")" ]
STUB
printf '#!/bin/sh\n:\n' > "$TMP/gsbin/usleep"
printf '#!/bin/sh\necho "start $* after $(cat "$GS_T/pidof_n")" >> "$GS_T/log"\nexit 1\n' > "$TMP/gsbin/gameSwitcher"
chmod +x "$TMP/gsbin/pidof" "$TMP/gsbin/usleep" "$TMP/gsbin/gameSwitcher"
run_gs_cmd() {
    rm -f "$TMP/pidof_n" "$TMP/log"
    echo "$1" > "$TMP/alive"
    # without its final "&": run in the foreground here
    GS_T="$TMP" PATH="$TMP/gsbin:$PATH" sh -c "${gs_cmd% &}"
}
run_gs_cmd 0
check "no GameSwitcher left: starts at once" test "$(cat "$TMP/log")" = "start --overlay after 1"
run_gs_cmd 3
check "the old one still exiting: starts once it is gone" test "$(cat "$TMP/log")" = "start --overlay after 4"
run_gs_cmd 1000
check "the old one never exits: starts anyway after 60 waits (3 s)" test "$(cat "$TMP/log")" = "start --overlay after 61"
unset -f run_gs_cmd
unset resume_body flag_line unpause_line gs_cmd
end

# The GameSwitcher over a game ending badly (crash, out of memory): its
# .runGameSwitcher stayed on the card and RetroArch stayed paused, and every
# later MENU returned at once: the game frozen, MENU dead (stability review;
# v5-alpha ba86c834). The flag counts only with a GameSwitcher running, and
# state_changed is touched however it ended.
begin gameswitcher_flag_left_by_a_crash
KEYMON_MENU="$ROOT/src/keymon/menuButtonAction.h"
gs_body=$(sed -n '/^void action_RA_gameSwitcher(void)/,/^}/p' "$KEYMON_MENU")
check "the flag alone no longer stops MENU" sh -c 'printf "%s\n" "$1" | grep -A1 "exists(\"/mnt/SDCARD/.tmp_update/.runGameSwitcher\") &&" | grep -q "process_searchpid(\"gameSwitcher\") != 0)"' _ "$gs_body"
gs_cmd=$(sed -n '/^#define GS_OVERLAY_START_CMD/,/&"$/p' "$KEYMON_MENU" | grep -o '"[^"]*"' | sed 's/^"//; s/"$//' | tr -d '\n')
check "state_changed touched however it ended" sh -c 'case "$1" in *"gameSwitcher --overlay; touch /tmp/state_changed) &") exit 0 ;; esac; exit 1' _ "$gs_cmd"
unset gs_body gs_cmd
end

# The two buttons of a confirmation (GameSwitcher, prompt, infoPanel): B
# had a thick white outline and a lighter fill, A a pink one, and B looked
# selected though A and B are pressed, not chosen (zazzagone). Both now
# have the same thin white outline and fill; the colour stays in the key
# icons.
begin dialog_buttons_look_the_same
DLG="$ROOT/src/common/theme/render/dialog.h"
dlg_body=$(sed -n '/^static void _dialog_button(/,/^}/p' "$DLG")
check "_dialog_button found" test -n "$dlg_body"
check "one outline width for both" sh -c 'printf "%s\n" "$1" | grep -q "int rad = 10.0 \* g_scale, line = 2.0 \* g_scale;"' _ "$dlg_body"
check "a white outline and one fill for both" sh -c 'printf "%s\n" "$1" | grep -q "Uint32 edge = SDL_MapRGB(screen->format, 255, 255, 255);" && printf "%s\n" "$1" | grep -q "Uint32 fill = SDL_MapRGB(screen->format, 46, 46, 49);"' _ "$dlg_body"
check "no pink outline left" sh -c '! printf "%s\n" "$1" | grep -q "255, 143, 143"' _ "$dlg_body"
check "the OK word white, as Cancel's" sh -c '! grep -q "255, 143, 143" "$1" && grep -q "_dialog_label_ok = _dialog_label(lang_get(LANG_OK, LANG_FALLBACK_OK), (SDL_Color){244, 244, 245});" "$1"' _ "$DLG"
unset dlg_body
end

# The recording dot was 24 px and showed in every video (zazzagone): 15 px
# now, its centre at the height of the footer's B circle, where the big
# one was across. The screenshot's white dot goes in the same place.
begin recording_dot_smaller
REC="$ROOT/static/build/.tmp_update/script/screen_recorder.sh"
check "the recording dot at 155,442" sh -c "sed -n '/^show_indicator() {/,/^}/p' '$REC' | grep -q 'imgpop 10000 0 \$rec_icon 155 442 '"
check "rec.png is 15x15" sh -c 'python3 -c "import struct,sys; d=open(sys.argv[1],\"rb\").read(24); sys.exit(0 if struct.unpack(\">II\", d[16:24])==(15,15) else 1)" "$1"' _ "$ROOT/static/build/.tmp_update/res/rec.png"
end

# progressUI counts each item once, with every scraper failure as NOT
# FOUND (tally.h, tested in test_progress_tally.c): a Saturn CD too big for
# a checksum left NOT FOUND at 0, "none so far".
begin progressui_counts_through_the_tally
PUI="$ROOT/src/progressUI/progressUI.c"
check "the lines go through the tally" grep -q 'ProgressOutcome outcome = progress_lineOutcome(line);' "$PUI"
check "@@item starts a new item" grep -q 'progress_tallyNextItem(&tally);' "$PUI"
check "no counter of its own left" sh -c "! grep -q 'notfound++\|found++\|skipped++' '$PUI'"
end

# The look chosen in Tweaks (Bottom, Top or Edge bar) is shown everywhere,
# the games too (Amiga500; osd_panel_used, tested in test_osd_panel.c). The
# edge bar stays the default (migration 00033).
begin osd_panel_chosen_everywhere
check "the panel is decided with the choice and what is on screen" grep -q '_osd_panel = osd_panel_used(config_flag_get(OSD_EDGE_BAR_FLAG), osd_state);' "$ROOT/src/common/system/osd.h"
check "keymon tells the OSD before each key, the GameSwitcher over a game as the GameSwitcher" sh -c 'grep -A2 "^ *osd_setState(osd_state_shown(system_state,$" "$1" | grep -q "exists(\"/mnt/SDCARD/.tmp_update/.runGameSwitcher\")));"' _ "$ROOT/src/keymon/keymon.c"
check "the option's note says so" grep -q 'menus, apps and games: a panel at the' "$ROOT/src/tweaks/menus.h"
end

# The panel outside a game, the edge bar in a game; Tweaks' third choice,
# "Edge bar", shows Onion's bar everywhere (Veuks: the look of Onion, the
# same in the menus, the games and Kids Mode's videos). A flag of its own
# (.osdEdgeBar): the old .osdPanel is on cards from before and is not read.
begin osd_panel_outside_games_edge_bar_in_games
TW="$ROOT/src/tweaks"
check "the old flag no longer decides" sh -c '! grep -q "config_flag_get(OSD_PANEL_FLAG)" "$1"' _ "$ROOT/src/common/system/osd.h"
check "the edge bar's own flag" grep -q '#define OSD_EDGE_BAR_FLAG ".osdEdgeBar"' "$ROOT/src/common/system/osd.h"
check "Tweaks: Bottom, Top and Edge bar" sh -c 'grep -B2 "\.value_labels = {\"Bottom\", \"Top\", \"Edge bar\"}," "$1" | grep -q "\.value_max = 2,"' _ "$TW/menus.h"
check "Tweaks: each choice its flag" sh -c 'f=$(sed -n "/^void action_setOsdStyle/,/^}/p" "$1"); echo "$f" | grep -q "config_flag_set(OSD_PANEL_TOP_FLAG, value == 1);" && echo "$f" | grep -q "config_flag_set(OSD_EDGE_BAR_FLAG, value == 2);"' _ "$TW/actions.h"
check "Tweaks: the style shown with the volume, in its colour (Amiga500)" sh -c 'f=$(sed -n "/^void action_setOsdStyle/,/^}/p" "$1"); echo "$f" | grep -q "osd_showVolumeBar(tweaks_volumeNow(), settings.mute);" && ! echo "$f" | grep -q "osd_showBrightnessBar"' _ "$TW/actions.h"
check "Tweaks: the previews show the volume as it is now, keymon's" sh -c 'f=$(sed -n "/^static int tweaks_volumeNow/,/^}/p" "$1"); echo "$f" | grep -q "GetKeyShm(&shm, MONITOR_VOLUME)" && sed -n "/^void action_setVolumeBarColor/,/^}/p" "$1" | grep -q "osd_showVolumeBar(tweaks_volumeNow(), settings.mute);"' _ "$TW/actions.h"
check "Tweaks follows keymon's bar every frame (osd_follow.h)" sh -c 'grep -A3 "if (acc_ticks >= time_step) {" "$1" | grep -q "if (tweaks_followKeymon(ticks)) {"' _ "$TW/tweaks.c"
check "Tweaks: the value read back" sh -c 'sed -n "/^int value_osdStyle/,/^}/p" "$1" | grep -q "if (config_flag_get(OSD_EDGE_BAR_FLAG))"' _ "$TW/actions.h"
check "Tweaks: the width shown on the edge bar" sh -c 'sed -n "/^void action_meterWidth/,/^}/p" "$1" | tr -d "\n " | grep -q "osd_hideBar();osd_setState(MODE_GAME);osd_showBrightnessBar(settings.brightness);osd_setState(MODE_UNKNOWN);"' _ "$TW/actions.h"
end

# Fast boot had no switch, only a file to make by hand (Machiavallian,
# 4.6.2-tester1): Tweaks' one is the file runtime.sh looks for
begin tweaks_fast_boot
TW="$ROOT/src/tweaks"
flag=$(sed -n 's/^#define FAST_BOOT_FLAG "\(.*\)"$/\1/p' "$TW/actions.h")
check "Tweaks and runtime.sh: the same file" grep -q "^fast_boot_flag=\"\$sysdir/config/${flag:-none}\"\$" "$RUNTIME"
check "the switch turns it on and off" sh -c 'sed -n "/^void action_setFastBoot/,/^}/p" "$1" | grep -qF "config_flag_set(FAST_BOOT_FLAG, ((ListItem *)pt)->value == 1);"' _ "$TW/actions.h"
check "in Home > Startup, as it is now" sh -c 'f=$(sed -n "/^void menu_systemStartup/,/^}/p" "$1"); echo "$f" | grep -qF ".value = config_flag_get(FAST_BOOT_FLAG)," && echo "$f" | grep -qF ".action = action_setFastBoot}," && echo "$f" | grep -qF "list_createWithTitle(3,"' _ "$TW/menus.h"
end

# 4.6.1 had a list of every page, gone with the six tiles (Machiavallian,
# 4.6.2-tester1): the six pages as a list, if it is chosen
begin tweaks_first_page_as_a_list
TW="$ROOT/src/tweaks"
check "the choice is written, the menus made again" sh -c 'f=$(sed -n "/^void action_setTweaksFirstPage/,/^}/p" "$1"); echo "$f" | grep -qF "config_flag_set(TWEAKS_FIRST_LIST_FLAG, ((ListItem *)pt)->value == 1);" && echo "$f" | grep -q "reset_menus = true;"' _ "$TW/actions.h"
check "read when the first page is made" sh -c 'sed -n "/^void menu_root/,/^}/p" "$1" | grep -A1 "if (!_menu_tiles._created) {" | grep -qF "_root_is_list = config_flag_get(TWEAKS_FIRST_LIST_FLAG);"' _ "$TW/menus.h"
check "no tiles then" grep -qF 'return tweaks_onFirstPage() && !_root_is_list;' "$TW/menus.h"
check "X searches from both, and the footer says so" sh -c 'grep -q "changed_key == SW_BTN_X && menu_level == 0) {" "$1" && grep -q "tweaks_onFirstPage() ? 1 : 0;" "$1"' _ "$TW/tweaks.c"
check "Tabs and menus has room for all its items" sh -c 'f=$(sed -n "/^void menu_tabsAndMenus/,/^}/p" "$1"); n=$(echo "$f" | grep -c "list_addItem\|item_tweaksFirstPage"); echo "$f" | grep -q "list_createWithTitle($n,"' _ "$TW/main_menu.h"
end

# The edge bar (the one seen in a game) keeps Onion's green volume, mute
# red; only the panel takes the accent (osd_volume_in_accent, tested in
# test_osd_panel.c). The look is the one on screen, or the one about to be.
begin osd_volume_green_on_the_edge_bar
OSD_H="$ROOT/src/common/system/osd.h"
check "the colour follows the look and the choice" grep -q 'if (!osd_volume_in_accent(accent_themeActive_now(), !config_flag_get(OSD_VOLUME_ONION_FLAG)))' "$OSD_H"
check "the choice's flag: Accent unless Onion is chosen (the default, Amiga500)" grep -q '#define OSD_VOLUME_ONION_FLAG ".osdVolumeOnion"' "$OSD_H"
check "Tweaks: Accent shown when the flag is not there" sh -c 'grep -A8 "\.label = \"Volume color\"," "$1" | grep -q "\.value = config_flag_get(OSD_VOLUME_ONION_FLAG) ? 0 : 1,"' _ "$ROOT/src/tweaks/menus.h"
check "Tweaks: Volume bar color, Onion or Accent" sh -c 'grep -A6 "\.label = \"Volume color\"," "$1" | grep -q "\.value_labels = {\"Onion\", \"Accent\"},"' _ "$ROOT/src/tweaks/menus.h"
check "Tweaks: greyed out with another theme" sh -c 'grep -A6 "\.label = \"Volume color\"," "$1" | grep -q "\.disabled = !accent_themeIsSilky(),"' _ "$ROOT/src/tweaks/menus.h"
check "Tweaks: the flag set" sh -c 'sed -n "/^void action_setVolumeBarColor/,/^}/p" "$1" | grep -q "config_flag_set(OSD_VOLUME_ONION_FLAG, ((ListItem \*)pt)->value == 0);"' _ "$ROOT/src/tweaks/actions.h"
check "Tweaks: the color shown on the indicator chosen, not always the edge bar (Amiga500)" sh -c '! sed -n "/^void action_setVolumeBarColor/,/^}/p" "$1" | grep -q "osd_setState(MODE_GAME);"' _ "$ROOT/src/tweaks/actions.h"
check "Tweaks: Hints and notes has room for all its items" sh -c 'f="$1"; n=$(sed -n "/_menu_hints_notes = list_createWithTitle(/,/menu_stack\[++menu_level\] = &_menu_hints_notes/p" "$f" | grep -c "list_addItem"); m=$(sed -n "s/.*_menu_hints_notes = list_createWithTitle(\([0-9]*\),.*/\1/p" "$f"); [ "$n" -le "$m" ]' _ "$ROOT/src/tweaks/menus.h"
check "Tweaks stops the bar's preview before closing the screen" sh -c 'sed -n "/^    Mix_CloseAudio();/,/^    display_close();/p" "$1" | grep -q "osd_hideBar();"' _ "$ROOT/src/tweaks/tweaks.c"
check "the look on screen, or the one it will have" sh -c 'grep -A1 "bool panel = osd_thread_active ? _osd_panel" "$1" | grep -q "osd_panel_used(config_flag_get(OSD_EDGE_BAR_FLAG), osd_state);"' _ "$OSD_H"
check "the volume shown with it" grep -q 'osd_volumeColor(volume, mute, panel), mute);' "$OSD_H"
check "orange and red when loud, on Onion's bar" sh -c 'sed -n "/^static uint32_t osd_volumeColor/,/^}/p" "$1" | grep -q "switch (osd_volume_level(volume, 20))"' _ "$OSD_H"
check "a dark accent made brighter on the edge bar only" grep -q 'return panel ? light : osd_edge_accent(light);' "$OSD_H"
check "no Accent+dark left (only Onion and Accent, Amiga500)" sh -c '! grep -q "ACCENT_DARK_FLAG\|osd_accent_step\|Accent+dark" "$@"' _ "$OSD_H" "$ROOT/src/common/system/osd_panel.h" "$ROOT/src/tweaks/actions.h" "$ROOT/src/tweaks/menus.h"
end

# The pages' header icons (20x20) are drawn in the middle of their badge
# by Open MainUI: the picture itself must be centred (within half a
# pixel, for an odd height). Wi-Fi and Display were 1 px low (rows 4-17
# and 3-18, the others centred on 9.5; robcodedev).
begin silky_header_icons_centred
if command -v python3 > /dev/null 2>&1 && python3 -c 'import PIL' 2> /dev/null; then
    for f in "$ROOT/static/build/Themes/Silky RedOnion/skin/header"/*.png; do
        check "vertically centred (${f##*/})" python3 -c '
import sys
from PIL import Image
a = Image.open(sys.argv[1]).convert("RGBA").split()[3].point(lambda v: 255 if v > 40 else 0)
b = a.getbbox()
sys.exit(0 if b and abs(b[1] + b[3] - a.height) <= 1 else 1)' "$f"
    done
else
    skip "silky_header_icons_centred (python3 with PIL)"
fi
end

# The same pictures in the RedOnion apps' headers (res/icons/ui, drawn in
# the middle of their badge): Wi-Fi and the monitor were 1 px low too.
begin ui_header_icons_centred
if command -v python3 > /dev/null 2>&1 && python3 -c 'import PIL' 2> /dev/null; then
    for f in "$ROOT/static/build/.tmp_update/res/icons/ui"/*.png; do
        check "vertically centred (${f##*/})" python3 -c '
import sys
from PIL import Image
a = Image.open(sys.argv[1]).convert("RGBA").split()[3].point(lambda v: 255 if v > 40 else 0)
b = a.getbbox()
sys.exit(0 if b and abs(b[1] + b[3] - a.height) <= 1 else 1)' "$f"
    done
else
    skip "ui_header_icons_centred (python3 with PIL)"
fi
end

# Scrape favorites: a game with its cover that only got Game Info media
# (machiavallian's manuals) counted nowhere: the scraper says @@found only
# with PROGRESS_UI, which the favorites' loop can't set (each game would
# then say "@@total 1", "@@item 1"). PROGRESS_RESULTS: the result only.
begin scraper_favorites_count_game_info_only_games
SS="$ROOT/static/build/.tmp_update/script/scraper/scrap_screenscraper.sh"
MENU="$ROOT/static/build/.tmp_update/script/scraper/menu.sh"
check "the result said with PROGRESS_RESULTS too" grep -q 'if \[ -n "$gi_result" \] && \[ -n "$PROGRESS_UI$PROGRESS_RESULTS" \]; then' "$SS"
check "the total and the item still only with PROGRESS_UI" sh -c 'grep -q "^    \[ -n \"\$PROGRESS_UI\" \] && echo \"@@item \$romcount \$romNameNoExtension\"$" "$1"' _ "$SS"
# the loop, run with stand-in scrapers that say what they were given
eval "$(sed -n '/^    Favorites_Loop() {$/,/^    }$/p' "$MENU" | sed 's/^    //')"
sdir=$TMP/s; mkdir -p "$sdir"
printf '#!/bin/sh\necho "ss $1 R=$PROGRESS_RESULTS U=$PROGRESS_UI"\n' > "$sdir/scrap_screenscraper.sh"; chmod +x "$sdir/scrap_screenscraper.sh"
printf 'NES\tMario.nes\n' > "$TMP/list"; list=$TMP/list; count=1
Screenscraper_enabled=true Launchbox_enabled=false Retroarch_enabled=false ScrapeInBackground=false
scraper_tips() { :; }
out=$(SCRAPER_NATIVE=1; unset PROGRESS_UI; Favorites_Loop)
check "the scrapers get PROGRESS_RESULTS, not PROGRESS_UI ($out)" sh -c 'printf "%s\n" "$1" | grep -q "^ss NES R=1 U=$"' _ "$out"
check "the loop says the total and the item" sh -c 'printf "%s\n" "$1" | grep -q "^@@total 1$" && printf "%s\n" "$1" | grep -q "^@@item 1 Mario.nes (NES)$"' _ "$out"
out=$(unset SCRAPER_NATIVE PROGRESS_RESULTS; Favorites_Loop)
check "the terminal menu: no PROGRESS_RESULTS" sh -c 'printf "%s\n" "$1" | grep -q "^ss NES R= U=$"' _ "$out"
unset -f Favorites_Loop scraper_tips
unset sdir list count Screenscraper_enabled Launchbox_enabled Retroarch_enabled ScrapeInBackground
end

# The scrapers waited 2 s at their end to let the terminal show the summary:
# in the new UI its screen shows it, and Scrape favorites runs a scraper for
# every game (46 s of waiting for 23 games, machiavallian).
begin scrapers_no_final_wait_in_the_new_ui
for f in scrap_screenscraper.sh scrap_launchbox.sh scrap_retroarch.sh; do
    F="$ROOT/static/build/.tmp_update/script/scraper/$f"
    check "$f: the wait only in the terminal" grep -q '^\[ -n "$SCRAPER_NATIVE" \] || sleep 2$' "$F"
    check "$f: no other final wait" sh -c '! grep -q "^sleep 2$" "$1"' _ "$F"
done
check "the menu's runs get SCRAPER_NATIVE (Scraper.sh, the environment)" grep -q 'SCRAPER_NATIVE=1 sh "$sysdir/script/scraper/menu.sh"' "$ROOT/static/build/App/romscripts/Scraper.sh"
end

# One game (a game's menu, each favorite): the scrapers looked for it with
# find through the whole console folder, seconds every time for each
# favorite (machiavallian). Now its own path, find only for a subfolder.
begin scrapers_one_game_without_find
mkdir -p "$TMP/Roms/NES/Hacks"
: > "$TMP/Roms/NES/Mario.nes"; : > "$TMP/Roms/NES/Super Mario.nes"; : > "$TMP/Roms/NES/Hacks/Zelda X.nes"
for f in scrap_screenscraper.sh scrap_launchbox.sh scrap_retroarch.sh; do
    F="$ROOT/static/build/.tmp_update/script/scraper/$f"
    eval "$(extract_fn "$F" rom_files | sed "s#/mnt/SDCARD#$TMP#g")"
    check "$f: the loop goes through rom_files" grep -q '^for file in $(rom_files | progress_total); do$' "$F"
    CurrentSystem=NES
    CurrentRom=Mario.nes
    romfilter="-name \"*$(echo "$CurrentRom" | sed -e 's_\[_\\\[_g' -e 's_\]_\\\]_g')*\""
    find() { echo "find called" >> "$TMP/calls"; command find "$@"; }
    : > "$TMP/calls"
    out=$(rom_files)
    check "$f: the game itself, no find" test "$out" = "$TMP/Roms/NES/Mario.nes"
    check "$f: (not Super Mario.nes)" test ! -s "$TMP/calls"
    unset -f find
    CurrentRom="Zelda X.nes"
    romfilter="-name \"*$(echo "$CurrentRom" | sed -e 's_\[_\\\[_g' -e 's_\]_\\\]_g')*\""
    out=$(rom_files)
    check "$f: in a subfolder, found as before ($out)" test "$out" = "$TMP/Roms/NES/Hacks/Zelda X.nes"
    CurrentRom=""; romfilter=""
    out=$(rom_files | sort | tr '\n' '|')
    check "$f: the whole console as before" test "$out" = "$TMP/Roms/NES/Hacks/Zelda X.nes|$TMP/Roms/NES/Mario.nes|$TMP/Roms/NES/Super Mario.nes|"
    unset -f rom_files
done
unset CurrentSystem CurrentRom romfilter out
end

# Game Info: .gameinfo_none (what ScreenScraper has not got) was read whole,
# line by line by the shell, for each wanted item of each game: slow on a
# big console (AyeChihuahua). Now one grep per game, same answers.
begin scraper_gameinfo_none_read_once
SCRAPER_SS="$ROOT/static/build/.tmp_update/script/scraper/scrap_screenscraper.sh"
gi_env
GameInfoMedia="box3d,manual"
mkdir -p "$gi_root/media"
gi_rel="Zelda [!].sfc"; gi_name="Zelda [!]"
printf 'box3d Other.sfc\nmanual Zelda [!].sfc\nbox3d Zelda [!].sfc.bak\n' > "$gi_root/media/.gameinfo_none"
check "noted ones skipped, the rest still missing" test "$(gi_missing | tr '\n' ' ')" = "box3d "
printf 'box3d Zelda [!].sfc\nmanual Zelda [!].sfc' > "$gi_root/media/.gameinfo_none"
check "last line without its end, brackets as they are" test -z "$(gi_missing)"
printf 'box3d Zelda' > "$gi_root/media/.gameinfo_none"
check "part of a line is not it" test "$(gi_missing | tr '\n' ' ')" = "box3d manual "
check "the file read once per game, by grep" sh -c 'sed -n "/^gi_missing() {/,/^}/p" "$1" | grep -q "gi_none_here=\$(grep -F -- \" \$gi_rel\" \"\$gi_root/media/.gameinfo_none\")" && ! sed -n "/^gi_missing() {/,/^}/p" "$1" | grep -q gi_has_line' _ "$SCRAPER_SS"
end

# The recorder's hotkey: MENU+A held 2 s in either order (rec_hotkey.h,
# tested in test_rec_hotkey.c). Armed only with A pressed after MENU, it
# often did nothing (robcodedev); the note did not say to hold it.
begin recorder_hotkey_either_order
K="$ROOT/src/keymon/keymon.c"
check "keymon follows MENU and A with rec_hotkey" sh -c 'grep -A2 "if (ev.code == HW_BTN_MENU || ev.code == HW_BTN_A)" "$1" | grep -q "recHotkey_key(&rec_hotkey, ev.code == HW_BTN_MENU, val == PRESSED,"' _ "$K"
check "the recorder toggled when the hold is due" grep -q 'if (recHotkey_due(&rec_hotkey, (uint32_t)getMilliseconds())) {' "$K"
check "the old A-after-MENU arming is gone" sh -c '! grep -q menuAndAPressed "$1"' _ "$K"
check "the note says to hold it 2 seconds" grep -q '"Hold MENU+A for 2 seconds to start or\\n"' "$ROOT/src/tweaks/menus.h"
end

# Open MainUI 1.2.0 draws every page's title on the left with its icon only
# when the theme says title.align "left" (robcodedev); the grey of the
# lists' values and the arrows on the selected row are the theme's too.
# Sent to robcodedev in the 1.2.0 test theme (29/11) but never added here:
# beta 9's grid of consoles had "Games" centred, without its icon.
begin silky_config_for_open_mainui_1_2
CFG="$ROOT/static/build/Themes/Silky RedOnion/config.json"
if command -v jq > /dev/null 2>&1; then
    check "title on the left" test "$(jq -r '.title.align' "$CFG")" = left
    check "the lists' values in grey" test "$(jq -r '.list.valuecolor' "$CFG")" = "#A3A3A8"
    check "arrows on the selected row" test "$(jq -r '.list.arrows' "$CFG")" = selected
    check "still valid JSON" jq -e . "$CFG"
else
    skip "silky_config_for_open_mainui_1_2 (jq)"
fi
end

# Open MainUI 1.2.1 lays Settings out as Tweaks with list.settingsicons
# "compact" (icons centred on x 34, names from x 65): Silky's 48 px
# pictures hold a 30 px icon in their middle, as that layout expects.
begin silky_settings_icons_compact_for_open_mainui_1_2_1
CFG="$ROOT/static/build/Themes/Silky RedOnion/config.json"
if command -v jq > /dev/null 2>&1; then
    check "compact Settings icons" test "$(jq -r '.list.settingsicons' "$CFG")" = compact
    check "the other list keys kept" test "$(jq -r '.list.arrows + " " + .list.valuecolor' "$CFG")" = "selected #A3A3A8"
else
    skip "silky_settings_icons_compact_for_open_mainui_1_2_1 (jq)"
fi
end

# Open MainUI's Settings list draws each row's icon (48x48, the pictures of
# mainui_stock_setting_icon) in the middle of the row: Wi-Fi's was drawn
# 3.5 px low inside its picture (rows 18-36; robcodedev).
begin silky_settings_icons_centred
if command -v python3 > /dev/null 2>&1 && python3 -c 'import PIL' 2> /dev/null; then
    for n in icon-Shutdown icon-brightness-48 icon-setting-wifi color icon-theme fixit icon-language-48 sound-icon icon-sleep-48 icon-device-info-48; do
        f="$ROOT/static/build/Themes/Silky RedOnion/skin/$n.png"
        [ -f "$f" ] || continue
        check "vertically centred ($n.png)" python3 -c '
import sys
from PIL import Image
a = Image.open(sys.argv[1]).convert("RGBA").split()[3].point(lambda v: 255 if v > 40 else 0)
b = a.getbbox()
sys.exit(0 if b and abs(b[1] + b[3] - a.height) <= 1 else 1)' "$f"
    done
else
    skip "silky_settings_icons_centred (python3 with PIL)"
fi
end

# "Delete media of deleted games": the screen stayed black while it looked
# for the files and deleted them (machiavallian). Without the terminal,
# "Looking for..." goes to the screen file and shows only at the next
# message: now a waiting screen (infoPanel) stays up until the job ends.
begin scraper_waiting_screen_while_cleaning_media
menu_fn() { sed -n "/^$1 *()/,/^}/p" "$SCRAPER_MENU"; }
SCRAPER_MENU="$ROOT/static/build/.tmp_update/script/scraper/menu.sh"
{ menu_fn Clean_Media; menu_fn Scrape_All_Consoles; } |
    sed "s|/mnt/SDCARD/.tmp_update/script/shellect.sh|cm_shellect|; s|sh \"\$clean\"|cm_clean|" > "$TMP/cm.sh"
ui_busy() { echo "busy $1" >> "$TMP/calls"; }
ui_busy_end() { echo "busy_end" >> "$TMP/calls"; }
cm_clean() { # what clean_media.sh prints, and when it ran
    echo "clean $*" >> "$TMP/calls"
    [ "$1" = "--delete" ] && shift
    echo "$TMP/cm_x.png"
}
cm_shellect() { cat > /dev/null; head -n 1 "$TMP/cm_answer"; }
clear() { :; }
press_a() { :; }
Menu_Main() { :; }
Consoles_List() { echo "consoles" >> "$TMP/calls"; }
. "$TMP/cm.sh"
echo x > "$TMP/cm_x.png"
echo "Delete 1 files (0.0 MB)" > "$TMP/cm_answer"
: > "$TMP/calls"
Clean_Media /mnt/SDCARD/Roms/GB > /dev/null
calls=$(tr '\n' '|' < "$TMP/calls")
check "a waiting screen while it looks and while it deletes ($calls)" test "$calls" = "busy Looking for media of deleted games (GB)...|clean /mnt/SDCARD/Roms/GB|busy_end|busy Deleting...|clean --delete /mnt/SDCARD/Roms/GB|busy_end|"
: > "$TMP/calls"
(Scrape_All_Consoles > /dev/null 2>&1)
calls=$(tr '\n' '|' < "$TMP/calls")
check "all consoles: a waiting screen while it looks ($calls)" test "${calls%%busy_end|*}" = "busy Looking for consoles with games...|consoles|"
# The native ones: infoPanel until the flag, gone before the next screen
native=$(sed -n '/^if \[ -n "\$SCRAPER_NATIVE" \]; then$/,/^fi$/p' "$SCRAPER_MENU" | sed -n '/^    ui_busy() {/,/^    }/p; /^    ui_busy_end() {/,/^    }/p')
check "native: dismissed by infoPanel's flag" sh -c 'printf "%s" "$1" | grep -q "touch /tmp/dismiss_info_panel"' _ "$native"
eval "$(printf '%s\n' "$native" | sed "s|/tmp/dismiss_info_panel|$TMP/dismiss|g")"
# infoPanel --persistent: up until the flag, which it removes on its way out
infoPanel() { echo "infoPanel $*" >> "$TMP/calls"; while [ ! -f "$TMP/dismiss" ]; do sleep 0.1; done; rm -f "$TMP/dismiss"; echo closed >> "$TMP/calls"; }
touch "$TMP/dismiss"
: > "$TMP/calls"
ui_busy "Deleting..."
sleep 0.3
calls=$(tr '\n' '|' < "$TMP/calls")
check "native: infoPanel stays up, an old flag cleared first ($calls)" test "$calls" = "infoPanel -t Scraper -m Deleting... --persistent|"
ui_busy_end
calls=$(tr '\n' '|' < "$TMP/calls")
check "native: ui_busy_end closes it and waits ($calls)" test "$calls" = "infoPanel -t Scraper -m Deleting... --persistent|closed|"
unset native
unset -f menu_fn ui_busy ui_busy_end cm_clean cm_shellect clear press_a Menu_Main Consoles_List Clean_Media Scrape_All_Consoles infoPanel
end

# ---- infoPanel: Y does nothing in the dialog box (it answered OK) ----

begin infopanel_y_ignored_in_the_dialog
# In the box Y has no header or footer to hide. "break" left the switch with
# navigation_pressed still true: the question closed with exit code 0, as A,
# and Netplay's "join?" went on (review). "continue" waits for a key.
y_case=$(sed -n '/case SW_BTN_Y:/,/case \|default:/p' "$ROOT/src/infoPanel/infoPanel.c" | sed -n '/if (dialog_mode)/{n;p;q}' | tr -d ' \t')
check "Y in the box waits for another key (found: ${y_case:-nothing})" test "$y_case" = "continue;"
end
# ---- All games: one list of every console's games (Tweaks > Look and feel) ----

if ! command -v sqlite3 > /dev/null 2>&1 || ! command -v jq > /dev/null 2>&1; then
    skip all_games_list "sqlite3 and jq"
else
begin all_games_list
AG="$ROOT/static/build/.tmp_update/script/all_games.sh"
SD="$TMP/sd"
mkdir -p "$SD/Emu/GBA" "$SD/Emu/NDS" "$SD/Emu/VB" "$SD/Emu/MD" "$SD/Emu/PCE" "$SD/Roms/GBA/Imgs" "$SD/Roms/MD" "$SD/Roms/PCE" "$SD/Roms/NDS" "$SD/Roms/VB/Imgs"
for c in GBA NDS VB; do
    printf '{\n\t"label":\t"%s",\n\t"launch":\t"launch.sh",\n\t"rompath":\t"../../Roms/%s"\n}\n' "$c" "$c" > "$SD/Emu/$c/config.json"
done
# hidden consoles (Manage consoles, Search) are left out; "hide": 0 is shown
printf '{"label": "MD", "launch": "launch.sh", "rompath": "../../Roms/MD", "hide": 1}\n' > "$SD/Emu/MD/config.json"
printf '{"label": "PCE", "launch": "launch.sh", "rompath": "../../Roms/PCE", "hide": true}\n' > "$SD/Emu/PCE/config.json"
jq '.hide = 0' "$SD/Emu/GBA/config.json" > "$TMP/gba.json" && mv "$TMP/gba.json" "$SD/Emu/GBA/config.json"
mkcache() { # console, then rows: disp|path|type
    db="$SD/Roms/$1/$1_cache6.db"
    rm -f "$db"
    sqlite3 "$db" "CREATE TABLE $1_roms (id INTEGER PRIMARY KEY, disp TEXT, path TEXT, imgpath TEXT, type INTEGER, ppath TEXT, pinyin TEXT, cpinyin TEXT);"
    shift
    for row in "$@"; do
        sqlite3 "$db" "INSERT INTO $(basename "$(dirname "$db")")_roms (disp, path, imgpath, type, ppath, pinyin, cpinyin) VALUES ('${row%%|*}', '$(echo "$row" | cut -d'|' -f2)', '', $(echo "$row" | cut -d'|' -f3), '.', '', '');"
    done
}
mkcache GBA "Metroid|/mnt/SDCARD/Roms/GBA/Metroid.gba|0" "Zelda|/mnt/SDCARD/Roms/GBA/Zelda.gba|0" \
    "Hacks|/mnt/SDCARD/Roms/GBA/Hacks|1" "~Refresh roms|/mnt/SDCARD/Roms/GBA/refresh.miyoocmd|0"
mkcache MD "Sonic|/mnt/SDCARD/Roms/MD/Sonic.md|0"
# Search's results left there: its config.json as SearchFilter ships it
# (res/search_config.json, no "externalcache"), a hit written twice and a row
# that is not a game, all type 0
mkdir -p "$SD/Emu/SEARCH" "$SD/App/Search/data"
cat > "$SD/Emu/SEARCH/config.json" << 'EOF'
{
"label":" Search ",
"icon":"../../Icons/Default/search.png",
"iconsel":"../../Icons/Default/search.png",
"launch":"../../App/Search/launch.sh",
"rompath":"../../App/Search/data",
"imgpath":"../../App/Search/data/Imgs",
"useswap":1,
"shortname":0,
"hidebios":0,
"extlist":"miyoocmd"
}
EOF
sqlite3 "$SD/App/Search/data/data_cache6.db" "CREATE TABLE data_roms (id INTEGER PRIMARY KEY, disp TEXT, path TEXT, imgpath TEXT, type INTEGER, ppath TEXT, pinyin TEXT, cpinyin TEXT);
INSERT INTO data_roms (disp, path, imgpath, type, ppath, pinyin, cpinyin) VALUES
 ('Metroid', '/mnt/SDCARD/Emu/GBA/launch.sh:/mnt/SDCARD/Roms/GBA/Metroid.gba', '', 0, 'GBA', '', ''),
 ('Metroid', '/mnt/SDCARD/Emu/GBA/launch.sh:/mnt/SDCARD/Roms/GBA/Metroid.gba', '', 0, 'All systems', '', ''),
 ('No results', 'clear', '', 0, '.', '', '');"
mkcache PCE "Bonk|/mnt/SDCARD/Roms/PCE/Bonk.pce|0"
# NDS has games but was never opened (its list is an empty file); VB has none
touch "$SD/Roms/NDS/Mario.nds" "$SD/Roms/NDS/NDS_cache6.db" "$SD/Roms/GBA/Metroid.gba"
export ALL_GAMES_TEMPLATE="$ROOT/static/build/.tmp_update/res/all_games"
run() { ALL_GAMES_SD="$SD" ALL_GAMES_SQLITE=sqlite3 ALL_GAMES_JQ=jq ALL_GAMES_RESULT="$TMP/result" sh "$AG" "$@"; }
LIST="$SD/App/AllGames/data/data_cache6.db"
jqt() { jq -e "$@" > /dev/null; }
games() { sqlite3 "$LIST" "SELECT count(*) FROM data_roms;"; }

check "not in the update package (it would reset the user's choice)" test ! -e "$ROOT/static/build/Emu/AllGames"
check "template hidden, a Search-style list" jqt '.hide == 1 and .externalcache == 1 and .rompath == "../../App/AllGames/data"' "$ALL_GAMES_TEMPLATE/config.json"
check "template right after Search (order 10)" jqt '.order == 20' "$ALL_GAMES_TEMPLATE/config.json"
run off
check "off before ever on: nothing made" test ! -e "$SD/Emu/AllGames"
run refresh
check "refresh before ever on: nothing made" test ! -e "$SD/App/AllGames"
run on; status=$?
check "on: entry made from the template" test -x "$SD/Emu/AllGames/launch.sh"
check "on: done (exit $status)" test "$status" -eq 0
check "on: the games only, no folder, ~ row, command or hidden console ($(games))" test "$(games)" = 2
check "on: nothing from Search's results" test "$(sqlite3 "$LIST" "SELECT count(*) FROM data_roms WHERE path LIKE '%Search%' OR path = 'clear';")" = 0
check "on: each game starts from its own console" test "$(sqlite3 "$LIST" "SELECT path FROM data_roms WHERE disp = 'Metroid';")" = "$SD/Emu/GBA/launch.sh:/mnt/SDCARD/Roms/GBA/Metroid.gba"
check "on: one flat list" test "$(sqlite3 "$LIST" "SELECT count(*) FROM data_roms WHERE ppath = '.' AND type = 0;")" = 2
check "on: result has the count, then the console never opened" test "$(tr '\n' ' ' < "$TMP/result")" = "2 NDS "
check "on: shown (hide 0)" jqt '.hide == 0' "$SD/Emu/AllGames/config.json"
check "on: the other keys kept" jqt '.externalcache == 1 and .label == "All games" and .order == 20' "$SD/Emu/AllGames/config.json"
check "on: no .tmp left" test ! -e "$LIST.tmp"

run off
check "off: hidden" jqt '.hide == 1' "$SD/Emu/AllGames/config.json"
check "off: the list stays" test "$(games)" = 2
mkcache GBA "Metroid|/mnt/SDCARD/Roms/GBA/Metroid.gba|0"
run refresh
check "refresh while hidden: list not rebuilt" test "$(games)" = 2
run on
check "on again: the list already made is used ($(games))" test "$(games)" = 2
check "on again: result has its count and the console never opened (Rob)" test "$(tr '\n' ' ' < "$TMP/result")" = "2 NDS "
run refresh
check "refresh while shown: rebuilt from the consoles' lists ($(games))" test "$(games)" = 1
mkcache GBA "Metroid|/mnt/SDCARD/Roms/GBA/Metroid.gba|0" "Zelda|/mnt/SDCARD/Roms/GBA/Zelda.gba|0" "Golden Sun|/mnt/SDCARD/Roms/GBA/Golden Sun.gba|0"
run refresh
check "refresh again: rebuilt ($(games))" test "$(games)" = 3

# A list that cannot be made: the old one stays, the entry is not shown.
run off
ALL_GAMES_SD="$SD" ALL_GAMES_SQLITE=false ALL_GAMES_JQ=jq ALL_GAMES_RESULT="$TMP/result" sh "$AG" on; status=$?
check "sqlite failing: exit 1 ($status)" test "$status" -eq 1
check "sqlite failing: old list kept" test "$(games)" = 3
check "sqlite failing: still hidden" jqt '.hide == 1' "$SD/Emu/AllGames/config.json"
rm -f "$SD/Roms/GBA/GBA_cache6.db" "$LIST"
run on; status=$?
check "no console opened yet: exit 2 ($status)" test "$status" -eq 2
check "no console opened yet: no empty list, entry hidden" sh -c "test ! -e '$LIST' && jq -e '.hide == 1' '$SD/Emu/AllGames/config.json' > /dev/null"
check "no console opened yet: result says 0 and names the consoles to open" test "$(tr '\n' ' ' < "$TMP/result")" = "0 GBA NDS "
unset -f mkcache run games jqt
unset ALL_GAMES_TEMPLATE
end
fi

# Tweaks' welcome note: the heading ":: TOOLTIPS ::" was centred over a text
# on the left (f1787a00); every line of a note is on the left now (Amiga500).
begin note_heading_on_the_left
TB="$ROOT/src/common/theme/render/textbox.h"
check "no line of a note centred for its \"::\"" sh -c "! grep -q 'strncmp(lines\[i\], \"::\", 2)' '$TB'"
check "the note still has its heading" grep -q '":: TOOLTIPS ::\\n"' "$ROOT/src/tweaks/tweaks.c"
end

# Tweaks' welcome note said "Press any button to close", and X did nothing
# (Amiga500); then "Press A to close", wrong with A and B swapped (a
# review): its button is drawn under it, as the keys are set.
begin welcome_note_names_its_button
check "the welcome draws its button" grep -q '__showInfoDialogButton("Welcome to Tweaks!",' "$ROOT/src/tweaks/tweaks.c"
check "the menu's note draws its button" grep -q '__showInfoDialogButton("Tweaks has a new menu",' "$ROOT/src/tweaks/tweaks.c"
check "no note writes A in its text" sh -c "! grep -qE 'Press A to close|A opens it there' '$ROOT/src/tweaks/tweaks.c' '$ROOT/src/tweaks/menus.h'"
check "not any button" sh -c "! grep -q 'Press any button to close' '$ROOT/src/tweaks/tweaks.c'"
end

# All games' notes in Tweaks named no button (Amiga500): A's button is drawn
# under them (Rob, see all_games_notes_have_the_a_button).
begin all_games_notes_name_their_button
check "Show All games first shows A's button" grep -q '__showInfoDialogButton("All games", "Show All games first.")' "$ROOT/src/tweaks/all_games_menu.h"
end

# Open MainUI 1.2.0 rc4 draws its confirmations (Shutdown...) as RedOnion's
# dialog box when the theme asks for it: Silky RedOnion does, with the
# colours of theme/render/dialog.h (robcodedev's keys, tried on the Plus).
begin silky_redonion_modern_dialogs
CFG="$ROOT/static/build/Themes/Silky RedOnion/config.json"
check "the theme's config.json is valid JSON" python3 -c 'import json,sys; json.load(open(sys.argv[1]))' "$CFG"
check "dialog style modern, with the box's colours" python3 -c '
import json,sys
d=json.load(open(sys.argv[1])).get("dialog",{})
assert d.get("style")=="modern"
assert d.get("background")=="#2E2E31" and d.get("titlecolor")=="#F4F4F5" and d.get("textcolor")=="#C8C8CE"
assert d.get("buttoncolor")=="#F4F4F5" and d.get("bordercolor")=="#F4F4F5"
' "$CFG"
end

# Notes under the list off by default (Amiga500, 4.6.0-b1): larger rows,
# SELECT shows the note. Once per SD card, as 00029: new installs and the
# update get .tweaksNoteBoxOff, On chosen later in Tweaks stays on.
begin migration_note_box_off_by_default
MIG32="$ROOT/static/build/.tmp_update/script/migration/00032_note_box_off_default.sh"
check "the migration is there" test -f "$MIG32"
rm -rf "$TMP/cfg32"
NOTE_BOX_CONFIG="$TMP/cfg32/.tweaksNoteBoxOff" sh "$MIG32" 2> /dev/null; rc=$?
check "the flag made, folder too" test $rc -eq 0 -a -f "$TMP/cfg32/.tweaksNoteBoxOff"
# Turned on by hand in Tweaks (config_flag_set leaves .tweaksNoteBoxOff_):
# that choice is kept.
rm -rf "$TMP/cfg32"; mkdir -p "$TMP/cfg32"; : > "$TMP/cfg32/.tweaksNoteBoxOff_"
NOTE_BOX_CONFIG="$TMP/cfg32/.tweaksNoteBoxOff" sh "$MIG32" 2> /dev/null
check "On chosen in Tweaks stays on" test ! -e "$TMP/cfg32/.tweaksNoteBoxOff"
check "only one migration 00032" test "$(ls "$ROOT/static/build/.tmp_update/script/migration/" | grep -c '^00032_')" -eq 1
rm -rf "$TMP/cfg32"
end

# Volume/brightness indicator: the edge bar everywhere by default, in the
# accent (Volume bar color's default), Amiga500 4.6.0-b1. Once per SD card;
# a panel chosen in Tweaks before (config_flag_set leaves .osdEdgeBar_) or
# after is kept.
# Console list rows: RedOnion shows the console pictures (list.row_icon
# "console") by default, Open MainUI the folder icon (Amiga500, 7/12).
begin migration_00036_row_icons_console_default
MIG="$ROOT/static/build/.tmp_update/script/migration/00036_row_icons_console_default.sh"
C="$TMP/console-view.json"
m36() { CONSOLE_VIEW_CONFIG="$C" JQ="$(command -v jq)" sh "$MIG"; }
check "the migration exists" test -f "$MIG"
check "only one migration 00036" test "$(ls "$ROOT/static/build/.tmp_update/script/migration/" | grep -c '^00036_')" -eq 1
# as migration 00026 writes it for a new install
printf '{\n\t"thumbs":\t"/mnt/SDCARD/miyoo/app/consoles",\n\t"count":\tfalse\n}\n' > "$C"
m36
check "new install: Console" jq -e '.list.row_icon == "console" and .thumbs == "/mnt/SDCARD/miyoo/app/consoles" and .count == false' "$C"
printf '{"games": "list", "list": {"thumbs": true}}\n' > "$C"
m36
check "an update: Console, the rest kept" jq -e '.list.row_icon == "console" and .list.thumbs == true and .games == "list"' "$C"
printf '{"list": {"row_icon": "folder"}}\n' > "$C"
m36
check "a choice already made stays" jq -e '.list.row_icon == "folder"' "$C"
printf '{"list": {"folder_icon": false}}\n' > "$C"
m36
check "the old switch off (no icons) stays" jq -e '.list.row_icon == null and .list.folder_icon == false' "$C"
printf '{ broken\n' > "$C"
m36
check "a file jq cannot read is left alone" test "$(cat "$C")" = "{ broken"
printf '{"list": 3}\n' > "$C"
m36
check "a list that is not an object is left alone" jq -e '.list == 3' "$C"
rm -f "$C"
m36
check "no console-view.json (no console pictures): nothing made" test ! -e "$C"
check "no temporary file left" test -z "$(ls "$TMP" | grep 'console-view.json.tmp')"
# Synced before the rename (power cuts): a sync stub notes whether the old
# console-view.json is still in place and the new one ready beside it
mkdir -p "$TMP/syncbin36"
printf '#!/bin/sh\n[ -s "%s.tmp" ] && ! grep -q row_icon "%s" && echo before >> "%s"\n' \
    "$C" "$C" "$TMP/synced36" > "$TMP/syncbin36/sync"
chmod +x "$TMP/syncbin36/sync"
printf '{"list": {"thumbs": true}}\n' > "$C"
PATH="$TMP/syncbin36:$PATH" m36
check "synced while the new file waits beside the old one" grep -q before "$TMP/synced36"
check "then in place, no temporary file left" sh -c '[ "$(jq -r .list.row_icon "$1")" = console ] && [ ! -e "$1.tmp" ]' _ "$C"
unset -f m36
end

# Apps as a grid by default (console-view.json "apps": "grid", Open MainUI
# 1.2.1; Amiga500, 14/12), once, and again by Reset system tweaks.
begin migration_00044_apps_grid_default
MIG="$ROOT/static/build/.tmp_update/script/migration/00044_apps_grid_default.sh"
C="$TMP/cv44/console-view.json"
m44() { CONSOLE_VIEW_CONFIG="$C" JQ="$(command -v jq)" sh "$MIG"; }
check "the migration exists, executable" test -x "$MIG"
check "only one migration 00044" test "$(ls "$ROOT/static/build/.tmp_update/script/migration/" | grep -c '^00044_')" -eq 1
rm -rf "$TMP/cv44"
m44
check "no console-view.json: made with the grid" jq -e '. == {apps: "grid"}' "$C"
printf '{\n\t"thumbs":\t"/mnt/SDCARD/miyoo/app/consoles",\n\t"list":\t{"row_icon": "console"}\n}\n' > "$C"
m44
check "an update: the grid, the rest kept" jq -e '.apps == "grid" and .thumbs == "/mnt/SDCARD/miyoo/app/consoles" and .list.row_icon == "console"' "$C"
printf '{"apps": "list"}\n' > "$C"
m44
check "List chosen in Tweaks stays" jq -e '.apps == "list"' "$C"
printf '{ broken\n' > "$C"
m44
check "a file jq cannot read is left alone" test "$(cat "$C")" = "{ broken"
printf '[1]\n' > "$C"
m44
check "not an object: left alone" jq -e '. == [1]' "$C"
check "no temporary file left" test ! -e "$C.tmp"
check "Reset system tweaks runs it again" grep -q '"00044_apps_grid_default.sh",' "$ROOT/src/tweaks/reset_keep.h"
unset -f m44
end

begin install_keeps_hidden_and_ordered_apps
INST="$ROOT/static/dist/miyoo/app/.tmp_update/install.sh"
W="$TMP/apps_keep"; rm -rf "$W"; mkdir -p "$W/App/Quick Guide" "$W/App/Tweaks" "$W/App/Gallery"
{
    for fn in app_json_number app_json_set apps_choices_save apps_choices_restore; do
        extract_fn "$INST" $fn
    done
} > "$W/fns.sh"
printf '{\n\t"label":\t"Quick Guide",\n\t"hide":\ttrue,\n\t"order":\t3\n}\n' > "$W/App/Quick Guide/config.json"
printf '{"label": "Tweaks", "order": 5}\n' > "$W/App/Tweaks/config.json"
printf '{"label": "Gallery"}\n' > "$W/App/Gallery/config.json"
for shell in sh "busybox sh"; do
    cp "$W/App/Quick Guide/config.json" "$W/qg.json"; cp "$W/App/Tweaks/config.json" "$W/tw.json"
    $shell -c ". '$W/fns.sh'; APPS_DIR='$W/App'; APPS_CHOICES='$W/choices'; apps_choices_save
        # the core zip: config.json without hide or order
        printf '{\n\t\"label\":\t\"Quick Guide\"\n}\n' > '$W/App/Quick Guide/config.json'
        printf '{\"label\": \"Tweaks\", \"order\": 0}\n' > '$W/App/Tweaks/config.json'
        apps_choices_restore"
    check "$shell: a hidden app stays hidden, in its place" jq -e '.hide == true and .order == 3 and .label == "Quick Guide"' "$W/App/Quick Guide/config.json"
    check "$shell: an ordered app keeps its place" jq -e '.order == 5' "$W/App/Tweaks/config.json"
    check "$shell: an app with neither is untouched" jq -e '. == {label: "Gallery"}' "$W/App/Gallery/config.json"
    check "$shell: nothing left aside" test ! -e "$W/choices"
    cp "$W/qg.json" "$W/App/Quick Guide/config.json"; cp "$W/tw.json" "$W/App/Tweaks/config.json"
done
check "install_core keeps them round the core zip" \
    sh -c 'sed -n "/^install_core() {/,/^}/p" "$1" | grep -A1 "^    apps_choices_save$" | grep -q unzip_progress' _ "$INST"
# An update cut short (review): the choices were in /tmp, lost with the
# power, and a failed 7z rebooted before putting them back.
for shell in sh "busybox sh"; do
    cp "$W/App/Quick Guide/config.json" "$W/qg.json"
    $shell -c ". '$W/fns.sh'; APPS_DIR='$W/App'; APPS_CHOICES='$W/choices'; apps_choices_save
        # power lost halfway: the zip's config.json, the choices still aside
        printf '{\n\t\"label\":\t\"Quick Guide\"\n}\n' > '$W/App/Quick Guide/config.json'
        # the next attempt saves again: what it finds must not replace them
        apps_choices_save
        apps_choices_restore"
    check "$shell: after an update cut short, still hidden, in its place" jq -e '.hide == true and .order == 3' "$W/App/Quick Guide/config.json"
    check "$shell: nothing left aside after it" test ! -e "$W/choices"
    cp "$W/qg.json" "$W/App/Quick Guide/config.json"
done
check "kept on the card, not in /tmp" grep -q '^APPS_CHOICES=${APPS_CHOICES:-/mnt/SDCARD/.tmp_update/config/.apps_choices}$' "$INST"
check "a failed extraction puts them back before the reboot" \
    sh -c 'sed -n "/^unzip_progress() {/,/^}/p" "$1" | sed -n "/Installation failed/,/installer_reboot/p" | grep -q "apps_choices_restore"' _ "$INST"
end

begin migration_00045_buttons_without_sort_apps
MIG="$ROOT/static/build/.tmp_update/script/migration/00045_buttons_without_sort_apps.sh"
K="$TMP/km45/keymap.json"
m45() { KEYMAP_CONFIG="$K" JQ="$(command -v jq)" sh "$MIG"; }
check "the migration exists, executable" test -x "$MIG"
check "only one migration 00045" test "$(ls "$ROOT/static/build/.tmp_update/script/migration/" | grep -c '^00045_')" -eq 1
rm -rf "$TMP/km45"; mkdir -p "$TMP/km45"
m45
check "no keymap.json: none made" test ! -e "$K"
printf '{\n\t"mainui_single_press":\t1,\n\t"mainui_button_x":\t"tool:sort_apps_az",\n\t"mainui_button_y":\t"tool:sort_apps_za"\n}\n' > "$K"
m45
check "both sort tools cleared, the rest kept" jq -e '.mainui_button_x == "" and .mainui_button_y == "" and .mainui_single_press == 1' "$K"
printf '{"mainui_button_x": "tool:sort_apps_za", "mainui_button_y": "app:Gallery"}\n' > "$K"
m45
check "only the sort tool cleared" jq -e '.mainui_button_x == "" and .mainui_button_y == "app:Gallery"' "$K"
printf '{"mainui_button_x": "tool:recents", "mainui_button_y": false}\n' > "$K"
cp "$K" "$K.before"
m45
check "other tools and false: the file untouched" cmp -s "$K" "$K.before"
printf '{ broken\n' > "$K"
m45
check "a file jq cannot read is left alone" test "$(cat "$K")" = "{ broken"
check "no temporary file left" test ! -e "$K.tmp"
unset -f m45
end

begin migration_00046_apps_back_from_app_temp
MIG="$ROOT/static/build/.tmp_update/script/migration/00046_apps_back_from_app_temp.sh"
SD46="$TMP/sd46"
m46() { SDCARD_ROOT="$SD46" sh "$MIG"; }
check "the migration exists, executable" test -x "$MIG"
check "only one migration 00046" test "$(ls "$ROOT/static/build/.tmp_update/script/migration/" | grep -c '^00046_')" -eq 1
rm -rf "$SD46"; mkdir -p "$SD46/App/Gallery"
m46
check "no App.temp: nothing done" test -d "$SD46/App/Gallery"
mkdir -p "$SD46/App.temp/Quick Guide" "$SD46/App.temp/Gallery"
echo stranded > "$SD46/App.temp/Quick Guide/config.json"
echo old > "$SD46/App.temp/Gallery/config.json"
m46
check "a stranded app back in App" test "$(cat "$SD46/App/Quick Guide/config.json")" = stranded
check "not over an app of the same name" test ! -e "$SD46/App/Gallery/config.json"
check "the one that could not go stays in App.temp" test -e "$SD46/App.temp/Gallery/config.json"
rm -rf "$SD46/App.temp/Gallery"
m46
check "App.temp gone once empty" test ! -e "$SD46/App.temp"
unset -f m46
end

# dsfast installed by hand (its release zip in Emu/NDS) stopped working
# after an update: the update copies DraStic again, launch.sh included,
# and the launcher starts dsfast only from Emu/NDS/dsfast (the package).
# Migration 00048 installs the package when the manual one is found.
begin migration_00048_dsfast_manual_to_package
MIG="$ROOT/static/build/.tmp_update/script/migration/00048_dsfast_manual_to_package.sh"
SD48="$TMP/sd48"
PKG48="$SD48/App/PackageManager/data/Emu/Nintendo - DS (dsfast for DraStic)/Emu/NDS/dsfast"
m48() { SDCARD_ROOT="$SD48" sh "$MIG"; }
check "the migration exists, executable" test -x "$MIG"
check "only one migration 00048" test "$(ls "$ROOT/static/build/.tmp_update/script/migration/" | grep -c '^00048_')" -eq 1
rm -rf "$SD48"; mkdir -p "$SD48/Emu/NDS/libs" "$PKG48/libs"
echo pkg-launch > "$PKG48/launch.sh"; echo pkg-lib > "$PKG48/libs/libdsfast.so"; echo src > "$PKG48/SOURCE-dsfast.txt"
m48
check "no manual dsfast: nothing installed" test ! -e "$SD48/Emu/NDS/dsfast"
echo manual > "$SD48/Emu/NDS/libs/libdsfast.so"
m48
check "manual dsfast found: the package's launcher in Emu/NDS/dsfast" test "$(cat "$SD48/Emu/NDS/dsfast/launch.sh")" = pkg-launch
check "and its libraries" test "$(cat "$SD48/Emu/NDS/dsfast/libs/libdsfast.so")" = pkg-lib
check "and its source notice" test -e "$SD48/Emu/NDS/dsfast/SOURCE-dsfast.txt"
check "no temporary folder left" test ! -e "$SD48/Emu/NDS/dsfast.tmp"
check "the manual library left where it was" test "$(cat "$SD48/Emu/NDS/libs/libdsfast.so")" = manual
echo mine > "$SD48/Emu/NDS/dsfast/launch.sh"
m48
check "a package already there is left alone" test "$(cat "$SD48/Emu/NDS/dsfast/launch.sh")" = mine
rm -rf "$SD48/Emu/NDS/dsfast"; mkdir -p "$SD48/Emu/NDS/dsfast.tmp"; echo half > "$SD48/Emu/NDS/dsfast.tmp/launch.sh"
m48
check "a copy cut short by a power loss is made again" test "$(cat "$SD48/Emu/NDS/dsfast/launch.sh")" = pkg-launch
rm -rf "$SD48/Emu/NDS/dsfast" "$PKG48"
m48
check "no package on the card: nothing done, no error" sh -c "test ! -e '$SD48/Emu/NDS/dsfast' && SDCARD_ROOT='$SD48' sh '$MIG'"
unset -f m48
end

# Migration 00049: the fixed picture in a PAC-MIYOO already installed. The
# old one is known by its md5: md5sum is a stand-in that gives it for "old".
begin migration_00049_pac_miyoo_tile
MIGDIR="$ROOT/static/build/.tmp_update/script/migration"
MIG="$MIGDIR/00049_pac_miyoo_tile.sh"
NEW49="$MIGDIR/data/00049_pac_miyoo_tile.png"
FIX49="$ROOT/.github/theme-fixes/PAC-MIYOO"
T49="$TMP/sd49/Themes/PAC-MIYOO by A/skin"
mkdir -p "$TMP/stub49" "$T49" "$TMP/sd49/Themes/Other by B/skin"
printf '#!/bin/sh\nread -r line\n[ "$line" = old ] && echo "%s  -" || echo "0123  -"\n' "$(cut -d' ' -f1 "$FIX49/replaces.md5")" > "$TMP/stub49/md5sum"
chmod +x "$TMP/stub49/md5sum"
m49() { PATH="$TMP/stub49:$PATH" SDCARD_ROOT="$TMP/sd49" sh "$MIG"; }
check "the migration exists, executable" test -x "$MIG"
check "only one migration 00049" test "$(ls "$MIGDIR/" | grep -c '^00049_')" -eq 1
check "the same picture as in the theme's zip" cmp -s "$NEW49" "$FIX49/skin/bg-game-item-f.png"
echo old > "$T49/bg-game-item-f.png"; echo old > "$T49/bg-game-item-n.png"
echo old > "$TMP/sd49/Themes/Other by B/skin/bg-game-item-f.png"
m49; rc=$?
check "exits 0" test "$rc" -eq 0
check "the installed theme gets the fixed picture" cmp -s "$T49/bg-game-item-f.png" "$NEW49"
check "no temporary file left" test ! -e "$T49/bg-game-item-f.png.tmp"
check "its other pictures as they were" test "$(cat "$T49/bg-game-item-n.png")" = old
check "another theme is not touched" test "$(cat "$TMP/sd49/Themes/Other by B/skin/bg-game-item-f.png")" = old
echo mine > "$T49/bg-game-item-f.png"
m49
check "a picture changed by hand is left alone" test "$(cat "$T49/bg-game-item-f.png")" = mine
rm -rf "$TMP/sd49/Themes"
check "no such theme on the card: nothing done, no error" sh -c "SDCARD_ROOT='$TMP/sd49' sh '$MIG' && test ! -e '$TMP/sd49/Themes'"
unset -f m49
unset NEW49 FIX49 T49 MIGDIR
end

# Silky RedOnion's copies made before the resize kept a record
# (robcodedev, 4.6.0 beta 5): the old folder icon came back from its .bak
# at every update, and the old bg-list-s_10.png stayed.
begin migration_00037_silky_redonion_resized_copies
MIG="$ROOT/static/build/.tmp_update/script/migration/00037_silky_redonion_resized_copies.sh"
check "only one migration 00037" test "$(ls "$ROOT/static/build/.tmp_update/script/migration/" | grep -c '^00037_')" -eq 1
S="$TMP/silky/skin"
mkdir -p "$S"
echo newfolder > "$S/icon-folder.png"; echo oldfolder > "$S/icon-folder.png.bak"
echo game > "$S/icon-game.png"; echo game > "$S/icon-game.png.bak"
echo star > "$S/ic-favorite-mark.png"
echo oldbar10 > "$S/bg-list-s_10.png"; echo oldbar12 > "$S/bg-list-s_12.png"
echo bar > "$S/bg-list-s.png"
SILKY_REDONION="$TMP/silky" sh "$MIG"; rc=$?
check "exits 0" test "$rc" -eq 0
check "the folder icon's old .bak becomes the icon just installed" test "$(cat "$S/icon-folder.png.bak")" = newfolder
check "a .bak already right stays" test "$(cat "$S/icon-game.png.bak")" = game
check "no .bak made where there was none" test ! -e "$S/ic-favorite-mark.png.bak"
check "the old row bars go" sh -c "! ls '$S'/bg-list-s_*.png > /dev/null 2>&1"
check "the theme's bg-list-s.png stays" test "$(cat "$S/bg-list-s.png")" = bar
check "no .tmp left" sh -c "! ls '$S'/*.tmp > /dev/null 2>&1"
SILKY_REDONION="$TMP/none" sh "$MIG"; rc=$?
check "no Silky RedOnion: nothing, exit 0" test "$rc" -eq 0
# Its safety rests on the installer's order: the theme's files extracted
# (install_core), then the migrations, then the theme reapplied
# (themeSwitcher, which runs the resize). Run before the extraction, or
# after the resize, it would make a resized icon the .bak (review).
INST="$ROOT/static/dist/miyoo/app/.tmp_update/install.sh"
order() { awk -v pat="$2" '$0 ~ pat { print NR; exit }' "$1"; }
inst_order() {
    core=$(order "$1" '^[ \t]+install_core "')
    mig=$(order "$1" '^[ \t]+run_migration_scripts$')
    theme=$(order "$1" '^[ \t]+themeSwitcher --update')
    [ -n "$core" ] && [ -n "$mig" ] && [ -n "$theme" ] && [ "$core" -lt "$mig" ] && [ "$mig" -lt "$theme" ]
}
check "the installer: files, then migrations, then the theme reapplied" inst_order "$INST"
unset -f order inst_order
end

begin migration_edge_bar_by_default
MIG33="$ROOT/static/build/.tmp_update/script/migration/00033_edge_bar_default.sh"
check "the migration is there" test -f "$MIG33"
rm -rf "$TMP/cfg33"
EDGE_BAR_CONFIG="$TMP/cfg33/.osdEdgeBar" sh "$MIG33" 2> /dev/null; rc=$?
check "the flag made, folder too" test $rc -eq 0 -a -f "$TMP/cfg33/.osdEdgeBar"
rm -rf "$TMP/cfg33"; mkdir -p "$TMP/cfg33"; : > "$TMP/cfg33/.osdEdgeBar_"
EDGE_BAR_CONFIG="$TMP/cfg33/.osdEdgeBar" sh "$MIG33" 2> /dev/null
check "a panel chosen in Tweaks stays" test ! -e "$TMP/cfg33/.osdEdgeBar"
# Before b1 Tweaks had no "Edge bar" outside games: Top was .osdPanelTop,
# and the betas of mid-November kept the panel as .osdPanel. Each of these
# was the user's choice.
for f in .osdPanelTop .osdPanel; do
    rm -rf "$TMP/cfg33"; mkdir -p "$TMP/cfg33"; : > "$TMP/cfg33/$f"
    EDGE_BAR_CONFIG="$TMP/cfg33/.osdEdgeBar" sh "$MIG33" 2> /dev/null
    check "a panel chosen before b1 ($f) stays" test ! -e "$TMP/cfg33/.osdEdgeBar"
done
rm -rf "$TMP/cfg33"; mkdir -p "$TMP/cfg33"; : > "$TMP/cfg33/.osdPanel_"
EDGE_BAR_CONFIG="$TMP/cfg33/.osdEdgeBar" sh "$MIG33" 2> /dev/null
check "the panel turned off before: the edge bar" test -e "$TMP/cfg33/.osdEdgeBar"
check "the volume stays in the accent unless Onion was chosen" sh -c "! grep -q osdVolumeOnion '$MIG33'"
# The installer extracts configs.pak (static/configs) before the
# migrations: its .osd* files are on every card, new or updated, and are
# no one's choice. 00033 took .osdPanelTop_ for one and never set the edge
# bar (review, 4.6.0-b7).
SHIPPED="$ROOT/static/configs/.tmp_update/config"
rm -rf "$TMP/cfg33"; mkdir -p "$TMP/cfg33"
for f in "$SHIPPED"/.osd*; do cp "$f" "$TMP/cfg33/"; done
check "configs.pak ships .osd files" test -n "$(ls -A "$TMP/cfg33")"
EDGE_BAR_CONFIG="$TMP/cfg33/.osdEdgeBar" sh "$MIG33" 2> /dev/null
check "with the files configs.pak ships: the edge bar" test -e "$TMP/cfg33/.osdEdgeBar"
check "only one migration 00033" test "$(ls "$ROOT/static/build/.tmp_update/script/migration/" | grep -c '^00033_')" -eq 1
rm -rf "$TMP/cfg33"
end

begin migration_00040_edge_bar_default_again
MIG40="$ROOT/static/build/.tmp_update/script/migration/00040_edge_bar_default_again.sh"
check "only one migration 00040" test "$(ls "$ROOT/static/build/.tmp_update/script/migration/" | grep -c '^00040_')" -eq 1
SHIPPED="$ROOT/static/configs/.tmp_update/config"
# A card past 00033 with no choice made: only the shipped files
mkdir -p "$TMP/cfg40"
for f in "$SHIPPED"/.osd*; do cp "$f" "$TMP/cfg40/"; done
EDGE_BAR_CONFIG="$TMP/cfg40/.osdEdgeBar" sh "$MIG40"; rc=$?
check "exits 0" test $rc -eq 0
check "a card already past 00033 gets the edge bar" test -e "$TMP/cfg40/.osdEdgeBar"
# Bottom or Top chosen in Tweaks since b1: .osdEdgeBar_ is there
rm -f "$TMP/cfg40/.osdEdgeBar"; : > "$TMP/cfg40/.osdEdgeBar_"
EDGE_BAR_CONFIG="$TMP/cfg40/.osdEdgeBar" sh "$MIG40"
check "a panel chosen in Tweaks stays" test ! -e "$TMP/cfg40/.osdEdgeBar"
rm -rf "$TMP/cfg40"
end

# 4.6.0 shipped core_extensions.cache with every line empty (";core;",
# #368), and Game core saved the lists per format made from it empty too.
# 00041 removes the broken list and every per-format list, once; Game core
# makes them again. A list made on the device stays.
begin migration_00041_core_lists_made_again
MIG41="$ROOT/static/build/.tmp_update/script/migration/00041_core_lists_made_again.sh"
check "only one migration 00041" test "$(ls "$ROOT/static/build/.tmp_update/script/migration/" | grep -c '^00041_')" -eq 1
C41="$TMP/ra41/cores/cache"
rm -rf "$TMP/ra41"; mkdir -p "$C41"
printf ';gpsp_libretro;\n;mgba_libretro;\n' > "$C41/core_extensions.cache"
: > "$C41/ext_cores_gba.cache"; : > "$C41/ext_cores_zip.cache"
RA_DIR="$TMP/ra41" sh "$MIG41"; rc=$?
check "exits 0" test $rc -eq 0
check "the empty list of every core goes" test ! -e "$C41/core_extensions.cache"
check "the per-format lists go" test ! -e "$C41/ext_cores_gba.cache"
check "every per-format list goes" test ! -e "$C41/ext_cores_zip.cache"
# A whole list (made on the device, or by a new RetroArch package) stays;
# per-format lists made from the empty one go all the same
printf 'gpSP;gpsp_libretro;gba|bin\nmGBA;mgba_libretro;gb|gbc|gba\n' > "$C41/core_extensions.cache"
: > "$C41/ext_cores_gba.cache"
RA_DIR="$TMP/ra41" sh "$MIG41"
check "a whole list stays" grep -q '^gpSP;gpsp_libretro;gba|bin$' "$C41/core_extensions.cache"
check "per-format lists go with a whole list too" test ! -e "$C41/ext_cores_gba.cache"
# One line without a name is enough: the list is made again
printf 'gpSP;gpsp_libretro;gba|bin\n;mgba_libretro;\n' > "$C41/core_extensions.cache"
RA_DIR="$TMP/ra41" sh "$MIG41"
check "a list with a line without name goes" test ! -e "$C41/core_extensions.cache"
RA_DIR="$TMP/ra41-missing" sh "$MIG41" 2> /dev/null
check "no cache folder is fine" test $? -eq 0
check "no cache folder made" test ! -e "$TMP/ra41-missing"
rm -rf "$TMP/ra41"
end

# The game lists kept from Onion get Open MainUI's browsing index once.
begin migration_00042_game_list_index
MIG42="$ROOT/static/build/.tmp_update/script/migration/00042_game_list_index.sh"
check "only one migration 00042" test "$(ls "$ROOT/static/build/.tmp_update/script/migration/" | grep -c '^00042_')" -eq 1
if command -v sqlite3 > /dev/null 2>&1; then
    SD42="$TMP/sd42"
    mkdir -p "$SD42/.tmp_update/bin" "$SD42/.tmp_update/config"
    ln -s "$(command -v sqlite3)" "$SD42/.tmp_update/bin/sqlite3"
    make_list() { # folder [index]
        mkdir -p "$SD42/Roms/$1"
        {
            echo "CREATE TABLE \"$1_roms\" (id INTEGER PRIMARY KEY AUTOINCREMENT,disp TEXT NOT NULL,path TEXT NOT NULL,imgpath TEXT NOT NULL,type INTEGER DEFAULT 0,ppath TEXT NOT NULL,pinyin TEXT NOT NULL,cpinyin TEXT NOT NULL);"
            for i in 1 2 3 4 5; do
                echo "INSERT INTO \"$1_roms\" (disp,path,imgpath,type,ppath,pinyin,cpinyin) VALUES ('Game $i','/r/$i.zip','/i/$i.png',0,'.','','');"
            done
            [ -n "$2" ] && echo "CREATE INDEX mainui_rom_browse ON \"$1_roms\" (ppath,type DESC,disp COLLATE NOCASE);"
        } | sqlite3 "$SD42/Roms/$1/$1_cache6.db"
    }
    index_of() { sqlite3 "$SD42/Roms/$1/$1_cache6.db" "SELECT sql FROM sqlite_master WHERE name = 'mainui_rom_browse';"; }
    make_list GBA
    make_list SFC yes
    make_list MD
    : > "$SD42/Roms/MD/MD_cache6.db-journal"
    mkdir -p "$SD42/Roms/FC"; printf 'not a database' > "$SD42/Roms/FC/FC_cache6.db"
    sfc_before=$(cksum < "$SD42/Roms/SFC/SFC_cache6.db")
    md_before=$(cksum < "$SD42/Roms/MD/MD_cache6.db")
    fc_before=$(cksum < "$SD42/Roms/FC/FC_cache6.db")
    SD="$SD42" sh "$MIG42"; rc=$?
    check "exits 0" test $rc -eq 0
    check "an Onion list gets the index as Open MainUI makes it" test "$(index_of GBA)" = 'CREATE INDEX mainui_rom_browse ON "GBA_roms" (ppath,type DESC,disp COLLATE NOCASE)'
    check "its games all there" test "$(sqlite3 "$SD42/Roms/GBA/GBA_cache6.db" 'SELECT count(*) FROM GBA_roms;')" = 5
    check "Open MainUI's page query uses it" sh -c "sqlite3 '$SD42/Roms/GBA/GBA_cache6.db' \"EXPLAIN QUERY PLAN SELECT disp,path,imgpath,type FROM GBA_roms WHERE ppath='.' ORDER BY type DESC,disp COLLATE NOCASE,id LIMIT 64 OFFSET 0;\" | grep -q 'USING INDEX mainui_rom_browse'"
    check "a list with the index already: not touched" test "$(cksum < "$SD42/Roms/SFC/SFC_cache6.db")" = "$sfc_before"
    check "a list with a journal: left to Open MainUI" test "$(cksum < "$SD42/Roms/MD/MD_cache6.db")" = "$md_before"
    check "a file that is not a list: left as it is" test "$(cksum < "$SD42/Roms/FC/FC_cache6.db")" = "$fc_before"
    check "no copy left behind" test -z "$(find "$SD42/Roms" -name '*.building.*')"
    # case-sensitive sorting on: the index without NOCASE, as Open MainUI's
    make_list GB
    : > "$SD42/.tmp_update/config/.romListCaseSensitiveSort"
    SD="$SD42" sh "$MIG42"
    check "case-sensitive sorting: no NOCASE" test "$(index_of GB)" = 'CREATE INDEX mainui_rom_browse ON "GB_roms" (ppath,type DESC,disp)'
    # the index fails (a table with another layout): the list stays
    mkdir -p "$SD42/Roms/PS"
    sqlite3 "$SD42/Roms/PS/PS_cache6.db" 'CREATE TABLE "PS_roms" (id INTEGER, disp TEXT);'
    ps_before=$(cksum < "$SD42/Roms/PS/PS_cache6.db")
    SD="$SD42" sh "$MIG42"
    check "a failed index: the list as it was, no copy" sh -c "test \"\$(cksum < '$SD42/Roms/PS/PS_cache6.db')\" = '$ps_before' && test ! -e '$SD42/Roms/PS/PS_cache6.db.building.index'"
    rm -rf "$SD42/.tmp_update/bin"
    SD="$SD42" sh "$MIG42"; rc=$?
    check "no sqlite3: nothing done, exits 0" test $rc -eq 0
else
    skip "migration 00042 (sqlite3 not installed)"
fi
end

# Zipped games are extracted into RetroArch's cache folder, emptied at boot:
# a copy left by a crash no longer stays next to the zip in the game list.
begin retroarch_cache_folder_emptied_at_boot
RT="$ROOT/static/build/.tmp_update/runtime.sh"
eval "$(extract_fn "$RT" clear_ra_cache)"
C="$TMP/ra/.retroarch/cache"
mkdir -p "$C/sub"
: > "$C/Game (USA).gba"; : > "$C/.hidden"; : > "$C/..odd"; : > "$C/sub/x.bin"
: > "$TMP/ra/.retroarch/keep.cfg"
clear_ra_cache "$C"; rc=$?
check "exits 0" test $rc -eq 0
check "the folder stays" test -d "$C"
check "and is empty, hidden files too" test -z "$(ls -A "$C")"
check "nothing beside it is touched" test -e "$TMP/ra/.retroarch/keep.cfg"
rm -rf "$C"
clear_ra_cache "$C"
check "a missing folder is made" test -d "$C"
mkdir -p "$TMP/other"; : > "$TMP/other/f"
clear_ra_cache "$TMP/other"; rc=$?
check "a folder not named cache: refused, left as it is" sh -c "test $rc -ne 0 && test -e '$TMP/other/f'"
clear_ra_cache ""; rc=$?
check "an empty path: refused" test $rc -ne 0
check "the folder is the one in the shipped retroarch.cfg" sh -c "grep -q '^RA_CACHE_DIR=/mnt/SDCARD/RetroArch/.retroarch/cache$' '$RT' && grep -q '^cache_directory = \"/mnt/SDCARD/RetroArch/.retroarch/cache\"$' '$ROOT/static/configs/RetroArch/.retroarch/retroarch.cfg'"
check "emptied at boot, after the boot screen" line_follows "$RT" 'boot_trace_file=""' 'clear_ra_cache "$RA_CACHE_DIR"'
end

# Updated cards: Onion's "" becomes the cache folder, a folder of the user's stays.
begin migration_00043_retroarch_cache_folder
MIG43="$ROOT/static/build/.tmp_update/script/migration/00043_retroarch_cache_folder.sh"
check "only one migration 00043" test "$(ls "$ROOT/static/build/.tmp_update/script/migration/" | grep -c '^00043_')" -eq 1
R43="$TMP/ra43"
mkdir -p "$R43"
printf 'a = "1"\ncache_directory = ""\nz = "2"\n' > "$R43/retroarch.cfg"
RA_DIR="$R43" sh "$MIG43"; rc=$?
check "exits 0" test $rc -eq 0
check "Onion's empty value becomes the cache folder" has_line "$R43/retroarch.cfg" "cache_directory = \"$R43/cache\""
check "the other lines stay" sh -c "test \"\$(sed -n '1p;3p' '$R43/retroarch.cfg' | tr '\n' ' ')\" = 'a = \"1\" z = \"2\" '"
check "the folder is made" test -d "$R43/cache"
check "no tmp file left" test ! -e "$R43/retroarch.cfg.tmp"
printf 'cache_directory = "/mnt/SDCARD/mine"\n' > "$R43/retroarch.cfg"
RA_DIR="$R43" sh "$MIG43"
check "a folder chosen in RetroArch stays" has_line "$R43/retroarch.cfg" 'cache_directory = "/mnt/SDCARD/mine"'
rm -rf "$R43"; mkdir -p "$R43"
RA_DIR="$R43" sh "$MIG43"; rc=$?
check "no retroarch.cfg: exits 0, nothing made" sh -c "test $rc -eq 0 && test -z \"\$(ls -A '$R43')\""
check "its default is the folder runtime.sh empties" grep -q '^RA_DIR=${RA_DIR:-/mnt/SDCARD/RetroArch/.retroarch}$' "$MIG43"
end

# V-Sync on: the Miyoo video driver waits for the panel (~59.7 Hz) while
# RetroArch counts 60 Hz. The gap (~0.55%) is just over the 0.5% dynamic
# audio rate control corrects, and the sound popped after a few minutes
# (#365). 1% by default; 00047 moves an updated card still on the old
# default, a value chosen by the user stays.
begin migration_00047_audio_rate_control_one_percent
MIG47="$ROOT/static/build/.tmp_update/script/migration/00047_audio_rate_control_one_percent.sh"
RACFG47="$ROOT/static/configs/RetroArch/.retroarch/retroarch.cfg"
check "only one migration 00047" test "$(ls "$ROOT/static/build/.tmp_update/script/migration/" | grep -c '^00047_')" -eq 1
check "new installs: 1%" grep -q '^audio_rate_control_delta = "0.010000"$' "$RACFG47"
rm -rf "$TMP/ra47"; mkdir -p "$TMP/ra47"
printf 'audio_rate_control = "true"\naudio_rate_control_delta = "0.005000"\naudio_sync = "true"\n' > "$TMP/ra47/retroarch.cfg"
RA_CFG="$TMP/ra47/retroarch.cfg" sh "$MIG47"; rc=$?
check "exits 0" test $rc -eq 0
check "the old default becomes 1%" grep -q '^audio_rate_control_delta = "0.010000"$' "$TMP/ra47/retroarch.cfg"
check "the other lines stay" test "$(grep -c . "$TMP/ra47/retroarch.cfg")" -eq 3
check "no temporary file left" test ! -e "$TMP/ra47/retroarch.cfg.tmp"
printf 'audio_rate_control_delta = "0.002000"\n' > "$TMP/ra47/retroarch.cfg"
RA_CFG="$TMP/ra47/retroarch.cfg" sh "$MIG47"
check "a value chosen by the user stays" grep -q '^audio_rate_control_delta = "0.002000"$' "$TMP/ra47/retroarch.cfg"
RA_CFG="$TMP/ra47-missing/retroarch.cfg" sh "$MIG47" 2> /dev/null
check "no retroarch.cfg is fine" test $? -eq 0
check "no retroarch.cfg made" test ! -e "$TMP/ra47-missing"
rm -rf "$TMP/ra47"
end

# The sleep timer counted from the time taken before its standby: after a
# standby longer than the timer the device went back to standby at once on
# waking (v5-alpha ba86c834, not ported). The code is in keymon's main.
begin sleep_timer_restarts_after_wake
check "the sleep timer restarts from the time after the standby" sh -c "grep -A3 'suspend_exec(SHUTDOWN_MIN \* 60000);' '$ROOT/src/keymon/keymon.c' | grep -q 'hibernate_start = getMilliseconds();'"
end

# A colour reset written {NONE} printed the braces and left the text red
# (v5-alpha f91cc093, not ported).
begin scraper_colour_codes_have_their_dollar
check "no colour code without its \$" sh -c "! grep -rn '[^\$]{\(NONE\|RED\|GREEN\|YELLOW\|BLUE\)}' '$ROOT/static/build/.tmp_update/script/scraper'"
end

# A marker on a card that went read-only (FAT left dirty) could not be
# written: `: >` is a special builtin, and a failed redirection on it ends
# the whole of runtime.sh in ash, so the updater rebooted in a loop.
begin runtime_markers_on_a_read_only_card
: > "$TMP/not_a_dir"
{
    printf 'log() { :; }\nsd_card_notice() { echo notice; }\nsync() { :; }\ninfoPanel() { :; }\nsleep() { :; }\n'
    extract_fn "$RUNTIME" check_sd_card
    printf 'sysdir="%s/not_a_dir"\n' "$TMP"
    printf 'check_sd_card 1\necho after-sd\n'
} > "$TMP/sd.sh"
check "the SD notice: the boot goes on" sh -c "sh '$TMP/sd.sh' 2> /dev/null | grep -q after-sd"
check "no marker made with : >" sh -c "! grep -n '^ *: > \"\$_sd_notified\"\|^ *: > \"\$_mc_dir/DISABLED\"' '$RUNTIME'"
end

# favfix after B or X in MainUI only with the stock MainUI (the decision is
# tested in test_keymon_actions: favfix_only_with_the_stock_mainui).
begin keymon_favfix_not_with_open_mainui
check "the favfix call asks open_mainui_active, after the time check" sh -c "grep -q 'if (file_isModified(FAVORITES_PATH, &fav_last_modified) && !open_mainui_active()) {' '$ROOT/src/keymon/keymon.c'"
end

# A theme archive that 7z could not extract whole (damaged, card full) was
# deleted all the same when the theme folder existed: the only good copy
# of the theme was lost.
begin theme_archive_kept_when_extraction_fails
TX="$TMP/tx"; rm -rf "$TX"; mkdir -p "$TX/stub" "$TX/Themes/.previews/Neon" "$TX/zips"
sed -e "s#^theme_dir=.*#theme_dir=\"$TX/Themes\"#" -e "s#/tmp/remove_theme_archive#$TX/remove#g" \
    "$ROOT/src/themeSwitcher/script/themes_extract_theme.sh" > "$TX/extract.sh"
# 7z: x makes the theme folder and returns $TX_RC; l lists its config.json
cat > "$TX/stub/7z" << 'STUB'
#!/bin/sh
case "$1" in
x) mkdir -p "$TX_DIR/Themes/Neon"; exit "$TX_RC" ;;
l) printf 'Path = %s\nPath = Neon/config.json\n' "$3"; exit 0 ;;
esac
STUB
chmod +x "$TX/stub/7z"
tx_run() { # 7z status
    echo zip > "$TX/zips/Neon.7z"
    echo "$TX/zips/Neon.7z" > "$TX/Themes/.previews/Neon/source"
    rm -rf "$TX/Themes/Neon"
    TX_DIR="$TX" TX_RC=$1 PATH="$TX/stub:$PATH" sh "$TX/extract.sh" "$TX/Themes/.previews/Neon" > /dev/null 2>&1
}
tx_run 0
check "extracted whole: the archive goes" test ! -e "$TX/zips/Neon.7z"
mkdir -p "$TX/Themes/.previews/Neon"
tx_run 2
check "7z failed: the archive stays" test -e "$TX/zips/Neon.7z"
check "7z failed: the preview stays" test -e "$TX/Themes/.previews/Neon/source"
check "7z failed: the half theme is not marked installed" test ! -e "$TX/Themes/Neon/md5hash"
unset -f tx_run
end

# Game core offered every core whose extension list held the ROM's
# extension as a piece of text: gpSP (gba|bin) for a .gb game, Genesis Plus
# for .md through "smd". Whole extensions only now; the per-format lists
# made before are cleared once by migration 00034.
begin game_core_whole_extensions
eval "$(extract_fn "$GLO" core_handles_ext)"
core_handles_ext "gb|gbc|dmg" gb; check "gb in gb|gbc|dmg" test $? -eq 0
core_handles_ext "gba|bin" gb; check "gb not in gba|bin" test $? -ne 0
core_handles_ext "md|smd|bin" md; check "md in md|smd|bin" test $? -eq 0
core_handles_ext "smd|gen" md; check "md not in smd|gen" test $? -ne 0
core_handles_ext "GBA|BIN" gba; check "case does not matter" test $? -eq 0
core_handles_ext "gb|gbc" ""; check "no extension: no core" test $? -ne 0
check "the filter uses it" grep -q 'core_handles_ext "$tmp_extensions" "$ext" || continue' "$GLO"
MIG34="$ROOT/static/build/.tmp_update/script/migration/00034_core_lists_whole_extensions.sh"
rm -rf "$TMP/ra34"; mkdir -p "$TMP/ra34/cores/cache"
: > "$TMP/ra34/cores/cache/ext_cores_gb.cache"; : > "$TMP/ra34/cores/cache/core_extensions.cache"
RA_DIR="$TMP/ra34" sh "$MIG34" 2> /dev/null
check "00034: the per-format lists go" test ! -e "$TMP/ra34/cores/cache/ext_cores_gb.cache"
check "00034: the list of every core stays" test -e "$TMP/ra34/cores/cache/core_extensions.cache"
RA_DIR="$TMP/ra34-missing" sh "$MIG34" 2> /dev/null
check "00034: no cache folder is fine" test $? -eq 0
unset -f core_handles_ext
end

# The list of every core (core_extensions.cache) is made during the build,
# by the container's awk: mawk 1.3.3, which knows no [[:space:]]. Since
# 4.6.0-b2 every line came out without name and extensions
# (";gpsp_libretro;") and Game core had no core to offer on any console.
begin core_cache_any_awk
BEC="$ROOT/static/build/.tmp_update/script/build_ext_cache.sh"
check "no POSIX character class (mawk 1.3.3 of the build)" sh -c "! grep -q '\\[\\[:' \"\$1\"" _ "$BEC"
rm -rf "$TMP/rabec"; mkdir -p "$TMP/rabec/cores" "$TMP/rabec/awkbb"
printf 'display_name = "Nintendo - GBA (gpSP)"\ncorename = "gpSP"\nsupported_extensions = "gba|bin"\n' > "$TMP/rabec/cores/gpsp_libretro.info"
printf 'corename\t= "mGBA"\nsupported_extensions="gb|gbc|gba"\n' > "$TMP/rabec/cores/mgba_libretro.info"
printf 'corename = "No so"\n' > "$TMP/rabec/cores/noso_libretro.info"
: > "$TMP/rabec/cores/gpsp_libretro.so"; : > "$TMP/rabec/cores/mgba_libretro.so"
ln -s "$(command -v busybox)" "$TMP/rabec/awkbb/awk"
for bec_awk in system busybox; do
    rm -rf "$TMP/rabec/cores/cache"
    if [ $bec_awk = busybox ]; then
        PATH="$TMP/rabec/awkbb:$PATH" sh "$BEC" "$TMP/rabec"
    else
        sh "$BEC" "$TMP/rabec"
    fi
    check "$bec_awk awk: the list made" test -f "$TMP/rabec/cores/cache/core_extensions.cache"
    check "$bec_awk awk: gpSP whole" grep -q '^gpSP;gpsp_libretro;gba|bin$' "$TMP/rabec/cores/cache/core_extensions.cache"
    check "$bec_awk awk: a tab before = read too" grep -q '^mGBA;mgba_libretro;gb|gbc|gba$' "$TMP/rabec/cores/cache/core_extensions.cache"
    check "$bec_awk awk: a core without .so left out" sh -c "! grep -q noso \"\$1\"" _ "$TMP/rabec/cores/cache/core_extensions.cache"
done
unset bec_awk
end

# A backtick in a ROM name: inside the double quotes of cmd_to_run.sh the
# shell ran the text between two backticks as a command and the game was
# not found. Escaped like the $, once.
begin launch_game_backtick_escaped_once
lg_dollar=$(sed -n '/^launch_game() {/,/^}/p' "$RUNTIME" | sed -n '/# Handle dollar sign/,/^        fi$/p')
lg_unescape=$(sed -n '/^launch_game() {/,/^}/p' "$RUNTIME" | grep -A2 'An earlier launch escaped the \$' | grep "case \"\$rompath\"")
sysdir=$TMP
rompath='/mnt/SDCARD/Roms/GB/Bad`touch pwned`Name.gb'
printf '%s\n' 'LD_PRELOAD=x ./retroarch -v -L "core" "/mnt/SDCARD/Roms/GB/Bad`touch pwned`Name.gb"' > "$TMP/cmd_to_run.sh"
eval "$lg_dollar"
check "first launch: the backticks escaped" test "$(cat "$TMP/cmd_to_run.sh")" = 'LD_PRELOAD=x ./retroarch -v -L "core" "/mnt/SDCARD/Roms/GB/Bad\`touch pwned\`Name.gb"'
rompath='/mnt/SDCARD/Roms/GB/Bad\`touch pwned\`Name.gb'
eval "$lg_unescape"
check "resumed: the path is the file's" test "$rompath" = '/mnt/SDCARD/Roms/GB/Bad`touch pwned`Name.gb'
eval "$lg_dollar"
check "resumed: escaped once, not twice" test "$(cat "$TMP/cmd_to_run.sh")" = 'LD_PRELOAD=x ./retroarch -v -L "core" "/mnt/SDCARD/Roms/GB/Bad\`touch pwned\`Name.gb"'
mkdir -p "$TMP/bt"
check "the shell passes the real name and runs nothing" test "$(cd "$TMP/bt" && sh -c "printf '%s' $(sed 's/.*-L "core" //' "$TMP/cmd_to_run.sh")"; ls "$TMP/bt")" = '/mnt/SDCARD/Roms/GB/Bad`touch pwned`Name.gb'
# both in one name
rompath='/mnt/SDCARD/Roms/GB/A$b`c.gb'
printf '%s\n' '"x" "/mnt/SDCARD/Roms/GB/A$b`c.gb"' > "$TMP/cmd_to_run.sh"
eval "$lg_dollar"
check "\$ and backtick together" test "$(cat "$TMP/cmd_to_run.sh")" = '"x" "/mnt/SDCARD/Roms/GB/A\$b\`c.gb"'
unset lg_dollar lg_unescape
end

# The width is Onion's edge bar's: with the panel (Bottom or Top) the row is
# greyed out, and it follows the style at once (Amiga500).
begin tweaks_bar_width_only_with_the_edge_bar
TW="$ROOT/src/tweaks"
check "greyed out unless Edge bar" sh -c 'grep -A4 "\.label = \"On-screen bar width\"," "$1" | grep -q "\.disabled = value_osdStyle() != 2,"' _ "$TW/menus.h"
check "the style rebuilds the menu" sh -c 'sed -n "/^void action_setOsdStyle/,/^}/p" "$1" | grep -q "reset_menus = true;"' _ "$TW/actions.h"
check "the note says so" grep -q 'screen, with Edge bar only. 0 px' "$TW/menus.h"
end

# X on Tweaks' first page searches: on its own press only, not when another
# key changes while X is down (review).
begin tweaks_x_searches_once
check "X searches only on its own press" grep -q 'keystate\[SW_BTN_X\] == PRESSED && changed_key == SW_BTN_X && menu_level == 0' "$ROOT/src/tweaks/tweaks.c"
end

# Sega Saturn (Package Manager, Yabadabadoo) had no ScreenScraper system:
# "Unknown platform", no request, every game "not found". RetroArch's
# thumbnails have it too; LaunchBox has no Saturn database.
begin scraper_saturn_systems
SCR="$ROOT/static/build/.tmp_update/script/scraper"
eval "$(extract_fn "$SCR/scrap_screenscraper.sh" get_ssSystemID)"
ssSystemID=""
get_ssSystemID SATURN >/dev/null
check "ScreenScraper: Saturn is system 22" [ "$ssSystemID" = 22 ]
eval "$(sed -n '/^get_ra_alias()/,/^}/p' "$SCR/scrap_retroarch.sh")"
ra=$( (remoteSystem=""; get_ra_alias SATURN >/dev/null; echo "$remoteSystem") )
check "RetroArch thumbnails: Sega - Saturn" [ "$ra" = "Sega - Saturn" ]
end

# Pokemon Mini: LaunchBox and RetroArch had it, ScreenScraper did not
# ("Unknown platform", every game not found). System 211, as in ES-DE.
begin scraper_pokemon_mini_system
eval "$(extract_fn "$ROOT/static/build/.tmp_update/script/scraper/scrap_screenscraper.sh" get_ssSystemID)"
ssSystemID=""
get_ssSystemID POKE >/dev/null
check "ScreenScraper: Pokemon Mini is system 211" [ "$ssSystemID" = 211 ]
end

# A nearly full card: the scraper went on to 0 bytes free (four pictures per
# game by default), then saves and settings failed. It stops below 200 MB.
begin scraper_stops_on_a_nearly_full_card
SS="$ROOT/static/build/.tmp_update/script/scraper/scrap_screenscraper.sh"
eval "$(extract_fn "$SS" card_has_room)"
mkdir -p "$TMP/bin"
cat > "$TMP/bin/df" << 'EOF'
#!/bin/sh
echo "Filesystem           1K-blocks      Used Available Use% Mounted on"
[ -n "$DF_FREE" ] && echo "/dev/mmcblk0p1        62000000  1000000 $DF_FREE  50% /mnt/SDCARD"
EOF
chmod +x "$TMP/bin/df"
has_room() { PATH="$TMP/bin:$PATH" DF_FREE=$1 card_has_room; }
check "plenty free: goes on" has_room 3000000
check "exactly 200 MB: goes on" has_room 204800
has_room 204799 && r=0 || r=1
check "just below 200 MB: stops" [ "$r" = 1 ]
has_room 1000 && r=0 || r=1
check "1 MB free: stops" [ "$r" = 1 ]
has_room "" && r=0 || r=1
check "no answer from df: goes on, as before" [ "$r" = 0 ]
check "the game loop stops on it" sh -c "sed -n '/^for file in \$(rom_files/,/^done/p' '$SS' | grep -q 'if ! card_has_room; then'"
check "asked only for a game to look up" test "$(sed -n '/^for file in \$(rom_files/,/^done/p' "$SS" | awk '/\{YELLOW\}already Scraped/ {a = NR} /if ! card_has_room/ {b = NR} /rom_size=/ {c = NR} END {print (a < b && b < c)}')" = 1
unset -f has_room card_has_room
end

# The GameSwitcher over a game that does not answer (RetroArch still loading,
# or hung): it ran on with no status, under the game, invisible, and A or MENU
# reaching it closed the game. It now gives the game back and quits.
begin gs_overlay_gives_back_without_retroarch
GS="$ROOT/src/gameSwitcher"
check "main quits when overlay_init fails" sh -c 'sed -n "/^int main(/,/^}/p" "$1" | grep -A2 "if (!overlay_init())" | grep -q "overlay_giveBack();"' _ "$GS/gameSwitcher.c"
check "no status from RetroArch: overlay_init fails" sh -c 'sed -n "/^bool overlay_init(void)/,/^}/p" "$1" | grep -A2 "Error getting RetroArch status" | grep -q "return false;"' _ "$GS/gs_overlay.h"
GB=$(sed -n "/^void overlay_giveBack(void)/,/^}/p" "$GS/gs_overlay.h")
check "give back: the flag removed" sh -c 'echo "$1" | grep -q "remove(\"/mnt/SDCARD/.tmp_update/.runGameSwitcher\");"' _ "$GB"
check "give back: the game unpaused" sh -c 'echo "$1" | grep -q "retroarch_unpause();"' _ "$GB"
check "give back: the play session reopened after stop_all" sh -c 'echo "$1" | grep -A1 "_playActivityStopAllWait();" | grep -q "_playActivityAsync(\"resume\");"' _ "$GB"
end

# "Reinstall (reset settings)" removes App, Emu, RApp and miyoo. DraStic
# keeps its saves in Emu/NDS (HOME there): backup/ (the cartridge saves)
# and savestates/ went with it.
begin installer_reset_keeps_drastic_saves
INST="$ROOT/static/dist/miyoo/app/.tmp_update/install.sh"
check "the reset path keeps them around the rm" test "$(grep -B1 -A1 '^        rm -rf App Emu RApp miyoo$' "$INST" | tr -d ' ' | tr '\n' ';')" = 'drastic_saveskeep;rm-rfAppEmuRAppmiyoo;drastic_savesrestore;'
SD="$TMP/instsd"; rm -rf "$SD"; mkdir -p "$SD/Emu/NDS/backup" "$SD/Emu/NDS/savestates" "$SD/Emu/GBA"
echo dsv > "$SD/Emu/NDS/backup/Mario.dsv"; echo st > "$SD/Emu/NDS/savestates/Mario_0.dss"
eval "$(extract_fn "$INST" drastic_saves | sed "s#/mnt/SDCARD#$SD#g")"
(cd "$SD" && drastic_saves keep && rm -rf Emu && drastic_saves restore)
check "the cartridge save is back" test "$(cat "$SD/Emu/NDS/backup/Mario.dsv" 2> /dev/null)" = dsv
check "the savestate is back" test "$(cat "$SD/Emu/NDS/savestates/Mario_0.dss" 2> /dev/null)" = st
check "nothing left in Backup" test ! -e "$SD/Backup/NDS"
# Power lost after keep: the next reinstall puts them back
rm -rf "$SD"; mkdir -p "$SD/Backup/NDS/backup" "$SD/Emu/GBA"; echo dsv > "$SD/Backup/NDS/backup/Mario.dsv"
(cd "$SD" && drastic_saves keep && rm -rf Emu && drastic_saves restore)
check "kept by an interrupted reinstall: back too" test "$(cat "$SD/Emu/NDS/backup/Mario.dsv" 2> /dev/null)" = dsv
# ... and by the update the next boot offers by default (no rm of Emu)
rm -rf "$SD"; mkdir -p "$SD/Backup/NDS/savestates" "$SD/Emu/NDS"; echo st > "$SD/Backup/NDS/savestates/Mario_0.dss"
check "the update path restores them too" sh -c "grep -n 'drastic_saves restore' '$INST' | grep -vc '^[0-9]*:        drastic_saves restore\$' | grep -q '^1\$'"
(cd "$SD" && drastic_saves restore)
check "kept by an interrupted reinstall: back after an update" test "$(cat "$SD/Emu/NDS/savestates/Mario_0.dss" 2> /dev/null)" = st
check "and Backup is gone when empty" test ! -e "$SD/Backup"
# a newer save in Emu/NDS is not overwritten by a kept one
rm -rf "$SD"; mkdir -p "$SD/Backup/NDS/backup" "$SD/Emu/NDS/backup"
echo old > "$SD/Backup/NDS/backup/Mario.dsv"; echo new > "$SD/Emu/NDS/backup/Mario.dsv"
(cd "$SD" && drastic_saves restore)
check "a newer save stays" test "$(cat "$SD/Emu/NDS/backup/Mario.dsv")" = new
# No DraStic: nothing made
rm -rf "$SD"; mkdir -p "$SD/Emu/GBA"
(cd "$SD" && drastic_saves keep && rm -rf Emu && drastic_saves restore)
check "no DraStic: no Emu/NDS made" test ! -e "$SD/Emu/NDS"
unset -f drastic_saves
end

# ---- runtime.sh: batmon started again when it is gone ----

begin batmon_restarted_when_gone
bm_run() { # pidof's exit status -> what was started
    rm -f "$TMP/bm_log"
    (
        eval "$(extract_fn "$RUNTIME" check_batmon)"
        pidof() { return "$BM_PIDOF"; }
        batmon() { echo started >> "$TMP/bm_log"; }
        log() { :; }
        BM_PIDOF=$1 check_batmon
        wait
    ) 2> /dev/null
    cat "$TMP/bm_log" 2> /dev/null
}
check "batmon running (or stopped for a standby): left alone" test -z "$(bm_run 0)"
check "batmon gone: started again" test "$(bm_run 1)" = started
sleep 30 & # its pid, taken by another program
batmon_pid=$!
check "the pid is another program's: asked by name" test "$(bm_run 1)" = started
mkdir -p "$TMP/bin"; cp "$(command -v sleep)" "$TMP/bin/batmon"
if (exec "$TMP/bin/batmon" 0) 2> /dev/null; then
    "$TMP/bin/batmon" 30 &
    kill $batmon_pid; batmon_pid=$!; sleep 0.2
    check "its own pid: running, nobody asked" test -z "$(bm_run 1)"
fi
kill $batmon_pid; unset batmon_pid
check "the main loop checks it" sh -c "sed -n '/^    while true; do\$/,/^    done\$/p' '$RUNTIME' | grep -q '^        check_batmon\$'"
unset -f bm_run
end

# ---- Quick Guide launch.sh: the pages in the accent colour ----

begin "Quick Guide: pages in the accent colour with Silky RedOnion"
QG="$ROOT/static/packages/App/Quick Guide/App/Onion_Manual/launch.sh"
eval "$(extract_fn "$QG" guide_json)"
qg_setup() { # accent index, theme flag (1/0), colour folders...
    rm -rf "$TMP/app" "$TMP/sys"
    mkdir -p "$TMP/app" "$TMP/sys/config/display" "$TMP/sys/res/accent"
    printf '# name accent light dark\nred 9E2C45 D65670 782036\nblue 2F5FB3 5E94F2 224788\nteal 1F7A75 3FA5A0 165D59\n' > "$TMP/sys/res/accent/palette.txt"
    echo "$1" > "$TMP/sys/config/display/accentColor"
    [ "$2" = 1 ] && : > "$TMP/sys/config/display/accentTheme"
    shift 2
    for c in "" "$@"; do
        d=$TMP/app${c:+/accent/$c}
        mkdir -p "$d"
        : > "$d/images.json"
        : > "$d/images_354.json"
    done
}
qg_setup 1 1 blue teal
check "blue: its folder, the model's page" test "$(guide_json "$TMP/app" 354 "$TMP/sys")" = "$TMP/app/accent/blue/images_354.json"
check "blue, model without its own json: the folder's images.json" test "$(guide_json "$TMP/app" 285 "$TMP/sys")" = "$TMP/app/accent/blue/images.json"
check "no model known" test "$(guide_json "$TMP/app" "" "$TMP/sys")" = "$TMP/app/accent/blue/images.json"
qg_setup 2 1 blue teal
check "teal" test "$(guide_json "$TMP/app" 354 "$TMP/sys")" = "$TMP/app/accent/teal/images_354.json"
qg_setup 0 1 blue teal
check "red: the theme's own pages" test "$(guide_json "$TMP/app" 354 "$TMP/sys")" = "$TMP/app/images_354.json"
qg_setup 1 0 blue teal
check "another theme (no accentTheme flag): Onion's pages" test "$(guide_json "$TMP/app" 354 "$TMP/sys")" = "$TMP/app/images_354.json"
qg_setup 2 1 blue
check "a colour without its folder: the theme's pages" test "$(guide_json "$TMP/app" 354 "$TMP/sys")" = "$TMP/app/images_354.json"
qg_setup x9 1 blue teal
check "a damaged accentColor: red" test "$(guide_json "$TMP/app" 354 "$TMP/sys")" = "$TMP/app/images_354.json"
qg_setup 7 1 blue teal
check "an index past the palette: red" test "$(guide_json "$TMP/app" 354 "$TMP/sys")" = "$TMP/app/images_354.json"
# Custom: accentgen (a stand-in) makes them from the red pages, in /tmp
eval "$(extract_fn "$QG" guide_custom)"
qg_setup 99 1 blue teal
: > "$TMP/app/page1.png"
mkdir -p "$TMP/sys/bin" "$TMP/t"
printf '#!/bin/sh\necho made >> "%s"\n[ -f "%s" ] && exit 1\nmkdir -p "$6"\ncp "$2" "$6/recipe"\necho "$1" > "$6/page1.png"\n' "$TMP/qg_calls" "$TMP/qg_fail" > "$TMP/sys/bin/accentgen"
chmod +x "$TMP/sys/bin/accentgen"
qg_custom() { (TMPDIR="$TMP/t"; guide_json "$TMP/app" 354 "$TMP/sys"); }
check "Custom, no colour saved: the red pages" test "$(qg_custom)" = "$TMP/app/images_354.json"
echo '#947200' > "$TMP/sys/config/display/accentCustom"
check "Custom: its pages" test "$(qg_custom)" = "$TMP/t/quick_guide_947200/images_354.json"
check "each page from the red one" test "$(cat "$TMP/t/quick_guide_947200/recipe")" = "recolour page1.png theme:page1.png"
qg_custom > /dev/null
check "opened again: not made again" test "$(wc -l < "$TMP/qg_calls")" -eq 1
echo 1F6AD6 > "$TMP/sys/config/display/accentCustom"
check "another colour: made, the old one's gone" sh -c "[ '$(qg_custom)' = '$TMP/t/quick_guide_1F6AD6/images_354.json' ] && [ ! -e '$TMP/t/quick_guide_947200' ]"
echo 123456 > "$TMP/sys/config/display/accentCustom"
: > "$TMP/qg_fail"
check "accentgen failing: the red pages" test "$(qg_custom)" = "$TMP/app/images_354.json"
rm -f "$TMP/qg_fail"
echo "scarlet BD0000 F43B3B 8E1A1A" >> "$TMP/sys/res/accent/palette.txt"
echo 3 > "$TMP/sys/config/display/accentColor"
check "a colour without pictures in the package: made as Custom's" test "$(qg_custom)" = "$TMP/t/quick_guide_BD0000/images_354.json"
rm -rf "$TMP/t"/*
: > "$TMP/qg_fail"
check "and failing: the red pages" test "$(qg_custom)" = "$TMP/app/images_354.json"
check "and nothing left" test -z "$(ls "$TMP/t")"
unset -f qg_custom guide_custom
rm -f "$TMP/sys/res/accent/palette.txt"
qg_setup_nopal() { :; }
check "no palette: the theme's pages" test "$(guide_json "$TMP/app" 354 "$TMP/sys")" = "$TMP/app/images_354.json"
check "launch.sh opens what guide_json picks" grep -q 'infoPanel --images-json "$(guide_json ' "$QG"
for m in 283 285 354; do
    check "every colour has images_$m.json" sh -c "for d in '$ROOT/static/packages/App/Quick Guide/App/Onion_Manual/accent/'*/; do [ -f \"\$d/images_$m.json\" ] || exit 1; done"
done
check "a folder for each colour but red" test "$(ls -d "$ROOT/static/packages/App/Quick Guide/App/Onion_Manual/accent/"*/ 2> /dev/null | wc -l)" -eq 14
unset -f qg_setup qg_setup_nopal guide_json
end

# ---- small console icons (Open MainUI's console list, list.row_icon "console") ----

begin "Small console icons: shipped, copied, made again at 75% of the folder icon's size"
CP="$ROOT/static/build/.tmp_update/script/console_pictures.sh"
RESCALE="$ROOT/static/build/.tmp_update/script/rescale_theme_list_icons.sh"
RES="$ROOT/static/build/.tmp_update/res/consoles"
# a PNG header of the given size (the scripts read only IHDR)
mkpng() { python3 -c "
import struct,sys
open(sys.argv[1],'wb').write(b'\x89PNG\r\n\x1a\n'+struct.pack('>I',13)+b'IHDR'+struct.pack('>II',int(sys.argv[2]),int(sys.argv[3]))+b'\x08\x06\x00\x00\x00')
" "$@"; }
pngw() { python3 -c "
import struct,sys
d=open(sys.argv[1],'rb').read(24); print('%dx%d' % struct.unpack('>II',d[16:24]))
" "$1"; }
# a stand-in pngresize: writes a PNG of the size asked, notes it; "fail" in FAKE_FAIL fails
mkdir -p "$TMP/bin"
cat > "$TMP/bin/pngresize" << EOF
#!/bin/sh
# --opaque-height: the bar's visible height, from FILE.opaque (none: fails, as an old pngresize)
[ "\$1" = --opaque-height ] && exec cat "\$2.opaque"
# --stretch-dir W H SRC DST: every SRC/*.png (FAKE_NODIR: an older pngresize without it)
if [ "\$1" = --stretch-dir ]; then
    [ -n "\${FAKE_NODIR:-}\${FAKE_FAIL:-}" ] && exit 1
    echo dir >> "$TMP/calls"
    for f in "\$4"/*.png; do
        [ -f "\$f" ] || continue
        "\$0" --stretch "\$f" "\$5/\${f##*/}" "\$2" "\$3" || exit 1
    done
    exit 0
fi
for a; do case "\$a" in --*) ;; *) set -- "\$@" "\$a" ;; esac; shift; done
[ -n "\${FAKE_FAIL:-}" ] && exit 1
python3 -c "
import struct,sys
open(sys.argv[1],'wb').write(b'\x89PNG\r\n\x1a\n'+struct.pack('>I',13)+b'IHDR'+struct.pack('>II',int(sys.argv[2]),int(sys.argv[3]))+b'\x08\x06\x00\x00\x00')
" "\$2" "\$3" "\$4"
echo "\$3x\$4" >> "$TMP/resized"
EOF
chmod +x "$TMP/bin/pngresize"
n_src=$(ls "$RES/small-src" 2> /dev/null | wc -l)
n_big=$(ls "$RES"/*.png | wc -l)
check "a master and a small icon for every picture" sh -c "[ $n_src -eq $n_big ] && [ \$(ls '$RES/small' | wc -l) -eq $n_big ]"
check "masters are 96x96" test "$(pngw "$RES/small-src/gba.png")" = 96x96
check "small icons are 45x45: 75% of Silky RedOnion's folder icon at 6 rows" test "$(pngw "$RES/small/gba.png")" = 45x45
D=$TMP/consoles
mkdir -p "$D/small"
echo mine > "$D/small/gba.png"
CONSOLE_PICTURES_SRC="$RES" CONSOLE_PICTURES_DEST="$D" PNGRESIZE="$TMP/bin/pngresize" sh "$CP"
check "Emu PSX: the PlayStation master and small icon" sh -c "cmp -s '$RES/small-src/ps.png' '$D/small-src/psx.png' && cmp -s '$RES/small/ps.png' '$D/small/psx.png'"
check "_default too" test -f "$D/small/_default.png"
check "a small icon put there by hand stays" test "$(cat "$D/small/gba.png")" = mine
# the set made at 32 px (8 rows): a console added by an update gets 32 px too
rm -f "$D/small/"*.png
mkpng "$D/small/_default.png" 32 32
rm -f "$D/small/fc.png" "$TMP/resized"
CONSOLE_PICTURES_SRC="$RES" CONSOLE_PICTURES_DEST="$D" PNGRESIZE="$TMP/bin/pngresize" sh "$CP"
check "a new one at the set's size" test "$(pngw "$D/small/fc.png")" = 32x32
# small-src/.version (robcodedev): newer masters replace the old ones, their
# icons made again at the set's size; a hand-made icon without a master stays
check "the shipped masters have a version" sh -c 'case "$(cat "$1")" in "" | *[!0-9]*) exit 1 ;; esac' _ "$RES/small-src/.version"
check "and the SD card has it after an install" cmp -s "$RES/small-src/.version" "$D/small-src/.version"
RES2=$TMP/res2
cp -r "$RES" "$RES2"
echo $(($(cat "$RES/small-src/.version") + 1)) > "$RES2/small-src/.version"
cp "$RES2/small-src/fc.png" "$TMP/fc-old.png"
mkpng "$RES2/small-src/fc.png" 96 96
echo mine > "$D/small/zzhand.png"
rm -f "$TMP/resized"
CONSOLE_PICTURES_SRC="$RES2" CONSOLE_PICTURES_DEST="$D" PNGRESIZE="$TMP/bin/pngresize" sh "$CP"
check "a newer version: the redrawn master replaces the old one" cmp -s "$RES2/small-src/fc.png" "$D/small-src/fc.png"
check "its icon made again, at the set's size" sh -c "grep -q '^32x32$' '$TMP/resized' && [ \"\$(python3 -c \"import struct,sys; print('%dx%d' % struct.unpack('>II', open(sys.argv[1],'rb').read()[16:24]))\" '$D/small/fc.png')\" = 32x32 ]"
check "the version copied" cmp -s "$RES2/small-src/.version" "$D/small-src/.version"
check "a hand-made icon without a master stays" test "$(cat "$D/small/zzhand.png")" = mine
cp "$TMP/fc-old.png" "$D/small-src/fc.png"
CONSOLE_PICTURES_SRC="$RES2" CONSOLE_PICTURES_DEST="$D" PNGRESIZE="$TMP/bin/pngresize" sh "$CP"
check "the same version again: masters left as they are" cmp -s "$TMP/fc-old.png" "$D/small-src/fc.png"
rm -f "$D/small/zzhand.png"
# an update on a device set to 10 rows (robcodedev): the shipped 6-row set
# made again at the 10-row size; at 6 rows nothing is made
UPD=$TMP/upd
mkdir -p "$UPD/sd/.tmp_update/config" "$UPD/theme/skin"
mkpng "$UPD/theme/skin/icon-folder.png" 60 60
printf '{\n\t"theme":\t"%s/",\n\t"vol":\t15\n}\n' "$UPD/theme" > "$UPD/system.json"
echo 10 > "$UPD/sd/.tmp_update/config/.romListRows"
up() { CONSOLE_PICTURES_SRC="$RES" CONSOLE_PICTURES_DEST="$UPD/consoles" CONSOLE_PICTURES_SD="$UPD/sd" SYSTEM_JSON="$UPD/system.json" RESCALE="$RESCALE" PNGRESIZE="$TMP/bin/pngresize" sh "$CP"; }
up
check "10 rows: after the update the icons are at the 10-row size, 27x27" test "$(pngw "$UPD/consoles/small/gba.png") $(pngw "$UPD/consoles/small/_default.png")" = "27x27 27x27"
rm -f "$TMP/resized"
up
check "the next update: right already, nothing made" test ! -f "$TMP/resized"
rm -rf "$UPD/consoles"
echo 6 > "$UPD/sd/.tmp_update/config/.romListRows"
up
check "6 rows: the shipped set, nothing made" sh -c "[ ! -f '$TMP/resized' ] && cmp -s '$RES/small/gba.png' '$UPD/consoles/small/gba.png'"
rm -rf "$UPD/consoles"
rm "$UPD/sd/.tmp_update/config/.romListRows"
up
check "no row count saved: 6 rows" test ! -f "$TMP/resized"
unset -f up
# an interrupted regeneration: small/ moved away, the new set not in place
rm -rf "$D/small.old"; mv "$D/small" "$D/small.old"; mkdir "$D/small.tmp"
CONSOLE_PICTURES_SRC="$RES" CONSOLE_PICTURES_DEST="$D" sh "$CP" renamed
check "at boot the old set comes back" sh -c "[ -f '$D/small/_default.png' ] && [ ! -e '$D/small.old' ] && [ ! -e '$D/small.tmp' ]"
mkdir "$D/small.old"
CONSOLE_PICTURES_SRC="$RES" CONSOLE_PICTURES_DEST="$D" sh "$CP" renamed
check "a set already in place: the old one goes" sh -c "[ -f '$D/small/_default.png' ] && [ ! -e '$D/small.old' ]"
# rescale_theme_list_icons.sh: small/ at 75% of the folder icon (the row
# height at most): at 100% a square picture went past the 50 px selection bar
theme=$TMP/theme
mkdir -p "$theme/skin"
mkpng "$theme/skin/icon-folder.png" 60 60
rm -rf "$D/small"; mkdir "$D/small"; cp "$RES/small/"*.png "$D/small/"
echo mine > "$D/small/zzmine.png"
rm -f "$TMP/resized"
sm() { CONSOLE_PICTURES="$D" THEME_OVERRIDES="$TMP/profile" BUILTIN_THEME="$TMP/builtin" PNGRESIZE="$TMP/bin/pngresize" PNGSCALE=/none sh "$RESCALE" "$@" > /dev/null 2>&1; }
sm "$theme" 60 6
check "6 rows, a 60 px folder icon: the shipped 45 px set stays, nothing made" sh -c "[ ! -f '$TMP/resized' ] && cmp -s '$RES/small/gba.png' '$D/small/gba.png'"
rm -f "$TMP/calls"
sm "$theme" 30 12
check "12 rows: the folder icon at 30 px, the small icons at 22x22" test "$(pngw "$D/small/gba.png") $(pngw "$D/small/_default.png")" = "22x22 22x22"
check "all the masters in one pngresize run" test "$(cat "$TMP/calls" 2> /dev/null)" = dir
check "one for every master" test "$(ls "$D/small-src" | wc -l)" -le "$(ls "$D/small" | wc -l)"
check "a small icon without a master is kept" test "$(cat "$D/small/zzmine.png")" = mine
check "no small.tmp or small.old left" sh -c "[ ! -e '$D/small.tmp' ] && [ ! -e '$D/small.old' ]"
# the old set is deleted after the script ends: a slow rm is still going when it returns
mkdir -p "$TMP/slowbin"
printf '#!/bin/sh\ncase "$*" in *small.trash*) sleep 1 ;; esac\nexec /bin/rm "$@"\n' > "$TMP/slowbin/rm"
chmod +x "$TMP/slowbin/rm"
PATH="$TMP/slowbin:$PATH" sm "$theme" 36 10
check "the old set's deletion does not hold up the script" sh -c "ls -d '$D'/small.trash.* > /dev/null 2>&1"
check "the new set is in place meanwhile" test "$(pngw "$D/small/gba.png")" = "27x27"
i=0
while ls -d "$D"/small.trash.* > /dev/null 2>&1 && [ $i -lt 50 ]; do sleep 0.1; i=$((i + 1)); done
check "and the old set goes" sh -c "! ls -d '$D'/small.trash.* > /dev/null 2>&1"
# one a power cut left: at boot, and on the next run that makes a set (a theme's)
mkdir -p "$D/small.trash.99999/x"
CONSOLE_PICTURES_SRC="$RES" CONSOLE_PICTURES_DEST="$D" sh "$CP" renamed
check "at boot an old set a power cut left goes" test ! -e "$D/small.trash.99999"
mkdir -p "$D/small.trash.99999/x"
sm "$theme" 30 12
i=0
while ls -d "$D"/small.trash.* > /dev/null 2>&1 && [ $i -lt 50 ]; do sleep 0.1; i=$((i + 1)); done
check "the next run deletes it too" test ! -e "$D/small.trash.99999"
FAKE_NODIR=1 sm "$theme" 40 9
check "a pngresize without --stretch-dir: one by one, same result" test "$(pngw "$D/small/gba.png") $(pngw "$D/small/_default.png")" = "30x30 30x30"
sm "$theme" 30 12
FAKE_FAIL=1 sm "$theme" 60 6
check "a failed run keeps the set it had" test "$(pngw "$D/small/gba.png") $(ls -d "$D/small.tmp" 2> /dev/null)" = "22x22 "
sm "$theme" 60 6
check "back to 6 rows: 45x45 again" test "$(pngw "$D/small/gba.png")" = 45x45
# a theme with a 40 px folder icon: 40 px, also at 6 rows
theme2=$TMP/theme2
mkdir -p "$theme2/skin"
mkpng "$theme2/skin/icon-folder.png" 40 40
sm "$theme2" 60 6
check "a 40 px folder icon: 30x30" test "$(pngw "$D/small/gba.png")" = 30x30
# a 64x48 folder icon at 6 rows: the box is 64 wide and 48 tall
mkpng "$theme2/skin/icon-folder.png" 64 48
sm "$theme2" 60 6
check "a 64x48 folder icon: 36x36, nothing cut off" test "$(pngw "$D/small/gba.png")" = 36x36
# the profile override wins, as in Open MainUI
mkdir -p "$TMP/profile/skin"
mkpng "$TMP/profile/skin/icon-folder.png" 36 36
sm "$theme2" 60 6
check "the profile's folder icon wins" test "$(pngw "$D/small/gba.png")" = 27x27
rm -rf "$TMP/profile"
# a theme without a folder icon: the built-in theme's (miyoo/app)
rm "$theme2/skin/icon-folder.png"
mkdir -p "$TMP/builtin/skin"
mkpng "$TMP/builtin/skin/icon-folder.png" 52 52
sm "$theme2" 60 6
check "no folder icon in the theme: the built-in theme's" test "$(pngw "$D/small/gba.png")" = 39x39
# "small": the console list's icons only (Resize theme icons to fit off)
mkpng "$theme2/skin/icon-folder.png" 60 60
rm -f "$theme2/skin/"*.bak
sm "$theme2" 30 12 small
check "small only: the theme's folder icon untouched" sh -c "[ ! -e '$theme2/skin/icon-folder.png.bak' ]"
check "small only: the icons fit the 30 px row" test "$(pngw "$D/small/gba.png")" = 22x22
# the visible selection bar, 5 px less, at most 75% of the slot (robcodedev)
theme3=$TMP/theme3
mkdir -p "$theme3/skin"
mkpng "$theme3/skin/icon-folder.png" 60 60
mkpng "$theme3/skin/bg-list-s.png" 640 60; echo 50 > "$theme3/skin/bg-list-s.png.opaque"
sm "$theme3" 60 6
check "Silky's bar, 50 px visible in 60, at 6 rows: 45x45, the shipped set" test "$(pngw "$D/small/gba.png")" = 45x45
echo 60 > "$theme3/skin/bg-list-s.png.opaque"
sm "$theme3" 60 6
check "a bar as tall as the row: 75% of the slot, 45x45 (robcodedev)" test "$(pngw "$D/small/gba.png")" = 45x45
mkpng "$theme3/skin/bg-list-s_12.png" 640 30; echo 24 > "$theme3/skin/bg-list-s_12.png.opaque"
sm "$theme3" 30 12
check "12 rows: the theme's bg-list-s_12.png, 24 px visible: 19x19" test "$(pngw "$D/small/gba.png")" = 19x19
mkdir -p "$TMP/profile/skin"
mkpng "$TMP/profile/skin/bg-list-s.png" 640 60; echo 40 > "$TMP/profile/skin/bg-list-s.png.opaque"
sm "$theme3" 60 6
check "the profile's bar wins over the theme's bg-list-s.png: 35x35" test "$(pngw "$D/small/gba.png")" = 35x35
sm "$theme3" 30 12
check "but not over the theme's bg-list-s_12.png: 19x19" test "$(pngw "$D/small/gba.png")" = 19x19
rm -rf "$TMP/profile"
rm -f "$theme3/skin/"*.bak
mkpng "$theme3/skin/icon-folder.png" 40 40
echo 50 > "$theme3/skin/bg-list-s.png.opaque"
sm "$theme3" 60 6
check "a 40 px folder icon under a 50 px bar: 75% of it, 30x30" test "$(pngw "$D/small/gba.png")" = 30x30
rm "$theme3/skin/bg-list-s.png.opaque"
sm "$theme3" 60 6
check "a bar that cannot be read: 75% of the slot, 30x30" test "$(pngw "$D/small/gba.png")" = 30x30
# "Resize theme icons" off: no bg-list-s_10.png, Open MainUI draws the 60 px
# bar cut to the 36 px row; its 50 visible px are not the row's
echo 50 > "$theme3/skin/bg-list-s.png.opaque"
sm "$theme3" 36 10 small
check "a bar taller than the row (not resized): 75% of the row, 27x27" test "$(pngw "$D/small/gba.png")" = 27x27
rm "$theme3/skin/bg-list-s.png.opaque"
# a thin bar, an 8 px underline in a 60 px picture: not the row's height
echo 8 > "$theme3/skin/bg-list-s.png.opaque"
sm "$theme3" 60 6
check "an 8 px underline: 75% of the slot, 30x30" test "$(pngw "$D/small/gba.png")" = 30x30
rm "$theme3/skin/bg-list-s.png.opaque"
# a theme's own masters (consoles/small-src, robcodedev): its consoles/small/
# made at the same size, RedOnion's set too
theme4=$TMP/theme4
mkdir -p "$theme4/skin" "$theme4/consoles/small-src"
mkpng "$theme4/skin/icon-folder.png" 60 60
mkpng "$theme4/consoles/small-src/gba.png" 96 96
mkpng "$theme4/consoles/small-src/snes.png" 96 96
sm "$theme4" 60 6 small
check "the theme's masters made into its consoles/small/" test "$(pngw "$theme4/consoles/small/gba.png") $(pngw "$theme4/consoles/small/snes.png")" = "45x45 45x45"
check "RedOnion's set at the same size" test "$(pngw "$D/small/gba.png")" = 45x45
rm -f "$TMP/resized"
sm "$theme4" 60 6 small
check "already that size: nothing made again" test ! -f "$TMP/resized"
sm "$theme4" 30 12 small
check "12 rows: the theme's set follows" test "$(pngw "$theme4/consoles/small/gba.png")" = 22x22
FAKE_FAIL=1 sm "$theme4" 60 6 small
check "a failed run keeps the theme's set" test "$(pngw "$theme4/consoles/small/gba.png") $(ls -d "$theme4/consoles/small.tmp" 2> /dev/null)" = "22x22 "
mv "$theme4/consoles/small" "$theme4/consoles/small.old"
sm "$theme4" 30 12 small
check "an interrupted swap in the theme: the set comes back" sh -c "[ -f '$theme4/consoles/small/gba.png' ] && [ ! -e '$theme4/consoles/small.old' ]"
sm "$theme3" 60 6 small
check "a theme without masters gets no consoles/small/" test ! -e "$theme3/consoles"
# a failed icon resize is reported even when the small set needs nothing:
# small_icons kept its own status in the script's, and reset it to 0
theme5=$TMP/theme5
mkdir -p "$theme5/skin"
mkpng "$theme5/skin/icon-folder.png" 60 60
sm "$theme5" 36 10
FAKE_FAIL=1 sm "$theme5" 36 10
check "the folder icon could not be resized: the run fails" test $? -ne 0
unset -f sm
unset -f mkpng pngw
end

# Silky RedOnion's grid icons (KyleBing's pack) were placed at the size of
# the Default pack's icons, and some of those were small: the Commodore 64
# used 55x66 px of its 120x130 canvas, the Atari 2600 83x93, while most
# reach 114 px wide or 98 tall. Every console icon now reaches one of the
# two (96 tall at least), on a 120x130 canvas. Read with python3's zlib
# only (8-bit RGBA PNGs, as the icons are).
begin grid_icons_fill_the_box
if command -v python3 > /dev/null 2>&1; then
    T="$ROOT/static/build/Themes/Silky RedOnion/icons"
    K="$ROOT/static/build/Icons/RedOnion Consoles by KyleBing"
    small=$(python3 - "$T" "$K" << 'PYEOF'
import os, struct, sys, zlib

def content(path):
    data = open(path, 'rb').read()
    pos, idat, w, h = 8, b'', 0, 0
    while pos < len(data):
        n, kind = struct.unpack('>I4s', data[pos:pos + 8])
        body = data[pos + 8:pos + 8 + n]
        if kind == b'IHDR':
            w, h, depth, ctype, _, _, lace = struct.unpack('>IIBBBBB', body)
            if depth != 8 or ctype != 6 or lace:
                return None
        elif kind == b'IDAT':
            idat += body
        pos += 12 + n
    raw, stride, prev = zlib.decompress(idat), w * 4, bytearray(w * 4)
    xs, ys = [], []
    for y in range(h):
        start = y * (stride + 1)
        f, line = raw[start], bytearray(raw[start + 1:start + 1 + stride])
        for i in range(stride):
            a = line[i - 4] if i >= 4 else 0
            b = prev[i]
            c = prev[i - 4] if i >= 4 else 0
            if f == 1:
                line[i] = (line[i] + a) & 255
            elif f == 2:
                line[i] = (line[i] + b) & 255
            elif f == 3:
                line[i] = (line[i] + (a + b) // 2) & 255
            elif f == 4:
                pa, pb, pc = abs(b - c), abs(a - c), abs(a + b - 2 * c)
                line[i] = (line[i] + (a if pa <= pb and pa <= pc else b if pb <= pc else c)) & 255
        for x in range(w):
            if line[x * 4 + 3] > 16:
                xs.append(x)
                ys.append(y)
        prev = line
    if not xs:
        return w, h, 0, 0
    return w, h, max(xs) - min(xs) + 1, max(ys) - min(ys) + 1

out = []
skip = ('allgames.png', 'search.png', 'gametank.png', 'sgfx.png')
for folder in sys.argv[1:]:
    for name in sorted(os.listdir(folder)):
        if not name.endswith('.png') or name in skip:
            continue
        r = content(os.path.join(folder, name))
        if r is None or r[:2] != (120, 130) or (r[2] < 112 and r[3] < 96):
            out.append(' %s/%s:%s' % (os.path.basename(folder), name, r and '%dx%d' % r[2:]))
print(''.join(out))
PYEOF
)
    check "every console icon fills the box:$small" test -z "$small"
else
    skip "grid icon sizes (no python3)"
fi
# dsfast (Package Manager) shares Emu/NDS with DraStic's package: the Package
# Manager counts a package installed when one of its files is on the card and
# removes all of them on uninstall. Its files in Emu/NDS itself (launch.sh,
# libs/libSDL2-2.0.so.0, libs/libasound.so.2, as the release zip has them)
# showed it installed with DraStic alone, and uninstalling it deleted
# DraStic's launcher and libraries. Kept in Emu/NDS/dsfast/ instead.
begin dsfast_package_in_its_own_folder
DSF="$ROOT/static/packages/Emu/Nintendo - DS (dsfast for DraStic)"
check "the package is there" test -f "$DSF/Emu/NDS/dsfast/launch.sh"
# The Package Manager sorts with strcmp: named "(DraStic dsfast)" it came
# just above "(Drastic)", with almost the same name, and the DraStic row
# was switched off by mistake. Now it comes after DraStic's, naming it.
check "the package comes after DraStic's in the list" test "$(cd "$ROOT/static/packages/Emu" && ls -d 'Nintendo - DS ('* | LC_ALL=C sort | tr '\n' '|')" = 'Nintendo - DS (Drastic)|Nintendo - DS (dsfast for DraStic)|'
check "every file of the package is under Emu/NDS/dsfast" test -z "$(cd "$DSF" && find . -type f ! -path './Emu/NDS/dsfast/*')"
for f in libs/libdsfast.so libs/libSDL2-2.0.so.0 libs/libasound.so.2 LICENSE-dsfast.txt SOURCE-dsfast.txt; do
    check "dsfast/$f is in the package" test -s "$DSF/Emu/NDS/dsfast/$f"
done
DSL="$DSF/Emu/NDS/dsfast/launch.sh"
check "DraStic still runs from Emu/NDS (the folder above dsfast)" has_line "$DSL" 'mydir=$(dirname "$(dirname "$0")")'
check "dsfast's libraries come before DraStic's" has_line "$DSL" 'export LD_LIBRARY_PATH=$mydir/dsfast/libs:$mydir/libs:$LD_LIBRARY_PATH'
check "libdsfast is preloaded from dsfast/libs" grep -q 'LD_PRELOAD="$(pwd)/dsfast/libs/libdsfast.so' "$DSL"
check "no path left to the zip's Emu/NDS/libs/libdsfast.so" test -z "$(grep -n '/libs/libdsfast' "$DSL" | grep -v 'dsfast/libs/libdsfast')"
end

# With the dsfast package installed (Emu/NDS/dsfast/launch.sh), DraStic's
# launcher hands the game over to it before doing anything itself, so
# swappiness, CPU clock and the screen mode are set once, by dsfast's.
# Without it nothing changes. Run on a copy, with a stub dsfast launcher.
begin drastic_launch_hands_over_to_dsfast
NDSL="$ROOT/static/packages/Emu/Nintendo - DS (Drastic)/Emu/NDS/launch.sh"
mkdir -p "$TMP/NDS/dsfast"
cp "$NDSL" "$TMP/NDS/launch.sh"
printf '#!/bin/sh\necho "dsfast:$0:$#:$1"\nexit 7\n' > "$TMP/NDS/dsfast/launch.sh"
out=$(sh "$TMP/NDS/launch.sh" "/mnt/SDCARD/Roms/NDS/A b.nds" 2> /dev/null)
rc=$?
check "dsfast's launcher runs, with the ROM as its one argument" test "$out" = "dsfast:$TMP/NDS/dsfast/launch.sh:1:/mnt/SDCARD/Roms/NDS/A b.nds"
check "its exit status is the launcher's" test $rc -eq 7
check "the hand-over comes before DraStic's own setup" test "$(grep -n 'dsfast/launch.sh' "$NDSL" | head -n 1 | cut -d: -f1)" -lt "$(grep -n 'stop_audioserver' "$NDSL" | head -n 1 | cut -d: -f1)"
# ---- bios_check.sh: the BIOS files the consoles with games lack ----

BIOS_CHECK="$ROOT/static/build/.tmp_update/script/bios_check.sh"
BC_TAB=$(printf '\t')

bios_load() { # SD folder: the script's functions, for a card in $TMP
    BIOS_CHECK_SD=$1 BIOS_CHECK_NO_MAIN=1 BIOS_CHECK_ROWS=$TMP/rows
    export BIOS_CHECK_SD BIOS_CHECK_NO_MAIN BIOS_CHECK_ROWS
    . "$BIOS_CHECK"
}

# A console on the card, as Package Manager installs it: its folder (in Emu,
# or "RApp/name"), label, core, rom folder and, when given, a game in it.
bios_console() { # sd folder label core romfolder [game]
    case "$2" in
        */*) _bc_dir=$1/$2 ;;
        *) _bc_dir=$1/Emu/$2 ;;
    esac
    mkdir -p "$_bc_dir" "$1/Roms/$5" "$1/RetroArch/.retroarch/cores" "$1/BIOS"
    printf '{\n"label":"%s",\n"launch":"launch.sh",\n"rompath":"../../Roms/%s",\n"extlist":"gba|gb|bin|cue|chd|zip|7z"\n}\n' "$3" "$5" > "$_bc_dir/config.json"
    printf '%s\n' '#!/bin/sh' 'progdir=`dirname "$0"`' 'cd /mnt/SDCARD/RetroArch/' \
        "HOME=/mnt/SDCARD/RetroArch/ \$progdir/../../RetroArch/retroarch -v -L \$progdir/../../RetroArch/.retroarch/cores/$4_libretro.so \"\$1\"" > "$_bc_dir/launch.sh"
    : > "$1/RetroArch/.retroarch/cores/$4_libretro.so"
    [ -z "$6" ] || : > "$1/Roms/$5/$6"
}

# A core's .info on the card: its display name, then for each BIOS file its
# path, "required" or "optional", and the md5 in the notes ("-": none).
bios_info() { # sd core display-name [path required|optional md5]...
    _bi_file=$1/RetroArch/.retroarch/cores/$2_libretro.info
    mkdir -p "${_bi_file%/*}"
    printf 'display_name = "%s"\n' "$3" > "$_bi_file"
    shift 3
    _bi_n=0
    _bi_notes=
    while [ $# -ge 3 ]; do
        _bi_opt=true
        [ "$2" = required ] && _bi_opt=false
        printf 'firmware%s_desc = "%s"\nfirmware%s_path = "%s"\nfirmware%s_opt = "%s"\n' \
            "$_bi_n" "$1" "$_bi_n" "$1" "$_bi_n" "$_bi_opt" >> "$_bi_file"
        [ "$3" = - ] || _bi_notes="$_bi_notes(!) $1 (md5): $3|"
        _bi_n=$((_bi_n + 1))
        shift 3
    done
    printf 'firmware_count = %s\nnotes = "%s[i] A note."\n' "$_bi_n" "$_bi_notes" >> "$_bi_file"
}

# The row with LABEL (the second field) in the rows written for Tweaks.
bios_row() { # label
    BR_LABEL=$1 awk -F "$BC_TAB" '$2 == ENVIRON["BR_LABEL"]' "$TMP/rows" 2> /dev/null
}

bios_note_has() { # label, a text in its note
    case "$(bios_row "$1" | cut -f 4)" in
        *"$2"*) return 0 ;;
    esac
    return 1
}

begin bios_check_names_a_required_file_that_is_missing
bios_load "$TMP/sd"
bios_console "$TMP/sd" INTELLIVISION IntelliVis freeintv INTELLIVISION game.bin
bios_info "$TMP/sd" freeintv "Mattel - Intellivision (FreeIntv)" exec.bin required -
bios_check > "$TMP/out" 2>&1
_rc=$?
check "it ends well" test "$_rc" -eq 0
check "one row for the file, as missing" test "$(bios_row exec.bin | cut -f 1,3)" = "missing${BC_TAB}missing"
check "its note names the console and the core" bios_note_has exec.bin "IntelliVis (FreeIntv)"
check "and where the file goes" bios_note_has exec.bin "BIOS folder"
# The info dialog of Tweaks joins a single line break: paragraphs
check "each in a paragraph" bios_note_has exec.bin 'Needed by: IntelliVis (FreeIntv)\n\nCopy it to the BIOS folder on the SD card.'
check "nothing else is listed" test "$(wc -l < "$TMP/rows")" -eq 1
end

begin bios_check_passes_a_required_file_that_is_there
bios_load "$TMP/sd"
bios_console "$TMP/sd" INTELLIVISION IntelliVis freeintv INTELLIVISION game.bin
bios_info "$TMP/sd" freeintv "Mattel - Intellivision (FreeIntv)" exec.bin required -
: > "$TMP/sd/BIOS/exec.bin"
bios_check > "$TMP/out" 2>&1
check "no row for it" test -z "$(bios_row exec.bin)"
check "one row says that nothing is missing" test "$(cut -f 1 "$TMP/rows" 2> /dev/null)" = ok
end

begin bios_check_leaves_out_a_console_without_games
bios_load "$TMP/sd"
bios_console "$TMP/sd" INTELLIVISION IntelliVis freeintv INTELLIVISION
bios_info "$TMP/sd" freeintv "Mattel - Intellivision (FreeIntv)" exec.bin required -
mkdir -p "$TMP/sd/Roms/INTELLIVISION/Imgs"
: > "$TMP/sd/Roms/INTELLIVISION/Imgs/game.png"
: > "$TMP/sd/Roms/INTELLIVISION/miyoogamelist.xml"
bios_check > "$TMP/out" 2>&1
check "box art and the game list are not games: nothing asked for" test "$(cut -f 1 "$TMP/rows" 2> /dev/null)" = ok
mkdir -p "$TMP/sd/Roms/INTELLIVISION/Hacks"
: > "$TMP/sd/Roms/INTELLIVISION/Hacks/game.bin"
bios_check > "$TMP/out" 2>&1
check "a game in a subfolder counts" test -n "$(bios_row exec.bin)"
rm -rf "$TMP/sd/Roms/INTELLIVISION/Hacks"
mkdir -p "$TMP/sd/Roms/INTELLIVISION/Collection/Crash"
: > "$TMP/sd/Roms/INTELLIVISION/Collection/Crash/game.bin"
bios_check > "$TMP/out" 2>&1
check "and one more folders down" test -n "$(bios_row exec.bin)"
rm -rf "$TMP/sd/Roms/INTELLIVISION/Collection"
mkdir -p "$TMP/sd/Roms/INTELLIVISION/Hacks/Imgs" "$TMP/sd/Roms/INTELLIVISION/.hidden"
: > "$TMP/sd/Roms/INTELLIVISION/Hacks/Imgs/game.bin"
: > "$TMP/sd/Roms/INTELLIVISION/.hidden/game.bin"
: > "$TMP/sd/Roms/INTELLIVISION/Hacks/.game.bin"
bios_check > "$TMP/out" 2>&1
check "but not box art deeper down, nor hidden files and folders" test "$(cut -f 1 "$TMP/rows" 2> /dev/null)" = ok
# A console that does not list its extensions
rm -rf "$TMP/sd/Roms/INTELLIVISION/Hacks" "$TMP/sd/Roms/INTELLIVISION/.hidden"
printf '{\n"label":"IntelliVis",\n"rompath":"../../Roms/INTELLIVISION"\n}\n' > "$TMP/sd/Emu/INTELLIVISION/config.json"
: > "$TMP/sd/Roms/INTELLIVISION/INTELLIVISION_cache6.db"
bios_check > "$TMP/out" 2>&1
check "no extension list: the game list, its cache and box art are still not games" test "$(cut -f 1 "$TMP/rows" 2> /dev/null)" = ok
: > "$TMP/sd/Roms/INTELLIVISION/game.int"
bios_check > "$TMP/out" 2>&1
check "any other file is" test -n "$(bios_row exec.bin)"
end

begin bios_check_reads_the_core_as_the_game_list_options_do
bios_load "$TMP/sd"
# The GBA launcher names its core in a variable
bios_console "$TMP/sd" GBA GBA gpsp GBA game.gba
printf '%s\n' '#!/bin/sh' 'default_core=gpsp' 'if [ -f "$mgba_state" ]; then' '    default_core=mgba' 'fi' \
    'HOME=/mnt/SDCARD/RetroArch/ ./retroarch -v -L ".retroarch/cores/${default_core}_libretro.so" "$1"' > "$TMP/sd/Emu/GBA/launch.sh"
bios_info "$TMP/sd" gpsp "Nintendo - Game Boy Advance (gpSP)" gba_bios.bin required -
bios_info "$TMP/sd" mgba "Nintendo - Game Boy Advance (mGBA)" gba_bios.bin optional -
bios_check > "$TMP/out" 2>&1
check "default_core= names the core" bios_note_has gba_bios.bin "GBA (gpSP)"
# Game core > All games: mGBA for the whole console
mkdir -p "$TMP/sd/.tmp_update/config/system_cores"
echo mgba_libretro > "$TMP/sd/.tmp_update/config/system_cores/Emu-GBA"
bios_check > "$TMP/out" 2>&1
check "a core chosen for the console that is not installed: the launcher's" bios_note_has gba_bios.bin "GBA (gpSP)"
: > "$TMP/sd/RetroArch/.retroarch/cores/mgba_libretro.so"
bios_check > "$TMP/out" 2>&1
check "installed: its list is the one read (optional for mGBA)" test "$(cut -f 1,2 "$TMP/rows")" = "optional${BC_TAB}GBA (mGBA)"
end

begin bios_check_skips_what_it_cannot_judge
bios_load "$TMP/sd"
# An emulator of its own (DraStic): no core, so no list
bios_console "$TMP/sd" NDS NDS drastic NDS game.zip
printf '%s\n' '#!/bin/sh' 'cd "$progdir"' './drastic "$1"' > "$TMP/sd/Emu/NDS/launch.sh"
# A core without an .info
bios_console "$TMP/sd" SATURN Saturn yabadabadoo SATURN game.chd
# A folder that is not a console
mkdir -p "$TMP/sd/Emu/notes"
bios_check > "$TMP/out" 2>&1
_rc=$?
check "it ends well" test "$_rc" -eq 0
check "and asks for nothing" test "$(cut -f 1 "$TMP/rows" 2> /dev/null | head -n 1)" = ok
# "No BIOS file is missing" would hide the consoles it did not check
check "nor says that nothing is missing" test "$(cut -f 2 "$TMP/rows" | head -n 1)" = "Checked consoles: none missing"
check "a row says how many were not checked" test "$(bios_row "Not checked" | cut -f 1,3)" = "unchecked${BC_TAB}2 consoles"
check "it is the last row" test "$(tail -n 1 "$TMP/rows" | cut -f 2)" = "Not checked"
check "its note names them, and why" bios_note_has "Not checked" 'No RetroArch core found: NDS\n\nThe core has no list of BIOS files: Saturn (yabadabadoo)'
check "and points to the report" bios_note_has "Not checked" '\n\nThe whole report is in BIOS/bios_check.txt on the SD card.'
check "the sum says so too" test "$(cat "$TMP/out")" = "Checked consoles: none missing, 2 consoles not checked"
rm -rf "$TMP/sd/Emu/NDS"
bios_check > "$TMP/out" 2>&1
check "one console" test "$(bios_row "Not checked" | cut -f 3)" = "1 console"
# A console without games is not one that was not checked
rm -rf "$TMP/sd/Roms/SATURN"
bios_check > "$TMP/out" 2>&1
check "none: no such row" test -z "$(bios_row "Not checked")"
check "and nothing is missing" test "$(cut -f 2 "$TMP/rows")" = "No BIOS file is missing"
end

begin bios_check_not_checked_note_fits_the_note_of_tweaks
bios_load "$TMP/sd"
_i=0
while [ $_i -lt 40 ]; do
    bios_console "$TMP/sd" "C$_i" "A console named $_i" "nolist$_i" "C$_i" game.zip
    _i=$((_i + 1))
done
bios_check > "$TMP/out" 2>&1
_note=$(bios_row "Not checked" | cut -f 4)
check "the count" test "$(bios_row "Not checked" | cut -f 3)" = "40 consoles"
check "at most 255 characters" test "$(printf '%s' "$_note" | sed 's/\\n/x/g' | wc -c)" -le 255
check "the list cut short" bios_note_has "Not checked" ", ..."
check "the report still named" bios_note_has "Not checked" "BIOS/bios_check.txt"
end

begin bios_check_one_file_whatever_its_case
bios_load "$TMP/sd"
# The FAT card does not tell PSXONPSP660.bin from psxonpsp660.bin
bios_console "$TMP/sd" PSX PSX pcsx_rearmed PS game.chd
bios_info "$TMP/sd" pcsx_rearmed "Sony - PlayStation (PCSX ReARMed)" scph5500.bin optional -
bios_console "$TMP/sd" RApp/swanstation SwanStation km_duckswanstation_xtreme_amped PS game.chd
bios_info "$TMP/sd" km_duckswanstation_xtreme_amped "Sony - PSX (km_DuckSwanStation Xtreme Amped)" psxonpsp660.bin required c53ca5908936d412331790f4426c6c33
bios_console "$TMP/sd" RApp/another Other otherpsx PS game.chd
bios_info "$TMP/sd" otherpsx "Sony - PSX (Other)" PSXONPSP660.BIN required 00000000000000000000000000000000
bios_check > "$TMP/out" 2>&1
check "one row for the missing file, for both consoles" test "$(cut -f 1 "$TMP/rows" | grep -c missing)" -eq 1
check "named as the first console writes it, its note names both" bios_note_has PSXONPSP660.BIN "Other (Other), SwanStation (km_DuckSwanStation Xtreme Amped)"
# On the host's file system, links stand for the card's one file
printf 'x' > "$TMP/sd/BIOS/PSXONPSP660.bin"
ln -s PSXONPSP660.bin "$TMP/sd/BIOS/psxonpsp660.bin"
ln -s PSXONPSP660.bin "$TMP/sd/BIOS/PSXONPSP660.BIN"
bios_check > "$TMP/out" 2>&1
check "a different copy: one row" test "$(cut -f 1 "$TMP/rows" | grep -c different)" -eq 1
check "for both consoles" bios_note_has PSXONPSP660.BIN "Other (Other), SwanStation (km_DuckSwanStation Xtreme Amped)"
# A rule and a core's list that write one file in two ways
rm -rf "$TMP/sd/RApp" "$TMP/sd/BIOS"/*
bios_info "$TMP/sd" pcsx_rearmed "Sony - PlayStation (PCSX ReARMed)" psxonpsp660.bin optional -
bios_check > "$TMP/out" 2>&1
check "the rule's file is not also an optional one" test "$(cut -f 1 "$TMP/rows")" = wanted
# An optional file two cores write in two ways is one optional file
rm -rf "$TMP/sd/Emu/PSX"
bios_console "$TMP/sd" GB GB gambatte GB game.gb
bios_info "$TMP/sd" gambatte "Nintendo - Game Boy / Color (Gambatte)" GB_BIOS.BIN optional -
bios_console "$TMP/sd" RApp/sameboy SameBoy sameboy GB game.gb
bios_info "$TMP/sd" sameboy "Nintendo - Game Boy / Color (SameBoy)" gb_bios.bin optional -
bios_check > "$TMP/out" 2>&1
check "in the sum" test "$(cat "$TMP/out")" = "1 optional"
end

begin bios_check_amiga_starts_without_a_kickstart
bios_load "$TMP/sd"
# PUAE and UAE4ARM start the games on their built-in AROS Kickstart when
# none is found ("No Kickstart file found - add for better compatibility")
bios_console "$TMP/sd" AMIGA Amiga puae2021 AMIGA game.zip
bios_info "$TMP/sd" puae2021 "Commodore - Amiga (PUAE 2021)" kick34005.A500 required - kick37175.A500 required - kick40063.A600 required - kick40068.A1200 required - kick40060.CD32 optional - kick40060.CD32.ext optional -
bios_check > "$TMP/out" 2>&1
check "not missing: one row, some games need one" test "$(cut -f 1,2,3 "$TMP/rows" | head -n 1)" = "wanted${BC_TAB}kick34005.A500${BC_TAB}may be needed"
check "any of them" bios_note_has kick34005.A500 "One of: kick34005.A500, kick37175.A500, kick40063.A600, kick40068.A1200"
check "nothing is missing" test -z "$(cut -f 1 "$TMP/rows" | grep missing)"
: > "$TMP/sd/BIOS/kick40068.A1200"
bios_check > "$TMP/out" 2>&1
check "one of them copied: no such row" test -z "$(bios_row kick34005.A500)"
# UAE4ARM requires the CD32 files too, which only the CD32 games need
rm -rf "$TMP/sd/Emu/AMIGA" "$TMP/sd/BIOS"/*
bios_console "$TMP/sd" RApp/uae4arm uae4arm uae4arm AMIGA game.zip
bios_console "$TMP/sd" RApp/uae4arm_cd32 uae4arm_cd32 uae4arm AMIGACD game.chd
bios_info "$TMP/sd" uae4arm "Commodore - Amiga (UAE4ARM)" kick34005.A500 required - kick40063.A600 required - kick40068.A1200 required - kick40060.CD32 required - kick40060.CD32.ext required -
bios_check > "$TMP/out" 2>&1
check "the Amiga games: may need a Kickstart" bios_note_has kick34005.A500 "Used by: uae4arm (UAE4ARM)"
check "the CD32 games need its two files" test "$(cut -f 1,2 "$TMP/rows" | grep missing | tr '\n' ' ')" = "missing${BC_TAB}kick40060.CD32 missing${BC_TAB}kick40060.CD32.ext "
check "for the CD32 only" bios_note_has kick40060.CD32 'Needed by: uae4arm_cd32 (UAE4ARM)\n'
check "which needs no other Kickstart" test "$(cut -f 1 "$TMP/rows" | grep -c wanted)" -eq 1
end

begin bios_check_reads_any_console_folder_and_config
bios_load "$TMP/sd"
bios_console "$TMP/sd" "RApp/gpSP two" x gpsp GBA game.gba
printf '{ "label": "GBA two", "launch": "launch.sh", "rompath": "../../Roms/GBA", "extlist": "gba|zip" }\n' > "$TMP/sd/RApp/gpSP two/config.json"
bios_info "$TMP/sd" gpsp "Nintendo - Game Boy Advance (gpSP)" gba_bios.bin required -
bios_check > "$TMP/out" 2>&1
check "a console in RApp, a space in its folder, config.json on one line" bios_note_has gba_bios.bin "GBA two (gpSP)"
end

begin bios_check_optional_files_one_row_for_the_console
bios_load "$TMP/sd"
bios_console "$TMP/sd" GB GB gambatte GB game.gb
bios_info "$TMP/sd" gambatte "Nintendo - Game Boy / Color (Gambatte)" gb_bios.bin optional - gbc_bios.bin optional -
bios_check > "$TMP/out" 2>&1
check "one row, for the console" test "$(cut -f 1,2,3 "$TMP/rows")" = "optional${BC_TAB}GB (Gambatte)${BC_TAB}2 optional"
check "its note lists the files" bios_note_has "GB (Gambatte)" "gb_bios.bin, gbc_bios.bin"
: > "$TMP/sd/BIOS/gb_bios.bin"
bios_check > "$TMP/out" 2>&1
check "one of them copied: one left" test "$(bios_row "GB (Gambatte)" | cut -f 3)" = "1 optional"
: > "$TMP/sd/BIOS/gbc_bios.bin"
bios_check > "$TMP/out" 2>&1
check "both: nothing to say" test "$(cut -f 1 "$TMP/rows")" = ok
# A second console on the same core
bios_console "$TMP/sd" GBC GBC gambatte GBC game.gb
rm "$TMP/sd/BIOS/gb_bios.bin"
bios_check > "$TMP/out" 2>&1
check "two consoles on one core, the same file: one row for both" test "$(cut -f 2,3 "$TMP/rows")" = "GB, GBC (Gambatte)${BC_TAB}1 optional"
end

begin bios_check_note_fits_the_note_of_tweaks
bios_load "$TMP/sd"
bios_console "$TMP/sd" ARCADE Arcade fbneo ARCADE game.zip
set --
for _i in 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16 17 18 19 20 21; do
    set -- "$@" "fbneo/a_long_bios_name_$_i.zip" optional -
done
bios_info "$TMP/sd" fbneo "Arcade (FinalBurn Neo)" "$@"
bios_check > "$TMP/out" 2>&1
check "all are counted" test "$(bios_row "Arcade (FinalBurn Neo)" | cut -f 3)" = "21 optional"
# STR_MAX (256) with its end: 255 characters, each "\n" being one
_note=$(bios_row "Arcade (FinalBurn Neo)" | cut -f 4 | sed 's/\\n/#/g')
check "the note is cut to fit" test "${#_note}" -le 255
check "and says so" bios_note_has "Arcade (FinalBurn Neo)" "..."
end

begin bios_check_tells_a_different_copy
bios_load "$TMP/sd"
bios_console "$TMP/sd" GBA GBA gpsp GBA game.gba
printf 'the right dump' > "$TMP/right"
printf 'another dump' > "$TMP/other"
_md5=$(md5sum "$TMP/right" | cut -d ' ' -f 1)
bios_info "$TMP/sd" gpsp "Nintendo - Game Boy Advance (gpSP)" gba_bios.bin required "$_md5"
cp "$TMP/other" "$TMP/sd/BIOS/gba_bios.bin"
bios_check > "$TMP/out" 2>&1
check "not the copy in the core's notes" test "$(bios_row gba_bios.bin | cut -f 1,3)" = "different${BC_TAB}different copy"
check "its note says that it may work" bios_note_has gba_bios.bin '(gpSP)\n\nNot the copy the core expects (md5). It may still work.'
cp "$TMP/right" "$TMP/sd/BIOS/gba_bios.bin"
bios_check > "$TMP/out" 2>&1
check "the copy the core expects: no row" test "$(cut -f 1 "$TMP/rows")" = ok
# Two sums for one file, the right one in capitals
printf 'display_name = "Nintendo - Game Boy Advance (gpSP)"\nfirmware_count = 1\nfirmware0_path = "gba_bios.bin"\nfirmware0_opt = "false"\nnotes = "(!) gba_bios.bin (md5): 00000000000000000000000000000000|(!) gba_bios.bin (md5): %s"\n' \
    "$(printf '%s' "$_md5" | tr a-f A-F)" > "$TMP/sd/RetroArch/.retroarch/cores/gpsp_libretro.info"
bios_check > "$TMP/out" 2>&1
check "one of two sums in the notes, in capitals: no row" test "$(cut -f 1 "$TMP/rows")" = ok
cp "$TMP/other" "$TMP/sd/BIOS/gba_bios.bin"
bios_check > "$TMP/out" 2>&1
check "neither of the two: a different copy" test "$(bios_row gba_bios.bin | cut -f 1)" = different
end

begin bios_check_says_where_a_file_goes
bios_load "$TMP/sd"
bios_console "$TMP/sd" X68000 X68000 px68k X68000 game.zip
bios_info "$TMP/sd" px68k "Sharp - X68000 (PX68k)" keropi/iplrom.dat required -
bios_check > "$TMP/out" 2>&1
check "a file in a folder of BIOS: the label is its name" test "$(bios_row iplrom.dat | cut -f 1)" = missing
check "and the note names the folder" bios_note_has iplrom.dat "BIOS/keropi"
mkdir -p "$TMP/sd/BIOS/keropi"
: > "$TMP/sd/BIOS/keropi/iplrom.dat"
bios_check > "$TMP/out" 2>&1
check "found there" test "$(cut -f 1 "$TMP/rows")" = ok
end

begin bios_check_one_row_for_a_file_two_consoles_need
bios_load "$TMP/sd"
bios_console "$TMP/sd" LYNX Lynx handy LYNX game.zip
bios_console "$TMP/sd" "RApp/mednafen_lynx" "Beetle Lynx" mednafen_lynx LYNX game.zip
bios_info "$TMP/sd" handy "Atari - Lynx (Handy)" lynxboot.img required -
bios_info "$TMP/sd" mednafen_lynx "Atari - Lynx (Beetle Lynx)" lynxboot.img required -
bios_check > "$TMP/out" 2>&1
check "one row" test "$(wc -l < "$TMP/rows")" -eq 1
check "naming both" bios_note_has lynxboot.img "Lynx (Handy), Beetle Lynx (Beetle Lynx)"
end

begin bios_check_lists_what_matters_first
bios_load "$TMP/sd"
bios_console "$TMP/sd" AAA Aaa one AAA game.zip
bios_console "$TMP/sd" BBB Bbb two BBB game.zip
bios_console "$TMP/sd" CCC Ccc three CCC game.zip
printf 'x' > "$TMP/x"
bios_info "$TMP/sd" one "One (One)" one.bin optional -
bios_info "$TMP/sd" two "Two (Two)" two.bin required 00000000000000000000000000000000
bios_info "$TMP/sd" three "Three (Three)" three.bin required -
cp "$TMP/x" "$TMP/sd/BIOS/two.bin"
bios_check > "$TMP/out" 2>&1
check "missing, then a different copy, then the optional ones" test "$(cut -f 1 "$TMP/rows" | tr '\n' ' ')" = "missing different optional "
# Tweaks' info dialog keeps a line break after ":" and between paragraphs
check "no line break that the dialog would join" test -z "$(cut -f 4 "$TMP/rows" | sed 's/\\n\\n//g; s/:\\n//g' | grep -F '\n')"
end

begin bios_check_console_needs_a_file_its_core_calls_optional
bios_load "$TMP/sd"
# FCEUmm: the disk system's BIOS is optional for the NES, a disk needs it
bios_console "$TMP/sd" FC NES fceumm FC game.zip
bios_console "$TMP/sd" FDS FDS fceumm FDS game.zip
bios_info "$TMP/sd" fceumm "Nintendo - NES / Famicom (FCEUmm)" disksys.rom optional - nes.pal optional -
bios_check > "$TMP/out" 2>&1
check "missing" test "$(bios_row disksys.rom | cut -f 1)" = missing
check "for the disk system alone" bios_note_has disksys.rom 'Needed by: FDS (FCEUmm)\n'
check "optional for the NES" bios_note_has "NES (FCEUmm)" "disksys.rom, nes.pal"
check "the disk system's other file stays optional" bios_note_has "FDS (FCEUmm)" "not found:\\nnes.pal"
: > "$TMP/sd/BIOS/disksys.rom"
bios_check > "$TMP/out" 2>&1
check "copied: no row for it" test -z "$(bios_row disksys.rom)"
end

begin bios_check_any_one_of_a_group_is_enough
bios_load "$TMP/sd"
# Sega CD: a BIOS for each region
bios_console "$TMP/sd" SEGACD "Sega CD" picodrive SEGACD game.chd
bios_info "$TMP/sd" picodrive "Sega - MS/MD/CD/32X (PicoDrive)" bios_CD_E.bin optional - bios_CD_U.bin optional - bios_CD_J.bin optional -
bios_check > "$TMP/out" 2>&1
check "none of the three: one row, as missing" test "$(cut -f 1,2 "$TMP/rows")" = "missing${BC_TAB}bios_CD_U.bin"
check "naming the three" bios_note_has bios_CD_U.bin '\n\nOne of: bios_CD_U.bin, bios_CD_E.bin, bios_CD_J.bin\n\nCopy it to'
: > "$TMP/sd/BIOS/bios_CD_J.bin"
bios_check > "$TMP/out" 2>&1
check "one of them is enough, and the others are not asked for" test "$(cut -f 1 "$TMP/rows")" = ok
# The copy found is compared as any other
printf 'x' > "$TMP/sd/BIOS/bios_CD_J.bin"
bios_info "$TMP/sd" picodrive "Sega - MS/MD/CD/32X (PicoDrive)" bios_CD_E.bin optional - bios_CD_U.bin optional - bios_CD_J.bin optional 00000000000000000000000000000000
bios_check > "$TMP/out" 2>&1
check "not the copy in the notes" test "$(cut -f 1,2 "$TMP/rows")" = "different${BC_TAB}bios_CD_J.bin"
end

begin bios_check_core_requires_what_the_console_does_not
bios_load "$TMP/sd"
# O2EM asks for the BIOS of its four machines: an Odyssey2 needs one
bios_console "$TMP/sd" ODYSSEY Odyssey2 o2em ODYSSEY game.zip
bios_info "$TMP/sd" o2em "Magnavox - Odyssey2 / Phillips Videopac+ (O2EM)" o2rom.bin required - c52.bin required - g7400.bin required - jopac.bin required -
: > "$TMP/sd/BIOS/o2rom.bin"
bios_check > "$TMP/out" 2>&1
check "with o2rom.bin, the others are optional there" test "$(cut -f 1,3 "$TMP/rows")" = "optional${BC_TAB}3 optional"
rm "$TMP/sd/BIOS/o2rom.bin"
bios_check > "$TMP/out" 2>&1
check "without it, it alone is missing" test "$(cut -f 1,2 "$TMP/rows" | head -n 1)" = "missing${BC_TAB}o2rom.bin"
check "the others still optional" test "$(sed -n 2p "$TMP/rows" | cut -f 1,3)" = "optional${BC_TAB}3 optional"
# The same core for another folder of games: the core's word
bios_console "$TMP/sd" OTHER Other o2em OTHER game.zip
rm -rf "$TMP/sd/Emu/ODYSSEY"
bios_check > "$TMP/out" 2>&1
check "another console on that core: the four are required" test "$(cut -f 1 "$TMP/rows" | tr '\n' ' ')" = "missing missing missing missing "
end

begin bios_check_neogeo_bios_next_to_the_games
bios_load "$TMP/sd"
bios_console "$TMP/sd" NEOGEO NeoGeo fbalpha2012_neogeo NEOGEO mslug.zip
bios_info "$TMP/sd" fbalpha2012_neogeo "Arcade (FB Alpha 2012 Neo Geo)"
bios_check > "$TMP/out" 2>&1
check "a core without a list, a console with a rule: missing" test "$(cut -f 1,2 "$TMP/rows")" = "missing${BC_TAB}neogeo.zip"
check "either folder will do" bios_note_has neogeo.zip "BIOS or Roms/NEOGEO"
: > "$TMP/sd/Roms/NEOGEO/neogeo.zip"
bios_check > "$TMP/out" 2>&1
check "with the games: found" test "$(cut -f 1 "$TMP/rows")" = ok
rm "$TMP/sd/Roms/NEOGEO/neogeo.zip"
: > "$TMP/sd/BIOS/neogeo.zip"
bios_check > "$TMP/out" 2>&1
check "in BIOS: found" test "$(cut -f 1 "$TMP/rows")" = ok
# The core has no .info at all: the rule still holds
rm "$TMP/sd/BIOS/neogeo.zip" "$TMP/sd/RetroArch/.retroarch/cores/fbalpha2012_neogeo_libretro.info"
bios_check > "$TMP/out" 2>&1
check "no .info: the core's file name in its place" bios_note_has neogeo.zip "NeoGeo (fbalpha2012_neogeo)"
end

begin bios_check_playstation_bios_is_recommended
bios_load "$TMP/sd"
bios_console "$TMP/sd" PSX PSX pcsx_rearmed PS game.chd
bios_info "$TMP/sd" pcsx_rearmed "Sony - PlayStation (PCSX ReARMed)" scph5500.bin optional - scph5501.bin optional - scph5502.bin optional -
bios_check > "$TMP/out" 2>&1
check "no BIOS: one row, not as missing" test "$(cut -f 1,2,3 "$TMP/rows")" = "wanted${BC_TAB}PSXONPSP660.bin${BC_TAB}may be needed"
check "naming the console and the files" bios_note_has PSXONPSP660.bin "PSX (PCSX ReARMed)"
check "all of them" bios_note_has PSXONPSP660.bin "scph1001.bin"
: > "$TMP/sd/BIOS/scph1001.bin"
bios_check > "$TMP/out" 2>&1
check "any of them: nothing to say" test "$(cut -f 1 "$TMP/rows")" = ok
end

begin bios_check_bluemsx_folders
bios_load "$TMP/sd"
bios_console "$TMP/sd" MSX MSX bluemsx MSX game.zip
bios_info "$TMP/sd" bluemsx "MSX/SVI/ColecoVision/SG-1000 (blueMSX)"
bios_check > "$TMP/out" 2>&1
check "its two folders" test "$(cut -f 1,2 "$TMP/rows" | tr '\n' ' ')" = "missing${BC_TAB}Machines missing${BC_TAB}Databases "
check "called folders" bios_note_has Machines "Copy the folder to the BIOS folder"
mkdir -p "$TMP/sd/BIOS/Machines" "$TMP/sd/BIOS/Databases"
bios_check > "$TMP/out" 2>&1
check "there: nothing to say" test "$(cut -f 1 "$TMP/rows")" = ok
# fMSX on the same games: the rule is blueMSX's
rm -rf "$TMP/sd/BIOS/Machines" "$TMP/sd/BIOS/Databases" "$TMP/sd/Emu/MSX"
bios_console "$TMP/sd" RApp/fMSX fMSX fmsx MSX game.zip
bios_info "$TMP/sd" fmsx "Microsoft - MSX (fMSX)" MSX.ROM required -
bios_check > "$TMP/out" 2>&1
check "another core on those games: its own list" test "$(cut -f 1,2 "$TMP/rows")" = "missing${BC_TAB}MSX.ROM"
end

begin bios_check_gpsp_has_a_bios_of_its_own
bios_load "$TMP/sd"
# Its .info requires gba_bios.bin, but without the file the core starts the
# games on its built-in BIOS ("using built-in BIOS")
bios_console "$TMP/sd" GBA GBA gpsp GBA game.gba
bios_console "$TMP/sd" "RApp/gpsp_hacks" "GBA hacks" gpsp GBAHACKS game.gba
bios_info "$TMP/sd" gpsp "Nintendo - Game Boy Advance (gpSP)" gba_bios.bin required -
bios_check > "$TMP/out" 2>&1
check "not missing: some games need it" test "$(cut -f 1,2,3 "$TMP/rows")" = "wanted${BC_TAB}gba_bios.bin${BC_TAB}may be needed"
check "on any folder of games" bios_note_has gba_bios.bin "GBA (gpSP), GBA hacks (gpSP)"
check "and says why" bios_note_has gba_bios.bin '\n\nGames start without it, some need it.\n\nCopy it to'
: > "$TMP/sd/BIOS/gba_bios.bin"
bios_check > "$TMP/out" 2>&1
check "copied: nothing to say" test "$(cut -f 1 "$TMP/rows")" = ok
end

begin bios_check_names_the_core_and_the_consoles_briefly
bios_load "$TMP/sd"
# A core whose name ends in a bracket that is not its short name
bios_console "$TMP/sd" BK BK bk BK game.bin
bios_info "$TMP/sd" bk "Elektronika - BK-0010/BK-0011(M)" bk/MONIT10.ROM optional -
bios_check > "$TMP/out" 2>&1
check "the whole name" test "$(cut -f 2 "$TMP/rows")" = "BK (Elektronika - BK-0010/BK-0011(M))"
rm -rf "$TMP/sd/Emu/BK"
# Four consoles on one core, lacking the same optional file
for _c in "GG:Game Gear" "MD:Genesis" "MS:Sega MS" "THIRTYTWOX:Sega 32X"; do
    bios_console "$TMP/sd" "${_c%%:*}" "${_c#*:}" picodrive "${_c%%:*}" game.zip
done
bios_info "$TMP/sd" picodrive "Sega - MS/MD/CD/32X (PicoDrive)" bios_CD_U.bin optional -
bios_check > "$TMP/out" 2>&1
check "one row: the first console and how many more" test "$(cut -f 2,3 "$TMP/rows")" = "Game Gear +3 (PicoDrive)${BC_TAB}1 optional"
check "all of them in its note" bios_note_has "Game Gear +3 (PicoDrive)" "Game Gear, Genesis, Sega MS, Sega 32X: optional"
end

begin bios_check_writes_a_report_on_the_card
bios_load "$TMP/sd"
bios_console "$TMP/sd" INTELLIVISION IntelliVis freeintv INTELLIVISION game.bin
bios_info "$TMP/sd" freeintv "Mattel - Intellivision (FreeIntv)" exec.bin required -
bios_console "$TMP/sd" GB GB gambatte GB game.gb
bios_info "$TMP/sd" gambatte "Nintendo - Game Boy / Color (Gambatte)" gb_bios.bin optional - gbc_bios.bin optional -
: > "$TMP/sd/BIOS/gbc_bios.bin"
bios_console "$TMP/sd" X68000 X68000 px68k X68000 game.zip
bios_info "$TMP/sd" px68k "Sharp - X68000 (PX68k)" keropi/iplrom.dat required -
bios_console "$TMP/sd" SEGACD "Sega CD" picodrive SEGACD game.chd
bios_info "$TMP/sd" picodrive "Sega - MS/MD/CD/32X (PicoDrive)" bios_CD_E.bin optional - bios_CD_U.bin optional - bios_CD_J.bin optional -
bios_console "$TMP/sd" NEOGEO NeoGeo fbalpha2012_neogeo NEOGEO mslug.zip
bios_console "$TMP/sd" NDS NDS drastic NDS game.zip
printf '%s\n' '#!/bin/sh' 'cd "$progdir"' './drastic "$1"' > "$TMP/sd/Emu/NDS/launch.sh"
bios_console "$TMP/sd" SATURN Saturn yabadabadoo SATURN game.chd
bios_console "$TMP/sd" LYNX Lynx handy LYNX
bios_console "$TMP/sd" WS WonderSwan mednafen_wswan WS
bios_check > "$TMP/out" 2>&1
_report=$TMP/sd/BIOS/bios_check.txt
check "a report in the BIOS folder" test -s "$_report"
check "a console, then its files" line_follows "$_report" "IntelliVis (FreeIntv)" "missing    exec.bin"
check "a file that is there is listed too" has_line "$_report" "  ok         gbc_bios.bin"
check "and an optional one" has_line "$_report" "  optional   gb_bios.bin"
check "a file in a folder of BIOS: its path" has_line "$_report" "  missing    keropi/iplrom.dat"
check "a rule not met: its files" has_line "$_report" "  missing    one of: bios_CD_U.bin, bios_CD_E.bin, bios_CD_J.bin"
check "another folder that will do" has_line "$_report" "  missing    neogeo.zip (BIOS or Roms/NEOGEO)"
check "an emulator of its own is not checked" has_line "$_report" "  NDS: its own emulator, not a RetroArch core"
check "nor a core without a list" has_line "$_report" "  Saturn (yabadabadoo): the core has no list of BIOS files"
check "nor the consoles without games, on one line" has_line "$_report" "  No games: Lynx, WonderSwan"
check "the sum is printed, alone" test "$(cat "$TMP/out")" = "4 missing, 1 optional, 2 consoles not checked"
check "and in the report" has_line "$_report" "4 missing, 1 optional, 2 consoles not checked"
end

begin bios_check_sums_up_what_it_found
bios_load "$TMP/sd"
bios_console "$TMP/sd" INTELLIVISION IntelliVis freeintv INTELLIVISION game.bin
bios_info "$TMP/sd" freeintv "Mattel - Intellivision (FreeIntv)" exec.bin required -
bios_console "$TMP/sd" GB GB gambatte GB game.gb
bios_info "$TMP/sd" gambatte "Nintendo - Game Boy / Color (Gambatte)" gb_bios.bin optional 00000000000000000000000000000000 gbc_bios.bin optional -
printf 'x' > "$TMP/sd/BIOS/gb_bios.bin"
bios_console "$TMP/sd" GBC GBC gambatte GBC game.gb
bios_console "$TMP/sd" PSX PSX pcsx_rearmed PS game.chd
bios_info "$TMP/sd" pcsx_rearmed "Sony - PlayStation (PCSX ReARMed)" scph5500.bin optional -
bios_check > "$TMP/out" 2>&1
check "one of each: an optional file two consoles lack is one" test "$(cat "$TMP/out")" = "1 missing, 1 different copy, 1 may be needed, 1 optional"
check "a different copy in the report" has_line "$TMP/sd/BIOS/bios_check.txt" "  different  gb_bios.bin"
check "a file some games need" has_line "$TMP/sd/BIOS/bios_check.txt" "  may need   one of: PSXONPSP660.bin, scph101.bin, scph7001.bin, scph5501.bin, scph1001.bin, scph5500.bin, scph5502.bin"
printf 'y' > "$TMP/sd/BIOS/exec.bin"
bios_info "$TMP/sd" freeintv "Mattel - Intellivision (FreeIntv)" exec.bin required 00000000000000000000000000000000
bios_check > "$TMP/out" 2>&1
check "two of a kind" test "$(cat "$TMP/out")" = "2 different copies, 1 may be needed, 1 optional"
end

begin bios_check_on_a_card_without_consoles
bios_load "$TMP/sd"
mkdir -p "$TMP/sd"
echo "an old run" > "$TMP/rows"
bios_check > "$TMP/out" 2>&1
_rc=$?
check "it ends well" test "$_rc" -eq 0
check "the rows of the run before are replaced" test "$(cut -f 1 "$TMP/rows")" = ok
check "and it says so" test "$(cat "$TMP/out")" = "No BIOS file is missing"
check "nothing is left in /tmp" test -z "$(ls -d /tmp/bios_check.[0-9]* 2> /dev/null)"
end

begin bios_check_reads_its_lists_with_the_consoles_awk
# BusyBox 1.20.2's awk (the firmware's) takes -F '\t' as the letter "t", not
# as a tab: the findings were split at every t ("op", "ional"), none was
# counted and the check said "No BIOS file is missing" on any card.
found=$(grep -nE "[-]F *['\"]?\\\\t" "$BIOS_CHECK" | grep -vE '^[0-9]+:[[:space:]]*#' | cut -d : -f 1 | tr '\n' ' ')
check "awk is given the tab as an escape in line: ${found:-none}" test -z "$found"
# The form used instead, as the console's awk runs it
check "a tab itself splits at the tab only" test "$(printf 'optional\tnes.pal\n' | awk -F "$BC_TAB" '{ print $1 "+" $2 }')" = "optional+nes.pal"
end

begin bios_check_shortcuts_of_the_packages_are_not_games
# What packages put in the rom folders: Onion's shortcuts and commands (~),
# .miyoocmd rows and the scraper's .notfound markers. A card with the
# packages and no game showed rows for ScummVM and TI-83 and "Not checked:
# Ports...", never "No BIOS file is missing".
bios_load "$TMP/sd"
bios_console "$TMP/sd" INTELLIVISION IntelliVis freeintv INTELLIVISION
bios_info "$TMP/sd" freeintv "Mattel - Intellivision (FreeIntv)" exec.bin required -
printf '{\n"label":"IntelliVis",\n"launch":"launch.sh",\n"rompath":"../../Roms/INTELLIVISION",\n"extlist":"bin|8xp|png|miyoocmd|notfound"\n}\n' > "$TMP/sd/Emu/INTELLIVISION/config.json"
: > "$TMP/sd/Roms/INTELLIVISION/~Import games.miyoocmd"
: > "$TMP/sd/Roms/INTELLIVISION/~Run TI-83.8xp"
: > "$TMP/sd/Roms/INTELLIVISION/~Run PICO-8 with Splore.png"
: > "$TMP/sd/Roms/INTELLIVISION/Import ports.miyoocmd"
: > "$TMP/sd/Roms/INTELLIVISION/game.bin.notfound"
bios_check > "$TMP/out" 2>&1
check "nothing asked for" test "$(cut -f 1 "$TMP/rows" 2> /dev/null)" = ok
check "and it says that nothing is missing" test "$(cat "$TMP/out")" = "No BIOS file is missing"
: > "$TMP/sd/Roms/INTELLIVISION/game.bin"
bios_check > "$TMP/out" 2>&1
check "a game next to them still counts" test -n "$(bios_row exec.bin)"
end

begin bios_check_leaves_out_a_hidden_console
# Hidden in Manage consoles ("hide" in its config.json), as All games does
bios_load "$TMP/sd"
bios_console "$TMP/sd" INTELLIVISION IntelliVis freeintv INTELLIVISION game.bin
bios_info "$TMP/sd" freeintv "Mattel - Intellivision (FreeIntv)" exec.bin required -
printf '{\n"label":"IntelliVis",\n"launch":"launch.sh",\n"rompath":"../../Roms/INTELLIVISION",\n"extlist":"bin",\n"hide": 1\n}\n' > "$TMP/sd/Emu/INTELLIVISION/config.json"
bios_check > "$TMP/out" 2>&1
check "no row for its files" test -z "$(bios_row exec.bin)"
check "nothing is missing" test "$(cut -f 1 "$TMP/rows" 2> /dev/null)" = ok
sed -i 's/"hide": 1/"hide": 0/' "$TMP/sd/Emu/INTELLIVISION/config.json"
bios_check > "$TMP/out" 2>&1
check "shown again, it is checked" test -n "$(bios_row exec.bin)"
end

begin bios_check_report_kept_when_it_cannot_be_written_whole
# The report goes through a .tmp file: one cut short (a full card, the power
# going) does not take the place of the last whole one.
bios_load "$TMP/sd"
mkdir -p "$TMP/sd/BIOS"
echo "the last report" > "$TMP/sd/BIOS/bios_check.txt"
write_report() {
    echo "half a report"
    return 1
}
bios_check > "$TMP/out" 2>&1
check "the last whole report is kept" test "$(cat "$TMP/sd/BIOS/bios_check.txt")" = "the last report"
check "no .tmp is left" test ! -e "$TMP/sd/BIOS/bios_check.txt.tmp"
check "the rows are still written" test "$(cut -f 1 "$TMP/rows" 2> /dev/null)" = ok
bios_load "$TMP/sd"
bios_check > "$TMP/out" 2>&1
check "written whole, it is replaced" grep -q "^BIOS check" "$TMP/sd/BIOS/bios_check.txt"
end

begin bios_check_rules_are_about_packaged_consoles
bios_load "$TMP/sd"
# Rom folder and core of every console in the packages
for _cfg in "$ROOT"/static/packages/Emu/*/Emu/*/config.json "$ROOT"/static/packages/RApp/*/RApp/*/config.json; do
    [ -f "$_cfg" ] || continue
    _roms=$(console_config "$_cfg" | sed -n 2p)
    _core=$(launcher_core "${_cfg%/*}/launch.sh" "${_cfg%/*}")
    echo "${_roms##*/} ${_core%_libretro}"
done > "$TMP/packaged"
if [ -s "$TMP/packaged" ]; then
    console_rules > "$TMP/rules"
    check "there are rules" test -s "$TMP/rules"
    _bad=$(awk 'NR == FNR { any[$1] = 1; core[$2] = 1; pair[$1 " " $2] = 1; next }
        $1 == "*" ? !($2 in core) : ($2 == "*" ? !($1 in any) : !(($1 " " $2) in pair)) { print $1 " " $2 }' "$TMP/packaged" "$TMP/rules")
    check "each names a rom folder, and a core, of a packaged console ($_bad)" test -z "$_bad"
    _bad=$(awk '$3 != "need" && $3 != "want" && $3 != "free" || NF < 4 || NF > 5 || (NF == 5 && $5 != "roms") { print }' "$TMP/rules")
    check "and is well formed ($_bad)" test -z "$_bad"
    # "free" is for a file the core's .info requires
    _bad=$(awk '$3 == "free" { print $2 " " $4 }' "$TMP/rules" | while read -r _core _files; do
        core_firmware "$ROOT/static/build/RetroArch/.retroarch/cores/${_core}_libretro.info" > "$TMP/firmware"
        for _file in $(echo "$_files" | tr '|' ' '); do
            BR_FILE=$_file awk -F "$BC_TAB" '$1 == ENVIRON["BR_FILE"] && $2 == 1 { found = 1 } END { exit !found }' "$TMP/firmware" || echo "$_core:$_file"
        done
    done)
    check "a freed file is one its core requires ($_bad)" test -z "$_bad"
else
    skip "$current: no packages in this tree"
fi
end

echo ""
# Wi-Fi turned on in the menu (deciding it is tested in
# test_wifi_menu_watch.c): the first reading is taken at keymon's start, not
# on the first 15 s tick, and no second network script is started
begin wifi_menu_watch_in_keymon
KM="$ROOT/src/keymon/keymon.c"
check "first reading before the main loop (Wi-Fi on before the first tick was missed)" sh -c "awk '/^    if \\(IS_MIYOO_PLUS_OR_FLIP\\(\\)\\)\$/{p=NR} /^        wifi_menu_check\\(\\);\$/{if (p == NR-1) c=NR} /^    while \\(1\\) \\{\$/{if (c && !w) w=NR} END{exit !(c && w && c < w)}' '$KM'"
check "no second update_networking.sh" sh -c "grep -B12 'run_script_detached(NETWORK_SCRIPT, \"check\");' '$KM' | grep -q 'wifiWatch_scriptRunning(\"/proc\", \"update_networking.sh\")'"
check "a running one is waited for, the check tried again" sh -c "grep -A4 'wifiWatch_scriptRunning(\"/proc\", \"update_networking.sh\")' '$KM' | grep -q 'watch.wifi = 0;'"
check "system.json read through wifiWatch_read (mtime and size)" grep -q 'wifiWatch_read(&file, "/mnt/SDCARD/system.json")' "$KM"
check "the state read again before deciding (still the app's just left: the services stayed off)" sh -c "grep -A1 '^    if (wifiWatch_pending(&watch, wifi))\$' '$KM' | grep -q '^        system_state_update();\$'"
check "looked at after a key, not only on the 15 s tick" sh -c "grep -A1 'if (wifiSoon_waitMs(&wifi_soon, (uint32_t)getMilliseconds()) == 0)' '$KM' | grep -q 'wifi_menu_check();' && grep -q 'wifiSoon_key(&wifi_soon, (uint32_t)getMilliseconds());' '$KM' && grep -q 'poll_timeout_ms = wifi_wait;' '$KM'"
check "started once wlan0 has an address (time sync, update check)" grep -q 'wifiWatch_hasAddress("wlan0")' "$KM"
# The badges and switches of the RedOnion programs took the color from the
# selected row's picture: see-through in the Look editor's Outline, Side
# line and Underline, they stayed red with any accent
begin badges_take_the_accent_itself
UN="$ROOT/src/common/theme/render/unified.h"
check "with Silky RedOnion, the accent saved" sh -c "sed -n '/^static inline SDL_Color ui_accent(void)/,/^}/p' '$UN' | grep -A2 'if (accent_themeActive_now()) {' | grep -q 'accent_rgb_now(ACCENT_MAIN)'"
end

# Leaving the Custom color page with pictures to make: about 10 s of
# accent_color.sh, Tweaks seemed frozen. "Making the color..." is shown
# first (when it is shown: test_accent_custom.c)
begin custom_accent_notice_before_making
AC="$ROOT/src/tweaks/actions.h"
check "the notice before accent_color.sh" sh -c "grep -A3 '^    accent_pending = false;\$' '$AC' | grep -A1 '^    accent_customNotice();\$' | grep -q 'system(\"sh /mnt/SDCARD/.tmp_update/script/accent_color.sh\");'"
check "drawn and shown on the screen" sh -c "grep -A18 '^static void accent_customNotice(void)' '$AC' | grep -q 'theme_renderDialogBusy(screen, index == ACCENT_CUSTOM_INDEX ? \"Custom color\" : \"Accent color\", ACCENT_CUSTOM_BUSY);' && grep -A20 '^static void accent_customNotice(void)' '$AC' | grep -q 'SDL_Flip(video);'"
check "the words" grep -q '#define ACCENT_CUSTOM_BUSY "Making the color..."' "$AC"
check "Custom from the list: its first colour saved (red was applied, the notice shown for nothing)" sh -c "grep -A20 '^void action_setAccentColor' '$AC' | grep -A6 'if (ACCENT_ORDER\[pos\] == ACCENT_CUSTOM_INDEX) {' | grep -q 'config_setString(\"display/accentCustom\", buf);'"
end

# ---- .github/get_themes.sh: a bundled theme's picture put right in its zip ----
# (PAC-MIYOO's "READY!" was cut in the theme's own grid tile, seen in Apps
# since they are a grid)

begin bundled_theme_picture_fixed_in_its_zip
if command -v 7z > /dev/null; then
    eval "$(extract_fn "$ROOT/.github/get_themes.sh" fix_theme)"
    FX="$TMP/fixes"
    mkdir -p "$TMP/src/Maze by A B/skin" "$FX/Maze/skin"
    printf 'cut' > "$TMP/src/Maze by A B/skin/tile.png"
    printf 'other' > "$TMP/src/Maze by A B/skin/other.png"
    printf '{}' > "$TMP/src/Maze by A B/config.json"
    printf 'whole' > "$FX/Maze/skin/tile.png"
    (cd "$TMP/src" && 7z a -tzip "$TMP/first.zip" . > /dev/null)
    echo "$(printf 'cut' | md5sum | cut -d' ' -f1) skin/tile.png" > "$FX/Maze/replaces.md5"
    in_zip() { 7z x -so "$1" "Maze by A B/$2" 2> /dev/null; }
    cp "$TMP/first.zip" "$TMP/one.zip"
    fix_theme "$TMP/one.zip" "Maze by A B" "$FX" > /dev/null
    check "the picture is the fixed one" test "$(in_zip "$TMP/one.zip" skin/tile.png)" = whole
    check "the others as they were" test "$(in_zip "$TMP/one.zip" skin/other.png)$(in_zip "$TMP/one.zip" config.json)" = "other{}"
    check "nothing added or lost" test "$(7z l -slt "$TMP/one.zip" | grep -c '^Path = Maze')" = "$(7z l -slt "$TMP/first.zip" | grep -c '^Path = Maze')"
    # another release, another checkout: other times, mode and time zone
    cp "$TMP/first.zip" "$TMP/two.zip"
    touch -d "2020-01-02 03:04:05" "$FX/Maze/skin/tile.png"
    chmod 600 "$FX/Maze/skin/tile.png"
    (export TZ=Asia/Tokyo; umask 077; fix_theme "$TMP/two.zip" "Maze by A B" "$FX" > /dev/null)
    check "the same zip at every release (Themes compares its md5)" cmp -s "$TMP/one.zip" "$TMP/two.zip"
    # the theme's author has changed the picture since
    printf 'redrawn' > "$TMP/src/Maze by A B/skin/tile.png"
    (cd "$TMP/src" && 7z a -tzip "$TMP/new.zip" . > /dev/null)
    cp "$TMP/new.zip" "$TMP/three.zip"
    fix_theme "$TMP/three.zip" "Maze by A B" "$FX" > /dev/null
    check "a picture the theme has changed is left alone" cmp -s "$TMP/new.zip" "$TMP/three.zip"
    cp "$TMP/first.zip" "$TMP/four.zip"
    fix_theme "$TMP/four.zip" "Other by C" "$FX" > /dev/null
    check "a theme with nothing to fix is left alone" cmp -s "$TMP/first.zip" "$TMP/four.zip"
    unset FX
else
    skip "bundled theme fixes (no 7z)"
fi
check "called on the copy in dist, not on the cached download" sh -c "grep -A1 '^        cp \"\$zipfile\" ../dist/Themes\$' '$ROOT/.github/get_themes.sh' | grep -q '^        fix_theme \"\$(cd ../dist/Themes && pwd)/\$zipfile\" \"\$element\" \"\$fixes_dir\"\$'"
for list in "$ROOT"/.github/theme-fixes/*/replaces.md5; do
    while read -r sum file; do
        check "$file: a fixed picture for it" test -s "$(dirname "$list")/$file"
        check "$file: not the one it replaces" test "$(md5sum < "$(dirname "$list")/$file" | cut -d' ' -f1)" != "$sum"
    done < "$list"
done
end

echo "========================================"
echo "  Tests: $tests | Assertions: $asserts | Failures: $fails | Skipped blocks: $skipped"
# A skipped block is not a pass: with TESTS_NO_SKIP=1 (CI, where every tool
# is installed) it fails the run; elsewhere it is shown here.
if [ $fails -eq 0 ] && { [ $skipped -eq 0 ] || [ -z "$TESTS_NO_SKIP" ]; }; then
    if [ $skipped -eq 0 ]; then
        echo "  Result: PASSED"
    else
        echo "  Result: PASSED, $skipped blocks SKIPPED (see [SKIP] above)"
    fi
else
    echo "  Result: FAILED"
fi
echo "========================================"
[ $fails -eq 0 ] && { [ $skipped -eq 0 ] || [ -z "$TESTS_NO_SKIP" ]; }
