/**
 * @file test_gs_save_thread.c
 * @brief Unit tests for _save_thread(): when RetroArch is asked to save
 *
 * Build and run: make -f Makefile.unit test_gs_save_thread
 */

#include "onion_test.h"

#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#include "utils/retroarch_cmd.h"

/* ---- stand-ins ---- */

typedef struct {
    int slots[10];
    int slot_count;
} SaveStateInfo_s;
typedef struct {
    int unused;
} Game_s;

static Game_s game_list[1];
static SaveStateInfo_s g_save_state_info;
static bool g_save_thread_running, g_save_thread_success;

#define SAVE_TIMEOUT_MS 30000

static bool core_has_states;
static bool save_is_written;
static bool has_old_auto_state;
static int autosave_duration_ms;
static int saved_slot;
static int clock_ms;

static bool _autosavePending(void) { return clock_ms < autosave_duration_ms; }
int retroarch_save(int slot)
{
    saved_slot = slot;
    return 0;
}
static int SDL_GetTicks(void) { return clock_ms; }
static void msleep(int ms) { clock_ms += ms; }

static bool _scanSaveStates(Game_s *game, SaveStateInfo_s *info)
{
    (void)game;
    info->slot_count = 0;
    return true;
}
static bool createSaveStatePath(Game_s *game, int slot, char *path, size_t size)
{
    (void)game;
    snprintf(path, size, "state%d", slot);
    return true;
}
#define AUTO_STATE_PATH "state-1"
static bool exists(const char *path)
{
    if (strcmp(path, AUTO_STATE_PATH) == 0)
        return has_old_auto_state || (core_has_states && !_autosavePending());
    return save_is_written && saved_slot != 0;
}
static bool file_isModified(const char *path, time_t *modified) { (void)path; *modified = 1; return true; }
static bool file_isLocked(const char *path) { (void)path; return false; }
#define printf_debug(...)

#ifdef GS_SAVE_THREAD /* not given to the dependency listing (-MM) */
#include GS_SAVE_THREAD
#endif

static void _setup_first_run(void)
{
    core_has_states = save_is_written = true;
    has_old_auto_state = false;
    autosave_duration_ms = saved_slot = clock_ms = 0;
    g_save_thread_running = true;
    g_save_thread_success = false;
}

TEST(core_with_states_saves) {
    _setup_first_run();
    _save_thread(NULL);
    ASSERT_EQ(saved_slot, 1);
    ASSERT_TRUE(g_save_thread_success);
    ASSERT_FALSE(g_save_thread_running);
}

TEST(core_without_states_fails_at_once) {
    _setup_first_run();
    core_has_states = save_is_written = false;
    _save_thread(NULL);
    ASSERT_EQ(saved_slot, 0);
    ASSERT_TRUE(clock_ms < 1000);
    ASSERT_FALSE(g_save_thread_success);
    ASSERT_FALSE(g_save_thread_running);
}

TEST(save_waits_for_the_autosave) {
    _setup_first_run();
    autosave_duration_ms = 5000;
    _save_thread(NULL);
    ASSERT_EQ(saved_slot, 1);
    ASSERT_TRUE(g_save_thread_success);
}

TEST(old_auto_state_does_not_stand_in_for_a_running_autosave) {
    _setup_first_run();
    has_old_auto_state = true;
    autosave_duration_ms = 1000000;
    _save_thread(NULL);
    ASSERT_EQ(saved_slot, 0);
    ASSERT_TRUE(clock_ms <= SAVE_TIMEOUT_MS + 1000);
    ASSERT_FALSE(g_save_thread_success);
    ASSERT_FALSE(g_save_thread_running);
}

TEST(autosave_and_save_share_the_time_limit) {
    _setup_first_run();
    save_is_written = false;
    autosave_duration_ms = 20000;
    _save_thread(NULL);
    ASSERT_EQ(saved_slot, 1);
    ASSERT_TRUE(clock_ms <= SAVE_TIMEOUT_MS + 1000);
    ASSERT_FALSE(g_save_thread_success);
    ASSERT_FALSE(g_save_thread_running);
}

int main(void)
{
    printf("\n=== gs_popMenu.h _save_thread Unit Tests ===\n\n");
    RUN_TEST(core_with_states_saves);
    RUN_TEST(core_without_states_fails_at_once);
    RUN_TEST(save_waits_for_the_autosave);
    RUN_TEST(old_auto_state_does_not_stand_in_for_a_running_autosave);
    RUN_TEST(autosave_and_save_share_the_time_limit);

    TEST_REPORT();
    return test_failures;
}
