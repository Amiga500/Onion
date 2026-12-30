#!/bin/sh
# Backup: the saves and the settings in one zip in Backups/ on the SD card,
# and back from one of those zips.
#
# A backup holds the save folders of every profile (Saves, without the
# GameSwitcher screenshots and the saved clock), RedOnion's settings
# (.tmp_update/config and system.json), RetroArch's main settings, DraStic's
# saves and settings, the Favorites and Recents lists, the saves the ports,
# PCSX and Fake-08 keep in their own folders, the names given to games in
# MainUI and the settings of a few apps. Games, BIOS files, themes and apps
# are not in it. All of it or only some groups (GROUPS_ALL), in the backup
# and in the restore. A restore writes those files back over the current
# ones; files that are not in the backup are left as they are, except the
# other half of a Tweaks option (.name / .name_). It first backs up the
# current ones, so a restore can be undone.
#
# BACKUP_SD and BACKUP_7Z are for the host tests (test/test_scripts.sh).

SD=${BACKUP_SD:-/mnt/SDCARD}
sysdir=$SD/.tmp_update
BACKUP_DIR=$SD/Backups
# There while a restore is writing: the copy made before it.
RESTORING=$BACKUP_DIR/.restoring
PREFIX=RedOnion_backup_
Z7=${BACKUP_7Z:-7z}
LOG=/tmp/backup_app.log
# Tells keymon to read the settings again (keymon.c, at its next key press).
SETTINGS_CHANGED=${BACKUP_SETTINGS_CHANGED:-/tmp/settings_changed}
# Never in a backup, nor written back: the GameSwitcher screenshots (big,
# made again while playing) and the clock saved for devices without an RTC
# (an old time written back would set the clock back at the next boot).
EXCLUDE_ROMSCREENS='-xr!romScreens'
EXCLUDE_CLOCK='-xr!currentTime.txt'
# Syncthing's keys and database (.tmp_update/config/syncthing), left out
# of a backup and not written back from one: a copy put back would give
# another device the same identity, or roll the database back under a
# running Syncthing. The folders it syncs are backed up as usual.
EXCLUDE_SYNCTHING='-x!.tmp_update/config/syncthing'
# Files of the installed version that live among the settings: an old backup
# put the old ones back over an update's. In no backup from now on, and not
# written back from the ones that have them.
EXCLUDE_VERSION='-x!.tmp_update/config/configs.pak -x!.tmp_update/config/netplay_cores.conf -x!.tmp_update/config/hotspot_wpa_supplicant.conf'
# The covers of the Ebook Reader and of the PDF Reader, about 64 KB each:
# made again from the books. Where one was reading and the bookmarks are kept.
EXCLUDE_COVERS='-x!Saves/CurrentProfile/states/EbookReader/covers -x!Saves/MainProfile/states/EbookReader/covers -x!Saves/GuestProfile/states/EbookReader/covers -x!Saves/CurrentProfile/states/PdfReader/covers -x!Saves/MainProfile/states/PdfReader/covers -x!Saves/GuestProfile/states/PdfReader/covers'
MAX_LISTED=30
TAB=$(printf '\t')
NEWLINE='
'
DROP_CACHES=${BACKUP_DROP_CACHES:-/proc/sys/vm/drop_caches}

# What a backup can hold, in groups, one letter each:
#   g  game saves       s  save states        c  settings
#   l  favorites, recents, game names, play time and battery history
#   p  the other profiles: Guest Mode's (or, with it on, the main one) and
#      Kids Mode's; their save states only together with "s"
GROUPS_ALL=gsclp
BACKUP_GROUPS=$GROUPS_ALL
RESTORE_GROUPS=$GROUPS_ALL
# In every backup: whether Guest Mode was on (the profile that would tell it
# can be left out) and the groups. Never written back.
INFO=Saves/.backup_info
EXCLUDE_INFO="-x!$INFO"

has_group() { # letter, groups
    case "$2" in *"$1"*) return 0 ;; esac
    return 1
}

# Is it a file a port saves, and not its game's data or program? Each port
# writes in its own folder (launch_standalone.sh: HOME is there), under names
# of its own: hidden folders, "save" in the name, the usual endings.
is_port_save() { # path from the SD card
    case "$1" in
        Roms/PORTS/Games/*/*) ;;
        *) return 1 ;;
    esac
    _ps=${1#Roms/PORTS/Games/}
    _ps=${_ps#*/}
    case "/$_ps" in
        */._* | */.DS_Store | */.Trash* | *.[sS][hH] | *.[sS][oO] | *.[sS][oO].* | *.[pP][yY] | \
            *.[pP][yY][cCoO] | *.[lL][uU][aA] | *.[eE][xX][eE] | *.[pP][oO][rR][tT]) return 1 ;;
        */.* | *[sS][aA][vV][eE]*) return 0 ;;
        *.[sS][aA][vV] | *.[sS][vV] | *.[sS][vV][eE] | *.[dD][sS][gG] | *.[eE][sS][vV] | *.[eE][cC][sS] | \
            *.[vV][vV][vV] | *.[eE][eE][pP] | *.[mM][cC][rR] | *.[hH][iI] | *.[sS][rR][mM]) return 0 ;;
        *.[cC][fF][gG] | *.[iI][nN][iI] | */[pP]rofile*.dat | */hiscores*.xml | */config.xml) return 0 ;;
    esac
    return 1
}

# The group of a path: an item of a backup, or a file in one.
path_group() {
    case "$1" in
        Saves/CurrentProfile/[sS][aA][vV][eE][sS] | Saves/CurrentProfile/[sS][aA][vV][eE][sS]/*) echo g ;;
        Saves/CurrentProfile/[sS][tT][aA][tT][eE][sS] | Saves/CurrentProfile/[sS][tT][aA][tT][eE][sS]/*) echo s ;;
        Saves/CurrentProfile/[lL][iI][sS][tT][sS] | Saves/CurrentProfile/[lL][iI][sS][tT][sS]/*) echo l ;;
        Saves/CurrentProfile/play_activity | Saves/CurrentProfile/play_activity/*) echo l ;;
        Saves/CurrentProfile/*) echo c ;;
        # Battery Monitor's history
        Saves/Common | Saves/Common/*) echo l ;;
        Saves/*) echo p ;;
        Emu/NDS/backup | Emu/NDS/backup/*) echo g ;;
        Emu/NDS/savestates | Emu/NDS/savestates/*) echo s ;;
        Roms/PORTS/Games | Roms/PORTS/Games/*) echo g ;;
        Roms/PICO/cdata | Roms/PICO/cdata/*) echo g ;;
        Roms/*) echo l ;;
        RApp/PCSX-ReARMed/.pcsx/memcards | RApp/PCSX-ReARMed/.pcsx/memcards/*) echo g ;;
        RApp/PCSX-ReARMed/.pcsx/sstates | RApp/PCSX-ReARMed/.pcsx/sstates/*) echo s ;;
        RApp/PICO/cdata | RApp/PICO/cdata/*) echo g ;;
        *) echo c ;;
    esac
}

# What a backup holds, relative to the SD card, one per line, for the groups
# asked (all of them without). Missing ones are left out.
backup_items() { # groups
    _bi=${1:-$GROUPS_ALL}
    (
        cd "$SD" || exit 1
        for item in Saves/CurrentProfile/* Saves/CurrentProfile/.[!.]* Saves/* Saves/.[!.]* \
            .tmp_update/config system.json RetroArch/.retroarch/retroarch.cfg \
            Emu/NDS/backup Emu/NDS/savestates Emu/NDS/config/drastic.cfg \
            Emu/NDS/resources/settings.json Roms/*.json \
            Roms/*/.romoverrides.json Roms/PORTS/Shortcuts/.romoverrides.json \
            RApp/PCSX-ReARMed/.pcsx/memcards RApp/PCSX-ReARMed/.pcsx/sstates \
            RApp/PCSX-ReARMed/.pcsx/cfg RApp/PCSX-ReARMed/.pcsx/pcsx.cfg Roms/PICO/cdata RApp/PICO/cdata \
            App/RedAmp/data/settings.ini App/RedAmp/data/playlist.m3u App/RedAmp/data/playlists \
            App/MiniCinema/data/player-settings.conf App/MiniCinema/data/playlist.txt \
            App/MiniCinema/resume App/Gmu/.config/gmu/gmu.conf; do
            [ -e "$item" ] || continue
            case "$item" in
                Saves/CurrentProfile | "$INFO" | */romScreens) continue ;;
            esac
            has_group "$(path_group "$item")" "$_bi" && echo "$item"
        done
        # A port's saves are small: over 4 MB it is the game's data
        if has_group g "$_bi" && [ -d Roms/PORTS/Games ]; then
            find Roms/PORTS/Games -type f -size -8193 2> /dev/null | while IFS= read -r item; do
                is_port_save "$item" && echo "$item"
            done
        fi
    )
}

# The save states of the other profiles, left out without "s"; also those
# Guest Mode and Kids Mode have put aside. With wildcards: 7z's in the
# excludes (the shell must not expand them there), the shell's in items_kb.
OTHER_STATES="Saves/GuestProfile/states Saves/MainProfile/states Saves/GuestProfile-unused-*/states Saves/KidsProfile/*/states* Saves/KidsMode/profile-parked-states"

# Can a path stored in a backup be written back? Only what backup_items
# puts in a backup (and the folders above it), never ".." or an absolute path.
allowed_path() {
    case "$1" in
        /* | "") return 1 ;;
    esac
    case "/$1/" in
        */../* | */./*) return 1 ;;
        # 7z would take these for any name, and FAT has none with them
        *[*?]*) return 1 ;;
        # FAT does not tell Saves/currentprofile from the real folder, the
        # groups do
        /Saves/CurrentProfile/*) ;;
        /[sS][aA][vV][eE][sS]/[cC][uU][rR][rR][eE][nN][tT][pP][rR][oO][fF][iI][lL][eE]/*) return 1 ;;
    esac
    is_port_save "$1" && return 0
    case "$1" in
        Roms/*/.romoverrides.json)
            case "${1#Roms/}" in
                PORTS/Shortcuts/.romoverrides.json) return 0 ;;
                */*/*) return 1 ;;
            esac
            return 0
            ;;
        RApp/PCSX-ReARMed/.pcsx/memcards | RApp/PCSX-ReARMed/.pcsx/memcards/* | \
            RApp/PCSX-ReARMed/.pcsx/sstates | RApp/PCSX-ReARMed/.pcsx/sstates/* | \
            RApp/PCSX-ReARMed/.pcsx/cfg | RApp/PCSX-ReARMed/.pcsx/cfg/* | \
            RApp/PCSX-ReARMed/.pcsx/pcsx.cfg | Roms/PICO/cdata | Roms/PICO/cdata/* | \
            RApp/PICO/cdata | RApp/PICO/cdata/*) return 0 ;;
        App/RedAmp/data/settings.ini | App/RedAmp/data/playlist.m3u | \
            App/RedAmp/data/playlists | App/RedAmp/data/playlists/* | \
            App/MiniCinema/data/player-settings.conf | App/MiniCinema/data/playlist.txt | \
            App/MiniCinema/resume | App/MiniCinema/resume/* | App/Gmu/.config/gmu/gmu.conf) return 0 ;;
        Roms/*/*) return 1 ;;
        Saves | Saves/* | .tmp_update | .tmp_update/config | .tmp_update/config/*) return 0 ;;
        system.json | RetroArch | RetroArch/.retroarch | RetroArch/.retroarch/retroarch.cfg) return 0 ;;
        Emu | Emu/NDS | Emu/NDS/backup | Emu/NDS/backup/* | Emu/NDS/savestates | Emu/NDS/savestates/*) return 0 ;;
        Emu/NDS/config | Emu/NDS/config/drastic.cfg | Emu/NDS/resources | Emu/NDS/resources/settings.json) return 0 ;;
        Roms | Roms/*.json) return 0 ;;
    esac
    return 1
}

# The paths stored in a backup, one per line.
archive_paths() {
    "$Z7" l -slt -ba "$1" 2> /dev/null | sed -n 's/^Path = //p'
}

# Is the backup whole and made of paths it may write? Prints why not (with
# "\n" kept as written, for the screens).
check_archive() {
    if ! "$Z7" t "$1" > /dev/null 2>&1; then
        printf '%s\n' "The backup file is damaged."
        return 1
    fi
    paths=$(archive_paths "$1")
    if [ -z "$paths" ]; then
        printf '%s\n' "The backup file is empty."
        return 1
    fi
    while IFS= read -r p; do
        if ! allowed_path "$p"; then
            printf '%s\n' "The backup holds a file it may not\nwrite back: $p"
            return 1
        fi
    done << EOF
$paths
EOF
    return 0
}

# Guest Mode swaps profiles: while it is on, the main profile is in
# Saves/MainProfile. A backup goes back only with Guest Mode as it was then,
# so that each profile's saves go back to the same profile.
guest_mode_on() {
    [ -d "$SD/Saves/MainProfile" ]
}

archive_info() { # archive
    "$Z7" x -so "$1" "$INFO" 2> /dev/null
}

archive_guest_mode_on() {
    case "$(archive_info "$1")" in
        *guest=1*) return 0 ;;
        *guest=0*) return 1 ;;
    esac
    # Made before 4.6.2, always with every profile
    archive_paths "$1" | grep -q -e "^Saves/MainProfile$" -e "^Saves/MainProfile/"
}

# The groups a backup holds something of, in the order of GROUPS_ALL.
archive_groups() { # archive
    _ag=""
    while IFS= read -r p; do
        case "$p" in
            "" | "$INFO" | Saves | Saves/CurrentProfile | .tmp_update | RetroArch | RetroArch/.retroarch | \
                Emu | Emu/NDS | Emu/NDS/config | Emu/NDS/resources | Roms) continue ;;
        esac
        _g=$(path_group "$p")
        has_group "$_g" "$_ag" || _ag="$_ag$_g"
        [ ${#_ag} -eq ${#GROUPS_ALL} ] && break
    done << EOF
$(archive_top "$1")
EOF
    for _g in g s c l p; do
        has_group "$_g" "$_ag" && printf '%s' "$_g"
    done
}

# The groups a backup was made of, and any other it holds something of. All
# of them when it does not say (made before 4.6.2, or by hand): save states
# can be in the saves' folders too, which archive_groups does not tell.
archive_made_of() { # archive
    _am=$(archive_info "$1" | sed -n 's/^groups=//p' | head -n 1)
    [ -n "$_am" ] || _am=$GROUPS_ALL
    _am=$_am$(archive_groups "$1")
    for _g in g s c l p; do
        has_group "$_g" "$_am" && printf '%s' "$_g"
    done
}

# The items of a backup (as backup_items gives them), once each: a file deep
# in Saves/CurrentProfile/saves counts as that folder.
archive_top() { # archive
    archive_paths "$1" | awk -F/ '
        $1 == "Saves" && $2 == "CurrentProfile" && NF > 3 { $0 = $1 "/" $2 "/" $3 }
        $1 == "Saves" && $2 != "CurrentProfile" && NF > 2 { $0 = $1 "/" $2 }
        $1 == ".tmp_update" && NF > 2 { $0 = $1 "/" $2 }
        $1 == "Emu" && ($3 == "backup" || $3 == "savestates") { $0 = $1 "/" $2 "/" $3 }
        $1 == "Roms" && $2 == "PORTS" && $3 == "Games" { $0 = "Roms/PORTS/Games" }
        $1 == "RApp" && $3 == ".pcsx" && NF > 4 { $0 = $1 "/" $2 "/" $3 "/" $4 }
        ($1 == "RApp" || $1 == "Roms") && $2 == "PICO" && $3 == "cdata" { $0 = $1 "/" $2 "/" $3 }
        $1 == "App" && $3 == "resume" { $0 = $1 "/" $2 "/" $3 }
        $1 == "App" && $4 == "playlists" { $0 = $1 "/" $2 "/" $3 "/" $4 }
        !seen[$0]++'
}

# What a restore of some groups takes from a backup, one per line.
restore_items() { # archive, groups
    archive_top "$1" | while IFS= read -r p; do
        case "$p" in
            "$INFO" | Saves | Saves/CurrentProfile | .tmp_update | RetroArch | RetroArch/.retroarch | \
                Emu | Emu/NDS | Emu/NDS/config | Emu/NDS/resources | Roms) continue ;;
        esac
        has_group "$(path_group "$p")" "$2" && echo "$p"
    done
}

# The data of a program not on this card: not written back, or half an app
# would be left there (Package Manager takes its folder as installed).
missing_programs() {
    for _mp in App/RedAmp App/MiniCinema App/Gmu RApp/PCSX-ReARMed RApp/PICO; do
        [ -d "$SD/$_mp" ] || echo "$_mp"
    done
}

program_name() { # folder
    case "$1" in
        RApp/PCSX-ReARMed) echo "PCSX" ;;
        RApp/PICO) echo "Fake-08" ;;
        *) echo "${1#*/}" ;;
    esac
}

# Free space on the SD card and size of what is backed up, in KiB.
free_kb() {
    df -k "$SD" 2> /dev/null | tail -n 1 | awk '{print $(NF-2)}'
}

items_kb() { # items; without what is left out of a backup
    (
        cd "$SD" || exit
        du -sk "$@" 2> /dev/null | awk '{s += $1} END {print s + 0}'
        _left_out="Saves/*/romScreens Saves/KidsProfile/*/romScreens"
        has_group s "$BACKUP_GROUPS" || _left_out="$_left_out $OTHER_STATES"
        for d in $_left_out; do
            [ -d "$d" ] || continue
            # only when what holds it was counted
            _in=0
            for _it in "$@"; do
                case "$d/" in "$_it"/*) _in=1; break ;; esac
            done
            [ $_in = 1 ] && du -sk "$d" 2> /dev/null
        done | awk '{s += $1} END {print -s}'
    ) | awk '{s += $1} END {print (s > 0 ? s : 0)}'
}

# What a restore adds to the card, in KiB: the files in the backup that are
# not on the card, each taking at least a 32 KiB cluster. Files written over
# stay about the size they were (saves, states, settings).
restore_new_kb() { # archive, then what to take from it (all without)
    "$Z7" l -slt -ba "$@" 2> /dev/null | awk '
        function out() { if (p != "" && !d) print s "\t" p; p = "" }
        /^Path = / { out(); p = substr($0, 8); s = 0; d = 0; next }
        /^Folder = \+/ { d = 1; next }
        /^Size = / { s = $3 + 0; next }
        END { out() }' |
        while IFS="$(printf '\t')" read -r size path; do
            [ -e "$SD/$path" ] && continue
            echo $(((size + 32767) / 32768 * 32))
        done | awk '{s += $1} END {print s + 0}'
}

size_label() { # KiB
    if [ "$1" -ge 1024 ]; then
        echo "$((($1 + 512) / 1024)) MB"
    else
        echo "$1 KB"
    fi
}

# The backups, newest first (the name holds the date and time).
list_backups() {
    ls "$BACKUP_DIR" 2> /dev/null | grep "^$PREFIX.*\.zip$" | sort -r
}

# "RedOnion_backup_2026-11-10_09-30-15_before-restore.zip"
# -> "10 Nov 2026, 09:30 (pre-restore)"
backup_label() {
    echo "$1" | backup_rows | awk -F "$TAB" '$2 == "" { print $1; next } { print $1 " (" $2 ")" }'
}

# The rows of the list of backups: names on stdin, a row each. The date and
# time, then a tab and what the backup is, drawn small at the right. The
# seconds only for backups of the same minute. A variable before a bracket
# ("row (x)") is a function call to the console's BusyBox awk: no row at all.
backup_rows() {
    awk -v prefix="$PREFIX" '
        BEGIN {
            kind["_only-saves"] = "saves"; kind["_only-save-states"] = "states"
            kind["_only-settings"] = "settings"; kind["_only-favorites"] = "favorites"
            kind["_only-profiles"] = "profiles"; kind["_partial"] = "partial"
            split("Jan Feb Mar Apr May Jun Jul Aug Sep Oct Nov Dec", month, " ")
        }
        {
            name = $0
            if (index(name, prefix) == 1) name = substr(name, length(prefix) + 1)
            sub(/\.zip$/, "", name)
            first[NR] = name # renamed by hand: as it is
            if (name !~ /^[0-9][0-9][0-9][0-9]-[0-9][0-9]-[0-9][0-9]_[0-9][0-9]-[0-9][0-9]-[0-9][0-9]/) next
            time = substr(name, 12, 8)
            gsub(/-/, ":", time)
            first[NR] = (substr(name, 9, 2) + 0) " " month[substr(name, 6, 2) + 0] " " substr(name, 1, 4) ", " substr(time, 1, 5)
            seconds[NR] = substr(time, 6)
            same[first[NR]]++
            what = substr(name, 20)
            if (match(what, /_[0-9]+$/)) {
                number[NR] = " (" substr(what, RSTART + 1) ")"
                what = substr(what, 1, RSTART - 1)
            }
            before = sub(/_before-restore/, "", what)
            if (what in kind) what = kind[what]
            sub(/^_/, "", what)
            if (before && what != "") what = what ", pre-restore"
            else if (before) what = "pre-restore"
            detail[NR] = what
        }
        END {
            for (i = 1; i <= NR; i++) {
                row = first[i]
                if (same[first[i]] > 1) row = row seconds[i]
                row = row number[i]
                if (detail[i] != "") row = row "\t" detail[i]
                print row
            }
        }'
}

# What the name of a backup of some groups says: "" for all of them.
groups_suffix() { # groups
    case "$1" in
        "$GROUPS_ALL") ;;
        g) echo "_only-saves" ;;
        s) echo "_only-save-states" ;;
        c) echo "_only-settings" ;;
        l) echo "_only-favorites" ;;
        p) echo "_only-profiles" ;;
        *) echo "_partial" ;;
    esac
}

# A new backup of BACKUP_GROUPS. $1: what to add to the name ("" or
# "_before-restore"). It is read back whole before it is kept.
# Sets BACKUP_FILE and BACKUP_ERROR; returns 0 when made, 1 when made but
# some files could not be read, 2 when not made.
# 7z on the progress screen (progressUI) when the app's screens ask for it
# (BACKUP_PROGRESS; the host tests do not): its percentage as the bar, the
# file it is on under it. 7z writes to a file the screen follows, so it never
# depends on the screen staying open; its output still ends in $LOG.
# Without the screen, as before: 7z -bd into $LOG.
z7_run() { # title, then 7z's arguments
    _zt=$1
    shift
    if [ -z "$BACKUP_PROGRESS" ] || ! command -v progressUI > /dev/null 2>&1; then
        "$Z7" "$@" -bd >> "$LOG" 2>&1
        return $?
    fi
    [ -n "$busy_pid" ] && ui_busy_end
    _zlog=/tmp/backup_7z.log
    rm -f /tmp/backup_7z_rc
    : > "$_zlog"
    ("$Z7" "$@" -bsp1 -bb1 > "$_zlog" 2>&1; echo $? > /tmp/backup_7z_rc) &
    _zpid=$!
    {
        echo "@@title $_zt"
        echo "@@total 100"
        echo "@@nostop"
        echo "@@autoclose"
        echo "@@note Don't turn the console off until it is done."
        _shown=0
        while :; do
            _done=0
            [ -f /tmp/backup_7z_rc ] && _done=1
            _size=$(wc -c < "$_zlog")
            if [ "$_size" -gt "$_shown" ]; then
                # 7z redraws its line with backspaces: "  42% 17 + Saves/x.srm"
                tail -c +$((_shown + 1)) "$_zlog" | head -c $((_size - _shown)) | tr '\010\r' '\n\n' |
                    awk '/^T / { name = substr($0, 3); next } # testing: the name on a line of its own
                         { if (match($0, /[0-9]+%/)) { p = substr($0, RSTART, RLENGTH - 1) + 0 }
                           n = $0; sub(/^.*[+-] /, "", n)
                           if (n == $0 && name != "" && $0 ~ /%/) n = name
                           if (p != last && n != $0 && n != "") { print "@@item " (p + 1) " " n; last = p } }'
                _shown=$_size
            fi
            [ $_done = 1 ] && break
            sleep 1
        done
        [ "$(cat /tmp/backup_7z_rc 2> /dev/null)" -le 1 ] 2> /dev/null && echo "@@item 101 Done"
    } 2> /dev/null | progressUI -t Backup -i archive
    wait "$_zpid" 2> /dev/null
    _zrc=$(cat /tmp/backup_7z_rc 2> /dev/null)
    cat "$_zlog" >> "$LOG" 2> /dev/null
    rm -f /tmp/backup_7z_rc "$_zlog"
    return "${_zrc:-2}"
}

make_backup() {
    suffix=$1
    BACKUP_FILE=""
    BACKUP_ERROR=""
    BACKUP_NOTHING=0
    items=$(backup_items "$BACKUP_GROUPS")
    if [ -z "$items" ]; then
        BACKUP_ERROR="There is nothing to back up."
        BACKUP_NOTHING=1
        return 2
    fi
    # All at once: one by one, 1000 files took 4 s on a Mini Plus, and
    # each one more than the last (a port can have thousands).
    _ifs=$IFS
    IFS='
'
    set -f
    set -- $items
    set +f
    IFS=$_ifs

    if ! mkdir -p "$BACKUP_DIR" 2> /dev/null; then
        BACKUP_ERROR="The Backups folder cannot be made."
        return 2
    fi
    # What a backup cut short (power off, empty battery) left behind.
    rm -f "$BACKUP_DIR/.$PREFIX"*.part
    # The zip is at most about the size of the files (they are compressed),
    # with some room left on the card.
    need=$(($(items_kb "$@") + 5120))
    free=$(free_kb)
    case "$free" in '' | *[!0-9]*) free=0 ;; esac
    if [ "$free" -lt "$need" ]; then
        BACKUP_ERROR="Not enough space on the SD card:\n$(size_label "$need") needed, $(size_label "$free") free."
        return 2
    fi

    stamp=$(date +%Y-%m-%d_%H-%M-%S)
    name="$PREFIX$stamp$suffix.zip"
    n=2
    while [ -e "$BACKUP_DIR/$name" ]; do
        name="$PREFIX$stamp${suffix}_$n.zip"
        n=$((n + 1))
    done
    part="$BACKUP_DIR/.$name.part"
    rm -f "$part"

    guest=0
    guest_mode_on && guest=1
    if ! { mkdir -p "$SD/Saves" && printf 'guest=%s\ngroups=%s\n' "$guest" "$BACKUP_GROUPS" > "$SD/$INFO"; } 2> /dev/null; then
        rm -f "$SD/$INFO"
        BACKUP_ERROR="The SD card cannot be written to."
        return 2
    fi
    set -- "$INFO" "$@"
    if ! has_group s "$BACKUP_GROUPS"; then
        set -f
        for d in $OTHER_STATES; do
            set -- "$@" "-x!$d"
        done
        set +f
    fi

    # the busy message goes before the progress screen takes the display
    [ -n "$BACKUP_PROGRESS" ] && [ -n "$busy_pid" ] && ui_busy_end
    (cd "$SD" && z7_run "${BACKUP_TITLE:-Backing up your saves and settings}" \
        a -tzip -mx1 -y "$part" "$@" "$EXCLUDE_ROMSCREENS" "$EXCLUDE_CLOCK" "$EXCLUDE_SYNCTHING" $EXCLUDE_VERSION $EXCLUDE_COVERS)
    rc=$?
    rm -f "$SD/$INFO"
    if [ $rc -gt 1 ] || [ ! -s "$part" ]; then
        rm -f "$part"
        sync
        BACKUP_ERROR="The backup could not be made (7z error $rc)."
        return 2
    fi
    # On the card, then read back: a bad card is found now, and not on the
    # day the backup is needed. Without the copy in memory, which would be
    # read in place of the card.
    sync
    { echo 3 > "$DROP_CACHES"; } 2> /dev/null
    if ! z7_run "Checking the backup" t "$part"; then
        rm -f "$part"
        sync
        BACKUP_ERROR="The backup did not read back correctly, so it was not kept. Try again. If it happens again, check the SD card."
        return 2
    fi
    mv -f "$part" "$BACKUP_DIR/$name"
    sync
    BACKUP_FILE="$BACKUP_DIR/$name"
    [ $rc -eq 1 ] && return 1
    return 0
}

# Tweaks keeps an option as a pair of files in .tmp_update/config: .name when
# it is on, .name_ when it is off, never both. A restore writes the backup's
# file of each pair; the other one, left from a change made after the backup,
# would stay next to it (and .name wins), so it is removed.
restore_flag_pairs() {
    _rf_list=$(archive_paths "$1" | sed -n 's#^\.tmp_update/config/\(\.[^/]*\)$#\1#p')
    [ -n "$_rf_list" ] || return 0
    while IFS= read -r _rf_name; do
        case "$_rf_name" in
            *_) _rf_other=${_rf_name%_} ;;
            *) _rf_other=${_rf_name}_ ;;
        esac
        # Both in the backup: nothing of the pair is left over. (Not
        # grep -xF: BusyBox 1.20.2 ignores -x with -F, and ".name" was
        # found in ".name_".)
        case "
$_rf_list
" in
            *"
$_rf_other
"*) continue ;;
        esac
        if [ -f "$sysdir/config/$_rf_other" ]; then
            rm -f "$sysdir/config/$_rf_other"
            echo "Removed $_rf_other (the backup has $_rf_name)" >> "$LOG"
        fi
    done << FLAGS
$_rf_list
FLAGS
}

# Writes a backup back. Sets RESTORE_ERROR; returns 0 when done, 1 when it
# failed, 2 when some current files could not be read for the safety copy:
# nothing restored, RESTORE_UNREAD is the first of them and RESTORE_PARTIAL
# the partial copy. Then $2 = 1 restores anyway with that copy (not made a
# second time); restore_cancel removes it.
restore_backup() {
    RESTORE_ERROR=""
    RESTORE_UNREAD=""
    RESTORE_SKIPPED=""
    archive=$1
    allow_partial=${2:-0}
    if ! RESTORE_ERROR=$(check_archive "$archive"); then
        return 1
    fi
    RESTORE_ERROR=""
    if archive_guest_mode_on "$archive"; then
        if ! guest_mode_on; then
            RESTORE_ERROR="This backup was made in Guest Mode.\nTurn Guest Mode on first, then restore it."
            return 1
        fi
    elif guest_mode_on; then
        RESTORE_ERROR="Guest Mode is on, and this backup was made without it. Turn Guest Mode off first."
        return 1
    fi

    # What to take from the backup: everything, or the items of the groups.
    # Without the data of what is not installed: said at the end, and an
    # error when nothing else is left.
    set --
    _missing=$(missing_programs)
    _left=0
    while IFS= read -r p; do
        [ -n "$p" ] || continue
        _skip=0
        for d in $_missing; do
            case "$p" in
                "$d"/*)
                    _skip=1
                    d=$(program_name "$d")
                    case ", $RESTORE_SKIPPED, " in
                        *", $d, "*) ;;
                        *) RESTORE_SKIPPED="${RESTORE_SKIPPED:+$RESTORE_SKIPPED, }$d" ;;
                    esac
                    ;;
            esac
        done
        [ $_skip = 1 ] && continue
        _left=1
        [ "$RESTORE_GROUPS" = "$GROUPS_ALL" ] || set -- "$@" "$p"
    done << EOF
$(restore_items "$archive" "$RESTORE_GROUPS")
EOF
    if [ $_left = 0 ] && { [ "$RESTORE_GROUPS" != "$GROUPS_ALL" ] || [ -n "$RESTORE_SKIPPED" ]; }; then
        RESTORE_ERROR="The backup holds nothing of what was chosen."
        [ -n "$RESTORE_SKIPPED" ] &&
            RESTORE_ERROR="Nothing was restored: what was chosen is for programs that are not installed ($RESTORE_SKIPPED)."
        return 1
    fi
    if ! has_group s "$RESTORE_GROUPS"; then
        set -f
        for d in $OTHER_STATES; do
            set -- "$@" "-x!$d"
        done
        set +f
    fi
    for d in $_missing; do
        set -- "$@" "-x!$d"
    done

    # The current saves and settings first, so that this can be undone.
    # A file 7z could not read (rc 1) is not in the copy and would be
    # written over: asked first (a damaged save is a reason to restore).
    if [ "$allow_partial" = 1 ] && [ -n "$RESTORE_PARTIAL" ] && [ -f "$RESTORE_PARTIAL" ]; then
        BACKUP_FILE=$RESTORE_PARTIAL
        backup_rc=1
    else
        log_from=$(($({ wc -l < "$LOG"; } 2> /dev/null || echo 0) + 1))
        # What the restore writes over: the same groups, or those the backup
        # was made of. (With all of them, a few MB of saves put back copied
        # every save state first, and did not start on a card without room
        # for them.)
        BACKUP_GROUPS=$RESTORE_GROUPS
        [ "$RESTORE_GROUPS" != "$GROUPS_ALL" ] || BACKUP_GROUPS=$(archive_made_of "$archive")
        make_backup "_before-restore$(groups_suffix "$BACKUP_GROUPS")"
        backup_rc=$?
        BACKUP_GROUPS=$GROUPS_ALL
        # None of it on this card yet: nothing is written over
        if [ $backup_rc -eq 2 ] && [ "$BACKUP_NOTHING" = 1 ]; then
            backup_rc=0
            BACKUP_FILE=""
        fi
    fi
    RESTORE_PARTIAL=""
    case $backup_rc in
        0) ;;
        1)
            if [ "$allow_partial" != 1 ]; then
                # 7z: "WARNING: <why>" with the file on the next line.
                RESTORE_UNREAD=$(sed -n "$log_from,\$p" "$LOG" 2> /dev/null |
                    awk 'w { print; exit } /^WARNING: / { w = 1 }')
                RESTORE_PARTIAL=$BACKUP_FILE
                return 2
            fi
            ;;
        *)
            RESTORE_ERROR="The current saves could not be backed up first, so nothing was restored.\n$BACKUP_ERROR"
            return 1
            ;;
    esac

    # Room for what the restore adds, with some left on the card. Without
    # it nothing is written over, so the copy just made is not needed.
    need=$(($(restore_new_kb "$archive" "$@") + 5120))
    free=$(free_kb)
    case "$free" in '' | *[!0-9]*) free=0 ;; esac
    if [ "$free" -lt "$need" ]; then
        [ -n "$BACKUP_FILE" ] && rm -f "$BACKUP_FILE"
        sync
        RESTORE_ERROR="Not enough space on the SD card:\n$(size_label "$need") needed, $(size_label "$free") free.\nNothing was restored."
        return 1
    fi

    # Found at the next opening, it was cut short (a power cut): some files are
    # the backup's and some the old ones, and nothing said so (Guigacmt).
    echo "${BACKUP_FILE##*/}" > "$RESTORING"
    sync

    [ -n "$BACKUP_PROGRESS" ] && [ -n "$busy_pid" ] && ui_busy_end
    z7_run "Restoring your saves and settings" x -y -aoa "-o$SD" "$archive" "$@" "$EXCLUDE_CLOCK" "$EXCLUDE_SYNCTHING" $EXCLUDE_VERSION "$EXCLUDE_INFO"
    rc=$?
    if [ $rc -ne 0 ]; then
        rm -f "$RESTORING"
        sync
        RESTORE_ERROR="Restoring stopped (7z error $rc)."
        [ -n "$BACKUP_FILE" ] &&
            RESTORE_ERROR="$RESTORE_ERROR\nYour files from before are in the Backups folder:\n$(basename "$BACKUP_FILE")"
        return 1
    fi

    if has_group c "$RESTORE_GROUPS"; then
        restore_flag_pairs "$archive"

        # MainUI's settings: at boot RedOnion reads them from this device's copy
        # in .tmp_update/config/system (made at each shutdown), so the restored
        # ones go there too.
        # Not grep -x: in BusyBox 1.20.2 it never matches
        if archive_paths "$archive" | grep -q '^system\.json$'; then
            uuid=$(read_uuid 2> /dev/null)
            if [ -n "$uuid" ]; then
                mkdir -p "$sysdir/config/system"
                cp -f "$SD/system.json" "$sysdir/config/system/$uuid.json"
            fi
        fi
        # The theme in the restored settings gets its icons at the next boot
        # (RedOnion applies them again when this file does not name it).
        rm -f "$sysdir/config/theme-applied-"*
    fi
    # keymon keeps the settings in memory and writes them to system.json at
    # the next volume or brightness change, over the restored ones. It reads
    # them again (Tweaks' flags too) at its next key press instead.
    touch "$SETTINGS_CHANGED"
    sync
    rm -f "$RESTORING"
    sync
    return 0
}

# Not restored after all (return 2): the partial copy goes.
restore_cancel() {
    [ -n "$RESTORE_PARTIAL" ] && rm -f "$RESTORE_PARTIAL"
    RESTORE_PARTIAL=""
    sync
}

# ---- Screens (stubbed by the tests) ----

# One of the app's pages (src/backupPage)
page() {
    PATH="$sysdir/bin:$SD/miyoo/app:$PATH" \
        LD_LIBRARY_PATH="$sysdir/lib:$SD/miyoo/lib:${LD_LIBRARY_PATH:-/lib}:$sysdir/lib/parasyte" \
        "$SD/App/Backup/backup_page" "$@"
}

# With a message and two choices, a question. A choice can have a tab and
# what is written small at its right.
ui_choose() { # title, message, choices... -> index, 255 for B
    page choose "$@"
}

# Switches and a button. Sets CHECKS to the switches (a digit each) and
# returns 0 when the button is chosen, 1 for B.
ui_checks() { # title, switches, labels..., button, notes...
    title=$1
    rm -f /tmp/backup_checks
    CHECKS=$2
    shift 2
    page checks "$title" "$CHECKS" /tmp/backup_checks "$@"
    CHECKS=""
    [ -f /tmp/backup_checks ] || return 1
    read -r CHECKS < /tmp/backup_checks
    rm -f /tmp/backup_checks
    [ -n "$CHECKS" ]
}

ui_info() { # title, message: waits for A or B
    page info "$1" "$2"
}

ui_busy() { # title, message: shown until ui_busy_end
    rm -f /tmp/backup_busy_end
    page busy "$1" "$2" /tmp/backup_busy_end &
    busy_pid=$!
}

ui_busy_end() {
    touch /tmp/backup_busy_end
    [ -n "$busy_pid" ] && wait "$busy_pid" 2> /dev/null
    busy_pid=""
    rm -f /tmp/backup_busy_end
}

# Lets the player pick a backup. Sets PICKED (file name); returns 1 on B or
# when there is none.
pick_backup() { # title
    pick_title=$1
    PICKED=""
    files=$(list_backups | head -n $MAX_LISTED)
    if [ -z "$files" ]; then
        ui_info "$pick_title" "There are no backups yet. They are kept in the Backups folder of the SD card."
        return 1
    fi
    # How large each one is, after what it is
    set --
    while IFS= read -r row; do
        set -- "$@" "$BACKUP_DIR/$row"
    done << EOF
$files
EOF
    sizes=$(du -k "$@" 2> /dev/null | awk '{ print ($1 >= 1024 ? int($1 / 1024 + 0.5) " MB" : $1 " KB") }')
    set --
    while IFS= read -r row; do
        size=${sizes%%"$NEWLINE"*}
        sizes=${sizes#*"$NEWLINE"}
        case "$row" in *"$TAB"*) row="$row, $size" ;; *) row="$row$TAB$size" ;; esac
        set -- "$@" "$row"
    done << EOF
$(echo "$files" | backup_rows)
EOF
    ui_choose "$pick_title" "" "$@"
    i=$?
    [ $i -eq 255 ] && return 1
    PICKED=$(echo "$files" | sed -n "$((i + 1))p")
    [ -n "$PICKED" ]
}

# Is a password in the settings a backup takes? They are there as typed.
# Only whether there is one: it is never shown nor written anywhere.
passwords_set() {
    grep -q '"screenscraper_password": *"[^"]' "$sysdir/config/scraper.json" 2> /dev/null && return 0
    grep -Eq '^(cheevos_password|cheevos_token|netplay_password) *= *"[^"]' "$SD/RetroArch/.retroarch/retroarch.cfg" 2> /dev/null && return 0
    # the network services', not the one they start with
    _pw=$(cat "$sysdir/config/.password.txt" 2> /dev/null)
    [ -n "$_pw" ] && [ "$_pw" != onion ]
}

group_label() { # letter
    case "$1" in
        g) echo "Game saves" ;;
        s) echo "Save states" ;;
        c) echo "Settings" ;;
        l) echo "Favorites and play time" ;;
        p) echo "Guest and Kids Mode" ;;
    esac
}

group_note() { # letter
    case "$1" in
        g) echo "The saves made inside the games, also
those of DraStic, the ports, PCSX
and Fake-08." ;;
        s) echo "The save states. They usually take
most of the space." ;;
        c) echo "RedOnion, RetroArch, DraStic and
theme settings, and those of RedAmp,
MiniCinema and Gmu." ;;
        l) echo "Favorites, Recents, renamed and
hidden games, play time and battery
history." ;;
        p) echo "The saves and settings of the other
profile (Guest or Main) and of Kids
Mode. Their save states only with
Save states on." ;;
    esac
}

# The groups to back up or restore, chosen on one page. Sets CHOSEN; returns
# 1 on B. Nothing on: says so, and asks again.
choose_groups() { # title, groups offered, button, its note
    _cg_title=$1
    _cg_offered=$2
    _cg_button=$3
    _cg_note=$4
    _cg_on=$(echo "$_cg_offered" | sed 's/./1/g')
    while true; do
        set --
        for g in g s c l p; do
            has_group $g "$_cg_offered" && set -- "$@" "$(group_label $g)"
        done
        set -- "$@" "$_cg_button"
        for g in g s c l p; do
            has_group $g "$_cg_offered" && set -- "$@" "$(group_note $g)"
        done
        ui_checks "$_cg_title" "$_cg_on" "$@" "$_cg_note" || return 1
        _cg_on=$CHECKS
        CHOSEN=""
        for g in g s c l p; do
            has_group $g "$_cg_offered" || continue
            case "$CHECKS" in 1*) CHOSEN="$CHOSEN$g" ;; esac
            CHECKS=${CHECKS#?}
        done
        [ -n "$CHOSEN" ] && return 0
        ui_info "$_cg_title" "Nothing is chosen. Turn on at least one."
    done
}

screen_choose_backup() {
    choose_groups "Choose what to back up" "$GROUPS_ALL" "Back up now" \
        "Makes a backup of what is on in
the list above." || return
    BACKUP_GROUPS=$CHOSEN
    screen_backup
    BACKUP_GROUPS=$GROUPS_ALL
}

screen_backup() {
    ui_busy "Backup" "Backing up your saves and settings...\nThis can take a few minutes."
    BACKUP_PROGRESS=1 BACKUP_TITLE="Backing up your saves and settings"
    make_backup "$(groups_suffix "$BACKUP_GROUPS")"
    rc=$?
    BACKUP_PROGRESS=
    ui_busy_end
    secret=""
    if has_group c "$BACKUP_GROUPS" && passwords_set; then
        secret="\n \nYour passwords are in it (ScreenScraper, RetroAchievements or network): do not share it."
    fi
    case $rc in
        0) ui_info "Backup done" "Saved in the Backups folder:\n$(basename "$BACKUP_FILE")\n($(size_label "$(du -k "$BACKUP_FILE" | awk '{print $1}')"))$secret" ;;
        1) ui_info "Backup done" "Saved in the Backups folder:\n$(basename "$BACKUP_FILE")\n \nSome files could not be read and are not in it.$secret" ;;
        *) ui_info "Backup failed" "$BACKUP_ERROR" ;;
    esac
}

screen_restore() {
    pick_backup "Restore a backup" || return
    label=$(backup_label "$PICKED")
    ui_choose "Restore a backup" "From $label.\nYour current saves and settings are backed up first, so it can be undone." \
        "Cancel" "Restore all of it" "Choose what to restore"
    case $? in
        1) RESTORE_GROUPS=$GROUPS_ALL ;;
        2)
            RESTORE_GROUPS=$GROUPS_ALL
            groups=$(archive_groups "$BACKUP_DIR/$PICKED")
            # None: a damaged file. The restore says what is wrong with it.
            if [ -n "$groups" ]; then
                choose_groups "Choose what to restore" "$groups" "Restore" \
                    "Puts back what is on in the list
above. The current files are backed
up first." || return
                RESTORE_GROUPS=$CHOSEN
            fi
            ;;
        *) return ;;
    esac

    ui_busy "Restore" "Restoring your saves and settings...\nThis can take a few minutes."
    BACKUP_PROGRESS=1 BACKUP_TITLE="Backing up the current saves first"
    restore_backup "$BACKUP_DIR/$PICKED"
    rc=$?
    BACKUP_PROGRESS=
    ui_busy_end
    if [ $rc -eq 2 ]; then
        # The file's name only (the folders take the room); prompt shrinks
        # a long line to fit.
        unread=""
        [ -n "$RESTORE_UNREAD" ] && unread="\n${RESTORE_UNREAD##*/}"
        ui_choose "Restore a backup" "Some current files could not be read, so they cannot be backed up first:${unread}\nRestoring writes over them." \
            "Cancel" "Restore anyway"
        if [ $? -ne 1 ]; then
            restore_cancel
            return
        fi
        ui_busy "Restore" "Restoring your saves and settings...\nThis can take a few minutes."
        BACKUP_PROGRESS=1 BACKUP_TITLE="Backing up the current saves first"
        restore_backup "$BACKUP_DIR/$PICKED" 1
        rc=$?
        BACKUP_PROGRESS=
        ui_busy_end
    fi
    if [ $rc -ne 0 ]; then
        ui_info "Restore failed" "$RESTORE_ERROR"
        return
    fi
    left_out=""
    [ -n "$RESTORE_SKIPPED" ] && left_out="\n \nLeft out, not installed:\n$RESTORE_SKIPPED"
    # Game saves, save states and lists are read when they are opened
    case "$RESTORE_GROUPS" in
        *c* | *p*) ;;
        *)
            ui_info "Restore done" "What you chose has been put back.$left_out"
            return
            ;;
    esac
    ui_choose "Restore done" "Restart now so that every setting is used.$left_out" \
        "Restart now" "Later"
    if [ $? -eq 0 ]; then
        finish
        "$sysdir/bin/shutdown" -r
        exit 0
    fi
}

screen_delete() {
    pick_backup "Delete a backup" || return
    label=$(backup_label "$PICKED")
    ui_choose "Delete a backup" "Delete the backup of $label?" "Cancel" "Delete"
    [ $? -eq 1 ] || return
    rm -f "$BACKUP_DIR/$PICKED"
    sync
}

# The notes shown with SELECT on the first page.
NOTE_BACKUP="Saves, save states, settings, Favorites,
Recents and play time of every profile
go in one zip in the Backups folder of
the SD card."
NOTE_CHOOSE="A backup of some of them only: for
example the game saves without the
save states, which take most of the
space."
NOTE_RESTORE="Puts back the saves and settings
of a backup. Your current ones are
backed up first, so it can be undone."
NOTE_DELETE="Deletes a backup from the
Backups folder."

# Said once, at the first opening after a restore that was cut short.
restore_cut_short() {
    [ -f "$RESTORING" ] || return 0
    _before=
    IFS= read -r _before < "$RESTORING"
    _message="The last restore was cut short: some files are from the backup, others are still the old ones.\nRestore the same backup again to finish it."
    if [ -n "$_before" ] && [ -f "$BACKUP_DIR/$_before" ]; then
        _message="$_message\nYour files from before are in the backup of $(backup_label "$_before")."
    fi
    ui_info "Restore not finished" "$_message"
    rm -f "$RESTORING"
    sync
}

main() {
    touch /tmp/stay_awake
    : > "$LOG"
    restore_cut_short
    selected=0
    while true; do
        page home "$BACKUP_DIR" "$selected" "$NOTE_BACKUP" "$NOTE_CHOOSE" "$NOTE_RESTORE" "$NOTE_DELETE"
        selected=$?
        case $selected in
            0) screen_backup ;;
            1) screen_choose_backup ;;
            2) screen_restore ;;
            3) screen_delete ;;
            *) break ;;
        esac
    done
    finish
}

# The log kept with Tweaks > Advanced > Diagnostics > Enable logging.
finish() {
    if [ -f "$sysdir/config/.logging" ]; then
        mkdir -p "$sysdir/logs"
        cp -f "$LOG" "$sysdir/logs/backup.log" 2> /dev/null
        sync
    fi
    rm -f /tmp/stay_awake
}

[ -n "$BACKUP_NO_MAIN" ] || main
