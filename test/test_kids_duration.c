/**
 * @file test_kids_duration.c
 * @brief Kids Mode's video duration probes (src/kidsMode/duration_probe.h,
 * the header kidui uses): one at a time, only for a video that stays
 * selected, a failure written down so it is not probed again.
 *
 * Build and run: make -f Makefile.unit test_kids_duration
 */

#include "../src/kidsMode/duration_probe.h"
#include "onion_test.h"

TEST(parse_seconds)
{
    ASSERT_EQ(duration_parse("0"), 0);
    ASSERT_EQ(duration_parse("754\n"), 754);
    ASSERT_EQ(duration_parse("7200\r\n"), 7200);
}

/* "x" (written after a failure): failed, no new probe at every visit. An
 * empty file (older kidui made it at the start; a probe cut short left it
 * empty): not known, probed again once. */
TEST(parse_failure_marks)
{
    ASSERT_EQ(duration_parse(""), DURATION_NONE);
    ASSERT_EQ(duration_parse("\n"), DURATION_NONE);
    ASSERT_EQ(duration_parse(NULL), DURATION_NONE);
    ASSERT_EQ(duration_parse("x\n"), DURATION_FAILED);
    ASSERT_EQ(duration_parse("-5"), DURATION_FAILED);
    ASSERT_EQ(duration_parse("12abc"), DURATION_FAILED);
    ASSERT_TRUE(duration_parse("9999999999") == DURATION_FAILED); /* too long */
}

/* Scrolling past starts nothing; a video kept selected 400 ms does, but
 * not while another probe runs */
TEST(start_only_when_kept_and_none_running)
{
    ASSERT_FALSE(duration_should_start(false, true, 1000, 1000));
    ASSERT_FALSE(duration_should_start(false, true, 1000, 1399));
    ASSERT_TRUE(duration_should_start(false, true, 1000, 1400));
    ASSERT_FALSE(duration_should_start(true, true, 1000, 5000));
    ASSERT_FALSE(duration_should_start(false, false, 1000, 5000));
    /* SDL_GetTicks wrapping */
    ASSERT_TRUE(duration_should_start(false, true, 0xFFFFFF00u, 0x00000300u));
}

TEST(finish_writes_seconds_or_x)
{
    char out[16];
    duration_finish("125\n", out, sizeof(out));
    ASSERT_STREQ(out, "125\n");
    duration_finish("", out, sizeof(out)); /* printed nothing: failed */
    ASSERT_STREQ(out, "x\n");
    duration_finish("garbage", out, sizeof(out));
    ASSERT_STREQ(out, "x\n");
    ASSERT_EQ(duration_parse("x\n"), DURATION_FAILED); /* read back: failed */
}

int main(void)
{
    RUN_TEST(parse_seconds);
    RUN_TEST(parse_failure_marks);
    RUN_TEST(start_only_when_kept_and_none_running);
    RUN_TEST(finish_writes_seconds_or_x);
    TEST_REPORT();
    return test_failures;
}
