/**
 * @file test_back_key.c
 * @brief Tests for src/common/utils/back_key.h (production header) and its use
 *
 * B pressed quickly to close a file or go up through many folders stops at
 * the top one: only a B after a pause leaves the app.
 *
 * Build and run: make -f Makefile.unit test_back_key
 */

#include "../src/common/utils/back_key.h"
#include "../src/common/utils/menu_key.h"
#include "onion_test.h"
#include <stdio.h>
#include <string.h>

TEST(the_first_one_at_the_top_leaves)
{
    BackKey b = {0};
    ASSERT_TRUE(back_leaves(&b, 100, true));
}

// The taps of a real console: 0.2 to 0.3 s from one to the next
TEST(quick_ones_stop_at_the_top)
{
    BackKey b = {0};
    ASSERT_FALSE(back_leaves(&b, 1000, false));
    ASSERT_FALSE(back_leaves(&b, 1300, false));
    ASSERT_FALSE(back_leaves(&b, 1580, true));
    ASSERT_FALSE(back_leaves(&b, 1840, true));
    ASSERT_FALSE(back_leaves(&b, 2339, true)); // each counts from the one before
    ASSERT_TRUE(back_leaves(&b, 2839, true));
}

TEST(menu_alone_counts_when_let_go)
{
    MenuKey m = {0};
    ASSERT_FALSE(menu_let_go(&m, true, false)); // pressed before the app opened
    ASSERT_FALSE(menu_let_go(&m, true, true));
    ASSERT_FALSE(menu_let_go(&m, true, true)); // its repeats
    ASSERT_TRUE(menu_let_go(&m, true, false));
    ASSERT_FALSE(menu_let_go(&m, true, false));
    // Another key let go meanwhile says nothing
    menu_let_go(&m, false, true);
    menu_let_go(&m, true, true);
    menu_let_go(&m, false, false);
    ASSERT_TRUE(menu_let_go(&m, true, false));
}

// MENU + volume: the brightness. The app went away
TEST(menu_with_another_key_is_not_for_the_app)
{
    MenuKey m = {0};
    menu_let_go(&m, true, true);
    ASSERT_FALSE(menu_let_go(&m, false, true));
    menu_let_go(&m, false, false);
    menu_let_go(&m, true, true); // MENU repeats after it
    menu_let_go(&m, false, true);
    menu_let_go(&m, false, false);
    ASSERT_FALSE(menu_let_go(&m, true, false));
    menu_let_go(&m, true, true); // the next one is a new one
    ASSERT_TRUE(menu_let_go(&m, true, false));
}

TEST(after_a_pause_it_leaves)
{
    BackKey b = {0};
    ASSERT_FALSE(back_leaves(&b, 1000, false));
    ASSERT_TRUE(back_leaves(&b, 1000 + BACK_KEY_PAUSE, true));
}

TEST(never_from_a_folder)
{
    BackKey b = {0};
    ASSERT_FALSE(back_leaves(&b, 1000, false));
    ASSERT_FALSE(back_leaves(&b, 9000, false));
}

TEST(the_milliseconds_start_again_from_zero)
{
    BackKey b = {0};
    ASSERT_FALSE(back_leaves(&b, 0xFFFFFF00u, false));
    ASSERT_FALSE(back_leaves(&b, 0x10, true));
    ASSERT_TRUE(back_leaves(&b, 0x10 + BACK_KEY_PAUSE, true));
}

static bool has(const char *file, const char *what)
{
    static char text[1 << 18];
    memset(text, 0, sizeof(text));
    FILE *fp = fopen(file, "r");
    if (!fp)
        return false;
    const size_t n = fread(text, 1, sizeof(text) - 1, fp);
    fclose(fp);
    return n > 0 && strstr(text, what) != NULL;
}

TEST(file_explorer_uses_it)
{
    ASSERT_TRUE(has("../src/fileExplorer/main.c", "const bool top_dir = !marked() && strcmp(cwd, fe_root) == 0;\n"
                                                  "            if (back_leaves(&back, SDL_GetTicks(), top_dir))\n"
                                                  "                break;\n"));
    ASSERT_TRUE(has("../src/fileExplorer/main.c", "open_one();\n            back_leaves(&back, SDL_GetTicks(), false);"));
}

// Two quick ones closed the book, or the picture, and the app with it
TEST(ebook_reader_and_gallery_use_it)
{
    ASSERT_TRUE(has("../src/ebookReader/main.c", "(k == SW_BTN_B && back_leaves(&back, SDL_GetTicks(), !filter[0])))\n            return;\n"));
    ASSERT_TRUE(has("../src/ebookReader/main.c", "book_actions(b);\n            back_leaves(&back, SDL_GetTicks(), false);"));
    ASSERT_TRUE(has("../src/gallery/main.c", "if (back_leaves(&back, SDL_GetTicks(), !marked()))\n                break;\n"));
    ASSERT_TRUE(has("../src/gallery/main.c", "one(k == SW_BTN_START);\n            back_leaves(&back, SDL_GetTicks(), false);"));
}

TEST(pdf_reader_uses_it)
{
    ASSERT_TRUE(has("../src/pdfReader/main.c", "(k == SW_BTN_B && back_leaves(&back, SDL_GetTicks(), root && !filter[0])))\n            return;\n"));
    ASSERT_TRUE(has("../src/pdfReader/main.c", "actions(b);\n            back_leaves(&back, SDL_GetTicks(), false);"));
}

int main(void)
{
    printf("\n=== back_key.h Unit Tests ===\n\n");
    RUN_TEST(the_first_one_at_the_top_leaves);
    RUN_TEST(quick_ones_stop_at_the_top);
    RUN_TEST(after_a_pause_it_leaves);
    RUN_TEST(menu_alone_counts_when_let_go);
    RUN_TEST(menu_with_another_key_is_not_for_the_app);
    RUN_TEST(never_from_a_folder);
    RUN_TEST(the_milliseconds_start_again_from_zero);
    RUN_TEST(file_explorer_uses_it);
    RUN_TEST(ebook_reader_and_gallery_use_it);
    RUN_TEST(pdf_reader_uses_it);
    TEST_REPORT();
    return test_failures;
}
