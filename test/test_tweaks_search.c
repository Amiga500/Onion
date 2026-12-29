/**
 * @file test_tweaks_search.c
 * @brief X on Tweaks' first page: search (settings_search.h)
 *
 * The rows found for a few words, those named by them first; rows a device
 * doesn't have left out; the keyboard's answer read from what it prints;
 * the last words given back to it quoted for sh. And every row of the
 * table still a label in Tweaks' sources, so a renamed row is not left
 * behind in the search.
 *
 * Build and run: make -f Makefile.unit test_tweaks_search
 */

#include "../src/tweaks/settings_search.h"
#include "onion_test.h"
#include <stdio.h>
#include <stdlib.h>

static int find(const char *q, int *res, int max)
{
    return search_find(q, NULL, res, max);
}

static bool found_label(const char *q, const char *label)
{
    int res[200];
    int n = find(q, res, 200);
    for (int i = 0; i < n; i++)
        if (strcmp(search_rows[res[i]].label, label) == 0)
            return true;
    return false;
}

TEST(words_in_any_case)
{
    ASSERT_TRUE(found_label("blue", "Blue light filter..."));
    ASSERT_TRUE(found_label("BLUE light", "Blue light filter"));
    ASSERT_TRUE(found_label("vibration", "Vibration strength"));
    ASSERT_TRUE(found_label("cpu", "CPU speed keys"));
    ASSERT_FALSE(found_label("blue zebra", "Blue light filter..."));
    ASSERT_TRUE(found_label("wait for sync", "Wait for sync on startup"));
    ASSERT_TRUE(found_label("wi-fi temporarily", "Enable Wi-Fi temporarily"));
    ASSERT_TRUE(found_label("start recorder", "Start/stop recorder"));
    ASSERT_TRUE(found_label("indicator icon", "Indicator icon"));
    ASSERT_TRUE(found_label("delete recordings", "Delete all recordings"));
    ASSERT_TRUE(found_label("reset recorder", "Reset screen recorder"));
    ASSERT_TRUE(found_label("game info size", "Game Info: text size"));
    ASSERT_TRUE(found_label("text scrolling", "Text and scrolling..."));
    ASSERT_TRUE(found_label("battery saver", "Battery saver"));
    ASSERT_TRUE(found_label("bios", "BIOS check..."));
    ASSERT_TRUE(found_label("fast boot", "Fast boot"));
    ASSERT_TRUE(found_label("clock", "Show clock"));
    ASSERT_TRUE(found_label("12-hour", "12-hour format"));
}

/* "wifi" is how many type it, and "-" is on the keyboard's symbols page */
TEST(hyphens_left_out_of_the_words_or_not)
{
    ASSERT_TRUE(found_label("wifi", "Wi-Fi power save"));
    ASSERT_TRUE(found_label("WIFI temporarily", "Enable Wi-Fi temporarily"));
    ASSERT_TRUE(found_label("wi-fi", "Wi-Fi power save"));
    ASSERT_TRUE(found_label("multidisc", "Make M3U files for multi-disc games..."));
    ASSERT_TRUE(found_label("vibra-tion", "Vibration strength"));
    ASSERT_FALSE(found_label("wifix", "Wi-Fi power save"));
    ASSERT_FALSE(search_hasWord("Wi-", "wifi", 4));
    /* the same rows both ways */
    int with[200], without[200];
    int n = find("wi-fi", with, 200);
    ASSERT_TRUE(n > 0);
    ASSERT_EQ(find("wifi", without, 200), n);
}

/* Renamed in 4.6.2: the name a row had before still finds it, among those
 * found by name, and is not shown as its name */
TEST(the_old_names_still_find_their_row)
{
    ASSERT_TRUE(found_label("miyoogamelist", "Clean up game names"));
    ASSERT_TRUE(found_label("short-name roms", "Show full arcade names"));
    ASSERT_TRUE(found_label("restore removed", "Restore play times"));
    ASSERT_TRUE(found_label("time skip", "Add hours at startup"));
    ASSERT_TRUE(found_label("x in mainui", "X in menus"));
    ASSERT_TRUE(found_label("select start", "CPU speed keys"));
    ASSERT_TRUE(found_label("theme tweaks", "Hints and notes..."));
    ASSERT_TRUE(found_label("all settings", "Tweaks first page"));
    ASSERT_TRUE(found_label("clean up", "Clean up game names"));
    int res[200];
    ASSERT_TRUE(find("indicator", res, 200) >= 2);
    ASSERT_STREQ(search_rows[res[0]].label, "On-screen bar");
    for (int i = 0; i < SEARCH_ROW_COUNT; i++)
        if (search_rows[i].before != NULL)
            ASSERT_NE(strcmp(search_rows[i].before, search_rows[i].label), 0);
}

/* A hyphen alone is still a hyphen, not every row */
TEST(a_hyphen_alone)
{
    ASSERT_TRUE(search_hasWord("Wi-Fi power save", "-", 1));
    ASSERT_FALSE(search_hasWord("Vibration strength", "-", 1));
}

TEST(nothing_for_nothing)
{
    int res[10];
    ASSERT_EQ(find("", res, 10), 0);
    ASSERT_EQ(find("   ", res, 10), 0);
    ASSERT_EQ(find("qwxz", res, 10), 0);
}

/* "screen": the rows named so first, then those on a page named so */
TEST(rows_named_by_the_words_first)
{
    int res[200];
    int n = find("screen", res, 200);
    ASSERT_TRUE(n > 3);
    bool seen_by_page = false;
    for (int i = 0; i < n; i++) {
        bool by_label = search_named(&search_rows[res[i]], "screen", 6);
        if (!by_label)
            seen_by_page = true;
        else
            ASSERT_FALSE(seen_by_page);
    }
    ASSERT_TRUE(seen_by_page); /* e.g. Volume color, in Screen */
}

TEST(at_most_max)
{
    int res[3];
    ASSERT_EQ(find("e", res, 3), 3);
}

static bool no_wifi(int needs)
{
    return needs != SEARCH_NEEDS_WIFI;
}

TEST(rows_the_device_has_not_left_out)
{
    int res[200];
    int with = search_find("ssh", NULL, res, 200);
    int without = search_find("ssh", no_wifi, res, 200);
    ASSERT_TRUE(with > 0);
    ASSERT_EQ(without, 0);
}

TEST(the_page_of_a_row)
{
    for (int i = 0; i < SEARCH_ROW_COUNT; i++) {
        const SearchRow *r = &search_rows[i];
        if (strcmp(r->label, "Volume color") == 0)
            ASSERT_STREQ(search_pageName(r), "Screen");
        if (strcmp(r->label, "Accent color") == 0)
            ASSERT_STREQ(search_pageName(r), "Look");
    }
}

TEST(every_row_opens_a_page)
{
    for (int i = 0; i < SEARCH_ROW_COUNT; i++) {
        const SearchRow *r = &search_rows[i];
        ASSERT_TRUE(r->pages[0] > SEARCH_PAGE_NONE && r->pages[0] < SEARCH_PAGE_COUNT);
        for (int d = 1; d < SEARCH_DEPTH; d++)
            ASSERT_TRUE(r->pages[d] >= SEARCH_PAGE_NONE && r->pages[d] < SEARCH_PAGE_COUNT);
    }
}

TEST(the_keyboard_answer)
{
    char out[64];
    ASSERT_TRUE(search_keyboardResult("\n\nRESULT:\nblue light\n", out, sizeof(out)));
    ASSERT_STREQ(out, "blue light");
    ASSERT_TRUE(search_keyboardResult("RESULT:\n\n", out, sizeof(out)));
    ASSERT_STREQ(out, "");
    ASSERT_FALSE(search_keyboardResult("", out, sizeof(out)));          /* cancelled */
    ASSERT_FALSE(search_keyboardResult("RESULT: x\n", out, sizeof(out))); /* not its line */
    ASSERT_TRUE(search_keyboardResult("RESULT:\nabcdefgh\n", out, 4));
    ASSERT_STREQ(out, "abc");
}

TEST(words_quoted_for_sh)
{
    char out[64];
    ASSERT_TRUE(search_shellQuote("blue", out, sizeof(out)));
    ASSERT_STREQ(out, "'blue'");
    ASSERT_TRUE(search_shellQuote("it's $HOME", out, sizeof(out)));
    ASSERT_STREQ(out, "'it'\\''s $HOME'");
    ASSERT_FALSE(search_shellQuote("toolongtext", out, 8));
}

/* Every label of the table is still a quoted label in Tweaks' sources */
TEST(every_label_still_in_the_sources)
{
    const char *files[] = {"menus.h", "main_menu.h", "game_lists.h", "network.h", "icons.h",
                           "manage_consoles_menu.h", "effects_menu.h", NULL};
    static char src[1 << 22];
    size_t len = 0;
    for (int f = 0; files[f]; f++) {
        char path[256];
        snprintf(path, sizeof(path), "../src/tweaks/%s", files[f]);
        FILE *fp = fopen(path, "r");
        ASSERT_NOT_NULL(fp);
        len += fread(src + len, 1, sizeof(src) - 1 - len, fp);
        fclose(fp);
    }
    src[len] = '\0';
    for (int i = 0; i < SEARCH_ROW_COUNT; i++) {
        char quoted[300];
        snprintf(quoted, sizeof(quoted), "\"%s\"", search_rows[i].label);
        if (strstr(src, quoted) == NULL)
            printf("    not in the sources: %s\n", quoted);
        ASSERT_NOT_NULL(strstr(src, quoted));
    }
}

/* Nothing typed, or only spaces: no search (the page of nothing found
 * is not made for it) */
TEST(an_empty_query_is_no_search)
{
    ASSERT_FALSE(search_hasWords(""));
    ASSERT_FALSE(search_hasWords("   "));
    ASSERT_FALSE(search_hasWords(NULL));
    ASSERT_TRUE(search_hasWords(" a "));
}

/* Rows shown only on some cards or devices are marked so: a result that
 * is not there opened its page on another row */
TEST(rows_not_always_there_are_marked)
{
    for (int i = 0; i < SEARCH_ROW_COUNT; i++) {
        const SearchRow *r = &search_rows[i];
        if (strcmp(r->label, "Reset settings...") == 0)
            ASSERT_EQ(r->needs, SEARCH_NEEDS_RESET);
        if (strstr(r->path, "Guest profile") != NULL || strcmp(r->label, "Guest profile...") == 0)
            ASSERT_EQ(r->needs, SEARCH_NEEDS_GUEST);
        if (strcmp(r->label, "Lid close") == 0)
            ASSERT_EQ(r->needs, SEARCH_NEEDS_285);
        if (strcmp(r->label, "LCD undervolt") == 0)
            ASSERT_EQ(r->needs, SEARCH_NEEDS_354);
        if (strcmp(r->label, "Brightness keys") == 0)
            ASSERT_EQ(r->needs, SEARCH_NEEDS_283);
        /* only on a 640x480 panel and not the Flip (menu_screen_recorder):
         * on a Mini v4 or a Flip A landed on Start/stop recorder (review) */
        if (strcmp(r->label, "Indicator icon") == 0)
            ASSERT_EQ(r->needs, SEARCH_NEEDS_REC_ICON);
    }
}

int main(void)
{
    printf("\n=== settings_search.h Unit Tests ===\n\n");
    RUN_TEST(words_in_any_case);
    RUN_TEST(hyphens_left_out_of_the_words_or_not);
    RUN_TEST(the_old_names_still_find_their_row);
    RUN_TEST(a_hyphen_alone);
    RUN_TEST(nothing_for_nothing);
    RUN_TEST(rows_named_by_the_words_first);
    RUN_TEST(at_most_max);
    RUN_TEST(rows_the_device_has_not_left_out);
    RUN_TEST(the_page_of_a_row);
    RUN_TEST(every_row_opens_a_page);
    RUN_TEST(the_keyboard_answer);
    RUN_TEST(words_quoted_for_sh);
    RUN_TEST(every_label_still_in_the_sources);
    RUN_TEST(an_empty_query_is_no_search);
    RUN_TEST(rows_not_always_there_are_marked);
    TEST_REPORT();
    return test_failures;
}
