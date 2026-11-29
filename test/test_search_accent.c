/**
 * @file test_search_accent.c
 * @brief Search's keyboard screen in the accent chosen in Tweaks
 *
 * Runs accent_rgb_load from SearchFilter's src/common/accent_rgb.h, which
 * its Display reads at start for the field's frame, the selected key, the
 * header badge and the footer buttons (red before, whatever the accent).
 *
 * Build and run: make -f Makefile.unit test_search_accent
 */
#include "onion_test.h"

#include "../third-party/SearchFilter/src/common/accent_rgb.h"

#define F "/tmp/test_search_accent.txt"

static unsigned int load(const char *text)
{
    FILE *f = fopen(F, "w");
    fputs(text, f);
    fclose(f);
    unsigned int c = accent_rgb_load(F);
    remove(F);
    return c;
}

TEST(the_first_colour_is_the_accent)
{
    ASSERT_EQ(load("39853C 5FB462 2A652D\n"), 0x39853C);
    ASSERT_EQ(load("917016 C49F3A 6E550F\n"), 0x917016);
    ASSERT_EQ(load("5e6470 838a98 474c55"), 0x5E6470);
}

TEST(red_without_the_file)
{
    remove(F);
    ASSERT_EQ(accent_rgb_load(F), ACCENT_RGB_RED);
    ASSERT_EQ(accent_rgb_load(NULL), ACCENT_RGB_RED);
}

TEST(red_when_the_file_is_damaged)
{
    ASSERT_EQ(load(""), ACCENT_RGB_RED);
    ASSERT_EQ(load("green\n"), ACCENT_RGB_RED);
    ASSERT_EQ(load("39853\n"), ACCENT_RGB_RED);   // cut short
    ASSERT_EQ(load("39853C7 x\n"), ACCENT_RGB_RED); // too long
    ASSERT_EQ(load("39853Z x\n"), ACCENT_RGB_RED);
}

TEST(the_red_is_the_one_it_had)
{
    ASSERT_EQ(ACCENT_RGB_RED, (158 << 16 | 44 << 8 | 69));
    ASSERT_EQ(load("9E2C45 D65670 782036\n"), ACCENT_RGB_RED);
}

int main(void)
{
    RUN_TEST(the_first_colour_is_the_accent);
    RUN_TEST(red_without_the_file);
    RUN_TEST(red_when_the_file_is_damaged);
    RUN_TEST(the_red_is_the_one_it_had);
    TEST_REPORT();
    return test_failures;
}
