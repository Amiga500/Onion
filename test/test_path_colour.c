/**
 * @file test_path_colour.c
 * @brief The header's path colour (src/common/theme/render/path_colour.h):
 * the title colour, 65% over the bar.
 */
#include "../src/common/theme/render/path_colour.h"
#include "onion_test.h"

/* zazzagone's light green bar, dark green titles: a darker green, not grey */
TEST(a_tinted_theme_keeps_its_hue)
{
    unsigned char r = header_pathChannel(44, 160), g = header_pathChannel(58, 186),
                  b = header_pathChannel(34, 112);
    ASSERT_EQ(r, 85);
    ASSERT_EQ(g, 103);
    ASSERT_EQ(b, 61);
    ASSERT_TRUE(g > r && r > b); /* green stays green */
}

/* Between the title and the bar: softer than the title, never the bar */
TEST(between_the_title_and_the_bar)
{
    ASSERT_EQ(header_pathChannel(255, 30), 176); /* Silky: white over 30 */
    ASSERT_EQ(header_pathChannel(30, 220), 97);  /* dark title, light bar */
    ASSERT_EQ(header_pathChannel(200, 200), 200);
    ASSERT_EQ(header_pathChannel(0, 0), 0);
    ASSERT_EQ(header_pathChannel(255, 255), 255);
}

int main(void)
{
    RUN_TEST(a_tinted_theme_keeps_its_hue);
    RUN_TEST(between_the_title_and_the_bar);
    TEST_REPORT();
    return test_failures;
}
