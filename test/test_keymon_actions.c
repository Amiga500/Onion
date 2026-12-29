/**
 * @file test_keymon_actions.c
 * @brief keymon functions that cannot be included on the host (keymon.c,
 * menuButtonAction.h), cut from the real sources by the Makefile and run
 * here with stand-ins for what they call.
 *
 * Build and run: make -f Makefile.unit test_keymon_actions
 */

#include "onion_test.h"
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <dirent.h>
#include <signal.h>
#include <stdint.h>
#include <string.h>
#include <sys/types.h>
#include <sys/wait.h>

#define TEST_DIR "/tmp/onion_test_keymon_actions"
#define CMD_TO_RUN_PATH TEST_DIR "/cmd_to_run.sh"

static void touch(const char *path)
{
    FILE *f = fopen(path, "w");
    if (f != NULL)
        fclose(f);
}

static void reset_dir(void)
{
    if (system("rm -rf " TEST_DIR " && mkdir -p " TEST_DIR) != 0)
        fprintf(stderr, "reset failed\n");
}

/* ---- stand-ins ---- */

static bool exists(const char *path)
{
    return access(path, F_OK) == 0;
}

static bool recent_list_has_a_game = false;
static void set_resumeGame(void)
{
    // state.h resumeGame(0): writes the command only when a game is found
    if (recent_list_has_a_game)
        touch(CMD_TO_RUN_PATH);
}

static int mainui_kills = 0;
static char closing[64] = ""; /* what is done to close MainUI, in order */
static pid_t mainui_asked_pid = 0;
static void mainUI_askToClose(void)
{
    strcat(closing, "ask ");
    mainui_asked_pid = 55;
}
static void keyinput_enable(void) { strcat(closing, "keys "); }
static void quietMainUI(void) { strcat(closing, "L1 "); }
static void kill_mainUI_keepScreen(void)
{
    strcat(closing, "wait ");
    mainui_asked_pid = 0;
    mainui_kills++;
}

/* suspend(): the standby's SIGSTOP round over /proc (the real one of this
 * PC; kill is the stand-in below, nothing is stopped) */
#define SUSPEND_STATE_PATH TEST_DIR "/.keymon_suspended"
#define PF_KTHREAD 0x00200000
static void screenshot_system(void) {}
static bool terminate_retroarch(void) { return false; }
static bool terminate_drastic(void) { return false; }
static void display_reset(void) {}

static int stops = 0;          /* SIGSTOP sent by suspend() */
static int stops_unlisted = 0; /* ...to a process not in the list yet */
static int test_kill(pid_t pid, int sig)
{
    if (sig == SIGSTOP) {
        /* is it already in the list a restarted keymon reads? */
        bool listed = false;
        FILE *fp = fopen(SUSPEND_STATE_PATH, "r");
        unsigned int listed_pid;
        while (fp != NULL && fscanf(fp, "%u", &listed_pid) == 1)
            if ((pid_t)listed_pid == pid)
                listed = true;
        if (fp != NULL)
            fclose(fp);
        stops++;
        if (!listed)
            stops_unlisted++;
    }
    return 0;
}
/* battery_saver_show(): the screen's light and keymon's bar */
typedef struct {
    bool brightness;
    bool wifi;
} BatterySaverChange;
static struct {
    int brightness;
} settings;
static uint32_t screen_light = 0;
static int screen_set = 0, bars_shown = 0, shm_written = 0;
static void settings_shm_write(void) { shm_written++; }
static uint32_t display_getBrightnessRaw(void) { return screen_light; }
static void display_setBrightness(uint32_t value) { screen_set += (int)value; }
static void osd_showBrightnessBar(int value) { bars_shown += value > 0; }

#include "../src/keymon/batmon_watch.h" /* suspend() asks it */
#define kill test_kill

#define OPEN_MAINUI_DIR TEST_DIR "/mainui-test"
#include KEYMON_FNS
#undef kill

/* MENU "Resume game" in MainUI with nothing to resume: MainUI stays (it was
 * killed and started again with no command left, which runtime.sh counts as
 * a quick exit nobody asked for). */
TEST(resume_game_without_a_game_leaves_mainui_alone)
{
    reset_dir();
    recent_list_has_a_game = false;
    mainui_kills = 0;
    action_MainUI_resumeGame();
    ASSERT_EQ(mainui_kills, 0);
}

TEST(resume_game_with_a_game_ends_mainui)
{
    reset_dir();
    recent_list_has_a_game = true;
    mainui_kills = 0;
    action_MainUI_resumeGame();
    ASSERT_EQ(mainui_kills, 1);
    ASSERT_TRUE(exists(CMD_TO_RUN_PATH));
}

/* Each process is in /tmp/.keymon_suspended before it is stopped: a keymon
 * that crashes during the round leaves a list its successor can use. */
TEST(standby_lists_each_process_before_stopping_it)
{
    reset_dir();
    stops = stops_unlisted = 0;
    /* one process of our own to stop for sure: a bare container may have
     * nothing else suspend() picks (ppid > 2, not "(sh)") */
    pid_t child = fork();
    if (child == 0) {
        sleep(10);
        _exit(0);
    }
    usleep(50000); /* asleep, state S */
    int stopped = suspend(0);
    kill(child, SIGKILL);
    waitpid(child, NULL, 0);
    ASSERT_EQ(stops, stopped);
    ASSERT_TRUE(stopped > 0);
    ASSERT_EQ(stops_unlisted, 0);
    ASSERT_TRUE(exists(SUSPEND_STATE_PATH));
}

/* Room for every process of a busy session (Kids Mode with a video has
 * more than 127): the ones past the list were not stopped in standby. */
TEST(standby_list_has_room_for_a_busy_session)
{
    ASSERT_TRUE(PIDMAX >= 256);
}

/* favfix rewrites favourite.json without escaping and without Open MainUI's
 * lock: a game with " in its name was lost. Open MainUI keeps the list
 * itself; favfix is for the stock MainUI only. */
/* RedAmp turned the screen off while it plays: the battery saver, turning
 * itself on or off, does not light it. */
TEST(battery_saver_leaves_a_screen_off)
{
    const BatterySaverChange changed = {true, false};
    settings.brightness = 3;
    screen_light = 0;
    battery_saver_show(changed);
    ASSERT_EQ(shm_written, 1);
    ASSERT_EQ(screen_set, 0);
    ASSERT_EQ(bars_shown, 0);
    screen_light = 20;
    battery_saver_show(changed);
    ASSERT_EQ(screen_set, 3);
    ASSERT_EQ(bars_shown, 1);
}

TEST(favfix_only_with_the_stock_mainui)
{
    reset_dir();
    ASSERT_FALSE(open_mainui_active()); /* not installed: the stock MainUI */
    if (system("mkdir -p " OPEN_MAINUI_DIR " && touch " OPEN_MAINUI_DIR "/MainUI && chmod +x " OPEN_MAINUI_DIR "/MainUI") != 0)
        fprintf(stderr, "setup failed\n");
    ASSERT_TRUE(open_mainui_active());
    touch(OPEN_MAINUI_DIR "/DISABLED"); /* switched off, or after 3 failed starts */
    ASSERT_FALSE(open_mainui_active());
}

/* Open MainUI at rest sees SIGTERM only when it wakes up, every 500 ms: a
 * key it ignores wakes it, once MainUI can read the keys again. */
TEST(mainui_is_woken_to_close)
{
    closing[0] = '\0';
    mainui_asked_pid = 0;
    _closeMainUISoon();
    ASSERT_STREQ(closing, "ask keys L1 ");
    _closeMainUISoon(); /* asked already, while the second press was waited for */
    ASSERT_STREQ(closing, "ask keys L1 ");
    kill_mainUI_keepScreen();
    ASSERT_STREQ(closing, "ask keys L1 wait ");
}

int main(void)
{
    RUN_TEST(mainui_is_woken_to_close);
    printf("\n=== keymon: actions cut from the sources ===\n\n");
    RUN_TEST(resume_game_without_a_game_leaves_mainui_alone);
    RUN_TEST(resume_game_with_a_game_ends_mainui);
    RUN_TEST(standby_lists_each_process_before_stopping_it);
    RUN_TEST(standby_list_has_room_for_a_busy_session);
    RUN_TEST(battery_saver_leaves_a_screen_off);
    RUN_TEST(favfix_only_with_the_stock_mainui);
    if (system("rm -rf " TEST_DIR) != 0)
        fprintf(stderr, "rm failed\n");
    TEST_REPORT();
    return test_failures > 0 ? 1 : 0;
}
