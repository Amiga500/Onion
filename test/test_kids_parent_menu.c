/**
 * @file test_kids_parent_menu.c
 * @brief Kids Mode's parent menu (src/kidsMode/parent_menu.h, the header
 * kidui uses): the order of its rows, where it opens again, the A of the PIN
 * pressed twice, and the note B shows in the carousel.
 *
 * Build and run: make -f Makefile.unit test_kids_parent_menu
 */

#include <stdio.h>

#include "../src/kidsMode/parent_menu.h"
#include "onion_test.h"

TEST(exit_is_the_first_row)
{
    ASSERT_EQ(MENU_UNLOCK, 0);
    ASSERT_EQ(MENU_ROWS, 5);
}

/* videoui.c adds the rows in the order of ParentMenuRow */
TEST(rows_added_in_the_order_of_their_numbers)
{
    static char src[400000];
    FILE *fp = fopen("../src/kidsMode/videoui.c", "r");
    ASSERT_TRUE(fp != NULL);
    src[fread(src, 1, sizeof(src) - 1, fp)] = '\0';
    fclose(fp);
    const char *labels[MENU_ROWS] = {
        [MENU_UNLOCK] = "\"Exit Kids Mode\"",
        [MENU_SWITCHPROFILE] = "\"Switch to Main profile\"",
        [MENU_ADDTIME] = "\"Add play time\"",
        [MENU_CAROUSEL_SETTINGS] = "\"Carousel settings...\"",
        [MENU_OTHER_OPTIONS] = "\"Other options...\""};
    const char *at = strstr(src, "List menu_list = list_create(MENU_ROWS");
    for (int i = 0; i < MENU_ROWS; i++) {
        ASSERT_TRUE(at != NULL);
        at = strstr(at, labels[i]);
    }
    ASSERT_TRUE(at != NULL);
}

/* After "Add play time" one more A must not leave Kids Mode */
TEST(opens_again_on_the_row_used)
{
    ASSERT_EQ(parentMenu_rowFromName("time"), MENU_ADDTIME);
    ASSERT_EQ(parentMenu_rowFromName("profile"), MENU_SWITCHPROFILE);
    ASSERT_EQ(parentMenu_rowFromName("exit"), MENU_UNLOCK);
    ASSERT_EQ(parentMenu_rowFromName(""), MENU_UNLOCK);
    ASSERT_EQ(parentMenu_rowFromName(NULL), MENU_UNLOCK);
}

TEST(the_second_a_of_the_pin_does_nothing)
{
    ASSERT_TRUE(parentMenu_tooSoon(5000, 0)); /* not drawn yet */
    ASSERT_TRUE(parentMenu_tooSoon(1000, 1000));
    ASSERT_TRUE(parentMenu_tooSoon(1499, 1000));
    ASSERT_FALSE(parentMenu_tooSoon(1500, 1000));
    ASSERT_FALSE(parentMenu_tooSoon(60000, 1000));
}

TEST(the_note_goes_after_a_moment)
{
    uint32_t until = exitNote_until(1000);
    ASSERT_FALSE(exitNote_ended(1000, until));
    ASSERT_FALSE(exitNote_ended(1000 + EXIT_NOTE_MS - 1, until));
    ASSERT_TRUE(exitNote_ended(1000 + EXIT_NOTE_MS, until));
    ASSERT_FALSE(exitNote_ended(1000, 0)); /* not shown */
    until = exitNote_until((uint32_t)-EXIT_NOTE_MS); /* the clock wraps */
    ASSERT_TRUE(until != 0);
    ASSERT_FALSE(exitNote_ended((uint32_t)-1, until));
    ASSERT_TRUE(exitNote_ended(1, until));
}

int main(void)
{
    RUN_TEST(exit_is_the_first_row);
    RUN_TEST(rows_added_in_the_order_of_their_numbers);
    RUN_TEST(opens_again_on_the_row_used);
    RUN_TEST(the_second_a_of_the_pin_does_nothing);
    RUN_TEST(the_note_goes_after_a_moment);
    TEST_REPORT();
    return test_failures;
}
