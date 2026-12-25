#!/bin/sh
# All games (Tweaks > Look and feel): Emu/AllGames lists the games of every
# console in one list. Open MainUI (1.2.0 rc4 and later) reads it as a
# Search-style database because its config.json has "externalcache": 1:
# each row is "<console's launch.sh>:<rom>", so a game starts, shows its
# pictures and is saved in Favorites and Recents as from its own console.
#
#   all_games.sh on       show the entry (made from res/all_games the first
#                         time); the list is built only when there is none
#   all_games.sh off      hide the entry ("hide": 1), the list stays
#   all_games.sh refresh  build the list again, only when the entry is shown
#
# Emu/AllGames is not in the update package, which would overwrite its
# config.json (shown or hidden, the icon chosen in Tweaks) at every update.
#
# The list is made from the consoles' own lists (<rom folder>/<name>_cache6.db),
# which Open MainUI writes when a console is opened: no ROM folder is scanned.
# Consoles hidden with "hide" are left out, as Search will (robcodedev's plan
# for Manage consoles).
# A console never opened has none yet and is left out; its name is written
# to the result file, for Tweaks to say so. The new list is written to a .tmp
# file and moved over the old one only when complete.
#
# Result file (ALL_GAMES_RESULT): line 1 the number of games, then one line
# per console left out. Exit 0 done, 1 failed, 2 no game found (entry not
# shown: it would be an empty list).

SD=${ALL_GAMES_SD:-/mnt/SDCARD}
SQL=${ALL_GAMES_SQLITE:-$SD/.tmp_update/bin/sqlite3}
JQ=${ALL_GAMES_JQ:-$SD/.tmp_update/bin/jq}
RESULT=${ALL_GAMES_RESULT:-/tmp/all_games_result}
TEMPLATE=${ALL_GAMES_TEMPLATE:-$SD/.tmp_update/res/all_games}
CONFIG=$SD/Emu/AllGames/config.json
DB=$SD/App/AllGames/data/data_cache6.db
COUNT_SQL="SELECT count(*) FROM data_roms;"

# A string value of config.json ("key": "value"), or nothing.
config_value() { # key, file
    sed -n "s/.*\"$1\"[[:space:]]*:[[:space:]]*\"\([^\"]*\)\".*/\1/p" "$2" | head -n 1
}

# 0 when config.json says "externalcache": 1 (a list like this one, or Search).
is_external() { # file
    grep -q '"externalcache"[[:space:]]*:[[:space:]]*[1-9]' "$1"
}

# 0 when config.json says "hide": 1 or true (0, false or no "hide": shown).
is_hidden() { # file
    grep -q '"hide"[[:space:]]*:[[:space:]]*\(true\|[1-9]\)' "$1"
}

# SQL for one console's games, or nothing when it has no list yet (its name
# then goes to the "left out" file). Folders, ~ entries (Onion's shortcuts and
# commands) and .miyoocmd rows are not games.
console_sql() { # config.json, left-out file
    emu=${1%/config.json}
    is_external "$1" && return 0
    is_hidden "$1" && return 0
    rompath=$(config_value rompath "$1")
    launch=$(config_value launch "$1")
    [ -n "$rompath" ] && [ -n "$launch" ] || return 0
    case "$rompath" in /*) root=$rompath ;; *) root=$emu/$rompath ;; esac
    root=$(cd "$root" 2> /dev/null && pwd) || return 0
    # Search's results: its config.json has no "externalcache", but its list
    # holds every hit twice (under its console and "All systems") and rows
    # that are not games ("No results", "Enter search term...").
    case "$root" in */App/Search/data) return 0 ;; esac
    name=${root##*/}
    db=$root/${name}_cache6.db
    # An empty file until Open MainUI fills it, the first time it is opened.
    if [ ! -s "$db" ] || [ -z "$("$SQL" "$db" "SELECT 1 FROM sqlite_master WHERE type = 'table' AND name = '${name}_roms'" 2> /dev/null)" ]; then
        # only consoles that have games: an empty ROM folder is not a problem
        if [ -n "$(ls -A "$root" 2> /dev/null | grep -v -e '^Imgs$' -e '_cache6\.db$' -e '^\.')" ]; then
            printf '%s\n' "${emu##*/}" >> "$2"
        fi
        return 0
    fi
    q=$(printf %s "$emu/$launch" | sed "s/'/''/g")
    d=$(printf %s "$db" | sed "s/'/''/g")
    t=$(printf %s "${name}_roms" | sed 's/"/""/g')
    # one transaction per console: a database cannot be detached inside one
    echo "ATTACH '$d' AS c;"
    echo "BEGIN;"
    echo "INSERT INTO data_roms (disp, path, imgpath, type, ppath, pinyin, cpinyin) SELECT disp, '$q:' || path, imgpath, 0, '.', disp, '' FROM c.\"$t\" WHERE type = 0 AND path NOT LIKE '%.miyoocmd' AND disp NOT LIKE '~%';"
    echo "COMMIT;"
    echo "DETACH c;"
}

build_list() {
    left_out=$RESULT.left
    : > "$left_out"
    mkdir -p "${DB%/*}" || return 1
    tmp=$DB.tmp
    rm -f "$tmp"
    {
        echo "CREATE TABLE data_roms (id INTEGER PRIMARY KEY AUTOINCREMENT, disp TEXT NOT NULL, path TEXT NOT NULL, imgpath TEXT NOT NULL, type INTEGER DEFAULT 0, ppath TEXT NOT NULL, pinyin TEXT NOT NULL, cpinyin TEXT NOT NULL);"
        for config in "$SD"/Emu/*/config.json; do
            [ -f "$config" ] || continue
            console_sql "$config" "$left_out"
        done
        echo "CREATE INDEX mainui_rom_browse ON data_roms (ppath, type DESC, disp COLLATE NOCASE);"
    } | "$SQL" -bail "$tmp" > /dev/null || {
        rm -f "$tmp" "$left_out"
        return 1
    }
    count=$("$SQL" "$tmp" "$COUNT_SQL") || {
        rm -f "$tmp" "$left_out"
        return 1
    }
    { echo "$count"; cat "$left_out"; } > "$RESULT"
    rm -f "$left_out"
    if [ "$count" -eq 0 ]; then
        rm -f "$tmp"
        return 2
    fi
    mv -f "$tmp" "$DB" && sync
}

# "hide": 1 or 0 in Emu/AllGames/config.json; the other keys are kept.
set_hidden() { # 1 hide, 0 show
    [ -f "$CONFIG" ] || return 1
    "$JQ" ".hide = $1" "$CONFIG" > "$CONFIG.tmp" && [ -s "$CONFIG.tmp" ] &&
        mv -f "$CONFIG.tmp" "$CONFIG" && sync && return 0
    rm -f "$CONFIG.tmp"
    return 1
}

is_shown() {
    [ -f "$CONFIG" ] && ! is_hidden "$CONFIG"
}

# The result file for a list already there: its count, then the consoles
# never opened, as after making it (Rob: turning All games on named none).
# Only their lists are looked at: nothing is made again.
list_count() {
    # sqlite3 would make an empty file where there is none
    [ -s "$DB" ] || return 1
    count=$("$SQL" "$DB" "$COUNT_SQL" 2> /dev/null) &&
        [ -n "$count" ] && [ "$count" -gt 0 ] || return 1
    left_out=$RESULT.left
    : > "$left_out"
    for config in "$SD"/Emu/*/config.json; do
        [ -f "$config" ] || continue
        console_sql "$config" "$left_out" > /dev/null
    done
    { echo "$count"; cat "$left_out"; } > "$RESULT"
    rm -f "$left_out"
}

all_games_main() {
    case "$1" in
        on)
            if [ ! -f "$CONFIG" ]; then
                mkdir -p "${CONFIG%/*}" &&
                    cp "$TEMPLATE/launch.sh" "${CONFIG%/*}/launch.sh" &&
                    cp "$TEMPLATE/config.json" "$CONFIG.tmp" &&
                    mv -f "$CONFIG.tmp" "$CONFIG" || return 1
            fi
            # shown again: the list already made is used as it is
            list_count || build_list || return $?
            set_hidden 0
            ;;
        off)
            set_hidden 1
            ;;
        refresh)
            is_shown || return 0
            build_list
            ;;
        *)
            echo "usage: all_games.sh on|off|refresh" >&2
            return 1
            ;;
    esac
}

# collections.sh takes the functions, and sets its own files
[ -n "$ALL_GAMES_LIB" ] || all_games_main "$@"
