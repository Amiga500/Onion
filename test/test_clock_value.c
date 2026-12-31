// Clock's values (src/clock/clock_value.h)
#include "onion_test.h"

#include "../src/clock/clock_value.h"

#include <stdint.h>
#include <time.h>

// Every year that can be chosen is one the console's 32-bit clock can hold
TEST(the_last_year_fits_the_consoles_clock)
{
    struct tm last = {.tm_year = MAX_YEAR - 1900, .tm_mon = 11, .tm_mday = 31, .tm_hour = 23, .tm_min = 59};
    ASSERT_TRUE(timegm(&last) + 14 * 3600 <= INT32_MAX); // whatever the time zone
    int v[F_COUNT] = {31, 12, MAX_YEAR, 23, 59};
    clock_step(v, F_YEAR, 1);
    ASSERT_EQ(v[F_YEAR], MIN_YEAR);
    clock_step(v, F_YEAR, -1);
    ASSERT_EQ(v[F_YEAR], 2037);
}

TEST(values_go_round_and_the_day_follows_the_month)
{
    int v[F_COUNT] = {31, 1, 2028, 23, 59};
    clock_step(v, F_MONTH, 1);
    ASSERT_EQ(v[F_DAY], 29);
    clock_step(v, F_YEAR, -1);
    ASSERT_EQ(v[F_DAY], 28);
    clock_step(v, F_DAY, 1);
    ASSERT_EQ(v[F_DAY], 1);
    clock_step(v, F_HOUR, 1);
    ASSERT_EQ(v[F_HOUR], 0);
    clock_step(v, F_MIN, 1);
    ASSERT_EQ(v[F_MIN], 0);
    ASSERT_EQ(v[F_HOUR], 0);
}

TEST(the_consoles_time_is_shown)
{
    struct tm now = {.tm_year = 126, .tm_mon = 11, .tm_mday = 31, .tm_hour = 23, .tm_min = 59};
    int v[F_COUNT];
    ASSERT_FALSE(clock_now(v, &now));
    ASSERT_TRUE(v[F_DAY] == 31 && v[F_MONTH] == 12 && v[F_YEAR] == 2026);
    ASSERT_TRUE(v[F_HOUR] == 23 && v[F_MIN] == 59);
}

TEST(a_lost_clock_shows_another_year)
{
    struct tm lost = {.tm_year = 70, .tm_mon = 0, .tm_mday = 1, .tm_hour = 0, .tm_min = 7};
    int v[F_COUNT];
    ASSERT_TRUE(clock_now(v, &lost));
    ASSERT_EQ(v[F_YEAR], DEFAULT_YEAR);
    ASSERT_TRUE(v[F_DAY] == 1 && v[F_MONTH] == 1 && v[F_MIN] == 7);
    lost.tm_year = 69; // west of Greenwich
    ASSERT_TRUE(clock_now(v, &lost));
    // the internet set it meanwhile
    lost.tm_year = 126;
    ASSERT_FALSE(clock_now(v, &lost));
    ASSERT_EQ(v[F_YEAR], 2026);
}

int main(void)
{
    RUN_TEST(the_last_year_fits_the_consoles_clock);
    RUN_TEST(values_go_round_and_the_day_follows_the_month);
    RUN_TEST(the_consoles_time_is_shown);
    RUN_TEST(a_lost_clock_shows_another_year);
    TEST_REPORT();
    return test_failures;
}
