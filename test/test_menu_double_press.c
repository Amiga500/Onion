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
static void menuButtonEvent_singlePress(void) { singles++; }
static void menuButtonEvent_doublePress(void) { doubles++; }
static void menuButtonEvent_longPress(void) { longs++; }
static bool _hapticSinglePress(void) { return false; }
static bool _hapticDoublePress(void) { return false; }
static void menu_super_short_pulse(void) {}
static void keyinput_enable(void) {}
static void keyinput_disable(void) {}
static void quietMainUI(void) {}
#define print_debug(msg) ((void)0)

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

#ifdef MENU_FNS /* not given to the dependency listing (-MM) */
#include MENU_FNS
#endif
#undef poll

static bool combo = false;
static void reset(SystemState state)
{
    system_state = state;
    singles = doubles = longs = 0;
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

int main(void)
{
    RUN_TEST(a_held_second_press_is_only_a_double_press);
    RUN_TEST(the_same_in_mainui);
    RUN_TEST(a_long_press_is_still_a_long_press);
    RUN_TEST(a_tap_alone_is_a_single_press);
    TEST_REPORT();
    return test_failures;
}
