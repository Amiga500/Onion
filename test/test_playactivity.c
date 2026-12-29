/**
 * @file test_playactivity.c
 * @brief Unit tests for src/playActivity/playActivityDB.h, the production
 *        header, on a real SQLite database in /tmp/<pid>.
 *
 * _get_active_rom_path() reads cmd_to_run.sh (it was tested on a copy that
 * took a string). The database functions (start, stop, stop_all, resume,
 * drop_open) ran in no test before: the SQLite stand-in failed every call.
 *
 * Build and run: make -f Makefile.unit test_playactivity
 */

#include "onion_test.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static char dir[] = "/tmp/onion_test_pa_XXXXXX";
static char cmd_to_run[96], db_dir[96], db_file[128], rom[128];
#define CMD_TO_RUN cmd_to_run
#define PLAY_ACTIVITY_DB_DIR db_dir
#define PLAY_ACTIVITY_DB_NEW_FILE db_file

#include "utils/file.h"
#include "utils/log.h"
#include "utils/str.h"
#include "../src/playActivity/playActivityDB.h"

static void write_cmd(const char *line)
{
    FILE *fp = fopen(cmd_to_run, "w");
    fputs(line, fp);
    fclose(fp);
}

/* Rows of play_activity matching WHERE, -1 when the table cannot be read */
static int rows(const char *where)
{
    sqlite3 *db;
    sqlite3_stmt *stmt;
    char sql[256];
    int n = -1;
    if (sqlite3_open(db_file, &db) != SQLITE_OK)
        return -1;
    snprintf(sql, sizeof(sql), "SELECT COUNT(*) FROM play_activity WHERE %s;", where);
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, NULL) == SQLITE_OK) {
        if (sqlite3_step(stmt) == SQLITE_ROW)
            n = sqlite3_column_int(stmt, 0);
        sqlite3_finalize(stmt);
    }
    sqlite3_close(db);
    return n;
}

static void fresh_db(void)
{
    remove(db_file);
}

/* ---- _get_active_rom_path ---- */

TEST(get_active_rom_path_standard) {
    char rom_path[STR_MAX] = "";
    write_cmd("LD_PRELOAD=/mnt/SDCARD/miyoo/lib/libpadsp.so \"/mnt/SDCARD/Emu/GBA/launch.sh\" \"/mnt/SDCARD/Roms/GBA/game.gba\"\n");
    ASSERT_TRUE(_get_active_rom_path(rom_path));
    ASSERT_STREQ(rom_path, "/mnt/SDCARD/Roms/GBA/game.gba");
}

/* As runtime.sh writes them ("Handle dollar sign"): the time after a standby
 * went to no game. */
TEST(get_active_rom_path_escaped) {
    char rom_path[STR_MAX] = "";
    write_cmd("LD_PRELOAD=/x.so \"/mnt/SDCARD/Emu/GBA/launch.sh\" \"/mnt/SDCARD/Roms/GBA/Ca\\$h `n \\`Go\\` \\$1.gba\"\n");
    ASSERT_TRUE(_get_active_rom_path(rom_path));
    ASSERT_STREQ(rom_path, "/mnt/SDCARD/Roms/GBA/Ca$h `n `Go` $1.gba");
}

TEST(resume_finds_a_game_with_a_dollar) {
    fresh_db();
    char with[] = "/mnt/SDCARD/Roms/GBA/Ca$h.gba";
    play_activity_start(with);
    play_activity_stop_all();
    write_cmd("LD_PRELOAD=/x.so \"/mnt/SDCARD/Emu/GBA/launch.sh\" \"/mnt/SDCARD/Roms/GBA/Ca\\$h.gba\"\n");
    play_activity_db_open();
    int found = __db_get_active_closed_activity();
    play_activity_db_close();
    ASSERT_NE(found, ROM_NOT_FOUND);
}

TEST(get_active_rom_path_no_quotes) {
    char rom_path[STR_MAX] = "";
    write_cmd("no quotes here\n");
    ASSERT_FALSE(_get_active_rom_path(rom_path));
}

TEST(get_active_rom_path_empty) {
    char rom_path[STR_MAX] = "";
    write_cmd("");
    ASSERT_FALSE(_get_active_rom_path(rom_path));
}

TEST(get_active_rom_path_no_file) {
    char rom_path[STR_MAX] = "";
    remove(cmd_to_run);
    ASSERT_FALSE(_get_active_rom_path(rom_path));
}

/* ---- the database ---- */

TEST(start_then_stop_records_one_session) {
    fresh_db();
    play_activity_start(rom);
    ASSERT_EQ(rows("play_time IS NULL"), 1);
    play_activity_stop(rom);
    ASSERT_EQ(rows("play_time IS NULL"), 0);
    ASSERT_EQ(rows("play_time >= 0"), 1);
}

/* An empty database file (a first write that failed) gets its tables. */
TEST(empty_database_file_gets_tables) {
    fresh_db();
    fclose(fopen(db_file, "w"));
    play_activity_start(rom);
    ASSERT_EQ(rows("1"), 1);
    play_activity_stop_all();
}

/* Standby: stop_all closes the session, resume adds a row for the same play. */
TEST(stop_all_then_resume_continues_the_play) {
    char line[STR_MAX * 2];
    fresh_db();
    snprintf(line, sizeof(line), "LD_PRELOAD=x \"/mnt/SDCARD/Emu/GBA/launch.sh\" \"%s\"\n", rom);
    write_cmd(line);
    play_activity_start(rom);
    play_activity_stop_all();
    ASSERT_EQ(rows("play_time IS NULL"), 0);
    play_activity_resume();
    ASSERT_EQ(rows("play_time IS NULL AND resumed = 1"), 1);
    play_activity_stop(rom);
    ASSERT_EQ(rows("1"), 2);
    ASSERT_EQ(rows("resumed = 1"), 1);
}

/* Boot after a power loss: an open session is dropped, closed ones stay. */
TEST(drop_open_keeps_closed_sessions) {
    fresh_db();
    play_activity_start(rom);
    play_activity_stop(rom);
    play_activity_start(rom);
    play_activity_drop_open();
    ASSERT_EQ(rows("play_time IS NULL"), 0);
    ASSERT_EQ(rows("1"), 1);
}

/* ---- Activity Tracker: removing a game from the list (robcodedev, from
 * OnionUI/Onion#1430 by thomasklemenc) ---- */

static void sql(const char *statement)
{
    sqlite3 *db;
    if (sqlite3_open(db_file, &db) != SQLITE_OK)
        return;
    sqlite3_exec(db, statement, NULL, NULL, NULL);
    sqlite3_close(db);
}

/* Tetris 15 min in two plays, Zelda 20 min */
static void two_games(void)
{
    fresh_db();
    play_activity_db_open(); /* the tables */
    play_activity_db_close();
    sql("INSERT INTO rom(id, type, name, file_path) VALUES(1, 'GB', 'Tetris', 'Roms/GB/Tetris.gb');"
        "INSERT INTO rom(id, type, name, file_path) VALUES(2, 'GB', 'Zelda', 'Roms/GB/Zelda.gb');"
        "INSERT INTO play_activity(rom_id, play_time) VALUES(1, 600);"
        "INSERT INTO play_activity(rom_id, play_time) VALUES(1, 300);"
        "INSERT INTO play_activity(rom_id, play_time) VALUES(2, 1200);");
}

static int listed_time(PlayActivities *pa, const char *name)
{
    for (int i = 0; i < pa->count; i++)
        if (strcmp(pa->play_activity[i]->rom->name, name) == 0)
            return pa->play_activity[i]->play_time_total;
    return -1;
}

TEST(removed_game_leaves_the_list_and_the_total) {
    PlayActivities *pa;
    two_games();
    pa = play_activity_find_all();
    ASSERT_EQ(pa->count, 2);
    ASSERT_EQ(pa->play_time_total, 2100);
    free_play_activities(pa);

    ASSERT_TRUE(play_activity_hide(1));
    ASSERT_EQ(play_activity_hidden_count(), 1);
    pa = play_activity_find_all();
    ASSERT_EQ(pa->count, 1);
    ASSERT_EQ(listed_time(pa, "Tetris"), -1);
    ASSERT_EQ(listed_time(pa, "Zelda"), 1200);
    ASSERT_EQ(pa->play_time_total, 1200);
    free_play_activities(pa);
    /* nothing deleted: the play time is kept */
    ASSERT_EQ(rows("1"), 3);
    ASSERT_EQ(play_activity_get_play_time("Roms/GB/Tetris.gb") >= 0, 1);
}

TEST(removed_game_comes_back_with_its_new_plays_only) {
    PlayActivities *pa;
    two_games();
    ASSERT_TRUE(play_activity_hide(1));
    sql("INSERT INTO play_activity(rom_id, play_time) VALUES(1, 120);");
    pa = play_activity_find_all();
    ASSERT_EQ(pa->count, 2);
    ASSERT_EQ(listed_time(pa, "Tetris"), 120);
    for (int i = 0; i < pa->count; i++)
        if (strcmp(pa->play_activity[i]->rom->name, "Tetris") == 0)
            ASSERT_EQ(pa->play_activity[i]->play_count, 1);
    free_play_activities(pa);
    /* removed again: the new play goes too */
    ASSERT_TRUE(play_activity_hide(1));
    pa = play_activity_find_all();
    ASSERT_EQ(pa->count, 1);
    free_play_activities(pa);
}

/* The plays of the list: with the pauses of #340, without a game opened for
 * a few seconds, whose time still counts. */
TEST(the_list_counts_real_plays) {
    PlayActivities *pa;
    two_games();
    sql("INSERT INTO play_activity(rom_id, play_time) VALUES(1, 5);"
        "INSERT INTO play_activity(rom_id, play_time) VALUES(1, 40);"
        "INSERT INTO play_activity(rom_id, play_time, resumed) VALUES(1, 500, 1);"
        "INSERT INTO play_activity(rom_id, play_time) VALUES(1, 7);");
    pa = play_activity_find_all();
    ASSERT_EQ(pa->count, 2);
    for (int i = 0; i < pa->count; i++) {
        PlayActivity *entry = pa->play_activity[i];
        if (strcmp(entry->rom->name, "Tetris") != 0)
            continue;
        ASSERT_EQ(entry->play_count, 3);
        ASSERT_EQ(entry->play_time_total, 1452);
        ASSERT_EQ(entry->play_time_average, 480);
        ASSERT_EQ(entry->stats.longest, 600);
        ASSERT_EQ(entry->stats.last, 540);
        ASSERT_EQ((int)entry->last_row, 7);
    }
    free_play_activities(pa);
}

TEST(restore_brings_every_removed_game_back_whole) {
    PlayActivities *pa;
    two_games();
    ASSERT_TRUE(play_activity_hide(1));
    ASSERT_TRUE(play_activity_hide(2));
    ASSERT_EQ(play_activity_hidden_count(), 2);
    pa = play_activity_find_all();
    ASSERT_EQ(pa->count, 0);
    free_play_activities(pa);

    ASSERT_TRUE(play_activity_unhide_all());
    ASSERT_EQ(play_activity_hidden_count(), 0);
    pa = play_activity_find_all();
    ASSERT_EQ(pa->count, 2);
    ASSERT_EQ(listed_time(pa, "Tetris"), 900);
    ASSERT_EQ(pa->play_time_total, 2100);
    free_play_activities(pa);
}

/* A database from before: no table of removed games yet */
TEST(older_database_gets_the_table) {
    two_games();
    sql("DROP TABLE IF EXISTS play_activity_hidden;");
    ASSERT_EQ(play_activity_hidden_count(), 0);
    ASSERT_TRUE(play_activity_hide(2));
    ASSERT_EQ(play_activity_hidden_count(), 1);
}

int main(void)
{
    printf("\n=== playActivityDB.h Unit Tests ===\n\n");

    if (mkdtemp(dir) == NULL)
        return 1;
    snprintf(cmd_to_run, sizeof(cmd_to_run), "%s/cmd_to_run.sh", dir);
    snprintf(db_dir, sizeof(db_dir), "%s/play_activity/", dir);
    snprintf(db_file, sizeof(db_file), "%splay_activity_db.sqlite", db_dir);
    snprintf(rom, sizeof(rom), "%s/Tetris.gb", dir);
    fclose(fopen(rom, "w"));

    RUN_TEST(get_active_rom_path_standard);
    RUN_TEST(get_active_rom_path_escaped);
    RUN_TEST(resume_finds_a_game_with_a_dollar);
    RUN_TEST(get_active_rom_path_no_quotes);
    RUN_TEST(get_active_rom_path_empty);
    RUN_TEST(get_active_rom_path_no_file);

    RUN_TEST(start_then_stop_records_one_session);
    RUN_TEST(empty_database_file_gets_tables);
    RUN_TEST(stop_all_then_resume_continues_the_play);
    RUN_TEST(drop_open_keeps_closed_sessions);
    RUN_TEST(removed_game_leaves_the_list_and_the_total);
    RUN_TEST(removed_game_comes_back_with_its_new_plays_only);
    RUN_TEST(the_list_counts_real_plays);
    RUN_TEST(restore_brings_every_removed_game_back_whole);
    RUN_TEST(older_database_gets_the_table);

    file_remove_recursive(dir);
    TEST_REPORT();
    return test_failures;
}
