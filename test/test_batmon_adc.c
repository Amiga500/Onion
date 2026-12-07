/**
 * @file test_batmon_adc.c
 * @brief The Miyoo Mini's (283) battery ADC readings in batmon
 *        (src/batmon/adc_filter.h): an impossible reading (0 when
 *        /dev/sar was not read) is not used, and one bad sample does not
 *        move the level.
 */
#include "../src/batmon/adc_filter.h"
#include "onion_test.h"

TEST(impossible_reading_is_not_used)
{
    ASSERT_TRUE(adc_reading_ok(520));  /* 3.72 V */
    ASSERT_TRUE(adc_reading_ok(448));  /* 3.00 V, empty */
    ASSERT_FALSE(adc_reading_ok(0));   /* /dev/sar not read: 0 V, read as 0 % */
    ASSERT_FALSE(adc_reading_ok(299)); /* under 1.5 V: no battery reads that */
    ASSERT_TRUE(adc_reading_ok(300));
}

TEST(one_bad_sample_does_not_move_the_level)
{
    int dip[] = {520, 520, 520, 520, 300};
    /* the mean gave 476 (3.28 V, 9 %), which batmon then kept until the next charge */
    ASSERT_EQ(adc_smoothed(dip, 5), 520);
    int spike[] = {520, 700, 520, 518, 522};
    ASSERT_EQ(adc_smoothed(spike, 5), 520);
    int falling[] = {530, 525, 520, 515, 510};
    ASSERT_EQ(adc_smoothed(falling, 5), 520);
}

TEST(few_samples)
{
    int one[] = {512};
    ASSERT_EQ(adc_smoothed(one, 1), 512);
    /* after a standby: two samples, their mean */
    int two[] = {510, 520};
    ASSERT_EQ(adc_smoothed(two, 2), 515);
    int none[] = {0};
    ASSERT_EQ(adc_smoothed(none, 0), -1);
}

/* batmon's way: after a reset (boot, standby, charger unplugged) the
 * readings it takes at once, then one per check */
static int take(AdcWindow *w, const int *reads, int *next)
{
    for (int n = adc_window_reads(w); n > 0; n--)
        adc_window_add(w, reads[(*next)++]);
    return adc_window_level(w);
}

TEST(a_bad_reading_after_a_reset_does_not_set_the_level)
{
    AdcWindow w;
    int level;
    adc_window_reset(&w);
    /* the second reading dips: with one or two readings the level was its
     * mean, 410 (2.62 V, 0 %), kept until the next charge */
    const int reads[] = {520, 300, 520, 519, 518};
    int next = 0;
    level = take(&w, reads, &next);
    ASSERT_EQ(level, 520);
    level = take(&w, reads, &next);
    ASSERT_EQ(level, 519);
    /* a reset after a standby starts again from three */
    adc_window_reset(&w);
    const int wake[] = {505, 340, 506};
    next = 0;
    level = take(&w, wake, &next);
    ASSERT_EQ(level, 505);
    /* nothing plausible: no level, and three are tried again next time */
    adc_window_reset(&w);
    const int none[] = {0, 0, 0, 512, 513, 511};
    next = 0;
    level = take(&w, none, &next);
    ASSERT_EQ(level, -1);
    level = take(&w, none, &next);
    ASSERT_EQ(level, 512);
}

int main(void)
{
    RUN_TEST(impossible_reading_is_not_used);
    RUN_TEST(one_bad_sample_does_not_move_the_level);
    RUN_TEST(few_samples);
    RUN_TEST(a_bad_reading_after_a_reset_does_not_set_the_level);
    TEST_REPORT();
    return test_failures;
}
