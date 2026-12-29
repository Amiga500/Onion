#ifndef PLAY_ACTIVITY_DB_H
#define PLAY_ACTIVITY_DB_H

#include <dirent.h>
#include <libgen.h>
#include <limits.h>
#include <sqlite3/sqlite3.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "utils/file.h"
#include "utils/log.h"
#include "utils/str.h"

#include "./activity_stats.h"
#include "./cacheDB.h"
#include "./playActivitySql.h"

// Host tests point these at a temporary folder
#ifndef PLAY_ACTIVITY_DB_DIR
#define PLAY_ACTIVITY_DB_DIR "/mnt/SDCARD/Saves/CurrentProfile/play_activity/"
#define PLAY_ACTIVITY_DB_NEW_FILE PLAY_ACTIVITY_DB_DIR "play_activity_db.sqlite"
#endif
#ifndef ROMS_FOLDER
#define ROMS_FOLDER "/mnt/SDCARD/Roms"
#endif
#ifndef CMD_TO_RUN
#define CMD_TO_RUN "/mnt/SDCARD/.tmp_update/cmd_to_run.sh"
#endif
#define ROM_NOT_FOUND -1

typedef struct ROM ROM;
typedef struct PlayActivity PlayActivity;
typedef struct PlayActivities PlayActivities;

struct ROM {
    int id;
    char *type;
    char *name;
    char *file_path;
    char *image_path;
};
struct PlayActivity {
    ROM *rom;
    int play_count;
    int play_time_total;
    int play_time_average;
    char *first_played_at;
    char *last_played_at;
    ActivityStats stats; // its plays one by one (activity_stats.h)
    long long last_row;  // the newest row: the order the games were played in
};
// One row of the listed games, by game and in the order they were written
typedef struct ActivityRow {
    int entry; // its place in play_activity
    int play_time;
    time_t created_at; // 0: the total of the old format, no moment of its own
    bool resumed;
    long long rowid;
} ActivityRow;
struct PlayActivities {
    PlayActivity **play_activity;
    int count;
    int play_time_total;
    ActivityRow *rows;
    int row_count;
};

sqlite3 *play_activity_db = NULL;

void get_rom_image_path(char *rom_file, char *out_image_path)
{
    // A PICO-8 cart saved as .p8.png is its own picture.
    if (str_endsWith(rom_file, ".png")) {
        snprintf(out_image_path, STR_MAX, ROMS_FOLDER "/%s", rom_file);
        return;
    }

    // A plain .p8 cart is text. The PICO-8 emulators set MainUI's imgpath
    // to the ROM folder, so its picture is <cart>.png next to it; without
    // one, fall back to the Imgs folder like any other ROM (Onion's path).
    if (str_endsWith(rom_file, ".p8")) {
        snprintf(out_image_path, STR_MAX, ROMS_FOLDER "/%.*s.png",
                 (int)(strlen(rom_file) - strlen(".p8")), rom_file);
        if (is_file(out_image_path))
            return;
    }

    char *clean_rom_name = file_removeExtension(file_basename(rom_file));
    if (clean_rom_name == NULL)
        return;
    char rom_file_copy[PATH_MAX];
    strncpy(rom_file_copy, rom_file, sizeof(rom_file_copy) - 1);
    rom_file_copy[sizeof(rom_file_copy) - 1] = '\0';
    char *saveptr;
    char *rom_folder = strtok_r(rom_file_copy, "/", &saveptr);
    if (rom_folder == NULL)
        rom_folder = rom_file_copy;

    snprintf(out_image_path, STR_MAX, ROMS_FOLDER "/%s/Imgs/%s.png", rom_folder, clean_rom_name);
    free(clean_rom_name);
}

void play_activity_db_close()
{
    // _v2: if a statement were still alive, close once it is finalized
    // instead of failing with SQLITE_BUSY and leaking the connection.
    sqlite3_close_v2(play_activity_db);
    play_activity_db = NULL;
}

void play_activity_db_open(void)
{
    if (play_activity_db != NULL)
        return;

    mkdir(PLAY_ACTIVITY_DB_DIR, 0777);

    if (sqlite3_open(PLAY_ACTIVITY_DB_NEW_FILE, &play_activity_db) != SQLITE_OK) {
        printf("%s\n", sqlite3_errmsg(play_activity_db));
        play_activity_db_close();
        return;
    }

    // On every open, not only when the file was missing: sqlite3_open()
    // creates the file at once, so a first write that failed (card full,
    // power lost) left an empty file that never got its tables. IF NOT
    // EXISTS: nothing is ever dropped, and an existing table costs a lookup.
    sqlite3_exec(play_activity_db,
                 "CREATE TABLE IF NOT EXISTS rom(id INTEGER PRIMARY KEY, type TEXT, name TEXT, file_path TEXT, image_path TEXT, created_at INTEGER DEFAULT (strftime('%s', 'now')), updated_at INTEGER);"
                 "CREATE UNIQUE INDEX IF NOT EXISTS rom_id_index ON rom(id);",
                 NULL, NULL, NULL);
    sqlite3_exec(play_activity_db,
                 "CREATE TABLE IF NOT EXISTS play_activity(rom_id INTEGER, play_time INTEGER, created_at INTEGER DEFAULT (strftime('%s', 'now')), updated_at INTEGER, resumed INTEGER DEFAULT 0);"
                 "CREATE INDEX IF NOT EXISTS play_activity_rom_id_index ON play_activity(rom_id);",
                 NULL, NULL, NULL);

    // Games removed from the Activity Tracker's list: its plays up to
    // before_rowid are left out, kept in play_activity. Playing the game
    // again brings it back with the new plays (robcodedev, after
    // OnionUI/Onion#1430 by thomasklemenc). A table of its own: rom and
    // play_activity, read by older code too, are not changed.
    sqlite3_exec(play_activity_db,
                 "CREATE TABLE IF NOT EXISTS play_activity_hidden(rom_id INTEGER PRIMARY KEY, before_rowid INTEGER);",
                 NULL, NULL, NULL);

    // Wait instead of failing with SQLITE_BUSY when keymon, the game
    // switcher and runtime.sh touch the database at the same time.
    sqlite3_busy_timeout(play_activity_db, 2000);

    // TRUNCATE keeps the rollback journal file between transactions instead
    // of creating and deleting it every time (two FAT directory updates per
    // write saved). Durability is unchanged (synchronous stays FULL).
    sqlite3_exec(play_activity_db, "PRAGMA journal_mode=TRUNCATE;", NULL, NULL, NULL);

    // Every lookup is by file_path; without this index each one is a full
    // scan of the rom table. No-op once the index exists.
    sqlite3_exec(play_activity_db,
                 "CREATE INDEX IF NOT EXISTS rom_file_path_index ON rom(file_path);",
                 NULL, NULL, NULL);

    // play_activity gains a row on every game start and every resume from
    // sleep. stop_all (run synchronously before each suspend) looks up
    // open sessions (play_time IS NULL) and invalid ones (play_time < 0):
    // with this index both are lookups instead of full table scans.
    sqlite3_exec(play_activity_db,
                 "CREATE INDEX IF NOT EXISTS play_activity_play_time_index ON play_activity(play_time);",
                 NULL, NULL, NULL);

    // resumed (see playActivitySql.h) came later: add it to an existing
    // database. Fails, writing nothing, once the column is there.
    sqlite3_exec(play_activity_db, PLAY_ACTIVITY_ADD_RESUMED_SQL, NULL, NULL, NULL);
}

int play_activity_db_transaction(int (*exec_transaction)(void))
{
    int retval;
    play_activity_db_open();
    retval = exec_transaction();
    play_activity_db_close();
    return retval;
}

int play_activity_db_execute(char *sql)
{
    printf_debug("play_activity_db_execute(%s)\n", sql);
    play_activity_db_open();
    int rc = sqlite3_exec(play_activity_db, sql, NULL, NULL, NULL);
    play_activity_db_close();
    return rc;
}

sqlite3_stmt *play_activity_db_prepare(char *sql)
{
    printf_debug("play_activity_db_prepare(%s)\n", sql);
    if (play_activity_db == NULL) {
        printf("DB is not open");
        return NULL;
    }
    sqlite3_stmt *stmt = NULL;
    if (sqlite3_prepare_v2(play_activity_db, sql, -1, &stmt, NULL) != SQLITE_OK) {
        printf("%s: %s\n", sqlite3_errmsg(play_activity_db), sql);
    }
    return stmt;
}

int play_activity_get_total_play_time(void)
{
    int total_play_time = 0;
    char *sql =
        "SELECT SUM(play_time_total) FROM (SELECT SUM(play_time) AS play_time_total FROM play_activity GROUP BY rom_id) "
        "WHERE play_time_total > 60;";
    sqlite3_stmt *stmt;

    play_activity_db_open();
    stmt = play_activity_db_prepare(sql);

    if (stmt != NULL && sqlite3_step(stmt) == SQLITE_ROW) {
        total_play_time = sqlite3_column_int(stmt, 0);
    }

    sqlite3_finalize(stmt);
    play_activity_db_close();

    return total_play_time;
}

// The plays of the listed games, counted row by row (activity_stats.h).
// Without its rows an entry keeps one play with all its time.
static void _play_activity_read_stats(PlayActivities *pas)
{
    for (int i = 0; i < pas->count; i++) {
        PlayActivity *entry = pas->play_activity[i];
        memset(&entry->stats, 0, sizeof(entry->stats));
        entry->last_row = 0;
        entry->play_count = 1;
        entry->play_time_average = entry->play_time_total;
    }

    sqlite3_stmt *stmt = play_activity_db_prepare(
        "SELECT play_activity.rom_id, play_activity.play_time, IFNULL(play_activity.resumed, 0), "
        "       IFNULL(play_activity.created_at, 1), play_activity.ROWID "
        "FROM play_activity LEFT JOIN play_activity_hidden ON play_activity_hidden.rom_id = play_activity.rom_id "
        "WHERE play_activity.play_time IS NOT NULL "
        "      AND play_activity.ROWID > IFNULL(play_activity_hidden.before_rowid, 0) "
        "ORDER BY play_activity.rom_id, play_activity.ROWID;");
    PlayActivity *entry = NULL;
    int rom_id = ROM_NOT_FOUND, at = 0, room = 0;
    while (stmt != NULL && sqlite3_step(stmt) == SQLITE_ROW) {
        int id = sqlite3_column_int(stmt, 0);
        if (id != rom_id) {
            rom_id = id;
            entry = NULL;
            for (int i = 0; i < pas->count && entry == NULL; i++)
                if (pas->play_activity[i]->rom->id == id)
                    entry = pas->play_activity[at = i];
        }
        if (entry == NULL)
            continue; // not listed: a minute in all, or less
        activityStats_add(&entry->stats, sqlite3_column_int(stmt, 1),
                          sqlite3_column_int(stmt, 2) != 0, sqlite3_column_int64(stmt, 3) == 0);
        if (pas->row_count == room) {
            ActivityRow *more = (ActivityRow *)realloc(pas->rows, sizeof(ActivityRow) * (room ? room * 2 : 256));
            if (more != NULL) {
                pas->rows = more;
                room = room ? room * 2 : 256;
            }
        }
        if (pas->row_count < room)
            pas->rows[pas->row_count++] = (ActivityRow){at, sqlite3_column_int(stmt, 1), (time_t)sqlite3_column_int64(stmt, 3), sqlite3_column_int(stmt, 2) != 0, sqlite3_column_int64(stmt, 4)};
        entry->last_row = sqlite3_column_int64(stmt, 4);
    }
    sqlite3_finalize(stmt);

    for (int i = 0; i < pas->count; i++) {
        entry = pas->play_activity[i];
        activityStats_end(&entry->stats);
        if (entry->stats.plays > 0) {
            entry->play_count = entry->stats.plays;
            entry->play_time_average = entry->stats.plays_time / entry->stats.plays;
        }
    }
}

PlayActivities *play_activity_find_all(void)
{
    PlayActivities *play_activities = NULL;
    char *sql =
        "SELECT * FROM ("
        "    SELECT rom.id, rom.type, rom.name, rom.file_path, "
        "           SUM(play_activity.play_time) AS play_time_total, "
        "           datetime(MIN(play_activity.created_at), 'unixepoch') AS first_played_at, "
        "           datetime(MAX(play_activity.created_at), 'unixepoch') AS last_played_at "
        "    FROM rom LEFT JOIN play_activity_hidden ON play_activity_hidden.rom_id = rom.id "
        "    LEFT JOIN play_activity ON rom.id = play_activity.rom_id "
        "         AND play_activity.ROWID > IFNULL(play_activity_hidden.before_rowid, 0) "
        "    GROUP BY rom.id) "
        "WHERE play_time_total > 60 "
        "ORDER BY play_time_total DESC;";
    sqlite3_stmt *stmt;

    play_activity_db_open();

    stmt = play_activity_db_prepare(sql);

    // One pass over the results. The aggregate query (a GROUP BY over the
    // whole play history) used to run twice: once to count the rows, then
    // again after sqlite3_reset() to read them.
    play_activities = (PlayActivities *)malloc(sizeof(PlayActivities));
    if (play_activities == NULL) {
        sqlite3_finalize(stmt);
        play_activity_db_close();
        return NULL;
    }
    play_activities->count = 0;
    play_activities->play_time_total = 0;
    play_activities->play_activity = NULL;
    play_activities->rows = NULL;
    play_activities->row_count = 0;
    int capacity = 0;

    for (int i = 0; stmt != NULL; i++) {
        if (sqlite3_step(stmt) != SQLITE_ROW)
            break;

        if (i == capacity) {
            int new_capacity = capacity == 0 ? 64 : capacity * 2;
            PlayActivity **grown = (PlayActivity **)realloc(
                play_activities->play_activity, sizeof(PlayActivity *) * new_capacity);
            if (grown == NULL)
                break;
            play_activities->play_activity = grown;
            capacity = new_capacity;
        }
        play_activities->count = i; // entries [0, i) are complete

        PlayActivity *entry = play_activities->play_activity[i] = (PlayActivity *)malloc(sizeof(PlayActivity));
        if (entry == NULL) {
            play_activities->count = i;
            break;
        }
        ROM *rom = play_activities->play_activity[i]->rom = (ROM *)malloc(sizeof(ROM));
        if (rom == NULL) {
            free(entry);
            play_activities->play_activity[i] = NULL;
            play_activities->count = i;
            break;
        }
        entry->first_played_at = NULL;
        entry->last_played_at = NULL;
        rom->file_path = NULL;
        rom->image_path = NULL;

        rom->id = sqlite3_column_int(stmt, 0);
        const char *col_type = (const char *)sqlite3_column_text(stmt, 1);
        rom->type = strdup(col_type != NULL ? col_type : "");
        if (rom->type == NULL)
            rom->type = strdup("");
        const char *col_name = (const char *)sqlite3_column_text(stmt, 2);
        rom->name = strdup(col_name != NULL ? col_name : "");
        if (rom->name == NULL)
            rom->name = strdup("");
        const char *col_file_path = (const char *)sqlite3_column_text(stmt, 3);
        if (col_file_path != NULL) {
            rom->file_path = strdup(col_file_path);
            if (rom->file_path != NULL) {
                rom->image_path = malloc(STR_MAX * sizeof(char));
                if (rom->image_path != NULL) {
                    memset(rom->image_path, 0, STR_MAX);
                    get_rom_image_path(rom->file_path, rom->image_path);
                }
            }
        }

        entry->play_time_total = sqlite3_column_int(stmt, 4);
        const char *col_first_played = (const char *)sqlite3_column_text(stmt, 5);
        if (col_first_played != NULL) {
            entry->first_played_at = strdup(col_first_played);
        }
        const char *col_last_played = (const char *)sqlite3_column_text(stmt, 6);
        if (col_last_played != NULL) {
            entry->last_played_at = strdup(col_last_played);
        }

        play_activities->play_time_total += entry->play_time_total;
        play_activities->count = i + 1;
    }

    sqlite3_finalize(stmt);
    _play_activity_read_stats(play_activities);
    play_activity_db_close();

    return play_activities;
}

// Removes a game from the Activity Tracker's list: its plays so far are
// left out of the list and its total, not deleted.
bool play_activity_hide(int rom_id)
{
    char sql[160];
    snprintf(sql, sizeof(sql),
             "INSERT OR REPLACE INTO play_activity_hidden(rom_id, before_rowid) "
             "SELECT %d, IFNULL(MAX(ROWID), 0) FROM play_activity WHERE rom_id = %d;",
             rom_id, rom_id);
    play_activity_db_open();
    bool ok = play_activity_db != NULL &&
              sqlite3_exec(play_activity_db, sql, NULL, NULL, NULL) == SQLITE_OK;
    play_activity_db_close();
    return ok;
}

int play_activity_hidden_count(void)
{
    int count = 0;
    play_activity_db_open();
    sqlite3_stmt *stmt = play_activity_db_prepare("SELECT COUNT(*) FROM play_activity_hidden;");
    if (stmt != NULL && sqlite3_step(stmt) == SQLITE_ROW)
        count = sqlite3_column_int(stmt, 0);
    sqlite3_finalize(stmt);
    play_activity_db_close();
    return count;
}

// Every removed game back in the list, with all its plays
bool play_activity_unhide_all(void)
{
    play_activity_db_open();
    bool ok = play_activity_db != NULL &&
              sqlite3_exec(play_activity_db, "DELETE FROM play_activity_hidden;", NULL, NULL, NULL) == SQLITE_OK;
    play_activity_db_close();
    return ok;
}

void free_play_activities(PlayActivities *pa_ptr)
{
    if (pa_ptr == NULL)
        return;
    for (int i = 0; i < pa_ptr->count; i++) {
        free(pa_ptr->play_activity[i]->first_played_at);
        free(pa_ptr->play_activity[i]->last_played_at);
        // Free ROM structure fields before freeing the structure itself
        if (pa_ptr->play_activity[i]->rom != NULL) {
            free(pa_ptr->play_activity[i]->rom->type);
            free(pa_ptr->play_activity[i]->rom->name);
            free(pa_ptr->play_activity[i]->rom->file_path);
            free(pa_ptr->play_activity[i]->rom->image_path);
            free(pa_ptr->play_activity[i]->rom);
        }
        free(pa_ptr->play_activity[i]);
    }
    free(pa_ptr->play_activity);
    free(pa_ptr->rows);
    free(pa_ptr);
}

void __ensure_rel_path(char *rel_path, const char *rom_path)
{
    if (!file_path_relative_to(rel_path, ROMS_FOLDER, rom_path)) {
        if (strstr(rom_path, "../../Roms/") != NULL) {
            char *dup = strdup((const char *)rom_path);
            if (dup == NULL) {
                strncpy(rel_path, rom_path, PATH_MAX - 1);
                rel_path[PATH_MAX - 1] = '\0';
                return;
            }
            char *tail = str_split(dup, "../../Roms/");
            strncpy(rel_path, tail != NULL ? tail : rom_path, PATH_MAX - 1);
            rel_path[PATH_MAX - 1] = '\0';
            free(dup);
        }
        else {
            char *temp = strdup((const char *)rom_path);
            if (temp == NULL) {
                strncpy(rel_path, rom_path, PATH_MAX - 1);
                rel_path[PATH_MAX - 1] = '\0';
                return;
            }
            char *replaced = str_replace(temp, "/mnt/SDCARD/Roms/", "");
            free(temp);
            strncpy(rel_path, replaced ? replaced : (const char *)rom_path, PATH_MAX - 1);
            rel_path[PATH_MAX - 1] = '\0';
            free(replaced);
        }
    }
}

int __db_insert_rom(const char *rom_type, const char *rom_name, const char *file_path, const char *image_path)
{
    int rom_id = ROM_NOT_FOUND;

    char rel_path[PATH_MAX];
    __ensure_rel_path(rel_path, file_path);

    char *sql = sqlite3_mprintf("INSERT INTO rom(type, name, file_path, image_path) VALUES(%Q, %Q, %Q, %Q);",
                                rom_type, rom_name, rel_path, image_path);
    sqlite3_exec(play_activity_db, sql, NULL, NULL, NULL);
    sqlite3_free(sql);

    sqlite3_stmt *stmt = play_activity_db_prepare("SELECT id FROM rom WHERE ROWID = last_insert_rowid()");
    if (stmt != NULL && sqlite3_step(stmt) == SQLITE_ROW) {
        rom_id = sqlite3_column_int(stmt, 0);
    }
    sqlite3_finalize(stmt);

    return rom_id;
}

int __db_insert_rom_from_cache(CacheDBItem *cache_db_item)
{
    return __db_insert_rom(cache_db_item->cache_path, cache_db_item->name, cache_db_item->path, cache_db_item->imgpath);
}

void __db_update_rom(int rom_id, const char *rom_type, const char *rom_name, const char *file_path, const char *image_path)
{
    char rel_path[PATH_MAX];
    __ensure_rel_path(rel_path, file_path);

    char *sql = sqlite3_mprintf("UPDATE rom SET type = %Q, name = %Q, file_path = %Q, image_path = %Q WHERE id = %d;",
                                rom_type, rom_name, rel_path, image_path, rom_id);
    sqlite3_exec(play_activity_db, sql, NULL, NULL, NULL);
    sqlite3_free(sql);
}

void __db_update_rom_from_cache(int rom_id, CacheDBItem *cache_db_item)
{
    __db_update_rom(rom_id, cache_db_item->cache_path, cache_db_item->name, cache_db_item->path, cache_db_item->imgpath);
}

int __db_get_orphan_rom_id(const char *rom_path)
{
    int rom_id = ROM_NOT_FOUND;
    char *_file_name = strdup(rom_path);
    if (_file_name == NULL)
        return ROM_NOT_FOUND;
    char *file_name = basename(_file_name);
    char *rom_name = file_removeExtension(file_name);
    if (rom_name == NULL) {
        free(_file_name);
        return ROM_NOT_FOUND;
    }

    char *sql = sqlite3_mprintf("SELECT id FROM rom WHERE (name=%Q OR name=%Q) AND type='ORPHAN' LIMIT 1;", rom_name, file_name);
    sqlite3_stmt *stmt = play_activity_db_prepare(sql);
    sqlite3_free(sql);
    free(rom_name);
    free(_file_name);

    if (stmt != NULL && sqlite3_step(stmt) == SQLITE_ROW) {
        rom_id = sqlite3_column_int(stmt, 0);
    }

    sqlite3_finalize(stmt);

    return rom_id;
}

int __db_get_rom_id_by_path(const char *rom_path)
{
    int rom_id = ROM_NOT_FOUND;

    char rel_path[PATH_MAX];
    __ensure_rel_path(rel_path, rom_path);

    char *sql = sqlite3_mprintf("SELECT id FROM rom WHERE file_path=%Q LIMIT 1;", rel_path);
    sqlite3_stmt *stmt = play_activity_db_prepare(sql);
    sqlite3_free(sql);

    if (stmt != NULL && sqlite3_step(stmt) == SQLITE_ROW) {
        rom_id = sqlite3_column_int(stmt, 0);
    }

    sqlite3_finalize(stmt);

    return rom_id;
}

// A row created while the MainUI cache was unavailable has an empty type
// and/or name. Only those rows need a refresh from the cache database.
bool __db_rom_needs_cache_refresh(int rom_id)
{
    bool needs_refresh = true;

    char *sql = sqlite3_mprintf("SELECT type, name FROM rom WHERE id = %d LIMIT 1;", rom_id);
    sqlite3_stmt *stmt = play_activity_db_prepare(sql);
    sqlite3_free(sql);

    if (stmt != NULL && sqlite3_step(stmt) == SQLITE_ROW) {
        const unsigned char *type = sqlite3_column_text(stmt, 0);
        const unsigned char *name = sqlite3_column_text(stmt, 1);
        needs_refresh = type == NULL || type[0] == '\0' ||
                        name == NULL || name[0] == '\0';
    }

    sqlite3_finalize(stmt);
    return needs_refresh;
}

int __db_rom_find_by_file_path(const char *rom_path, bool create_or_update)
{
    printf_debug("rom_find_by_file_path('%s')\n", rom_path);

    bool update_orphan = false;
    int rom_id = __db_get_rom_id_by_path(rom_path);

    if (rom_id == ROM_NOT_FOUND) {
        rom_id = __db_get_orphan_rom_id(rom_path);
        if (rom_id != ROM_NOT_FOUND) {
            update_orphan = true;
        }
    }
    else if (create_or_update && __db_rom_needs_cache_refresh(rom_id)) {
        // Known ROMs already carry the cache metadata: skip the cache query
        // (a LIKE '%...' full scan of the MainUI cache) on every launch.
        CacheDBItem *cache_db_item = cache_db_find(rom_path);
        if (cache_db_item != NULL) {
            __db_update_rom_from_cache(rom_id, cache_db_item);
            free(cache_db_item);
        }
    }

    if (update_orphan) {
        CacheDBItem *cache_db_item = cache_db_find(rom_path);

        if (cache_db_item != NULL) {
            __db_update_rom_from_cache(rom_id, cache_db_item);
            free(cache_db_item);
        }
        else {
            char *rom_name = file_removeExtension(file_basename(rom_path));
            __db_update_rom(rom_id, "", rom_name != NULL ? rom_name : "", rom_path, "");
            free(rom_name);
        }
    }
    else if (rom_id == ROM_NOT_FOUND && create_or_update) {
        CacheDBItem *cache_db_item = cache_db_find(rom_path);

        if (cache_db_item != NULL) {
            rom_id = __db_insert_rom_from_cache(cache_db_item);
            free(cache_db_item);
        }
        else {
            char *rom_name = file_removeExtension(file_basename(rom_path));
            rom_id = __db_insert_rom("", rom_name != NULL ? rom_name : "", rom_path, "");
            free(rom_name);
        }
    }

    return rom_id;
}

int play_activity_transaction_rom_find_by_file_path(const char *rom_path, bool create_or_update)
{
    int retval;
    play_activity_db_open();
    retval = __db_rom_find_by_file_path(rom_path, create_or_update);
    play_activity_db_close();
    return retval;
}

int play_activity_get_play_time(const char *rom_path)
{
    int play_time = 0;
    play_activity_db_open();
    int rom_id = __db_rom_find_by_file_path(rom_path, false);
    if (rom_id != ROM_NOT_FOUND) {
        char *sql = sqlite3_mprintf("SELECT SUM(play_time) FROM play_activity WHERE rom_id = %d;", rom_id);
        sqlite3_stmt *stmt = play_activity_db_prepare(sql);
        sqlite3_free(sql);
        if (stmt != NULL && sqlite3_step(stmt) == SQLITE_ROW) {
            play_time = sqlite3_column_int(stmt, 0);
        }
        sqlite3_finalize(stmt);
    }
    play_activity_db_close();
    return play_time;
}

// runtime.sh writes the $ and the ` of a path as \$ and \`: the name of the
// game, in the database too, has no such backslash.
static void _unescape_rom_path(char *path)
{
    char *to = path;
    for (const char *from = path; *from != '\0'; from++) {
        if (from[0] == '\\' && (from[1] == '$' || from[1] == '`'))
            continue;
        *to++ = *from;
    }
    *to = '\0';
}

bool _get_active_rom_path(char *rom_path_out)
{
    char *ptr;
    char cmd[PATH_MAX + STR_MAX];

    if (!file_read_line(CMD_TO_RUN, cmd, sizeof(cmd))) {
        return false;
    }

    if ((ptr = strrchr(cmd, '"')) != NULL) {
        *ptr = '\0';
    }

    if ((ptr = strrchr(cmd, '"')) != NULL) {
        _unescape_rom_path(ptr + 1);
        strncpy(rom_path_out, ptr + 1, STR_MAX - 1);
        rom_path_out[STR_MAX - 1] = '\0';
        return true;
    }

    return false;
}

int __db_get_active_closed_activity(void)
{
    int rom_id = ROM_NOT_FOUND;

    char rom_path[STR_MAX];
    if (!_get_active_rom_path(rom_path)) {
        return ROM_NOT_FOUND;
    }

    printf_debug("Last closed active rom: %s\n", rom_path);

    if ((rom_id = __db_rom_find_by_file_path(rom_path, false)) == ROM_NOT_FOUND) {
        return ROM_NOT_FOUND;
    }

    char *sql = sqlite3_mprintf("SELECT * FROM play_activity WHERE rom_id = %d AND play_time IS NULL;", rom_id);
    sqlite3_stmt *stmt = play_activity_db_prepare(sql);

    if (stmt != NULL && sqlite3_step(stmt) == SQLITE_ROW) {
        // Activity is not closed
        rom_id = ROM_NOT_FOUND;
    }

    sqlite3_free(sql);
    sqlite3_finalize(stmt);

    return rom_id;
}

void play_activity_start(char *rom_file_path)
{
    printf_debug("\n:: play_activity_start(%s)\n", rom_file_path);
    play_activity_db_open();
    int rom_id = __db_rom_find_by_file_path(rom_file_path, true);
    if (rom_id == ROM_NOT_FOUND) {
        play_activity_db_close();
        exit(1);
    }
    char *sql = sqlite3_mprintf("INSERT INTO play_activity(rom_id) VALUES(%d);", rom_id);
    sqlite3_exec(play_activity_db, sql, NULL, NULL, NULL);
    sqlite3_free(sql);
    play_activity_db_close();
}

void play_activity_resume(void)
{
    print_debug("\n:: play_activity_resume()");
    play_activity_db_open();
    int rom_id = __db_get_active_closed_activity();
    if (rom_id == ROM_NOT_FOUND) {
        play_activity_db_close();
        printf("Error: no active rom\n");
        exit(1);
    }
    // The same play continues: a row for its time, not a new play (#340)
    char *sql = sqlite3_mprintf(PLAY_ACTIVITY_RESUME_FMT, rom_id);
    sqlite3_exec(play_activity_db, sql, NULL, NULL, NULL);
    sqlite3_free(sql);
    play_activity_db_close();
}

// A single session only spans continuous play: stop_all closes it before
// every suspend. Anything longer than a day (or negative) comes from a clock
// jump during the session (e.g. the time being set from 1970 by network
// time sync) and would add decades to the play time: such sessions are
// discarded, like negative ones already were. Only the session being closed
// is checked: stored rows, such as play times imported from the old format
// (one row per game with its total), are never removed for their length.
// (The statements are in playActivitySql.h, included at the top.)

void play_activity_stop(char *rom_file_path)
{
    printf_debug("\n:: play_activity_stop(%s)\n", rom_file_path);
    play_activity_db_open();
    int rom_id = __db_rom_find_by_file_path(rom_file_path, false);
    if (rom_id == ROM_NOT_FOUND) {
        play_activity_db_close();
        exit(1);
    }
    char *sql = sqlite3_mprintf(PLAY_ACTIVITY_CLOSE_ROM_FMT, rom_id, rom_id, rom_id);
    sqlite3_exec(play_activity_db, sql, NULL, NULL, NULL);
    sqlite3_free(sql);
    play_activity_db_close();
}

void play_activity_stop_all(void)
{
    print_debug("\n:: play_activity_stop_all()");
    play_activity_db_open();
    // One transaction for both statements: one journal/fsync cycle instead
    // of two, on the path that runs before every suspend.
    sqlite3_exec(play_activity_db,
                 PLAY_ACTIVITY_CLOSE_ALL_SQL,
                 NULL, NULL, NULL);
    play_activity_db_close();
}

// Run by batmon every few minutes of a game: a power loss then costs the
// last minutes, not the whole play. The session stays open.
void play_activity_checkpoint(void)
{
    print_debug("\n:: play_activity_checkpoint()");
    play_activity_db_open();
    sqlite3_exec(play_activity_db, PLAY_ACTIVITY_CHECKPOINT_SQL, NULL, NULL, NULL);
    play_activity_db_close();
}

void play_activity_drop_open(void)
{
    print_debug("\n:: play_activity_drop_open()");
    play_activity_db_open();
    sqlite3_exec(play_activity_db, PLAY_ACTIVITY_DROP_OPEN_SQL, NULL, NULL, NULL);
    play_activity_db_close();
}

void play_activity_fix_paths(void)
{
    print_debug("\n:: play_activity_fix_paths()");
    play_activity_db_open();
    sqlite3_stmt *stmt = play_activity_db_prepare("SELECT id, file_path FROM rom WHERE file_path LIKE '/mnt/SDCARD/%%';");

    while (stmt != NULL && sqlite3_step(stmt) == SQLITE_ROW) {
        int rom_id = sqlite3_column_int(stmt, 0);
        char file_path[PATH_MAX];
        const char *col_file_path = (const char *)sqlite3_column_text(stmt, 1);
        strncpy(file_path, col_file_path != NULL ? col_file_path : "", sizeof(file_path) - 1);
        file_path[sizeof(file_path) - 1] = '\0';

        if (strlen(file_path) == 0) {
            continue;
        }

        char cache_path[PATH_MAX];
        char cache_name[STR_MAX];
        int cache_version = cache_get_path(cache_path, sizeof(cache_path), cache_name, file_path);

        char rel_path[PATH_MAX];
        __ensure_rel_path(rel_path, file_path);

        char *sql;
        if (cache_version == CACHE_NOT_FOUND) {
            sql = sqlite3_mprintf("UPDATE rom SET file_path = %Q WHERE id = %d;", rel_path, rom_id);
        }
        else {
            sql = sqlite3_mprintf("UPDATE rom SET file_path = %Q, type = %Q WHERE id = %d;", rel_path, cache_path, rom_id);
        }
        printf_debug("%s\n", sql);
        sqlite3_exec(play_activity_db, sql, NULL, NULL, NULL);
        sqlite3_free(sql);
    }

    sqlite3_finalize(stmt);
    play_activity_db_close();
}

void play_activity_list_all(void)
{
    print_debug("\n:: play_activity_list_all()");
    int total_play_time = play_activity_get_total_play_time();
    PlayActivities *pas = play_activity_find_all();
    if (pas == NULL) {
        printf("\nNo play activity data found.\n");
        return;
    }

    printf("\n");

    for (int i = 0; i < pas->count; i++) {
        PlayActivity *entry = pas->play_activity[i];
        ROM *rom = entry->rom;
        char rom_name[STR_MAX];
        file_cleanName(rom_name, rom->name);
        char play_time[STR_MAX];
        str_serializeTime(play_time, entry->play_time_total);
        printf("%03d: %s (%s) [%s]\n", i + 1, rom_name, play_time, rom->type);
    }

    char total_str[25];
    str_serializeTime(total_str, total_play_time);
    printf("\nTotal: %s\n", total_str);

    free_play_activities(pas);
}

#endif // PLAY_ACTIVITY_DB_H
