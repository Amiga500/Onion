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

int main(void)
{
    RUN_TEST(impossible_reading_is_not_used);
    RUN_TEST(one_bad_sample_does_not_move_the_level);
    RUN_TEST(few_samples);
    TEST_REPORT();
    return test_failures;
}
