/**
 * @file test_all_games.c
 * @brief Tests for src/tweaks/all_games.h (production header)
 *
 * Tweaks > Look and feel > All games: on or off as Emu/AllGames/config.json
 * says ("hide"), and the message after script/all_games.sh.
 *
 * Build and run: make -f Makefile.unit test_all_games
 */

#include <stdlib.h>
#include <unistd.h>

#include "../src/tweaks/all_games.h"
#include "onion_test.h"

TEST(hide_as_open_mainui_reads_it)
{
    ASSERT_TRUE(allGames_hiddenIn("{\n\t\"hide\":\t1,\n\t\"order\":\t20\n}"));
    ASSERT_TRUE(allGames_hiddenIn("{\"hide\": true}"));
    ASSERT_TRUE(allGames_hiddenIn("{\"hide\" : 2}"));
    ASSERT_FALSE(allGames_hiddenIn("{\"hide\": 0}"));
    ASSERT_FALSE(allGames_hiddenIn("{\"hide\": false}"));
    ASSERT_FALSE(allGames_hiddenIn("{\"label\": \"All games\"}"));
    ASSERT_FALSE(allGames_hiddenIn("{\"hidebios\": 1}"));
    ASSERT_FALSE(allGames_hiddenIn(NULL));
}

TEST(off_until_the_entry_is_made)
{
    char path[] = "/tmp/test_all_games_XXXXXX";
    int fd = mkstemp(path);
    ASSERT_TRUE(fd >= 0);
    ASSERT_TRUE(write(fd, "{\"hide\": 0}", 11) == 11);
    close(fd);
    ASSERT_TRUE(allGames_isShown(path));
    FILE *fp = fopen(path, "w");
    fputs("{\"label\": \"All games\", \"hide\": 1}", fp);
    fclose(fp);
    ASSERT_FALSE(allGames_isShown(path));
    unlink(path);
    ASSERT_FALSE(allGames_isShown(path));
}

TEST(the_count_alone)
{
    char out[256];
    allGames_message(0, "7402\n", out, sizeof(out));
    ASSERT_STREQ(out, "7402 games in the list.\n \nPress A to close");
    allGames_message(0, "1\n", out, sizeof(out));
    ASSERT_STREQ(out, "1 game in the list.\n \nPress A to close");
}

TEST(the_consoles_never_opened_are_named)
{
    char out[256];
    allGames_message(0, "52\nNDS\nPSX\n", out, sizeof(out));
    ASSERT_STREQ(out, "52 games in the list.\nNot in it, never opened:\nNDS, PSX\n \nPress A to close");
}

TEST(many_consoles_on_three_short_lines_then_dots)
{
    char out[512];
    allGames_message(0, "9\nARCADE\nATARI\nCOLECO\nCOMMODORE\nCPS3\nDOS\nFC\nFDS\nGB\nGBA\nGBC\nGG\n"
                        "LYNX\nMD\nMS\nNDS\nNEOGEO\nPCE\nPSX\nSATURN\nSFC\n",
                     out, sizeof(out));
    // the first line is the count, then the heading, then at most 3 lines
    int newlines = 0;
    for (const char *p = out; *p; p++) {
        if (*p == '\n')
            newlines++;
    }
    // then the closing hint after an empty line
    ASSERT_EQ(newlines, 6);
    size_t len = strlen(out);
    const char *hint = "\n \nPress A to close";
    ASSERT_TRUE(len > strlen(hint));
    ASSERT_STREQ(out + len - strlen(hint), hint);
    out[len - strlen(hint)] = '\0';
    const char *last = strrchr(out, '\n') + 1;
    ASSERT_TRUE(strlen(last) <= 34 + 5);
    len = strlen(out);
    ASSERT_STREQ(out + len - 5, ", ...");
}

TEST(nothing_to_list_or_a_failure)
{
    char out[256];
    allGames_message(2, "0\nGBA\n", out, sizeof(out));
    ASSERT_STREQ(out, "No game lists yet: open your\nconsoles once, then try again.\n \nPress A to close");
    allGames_message(1, NULL, out, sizeof(out));
    ASSERT_STREQ(out, "The list could not be made.\n \nPress A to close");
    allGames_message(0, "", out, sizeof(out));
    ASSERT_STREQ(out, "The list could not be made.\n \nPress A to close");
    allGames_message(0, "garbage", out, sizeof(out));
    ASSERT_STREQ(out, "The list could not be made.\n \nPress A to close");
}

TEST(the_dots_have_room_under_the_text)
{
    // as tools.h's "Applying tool...\n \n \n ": the text, then three
    // empty lines where the dots are drawn
    const char *busy = ALL_GAMES_BUSY;
    ASSERT_STREQ(busy, "Making the list...\n \n \n ");
}

TEST(a_small_buffer_stays_terminated)
{
    char out[30];
    allGames_message(0, "52\nNINTENDO_DS_LONG_NAME\nPSX\n", out, sizeof(out));
    ASSERT_TRUE(strlen(out) < sizeof(out));
    // no room for the hint either: the count alone, whole
    ASSERT_STREQ(out, "52 games in the list.");
}

int main(void)
{
    RUN_TEST(hide_as_open_mainui_reads_it);
    RUN_TEST(off_until_the_entry_is_made);
    RUN_TEST(the_count_alone);
    RUN_TEST(the_consoles_never_opened_are_named);
    RUN_TEST(many_consoles_on_three_short_lines_then_dots);
    RUN_TEST(nothing_to_list_or_a_failure);
    RUN_TEST(a_small_buffer_stays_terminated);
    RUN_TEST(the_dots_have_room_under_the_text);
    TEST_REPORT();
    return test_failures;
}
