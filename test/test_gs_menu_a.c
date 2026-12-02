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
    ASSERT_FALSE(gsMenuA_menuWasCombo(&s)); /* combo_key already covers it */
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
    ASSERT_FALSE(gsMenuA_menuWasCombo(&s));
}

int main(void)
{
    printf("\n=== gs_menu_a.h Unit Tests ===\n\n");
    RUN_TEST(plain_a_resumes);
    RUN_TEST(menu_then_a_does_not_resume);
    RUN_TEST(a_then_menu_menu_let_go_first);
    RUN_TEST(next_a_alone_acts_again);
    TEST_REPORT();
    return test_failures;
}
