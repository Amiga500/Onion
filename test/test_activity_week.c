// The Activity Tracker's days and weeks (src/playActivityUI/activity_week.h)

#include "../src/playActivityUI/activity_week.h"
#include "onion_test.h"
#include <stdlib.h>

#define AT(y, m, d, h) at(y, m, d, h)
static time_t at(int y, int m, int d, int h) // the hour here
{
    struct tm t = {.tm_year = y - 1900, .tm_mon = m - 1, .tm_mday = d, .tm_hour = h, .tm_isdst = -1};
    return mktime(&t);
}

TEST(a_day_is_the_one_here)
{
    static const char *const zones[] = {"EST5EDT", "CET-1CEST", "NZST-12NZDT", "UTC0", "UTC+11"};
    for (int z = 0; z < 5; z++) {
        setenv("TZ", zones[z], 1);
        tzset();
        const int day = aw_day(AT(2026, 12, 28, 12));
        ASSERT_EQ(day, aw_day(AT(2026, 12, 28, 0)));
        ASSERT_EQ(day, aw_day(AT(2026, 12, 28, 23)));
        ASSERT_EQ(day + 1, aw_day(AT(2026, 12, 29, 0)));
        ASSERT_EQ('M', aw_letter(day));
        // through the nights of the summer time
        ASSERT_EQ(364, aw_day(AT(2026, 12, 31, 1)) - aw_day(AT(2026, 1, 1, 23)));
    }
    setenv("TZ", "UTC0", 1);
    tzset();
}

TEST(seven_days_that_end_today)
{
    const int t = aw_day(AT(2026, 12, 28, 9));
    ASSERT_EQ(0, aw_week(t, t));
    ASSERT_EQ(0, aw_week(t - 6, t));
    ASSERT_EQ(1, aw_week(t - 7, t));
    ASSERT_EQ(6, aw_place(t, t));
    ASSERT_EQ(0, aw_place(t - 6, t));
    ASSERT_EQ(6, aw_place(t - 7, t));
    ASSERT_EQ(AW_ALL, aw_week(t + 1, t)); // from a clock that was wrong
    ASSERT_EQ(AW_ALL, aw_week(AW_NO_DAY, t));
}

TEST(a_console_without_a_clock)
{
    ASSERT_EQ(AW_NO_DAY, aw_day(0));
    ASSERT_EQ(AW_NO_DAY, aw_day(86400 * 3));
    ASSERT_EQ(AW_NO_DAY, aw_day(-5));
    ASSERT_EQ(20000, aw_today(1000, 20000));
    ASSERT_EQ(AW_NO_DAY, aw_today(1000, AW_NO_DAY));
    ASSERT_EQ(aw_day(AT(2026, 12, 28, 9)), aw_today(AT(2026, 12, 28, 9), 20000));
}

TEST(in_words)
{
    char s[80];
    const int t = aw_day(AT(2026, 12, 28, 9));
    ASSERT_STREQ("All time", aw_title(AW_ALL, t, s, sizeof(s)));
    ASSERT_STREQ("This week", aw_title(0, t, s, sizeof(s)));
    ASSERT_STREQ("Last week", aw_title(1, t, s, sizeof(s)));
    ASSERT_STREQ("8 to 14 Dec", aw_title(2, t, s, sizeof(s)));
    ASSERT_STREQ("27 Oct to 2 Nov", aw_title(8, t, s, sizeof(s)));
    ASSERT_STREQ("0 min", aw_time(0, s, sizeof(s)));
    ASSERT_STREQ("1 min", aw_time(20, s, sizeof(s)));
    ASSERT_STREQ("59 min", aw_time(3599, s, sizeof(s)));
    ASSERT_STREQ("2 h 05", aw_time(7500, s, sizeof(s)));
    ASSERT_STREQ("123 h 00", aw_time(442800, s, sizeof(s)));
    ASSERT_EQ('D', aw_month_letter(aw_month(t)));
    ASSERT_EQ(1, aw_month(t + 4) - aw_month(t)); // January
    ASSERT_EQ('J', aw_month_letter(aw_month(t + 4)));
}

TEST(against_the_week_before)
{
    char s[80];
    ASSERT_TRUE(aw_change(7200, 3600, true, s, sizeof(s)));
    ASSERT_STREQ("1 h 00 more than last week", s);
    ASSERT_FALSE(aw_change(3600, 6000, false, s, sizeof(s)));
    ASSERT_STREQ("40 min less than before", s);
    ASSERT_FALSE(aw_change(3600, 3630, true, s, sizeof(s)));
    ASSERT_STREQ("As last week", s);
    ASSERT_FALSE(aw_change(3600, 0, true, s, sizeof(s))); // the first week
    ASSERT_STREQ("", s);
}

TEST(the_page_it_opens_on)
{
    ASSERT_EQ(0, aw_first(true, 3600, 0));
    ASSERT_EQ(AW_ALL, aw_first(false, 3600, 0));
    ASSERT_EQ(AW_ALL, aw_first(true, 3600, 36000)); // the clock set only now
    ASSERT_EQ(0, aw_first(true, 36000, 3600));
}

int main(void)
{
    RUN_TEST(a_day_is_the_one_here);
    RUN_TEST(seven_days_that_end_today);
    RUN_TEST(a_console_without_a_clock);
    RUN_TEST(in_words);
    RUN_TEST(against_the_week_before);
    RUN_TEST(the_page_it_opens_on);
    TEST_REPORT();
    return test_failures;
}
