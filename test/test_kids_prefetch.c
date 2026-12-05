/**
 * @file test_kids_prefetch.c
 * @brief Kids Mode's carousel: which picture next to the selected one is
 * prepared while nothing is pressed (src/kidsMode/artwork_prefetch.h).
 *
 * Build and run: make -f Makefile.unit test_kids_prefetch
 */

#include "../src/kidsMode/artwork_prefetch.h"
#include "onion_test.h"

/* A key pressed less than 150 ms ago: nothing (it would slow the next step) */
TEST(nothing_while_keys_are_pressed)
{
    unsigned bit = 0;
    ASSERT_EQ(artwork_prefetch_pick(3, 10, 1, 0, 0, &bit), -1);
    ASSERT_EQ(artwork_prefetch_pick(3, 10, 1, 149, 0, &bit), -1);
    ASSERT_EQ(artwork_prefetch_pick(3, 10, 1, 150, 0, &bit), 4);
}

/* The way the child is going first, then the other, each once */
TEST(ahead_then_behind_then_done)
{
    unsigned tried = 0, bit = 0;
    ASSERT_EQ(artwork_prefetch_pick(3, 10, 1, 500, tried, &bit), 4);
    tried |= bit;
    ASSERT_EQ(artwork_prefetch_pick(3, 10, 1, 500, tried, &bit), 2);
    tried |= bit;
    ASSERT_EQ(artwork_prefetch_pick(3, 10, 1, 500, tried, &bit), -1);

    tried = 0;
    ASSERT_EQ(artwork_prefetch_pick(3, 10, -1, 500, tried, &bit), 2);
    tried |= bit;
    ASSERT_EQ(artwork_prefetch_pick(3, 10, -1, 500, tried, &bit), 4);
}

/* The carousel wraps around at both ends */
TEST(wraps_around)
{
    unsigned bit = 0;
    ASSERT_EQ(artwork_prefetch_pick(9, 10, 1, 500, 0, &bit), 0);
    ASSERT_EQ(artwork_prefetch_pick(0, 10, -1, 500, 0, &bit), 9);
    ASSERT_EQ(artwork_prefetch_pick(0, 10, 1, 500, ARTWORK_PREFETCH_AHEAD, &bit), 9);
}

/* One item: nothing; two: the other one, once */
TEST(small_lists)
{
    unsigned tried = 0, bit = 0;
    ASSERT_EQ(artwork_prefetch_pick(0, 1, 1, 500, 0, &bit), -1);
    ASSERT_EQ(artwork_prefetch_pick(0, 0, 1, 500, 0, &bit), -1);
    ASSERT_EQ(artwork_prefetch_pick(0, 2, 1, 500, tried, &bit), 1);
    tried |= bit;
    ASSERT_EQ(artwork_prefetch_pick(0, 2, 1, 500, tried, &bit), -1);
    ASSERT_EQ(artwork_prefetch_pick(5, 3, 1, 500, 0, &bit), -1); /* out of range */
}

/* Holding LEFT/RIGHT: pictures left out until the steps stop for 120 ms
 * (a repeat comes every 50 ms) */
TEST(scroll_settles_after_the_steps_stop)
{
    ASSERT_FALSE(artwork_scroll_settled(1000, 1000));
    ASSERT_FALSE(artwork_scroll_settled(1050, 1000)); /* next repeat */
    ASSERT_FALSE(artwork_scroll_settled(1119, 1000));
    ASSERT_TRUE(artwork_scroll_settled(1120, 1000));
    ASSERT_TRUE(artwork_scroll_settled(0x00000060u, 0xFFFFFFE0u)); /* tick wrap */
}

int main(void)
{
    RUN_TEST(nothing_while_keys_are_pressed);
    RUN_TEST(ahead_then_behind_then_done);
    RUN_TEST(wraps_around);
    RUN_TEST(small_lists);
    RUN_TEST(scroll_settles_after_the_steps_stop);
    TEST_REPORT();
    return test_failures;
}
