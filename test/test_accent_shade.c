/**
 * @file test_accent_shade.c
 * @brief Tests for src/tweaks/accent_shade.h (production header) and its use
 *
 * Tweaks > Look and feel > Accent color with a theme other than Silky
 * RedOnion: the colour's name ("Gold") is written in the colour, the only
 * place it shows there (zazzagone). Of the colour's three shades the one
 * closest in brightness to the row's usual text, so it stays readable on
 * a light theme as on a dark one.
 *
 * Build and run: make -f Makefile.unit test_accent_shade
 */

#include "../src/tweaks/accent_shade.h"
#include "onion_test.h"

#include <stdio.h>
#include <string.h>

/* gold in res/accent/palette.txt: accent, light, dark */
static const SDL_Color GOLD[3] = {{0x91, 0x70, 0x16}, {0xC4, 0x9F, 0x3A}, {0x6E, 0x55, 0x0F}};

static int same(SDL_Color a, SDL_Color b)
{
    return a.r == b.r && a.g == b.g && a.b == b.b;
}

TEST(white_text_dark_theme_takes_the_light_shade)
{
    ASSERT_TRUE(same(accentShade_readable(GOLD, (SDL_Color){255, 255, 255}), GOLD[1]));
}

TEST(dark_text_light_theme_takes_the_dark_shade)
{
    /* NanoSwitch's #424242, and black */
    ASSERT_TRUE(same(accentShade_readable(GOLD, (SDL_Color){0x42, 0x42, 0x42}), GOLD[2]));
    ASSERT_TRUE(same(accentShade_readable(GOLD, (SDL_Color){0, 0, 0}), GOLD[2]));
}

TEST(middle_grey_takes_the_accent)
{
    ASSERT_TRUE(same(accentShade_readable(GOLD, (SDL_Color){0x70, 0x70, 0x70}), GOLD[0]));
}

TEST(the_gold_shades_are_the_palette_s)
{
    FILE *fp = fopen("../static/build/.tmp_update/res/accent/palette.txt", "r");
    ASSERT_TRUE(fp != NULL);
    char line[128];
    int found = 0;
    while (fgets(line, sizeof(line), fp))
        if (strncmp(line, "gold 917016 C49F3A 6E550F", 25) == 0)
            found = 1;
    fclose(fp);
    ASSERT_TRUE(found);
}

static char *read_file(const char *path)
{
    static char buf[4][1 << 20];
    static int next = 0;
    char *src = buf[next++ % 4];
    FILE *fp = fopen(path, "r");
    if (fp == NULL)
        return NULL;
    size_t n = fread(src, 1, (1 << 20) - 1, fp);
    fclose(fp);
    src[n] = '\0';
    return src;
}

/* The list asks the row for its value's colour before drawing the value
 * (the colour is part of the cache key, so a change redraws it). */
TEST(the_list_asks_the_row)
{
    char *src = read_file("../src/common/theme/render/list.h");
    ASSERT_TRUE(src != NULL);
    const char *usual = strstr(src, "SDL_Color value_color = i == list->active_pos");
    const char *ask = strstr(src, "item->value_colour(item, value_color, &value_color);");
    const char *draw = strstr(src, "TTF_RenderUTF8_Blended(list_font, value_str, value_color)");
    ASSERT_TRUE(usual != NULL && ask != NULL && draw != NULL);
    ASSERT_TRUE(usual < ask && ask < draw);
}

/* Tweaks' Accent color row has it, and leaves Silky RedOnion as it was
 * (there the whole page shows the colour). */
TEST(tweaks_accent_row_has_it_not_with_silky)
{
    char *menus = read_file("../src/tweaks/menus.h");
    char *actions = read_file("../src/tweaks/actions.h");
    ASSERT_TRUE(menus != NULL && actions != NULL);
    const char *row = strstr(menus, ".label = \"Accent color\"");
    const char *hook = row ? strstr(row, ".value_colour = accent_valueColour") : NULL;
    const char *next = row ? strstr(row + 1, ".label = ") : NULL;
    ASSERT_TRUE(hook != NULL && next != NULL && hook < next);
    const char *fn = strstr(actions, "static bool accent_valueColour(");
    ASSERT_TRUE(fn != NULL);
    const char *end = strstr(fn, "\n}\n");
    const char *silky = strstr(fn, "accent_themeIsSilky()");
    const char *pick = strstr(fn, "accentShade_readable(shades, usual)");
    ASSERT_TRUE(end != NULL && silky != NULL && silky < end && pick != NULL && pick < end);
}

int main(void)
{
    printf("\n=== Accent color written in its colour ===\n\n");
    RUN_TEST(white_text_dark_theme_takes_the_light_shade);
    RUN_TEST(dark_text_light_theme_takes_the_dark_shade);
    RUN_TEST(middle_grey_takes_the_accent);
    RUN_TEST(the_gold_shades_are_the_palette_s);
    RUN_TEST(the_list_asks_the_row);
    RUN_TEST(tweaks_accent_row_has_it_not_with_silky);
    TEST_REPORT();
    return test_failures;
}
