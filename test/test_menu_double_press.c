/**
 * @file test_menu_double_press.c
 * @brief keymon's MENU decision (menuButtonAction, menuButtonAction.h), cut
 * from the real source by the Makefile and driven with a scripted clock and
 * scripted key events.
 *
 * Build and run: make -f Makefile.unit test_menu_double_press
 */

#include "onion_test.h"
#include <poll.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <linux/input.h>
#include <sys/stat.h>
#include <unistd.h>

#include "system/state_decide.h"

#define RELEASED 0
#define PRESSED 1
#define REPEAT 2
#define HW_BTN_MENU 1

/* ---- stand-ins ---- */

static SystemState system_state = MODE_GAME;
static struct {
    int mainui_single_press, mainui_double_press;
    int ingame_single_press, ingame_double_press;
} settings = {1, 1, 1, 1};

static long now_ms = 0;
static int getMilliseconds(void) { return (int)now_ms; }

static int singles, doubles, longs;
static bool wait_file;
static int single_at_wait;
static void menuButtonEvent_singlePress(void)
{
    singles++;
    single_at_wait += wait_file;
}
static void menuButtonEvent_doublePress(void) { doubles++; }
static void menuButtonEvent_longPress(void) { longs++; }
static bool _hapticSinglePress(void) { return false; }
static bool _hapticDoublePress(void) { return false; }
static void menu_super_short_pulse(void) {}
static void keyinput_enable(void) {}
static void keyinput_disable(void) {}
static void quietMainUI(void) {}
#define print_debug(msg) ((void)0)

/* MainUI and the file runtime.sh waits on */
static const char *recents = "";
static char *getMiyooRecentFilePath(void) { return (char *)recents; }
static int asked = 0, killed = 0;
static pid_t mainui_asked_pid = 0;
static void temp_flag_set(const char *name, bool on)
{
    if (strcmp(name, ".menu_press_wait") == 0)
        wait_file = on;
}
static bool test_exists(const char *path) { return strcmp(path, "/tmp/.menu_press_wait") == 0 && wait_file; }
static int test_remove(const char *path)
{
    if (strcmp(path, "/tmp/.menu_press_wait") == 0)
        wait_file = false;
    return 0;
}
static void mainUI_askToClose(void)
{
    asked += wait_file; /* the file is there before MainUI can end */
    mainui_asked_pid = 77;
}
static void kill_mainUI_keepScreen(void)
{
    killed++;
    mainui_asked_pid = 0;
}

/* The event poll() finds while menuButtonAction waits for a second press:
 * at most one, and the clock moves to it. */
static struct input_event ev;
static struct pollfd fds[1];
static bool next_pending = false;
static long next_at = 0;
static int next_code = 0, next_value = 0;
static int test_poll(struct pollfd *f, nfds_t n, int timeout)
{
    (void)f;
    (void)n;
    if (next_pending && next_at - now_ms <= timeout) {
        now_ms = next_at;
        next_pending = false;
        ev.code = (uint16_t)next_code;
        ev.value = next_value;
        return 1;
    }
    now_ms += timeout;
    return 0;
}
#define poll test_poll
static bool keyinput_isValid(void) { return true; }

#define exists test_exists
#define remove test_remove
#ifdef MENU_FNS /* not given to the dependency listing (-MM) */
#include MENU_FNS
#endif
#undef poll
#undef exists
#undef remove

static bool combo = false;
static void reset(SystemState state)
{
    system_state = state;
    singles = doubles = longs = asked = killed = single_at_wait = 0;
    wait_file = false;
    mainui_asked_pid = 0;
    settings.mainui_single_press = settings.mainui_double_press = 1;
    recents = "test_menu_double_press.c"; /* any file with something in it */
    combo = false;
    next_pending = false;
    menu_ignore_next = false;
    now_ms = 100000;
}
static void key(long at, int value)
{
    now_ms = at;
    combo = menuButtonAction((uint32_t)value, combo);
}
static void second_press_at(long at)
{
    next_pending = true;
    next_at = at;
    next_code = HW_BTN_MENU;
    next_value = PRESSED;
}

/* A double press whose second press is held: its key repeats came in while
 * the clock still counted from the first press, past the long-press time,
 * and the long press ran too (in a game: the quick switch, then save and
 * exit; the next MENU tap was then ignored). */
TEST(a_held_second_press_is_only_a_double_press)
{
    reset(MODE_GAME);
    key(100000, PRESSED);
    second_press_at(100200);
    key(100100, RELEASED); /* waits, finds the second press */
    ASSERT_EQ(doubles, 1);
    key(100450, REPEAT); /* the second press, still held */
    key(100800, REPEAT);
    key(101200, REPEAT);
    key(101300, RELEASED);
    ASSERT_EQ(longs, 0);
    ASSERT_EQ(singles, 0);
    /* the next tap works */
    key(103000, PRESSED);
    key(103100, RELEASED);
    ASSERT_EQ(singles, 1);
}

TEST(the_same_in_mainui)
{
    reset(MODE_MAIN_UI);
    key(100000, PRESSED);
    second_press_at(100150);
    key(100080, RELEASED);
    key(100400, REPEAT);
    key(100700, REPEAT);
    key(100750, RELEASED);
    ASSERT_EQ(doubles, 1);
    ASSERT_EQ(longs, 0);
}

TEST(a_long_press_is_still_a_long_press)
{
    reset(MODE_GAME);
    key(100000, PRESSED);
    key(100400, REPEAT);
    ASSERT_EQ(longs, 0);
    key(100700, REPEAT);
    ASSERT_EQ(longs, 1);
    key(100900, RELEASED);
    ASSERT_EQ(singles, 0);
    ASSERT_EQ(doubles, 0);
}

TEST(a_tap_alone_is_a_single_press)
{
    reset(MODE_GAME);
    key(100000, PRESSED);
    key(100100, RELEASED); /* nothing within 300 ms */
    ASSERT_EQ(singles, 1);
    ASSERT_EQ(doubles, 0);
    ASSERT_EQ(longs, 0);
}

/* MainUI closes while the second press is waited for (robcodedev's idea). */
TEST(mainui_is_asked_to_close_before_the_wait)
{
    reset(MODE_MAIN_UI);
    settings.mainui_double_press = 2;
    key(100000, PRESSED);
    ASSERT_EQ(asked, 0); /* it can still be a long press */
    key(100100, RELEASED);
    ASSERT_EQ(asked, 1);
    ASSERT_EQ(singles, 1);
    ASSERT_EQ(single_at_wait, 1); /* runtime.sh is held until the action is done */
    ASSERT_FALSE(wait_file);
    ASSERT_EQ(now_ms, 100300);

    reset(MODE_MAIN_UI);
    settings.mainui_double_press = 2;
    key(100000, PRESSED);
    second_press_at(100200);
    key(100100, RELEASED);
    ASSERT_EQ(asked, 1);
    ASSERT_EQ(doubles, 1);
    ASSERT_EQ(singles, 0);
    ASSERT_FALSE(wait_file);
    ASSERT_EQ(killed, 1); /* the action did nothing: MainUI ends all the same */
}

TEST(another_key_opens_what_the_single_press_opens)
{
    reset(MODE_MAIN_UI);
    settings.mainui_double_press = 2;
    key(100000, PRESSED);
    second_press_at(100200);
    next_code = 57; /* A */
    key(100100, RELEASED);
    ASSERT_EQ(singles, 1);
    ASSERT_FALSE(wait_file);
    /* in a game nothing closed: as before */
    reset(MODE_GAME);
    key(100000, PRESSED);
    second_press_at(100200);
    next_code = 57;
    key(100100, RELEASED);
    ASSERT_EQ(singles, 0);
    ASSERT_EQ(asked, 0);
}

TEST(mainui_stays_when_a_press_can_mean_to_stay)
{
    const int set[][2] = {{0, 2}, {1, 0}, {0, 0}, {2, 0}, {0, 1}};
    for (int i = 0; i < 5; i++) {
        reset(MODE_MAIN_UI);
        settings.mainui_single_press = set[i][0];
        settings.mainui_double_press = set[i][1];
        key(100000, PRESSED);
        key(100100, RELEASED);
        ASSERT_EQ(asked, 0);
        ASSERT_EQ(singles, 1);
    }
    /* no recent game: "Resume game" stays in MainUI */
    const char *none[] = {"/nowhere/recentlist.json", "/dev/null"};
    for (int i = 0; i < 2; i++) {
        reset(MODE_MAIN_UI);
        settings.mainui_double_press = 2;
        recents = none[i];
        key(100000, PRESSED);
        key(100100, RELEASED);
        ASSERT_EQ(asked, 0);
    }
    /* no longer in the menu */
    reset(MODE_MAIN_UI);
    key(100000, PRESSED);
    system_state = MODE_GAME;
    key(100100, RELEASED);
    ASSERT_EQ(asked, 0);
}

int main(void)
{
    RUN_TEST(mainui_is_asked_to_close_before_the_wait);
    RUN_TEST(another_key_opens_what_the_single_press_opens);
    RUN_TEST(mainui_stays_when_a_press_can_mean_to_stay);
    RUN_TEST(a_held_second_press_is_only_a_double_press);
    RUN_TEST(the_same_in_mainui);
    RUN_TEST(a_long_press_is_still_a_long_press);
    RUN_TEST(a_tap_alone_is_a_single_press);
    TEST_REPORT();
    return test_failures;
}
