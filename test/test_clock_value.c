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

int main(void)
{
    RUN_TEST(the_last_year_fits_the_consoles_clock);
    RUN_TEST(values_go_round_and_the_day_follows_the_month);
    TEST_REPORT();
    return test_failures;
}
