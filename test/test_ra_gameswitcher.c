/**
 * @file test_ra_gameswitcher.c
 * @brief keymon's MENU in a game (action_RA_gameSwitcher, menuButtonAction.h),
 * cut from the real source by the Makefile and run with stand-ins.
 *
 * MENU pressed while RetroArch was still loading (its command port not open
 * yet): the PAUSE was never sent, but the flag was set and the GameSwitcher
 * started all the same. It could not talk to RetroArch, the game ran on over
 * it, invisible, and every later MENU was ignored (flag set and a
 * GameSwitcher running) until the device was switched off.
 *
 * Build and run: make -f Makefile.unit test_ra_gameswitcher
 */

#include "onion_test.h"
#include <stdbool.h>
#include <string.h>
#include <sys/types.h>

/* ---- stand-ins ---- */

static bool flag_file = false;   /* .runGameSwitcher */
static pid_t gs_pid = 0;         /* a gameSwitcher process */
static int pause_result = 0;     /* retroarch_pause(): 0 sent, -1 no answer */
static int pauses, overlays, updates;

static bool exists(const char *path)
{
    return strstr(path, ".runGameSwitcher") != NULL && flag_file;
}
static pid_t process_searchpid(const char *name)
{
    (void)name;
    return gs_pid;
}
static void set_gameSwitcher(void) { flag_file = true; }
static int retroarch_pause(void)
{
    pauses++;
    return pause_result;
}
static int test_system(const char *cmd)
{
    if (strstr(cmd, "gameSwitcher --overlay") != NULL)
        overlays++;
    return 0;
}
#define system test_system
static void system_state_update(void) { updates++; }
#define print_debug(msg) ((void)0)

#ifdef RA_GS_FNS /* not given to the dependency listing (-MM) */
#include RA_GS_FNS
#endif
#undef system

static void reset(void)
{
    flag_file = false;
    gs_pid = 0;
    pause_result = 0;
    pauses = overlays = updates = 0;
}

/* RetroArch answers: paused, flag set, the GameSwitcher starts. */
TEST(opens_when_retroarch_answers)
{
    reset();
    action_RA_gameSwitcher();
    ASSERT_EQ(pauses, 1);
    ASSERT_TRUE(flag_file);
    ASSERT_EQ(overlays, 1);
}

/* RetroArch still loading (no answer): nothing is left behind, and the next
 * MENU, once the game runs, opens the GameSwitcher. */
TEST(nothing_while_retroarch_does_not_answer)
{
    reset();
    pause_result = -1;
    action_RA_gameSwitcher();
    ASSERT_FALSE(flag_file);
    ASSERT_EQ(overlays, 0);

    pause_result = 0;
    action_RA_gameSwitcher();
    ASSERT_TRUE(flag_file);
    ASSERT_EQ(overlays, 1);
}

/* A GameSwitcher already open: MENU is its own, keymon does nothing. */
TEST(nothing_with_a_gameswitcher_open)
{
    reset();
    flag_file = true;
    gs_pid = 1234;
    action_RA_gameSwitcher();
    ASSERT_EQ(pauses, 0);
    ASSERT_EQ(overlays, 0);
}

int main(void)
{
    RUN_TEST(opens_when_retroarch_answers);
    RUN_TEST(nothing_while_retroarch_does_not_answer);
    RUN_TEST(nothing_with_a_gameswitcher_open);
    TEST_REPORT();
    return test_failures;
}
