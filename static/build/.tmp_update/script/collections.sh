#!/bin/sh
# Collections: Emu/Collections lists the games of every console in folders:
# one for each genre, "2 players" and "~ Never played" ("~" sorts last). A
# folder is a row of type 1 whose path, a short name, is the ppath of its
# games; an empty one is not made.
#
#   collections.sh on|off|refresh   as all_games.sh, which this is built on
#   collections.sh played <rom>     a game was closed (after "playActivity
#                                   stop"): it leaves "Never played"
#
# The genre and the players of a game come from the first that knows them:
#   1. the console's gamelist.xml, written by the scraper;
#   2. res/collections/genres.tsv, by the title in the file's name;
#   3. res/collections/genres-crc.tsv, by the CRC of the file;
#   4. nothing: "Other".
#
# Result file (COLLECTIONS_RESULT) and exit status: as all_games.sh.

ALL_GAMES_LIB=1
. "$(dirname "$0")/all_games.sh"

RESULT=${COLLECTIONS_RESULT:-/tmp/collections_result}
TEMPLATE=${COLLECTIONS_TEMPLATE:-$SD/.tmp_update/res/collections}
GENRES=${COLLECTIONS_GENRES:-$TEMPLATE/genres.tsv}
GENRES_CRC=${COLLECTIONS_GENRES_CRC:-$TEMPLATE/genres-crc.tsv}
XCRC=${COLLECTIONS_XCRC:-$SD/.tmp_update/bin/xcrc}
SEVENZIP=${COLLECTIONS_7Z:-$SD/.tmp_update/bin/7z}
CRC_SECONDS=${COLLECTIONS_CRC_SECONDS:-60}
WORK=${COLLECTIONS_TMP:-/tmp}/collections
CONFIG=$SD/Emu/Collections/config.json
DB=$SD/App/Collections/data/data_cache6.db
CONTENTS=$SD/App/Collections/contents.tsv
PLAYS=$SD/Saves/CurrentProfile/play_activity/play_activity_db.sqlite
COUNT_SQL="SELECT count(DISTINCT path) FROM data_roms WHERE type = 0;"

# Text for SQL, between ' '
quoted() { printf %s "$1" | sed "s/'/''/g"; }

# SQL: the game COLUMN (a path under Roms, as playActivity keeps it) was
# played, with the history attached as "plays". The same for the whole list
# and for one game closed: a refresh never brings back a game that left. An
# open session does not count, and "playActivity stop" drops the invalid ones.
played_sql() { # column
    if [ -s "$PLAYS" ]; then
        echo "EXISTS (SELECT 1 FROM plays.rom JOIN plays.play_activity ON rom_id = rom.id WHERE file_path = $1 AND play_time IS NOT NULL)"
    else
        echo 0
    fi
}

attach_plays() {
    # sqlite3 would make an empty file where there is none
    [ -s "$PLAYS" ] && echo "ATTACH '$(quoted "$PLAYS")' AS plays;"
}

# "id<TAB>rom" lines in, "id<TAB>step<TAB>key" out: the keys to look a game up
# with in genres.tsv, best first. 1 the whole name, 2 without the number in
# front, 3 the main title (before "-" or ":"), 4 the start of a title. A key
# is made as in genres.tsv: letters and digits only, no accents, no (tags),
# no "the", "a", "and", "version", Roman numerals as digits, no 1 at the end.
title_keys() {
    awk -F "$(printf '\t')" '
    BEGIN {
        OFS = FS
        n = split("á a à a â a ã a ä a å a Á a À a Â a Ã a Ä a Å a ç c Ç c é e è e ê e ë e É e È e Ê e Ë e í i ì i î i ï i Í i Ì i Î i Ï i ñ n Ñ n ó o ò o ô o õ o ö o Ó o Ò o Ô o Õ o Ö o ú u ù u û u ü u Ú u Ù u Û u Ü u ō o Ō o ū u Ū u", accent, " ")
        split("ii 2 iii 3 iv 4 vi 6 vii 7 viii 8 ix 9", w, " ")
        for (i = 1; i in w; i += 2)
            roman[w[i]] = w[i + 1]
        split("the a an and version", w, " ")
        for (i = 1; i in w; i++)
            skip[w[i]] = 1
    }
    function key(s,    i, c, last, used, k, w) {
        if (s ~ /[^ -~]/)
            for (i = 1; i < n; i += 2)
                gsub(accent[i], accent[i + 1], s)
        s = tolower(s)
        gsub(/\([^)]*\)|\[[^]]*\]|\047|’/, "", s)
        # "Schtroumpfs, Les" and the like; "the" and "a" are left out anyway
        if (match(s, /, (le|la|der|die|das)([^a-z0-9]|$)/))
            s = substr(s, RSTART + 2, RLENGTH - 2) " " substr(s, 1, RSTART - 1) " " substr(s, RSTART + RLENGTH)
        gsub(/[^a-z0-9]+/, " ", s)
        c = split(s, w, " ")
        for (i = 1; i <= c; i++) {
            if (w[i] in skip)
                continue
            last = (w[i] in roman) ? roman[w[i]] : w[i]
            k = k last
            used++
        }
        if (used > 1 && last == "1")
            k = substr(k, 1, length(k) - 1)
        return k
    }
    {
        name = $2
        sub(/^.*\//, "", name)
        sub(/\.[^.]*$/, "", name)
        full = key(name)
        if (full != "")
            print $1, 1, full
        rest = full
        if (match(name, /^ *[0-9][0-9][0-9]?[0-9]?[ ._-]+/) && RLENGTH < length(name)) {
            name = substr(name, RLENGTH + 1)
            rest = key(name)
            if (rest != "")
                print $1, 2, rest
        }
        gsub(/\([^)]*\)|\[[^]]*\]/, "", name)
        if (match(name, /[-:]/)) {
            main = key(substr(name, 1, RSTART - 1))
            if (length(main) >= 5)
                print $1, 3, main
        }
        if (length(rest) >= 6)
            print $1, 4, rest
    }'
}

# The games of a gamelist.xml: "rom<TAB>genre<TAB>players" (2: two or more).
# A game can have several genres: the most telling one, "Action" being the
# least. One that is not known here (another language) is left empty.
scraped_games() { # gamelist.xml, its folder under Roms
    GL_FOLDER=$2 awk '
    BEGIN { RS = "<"; OFS = "\t" }
    function genre(g) {
        g = tolower(g)
        if (g ~ /pinball/) return "pinball"
        if (g ~ /beat/) return "beat-em-up"
        if (g ~ /fight|versus/) return "fighting"
        if (g ~ /role|rpg/) return "rpg"
        if (g ~ /(^|[^a-z])(race|racing|driving)/) return "racing"
        if (g ~ /sport|hunting|fishing/) return "sports"
        if (g ~ /shoot/) return "shooter"
        if (g ~ /platform/) return "platform"
        if (g ~ /strategy/) return "strategy"
        if (g ~ /puzzle|thinking|quiz/) return "puzzle"
        if (g ~ /(^|[^a-z])(board|card|casino|gambling)/) return "board-card"
        if (g ~ /simulation/) return "simulation"
        if (g ~ /adventure/) return "adventure"
        if (g ~ /action/) return "action"
        return ""
    }
    /^game[ >]/ { path = kind = players = "" }
    /^path>/ {
        path = substr($0, 6)
        sub(/^\.\//, "", path)
        gsub(/&lt;/, "<", path)
        gsub(/&gt;/, ">", path)
        gsub(/&quot;/, "\"", path)
        gsub(/&apos;|&#0?39;/, "\047", path)
        gsub(/&amp;/, "\\&", path)
    }
    /^genre>/ { kind = genre(substr($0, 7)) }
    /^players>/ {
        c = split(substr($0, 9), number, /[^0-9]+/)
        for (i = 1; i <= c; i++)
            if (number[i] + 0 > players + 0)
                players = number[i] > 1 ? 2 : 1
    }
    /^\/game>/ && path != "" && kind players != "" { print ENVIRON["GL_FOLDER"] "/" path, kind, players }
    ' "$1"
}

# The consoles' games and what is known of them, in $WORK.db
gather_games() { # left-out file
    {
        echo "PRAGMA journal_mode = OFF;"
        echo "CREATE TABLE data_roms (id INTEGER PRIMARY KEY, disp TEXT, path TEXT, imgpath TEXT, type INTEGER, ppath TEXT, pinyin TEXT, cpinyin TEXT);"
        for config in "$SD"/Emu/*/config.json; do
            [ -f "$config" ] || continue
            console_sql "$config" "$1"
        done
        # rom: the path under Roms, which playActivity and gamelist.xml share
        echo "CREATE TABLE games (id INTEGER PRIMARY KEY, rom TEXT, folder TEXT);
INSERT INTO games SELECT id, rom, upper(substr(rom, 1, instr(rom, '/') - 1)) FROM
    (SELECT id, CASE WHEN instr(path, '/Roms/') THEN substr(path, instr(path, '/Roms/') + 6) END AS rom FROM data_roms);"
    } | "$SQL" -bail "$WORK.db" > /dev/null || return 1

    "$SQL" -bail -separator "$(printf '\t')" "$WORK.db" "SELECT g.id, ifnull(rom, path) FROM games g JOIN data_roms d ON d.id = g.id;" > "$WORK.roms" || return 1
    title_keys < "$WORK.roms" > "$WORK.keys" || return 1
    for gamelist in "$SD"/Roms/*/gamelist.xml; do
        [ -s "$gamelist" ] || continue
        folder=${gamelist%/*}
        scraped_games "$gamelist" "${folder##*/}"
    done > "$WORK.scraped"

    {
        echo "PRAGMA journal_mode = OFF;
CREATE TABLE keys (id INTEGER, step INTEGER, key TEXT);
CREATE TABLE scraped (rom TEXT, genre TEXT, players INTEGER);
CREATE TABLE genres (folder TEXT, key TEXT, genre TEXT, players INTEGER, PRIMARY KEY (folder, key)) WITHOUT ROWID;
BEGIN;
.mode tabs
.import '$WORK.keys' keys
.import '$WORK.scraped' scraped"
        [ -s "$GENRES" ] && echo ".import '$GENRES' genres"
        # The tables to look a console's games up in: its own, then its sisters
        echo "CREATE INDEX scraped_rom ON scraped (rom);
CREATE TABLE tables (folder TEXT, source TEXT, turn INTEGER);
INSERT INTO tables SELECT DISTINCT folder, folder, 0 FROM games;
INSERT INTO tables VALUES ('GB', 'GBC', 1), ('GBC', 'GB', 1), ('FC', 'FDS', 1), ('SGB', 'GB', 1), ('SGB', 'GBC', 2), ('VIDEOPAC', 'ODYSSEY', 1), ('MDHACKS', 'MD', 1);
CREATE INDEX tables_folder ON tables (folder);
CREATE TABLE hits AS SELECT k.id, step * 10 + turn AS rank, genre, players
    FROM keys k CROSS JOIN games g ON g.id = k.id CROSS JOIN tables t ON t.folder = g.folder CROSS JOIN genres n ON n.folder = source AND n.key = k.key
    WHERE step < 4;
CREATE TABLE by_name (id INTEGER PRIMARY KEY, genre TEXT, rank INTEGER);
INSERT INTO by_name SELECT id, genre, min(rank) FROM hits WHERE genre <> 'other' GROUP BY id;
CREATE TABLE players (id INTEGER PRIMARY KEY, players INTEGER, rank INTEGER);
INSERT INTO players SELECT id, players, min(rank) FROM hits GROUP BY id;"
        # The start of a title: only when all the titles it can be agree
        echo "INSERT INTO by_name SELECT id, genre, min(turn) FROM
    (SELECT k.id AS id, turn, min(genre) AS genre
     FROM keys k CROSS JOIN games g ON g.id = k.id CROSS JOIN tables t ON t.folder = g.folder CROSS JOIN genres n ON n.folder = source AND n.key >= k.key AND n.key < k.key || '~'
     WHERE step = 4 AND k.id NOT IN (SELECT id FROM by_name)
     GROUP BY k.id, turn HAVING min(genre) = max(genre) AND min(genre) <> 'other')
    GROUP BY id;
COMMIT;"
    } | "$SQL" -bail "$WORK.db" > /dev/null
}

# What the names say nothing of, by contents: the CRC of the file, looked up
# in genres-crc.tsv. Only the consoles in that table are read. A file is read
# once: its CRC stays in $CONTENTS ("rom<TAB>size<TAB>crc", one line for each
# file inside an archive). What does not fit in CRC_SECONDS goes to Other, and
# is read the next time. Failing here only leaves games in Other.
read_contents() {
    [ -s "$GENRES_CRC" ] || return 0
    tab=$(printf '\t')
    echo "PRAGMA journal_mode = OFF;
CREATE TABLE crcs (folder TEXT, crc TEXT, genre TEXT, players INTEGER, PRIMARY KEY (folder, crc)) WITHOUT ROWID;
BEGIN;
.mode tabs
.import '$GENRES_CRC' crcs
COMMIT;
.mode list
.output '$WORK.unknown'
SELECT DISTINCT rom FROM games g JOIN tables t ON t.folder = g.folder
    WHERE source IN (SELECT DISTINCT folder FROM crcs) AND id NOT IN (SELECT id FROM by_name) AND rom NOT IN (SELECT rom FROM scraped WHERE genre <> '');" |
        "$SQL" -bail "$WORK.db" > /dev/null || return 1
    [ -s "$WORK.unknown" ] || return 0

    (cd "$SD/Roms" && tr '\n' '\0' < "$WORK.unknown" | xargs -0 stat -c "%s$tab%n" 2> /dev/null) > "$WORK.sizes"
    touch "$CONTENTS"
    awk -F "$tab" 'FILENAME == ARGV[1] { size[$2] = $1; next } ($1 in size) && size[$1] == $2' "$WORK.sizes" "$CONTENTS" > "$CONTENTS.tmp"
    awk -F "$tab" 'FILENAME == ARGV[1] { known[$1] = 1; next } !($2 in known)' "$CONTENTS.tmp" "$WORK.sizes" > "$WORK.new"

    read -r start _ < /proc/uptime
    while IFS=$tab read -r size rom; do
        read -r now _ < /proc/uptime
        [ $((${now%.*} - ${start%.*})) -lt "$CRC_SECONDS" ] || break
        file=$SD/Roms/$rom
        case "$rom" in
            *.[zZ][iI][pP] | *.7[zZ])
                # kept in the archive: nothing is unpacked
                crcs=$("$SEVENZIP" l -slt "$file" 2> /dev/null < /dev/null | sed -n 's/^CRC = //p' | tr A-F a-f)
                ;;
            *)
                # a CD image: not in the table, and long to read
                [ "$size" -le 16777216 ] || continue
                # 512 bytes too many: a copier's header, not the game's
                if [ $((size % 1024)) -eq 512 ]; then
                    crcs=$(tail -c +513 "$file" | "$XCRC" /proc/self/fd/0)
                else
                    crcs=$("$XCRC" "$file" < /dev/null)
                fi
                ;;
        esac 2> /dev/null
        # xcrc's exit status is 0 even when it could not read the file
        for crc in $crcs; do
            case "$crc" in
                *[!0-9a-f]*) ;;
                ????????) printf '%s\t%s\t%s\n' "$rom" "$size" "$crc" ;;
            esac
        done
    done < "$WORK.new" >> "$CONTENTS.tmp"
    mv -f "$CONTENTS.tmp" "$CONTENTS"

    echo "PRAGMA journal_mode = OFF;
CREATE TABLE contents (rom TEXT, size INTEGER, crc TEXT);
CREATE INDEX games_rom ON games (rom);
BEGIN;
.mode tabs
.import '$CONTENTS' contents
CREATE TABLE by_contents AS SELECT g.id AS id, n.genre AS genre, n.players AS players, min(turn)
    FROM contents c CROSS JOIN games g ON g.rom = c.rom CROSS JOIN tables t ON t.folder = g.folder CROSS JOIN crcs n ON n.folder = source AND n.crc = c.crc
    GROUP BY g.id;
INSERT OR IGNORE INTO by_name SELECT id, genre, 0 FROM by_contents;
INSERT OR IGNORE INTO players SELECT id, players, 0 FROM by_contents;
COMMIT;" | "$SQL" -bail "$WORK.db" > /dev/null
}

# The folders and their games, from $WORK.db to the new list
write_list() { # new list
    {
        attach_plays
        echo "ATTACH '$(quoted "$WORK.db")' AS work;
CREATE TEMP TABLE folders (path TEXT, disp TEXT);
INSERT INTO folders VALUES ('2-players', '2 players'), ('action', 'Action'), ('adventure', 'Adventure'), ('beat-em-up', 'Beat ''em up'), ('board-card', 'Board and card'), ('fighting', 'Fighting'), ('other', 'Other'), ('pinball', 'Pinball'), ('platform', 'Platform'), ('puzzle', 'Puzzle'), ('racing', 'Racing'), ('rpg', 'RPG'), ('shooter', 'Shooter'), ('simulation', 'Simulation'), ('sports', 'Sports'), ('strategy', 'Strategy'), ('never-played', '~ Never played');
CREATE TEMP TABLE placed (id INTEGER, folder TEXT);
INSERT INTO placed SELECT id, coalesce((SELECT genre FROM scraped s WHERE s.rom = g.rom AND genre <> '' LIMIT 1), (SELECT genre FROM by_name b WHERE b.id = g.id), 'other') FROM games g;
INSERT INTO placed SELECT id, '2-players' FROM games g WHERE coalesce((SELECT players FROM scraped s WHERE s.rom = g.rom AND players <> '' LIMIT 1), (SELECT players FROM players p WHERE p.id = g.id), 1) > 1;
INSERT INTO placed SELECT id, 'never-played' FROM games g WHERE rom IS NOT NULL AND NOT $(played_sql g.rom);
BEGIN;
CREATE TABLE data_roms (id INTEGER PRIMARY KEY AUTOINCREMENT, disp TEXT NOT NULL, path TEXT NOT NULL, imgpath TEXT NOT NULL, type INTEGER DEFAULT 0, ppath TEXT NOT NULL, pinyin TEXT NOT NULL, cpinyin TEXT NOT NULL);
INSERT INTO data_roms (disp, path, imgpath, type, ppath, pinyin, cpinyin) SELECT disp, path, '', 1, '.', disp, '' FROM folders WHERE path IN (SELECT folder FROM placed);
INSERT INTO data_roms (disp, path, imgpath, type, ppath, pinyin, cpinyin) SELECT disp, path, imgpath, 0, folder, pinyin, cpinyin FROM placed JOIN work.data_roms d ON d.id = placed.id;
CREATE INDEX mainui_rom_browse ON data_roms (ppath, type DESC, disp COLLATE NOCASE);
CREATE TABLE never_played (rom TEXT, id INTEGER, PRIMARY KEY (rom, id)) WITHOUT ROWID;
INSERT INTO never_played SELECT substr(path, instr(path, '/Roms/') + 6), id FROM main.data_roms WHERE ppath = 'never-played' AND type = 0;
COMMIT;"
    } | "$SQL" -bail "$1" > /dev/null
}

# In place of all_games.sh's
build_list() {
    left_out=$RESULT.left
    tmp=$DB.tmp
    : > "$left_out"
    mkdir -p "${DB%/*}" && rm -f "$tmp" "$WORK".* &&
        gather_games "$left_out" && { read_contents || true; } && write_list "$tmp" &&
        count=$("$SQL" "$tmp" "$COUNT_SQL") && [ -n "$count" ]
    status=$?
    rm -f "$WORK".*
    if [ $status -ne 0 ]; then
        rm -f "$tmp" "$left_out"
        return 1
    fi
    { echo "$count"; cat "$left_out"; } > "$RESULT"
    rm -f "$left_out"
    if [ "$count" -eq 0 ]; then
        rm -f "$tmp"
        return 2
    fi
    # A journal left by a power cut in "played" is the old list's: SQLite would
    # apply it to the new one. Reading the old list applies it there, so that
    # list is whole if this is cut short too.
    [ -f "$DB-journal" ] && "$SQL" "$DB" "$COUNT_SQL" > /dev/null 2>&1
    rm -f "$DB-journal"
    mv -f "$tmp" "$DB" && sync
}

# The games played since the list was made leave "Never played", and its
# folder goes with the last one. One game, by its key, or all of them.
remove_played() { # [path under Roms]
    [ -s "$DB" ] && [ -s "$PLAYS" ] || return 0
    which=$(played_sql never_played.rom)
    [ -n "$1" ] && which="rom = '$(quoted "$1")' AND $which"
    {
        echo ".timeout 2000" # the play history may be being written (keymon)
        attach_plays
        echo "BEGIN;
DELETE FROM data_roms WHERE id IN (SELECT id FROM never_played WHERE $which);
DELETE FROM never_played WHERE $which;
DELETE FROM data_roms WHERE type = 1 AND path = 'never-played' AND NOT EXISTS (SELECT 1 FROM never_played);
COMMIT;"
    } | "$SQL" -bail "$DB" > /dev/null
}

# The folders' icons are <imgpath>/small/<short path>.png, for a MainUI that
# draws them; "imgpath" is in config.json. An entry made before there were any
# gets it; one set by hand is kept.
folder_pictures() {
    [ -f "$CONFIG" ] && ! grep -q '"imgpath"' "$CONFIG" || return 0
    pictures=$("$JQ" -r .imgpath "$TEMPLATE/config.json") && [ -n "$pictures" ] &&
        "$JQ" --arg p "$pictures" '.imgpath = $p' "$CONFIG" > "$CONFIG.tmp" &&
        [ -s "$CONFIG.tmp" ] && mv -f "$CONFIG.tmp" "$CONFIG" && return 0
    rm -f "$CONFIG.tmp"
}

case "$1" in
    played)
        case "$2" in */Roms/*) ;; *) exit 0 ;; esac
        is_shown || exit 0
        remove_played "${2#*/Roms/}"
        ;;
    on)
        remove_played
        folder_pictures
        all_games_main on
        ;;
    refresh)
        is_shown && folder_pictures
        all_games_main refresh
        ;;
    *)
        all_games_main "$@"
        ;;
esac
