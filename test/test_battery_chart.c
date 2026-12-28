// Battery Monitor's chart: the line drawn from the log's steps and what is
// said of a session (src/batteryMonitorUI/battery_chart.h).
#include "onion_test.h"

#include "../src/batteryMonitorUI/battery_chart.h"

TEST(steps_become_a_line)
{
    float in[60], out[60];
    unsigned char kind[60];
    for (int i = 0; i < 60; i++) {
        kind[i] = i < 40 ? BC_USE : BC_CHARGE;
        in[i] = i < 40 ? 100 - i / 10 * 10 : 10;
    }
    bc_smooth(in, kind, out, 60, 6);
    ASSERT_TRUE(out[0] == 100 && out[39] == 70); // both ends as they were
    for (int i = 1; i < 40; i++)
        ASSERT_TRUE(out[i] <= out[i - 1] + 0.001f && out[i - 1] - out[i] < 2);
    for (int i = 40; i < 60; i++) // the next stretch is not mixed in
        ASSERT_TRUE(out[i] > 9.99f && out[i] < 10.01f);
}

TEST(one_point_alone)
{
    float in[3] = {5, 80, 7}, out[3];
    unsigned char kind[3] = {BC_NONE, BC_USE, BC_LEFT};
    bc_smooth(in, kind, out, 3, 6);
    ASSERT_TRUE(out[0] == 5 && out[1] == 80 && out[2] == 7);
}

static const char *say(BcSession b)
{
    static char s[160];
    return bc_say(&b, s, sizeof(s));
}

TEST(sessions_in_words)
{
    ASSERT_STREQ("In use, 100% to 20%, 5 h 03", say((BcSession){.from = 100, .to = 20, .length = 18200}));
    ASSERT_STREQ("In use now, 90% to 60%, 1 h 24, asleep 10 h 05 (-12%)", say((BcSession){.now = true, .from = 90, .to = 60, .length = 5040, .sleep = 36300, .drop = 12}));
    ASSERT_STREQ("Charge, 2% to 100%, 2 h 22, then 0 h 40 at 100%", say((BcSession){.charge = true, .from = 2, .to = 100, .length = 8520, .tail = 2400, .tail_level = 100}));
    ASSERT_STREQ("Charge, 20% to 80%, 0 h 44 or more, off from 30% to 70%", say((BcSession){.charge = true, .from = 20, .to = 80, .length = 2640, .off_from = 30, .off_to = 70}));
    // the Mini does not know the level while it charges
    ASSERT_STREQ("Charge now, 0 h 10", say((BcSession){.charge = true, .now = true, .from = 500, .to = 500, .length = 600}));
}

TEST(never_past_its_room)
{
    char s[24];
    const BcSession b = {.from = 100, .to = 20, .length = 2000000000, .sleep = 2000000000, .drop = 99};
    bc_say(&b, s, sizeof(s));
    ASSERT_EQ(23, (int)strlen(s));
}

int main(void)
{
    RUN_TEST(steps_become_a_line);
    RUN_TEST(one_point_alone);
    RUN_TEST(sessions_in_words);
    RUN_TEST(never_past_its_room);
    TEST_REPORT();
    return test_failures;
}
