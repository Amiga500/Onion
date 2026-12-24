// The Activity Tracker's numbers and lists (activity_stats.h, activity_view.h)
#include "../src/playActivity/activity_stats.h"
#include "../src/playActivityUI/activity_view.h"
#include "onion_test.h"

static ActivityStats st;
static void begin(void) { memset(&st, 0, sizeof(st)); }

/* #340: one hour of play with three pauses is one play */
TEST(resumed_rows_belong_to_the_play_before)
{
    begin();
    activityStats_add(&st, 600, false, false);
    activityStats_add(&st, 900, false, false);
    for (int i = 0; i < 3; i++)
        activityStats_add(&st, 900, true, false);
    activityStats_end(&st);
    ASSERT_EQ(2, st.plays);
    ASSERT_EQ(3600, st.longest);
    ASSERT_EQ(3600, st.last);
    ASSERT_EQ(4200, st.plays_time);
}

TEST(a_game_opened_for_a_moment_is_not_a_play)
{
    begin();
    activityStats_add(&st, 1200, false, false);
    activityStats_add(&st, 5, false, false);
    activityStats_add(&st, 59, false, false);
    activityStats_end(&st);
    ASSERT_EQ(1, st.plays);
    ASSERT_EQ(1200, st.last);
}

/* 20 s, a pause, then an hour: a play all the same */
TEST(a_short_start_then_resumed_is_a_play)
{
    begin();
    activityStats_add(&st, 20, false, false);
    activityStats_add(&st, 3600, true, false);
    activityStats_end(&st);
    ASSERT_EQ(1, st.plays);
    ASSERT_EQ(3620, st.longest);
}

/* the start dropped for a clock jump, its resumed row kept */
TEST(only_a_resumed_row_is_a_play)
{
    begin();
    activityStats_add(&st, 300, true, false);
    activityStats_end(&st);
    ASSERT_EQ(1, st.plays);
}

TEST(an_imported_total_is_not_the_longest_play)
{
    begin();
    activityStats_add(&st, 360000, false, true);
    activityStats_add(&st, 600, false, false);
    activityStats_end(&st);
    ASSERT_EQ(2, st.plays);
    ASSERT_EQ(600, st.longest);
    ASSERT_EQ(1, st.recent_count);
}

TEST(the_last_plays_keep_the_newest)
{
    begin();
    for (int i = 1; i <= ACTIVITY_RECENT_PLAYS + 3; i++)
        activityStats_add(&st, i * 100, false, false);
    activityStats_end(&st);
    ASSERT_EQ(ACTIVITY_RECENT_PLAYS, st.recent_count);
    ASSERT_EQ(400, st.recent[0]);
    ASSERT_EQ((ACTIVITY_RECENT_PLAYS + 3) * 100, st.recent[ACTIVITY_RECENT_PLAYS - 1]);
}

static const ActivityKey keys[] = {
    {"GBA/Zelda.gba", 10}, {"SFC/Mario.sfc", 40}, {"gba/Metroid.gba", 30}, {"PORTS/Shortcuts/Doom.port", 20}, {NULL, 5}};

TEST(the_console_is_the_folder_in_roms)
{
    char c[ACTIVITY_CONSOLE_LEN];
    activityView_console("PORTS/Shortcuts/Doom.port", c);
    ASSERT_STREQ("PORTS", c);
    activityView_console("/mnt/SDCARD/Roms/GB/a.gb", c);
    ASSERT_STREQ("GB", c);
    activityView_console("alone.gb", c);
    ASSERT_STREQ("", c);
    activityView_console(NULL, c);
    ASSERT_STREQ("", c);
}

TEST(each_console_once_in_order)
{
    char out[8][ACTIVITY_CONSOLE_LEN];
    ASSERT_EQ(3, activityView_consoles(keys, 5, out, 8));
    ASSERT_STREQ("GBA", out[0]);
    ASSERT_STREQ("PORTS", out[1]);
    ASSERT_STREQ("SFC", out[2]);
    ASSERT_EQ(2, activityView_consoles(keys, 5, out, 2));
}

TEST(most_played_keeps_the_order_given)
{
    int out[5];
    ASSERT_EQ(5, activityView_build(keys, 5, ACTIVITY_MOST_PLAYED, NULL, out));
    for (int i = 0; i < 5; i++)
        ASSERT_EQ(i, out[i]);
}

TEST(last_played_goes_by_the_newest_row)
{
    int out[5];
    ASSERT_EQ(5, activityView_build(keys, 5, ACTIVITY_LAST_PLAYED, NULL, out));
    ASSERT_EQ(1, out[0]);
    ASSERT_EQ(2, out[1]);
    ASSERT_EQ(3, out[2]);
    ASSERT_EQ(0, out[3]);
    ASSERT_EQ(4, out[4]);
}

TEST(one_console_in_both_cases_of_its_name)
{
    int out[5];
    ASSERT_EQ(2, activityView_build(keys, 5, ACTIVITY_LAST_PLAYED, "GBA", out));
    ASSERT_EQ(2, out[0]);
    ASSERT_EQ(0, out[1]);
    ASSERT_EQ(0, activityView_build(keys, 5, ACTIVITY_MOST_PLAYED, "PS", out));
}

/* Thirteen tries under a minute read "1 play, 2m 14s on average" (seen on
 * the Plus) */
TEST(a_game_only_tried_says_so)
{
    char out[128];
    activityView_details(out, sizeof(out), ACTIVITY_MOST_PLAYED, 0, "2m 14s", "");
    ASSERT_STREQ(out, "No play over a minute");
    activityView_details(out, sizeof(out), ACTIVITY_LAST_PLAYED, 0, "2m 14s", "");
    ASSERT_STREQ(out, "No play over a minute");
    activityView_details(out, sizeof(out), ACTIVITY_MOST_PLAYED, 1, "1m 3s", "1m 3s");
    ASSERT_STREQ(out, "1 play \xc2\xb7 1m 3s on average");
    activityView_details(out, sizeof(out), ACTIVITY_MOST_PLAYED, 35, "2m 58s", "2m 54s");
    ASSERT_STREQ(out, "35 plays \xc2\xb7 2m 58s on average");
    activityView_details(out, sizeof(out), ACTIVITY_LAST_PLAYED, 35, "2m 58s", "2m 54s");
    ASSERT_STREQ(out, "Last play 2m 54s");
}

int main(void)
{
    RUN_TEST(resumed_rows_belong_to_the_play_before);
    RUN_TEST(a_game_opened_for_a_moment_is_not_a_play);
    RUN_TEST(a_short_start_then_resumed_is_a_play);
    RUN_TEST(only_a_resumed_row_is_a_play);
    RUN_TEST(an_imported_total_is_not_the_longest_play);
    RUN_TEST(the_last_plays_keep_the_newest);
    RUN_TEST(the_console_is_the_folder_in_roms);
    RUN_TEST(each_console_once_in_order);
    RUN_TEST(most_played_keeps_the_order_given);
    RUN_TEST(last_played_goes_by_the_newest_row);
    RUN_TEST(one_console_in_both_cases_of_its_name);
    RUN_TEST(a_game_only_tried_says_so);
    TEST_REPORT();
    return test_failures;
}
