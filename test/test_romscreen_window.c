/**
 * @file test_romscreen_window.c
 * @brief Tests for src/gameSwitcher/gs_romscreen_window.h (production header)
 *
 * The UI thread frees romscreens outside a +/-5 window around the current
 * entry. The overlay's autosave thread reads game_list[0].romScreen while
 * encoding it to PNG, so a pinned entry must never be evicted.
 *
 * Build and run: make -f Makefile.unit test_romscreen_window
 */

#include "onion_test.h"
#include <pthread.h>
#include "../src/gameSwitcher/gs_romscreen_window.h"

#define WINDOW 5

TEST(inside_window_is_kept) {
    for (int i = 0; i <= 10; i++)
        ASSERT_FALSE(romscreen_shouldEvict(i, 5, WINDOW, -1));
}

TEST(outside_window_is_evicted) {
    ASSERT_TRUE(romscreen_shouldEvict(0, 6, WINDOW, -1));
    ASSERT_TRUE(romscreen_shouldEvict(12, 6, WINDOW, -1));
    ASSERT_FALSE(romscreen_shouldEvict(1, 6, WINDOW, -1));
    ASSERT_FALSE(romscreen_shouldEvict(11, 6, WINDOW, -1));
}

/* The use-after-free case: user scrolled to entry 6+ while entry 0 is
 * being encoded by the autosave thread. */
TEST(pinned_entry_is_never_evicted) {
    ASSERT_FALSE(romscreen_shouldEvict(0, 6, WINDOW, 0));
    ASSERT_FALSE(romscreen_shouldEvict(0, 40, WINDOW, 0));
    /* Other entries are unaffected by the pin. */
    ASSERT_TRUE(romscreen_shouldEvict(1, 40, WINDOW, 0));
}

/* romscreen_prefetch() and what the worker is told, cut from the real
 * source. */
static bool romscreen_thread_started = true, romscreen_request;
static int romscreen_request_center, romscreen_last_center = ROMSCREEN_NO_CENTER;
static int romscreen_inflight, romscreen_pinned = -1;
static pthread_mutex_t thread_mutex = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t romscreen_cond = PTHREAD_COND_INITIALIZER;
#ifdef ROMSCREEN_PREFETCH_FNS
#include ROMSCREEN_PREFETCH_FNS
#endif

static bool asked(int center)
{
    romscreen_request = false;
    romscreen_prefetch(center);
    return romscreen_request && romscreen_request_center == center;
}

TEST(a_redraw_of_the_same_entry_asks_nothing) {
    ASSERT_TRUE(asked(-1)); /* the initial fill */
    ASSERT_FALSE(asked(0)); /* the frame after it, same entry */
    ASSERT_TRUE(asked(1));
    ASSERT_FALSE(asked(1));
    ASSERT_TRUE(asked(0)); /* and back */
}

/* Over a game only the entries next to it, as before; from the menu all the
 * first ones. */
static bool romscreen_ui_thread_set = true, romscreen_quit;
static pthread_t romscreen_ui_thread, romscreen_thread_pt;
static void *_romScreenWorker(void *arg) { return arg; }
#ifdef ROMSCREEN_LOAD_FN
#include ROMSCREEN_LOAD_FN
#endif

TEST(the_first_fill_is_short_over_a_game) {
    romscreen_last_center = ROMSCREEN_NO_CENTER;
    loadRomScreens(true);
    ASSERT_EQ(romscreen_request_center, 0);
    ASSERT_FALSE(asked(0)); /* the frame after it */
    romscreen_last_center = ROMSCREEN_NO_CENTER;
    loadRomScreens(false);
    ASSERT_EQ(romscreen_request_center, -1);
}

TEST(a_changed_list_asks_again) {
    ASSERT_TRUE(asked(3));
    romscreen_lockForUpdate(); /* an entry removed */
    pthread_mutex_unlock(&thread_mutex);
    ASSERT_TRUE(asked(3));
    ASSERT_FALSE(asked(3));
}

int main(void)
{
    printf("\n=== gs_romscreen_window.h Unit Tests ===\n\n");
    RUN_TEST(inside_window_is_kept);
    RUN_TEST(outside_window_is_evicted);
    RUN_TEST(pinned_entry_is_never_evicted);
    RUN_TEST(a_redraw_of_the_same_entry_asks_nothing);
    RUN_TEST(the_first_fill_is_short_over_a_game);
    RUN_TEST(a_changed_list_asks_again);
    TEST_REPORT();
    return test_failures;
}
