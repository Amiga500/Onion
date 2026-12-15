/**
 * @file test_tweaks_tiles.c
 * @brief Tweaks' simple page: moving between its tiles (simple_mode.h)
 *
 * Six tiles in two rows of three. LEFT and RIGHT go along them in reading
 * order, UP and DOWN to the tile above or below; nothing past an edge, and
 * a shorter last row is reached from the tile above its end.
 *
 * Build and run: make -f Makefile.unit test_tweaks_tiles
 */

#include "../src/tweaks/simple_mode.h"
#include "onion_test.h"

TEST(left_and_right_go_along_the_rows)
{
    ASSERT_EQ(tiles_move(0, 6, TILES_RIGHT), 1);
    ASSERT_EQ(tiles_move(2, 6, TILES_RIGHT), 3); /* end of a row: the next one */
    ASSERT_EQ(tiles_move(3, 6, TILES_LEFT), 2);
    ASSERT_EQ(tiles_move(5, 6, TILES_LEFT), 4);
}

TEST(up_and_down_change_row)
{
    ASSERT_EQ(tiles_move(0, 6, TILES_DOWN), 3);
    ASSERT_EQ(tiles_move(2, 6, TILES_DOWN), 5);
    ASSERT_EQ(tiles_move(4, 6, TILES_UP), 1);
}

TEST(nothing_past_an_edge)
{
    ASSERT_EQ(tiles_move(0, 6, TILES_LEFT), 0);
    ASSERT_EQ(tiles_move(5, 6, TILES_RIGHT), 5);
    ASSERT_EQ(tiles_move(1, 6, TILES_UP), 1);
    ASSERT_EQ(tiles_move(4, 6, TILES_DOWN), 4);
}

TEST(a_shorter_last_row)
{
    /* 5 tiles: 0 1 2 / 3 4 */
    ASSERT_EQ(tiles_move(2, 5, TILES_DOWN), 4);
    ASSERT_EQ(tiles_move(1, 5, TILES_DOWN), 4);
    ASSERT_EQ(tiles_move(0, 5, TILES_DOWN), 3);
    ASSERT_EQ(tiles_move(4, 5, TILES_DOWN), 4);
}

TEST(a_position_out_of_range)
{
    ASSERT_EQ(tiles_move(9, 6, TILES_RIGHT), 0);
    ASSERT_EQ(tiles_move(-1, 6, TILES_DOWN), 0);
    ASSERT_EQ(tiles_move(0, 0, TILES_DOWN), 0);
}

/* The note on where the options went: once, and only for someone who had
 * used Tweaks before (a first visit has the welcome instead) */
TEST(the_intro_once_for_those_who_used_tweaks)
{
    ASSERT_TRUE(tiles_introDue(true, false));
    ASSERT_FALSE(tiles_introDue(true, true));
    ASSERT_FALSE(tiles_introDue(false, false));
    ASSERT_FALSE(tiles_introDue(false, true));
}

/* The page is read from the flag once: Reset system tweaks removes the
 * flag while Tweaks runs, and the lists made again must stay on the page
 * in use (else a freed list was activated) */
TEST(the_page_is_read_once)
{
    TweaksRoot r = {0};
    ASSERT_TRUE(tweaksRoot_all(&r, true));
    ASSERT_TRUE(tweaksRoot_all(&r, false)); /* flag gone: same page */
    TweaksRoot t = {0};
    ASSERT_FALSE(tweaksRoot_all(&t, false));
    ASSERT_FALSE(tweaksRoot_all(&t, true));
}

/* X goes to the other page even when the flag could not be written */
TEST(a_switch_goes_to_the_other_page)
{
    TweaksRoot r = {0};
    ASSERT_FALSE(tweaksRoot_all(&r, false));
    ASSERT_TRUE(tweaksRoot_switch(&r, false));
    ASSERT_TRUE(tweaksRoot_all(&r, false));
    ASSERT_FALSE(tweaksRoot_switch(&r, false));
    TweaksRoot u = {0}; /* not read yet: from the flag */
    ASSERT_FALSE(tweaksRoot_switch(&u, true));
}

/* 10 px a character (a UTF-8 character once) */
static int ten_px(const char *t, void *ctx)
{
    (void)ctx;
    int n = 0;
    for (; *t; t++)
        n += ((unsigned char)*t & 0xC0) != 0x80;
    return n * 10;
}

static int no_width(const char *t, void *ctx)
{
    (void)t;
    (void)ctx;
    return -1;
}

/* A description too wide for its tile ends in "..." instead of being cut
 * at the tile's edge */
TEST(a_text_too_wide_is_shortened)
{
    char t[64] = "Resume, MENU";
    tiles_shorten(t, sizeof(t), 200, ten_px, NULL);
    ASSERT_STREQ(t, "Resume, MENU"); /* fits */
    tiles_shorten(t, sizeof(t), 100, ten_px, NULL);
    ASSERT_STREQ(t, "Resume..."); /* the comma and space go too */
    char u[64] = "Caf\xc3\xa9 au lait";
    tiles_shorten(u, sizeof(u), 70, ten_px, NULL);
    ASSERT_STREQ(u, "Caf\xc3\xa9..."); /* a whole character */
    char v[64] = "Anything";
    tiles_shorten(v, sizeof(v), 10, no_width, NULL);
    ASSERT_STREQ(v, "Anything");
}

/* Back from the search keyboard with the flag gone (a reset): All
 * settings, where the results are shown */
TEST(back_from_the_search_on_all_settings)
{
    TweaksRoot r = {0};
    tweaksRoot_searchReturn(&r);
    ASSERT_TRUE(tweaksRoot_all(&r, false));
}

int main(void)
{
    printf("\n=== simple_mode.h Unit Tests ===\n\n");
    RUN_TEST(left_and_right_go_along_the_rows);
    RUN_TEST(up_and_down_change_row);
    RUN_TEST(nothing_past_an_edge);
    RUN_TEST(a_shorter_last_row);
    RUN_TEST(a_position_out_of_range);
    RUN_TEST(the_intro_once_for_those_who_used_tweaks);
    RUN_TEST(the_page_is_read_once);
    RUN_TEST(a_switch_goes_to_the_other_page);
    RUN_TEST(a_text_too_wide_is_shortened);
    RUN_TEST(back_from_the_search_on_all_settings);
    TEST_REPORT();
    return test_failures;
}
