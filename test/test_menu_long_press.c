/**
 * @file test_menu_long_press.c
 * @brief keymon's long MENU press (menuButtonEvent_longPress,
 * menuButtonAction.h), cut from the real source by the Makefile and run with
 * stand-ins.
 *
 * In MainUI the long press vibrated even with no action set (the default):
 * a pulse and then nothing, which looked like a failure. In a game it
 * already vibrated only when an action was set.
 *
 * Build and run: make -f Makefile.unit test_menu_long_press
 */

#include "onion_test.h"
#include <stdbool.h>

#include "system/state_decide.h"

/* ---- stand-ins ---- */

static SystemState menu_pressed_state = MODE_MAIN_UI;
static struct {
    int mainui_long_press, ingame_long_press;
} settings = {0, 0};

static int pulses, mainui_actions, ra_actions, drastic_actions;
static void short_pulse(void) { pulses++; }
static void activate_MainUI_action(int id)
{
    if (id != 0)
        mainui_actions++;
}
static void activate_RA_action(int id)
{
    if (id != 0)
        ra_actions++;
}
static void activate_drastic_action(int id)
{
    if (id != 0)
        drastic_actions++;
}

#ifdef LONG_FNS /* not given to the dependency listing (-MM) */
#include LONG_FNS
#endif

static void reset(SystemState state, int mainui, int ingame)
{
    menu_pressed_state = state;
    settings.mainui_long_press = mainui;
    settings.ingame_long_press = ingame;
    pulses = mainui_actions = ra_actions = drastic_actions = 0;
}

/* MainUI, no action (the default): no pulse, nothing done. */
TEST(mainui_no_action_no_pulse)
{
    reset(MODE_MAIN_UI, 0, 2);
    menuButtonEvent_longPress();
    ASSERT_EQ(pulses, 0);
    ASSERT_EQ(mainui_actions, 0);
}

/* MainUI with an action (GameSwitcher, Resume): the pulse and the action. */
TEST(mainui_action_pulses)
{
    for (int id = 1; id <= 2; id++) {
        reset(MODE_MAIN_UI, id, 0);
        menuButtonEvent_longPress();
        ASSERT_EQ(pulses, 1);
        ASSERT_EQ(mainui_actions, 1);
    }
}

/* In a game, unchanged: a pulse only with an action. */
TEST(ingame_unchanged)
{
    reset(MODE_GAME, 1, 0);
    menuButtonEvent_longPress();
    ASSERT_EQ(pulses, 0);

    reset(MODE_GAME, 0, 2);
    menuButtonEvent_longPress();
    ASSERT_EQ(pulses, 1);
    ASSERT_EQ(ra_actions, 1);

    reset(MODE_DRASTIC, 0, 0);
    menuButtonEvent_longPress();
    ASSERT_EQ(pulses, 0);

    reset(MODE_DRASTIC, 0, 2);
    menuButtonEvent_longPress();
    ASSERT_EQ(pulses, 1);
    ASSERT_EQ(drastic_actions, 1);
}

int main(void)
{
    RUN_TEST(mainui_no_action_no_pulse);
    RUN_TEST(mainui_action_pulses);
    RUN_TEST(ingame_unchanged);
    TEST_REPORT();
    return test_failures;
}
