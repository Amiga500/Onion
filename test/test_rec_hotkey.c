/**
 * @file test_rec_hotkey.c
 * @brief Tests for src/keymon/rec_hotkey.h (production header)
 *
 * MENU+A held 2 s starts or stops the screen recorder, in either order
 * (A pressed a few ms before MENU did nothing: robcodedev).
 *
 * Build and run: make -f Makefile.unit test_rec_hotkey
 */

#include "../src/keymon/rec_hotkey.h"
#include "onion_test.h"

TEST(menu_then_a)
{
    RecHotkey h = {0};
    recHotkey_key(&h, true, true, 100);
    recHotkey_key(&h, false, true, 300);
    ASSERT_FALSE(recHotkey_due(&h, 2299));
    ASSERT_TRUE(recHotkey_due(&h, 2300));
}

TEST(a_then_menu)
{
    RecHotkey h = {0};
    recHotkey_key(&h, false, true, 100);
    recHotkey_key(&h, true, true, 105);
    ASSERT_FALSE(recHotkey_due(&h, 2000));
    ASSERT_TRUE(recHotkey_due(&h, 2105));
}

TEST(once_per_hold)
{
    RecHotkey h = {0};
    recHotkey_key(&h, true, true, 0);
    recHotkey_key(&h, false, true, 0);
    ASSERT_TRUE(recHotkey_due(&h, 2000));
    ASSERT_FALSE(recHotkey_due(&h, 4000));
    ASSERT_FALSE(recHotkey_due(&h, 9000));
    /* let go of A and hold it again: a new hold */
    recHotkey_key(&h, false, false, 9100);
    recHotkey_key(&h, false, true, 9200);
    ASSERT_FALSE(recHotkey_due(&h, 11000));
    ASSERT_TRUE(recHotkey_due(&h, 11200));
}

TEST(released_before_the_time)
{
    RecHotkey h = {0};
    recHotkey_key(&h, true, true, 0);
    recHotkey_key(&h, false, true, 0);
    recHotkey_key(&h, false, false, 1500);
    ASSERT_FALSE(recHotkey_due(&h, 2500));
    recHotkey_key(&h, true, false, 2600);
    recHotkey_key(&h, true, true, 3000);
    ASSERT_FALSE(recHotkey_due(&h, 6000)); /* MENU alone */
}

TEST(menu_let_go_ends_the_hold)
{
    RecHotkey h = {0};
    recHotkey_key(&h, false, true, 0);
    recHotkey_key(&h, true, true, 0);
    recHotkey_key(&h, true, false, 1000);
    ASSERT_FALSE(recHotkey_due(&h, 3000));
}

TEST(a_alone_never)
{
    RecHotkey h = {0};
    recHotkey_key(&h, false, true, 0);
    ASSERT_FALSE(recHotkey_due(&h, 10000));
}

TEST(tick_wraparound)
{
    RecHotkey h = {0};
    recHotkey_key(&h, true, true, 0xFFFFFF00u);
    recHotkey_key(&h, false, true, 0xFFFFFF00u);
    ASSERT_FALSE(recHotkey_due(&h, 0x00000100u));
    ASSERT_TRUE(recHotkey_due(&h, 0x00000800u));
}

int main(void)
{
    printf("\n=== rec_hotkey.h Unit Tests ===\n\n");
    RUN_TEST(menu_then_a);
    RUN_TEST(a_then_menu);
    RUN_TEST(once_per_hold);
    RUN_TEST(released_before_the_time);
    RUN_TEST(menu_let_go_ends_the_hold);
    RUN_TEST(a_alone_never);
    RUN_TEST(tick_wraparound);
    TEST_REPORT();
    return test_failures;
}
