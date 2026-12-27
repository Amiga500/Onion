/**
 * @file test_boot_version.c
 * @brief The version on the boot and shutdown screens
 *        (src/bootScreen/version_text.h)
 *
 * Build and run: make -f Makefile.unit test_boot_version
 */

#include "onion_test.h"
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "../src/bootScreen/version_text.h"

static char path[] = "/tmp/onion_test_version_XXXXXX";

static void put(const char *text)
{
    FILE *fp = fopen(path, "w");
    if (fp != NULL) {
        fputs(text, fp);
        fclose(fp);
    }
}

/* bootScreen crashed here: no boot screen and no shutdown screen. */
TEST(a_missing_file_gives_no_version)
{
    char out[16] = "old";
    bootScreen_readVersion("/tmp/onion_test_no_such_folder/version.txt", out, sizeof(out));
    ASSERT_STREQ(out, "");
}

TEST(an_empty_file_gives_no_version)
{
    char out[16] = "old";
    put("");
    bootScreen_readVersion(path, out, sizeof(out));
    ASSERT_STREQ(out, "");
}

TEST(the_version_is_read)
{
    char out[32];
    put("4.6.2-tester5");
    bootScreen_readVersion(path, out, sizeof(out));
    ASSERT_STREQ(out, "4.6.2-tester5");
}

TEST(a_long_version_is_cut)
{
    char out[8];
    put("4.6.2-tester5-20261227");
    bootScreen_readVersion(path, out, sizeof(out));
    ASSERT_STREQ(out, "4.6.2-t");
}

/* The program itself no longer reads the file by hand. */
TEST(boot_screen_uses_it)
{
    static char src[1 << 16];
    FILE *fp = fopen("../src/bootScreen/bootScreen.c", "r");
    ASSERT_TRUE(fp != NULL);
    src[fread(src, 1, sizeof(src) - 1, fp)] = '\0';
    fclose(fp);
    ASSERT_TRUE(strstr(src, "bootScreen_readVersion(\"/mnt/SDCARD/.tmp_update/onionVersion/version.txt\"") != NULL);
    ASSERT_TRUE(strstr(src, "file_read(") == NULL);
}

int main(void)
{
    int fd = mkstemp(path);
    if (fd >= 0)
        close(fd);
    printf("\n=== bootScreen version_text.h Unit Tests ===\n\n");
    RUN_TEST(a_missing_file_gives_no_version);
    RUN_TEST(an_empty_file_gives_no_version);
    RUN_TEST(the_version_is_read);
    RUN_TEST(a_long_version_is_cut);
    RUN_TEST(boot_screen_uses_it);
    unlink(path);
    TEST_REPORT();
    return test_failures;
}
