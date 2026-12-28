/**
 * @file test_dialog_width.c
 * @brief Tests for src/common/theme/render/dialog_width.h (production header)
 *
 * A dialog without buttons ("Done", "LOADING", "State saved") was always a
 * 500 px box with one short word in it. It is now as wide as its title or
 * its longest line plus the margins, at least 240 px, at most 500 px; with
 * buttons it stays 500 px.
 *
 * Build and run: cc -I../src/common -o /tmp/t test_dialog_width.c && /tmp/t
 * (test_scripts.sh: dialog_box_fits_its_text)
 */

#include "../src/common/theme/render/dialog_width.h"
#include "onion_test.h"

// The values dialog.h passes at g_scale 1 (640x480)
#define PAD 24
#define MIN_W 240
#define MAX_W 500

TEST(a_short_notice_gets_the_minimum)
{
    // "Done" under a short title, "LOADING" alone
    ASSERT_EQ(dialog_boxWidth(60, 50, PAD, MIN_W, MAX_W, false), MIN_W);
    ASSERT_EQ(dialog_boxWidth(0, 110, PAD, MIN_W, MAX_W, false), MIN_W);
    // nothing at all (infoPanel's " " / " ")
    ASSERT_EQ(dialog_boxWidth(0, 0, PAD, MIN_W, MAX_W, false), MIN_W);
}

TEST(the_box_follows_the_widest_of_title_and_text)
{
    ASSERT_EQ(dialog_boxWidth(300, 120, PAD, MIN_W, MAX_W, false), 300 + 2 * PAD);
    ASSERT_EQ(dialog_boxWidth(120, 310, PAD, MIN_W, MAX_W, false), 310 + 2 * PAD);
}

TEST(long_text_keeps_the_old_width)
{
    // text fitted to the widest box (452 px inside), or wider at the
    // smallest font: never more than the old box
    ASSERT_EQ(dialog_boxWidth(0, MAX_W - 2 * PAD, PAD, MIN_W, MAX_W, false), MAX_W);
    ASSERT_EQ(dialog_boxWidth(700, 10, PAD, MIN_W, MAX_W, false), MAX_W);
}

TEST(with_buttons_the_box_is_unchanged)
{
    ASSERT_EQ(dialog_boxWidth(60, 50, PAD, MIN_W, MAX_W, true), MAX_W);
    ASSERT_EQ(dialog_boxWidth(0, 0, PAD, MIN_W, MAX_W, true), MAX_W);
}

/* canvas_ui.h cui_fit: names cut with "..." */
TEST(text_is_cut_between_characters)
{
    const char *s = "a\xc3\xa8\xe2\x82\xac!"; /* 1, 2, 3 and 1 bytes */
    const int cut[] = {0, 1, 1, 3, 3, 3, 6, 7};
    for (size_t n = 0; n < 8; n++)
        ASSERT_EQ((int)dialog_cutAt(s, n), cut[n]);
}

TEST(scaled_limits)
{
    // Mini v4 (g_scale 1.175): 282 .. 587, pad 28
    ASSERT_EQ(dialog_boxWidth(40, 40, 28, 282, 587, false), 282);
    ASSERT_EQ(dialog_boxWidth(400, 40, 28, 282, 587, false), 456);
    ASSERT_EQ(dialog_boxWidth(600, 40, 28, 282, 587, false), 587);
}

TEST(the_progress_dots_fit_in_the_minimum)
{
    // theme_renderDialogProgress: three dots 32 px apart around the
    // screen's centre, the box centred too; the theme's dot is 8 px, 24 leaves room
    int dot_w = 24;
    ASSERT_TRUE(64 + dot_w <= MIN_W - 2 * PAD);
}

// A's button: on the right next to B's, in the middle when alone
TEST(a_button_alone_is_centred)
{
    int bw = (MAX_W - 2 * PAD - 12) / 2;
    ASSERT_EQ(dialog_buttonAX(70, MAX_W, PAD, bw, 12, false), 70 + PAD + bw + 12);
    int x = dialog_buttonAX(70, MAX_W, PAD, bw, 12, true);
    ASSERT_EQ(x - 70, 70 + MAX_W - (x + bw));
    ASSERT_EQ(x, 70 + (MAX_W - bw) / 2);
}

// Themes' "Loading themes..." (canvas_ui.h cui_noticeBox) was a 500 px
// box with one short line: it follows its text now, 240 to 500 px
TEST(a_canvas_notice_follows_its_text)
{
    ASSERT_EQ(dialog_noticeWidth(90, 150), 240);       // "THEMES", "Loading themes..."
    ASSERT_EQ(dialog_noticeWidth(90, 260), 260 + 48);  // "Installing the theme..."-ish
    ASSERT_EQ(dialog_noticeWidth(90, 700), 500);       // a long line: the old width
    ASSERT_EQ(dialog_noticeWidth(300, 100), 300 + 48); // a long title
}

int main(void)
{
    printf("\n=== Dialog box width ===\n\n");
    RUN_TEST(a_short_notice_gets_the_minimum);
    RUN_TEST(a_canvas_notice_follows_its_text);
    RUN_TEST(a_button_alone_is_centred);
    RUN_TEST(the_box_follows_the_widest_of_title_and_text);
    RUN_TEST(long_text_keeps_the_old_width);
    RUN_TEST(with_buttons_the_box_is_unchanged);
    RUN_TEST(scaled_limits);
    RUN_TEST(text_is_cut_between_characters);
    RUN_TEST(the_progress_dots_fit_in_the_minimum);
    TEST_REPORT();
    return test_failures;
}
