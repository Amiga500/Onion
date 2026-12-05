/**
 * @file test_prompt_colour.c
 * @brief Tests for src/prompt/prompt_colour.h
 *
 * The prompt's message took the theme's grid colour, the background's own
 * on Onion Boy, Analogue, Analogue Blanche: then the list colour is used.
 *
 * Build and run: cc -o /tmp/t test_prompt_colour.c && /tmp/t
 * (test_scripts.sh: prompt_message_readable)
 */

#include "../src/prompt/prompt_colour.h"
#include "onion_test.h"

TEST(silky_redonion_grey_is_kept)
{
    ASSERT_TRUE(prompt_messageUsesGrid(136, 20)); /* #888888 on dark */
}

TEST(a_grid_colour_like_the_background_is_not_used)
{
    ASSERT_FALSE(prompt_messageUsesGrid(51, 10));   /* Analogue #333333 */
    ASSERT_FALSE(prompt_messageUsesGrid(204, 245)); /* Analogue Blanche */
    ASSERT_FALSE(prompt_messageUsesGrid(165, 150)); /* Onion Boy green */
}

int main(void)
{
    RUN_TEST(silky_redonion_grey_is_kept);
    RUN_TEST(a_grid_colour_like_the_background_is_not_used);
    TEST_REPORT();
    return test_failures;
}
