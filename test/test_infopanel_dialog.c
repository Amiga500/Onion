/**
 * @file test_infopanel_dialog.c
 * @brief Tests for src/infoPanel/dialog_mode.h (production header)
 *
 * infoPanel's plain messages ("Not available for this game", Netplay's
 * questions...) were one line on a whole page with a header and a footer.
 * They are now drawn in the dialog box of the other confirmations, over
 * the screen that was shown; the Loading/saving screen "Message only" and
 * long messages keep the full page.
 *
 * Build and run: make -f Makefile.unit test_infopanel_dialog
 */

#include "../src/infoPanel/dialog_mode.h"
#include "onion_test.h"

TEST(line_count_counts_both_kinds_of_break)
{
    ASSERT_EQ(infoPanel_lineCount(NULL), 0);
    ASSERT_EQ(infoPanel_lineCount(""), 0);
    ASSERT_EQ(infoPanel_lineCount("Script not found"), 1);
    // scripts pass the two characters \n (sh leaves them as they are)
    ASSERT_EQ(infoPanel_lineCount("Not available for this game\\n(.zip files)"), 2);
    ASSERT_EQ(infoPanel_lineCount("a\nb\\nc"), 3);
}

TEST(a_plain_message_uses_the_dialog)
{
    ASSERT_TRUE(infoPanel_useDialog("Game core (.zip)", "Not available for this game\\n(.zip files)", false));
    ASSERT_TRUE(infoPanel_useDialog(NULL, "Script not found", false));
}

TEST(a_message_that_stays_up_keeps_its_page)
{
    // Netplay and the Scraper show status after status with --persistent,
    // each infoPanel over the last one's screen: in the box the screen got
    // darker each time and the wider boxes before stayed around it.
    ASSERT_FALSE(infoPanel_useDialog("Netplay", "Connecting to the host...", true));
    ASSERT_FALSE(infoPanel_useDialog("Scraper", "Deleting...", true));
    ASSERT_FALSE(infoPanel_useDialog("Ports Import", "Scanning...", true));
}

TEST(the_loading_screen_option_keeps_its_page)
{
    // Tweaks > Loading/saving screen: "Message only" = infoPanel --message LOADING --persistent
    ASSERT_FALSE(infoPanel_useDialog(NULL, "LOADING", true));
    ASSERT_FALSE(infoPanel_useDialog("", "SAVING", true));
}

TEST(long_messages_keep_the_page)
{
    ASSERT_TRUE(infoPanel_useDialog("T", "1\\n2\\n3\\n4\\n5\\n6", false));
    // "SD card is read-only": 8 lines, its font would shrink in the box
    ASSERT_FALSE(infoPanel_useDialog("T", "1\\n2\\n3\\n4\\n5\\n6\\n7", false));
}

TEST(no_message_no_dialog)
{
    ASSERT_FALSE(infoPanel_useDialog("Title", "", false));
    ASSERT_FALSE(infoPanel_useDialog("Title", NULL, false));
}

TEST(newlines_unescaped_in_place)
{
    char m[64] = "Hide game\\nA hidden game\\nis there.";
    infoPanel_unescapeNewlines(m);
    ASSERT_TRUE(strcmp(m, "Hide game\nA hidden game\nis there.") == 0);
    char lone[8] = "a\\";
    infoPanel_unescapeNewlines(lone);
    ASSERT_TRUE(strcmp(lone, "a\\") == 0);
    infoPanel_unescapeNewlines(NULL);
}

TEST(page_turned_upright)
{
    // 3x2 page with a stride of 4: the panel is upside down
    const uint32_t page[8] = {1, 2, 3, 99, 4, 5, 6, 99};
    uint32_t out[6] = {0};
    infoPanel_rotate180(out, page, 3, 2, 4);
    const uint32_t want[6] = {6, 5, 4, 3, 2, 1};
    for (int i = 0; i < 6; i++)
        ASSERT_EQ(out[i], want[i]);
}

TEST(black_screen_detected_alpha_ignored)
{
    const uint32_t black[3] = {0xFF000000, 0x00000000, 0xFF000000};
    const uint32_t picture[3] = {0xFF000000, 0xFF000001, 0};
    ASSERT_TRUE(infoPanel_allBlack(black, 3));
    ASSERT_FALSE(infoPanel_allBlack(picture, 3));
}

/* --ok: a notice with nothing to cancel gets A's button alone; a question
 * keeps B and A; --auto has none. */
TEST(ok_only_notice_has_a_alone)
{
    ASSERT_EQ(infoPanel_dialogButtons(true, true), INFOPANEL_BUTTONS_A);
    ASSERT_EQ(infoPanel_dialogButtons(true, false), INFOPANEL_BUTTONS_B_A);
    ASSERT_EQ(infoPanel_dialogButtons(false, true), INFOPANEL_BUTTONS_NONE);
    ASSERT_EQ(infoPanel_dialogButtons(false, false), INFOPANEL_BUTTONS_NONE);
}

int main(void)
{
    printf("\n=== infoPanel messages in the dialog box ===\n\n");
    RUN_TEST(line_count_counts_both_kinds_of_break);
    RUN_TEST(a_plain_message_uses_the_dialog);
    RUN_TEST(a_message_that_stays_up_keeps_its_page);
    RUN_TEST(the_loading_screen_option_keeps_its_page);
    RUN_TEST(long_messages_keep_the_page);
    RUN_TEST(no_message_no_dialog);
    RUN_TEST(newlines_unescaped_in_place);
    RUN_TEST(page_turned_upright);
    RUN_TEST(black_screen_detected_alpha_ignored);
    RUN_TEST(ok_only_notice_has_a_alone);
    TEST_REPORT();
    return test_failures;
}
