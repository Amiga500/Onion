/**
 * @file test_readable_hint.c
 * @brief Tests for src/common/theme/readable_hint.h (production header)
 *
 * Text that must be read in the hint font (dialog buttons, Kids Mode's
 * video lengths, the GameSwitcher's hardcore note). NanoSwitch sets the
 * hint font to size 1 to hide its footer words: that text was gone. Below
 * 12 the font is used at 20; otherwise the theme's own size (0) is kept,
 * so Silky RedOnion looks the same.
 *
 * Build and run: cc -o /tmp/t test_readable_hint.c && /tmp/t
 * (test_scripts.sh: hint_text_readable_with_hidden_hints)
 */

#include "../src/common/theme/readable_hint.h"
#include "onion_test.h"

TEST(a_hidden_hint_font_gets_a_readable_size)
{
    ASSERT_EQ(hint_readableSize(1), 20);
    ASSERT_EQ(hint_readableSize(0), 20);
    ASSERT_EQ(hint_readableSize(11), 20);
}

TEST(the_theme_size_kept_otherwise)
{
    ASSERT_EQ(hint_readableSize(12), 0);
    ASSERT_EQ(hint_readableSize(18), 0);
    ASSERT_EQ(hint_readableSize(25), 0); /* Silky RedOnion */
}

/* Hint 36-40: taller than the buttons, the note wider than the screen */
TEST(a_huge_hint_font_gets_a_readable_size)
{
    ASSERT_EQ(hint_readableSize(29), 20);
    ASSERT_EQ(hint_readableSize(36), 20); /* RetroRama */
    ASSERT_EQ(hint_readableSize(40), 20); /* Hippo Stock, Oransje, GBMini */
    ASSERT_EQ(hint_readableSize(28), 0);
}

int main(void)
{
    RUN_TEST(a_hidden_hint_font_gets_a_readable_size);
    RUN_TEST(the_theme_size_kept_otherwise);
    RUN_TEST(a_huge_hint_font_gets_a_readable_size);
    TEST_REPORT();
    return test_failures;
}
