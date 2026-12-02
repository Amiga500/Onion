/**
 * @file test_gs_menu_a.c
 * @brief Tests for src/gameSwitcher/gs_menu_a.h (production header)
 *
 * MENU+A (the recorder's hotkey) in the GameSwitcher resumed the game when
 * A was let go.
 *
 * Build and run: make -f Makefile.unit test_gs_menu_a
 */

#include "../src/gameSwitcher/gs_menu_a.h"
#include "onion_test.h"

TEST(plain_a_resumes)
{
    GsMenuA s = {0};
    gsMenuA_key(&s, false, true);
    gsMenuA_key(&s, false, false);
    ASSERT_TRUE(gsMenuA_aActs(&s));
}

TEST(menu_then_a_does_not_resume)
{
    GsMenuA s = {0};
    gsMenuA_key(&s, true, true);
    gsMenuA_key(&s, false, true);
    gsMenuA_key(&s, false, false);
    ASSERT_FALSE(gsMenuA_aActs(&s));
    gsMenuA_key(&s, true, false);
    /* A let go first: MENU's release still does not close. combo_key did
     * not cover it when the two presses came in one read (the first try
     * after the GameSwitcher opened: Amiga500) */
    ASSERT_TRUE(gsMenuA_menuWasCombo(&s));
}

TEST(next_menu_alone_closes)
{
    GsMenuA s = {0};
    gsMenuA_key(&s, true, true);
    gsMenuA_key(&s, false, true);
    gsMenuA_key(&s, false, false);
    gsMenuA_aActs(&s);
    gsMenuA_key(&s, true, false);
    gsMenuA_key(&s, true, true); /* a new MENU press, alone */
    gsMenuA_key(&s, true, false);
    ASSERT_FALSE(gsMenuA_menuWasCombo(&s));
}

/* The GameSwitcher reads both keys' state on every update */
TEST(both_states_each_update)
{
    GsMenuA s = {0};
    gsMenuA_key(&s, true, false);
    gsMenuA_key(&s, false, false);
    gsMenuA_key(&s, true, true);  /* MENU and A in one read */
    gsMenuA_key(&s, false, true);
    gsMenuA_key(&s, true, true);  /* next update: both still held */
    gsMenuA_key(&s, false, true);
    gsMenuA_key(&s, true, true);  /* A let go */
    gsMenuA_key(&s, false, false);
    ASSERT_FALSE(gsMenuA_aActs(&s));
    gsMenuA_key(&s, true, false); /* MENU let go */
    gsMenuA_key(&s, false, false);
    ASSERT_TRUE(gsMenuA_menuWasCombo(&s));
}

TEST(a_then_menu_menu_let_go_first)
{
    GsMenuA s = {0};
    gsMenuA_key(&s, false, true);
    gsMenuA_key(&s, true, true);
    gsMenuA_key(&s, true, false);
    ASSERT_TRUE(gsMenuA_menuWasCombo(&s)); /* MENU does not close */
    gsMenuA_key(&s, false, false);
    ASSERT_FALSE(gsMenuA_aActs(&s));       /* A does not resume */
}

TEST(next_a_alone_acts_again)
{
    GsMenuA s = {0};
    gsMenuA_key(&s, true, true);
    gsMenuA_key(&s, false, true);
    gsMenuA_key(&s, true, false);
    gsMenuA_key(&s, false, false);
    ASSERT_FALSE(gsMenuA_aActs(&s));
    gsMenuA_key(&s, false, true);
    gsMenuA_key(&s, false, false);
    ASSERT_TRUE(gsMenuA_aActs(&s));
}

int main(void)
{
    printf("\n=== gs_menu_a.h Unit Tests ===\n\n");
    RUN_TEST(plain_a_resumes);
    RUN_TEST(menu_then_a_does_not_resume);
    RUN_TEST(a_then_menu_menu_let_go_first);
    RUN_TEST(next_a_alone_acts_again);
    RUN_TEST(next_menu_alone_closes);
    RUN_TEST(both_states_each_update);
    TEST_REPORT();
    return test_failures;
}
