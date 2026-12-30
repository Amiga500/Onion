/**
 * @file test_pm_copy_failed.c
 * @brief Tests for src/packageManager/pm_copy_failed.h (production header)
 *
 * Build and run: make -f Makefile.unit test_pm_copy_failed
 */

#include "../src/infoPanel/dialog_mode.h"
#include "../src/packageManager/pm_copy_failed.h"
#include "onion_test.h"

#include <string.h>

TEST(nothing_failed_no_message)
{
    PmCopyFailed failed = {0};
    char text[400] = "x";
    ASSERT_FALSE(pm_copyFailed_message(&failed, text, sizeof(text)));
    ASSERT_STREQ(text, "x");
}

TEST(one_and_more_packages)
{
    PmCopyFailed failed = {0};
    char text[400];
    pm_copyFailed_add(&failed, "DisplayCal");
    ASSERT_TRUE(pm_copyFailed_message(&failed, text, sizeof(text)));
    ASSERT_STREQ(text, "Not copied completely:\nDisplayCal\nFree some space on the SD card, then\n"
                       "remove and install it again.");
    pm_copyFailed_add(&failed, "Mixtape");
    ASSERT_TRUE(pm_copyFailed_message(&failed, text, sizeof(text)));
    ASSERT_STREQ(text, "Not copied completely:\nDisplayCal\nMixtape\nFree some space on the SD card, then\n"
                       "remove and install them again.");
    ASSERT_TRUE(infoPanel_useDialog("", text, false)); // the box, not a whole page
    pm_copyFailed_add(&failed, "Another one with a name that is really far too long to be shown");
    ASSERT_EQ(failed.count, 3);
    ASSERT_TRUE(pm_copyFailed_message(&failed, text, sizeof(text)));
    ASSERT_TRUE(strstr(text, "\nDisplayCal\nand 2 more\n") != NULL);
    ASSERT_TRUE(infoPanel_useDialog("", text, false));
    char small[30];
    ASSERT_TRUE(pm_copyFailed_message(&failed, small, sizeof(small)));
    ASSERT_EQ(strlen(small), sizeof(small) - 1);
}

int main(void)
{
    RUN_TEST(nothing_failed_no_message);
    RUN_TEST(one_and_more_packages);
    TEST_REPORT();
    return test_failures;
}
