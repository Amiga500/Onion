/**
 * @file test_accent_custom.c
 * @brief Tweaks > Look and feel > Custom color... (accent_custom.h)
 *
 * The colour saved read back; hue, saturation and brightness in steps,
 * the hue kept while the colour is a grey; Balance between the steps,
 * kept until a step changes; the readability row as shown.
 *
 * Build and run: make -f Makefile.unit test_accent_custom
 */
#include <unistd.h>

#include "onion_test.h"

#include "../src/tweaks/accent_custom.h"

TEST(the_saved_colour_read)
{
    uint32_t c = 0;
    ASSERT_TRUE(accentCustom_parse("B66005", &c));
    ASSERT_EQ(c, 0xB66005u);
    ASSERT_TRUE(accentCustom_parse("#fcb161\n", &c));
    ASSERT_EQ(c, 0xFCB161u);
    ASSERT_FALSE(accentCustom_parse("", &c));
    ASSERT_FALSE(accentCustom_parse("B6600", &c));
    ASSERT_FALSE(accentCustom_parse("B66005x", &c));
    ASSERT_FALSE(accentCustom_parse("zzzzzz", &c));
    ASSERT_FALSE(accentCustom_parse(NULL, &c));
}

TEST(steps_of_hue_saturation_brightness)
{
    AccentCustom c = {0};
    accentCustom_set(&c, 0xFF0000);
    ASSERT_EQ(accentCustom_hueStep(&c), 0);
    ASSERT_EQ(accentCustom_satStep(&c), 20);
    ASSERT_EQ(accentCustom_valStep(&c), 20);
    accentCustom_setHueStep(&c, 24); // 120 degrees
    ASSERT_EQ(c.rgb, 0x00FF00u);
    accentCustom_setValStep(&c, 10);
    ASSERT_EQ(c.rgb, 0x008000u);
    accentCustom_setSatStep(&c, 0);
    ASSERT_EQ(c.rgb, 0x808080u);
    // a grey: its hue stays where it was set
    ASSERT_EQ(accentCustom_hueStep(&c), 24);
    accentCustom_setSatStep(&c, 20);
    ASSERT_EQ(c.rgb, 0x008000u);
    // wrapped and clamped
    accentCustom_setHueStep(&c, -1);
    ASSERT_EQ(accentCustom_hueStep(&c), 71);
    accentCustom_setValStep(&c, 99);
    ASSERT_EQ(accentCustom_valStep(&c), 20);
}

TEST(the_bars_of_fine_tune)
{
    AccentCustom c = {0};
    char text[16];
    accentCustom_set(&c, 0xFF0000);
    // the hue goes round both ways
    ASSERT_TRUE(accentCustom_step(&c, ACCENT_PART_HUE, -1));
    accentCustom_partText(&c, ACCENT_PART_HUE, text, sizeof(text));
    ASSERT_STREQ(text, "355\xC2\xB0");
    ASSERT_TRUE(accentCustom_step(&c, ACCENT_PART_HUE, 1));
    ASSERT_EQ(c.rgb, 0xFF0000u);
    // the others stop at the ends
    ASSERT_FALSE(accentCustom_step(&c, ACCENT_PART_SAT, 1));
    ASSERT_FALSE(accentCustom_step(&c, ACCENT_PART_VAL, 1));
    ASSERT_EQ(c.rgb, 0xFF0000u);
    ASSERT_TRUE(accentCustom_step(&c, ACCENT_PART_VAL, -1));
    accentCustom_partText(&c, ACCENT_PART_VAL, text, sizeof(text));
    ASSERT_STREQ(text, "95%");
    ASSERT_TRUE(accentCustom_partPos(&c, ACCENT_PART_VAL) > 0.94 && accentCustom_partPos(&c, ACCENT_PART_VAL) < 0.96);
    for (int i = 0; i < 40; i++)
        accentCustom_step(&c, ACCENT_PART_VAL, -1);
    ASSERT_EQ(c.rgb, 0x000000u);
    ASSERT_FALSE(accentCustom_step(&c, ACCENT_PART_VAL, -1));
}

TEST(balance_between_the_steps_kept)
{
    AccentCustom c = {0};
    accentCustom_set(&c, 0xFCB161);
    int hue = accentCustom_hueStep(&c);
    accentCustom_balance(&c);
    ASSERT_EQ(c.rgb, 0xB66005u);
    ASSERT_TRUE(agen_readable(c.rgb));
    ASSERT_EQ(accentCustom_hueStep(&c), hue);
    // a readable colour stays as it is
    accentCustom_balance(&c);
    ASSERT_EQ(c.rgb, 0xB66005u);
    // a step changed: the colour of the steps
    accentCustom_setValStep(&c, accentCustom_valStep(&c));
    ASSERT_TRUE(c.rgb != 0xB66005u);
}

TEST(readability_row)
{
    char s[64];
    accentCustom_readability(0xFCB161, s, sizeof(s));
    ASSERT_STREQ(s, "1.8:1 Too light");
    accentCustom_readability(0x917016, s, sizeof(s));
    ASSERT_STREQ(s, "4.6:1 Good");
    accentCustom_readability(0x10183A, s, sizeof(s));
    ASSERT_TRUE(strstr(s, "Too dark") != NULL);
    // 4.47 is shown as 4.4, never as 4.5 with "Too light"
    uint32_t c = 0x8A6A00;
    double w, l;
    agen_readability(c, &w, &l);
    accentCustom_readability(c, s, sizeof(s));
    if (w < 4.5)
        ASSERT_TRUE(strncmp(s, "4.5", 3) != 0);
}

// "Making the color..." only for the theme that makes the pictures
TEST(theme_is_silky_redonion)
{
    ASSERT_TRUE(accentCustom_themeIs("/mnt/SDCARD/Themes/Silky RedOnion/", "Silky RedOnion"));
    ASSERT_TRUE(accentCustom_themeIs("/mnt/SDCARD/Themes/Silky RedOnion", "Silky RedOnion"));
    ASSERT_FALSE(accentCustom_themeIs("/mnt/SDCARD/Themes/Silky by DiMo/", "Silky RedOnion"));
    ASSERT_FALSE(accentCustom_themeIs("/mnt/SDCARD/Themes/Silky RedOnion 2/", "Silky RedOnion"));
    ASSERT_FALSE(accentCustom_themeIs("/mnt/SDCARD/Themes/My Silky RedOnion/", "Silky RedOnion"));
    ASSERT_FALSE(accentCustom_themeIs("", "Silky RedOnion"));
}

// ... and only when accent_color.sh is going to make them (about 10 s)
TEST(pictures_to_make)
{
    char path[] = "/tmp/test_accent_made_XXXXXX";
    int fd = mkstemp(path);
    ASSERT_TRUE(fd >= 0);
    close(fd);
    FILE *f = fopen(path, "w");
    fputs("496FE3 b6ad58df94d6\n", f);
    fclose(f);
    ASSERT_FALSE(accentCustom_needsMaking(path, 0x496FE3)); // made for it
    ASSERT_TRUE(accentCustom_needsMaking(path, 0x9E2C45));  // another colour
    f = fopen(path, "w");
    fputs("496fe3 b6ad58df94d6\n", f); // accentCustom typed in small letters
    fclose(f);
    ASSERT_FALSE(accentCustom_needsMaking(path, 0x496FE3));
    f = fopen(path, "w");
    fclose(f);
    ASSERT_TRUE(accentCustom_needsMaking(path, 0x496FE3)); // empty .made
    unlink(path);
    ASSERT_TRUE(accentCustom_needsMaking(path, 0x496FE3)); // none made yet
}

int main(void)
{
    RUN_TEST(the_saved_colour_read);
    RUN_TEST(steps_of_hue_saturation_brightness);
    RUN_TEST(the_bars_of_fine_tune);
    RUN_TEST(balance_between_the_steps_kept);
    RUN_TEST(readability_row);
    RUN_TEST(theme_is_silky_redonion);
    RUN_TEST(pictures_to_make);
    TEST_REPORT();
    return test_failures;
}
