/**
 * @file test_look_parts.c
 * @brief Tweaks' Look editor: the parts of the look (look_parts.h) and the
 *        bars and row made for them (theme/look_gen.h)
 *
 * Build and run: make -f Makefile.unit test_look_parts
 */
#include <stdlib.h>
#include "onion_test.h"

#include "../src/common/theme/look_gen.h"
#include "../src/common/theme/look_scene.h"
#include "../src/tweaks/look_looks.h"

#define CUSTOM (ACCENT_COUNT - 1)

static bool same(const LookEdit *a, const LookEdit *b)
{
    return memcmp(a, b, sizeof(*a)) == 0;
}

TEST(a_style_alone_is_all_zeros)
{
    char line[LOOK_LINE_MAX];
    for (int s = 0; s < LOOK_OWN_PICTURES; s++) {
        LookEdit e = {.value = {0}};
        look_load_parts(&e, s, NULL);
        ASSERT_EQ(e.value[LOOK_BACKGROUND], s);
        ASSERT_EQ(e.value[LOOK_CARDS], s);
        look_formatParts(&e, line, sizeof(line));
        ASSERT_STREQ(line, "0 0 0000 0000 0000 000000 0"); // as accent_color.sh compares it
    }
}

// The styles from Raised on: a line with every part, and the same without it
TEST(a_style_of_parts_has_its_line)
{
    char line[LOOK_LINE_MAX], want[LOOK_LINE_MAX];
    for (int s = LOOK_OWN_PICTURES; s < LOOK_STYLES; s++) {
        LookEdit e = {.value = {0}}, back = {.value = {0}}, other = {.value = {0}};
        look_setStyle(&e, s);
        ASSERT_TRUE(e.value[LOOK_BACKGROUND] >= 15 && e.value[LOOK_CARDS] >= 10); // the new ones
        look_formatParts(&e, line, sizeof(line));
        snprintf(want, sizeof(want), "%s 000000 0", LOOK_STYLE_PARTS[s - LOOK_OWN_PICTURES]);
        ASSERT_STREQ(line, want);
        look_load_parts(&back, s, line);
        ASSERT_TRUE(same(&e, &back));
        look_load_parts(&back, s, NULL);
        ASSERT_TRUE(same(&e, &back));
        for (int o = LOOK_OWN_PICTURES; o < s; o++) {
            look_setStyle(&other, o);
            other.value[LOOK_STYLE] = s;
            ASSERT_FALSE(same(&e, &other));
        }
        // its bars taken off: not back with the next start
        e.value[LOOK_BOTTOM] = look_ownBottom(e.value[LOOK_BACKGROUND]);
        e.value[LOOK_ROW] = 0;
        for (int p = LOOK_TOP_COLOUR; p < LOOK_VALUES; p++)
            e.value[p] = 0;
        look_formatParts(&e, line, sizeof(line));
        look_load_parts(&back, s, line);
        ASSERT_TRUE(same(&e, &back));
    }
}

// Lines of 4.6.2-tester1: every number means what it did
TEST(the_lines_already_on_a_card)
{
    LookEdit e = {.value = {0}};
    static const char *const background[] = {"Classic", "Tinted", "Focus", "Minimal", "Dark", "Gradient", "Soft", "Outline",
                                             "Horizon", "Retro", "Stripes", "Waves", "Stars", "App icons", "Line icons"};
    char line[LOOK_LINE_MAX];
    for (int bg = 1; bg <= 15; bg++) {
        snprintf(line, sizeof(line), "%d %d 8744 5324 6040 987654 1", bg, bg > 10 ? 10 : bg);
        look_load_parts(&e, 0, line);
        ASSERT_STREQ(look_valueName(LOOK_BACKGROUND, e.value[LOOK_BACKGROUND]), background[bg - 1]);
        ASSERT_STREQ(look_valueName(LOOK_CARDS, e.value[LOOK_CARDS]), background[bg > 10 ? 9 : bg - 1]);
        ASSERT_STREQ(look_valueName(LOOK_TOP, e.value[LOOK_TOP]), "Glass");
        ASSERT_STREQ(look_valueName(LOOK_TOP_FILL, e.value[LOOK_TOP_FILL]), "Fade out");
        ASSERT_STREQ(look_valueName(LOOK_BOTTOM, e.value[LOOK_BOTTOM]), "Pill");
        ASSERT_STREQ(look_valueName(LOOK_ROW, e.value[LOOK_ROW]), "Underline");
        ASSERT_STREQ(LOOK_ICON_NAMES[0][e.icon[0]], "Calendar");
        ASSERT_STREQ(LOOK_ICON_NAMES[5][e.icon[5]], "Switches");
    }
    look_load_parts(&e, 0, "0 0 0000 0000 0000 a0j00f 0"); // the icons past the ninth
    ASSERT_STREQ(LOOK_ICON_NAMES[0][e.icon[0]], "Cassette");
    ASSERT_STREQ(LOOK_ICON_NAMES[2][e.icon[2]], "Bomb");
    look_load_parts(&e, 0, "0 0 0000 0000 0000 00k000 0");
    ASSERT_EQ(look_iconSet(e.icon), 0);
}

// Any look R makes, from any style: written, read back the same
TEST(what_is_saved_is_read_back)
{
    char line[LOOK_LINE_MAX];
    strcpy(look_pictures.name[0], "a photo.png");
    strcpy(look_pictures.name[1], "My dog, 2026 (1).JPG");
    look_pictures.count = 2;
    uint32_t seed = 7;
    int bad = 0, pictures = 0;
    for (int n = 0; n < 20000; n++) {
        LookEdit e = {.value = {0}}, back = {.value = {0}};
        look_setStyle(&e, n % LOOK_STYLES);
        look_surprise(&e, LOOK_LOOKS, ACCENT_COUNT, &seed);
        for (int p = LOOK_BACKGROUND; p < LOOK_VALUES; p++)
            if (p != LOOK_LABELS && p != LOOK_LOOKS && look_random(&seed, 3) == 0)
                look_surprise(&e, p, ACCENT_COUNT, &seed);
        if (e.value[LOOK_TOP] == LOOKGEN_NONE) // not drawn, not kept
            e.value[LOOK_TOP_COLOUR] = e.value[LOOK_TOP_FILL] = e.value[LOOK_TOP_OPACITY] = 0;
        if (!look_isPicture(&e))
            e.value[LOOK_DARKEN] = 0;
        if (!look_isScene(&e))
            e.value[LOOK_INTENSITY] = 0;
        pictures += look_isPicture(&e);
        look_formatParts(&e, line, sizeof(line));
        back.value[LOOK_ACCENT] = e.value[LOOK_ACCENT];
        look_load_parts(&back, e.value[LOOK_STYLE], line);
        bad += !same(&e, &back);
    }
    ASSERT_EQ(bad, 0);
    ASSERT_TRUE(pictures > 100);
    look_pictures.count = 0;
}

TEST(a_bad_line_is_the_style)
{
    LookEdit e = {.value = {0}}, style = {.value = {0}};
    look_setStyle(&style, 4);
    // the last: the line of the editor's first days, never released
    const char *bad[] = {"", "1 2", "x", "62 21 9zzz 0100 z000 01200x 9", "7 1 2 0 0 1 222222"};
    for (int i = 0; i < 5; i++) {
        look_load_parts(&e, 4, bad[i]);
        ASSERT_TRUE(same(&e, &style));
    }
    look_load_parts(&e, LOOK_STYLES, NULL);
    ASSERT_EQ(e.value[LOOK_STYLE], 0);
}

TEST(the_users_pictures)
{
    char line[LOOK_LINE_MAX];
    strcpy(look_pictures.name[0], "beach.png");
    strcpy(look_pictures.name[1], "a b.jpg");
    look_pictures.count = 2;
    LookEdit e = {.value = {0}}, back = {.value = {0}};
    look_setStyle(&e, 0);
    look_step(&e, LOOK_BACKGROUND, -1, ACCENT_COUNT); // the last
    ASSERT_STREQ(look_valueName(LOOK_BACKGROUND, e.value[LOOK_BACKGROUND]), "a b.jpg");
    ASSERT_EQ(e.value[LOOK_DARKEN], 1); // the text on it is white
    ASSERT_TRUE(look_isOwn(&e, LOOK_BOTTOM));
    look_formatParts(&e, line, sizeof(line));
    ASSERT_STREQ(line, "99 0 0000 0000 0000 000000 1 a b.jpg");
    int count;
    ASSERT_EQ(look_details(&e, LOOK_BACKGROUND, &count), LOOK_DARKEN);
    ASSERT_EQ(count, 1);
    look_pictures.count = 1; // taken off the card
    look_load_parts(&back, 0, line);
    ASSERT_EQ(back.value[LOOK_BACKGROUND], 0);
    ASSERT_EQ(back.value[LOOK_DARKEN], 0);
    look_step(&e, LOOK_BACKGROUND, 1, ACCENT_COUNT);
    look_setBackground(&e, 3);
    ASSERT_EQ(e.value[LOOK_DARKEN], 0);
    look_pictures.count = 0;
    // the longest name fits in the line
    memset(look_pictures.name[0], 'x', LOOK_PICTURE_NAME - 1);
    look_pictures.count = 1;
    look_setBackground(&e, LOOK_BACKGROUNDS);
    look_formatParts(&e, line, sizeof(line));
    look_load_parts(&back, 0, line);
    ASSERT_EQ(back.value[LOOK_BACKGROUND], LOOK_BACKGROUNDS);
    memset(&look_pictures, 0, sizeof(look_pictures));
}

/* Top bar "None" is no bar with every style: it was the style's own, and
 * Dark's has a grey line under the title (Machiavallian, 4.6.2-tester1) */
TEST(no_top_bar_is_none_with_every_style)
{
    char line[LOOK_LINE_MAX];
    for (int s = 0; s < LOOK_OWN_PICTURES; s++) {
        const bool drawn = s == 2 || s == 4; // Focus, Dark
        LookEdit e = {.value = {0}}, back = {.value = {0}};
        look_setStyle(&e, s);
        ASSERT_TRUE(look_isOwn(&e, LOOK_TOP));
        ASSERT_EQ(e.value[LOOK_TOP] != LOOKGEN_NONE, drawn);
        look_formatParts(&e, line, sizeof(line));
        ASSERT_STREQ(line, "0 0 0000 0000 0000 000000 0"); // the style as it was
        e.value[LOOK_TOP] = LOOKGEN_NONE;
        ASSERT_EQ(look_isOwn(&e, LOOK_TOP), !drawn);
        look_formatParts(&e, line, sizeof(line));
        ASSERT_STREQ(line, drawn ? "0 0 1000 0000 0000 000000 0" : "0 0 0000 0000 0000 000000 0");
        look_load_parts(&back, s, line);
        ASSERT_EQ(back.value[LOOK_TOP], LOOKGEN_NONE);
    }
    // another background: the bar it comes with, unless one was chosen
    LookEdit e = {.value = {0}};
    look_setStyle(&e, 0);
    look_setBackground(&e, 4);
    ASSERT_EQ(e.value[LOOK_TOP], LOOKGEN_LINE);
    look_setBackground(&e, 12);
    ASSERT_EQ(e.value[LOOK_TOP], LOOKGEN_NONE);
    e.value[LOOK_TOP] = LOOKGEN_GLASS;
    look_setBackground(&e, 4);
    ASSERT_EQ(e.value[LOOK_TOP], LOOKGEN_GLASS);
}

TEST(steps)
{
    LookEdit e = {.value = {0}};
    look_setStyle(&e, 0);
    ASSERT_EQ(e.value[LOOK_BOTTOM], LOOKGEN_FULL);
    look_step(&e, LOOK_BACKGROUND, 1, ACCENT_COUNT);
    ASSERT_EQ(e.value[LOOK_BACKGROUND], 1);
    ASSERT_EQ(e.value[LOOK_BOTTOM], LOOKGEN_ROUNDED); // follows
    look_step(&e, LOOK_BOTTOM, 1, ACCENT_COUNT);
    look_step(&e, LOOK_BACKGROUND, -1, ACCENT_COUNT);
    ASSERT_EQ(e.value[LOOK_BOTTOM], LOOKGEN_PILL); // chosen: stays
    look_step(&e, LOOK_BACKGROUND, -1, ACCENT_COUNT);
    ASSERT_EQ(e.value[LOOK_BACKGROUND], LOOK_BACKGROUNDS - 1);
    look_step(&e, LOOK_TOP_OPACITY, 1, ACCENT_COUNT);
    look_step(&e, LOOK_STYLE, 1, ACCENT_COUNT);
    ASSERT_EQ(e.value[LOOK_BACKGROUND], 1);
    ASSERT_EQ(e.value[LOOK_TOP_OPACITY], 0);
    // a row's own color is the accent: not offered twice
    for (int dir = -1; dir <= 1; dir += 2)
        for (int i = 0, seen = 0; i < LOOKGEN_COLOURS; i++) {
            look_step(&e, LOOK_ROW_COLOUR, dir, ACCENT_COUNT);
            ASSERT_TRUE(e.value[LOOK_ROW_COLOUR] != LOOKGEN_ACCENT);
            seen += e.value[LOOK_ROW_COLOUR] == LOOKGEN_STYLE;
            ASSERT_TRUE(seen <= 1 || i == LOOKGEN_COLOURS - 1);
        }
    int count;
    ASSERT_EQ(look_details(&e, LOOK_TOP, &count), -1); // None: nothing more
    ASSERT_EQ(look_details(&e, LOOK_BOTTOM, &count), LOOK_BOTTOM_COLOUR);
    ASSERT_EQ(count, 3);
    ASSERT_EQ(look_details(&e, LOOK_CARDS, &count), -1);
}

// Every value the editor can stop on has a name, and no two of a part the
// same one (the palette's colors are named by Tweaks)
TEST(every_value_has_its_name)
{
    for (int p = LOOK_BACKGROUND; p < LOOK_VALUES; p++) {
        if (p == LOOK_ICONS)
            continue;
        const int count = look_partCount(p, ACCENT_COUNT);
        ASSERT_TRUE(count > 1);
        ASSERT_TRUE(strlen(LOOK_PART_NAMES[p]) > 0);
        const bool colour = p == LOOK_TOP_COLOUR || p == LOOK_BOTTOM_COLOUR || p == LOOK_ROW_COLOUR;
        for (int v = 0; v < (colour ? LOOKGEN_PALETTE : count); v++) {
            ASSERT_TRUE(strlen(look_valueName(p, v)) > 0);
            for (int w = 0; w < v; w++)
                ASSERT_TRUE(strcmp(look_valueName(p, v), look_valueName(p, w)) != 0);
        }
    }
    for (int t = 0; t < LOOK_TABS; t++)
        for (int i = 0; i <= LOOK_ICON_SETS; i++)
            for (int j = 0; j < i; j++)
                ASSERT_TRUE(strcmp(LOOK_ICON_NAMES[t][i], LOOK_ICON_NAMES[t][j]) != 0);
}

TEST(surprises_stay_in_range_and_change_something)
{
    uint32_t seed = 0; // as a clock not started: not stuck
    int same_as_before = 0, custom = 0;
    LookEdit e = {.value = {0}};
    look_setStyle(&e, 0);
    for (int n = 0; n < 20000; n++) {
        const int part = n % 2 ? LOOK_LOOKS : (int)look_random(&seed, LOOK_VALUES);
        const LookEdit before = e;
        look_surprise(&e, part, ACCENT_COUNT, &seed);
        for (int p = LOOK_STYLE; p < LOOK_VALUES; p++)
            if (p != LOOK_ICONS)
                ASSERT_TRUE(e.value[p] >= 0 && e.value[p] < look_partCount(p, ACCENT_COUNT));
        for (int i = 0; i < LOOK_TABS; i++)
            ASSERT_TRUE(e.icon[i] >= 0 && e.icon[i] <= LOOK_ICON_SETS);
        same_as_before += same(&before, &e) && part != LOOK_ICONS;
        custom += part == LOOK_LOOKS && e.value[LOOK_ACCENT] == ACCENT_COUNT - 1;
    }
    ASSERT_TRUE(same_as_before < 3); // a whole look may come twice
    ASSERT_EQ(custom, 0);
}

static uint8_t px[640 * 90 * 4];
static int alpha(int x, int y)
{
    return px[(y * 640 + x) * 4 + 3];
}
static const uint8_t bar_mid[4] = {10, 20, 30, 200};

static void draw(LookgenPlace place, int h, const char *spec)
{
    LookgenBar b;
    memset(px, 7, sizeof(px));
    ASSERT_TRUE(lookgen_parse(spec, LOOKGEN_BAR_SHAPES, &b));
    lookgen_draw(px, 640, h, place, &b, 0x4E4E93, bar_mid);
}

TEST(shapes)
{
    draw(LOOKGEN_BOTTOM, 60, "2000");
    ASSERT_EQ(alpha(0, 0), 200);
    ASSERT_EQ(alpha(639, 59), 200);
    ASSERT_EQ(px[0], 10);
    draw(LOOKGEN_BOTTOM, 60, "3000");
    ASSERT_EQ(alpha(0, 30), 0);
    ASSERT_EQ(alpha(8, 7), 0); // the corner
    ASSERT_EQ(alpha(8, 30), 200);
    ASSERT_EQ(alpha(631, 30), 200);
    ASSERT_EQ(alpha(632, 30), 0);
    ASSERT_EQ(alpha(20, 7), 200);
    draw(LOOKGEN_BOTTOM, 60, "4000");
    ASSERT_TRUE(alpha(20, 7) < 200);
    draw(LOOKGEN_TOP, 60, "1000"); // a line towards the page
    ASSERT_EQ(alpha(320, 30), 0);
    ASSERT_EQ(alpha(320, 59), 255);
    draw(LOOKGEN_BOTTOM, 60, "1000");
    ASSERT_EQ(alpha(320, 0), 255);
    ASSERT_EQ(alpha(320, 59), 0);
    draw(LOOKGEN_TOP, 60, "5000"); // Fade: from the edge of the screen
    ASSERT_TRUE(alpha(320, 0) > 220 && alpha(320, 59) == 0);
    draw(LOOKGEN_BOTTOM, 60, "5000");
    ASSERT_TRUE(alpha(320, 0) == 0 && alpha(320, 59) > 220);
    draw(LOOKGEN_TOP, 60, "6000");
    ASSERT_EQ(alpha(320, 7), 255);
    ASSERT_EQ(alpha(320, 30), 0);
    ASSERT_EQ(alpha(631, 30), 255); // both its sides
    ASSERT_EQ(alpha(8, 30), 255);
    draw(LOOKGEN_TOP, 60, "7000");
    ASSERT_TRUE(alpha(320, 7) > alpha(320, 30) && alpha(320, 30) > 0);
    draw(LOOKGEN_TOP, 60, "0000");
    for (int i = 0; i < 640 * 60; i++)
        ASSERT_EQ(px[i * 4 + 3], 0);
}

// rows of any height, up to 20 a page: every shape seen, none outside
TEST(rows_of_any_height)
{
    char spec[5] = "0000";
    for (int shape = 0; shape < LOOKGEN_ROW_SHAPES; shape++)
        for (int h = 1; h <= 90; h++) {
            spec[0] = lookgen_digit(shape);
            draw(LOOKGEN_ROW, h, spec);
            int seen = 0;
            for (int i = 0; i < 640 * h; i++)
                seen += px[i * 4 + 3] > 0;
            ASSERT_TRUE(h < 4 || seen > (shape == LOOKGEN_ROW_CORNERS ? 150 : 640));
            for (int i = 640 * h * 4; i < (int)sizeof(px); i++)
                if (px[i] != 7)
                    ASSERT_EQ(px[i], 7);
        }
}

static LookgenBar bar_of(int colour, int opacity)
{
    return (LookgenBar){LOOKGEN_FULL, colour, 0, opacity, 0xFFEE88};
}

TEST(colours)
{
    uint8_t out[4];
    LookgenBar b = bar_of(LOOKGEN_STYLE, 0);
    lookgen_colour(&b, LOOKGEN_TOP, 0, 0x823FE0, bar_mid, out);
    ASSERT_EQ(memcmp(out, bar_mid, 4), 0);
    b = bar_of(LOOKGEN_ACCENT, 0);
    lookgen_colour(&b, LOOKGEN_TOP, 0, 0x823FE0, bar_mid, out);
    ASSERT_TRUE(out[0] > 0 && out[0] < 0x82); // the buttons on it are in the accent
    b = bar_of(LOOKGEN_PALETTE + 2, 3); // another accent, half see-through
    lookgen_colour(&b, LOOKGEN_BOTTOM, 0, 0x823FE0, bar_mid, out);
    ASSERT_EQ(out[0], 0xFF);
    ASSERT_EQ(out[3], 127);
    // the white text can be read on every accent made lighter
    for (uint32_t rgb = 0; rgb < 0x1000000; rgb += 0x0A0B0D) {
        b = bar_of(LOOKGEN_ACCENT_LIGHT, 0);
        lookgen_colour(&b, LOOKGEN_ROW, 0, rgb, bar_mid, out);
        ASSERT_TRUE(0.2126 * out[0] * out[0] + 0.7152 * out[1] * out[1] + 0.0722 * out[2] * out[2] < 0.31 * 65025);
    }
}

TEST(fills)
{
    const uint8_t c[4] = {80, 80, 150, 200};
    uint8_t a[4], b[4], m[4];
    lookgen_fillAt(c, LOOKGEN_SHADED, 5, 0, 600, 46, a);
    lookgen_fillAt(c, LOOKGEN_SHADED, 5, 45, 600, 46, b);
    ASSERT_TRUE(a[0] > c[0] && b[0] < c[0] && a[3] == 200);
    lookgen_fillAt(c, LOOKGEN_SIDEWAYS, 0, 5, 600, 46, a);
    lookgen_fillAt(c, LOOKGEN_SIDEWAYS, 599, 5, 600, 46, b);
    ASSERT_TRUE(a[2] > b[2]);
    lookgen_fillAt(c, LOOKGEN_GLOW, 0, 5, 600, 46, a);
    lookgen_fillAt(c, LOOKGEN_GLOW, 300, 5, 600, 46, m);
    lookgen_fillAt(c, LOOKGEN_GLOW, 599, 5, 600, 46, b);
    ASSERT_TRUE(m[0] > a[0] && m[0] > b[0] && a[0] - b[0] < 3 && b[0] - a[0] < 3);
    lookgen_fillAt(c, LOOKGEN_FADE_OUT, 0, 5, 600, 46, a);
    lookgen_fillAt(c, LOOKGEN_FADE_OUT, 599, 5, 600, 46, b);
    ASSERT_TRUE(a[3] == 200 && b[3] == 0);
}

TEST(dark_bars_on_black)
{
    const uint8_t own[4] = {18, 18, 18, 255}, grey[4] = {39, 39, 39, 255};
    uint8_t out[4];
    LookgenBar b = bar_of(LOOKGEN_DARK, 0);
    lookgen_colour(&b, LOOKGEN_BOTTOM, 0, 0, own, out);
    ASSERT_TRUE(out[0] > 18 && out[3] == 255);
    lookgen_colour(&b, LOOKGEN_BOTTOM, 0, 0, grey, out);
    ASSERT_EQ(out[0], 0);
}

static int over(int page, int x, int y) // a grey page under the picture
{
    const uint8_t *p = &px[(y * 640 + x) * 4];
    return (p[0] * p[3] + page * (255 - p[3])) / 255;
}

// "a line where there should not be one" (Andy, 4.6.2-dev5): black on a dark
// page, seen in the middle only; and one that ended halfway
TEST(a_line_is_seen_on_any_page)
{
    static const char *const specs[] = {"1000", "1100", "1130", "1140", "1500", "1700"};
    for (int i = 0; i < 6; i++)
        for (int page = 0; page <= (i == 0 ? 80 : 240); page += 40) {
            draw(LOOKGEN_BOTTOM, 60, specs[i]);
            for (int x = 180; x <= 460; x += 20) {
                const int a = abs(over(page, x, 0) - page), b = abs(over(page, x, 1) - page);
                ASSERT_TRUE(a >= 20 || b >= 20);
            }
        }
    draw(LOOKGEN_BOTTOM, 60, "1040"); // both its ends alike
    ASSERT_EQ(alpha(320, 0), 255);
    ASSERT_EQ(alpha(20, 0), 0);
    ASSERT_EQ(alpha(619, 0), 0);
    for (int x = 20; x < 320; x++)
        ASSERT_EQ(alpha(x, 0), alpha(639 - x, 0));
    draw(LOOKGEN_TOP, 60, "6100"); // a dark frame has a light side
    ASSERT_TRUE(over(0, 320, 7) + over(0, 320, 8) > 40);
    draw(LOOKGEN_ROW, 60, "3100");
    ASSERT_TRUE(over(0, 320, 2) + over(0, 320, 3) > 40);
}

// Under the first row, from edge to edge, it was taken for a border of the
// top bar
TEST(the_underline_row_is_not_a_border)
{
    draw(LOOKGEN_ROW, 60, "5000");
    ASSERT_EQ(alpha(320, 58), 255);
    ASSERT_EQ(alpha(130, 58), 255);
    ASSERT_EQ(alpha(0, 58), 0);
    ASSERT_EQ(alpha(639, 58), 0);
    ASSERT_TRUE(alpha(30, 58) < alpha(60, 58) && alpha(610, 58) < alpha(580, 58));
}

// The A button and the logo, in the accent, went out of sight on a light bar
// of the same accent
TEST(the_buttons_stand_out_on_a_bar)
{
    static const uint32_t accents[] = {0x9E2C45, 0x4E4E93, 0xB5541C, 0x5E6B12, 0x2A3A66, 0x4A4A50, 0xC8A21A, 0x101014};
    static const int at[] = {28, 60, 190};
    for (int shape = LOOKGEN_FULL; shape <= LOOKGEN_PILL; shape++)
        for (int colour = 0; colour <= LOOKGEN_BLACK; colour++)
            for (int fill = 0; fill < LOOKGEN_FADE_OUT; fill++)
                for (int a = 0; a < 8; a++) {
                    if (colour == LOOKGEN_STYLE && fill == LOOKGEN_SOLID)
                        continue; // as the style drew it
                    const uint8_t acc[3] = {(uint8_t)(accents[a] >> 16), (uint8_t)(accents[a] >> 8), (uint8_t)accents[a]};
                    LookgenBar b = {shape, colour, fill, 0, 0};
                    memset(px, 0, sizeof(px));
                    lookgen_draw(px, 640, 60, LOOKGEN_BOTTOM, &b, accents[a], bar_mid);
                    for (int p = 0; p < 3; p++) {
                        const int own = lookgen_light(acc) + 500, bar = lookgen_light(&px[(30 * 640 + at[p]) * 4]) + 500;
                        const int least = p < 2 ? 15 : 13;
                        ASSERT_TRUE(bar * least <= own * 10 + 300 || own * least <= bar * 10 + 300);
                        ASSERT_TRUE(bar <= 3700 || px[(30 * 640 + at[p]) * 4 + 3] < 255); // white is still read on it
                    }
                }
}

// A style's own bar may be a pane of white at 6 to 10%: Fade, or an opacity
// chosen, made it a white bar under the white text
TEST(a_light_pane_does_not_become_a_white_bar)
{
    static const uint8_t panes[][4] = {{255, 255, 255, 16}, {255, 255, 255, 26}, {18, 18, 18, 255}};
    for (int i = 0; i < 3; i++)
        for (int place = LOOKGEN_TOP; place <= LOOKGEN_BOTTOM; place++)
            for (int shape = LOOKGEN_FULL; shape < LOOKGEN_BAR_SHAPES; shape++)
                for (int colour = LOOKGEN_STYLE; colour <= LOOKGEN_LIGHT; colour++)
                    for (int opacity = 0; opacity < 3; opacity++) {
                        LookgenBar b = {shape, colour, LOOKGEN_SOLID, opacity, 0};
                        memset(px, 0, sizeof(px));
                        lookgen_draw(px, 640, 60, place, &b, 0x85538F, panes[i]);
                        int white = 0;
                        for (int x = 40; x < 600; x += 8) {
                            const uint8_t *q = &px[(30 * 640 + x) * 4];
                            uint8_t c[3];
                            for (int k = 0; k < 3; k++) // on a dark page
                                c[k] = (uint8_t)((q[k] * q[3] + 24 * (255 - q[3])) / 255);
                            white += lookgen_light(c) + 500 > 4000;
                        }
                        ASSERT_EQ(white, 0);
                    }
}

// Glossy is lit above the middle, where the upper half of the buttons is
TEST(the_buttons_stand_out_on_a_glossy_bar)
{
    static const uint32_t accents[] = {0x9E2C45, 0x3C509E, 0x007000, 0xDE1C6A, 0x917016, 0x5C6370, 0x101014};
    static const int at[] = {28, 60, 190};
    for (int colour = 0; colour <= LOOKGEN_BLACK; colour++)
        for (int a = 0; a < 7; a++) {
            const uint8_t acc[3] = {(uint8_t)(accents[a] >> 16), (uint8_t)(accents[a] >> 8), (uint8_t)accents[a]};
            LookgenBar b = {LOOKGEN_FULL, colour, LOOKGEN_GLOSSY, 0, 0};
            memset(px, 0, sizeof(px));
            lookgen_draw(px, 640, 60, LOOKGEN_BOTTOM, &b, accents[a], bar_mid);
            for (int y = 18; y <= 42; y += 6)
                for (int p = 0; p < 3; p++) {
                    const uint8_t *q = &px[(y * 640 + at[p]) * 4];
                    const int own = lookgen_light(acc) + 500, bar = lookgen_light(q) + 500, least = p < 2 ? 14 : 12;
                    ASSERT_TRUE(q[3] < 255 || bar * least <= own * 10 || own * least <= bar * 10);
                }
        }
}

TEST(specs)
{
    LookgenBar b;
    ASSERT_TRUE(lookgen_parse("7m44", LOOKGEN_BAR_SHAPES, &b));
    ASSERT_EQ(b.colour, LOOKGEN_COLOURS - 1);
    ASSERT_EQ(lookgen_digit(b.colour), 'm');
    const char *bad[] = {"", "000", "00000", "g000", "0n00", "00a0", "0005", "0A00", "-100", NULL};
    for (int i = 0; i < 10; i++)
        ASSERT_FALSE(lookgen_parse(bad[i], LOOKGEN_BAR_SHAPES, &b));
    ASSERT_EQ(lookgen_find(LOOKGEN_PLACE_NAMES, LOOKGEN_PLACES, "row"), LOOKGEN_ROW);
    ASSERT_EQ(lookgen_find(LOOKGEN_PLACE_NAMES, LOOKGEN_PLACES, "x"), -1);
    ASSERT_TRUE(lookgen_fits(48, 12));
    ASSERT_TRUE(lookgen_fits(640, 60));
    ASSERT_FALSE(lookgen_fits(640, 2));
    ASSERT_FALSE(lookgen_fits(640, 11));
    ASSERT_FALSE(lookgen_fits(30, 60));
}

TEST(ready_looks)
{
    Look a, b;
    char line[LOOK_LINE_MAX], start[LOOK_LINE_MAX];
    for (int i = 0; i < LOOK_READY; i++) {
        look_ready(i, &a);
        // every field understood, none dropped as damaged
        look_formatParts(&a.edit, line, sizeof(line));
        snprintf(start, sizeof(start), "%s %c", LOOK_READY_VALUES[i].parts, lookgen_digit(LOOK_READY_VALUES[i].icons));
        ASSERT_EQ(strncmp(line, start, strlen(start)), 0);
        ASSERT_TRUE(a.edit.value[LOOK_ACCENT] >= 0 && a.edit.value[LOOK_ACCENT] < CUSTOM);
        for (int j = 0; j < i; j++) {
            look_ready(j, &b);
            ASSERT_FALSE(look_same(&a, &b, CUSTOM));
        }
    }
    look_ready(0, &a);
    ASSERT_TRUE(look_isOwn(&a.edit, LOOK_BOTTOM)); // as RedOnion comes
}

TEST(my_looks)
{
    char line[LOOK_LINE_MAX + 32];
    Look a, back;
    for (int i = 0; i < LOOK_READY; i++) {
        look_ready(i, &a);
        a.edit.value[LOOK_ACCENT] = CUSTOM;
        a.rgb = 0x0823FE;
        look_formatMine(&a, line, sizeof(line));
        ASSERT_TRUE(look_parseMine(line, &back));
        ASSERT_TRUE(look_same(&a, &back, CUSTOM));
        ASSERT_EQ(back.edit.value[LOOK_STYLE], a.edit.value[LOOK_STYLE]);
        back.rgb++;
        ASSERT_FALSE(look_same(&a, &back, CUSTOM));
        back.rgb--;
        back.edit.value[LOOK_ROW_OPACITY] ^= 1; // the details count
        ASSERT_FALSE(look_same(&a, &back, CUSTOM));
    }
    ASSERT_FALSE(look_parseMine("", &back));
    ASSERT_FALSE(look_parseMine("3 99 000000 0 0 0000 0000 0000 000000 0", &back));
    ASSERT_FALSE(look_parseMine(NULL, &back));
    ASSERT_FALSE(look_parseMine("3 16 000000 0 0 0000 0000 0000 000000 0", &back)); // 0..15 before
    ASSERT_FALSE(look_parseMine("3 123 000000 0 0 0000 0000 0000 000000 0", &back));
    // the accents of looks kept with 4.6.2-tester1, and the same written now
    static const int before[][2] = {{0, 0}, {1, 9}, {2, 5}, {8, 12}, {12, 14}, {14, 8}, {15, ACCENT_CUSTOM_INDEX}};
    for (int i = 0; i < 7; i++)
        for (int now = 0; now < 2; now++) {
            snprintf(line, sizeof(line), "3 %d 0823FE 0 0 0000 0000 0000 000000 0", now ? before[i][1] + 100 : before[i][0]);
            ASSERT_TRUE(look_parseMine(line, &back));
            ASSERT_EQ(ACCENT_ORDER[back.edit.value[LOOK_ACCENT]], before[i][1]);
        }
    LookList l = {.count = 0};
    for (int i = 0; i < LOOK_READY; i++) {
        look_ready(i, &a);
        look_listAdd(&l, &a, -1);
    }
    a.rgb = 1;
    a.edit.value[LOOK_ACCENT] = CUSTOM;
    ASSERT_EQ(look_listFind(&l, &a, CUSTOM), -1);
    look_listAdd(&l, &a, 1);
    ASSERT_EQ(look_listFind(&l, &a, CUSTOM), LOOK_READY);
    look_name(&l, LOOK_READY, line, sizeof(line));
    ASSERT_STREQ(line, "My look 2");
    look_name(&l, 3, line, sizeof(line));
    ASSERT_STREQ(line, "Sunset");
    look_name(&l, -1, line, sizeof(line));
    ASSERT_STREQ(line, "Custom");
}

TEST(theme_style_keeps_the_icons)
{
    char line[LOOK_LINE_MAX];
    look_styleParts(4, "2 3 1200 2000 2010 409125 0", line, sizeof(line));
    ASSERT_STREQ(line, "0 0 0000 0000 0000 409125 0");
    look_styleParts(10, "2 3 1200 2000 2010 409j25 0", line, sizeof(line)); // Raised
    ASSERT_STREQ(line, "16 11 0000 9000 7000 409j25 0");
    look_styleParts(0, line, line, sizeof(line));
    ASSERT_STREQ(line, "0 0 0000 0000 0000 409j25 0");
}

TEST(one_icon_at_a_time_and_the_mix_is_not_lost)
{
    LookEdit e = {.value = {0}};
    int mix[LOOK_TABS] = {0};
    look_stepIcon(&e, 1, 1);
    look_stepIcon(&e, 2, -1);
    const int made[LOOK_TABS] = {0, 1, LOOK_ICON_SETS, 0, 0, 0};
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

static uint8_t scene[2][LOOKSCENE_W * LOOKSCENE_H * 4];

// Every background made here different, dark enough for the white text, and
// turned over for the theme
TEST(pane_takes_the_background_it_stands_on)
{
    /* a background seen as r = x / 4, g = y / 4, stored upside down */
    static uint8_t bg[LOOKSCENE_W * LOOKSCENE_H * 3], px[256 * 430 * 4];
    for (int y = 0; y < LOOKSCENE_H; y++)
        for (int x = 0; x < LOOKSCENE_W; x++) {
            uint8_t *p = bg + ((size_t)(LOOKSCENE_H - 1 - y) * LOOKSCENE_W + LOOKSCENE_W - 1 - x) * 3;
            p[0] = x / 4, p[1] = y / 4, p[2] = 7;
        }
    for (int i = 0; i < 256 * 430; i++)
        px[i * 4] = 39, px[i * 4 + 3] = i % 256;
    lookscene_pane(px, 256, 430, bg);
    const uint8_t *first = px, *last = px + (419 * 256 + 255) * 4, *below = px + (429 * 256 + 255) * 4;
    ASSERT_EQ(first[0], 384 / 4);
    ASSERT_EQ(first[1], 60 / 4);
    ASSERT_EQ(first[2], 7);
    ASSERT_EQ(first[3], 0); /* as see-through as it was */
    ASSERT_EQ(last[0], 639 / 4);
    ASSERT_EQ(last[1], 479 / 4);
    ASSERT_EQ(last[3], 255);
    ASSERT_EQ(below[1], 479 / 4); /* one taller than the screen */
}

static uint8_t sheet[LOOKSCENE_W * LOOKSCENE_SHEET_H];

TEST(scenes)
{
    ASSERT_EQ(LOOKSCENE_COUNT, LOOK_BACKGROUNDS - 7);
    ASSERT_EQ(LOOKGEN_CARDS, LOOK_CARDS_KINDS - 7);
    const uint32_t accents[] = {0x4E4E93, 0xB5541C, 0xFFFFFF};
    memset(sheet, 255, sizeof(sheet)); // the lightest the icons can be
    for (int a = 0; a < 3; a++) {
        uint64_t sums[LOOKSCENE_COUNT];
        for (int i = 0; i < LOOKSCENE_COUNT; i++) {
            lookscene_draw(scene[0], i, accents[a], 0, sheet);
            long top = 0;
            for (int p = 0; p < 640 * 330; p++) // where the lists' text starts from
                top += scene[0][p * 4 + 1];
            ASSERT_TRUE(top / (640 * 330) < 90);
            sums[i] = 14695981039346656037u;
            for (size_t p = 0; p < sizeof(scene[0]); p++)
                sums[i] = (sums[i] ^ scene[0][p]) * 1099511628211u;
            for (int j = 0; j < i; j++)
                ASSERT_TRUE(sums[i] != sums[j]);
        }
    }
    memcpy(scene[1], scene[0], sizeof(scene[0]));
    lookscene_turn(scene[1]);
    ASSERT_EQ(memcmp(scene[0], scene[1] + sizeof(scene[1]) - 4, 4), 0);
    lookscene_turn(scene[1]);
    ASSERT_EQ(memcmp(scene[0], scene[1], sizeof(scene[0])), 0);
}

// The thirty-two that came last: always the same drawing, whatever was in the
// memory, nothing see-through, and white text can be read on them (WCAG 4.5)
// in every place the size of a letter
TEST(the_backgrounds_from_dunes_on)
{
    static const struct {
        LookScene scene;
        const char *name;
    } named[] = {
        {LOOKSCENE_DUNES, "Dunes"}, {LOOKSCENE_SUNSET, "Sunset"}, {LOOKSCENE_LIGHTNING, "Lightning"},
        {LOOKSCENE_TERRAIN, "Terrain"}, {LOOKSCENE_CONSTELLATIONS, "Star map"}, {LOOKSCENE_LOWPOLY, "Low poly"},
        {LOOKSCENE_EQUALIZER, "Equalizer"}, {LOOKSCENE_BRICKS, "Bricks"}, {LOOKSCENE_MAZE, "Maze"},
        {LOOKSCENE_GAMEPADS, "Gamepads"}, {LOOKSCENE_PINES, "Pines"}, {LOOKSCENE_SNOW, "Snow"},
        {LOOKSCENE_TRIANGLES, "Triangles"}, {LOOKSCENE_HALFTONE, "Halftone"}, {LOOKSCENE_ALIENS, "Aliens"},
        {LOOKSCENE_CARTRIDGES, "Cartridges"}, {LOOKSCENE_CASSETTES, "Cassettes"}, {LOOKSCENE_ARCADE, "Arcade"},
        {LOOKSCENE_HEARTS, "Hearts"}, {LOOKSCENE_SOUND, "Sound"}, {LOOKSCENE_POLKA, "Polka dots"},
        {LOOKSCENE_TERRAZZO, "Terrazzo"}, {LOOKSCENE_CAMO, "Camo"}, {LOOKSCENE_CRYSTALS, "Crystals"},
        {LOOKSCENE_ROCKETS, "Rockets"}, {LOOKSCENE_COMETS, "Comets"}, {LOOKSCENE_PAPERCUT, "Papercut"},
        {LOOKSCENE_ORIGAMI, "Origami"}, {LOOKSCENE_CRT, "CRT"}, {LOOKSCENE_CODE, "Code rain"},
        {LOOKSCENE_GLASS, "Mosaic"}, {LOOKSCENE_PUZZLE, "Puzzle"}};
    ASSERT_EQ(sizeof(named) / sizeof(named[0]), LOOKSCENE_COUNT - LOOKSCENE_DUNES);
    for (int i = 0; i < LOOKSCENE_COUNT - LOOKSCENE_DUNES; i++) {
        ASSERT_EQ((int)named[i].scene, LOOKSCENE_DUNES + i);
        ASSERT_STREQ(LOOK_BACKGROUND_NAMES[named[i].scene + 7], named[i].name);
    }
    ASSERT_EQ(LOOKSCENE_PUZZLE + 8, 61); // as kept in lookParts
    ASSERT_EQ(LOOKSCENE_PUZZLE, LOOKSCENE_COUNT - 1);
    const uint32_t accents[] = {0x39853C, 0x917016, 0x1F6AD6}; // the lightest of the palette, and Blue
    for (int a = 0; a < 3; a++)
        for (int i = LOOKSCENE_DUNES; i < LOOKSCENE_COUNT; i++) {
            memset(scene[0], 0, sizeof(scene[0]));
            memset(scene[1], 170, sizeof(scene[1]));
            lookscene_draw(scene[0], i, accents[a], 0, NULL);
            lookscene_draw(scene[1], i, accents[a], 0, NULL);
            ASSERT_EQ(memcmp(scene[0], scene[1], sizeof(scene[0])), 0);
            for (size_t p = 3; p < sizeof(scene[0]); p += 4)
                if (scene[0][p] != 255)
                    ASSERT_EQ(scene[0][p], 255);
            for (int y = 0; y + 20 <= LOOKSCENE_H; y += 20)
                for (int x = 0; x + 12 <= LOOKSCENE_W; x += 12) {
                    double light = 0;
                    for (int n = 0; n < 240; n++) {
                        static const double part[3] = {0.2126, 0.7152, 0.0722};
                        const uint8_t *p = scene[0] + ((y + n / 12) * LOOKSCENE_W + x + n % 12) * 4;
                        for (int c = 0; c < 3; c++)
                            light += part[c] * pow(p[c] / 255.0, 2.2) / 240;
                    }
                    if (1.05 / (light + 0.05) < 4.5)
                        ASSERT_EQ(i, -1); // which one
                }
        }
}

// X on Background: the arrows round the small ones, and the rows shown
// Drawn small on a dark page: the drawing is seen, black stays black
TEST(small_backgrounds_are_lighter)
{
    uint32_t p[1000];
    for (int i = 0; i < 1000; i++) // Contours in graphite: 13 and 27 of 255
        p[i] = i % 5 == 0 ? 0x001b1b1b : 0x000d0d0d;
    look_thumbLight(p, 1000);
    ASSERT_TRUE((p[0] & 255) >= 75);
    ASSERT_TRUE((p[1] & 255) <= 25);
    for (int i = 0; i < 1000; i++)
        p[i] = 0;
    look_thumbLight(p, 1000);
    ASSERT_EQ(p[7], 0);
    for (int i = 0; i < 1000; i++) // a colour keeps its hue, and is never past the top
        p[i] = i < 900 ? 0xff100408 : i < 995 ? 0xff401020 : 0xffff4080;
    look_thumbLight(p, 1000);
    ASSERT_EQ(p[950] >> 24, 255);
    ASSERT_TRUE((p[950] >> 16 & 255) >= 150);
    ASSERT_TRUE(abs((int)(p[950] >> 16 & 255) - 4 * (int)(p[950] >> 8 & 255)) <= 4);
    ASSERT_EQ(p[999], 0xffff4080);
}

TEST(all_the_backgrounds_with_the_arrows)
{
    for (int count = 1; count <= 40; count++)
        for (int at = 0; at < count; at++) {
            ASSERT_EQ(look_gridMove(look_gridMove(at, count, 1, 0), count, -1, 0), at);
            for (int down = -1; down <= 1; down += 2) {
                int to = at, seen = 0;
                do {
                    to = look_gridMove(to, count, 0, down);
                    ASSERT_TRUE(to >= 0 && to < count);
                    seen++;
                } while (to % LOOK_GRID_COLUMNS == at % LOOK_GRID_COLUMNS && to != at && seen < 40);
                ASSERT_TRUE(seen <= (count + LOOK_GRID_COLUMNS - 1) / LOOK_GRID_COLUMNS);
            }
            for (int top = 0; top < 10; top++) {
                const int now = look_gridTop(top, at), row = at / LOOK_GRID_COLUMNS;
                ASSERT_TRUE(now >= 0 && row >= now && row < now + LOOK_GRID_ROWS);
                ASSERT_TRUE(now == top || row == now || row == now + LOOK_GRID_ROWS - 1); // no more than it takes
            }
        }
    ASSERT_EQ(look_gridMove(0, 29, -1, 0), 28);
    ASSERT_EQ(look_gridMove(28, 29, 1, 0), 0);
    ASSERT_EQ(look_gridMove(5, 29, 0, 1), 9);
    ASSERT_EQ(look_gridMove(26, 29, 0, 1), 28); // a shorter row: its last one
    ASSERT_EQ(look_gridMove(28, 29, 0, 1), 0);
    ASSERT_EQ(look_gridMove(2, 29, 0, -1), 28);
}

// Dark's and Outline's pages can't be told from each other: Outline's is not
// offered, by no key and by no surprise; the style and a look kept have it
TEST(outlines_page_is_not_offered_twice)
{
    const int count = look_partCount(LOOK_BACKGROUND, 0);
    ASSERT_STREQ(LOOK_BACKGROUND_NAMES[LOOK_BACKGROUND_TWIN], "Outline");
    ASSERT_STREQ(LOOK_BACKGROUND_NAMES[look_backgroundAt(look_backgroundPlace(LOOK_BACKGROUND_TWIN))], "Dark");
    for (int place = 0; place < count - 1; place++) {
        ASSERT_TRUE(look_backgroundAt(place) != LOOK_BACKGROUND_TWIN && look_backgroundAt(place) < count);
        ASSERT_EQ(look_backgroundPlace(look_backgroundAt(place)), place);
    }
    ASSERT_EQ(look_backgroundAt(count - 2), count - 1);
    for (int dir = -1; dir <= 1; dir += 2) {
        LookEdit e = {.value = {0}};
        look_setStyle(&e, 0);
        for (int n = 0; n < count - 1; n++) {
            look_step(&e, LOOK_BACKGROUND, dir, ACCENT_COUNT);
            ASSERT_TRUE(e.value[LOOK_BACKGROUND] != LOOK_BACKGROUND_TWIN);
            ASSERT_EQ(e.value[LOOK_BACKGROUND] == 0, n == count - 2); // once round: all the others
        }
    }
    uint32_t seed = 1;
    LookEdit e = {.value = {0}};
    look_setStyle(&e, 0);
    for (int n = 0; n < 20000; n++) {
        const int was = e.value[LOOK_BACKGROUND];
        look_surprise(&e, n % 2 ? LOOK_LOOKS : LOOK_BACKGROUND, ACCENT_COUNT, &seed);
        ASSERT_TRUE(e.value[LOOK_BACKGROUND] != LOOK_BACKGROUND_TWIN);
        ASSERT_TRUE(n % 2 || e.value[LOOK_BACKGROUND] != was);
    }
    look_setStyle(&e, LOOK_BACKGROUND_TWIN);
    ASSERT_EQ(e.value[LOOK_BACKGROUND], LOOK_BACKGROUND_TWIN);
}

// One chosen on the page with all of them: the look is the one LEFT and RIGHT
// make, the bars that follow the background and a picture's shade with it
TEST(a_background_chosen_on_the_page_brings_its_own)
{
    look_pictures.count = 1;
    snprintf(look_pictures.name[0], sizeof(look_pictures.name[0]), "%s", "Beach.png");
    const int count = look_partCount(LOOK_BACKGROUND, 0);
    for (int from = 0; from < count; from++)
        for (int to = 0; to < count; to++) {
            LookEdit keys, page;
            memset(&keys, 0, sizeof(keys));
            look_setStyle(&keys, 0);
            look_setBackground(&keys, from);
            page = keys;
            if (to != from)
                look_setBackground(&keys, to);
            page.value[LOOK_BACKGROUND] = to;
            look_chooseBackground(&page, from);
            ASSERT_EQ(memcmp(&page, &keys, sizeof(page)), 0);
        }
    look_pictures.count = 0;
}

// Bokeh, the 18th: lights out of focus, no line or point between the rows
TEST(bokeh_is_soft)
{
    ASSERT_STREQ(LOOK_BACKGROUND_NAMES[LOOKSCENE_BOKEH + 7], "Bokeh");
    ASSERT_EQ(LOOKSCENE_BOKEH + 8, 18); // as kept in lookParts
    const uint32_t accents[] = {0x4E4E93, 0xB5541C, 0x168191};
    for (int a = 0; a < 3; a++) {
        int step = 0, brightest = 0;
        lookscene_draw(scene[0], LOOKSCENE_BOKEH, accents[a], 0, NULL);
        for (int y = 0; y < LOOKSCENE_H; y++)
            for (int x = 1; x < LOOKSCENE_W; x++)
                for (int c = 0; c < 3; c++) {
                    const uint8_t *p = scene[0] + (y * LOOKSCENE_W + x) * 4 + c;
                    step = abs(p[0] - p[-4]) > step ? abs(p[0] - p[-4]) : step;
                    brightest = p[0] > brightest ? p[0] : brightest;
                }
        ASSERT_TRUE(step <= 25); // the bubbles that were here: 49 and more
        ASSERT_TRUE(brightest < 150);
    }
}

// App icons and Line icons: the first screen of the sheet in relief around
// 128, the second as lines on 0
TEST(scenes_of_small_icons)
{
    const size_t at = 100 * LOOKSCENE_W + 50, low = 470 * LOOKSCENE_W + 50, screen = LOOKSCENE_W * LOOKSCENE_H;
    memset(sheet, 128, screen);
    memset(sheet + screen, 0, screen);
    for (int i = LOOKSCENE_APPS; i <= LOOKSCENE_LINES; i++) { // nothing on the page, and no sheet
        lookscene_draw(scene[0], i, 0xB5541C, 0, NULL);
        lookscene_draw(scene[1], i, 0xB5541C, 0, sheet);
        ASSERT_EQ(memcmp(scene[0], scene[1], sizeof(scene[0])), 0);
    }
    sheet[at] = 255, sheet[at + 1] = 1, sheet[low] = 255, sheet[screen + at + 2] = 255;
    lookscene_draw(scene[0], LOOKSCENE_APPS, 0xB5541C, 0, sheet);
    const uint8_t *p = scene[0] + at * 4, *foot = scene[0] + low * 4;
    ASSERT_TRUE(p[0] > p[8] + 20 && p[4] + 10 < p[8]); // lighter, darker, the page
    ASSERT_TRUE(foot[0] - foot[8] < (p[0] - p[8]) / 2);  // fading down
    ASSERT_TRUE(p[8] > foot[8] + 15);
    lookscene_draw(scene[0], LOOKSCENE_LINES, 0xB5541C, 0, sheet);
    ASSERT_TRUE(p[8] > p[0] + 20);
    ASSERT_EQ(memcmp(p, p + 4, 4), 0);
}

// How far the drawing is from the page it is on
static long drawn(int which, int level)
{
    long sum = 0;
    lookscene_draw(scene[0], which, 0xB5541C, level, sheet);
    lookscene_draw(scene[1], which, 0xB5541C, 99, NULL); // no such level: strong
    if (lookscene_hasSheet(which)) { // without the sheet, the page alone
        for (size_t i = 0; i < sizeof(scene[0]); i++)
            sum += abs(scene[0][i] - scene[1][i]);
        return sum;
    }
    for (size_t i = 0; i < sizeof(scene[0]); i++)
        sum += scene[0][i];
    return sum;
}

TEST(intensity)
{
    const size_t screen = LOOKSCENE_W * LOOKSCENE_H;
    for (size_t i = 0; i < screen; i++)
        sheet[i] = i % 3 ? 255 : 1, sheet[screen + i] = i % 2 ? 255 : 0;
    for (int i = 0; i < LOOKSCENE_COUNT; i++) {
        if (i > LOOKSCENE_LINES) { // some are drawn darker than the page: how far from Light
            static uint8_t light_one[sizeof(scene[0])];
            long far[2] = {0, 0};
            lookscene_draw(light_one, i, 0xB5541C, 2, NULL);
            for (int level = 0; level < 2; level++) {
                lookscene_draw(scene[0], i, 0xB5541C, level, NULL);
                for (size_t p = 0; p < sizeof(light_one); p++)
                    far[level] += abs(scene[0][p] - light_one[p]);
            }
            ASSERT_TRUE(far[0] > far[1] && far[1] > 0);
            continue;
        }
        const long strong = drawn(i, 0), medium = drawn(i, 1), light = drawn(i, 2);
        if (i < LOOKSCENE_STRIPES)
            ASSERT_TRUE(strong == medium && medium == light);
        else
            ASSERT_TRUE(strong > medium && medium > light);
    }
    char line[LOOK_LINE_MAX];
    int count, rows[LOOK_ROWS_MAX];
    LookEdit e = {.value = {0}}, back = {.value = {0}};
    look_load_parts(&e, 5, "14 4 0000 4130 4000 557556 0"); // kept before there was one
    ASSERT_EQ(e.value[LOOK_INTENSITY], 0);
    ASSERT_STREQ(look_valueName(LOOK_INTENSITY, 0), "Strong");
    ASSERT_EQ(look_details(&e, LOOK_BACKGROUND, &count), LOOK_INTENSITY);
    ASSERT_EQ(look_detailRows(&e, LOOK_BACKGROUND, rows), 2);
    ASSERT_STREQ(LOOK_PART_NAMES[rows[1]], "Intensity");
    look_step(&e, LOOK_INTENSITY, -1, ACCENT_COUNT);
    look_formatParts(&e, line, sizeof(line));
    ASSERT_STREQ(line, "14 4 0000 4130 4000 557556 2");
    look_load_parts(&back, 5, line);
    ASSERT_TRUE(same(&e, &back));
    look_step(&e, LOOK_BACKGROUND, 1, ACCENT_COUNT); // Line icons: as light
    ASSERT_EQ(e.value[LOOK_INTENSITY], 2);
    look_setBackground(&e, 9); // Retro has none
    ASSERT_EQ(e.value[LOOK_INTENSITY], 0);
    ASSERT_EQ(look_details(&e, LOOK_BACKGROUND, &count), -1);
    look_load_parts(&back, 5, "12 0 0000 0000 0000 000000 7");
    ASSERT_EQ(back.value[LOOK_INTENSITY], 0);
}

// Tweaks and accentgen leave a sheet of another size out
TEST(the_sheet_of_small_icons_is_as_read)
{
    uint8_t head[26];
    FILE *fp = fopen("../static/build/.tmp_update/res/accent/scene-icons.png", "rb");
    ASSERT_TRUE(fp != NULL);
    const size_t n = fread(head, 1, sizeof(head), fp);
    fclose(fp);
    ASSERT_EQ(n, sizeof(head));
    ASSERT_EQ(head[18] << 8 | head[19], LOOKSCENE_W);
    ASSERT_EQ(head[22] << 8 | head[23], LOOKSCENE_SHEET_H);
    ASSERT_EQ(head[24], 8); // bits, grey
    ASSERT_EQ(head[25], 0);
}

TEST(a_picture_of_any_size)
{
    static uint8_t src[1300 * 1000 * 4];
    const int sizes[][2] = {{640, 480}, {1, 1}, {1280, 960}, {1300, 480}, {200, 900}, {752, 560}, {641, 3}};
    for (int s = 0; s < 7; s++) {
        const int w = sizes[s][0], h = sizes[s][1];
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++) { // red on the left, blue on the right
                uint8_t *p = src + ((size_t)y * w + x) * 3;
                p[0] = x < w / 2 ? 200 : 0, p[1] = 50, p[2] = x < w / 2 ? 0 : 200;
            }
        lookscene_fit(scene[0], src, w, h, 3);
        const uint8_t *left = scene[0] + (240 * 640 + 100) * 4, *right = scene[0] + (240 * 640 + 540) * 4;
        ASSERT_EQ(right[2], 200);
        ASSERT_EQ(right[1], 50);
        if (w > 1) {
            ASSERT_EQ(left[0], 200);
            ASSERT_EQ(left[2], 0);
        }
        ASSERT_EQ(scene[0][640 * 480 * 4 - 1], 255);
    }
    memset(src, 200, 640 * 480 * 4);
    for (int i = 0; i < 640 * 480; i++)
        src[i * 4 + 3] = 0; // see-through: black
    lookscene_fit(scene[0], src, 640, 480, 4);
    ASSERT_EQ(scene[0][4000], 0);
    memset(scene[0], 200, sizeof(scene[0]));
    lookscene_darken(scene[0], 1);
    ASSERT_TRUE(scene[0][0] < 140);
    lookscene_darken(scene[0], 0);
    ASSERT_TRUE(scene[0][0] > 120);
}

// The grey label on a card that is not selected (Duotone's was at 2.1:1 over
// a light page)
TEST(the_label_is_read_on_a_plain_card)
{
    static uint8_t sheet[LOOKGEN_CELL * LOOKGEN_ICONS * LOOKGEN_CELL * LOOKGEN_TABS], card[LOOKGEN_CARD_W * LOOKGEN_CARD_H * 4];
    static const uint32_t accents[] = {0x39853C, 0xDE1C6A, 0x8A3BE8, 0x006280, 0xBF2699, 0x917016};
    for (int kind = 0; kind < LOOKGEN_CARDS; kind++)
        for (int a = 0; a < 6; a++) {
            lookgen_card(card, sheet, kind, 0, 0, 0, accents[a]);
            for (int x = 40; x <= 110; x += 10) {
                const uint8_t *p = card + (225 * LOOKGEN_CARD_W + x) * 4;
                uint8_t c[3];
                for (int k = 0; k < 3; k++) // the page there: a dark accent
                    c[k] = (uint8_t)((p[k] * p[3] + (accents[a] >> (16 - 8 * k) & 255) * 50 / 100 * (255 - p[3])) / 255);
                ASSERT_TRUE(lookgen_light(c) < 850);
            }
        }
}

// The cards drawn here: a selected one is not a plain one, with any style
TEST(cards_made_here)
{
    static uint8_t sheet[LOOKGEN_CELL * LOOKGEN_ICONS * LOOKGEN_CELL * LOOKGEN_TABS], card[2][LOOKGEN_CARD_W * LOOKGEN_CARD_H * 4];
    memset(sheet + 9 * LOOKGEN_CELL, 255, LOOKGEN_CELL); // the first row of tab 0's last icon
    for (int kind = 0; kind < LOOKGEN_CARDS; kind++) {
        for (int sel = 0; sel < 2; sel++) {
            lookgen_card(card[sel], sheet, kind, 0, 9, sel, 0x4E4E93);
            ASSERT_EQ(card[sel][(51 * LOOKGEN_CARD_W + 78) * 4 + 3], 255); // the icon
            ASSERT_EQ(card[sel][3], 0);                                   // around the card
        }
        ASSERT_TRUE(memcmp(card[0], card[1], sizeof(card[0])) != 0);
    }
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
            memset(sheet + ((size_t)(4 * CELL + y) * LOOKGEN_ICONS + 3) * CELL + 54, 255, 20);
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

/* The shadow under an icon, made along the rows and then down them: the
   same, to the last bit, as the sum over the 7 by 7 square round each point */
TEST(the_shadow_of_an_icon)
{
    enum { W = LOOKGEN_CARD_W, H = LOOKGEN_CARD_H, CELL = LOOKGEN_CELL, L = 16, R = 140 };
    static uint8_t card[W * H * 4], sheet[CELL * LOOKGEN_ICONS * CELL * LOOKGEN_TABS];
    memset(sheet, 0, sizeof(sheet));
#define MASK(x, y) sheet[((size_t)(2 * CELL + (y)) * LOOKGEN_ICONS + 5) * CELL + (x)]
    for (int y = 0; y < CELL; y++)
        for (int x = 0; x < CELL; x++) /* up to every edge, with soft greys */
            MASK(x, y) = (x * 7 + y * 13) % 31 < 9 ? (uint8_t)(255 - (x * y) % 200) : 0;
    for (int i = 0; i < W * H; i++) /* flat, and darker where the console's shadow is */
        card[i * 4] = card[i * 4 + 1] = card[i * 4 + 2] = 90, card[i * 4 + 3] = 255;
    memset(card + (179 * W + 78) * 4, 60, 3);
    lookgen_icon(card, sheet, 2, 5);
    int shaded = 0;
    for (int y = -8; y < CELL + 8; y++)
        for (int x = -8; x < CELL + 8; x++) {
            const int px = (W - CELL) / 2 + x;
            if (px <= L || px >= R || (x >= 0 && y >= 0 && x < CELL && y < CELL && MASK(x, y) != 0))
                continue;
            int sum = 0;
            for (int j = -3; j <= 3; j++)
                for (int i = -3; i <= 3; i++)
                    if (x + i >= 0 && y - 2 + j >= 0 && x + i < CELL && y - 2 + j < CELL)
                        sum += (4 - abs(i)) * (4 - abs(j)) * MASK(x + i, y - 2 + j);
            ASSERT_EQ(card[((51 + y) * W + px) * 4], 90 - 90 * sum / 256 * 55 / 25500);
            shaded += sum > 0;
        }
#undef MASK
    ASSERT_TRUE(shaded > 5000);
}

/* The page X opens: the part itself first, then its details; and a shape
   set to None there leaves only the shape */
// The choices drawn before they are asked for
TEST(the_choices_drawn_ahead)
{
    ASSERT_EQ(look_aheadStep(0, 1, false, 0), 1); // the right one, the left one, the one after
    ASSERT_EQ(look_aheadStep(1, 1, false, 0), -1);
    ASSERT_EQ(look_aheadStep(2, 1, false, 0), 2);
    ASSERT_EQ(look_aheadStep(3, 1, false, 0), 0);
    ASSERT_EQ(look_aheadStep(1, -1, true, 0), -2); // colors: only the way the keys go
    // Looks: all of them, each way
    for (int count = LOOK_READY; count <= LOOK_LIST_MAX; count++)
        for (int dir = -1; dir <= 1; dir += 2) {
            LookList l = {.count = count};
            bool drawn[LOOK_LIST_MAX] = {false};
            int step, n = 0;
            for (int i = 0; (step = look_aheadStep(i, dir, false, count)) != 0; i++, n++)
                drawn[look_listStep(&l, 4, step)] = true;
            ASSERT_TRUE(n <= count);
            for (int i = 0; i < count; i++)
                ASSERT_EQ(drawn[i], i != 4);
        }
}

// What is drawn before it is asked for: the screen's own first, the rows
// above and below, then the other looks; nothing twice, and it all fits
TEST(what_is_drawn_ahead_in_order)
{
    int row, step, n;
    ASSERT_TRUE(look_aheadAt(0, 1, false, 0, true, &row, &step) && row == 0 && step == 0);
    ASSERT_TRUE(look_aheadAt(1, -1, false, 0, true, &row, &step) && row == 0 && step == -1);
    ASSERT_TRUE(look_aheadAt(2, -1, false, 0, true, &row, &step) && row == 0 && step == 1);
    ASSERT_TRUE(look_aheadAt(4, 1, false, 0, true, &row, &step) && row == 1 && step == 0);
    for (int looks = 0; looks <= LOOK_LIST_MAX; looks += LOOK_LIST_MAX)
        for (int rows = 0; rows <= 1; rows++) {
            bool seen[3][2 * LOOK_LIST_MAX + 1] = {{false}};
            for (n = 0; look_aheadAt(n, 1, false, looks, rows, &row, &step); n++) {
                ASSERT_TRUE(n < LOOK_AHEAD_MAX);
                ASSERT_TRUE(rows || row == 0);
                ASSERT_FALSE(seen[row + 1][step + LOOK_LIST_MAX]);
                seen[row + 1][step + LOOK_LIST_MAX] = true;
            }
            ASSERT_EQ(n, (looks ? looks : 4) + (rows ? 6 : 0));
        }
}

// What R, Y and the tabs lead to: after the rows, none of the others lost
TEST(what_other_keys_lead_to_is_drawn_ahead_too)
{
    for (int rows = 0; rows <= 1; rows++)
        for (int others = 0; others <= LOOK_AHEAD_OTHERS; others++) {
            int next = 0, other = 0;
            for (int n = 0; n < 40; n++) {
                int at = n;
                const int k = look_aheadOther(&at, rows, others);
                if (k >= 0) {
                    ASSERT_EQ(k, other++);
                    ASSERT_EQ(next, rows ? 10 : 4); // the screen's own and the rows are before
                }
                else
                    ASSERT_EQ(at, next++);
            }
            ASSERT_EQ(other, others);
        }
}

TEST(some_looks_on_or_back)
{
    LookList l = {.count = 11};
    ASSERT_EQ(look_listStep(&l, 10, 1), 0);
    ASSERT_EQ(look_listStep(&l, 0, -1), 10);
    ASSERT_EQ(look_listStep(&l, 9, 5), 3);
    ASSERT_EQ(look_listStep(&l, 1, -10), 2);
}

TEST(the_rows_of_a_parts_page)
{
    LookEdit e;
    memset(&e, 0, sizeof(e));
    int rows[LOOK_ROWS_MAX];
    e.value[LOOK_TOP] = LOOKGEN_FULL;
    ASSERT_EQ(look_detailRows(&e, LOOK_TOP, rows), 4);
    ASSERT_EQ(rows[0], LOOK_TOP);
    ASSERT_EQ(rows[1], LOOK_TOP_COLOUR);
    ASSERT_EQ(rows[3], LOOK_TOP_OPACITY);
    e.value[LOOK_TOP] = LOOKGEN_NONE;
    ASSERT_EQ(look_detailRows(&e, LOOK_TOP, rows), 1);
    ASSERT_EQ(rows[0], LOOK_TOP);
    ASSERT_EQ(look_detailRows(&e, LOOK_ROW, rows), 4);
    ASSERT_EQ(rows[3], LOOK_ROW_OPACITY);
}

/* What the small pictures show: the bar being changed, whole parts for the
   others, always 4 by 3 and on the screen */
TEST(the_small_pictures_show_the_part)
{
    int a[4];
    for (int part = 0; part < LOOK_VALUES; part++) {
        look_partArea(part, a);
        ASSERT_EQ(a[2] * 3, a[3] * 4);
        ASSERT_TRUE(a[0] >= 0 && a[1] >= 0 && a[0] + a[2] <= 640 && a[1] + a[3] <= 480);
    }
    const int top[] = {LOOK_TOP, LOOK_TOP_COLOUR, LOOK_TOP_OPACITY};
    const int bottom[] = {LOOK_BOTTOM, LOOK_BOTTOM_COLOUR, LOOK_BOTTOM_OPACITY};
    const int row[] = {LOOK_ROW, LOOK_ROW_COLOUR, LOOK_ROW_OPACITY};
    for (int i = 0; i < 3; i++) {
        look_partArea(top[i], a);
        ASSERT_TRUE(a[1] == 0 && a[3] < 240);
        look_partArea(bottom[i], a);
        ASSERT_EQ(a[1] + a[3], 480);
        ASSERT_TRUE(a[1] > 240);
        look_partArea(row[i], a); /* the second row, at 120 to 180 */
        ASSERT_TRUE(a[1] < 120 && a[1] + a[3] > 180 && a[3] < 240);
    }
    look_partArea(LOOK_BACKGROUND, a);
    ASSERT_EQ(a[2], 640);
    look_partArea(LOOK_DARKEN, a);
    ASSERT_EQ(a[2], 640);
    ASSERT_TRUE(look_isColour(LOOK_ROW_COLOUR) && !look_isColour(LOOK_ACCENT) && !look_isColour(LOOK_TOP_OPACITY));
}

/* More pictures than the list holds: the one in use is kept in it */
TEST(the_picture_in_use_is_in_the_list)
{
    static LookPictures p;
    char name[32], want[32] = "p57.png";
    p.count = 0;
    for (int i = 0; i < 60; i++) {
        snprintf(name, sizeof(name), "p%02d.png", i);
        look_addPicture(&p, name, want);
    }
    ASSERT_EQ(p.count, LOOK_PICTURES_MAX);
    ASSERT_STREQ(p.name[LOOK_PICTURES_MAX - 1], want);
    ASSERT_STREQ(p.name[0], "p00.png");
    p.count = 0;
    for (int i = 0; i < 60; i++) {
        snprintf(name, sizeof(name), "p%02d.png", i);
        look_addPicture(&p, name, "p03.png");
    }
    ASSERT_STREQ(p.name[3], "p03.png");
    ASSERT_STREQ(p.name[LOOK_PICTURES_MAX - 1], "p49.png");
    ASSERT_STREQ(look_linePicture("99 0 0000 0000 0000 000000 1 My dog's $(x).jpg"), "My dog's $(x).jpg");
    ASSERT_STREQ(look_linePicture("7 0 0000 0000 0000 000000 0"), "");
    ASSERT_STREQ(look_linePicture("99 0 0000"), "");
    ASSERT_STREQ(look_linePicture(""), "");
}

TEST(one_by_one_starts_on_a_tab_that_is_shown)
{
    const int all[] = {0, 1, 2, 3, 4, 5}, no_games[] = {1, 4, 5};
    ASSERT_EQ(look_firstTab(all, 6), 2);
    ASSERT_EQ(look_firstTab(no_games, 3), 1);
}

/* A line laid over a full bar left dots without color along the Wave's
 * crest: the sum went to 256, and 256 in a byte is 0 (seen on the Plus) */
TEST(laid_over_a_full_pixel_it_stays_full)
{
    for (int alpha = 1; alpha <= 255; alpha++)
        for (int cov = 0; cov <= ROUND_AA_SAMPLES; cov++) {
            uint8_t p[4] = {90, 60, 100, 255};
            const uint8_t c[4] = {170, 100, 180, (uint8_t)alpha};
            lookgen_over(p, c, cov);
            ASSERT_EQ(p[3], 255);
            ASSERT_TRUE(p[0] >= 90 && p[0] <= 170);
        }
}

// The small pictures drawn ahead: every row once, from the one shown outwards,
// the way the keys go first
TEST(side_pictures_of_every_row_nearest_first)
{
    const int down[] = {3, 4, 2, 5, 1, 6, 0}, up[] = {0, 6, 1, 5, 2, 4, 3};
    for (int k = 0; k < 7; k++) {
        ASSERT_EQ(look_sideRow(k, 7, 3, 1), down[k]);
        ASSERT_EQ(look_sideRow(k, 7, 0, -1), up[k]);
    }
    ASSERT_EQ(look_sideRow(7, 7, 3, 1), -1);
    for (int rows = 1; rows <= 12; rows++)
        for (int at = 0; at < rows; at++)
            for (int dir = -1; dir <= 1; dir += 2) {
                unsigned seen = 0;
                for (int k = 0; k < rows; k++)
                    seen |= 1u << look_sideRow(k, rows, at, dir);
                ASSERT_EQ(seen, (1u << rows) - 1);
            }
}

int main(void)
{
    RUN_TEST(a_style_alone_is_all_zeros);
    RUN_TEST(a_style_of_parts_has_its_line);
    RUN_TEST(the_lines_already_on_a_card);
    RUN_TEST(what_is_saved_is_read_back);
    RUN_TEST(a_bad_line_is_the_style);
    RUN_TEST(the_users_pictures);
    RUN_TEST(no_top_bar_is_none_with_every_style);
    RUN_TEST(steps);
    RUN_TEST(every_value_has_its_name);
    RUN_TEST(surprises_stay_in_range_and_change_something);
    RUN_TEST(shapes);
    RUN_TEST(rows_of_any_height);
    RUN_TEST(colours);
    RUN_TEST(fills);
    RUN_TEST(dark_bars_on_black);
    RUN_TEST(a_line_is_seen_on_any_page);
    RUN_TEST(the_underline_row_is_not_a_border);
    RUN_TEST(the_buttons_stand_out_on_a_bar);
    RUN_TEST(a_light_pane_does_not_become_a_white_bar);
    RUN_TEST(the_buttons_stand_out_on_a_glossy_bar);
    RUN_TEST(specs);
    RUN_TEST(ready_looks);
    RUN_TEST(my_looks);
    RUN_TEST(theme_style_keeps_the_icons);
    RUN_TEST(one_icon_at_a_time_and_the_mix_is_not_lost);
    RUN_TEST(pane_takes_the_background_it_stands_on);
    RUN_TEST(scenes);
    RUN_TEST(the_backgrounds_from_dunes_on);
    RUN_TEST(outlines_page_is_not_offered_twice);
    RUN_TEST(a_background_chosen_on_the_page_brings_its_own);
    RUN_TEST(bokeh_is_soft);
    RUN_TEST(all_the_backgrounds_with_the_arrows);
    RUN_TEST(small_backgrounds_are_lighter);
    RUN_TEST(scenes_of_small_icons);
    RUN_TEST(intensity);
    RUN_TEST(the_sheet_of_small_icons_is_as_read);
    RUN_TEST(a_picture_of_any_size);
    RUN_TEST(cards_made_here);
    RUN_TEST(an_icon_takes_the_place_of_games);
    RUN_TEST(the_shadow_of_an_icon);
    RUN_TEST(the_choices_drawn_ahead);
    RUN_TEST(what_is_drawn_ahead_in_order);
    RUN_TEST(what_other_keys_lead_to_is_drawn_ahead_too);
    RUN_TEST(some_looks_on_or_back);
    RUN_TEST(the_rows_of_a_parts_page);
    RUN_TEST(the_small_pictures_show_the_part);
    RUN_TEST(the_picture_in_use_is_in_the_list);
    RUN_TEST(one_by_one_starts_on_a_tab_that_is_shown);
    RUN_TEST(laid_over_a_full_pixel_it_stays_full);
    RUN_TEST(the_label_is_read_on_a_plain_card);
    RUN_TEST(side_pictures_of_every_row_nearest_first);
    TEST_REPORT();
    return test_failures;
}
