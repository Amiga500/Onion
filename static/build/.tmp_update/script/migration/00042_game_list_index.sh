#!/bin/sh
# Open MainUI browses a game list with the index mainui_rom_browse, which it
# creates only when it builds the list (Refresh roms, a new console). The
# lists kept from Onion (Roms/<folder>/<folder>_cache6.db: an update keeps
# them) have none, and every page of a large list sorted its whole table:
# browsing was slower than on a new card. The index is added once here, as
# Open MainUI makes it (case-insensitive unless .romListCaseSensitiveSort is
# set), on a copy that replaces the list only when complete: a power cut
# leaves the list as it was. The copy is named as Open MainUI's own builds
# (<list>.building.*), so Open MainUI removes one left over.
# A list with a journal or a deletion in progress is Open MainUI's to repair:
# left alone.

SD=${SD:-/mnt/SDCARD}
SQL=${SQL:-$SD/.tmp_update/bin/sqlite3}

[ -x "$SQL" ] || exit 0

collate=" COLLATE NOCASE"
[ -e "$SD/.tmp_update/config/.romListCaseSensitiveSort" ] && collate=""

for db in "$SD"/Roms/*/*_cache6.db; do
    [ -f "$db" ] || continue
    name=${db##*/}
    name=${name%_cache6.db}
    case "$name" in
        *[\"\']* | "") continue ;;
    esac
    for busy in "$db"-*; do
        [ -e "$busy" ] && continue 2
    done
    table="${name}_roms"
    state=$("$SQL" "$db" "SELECT (SELECT count(*) FROM sqlite_master WHERE type = 'table' AND name = '$table') || ' ' || (SELECT count(*) FROM sqlite_master WHERE type = 'index' AND name = 'mainui_rom_browse');" 2> /dev/null) || continue
    [ "$state" = "1 0" ] || continue
    tmp="$db.building.index"
    rm -f "$tmp"
    if cp "$db" "$tmp" &&
        "$SQL" -bail "$tmp" "PRAGMA journal_mode = OFF; CREATE INDEX mainui_rom_browse ON \"$table\" (ppath,type DESC,disp$collate);" > /dev/null 2>&1 &&
        sync; then
        mv -f "$tmp" "$db"
    else
        rm -f "$tmp"
    fi
done
sync
exit 0
