// page_turnRow(): with NEON (unit-test-neon-arm) and without

#include "onion_test.h"

#include <string.h>

#include "../src/common/utils/page_turn.h"

TEST(a_row_comes_out_reversed_at_every_length)
{
    uint32_t from[43], to[44];
    for (int i = 0; i < 43; i++)
        from[i] = 1000 + i;
    for (int n = 0; n <= 42; n++) {
        int bad = 0;
        memset(to, 0, sizeof(to));
        page_turnRow(to, from + 1, n); // off by one: no multiple of 16
        for (int i = 0; i < n; i++)
            bad += to[i] != from[n - i];
        ASSERT_EQ(bad, 0);
        ASSERT_EQ(to[n], 0);
    }
}

int main(void)
{
    RUN_TEST(a_row_comes_out_reversed_at_every_length);
    TEST_REPORT();
    return test_failures;
}
