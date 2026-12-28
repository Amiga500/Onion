/**
 * @file test_key_boost.c
 * @brief Tests for src/keymon/key_boost.h (production header) and its use
 *
 * A key press raises the CPU's lowest clock to its highest one until half a
 * second after the last key, only with the ondemand governor, and it always
 * goes back to what it was, after a crash too.
 *
 * Build and run: make -f Makefile.unit test_key_boost
 */

// In a directory made for the test
#define KEY_BOOST_CPU ""
#define KEY_BOOST_STATE "state"
#include "../src/keymon/key_boost.h"
#include "onion_test.h"

static char keymon[1 << 18];

static void put(const char *name, const char *text)
{
    FILE *fp = fopen(name, "w");
    fputs(text, fp);
    fclose(fp);
}

static const char *get(const char *name)
{
    static char text[32];
    memset(text, 0, sizeof(text));
    FILE *fp = fopen(name, "r");
    if (fp) {
        fread(text, 1, sizeof(text) - 1, fp);
        fclose(fp);
    }
    text[strcspn(text, "\n")] = '\0';
    return text;
}

// All seven digits long: a write does not empty the file, as the kernel's does
static void cpu(const char *governor, const char *min, const char *max)
{
    put("scaling_governor", governor);
    put("scaling_min_freq", min);
    put("scaling_max_freq", max);
    unlink("state");
}

TEST(from_a_key_to_half_a_second_after_the_last)
{
    KeyBoost b = {0};
    cpu("ondemand\n", "0400000\n", "1200000\n");
    ASSERT_EQ(keyBoost_waitMs(&b, 1000), -1);
    keyBoost_key(&b, 1000);
    ASSERT_STREQ(get("scaling_min_freq"), "1200000");
    ASSERT_EQ(keyBoost_waitMs(&b, 1000), 500);
    keyBoost_key(&b, 1400); // held, or the next one
    ASSERT_EQ(keyBoost_waitMs(&b, 1500), 400);
    ASSERT_EQ(keyBoost_waitMs(&b, 1900), 0);
    keyBoost_end(&b);
    ASSERT_STREQ(get("scaling_min_freq"), "0400000");
    ASSERT_EQ(keyBoost_waitMs(&b, 1900), -1);
    keyBoost_key(&b, 9000); // and again
    ASSERT_STREQ(get("scaling_min_freq"), "1200000");
    keyBoost_end(&b);
    ASSERT_STREQ(get("scaling_min_freq"), "0400000");
}

TEST(a_clock_chosen_by_others_is_left_alone)
{
    static const char *const governors[] = {"userspace\n", "powersave\n", "performance\n", ""};
    for (int i = 0; i < 4; i++) {
        KeyBoost b = {0};
        cpu(governors[i], "0400000\n", "1200000\n");
        keyBoost_key(&b, 1000);
        ASSERT_STREQ(get("scaling_min_freq"), "0400000");
        ASSERT_EQ(keyBoost_waitMs(&b, 1000), -1);
        ASSERT_NE(access("state", F_OK), 0);
    }
}

// It must not come back lower than the player's
TEST(the_lowest_clock_may_change_between_keys)
{
    KeyBoost b = {0};
    cpu("ondemand\n", "0400000\n", "1200000\n");
    keyBoost_key(&b, 1000);
    keyBoost_end(&b);
    put("scaling_min_freq", "0800000\n");
    keyBoost_key(&b, 5000);
    ASSERT_STREQ(get("state"), "0800000");
    keyBoost_end(&b);
    ASSERT_STREQ(get("scaling_min_freq"), "0800000");
    put("scaling_min_freq", "1200000\n"); // always at the highest: nothing to do
    keyBoost_key(&b, 9000);
    ASSERT_EQ(keyBoost_waitMs(&b, 9000), -1);
    ASSERT_STREQ(get("state"), "0800000");
}

TEST(after_a_crash_the_clock_goes_back)
{
    KeyBoost b = {0};
    cpu("ondemand\n", "0400000\n", "1200000\n");
    keyBoost_recover(); // nothing was left on
    ASSERT_STREQ(get("scaling_min_freq"), "0400000");
    keyBoost_key(&b, 1000);
    ASSERT_STREQ(get("state"), "0400000");
    keyBoost_recover(); // the new keymon
    ASSERT_STREQ(get("scaling_min_freq"), "0400000");
}

TEST(without_the_kernels_files)
{
    KeyBoost b = {0};
    cpu("ondemand\n", "0400000\n", "1200000\n");
    unlink("scaling_max_freq");
    keyBoost_key(&b, 1000);
    ASSERT_EQ(keyBoost_waitMs(&b, 1000), -1);
    unlink("scaling_governor");
    unlink("scaling_min_freq");
    keyBoost_key(&b, 1000);
    keyBoost_end(&b);
    ASSERT_NE(access("scaling_min_freq", F_OK), 0);
}

TEST(the_milliseconds_start_again_from_zero)
{
    KeyBoost b = {.on = true, .last_key_ms = 0xFFFFFF00u};
    ASSERT_EQ(keyBoost_waitMs(&b, 0x00000010u), 500 - 0x110);
    ASSERT_EQ(keyBoost_waitMs(&b, 0x00000200u), 0);
}

// Ended before a standby and when keymon is stopped, never in a game
TEST(keymon_uses_it)
{
    const char *standby = strstr(keymon, "void suspend_exec(int timeout, bool by_lid)\n{");
    const char *quit = strstr(keymon, "void quit(int exitcode)\n{");
    ASSERT_NOT_NULL(standby);
    ASSERT_NOT_NULL(quit);
    const char *end = strstr(standby, "keyBoost_end(&key_boost);");
    ASSERT_TRUE(end && end < strstr(standby, "keyinput_disable();"));
    end = strstr(quit, "keyBoost_end(&key_boost);");
    ASSERT_TRUE(end && end < strstr(quit, "exit(exitcode);"));
    int keys = 0;
    for (const char *p = keymon; (p = strstr(p, "keyBoost_key(&key_boost")); p++, keys++) {
        char before[120] = "";
        memcpy(before, p - 100, 100);
        ASSERT_NOT_NULL(strstr(before, "!= MODE_GAME)"));
        ASSERT_NOT_NULL(strstr(before, "val != RELEASED"));
    }
    ASSERT_EQ(keys, 2);
    ASSERT_NOT_NULL(strstr(keymon, "keyBoost_recover();"));
    ASSERT_NOT_NULL(strstr(keymon, "poll_timeout_ms = boost_wait;"));
}

int main(void)
{
    char dir[] = "/tmp/key_boost.XXXXXX";
    FILE *fp = fopen("../src/keymon/keymon.c", "r");
    if (!fp || !fread(keymon, 1, sizeof(keymon) - 1, fp) || !mkdtemp(dir) || chdir(dir) != 0)
        return 1;
    fclose(fp);
    printf("\n=== key_boost.h Unit Tests ===\n\n");
    RUN_TEST(from_a_key_to_half_a_second_after_the_last);
    RUN_TEST(a_clock_chosen_by_others_is_left_alone);
    RUN_TEST(the_lowest_clock_may_change_between_keys);
    RUN_TEST(after_a_crash_the_clock_goes_back);
    RUN_TEST(without_the_kernels_files);
    RUN_TEST(the_milliseconds_start_again_from_zero);
    RUN_TEST(keymon_uses_it);
    unlink("scaling_governor");
    unlink("scaling_min_freq");
    unlink("scaling_max_freq");
    unlink("state");
    rmdir(dir);
    TEST_REPORT();
    return test_failures;
}
