/**
 * @file test_battery_log_busy.c
 * @brief batmon and Battery Monitor share battery_logs.sqlite
 *        (src/batmon/batmonDB.h): one must wait, not fail, while the
 *        other holds the lock for a moment.
 */
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#include "../include/sqlite3/sqlite3.h"

#define BATTERY_LOG_FILE "/tmp/onion_test_battery_logs.sqlite"
static char DEVICE_SN[] = "TEST";
#include "../src/batmon/batmonDB.h"
#include "onion_test.h"

TEST(reader_waits_for_a_writer)
{
    int ready[2];
    unlink(BATTERY_LOG_FILE);
    ASSERT_EQ(open_battery_log_db(), 1);
    close_battery_log_db();
    ASSERT_EQ(pipe(ready), 0);
    pid_t pid = fork();
    if (pid == 0) {
        /* the other program: a write that holds the lock for 300 ms */
        sqlite3 *db;
        close(ready[0]);
        if (sqlite3_open(BATTERY_LOG_FILE, &db) != SQLITE_OK) _exit(2);
        sqlite3_exec(db, "BEGIN EXCLUSIVE;"
                         "INSERT INTO bat_activity(device_serial, bat_level, duration, is_charging) VALUES('TEST', 50, 60, 0);",
                     NULL, NULL, NULL);
        (void)!write(ready[1], "1", 1);
        usleep(300000);
        sqlite3_exec(db, "COMMIT;", NULL, NULL, NULL);
        sqlite3_close(db);
        _exit(0);
    }
    char c;
    close(ready[1]);
    ASSERT_EQ(read(ready[0], &c, 1), 1);
    ASSERT_EQ(open_battery_log_db(), 1);
    sqlite3_stmt *stmt;
    ASSERT_EQ(sqlite3_prepare_v2(bat_log_db, "SELECT count(*) FROM bat_activity;", -1, &stmt, NULL), SQLITE_OK);
    int rc = sqlite3_step(stmt);
    /* without a busy timeout: SQLITE_BUSY at once, the graph left empty */
    ASSERT_EQ(rc, SQLITE_ROW);
    ASSERT_EQ(sqlite3_column_int(stmt, 0), 1);
    sqlite3_finalize(stmt);
    close_battery_log_db();
    int status;
    waitpid(pid, &status, 0);
    unlink(BATTERY_LOG_FILE);
}

int main(void)
{
    RUN_TEST(reader_waits_for_a_writer);
    TEST_REPORT();
    return test_failures;
}
