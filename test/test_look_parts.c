/**
 * @file test_look_parts.c
 * @brief Tweaks' Look editor: the parts of the look (look_parts.h) and the
 *        bars and row made for them (theme/look_gen.h)
 *
 * Build and run: make -f Makefile.unit test_look_parts
 */
#include "onion_test.h"

#include "../src/common/theme/look_gen.h"
#include "../src/tweaks/look_looks.h"

TEST(a_style_alone_is_all_zeros)
{
    char line[64];
    for (int s = 0; s < LOOK_STYLES; s++) {
        LookEdit e = {.value = {0}};
        look_load_parts(&e, s, NULL);
        ASSERT_EQ(e.value[LOOK_BACKGROUND], s);
        ASSERT_EQ(e.value[LOOK_CARDS], s);
        look_formatParts(&e, line, sizeof(line));
        ASSERT_STREQ(line, "0 0 0 0 0 0");
    }
}

TEST(what_is_saved_is_read_back)
{
    char line[64];
    LookEdit e = {.value = {0}}, back = {.value = {0}};
    for (int style = 0; style < LOOK_STYLES; style++)
        for (int bg = 0; bg < LOOK_STYLES; bg++)
            for (int bottom = 0; bottom < 3; bottom++)
                for (int colour = 0; colour < 4; colour++) {
                    look_setStyle(&e, style);
                    e.value[LOOK_BACKGROUND] = bg;
                    e.value[LOOK_CARDS] = (bg + 3) % LOOK_STYLES;
                    e.value[LOOK_TOP] = colour;
                    e.value[LOOK_BOTTOM] = bottom;
                    e.value[LOOK_COLOUR] = colour;
                    e.value[LOOK_ROW] = bottom == 1;
                    look_formatParts(&e, line, sizeof(line));
                    look_load_parts(&back, style, line);
                    ASSERT_EQ(memcmp(&e, &back, sizeof(e)), 0);
                }
}

TEST(a_bad_line_is_the_style)
{
    LookEdit e = {.value = {0}}, style = {.value = {0}};
    look_setStyle(&style, 4);
    const char *bad[] = {"", "1 2", "x", "9 -1 7 8 9 5"};
    for (int i = 0; i < 4; i++) {
        look_load_parts(&e, 4, bad[i]);
        ASSERT_EQ(memcmp(&e, &style, sizeof(e)), 0);
    }
    look_load_parts(&e, 12, NULL);
    ASSERT_EQ(e.value[LOOK_STYLE], 0);
}

TEST(steps)
{
    LookEdit e = {.value = {0}};
    look_setStyle(&e, 0);
    look_step(&e, LOOK_BACKGROUND, 1, 16); // Tinted: its bar is rounded
    ASSERT_EQ(e.value[LOOK_BOTTOM], 1);
    ASSERT_EQ(e.value[LOOK_CARDS], 0);
    look_step(&e, LOOK_BOTTOM, -1, 16); // rectangular chosen: it stays
    look_step(&e, LOOK_BACKGROUND, 1, 16);
    ASSERT_EQ(e.value[LOOK_BOTTOM], 0);
    look_step(&e, LOOK_STYLE, -1, 16); // round, and every part its own
    ASSERT_EQ(e.value[LOOK_STYLE], 6);
    ASSERT_EQ(e.value[LOOK_BACKGROUND], 6);
    ASSERT_EQ(e.value[LOOK_BOTTOM], 1);
    look_step(&e, LOOK_ACCENT, -1, 16);
    ASSERT_EQ(e.value[LOOK_ACCENT], 15);
    for (int p = LOOK_STYLE; p < LOOK_PARTS; p++)
        for (int v = 0; p != LOOK_ACCENT && v < look_partCount(p, 16); v++)
            ASSERT_TRUE(look_valueName(p, v)[0] != 0);
}

static uint8_t px[640 * 60 * 4];
static int alpha(int x, int y) { return px[(y * 640 + x) * 4 + 3]; }

TEST(shapes)
{
    const uint8_t c[4] = {10, 20, 30, 200};
    lookgen_draw(px, 640, 60, LOOKGEN_FULL, c);
    ASSERT_EQ(alpha(0, 0), 200);
    ASSERT_EQ(alpha(639, 59), 200);
    ASSERT_EQ(px[0], 10);
    lookgen_draw(px, 640, 60, LOOKGEN_ROUNDED, c);
    ASSERT_EQ(alpha(0, 30), 0);
    ASSERT_EQ(alpha(8, 7), 0); // the corner
    ASSERT_EQ(alpha(8, 30), 200);
    ASSERT_EQ(alpha(631, 30), 200);
    ASSERT_EQ(alpha(632, 30), 0);
    ASSERT_EQ(alpha(20, 7), 200);
    lookgen_draw(px, 640, 60, LOOKGEN_PILL, c);
    ASSERT_EQ(alpha(20, 7) < 200, 1);
    lookgen_draw(px, 640, 60, LOOKGEN_LINE, c);
    ASSERT_EQ(alpha(320, 30), 0);
    ASSERT_EQ(alpha(320, 59), 200);
    lookgen_draw(px, 640, 60, LOOKGEN_NONE, c);
    ASSERT_EQ(alpha(320, 30), 0);
    // rows of any height, up to 20 a page
    for (int h = 1; h <= 90; h++) {
        static uint8_t row[640 * 90 * 4];
        lookgen_draw(row, 640, h, LOOKGEN_ROW, c);
        if (h >= 18)
            ASSERT_EQ(row[(h / 2 * 640 + 320) * 4 + 3], 200);
    }
}

TEST(colours)
{
    const uint8_t mid[4] = {47, 42, 54, 255};
    uint8_t out[4];
    lookgen_colour(LOOKGEN_FULL, LOOKGEN_STYLE, 0x823FE0, mid, out);
    ASSERT_EQ(memcmp(out, mid, 4), 0);
    lookgen_colour(LOOKGEN_LINE, LOOKGEN_DARK, 0x823FE0, mid, out);
    ASSERT_EQ(out[0], 0x82);
    ASSERT_EQ(out[3], 255);
    lookgen_colour(LOOKGEN_FULL, LOOKGEN_ACCENT, 0x823FE0, mid, out);
    ASSERT_TRUE(out[0] > 0 && out[0] < 0x82 / 2);
    ASSERT_EQ(lookgen_find(LOOKGEN_SHAPE_NAMES, LOOKGEN_SHAPES, "pill"), LOOKGEN_PILL);
    ASSERT_EQ(lookgen_find(LOOKGEN_COLOUR_NAMES, LOOKGEN_COLOURS, "x"), -1);
}

TEST(dark_bars_on_black)
{
    const uint8_t own[4] = {18, 18, 18, 255}, grey[4] = {39, 39, 39, 255};
    uint8_t out[4];
    lookgen_colour(LOOKGEN_PILL, LOOKGEN_DARK, 0, own, out);
    ASSERT_TRUE(out[0] > 18 && out[3] == 255);
    lookgen_colour(LOOKGEN_PILL, LOOKGEN_DARK, 0, grey, out);
    ASSERT_EQ(out[0], 0);
}

TEST(ready_looks)
{
    Look a, b;
    for (int i = 0; i < LOOK_READY; i++) {
        look_ready(i, &a);
        for (int p = LOOK_STYLE; p <= LOOK_ROW; p++)
            ASSERT_TRUE(a.edit.value[p] >= 0 && a.edit.value[p] < look_partCount(p, 15));
        for (int j = 0; j < i; j++) {
            look_ready(j, &b);
            ASSERT_FALSE(look_same(&a, &b, 15));
        }
    }
    look_ready(0, &a);
    ASSERT_TRUE(look_bottomIsOwn(&a.edit)); // as RedOnion comes
}

TEST(my_looks)
{
    char line[96];
    Look a, back;
    for (int i = 0; i < LOOK_READY; i++) {
        look_ready(i, &a);
        a.edit.value[LOOK_ACCENT] = 15;
        a.rgb = 0x0823FE;
        look_formatMine(&a, line, sizeof(line));
        ASSERT_TRUE(look_parseMine(line, 16, &back));
        ASSERT_TRUE(look_same(&a, &back, 15));
        ASSERT_EQ(back.edit.value[LOOK_STYLE], a.edit.value[LOOK_STYLE]);
        back.rgb++;
        ASSERT_FALSE(look_same(&a, &back, 15));
    }
    ASSERT_FALSE(look_parseMine("", 16, &back));
    ASSERT_FALSE(look_parseMine("3 99 000000 0 0 0 0 0 0", 16, &back));
    ASSERT_FALSE(look_parseMine(NULL, 16, &back));
    LookList l = {.count = 0};
    for (int i = 0; i < LOOK_READY; i++) {
        look_ready(i, &a);
        look_listAdd(&l, &a, -1);
    }
    a.rgb = 1;
    a.edit.value[LOOK_ACCENT] = 15;
    ASSERT_EQ(look_listFind(&l, &a, 15), -1);
    look_listAdd(&l, &a, 1);
    ASSERT_EQ(look_listFind(&l, &a, 15), LOOK_READY);
    look_name(&l, LOOK_READY, line, sizeof(line));
    ASSERT_STREQ(line, "My look 2");
    look_name(&l, 3, line, sizeof(line));
    ASSERT_STREQ(line, "Sunset");
    look_name(&l, -1, line, sizeof(line));
    ASSERT_STREQ(line, "Custom");
}

TEST(the_icons_are_saved_and_read_back)
{
    char line[64];
    LookEdit e = {.value = {0}}, back = {.value = {0}};
    look_setStyle(&e, 3);
    memcpy(e.icon, (int[LOOK_TABS]){4, 0, 3, 1, 2, 0}, sizeof(e.icon));
    look_formatParts(&e, line, sizeof(line));
    ASSERT_STREQ(line, "0 0 0 0 0 0 403120");
    look_load_parts(&back, 3, line);
    ASSERT_EQ(memcmp(&e, &back, sizeof(e)), 0);
    const char *none[] = {"0 0 0 0 0 0", "0 0 0 0 0 0 40312", "0 0 0 0 0 0 4031200", "0 0 0 0 0 0 40512x", "0 0 0 0 0 0 503120"};
    for (int i = 0; i < 5; i++) {
        look_load_parts(&back, 3, none[i]);
        ASSERT_EQ(look_iconSet(back.icon), 0);
    }
    Look mine = {e, 0x123456}, read;
    char text[96];
    look_formatMine(&mine, text, sizeof(text));
    ASSERT_TRUE(look_parseMine(text, 15, &read));
    ASSERT_TRUE(look_same(&mine, &read, 14));
    read.edit.icon[5] = 1;
    ASSERT_FALSE(look_same(&mine, &read, 14));
}

TEST(theme_style_keeps_the_icons)
{
    char line[32];
    look_styleParts("2 3 1 2 0 1 403120", line, sizeof(line));
    ASSERT_STREQ(line, "0 0 0 0 0 0 403120");
    look_styleParts("2 3 1 2 0 1", line, sizeof(line));
    ASSERT_STREQ(line, "0 0 0 0 0 0");
}

TEST(one_icon_at_a_time_and_the_mix_is_not_lost)
{
    LookEdit e = {.value = {0}};
    int mix[LOOK_TABS] = {0};
    look_stepIcon(&e, 1, 1);
    look_stepIcon(&e, 2, -1);
    const int made[LOOK_TABS] = {0, 1, 4, 0, 0, 0};
    ASSERT_EQ(memcmp(e.icon, made, sizeof(made)), 0);
    ASSERT_EQ(look_iconSet(e.icon), -1);
    for (int set = 0; set <= LOOK_ICON_SETS; set++) { // through the sets, and back to it
        look_stepIcons(&e, mix, 1);
        ASSERT_EQ(look_iconSet(e.icon), set);
    }
    look_stepIcons(&e, mix, 1);
    ASSERT_EQ(memcmp(e.icon, made, sizeof(made)), 0);
    memset(&e, 0, sizeof(e));
    memset(mix, 0, sizeof(mix)); // no mix: the sets alone
    look_stepIcons(&e, mix, -1);
    ASSERT_EQ(look_iconSet(e.icon), LOOK_ICON_SETS);
    look_stepIcons(&e, mix, 1);
    ASSERT_EQ(look_iconSet(e.icon), 0);
}

TEST(the_tabs_are_the_same_in_both_headers)
{
    ASSERT_EQ(LOOK_TABS, LOOKGEN_TABS);
    ASSERT_EQ(LOOK_ICON_SETS, LOOKGEN_ICONS);
}

// Games' card with a console-like icon on a card lit from the top; another
// icon in its place leaves nothing of it
TEST(an_icon_takes_the_place_of_games)
{
    enum { W = LOOKGEN_CARD_W, H = LOOKGEN_CARD_H, CELL = LOOKGEN_CELL };
    static uint8_t card[W * H * 4], sheet[CELL * LOOKGEN_ICONS * CELL * LOOKGEN_TABS];
    for (int alpha = 255; alpha > 0; alpha -= 209) {
        for (int y = 0; y < H; y++)
            for (int x = 0; x < W; x++) {
                bool icon = (x >= 31 && x <= 36 && y >= 54 && y <= 175) || (x >= 120 && x <= 125 && y >= 54 && y <= 175);
                uint8_t *p = card + (y * W + x) * 4, grey = 60 - y / 16;
                p[0] = icon ? 200 : grey, p[1] = icon ? 50 : grey, p[2] = icon ? 90 : grey, p[3] = icon ? 255 : alpha;
            }
        memset(sheet, 0, sizeof(sheet));
        // tab 4, icon 3: a filled square of 20 in the middle
        for (int y = 54; y < 74; y++)
            memset(sheet + ((size_t)(4 * CELL + y) * LOOKGEN_ICONS + 2) * CELL + 54, 255, 20);
        lookgen_icon(card, sheet, 4, 3);
        int accent = 0;
        for (int y = 0; y < H; y++)
            for (int x = 0; x < W; x++) {
                const uint8_t *p = card + (y * W + x) * 4;
                if (p[0] == 200 && p[1] == 50 && p[2] == 90 && p[3] == 255)
                    accent++;
                else {
                    ASSERT_EQ(p[0], 60 - y / 16);
                    ASSERT_EQ(p[3], alpha);
                }
            }
        ASSERT_EQ(accent, 400);
    }
}

int main(void)
{
    RUN_TEST(a_style_alone_is_all_zeros);
    RUN_TEST(what_is_saved_is_read_back);
    RUN_TEST(a_bad_line_is_the_style);
    RUN_TEST(steps);
    RUN_TEST(shapes);
    RUN_TEST(colours);
    RUN_TEST(dark_bars_on_black);
    RUN_TEST(ready_looks);
    RUN_TEST(my_looks);
    RUN_TEST(the_icons_are_saved_and_read_back);
    RUN_TEST(theme_style_keeps_the_icons);
    RUN_TEST(one_icon_at_a_time_and_the_mix_is_not_lost);
    RUN_TEST(the_tabs_are_the_same_in_both_headers);
    RUN_TEST(an_icon_takes_the_place_of_games);
    TEST_REPORT();
    return test_failures;
}
