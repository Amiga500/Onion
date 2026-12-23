/**
 * @file test_round_aa.c
 * @brief Smooth edges of the new look's rounded shapes
 *
 * Runs roundAA_coverage from theme/render/round_aa.h, used by
 * ui_fillRoundRect to blend the corners' edge pixels instead of cutting
 * them to whole pixels (Rob: the toggles in Tweaks looked pixelated).
 *
 * Build and run: make -f Makefile.unit test_round_aa
 */
#include "onion_test.h"

#include "theme/render/round_aa.h"

// The switch's track: 52 x 28, radius 14 (unified.h, ui_drawSwitch).
#define W 52
#define H 28
#define R 14

TEST(the_middle_and_the_straight_edges_are_whole)
{
    ASSERT_EQ(roundAA_coverage(W, H, R, W / 2, H / 2), ROUND_AA_SAMPLES);
    ASSERT_EQ(roundAA_coverage(W, H, R, W / 2, 0), ROUND_AA_SAMPLES);
    ASSERT_EQ(roundAA_coverage(W, H, R, W / 2, H - 1), ROUND_AA_SAMPLES);
    ASSERT_EQ(roundAA_coverage(100, 60, 10, 0, 30), ROUND_AA_SAMPLES);
}

TEST(the_outer_corner_pixel_is_empty)
{
    ASSERT_EQ(roundAA_coverage(W, H, R, 0, 0), 0);
    ASSERT_EQ(roundAA_coverage(W, H, R, W - 1, 0), 0);
    ASSERT_EQ(roundAA_coverage(W, H, R, 0, H - 1), 0);
    ASSERT_EQ(roundAA_coverage(W, H, R, W - 1, H - 1), 0);
}

TEST(the_curve_has_partly_covered_pixels)
{
    // what makes the edge smooth: pixels between empty and whole
    int partial = 0;
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            int c = roundAA_coverage(W, H, R, x, y);
            ASSERT_TRUE(c >= 0 && c <= ROUND_AA_SAMPLES);
            if (c > 0 && c < ROUND_AA_SAMPLES)
                partial++;
        }
    ASSERT_TRUE(partial >= 4 * R);
}

TEST(the_four_corners_are_alike)
{
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            int c = roundAA_coverage(W, H, R, x, y);
            ASSERT_EQ(roundAA_coverage(W, H, R, W - 1 - x, y), c);
            ASSERT_EQ(roundAA_coverage(W, H, R, x, H - 1 - y), c);
        }
}

TEST(the_area_is_a_rounded_rectangles)
{
    // w*h less (4 - pi) r^2, within 1%
    long sum = 0;
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++)
            sum += roundAA_coverage(W, H, R, x, y);
    double area = (double)sum / ROUND_AA_SAMPLES;
    double want = W * H - (4 - 3.14159265) * R * R;
    ASSERT_TRUE(area > want * 0.99 && area < want * 1.01);
}

TEST(no_radius_or_outside)
{
    ASSERT_EQ(roundAA_coverage(10, 10, 0, 0, 0), ROUND_AA_SAMPLES);
    ASSERT_EQ(roundAA_coverage(W, H, R, -1, 5), 0);
    ASSERT_EQ(roundAA_coverage(W, H, R, W, 5), 0);
    ASSERT_EQ(roundAA_coverage(W, H, R, 5, H), 0);
}

/* A picture put on a screen with its corners rounded: the screen is 0x11
 * everywhere, the picture 0xEE. */
TEST(a_rounded_picture_keeps_what_is_under_its_corners)
{
    enum { SW = 40, SH = 30, PW = 20, PH = 16, PR = 6, X0 = 5, Y0 = 4 };
    uint32_t screen[SW * SH], saved[4 * PR * PR];
    for (int i = 0; i < SW * SH; i++)
        screen[i] = 0x11111111u;
    uint32_t *at = &screen[Y0 * SW + X0];
    roundAA_saveCorners(at, SW, PW, PH, PR, saved);
    for (int y = 0; y < PH; y++) /* the blit */
        for (int x = 0; x < PW; x++)
            at[y * SW + x] = 0xEEEEEEEEu;
    roundAA_putCornersBack(at, SW, PW, PH, PR, saved);

    /* the four outer corner pixels: the screen again */
    ASSERT_EQ(at[0], 0x11111111u);
    ASSERT_EQ(at[PW - 1], 0x11111111u);
    ASSERT_EQ(at[(PH - 1) * SW], 0x11111111u);
    ASSERT_EQ(at[(PH - 1) * SW + PW - 1], 0x11111111u);
    /* the middle and the straight edges: the picture */
    ASSERT_EQ(at[(PH / 2) * SW + PW / 2], 0xEEEEEEEEu);
    ASSERT_EQ(at[PW / 2], 0xEEEEEEEEu);
    ASSERT_EQ(at[(PH / 2) * SW], 0xEEEEEEEEu);
    /* on the curve, in between */
    int between = 0;
    for (int y = 0; y < PR; y++)
        for (int x = 0; x < PR; x++) {
            uint32_t p = at[y * SW + x];
            if (p != 0x11111111u && p != 0xEEEEEEEEu)
                between++;
        }
    ASSERT_TRUE(between > 0);
    /* nothing outside the picture changed */
    ASSERT_EQ(screen[(Y0 - 1) * SW + X0], 0x11111111u);
    ASSERT_EQ(screen[Y0 * SW + X0 - 1], 0x11111111u);
    ASSERT_EQ(screen[(Y0 + PH) * SW + X0 + PW], 0x11111111u);
}

TEST(mixing_is_each_byte_on_its_own)
{
    ASSERT_EQ(roundAA_mix(0xFF000000u, 0x00FF0000u, 0), 0x00FF0000u);
    ASSERT_EQ(roundAA_mix(0xFF000000u, 0x00FF0000u, ROUND_AA_SAMPLES), 0xFF000000u);
    ASSERT_EQ(roundAA_mix(0x00000080u, 0x00000000u, ROUND_AA_SAMPLES / 2), 0x00000040u);
}

/* The see-through panel: black at 25 % over a white screen, rounded. */
TEST(the_panel_is_see_through_and_rounded)
{
    enum { SW = 40, SH = 30, PW = 30, PH = 20 };
    uint32_t screen[SW * SH];
    for (int i = 0; i < SW * SH; i++)
        screen[i] = 0xFFFFFFFFu;
    roundAA_fillPanel(screen, SW, PW, PH, ROUND_PANEL_RADIUS, 0xFF000000u, ROUND_PANEL_ALPHA, 0, 0,
                      PW, PH);
    uint32_t mid = screen[(PH / 2) * SW + PW / 2];
    int grey = mid & 0xff;
    ASSERT_TRUE(grey > 181 && grey < 201); /* 255 * 75 %: the screen shows through */
    ASSERT_EQ(mid >> 24, 0xFFu);           /* alpha stays */
    ASSERT_EQ(screen[0], 0xFFFFFFFFu);     /* the corner: untouched */
    ASSERT_EQ(screen[PW], 0xFFFFFFFFu);    /* beside the panel: untouched */
    ASSERT_EQ(screen[PH * SW], 0xFFFFFFFFu);
}

/* Only the part on screen is touched */
TEST(the_panel_is_cut_at_the_screen)
{
    enum { SW = 10, SH = 10 };
    uint32_t screen[SW * SH + 1];
    for (int i = 0; i <= SW * SH; i++)
        screen[i] = 0xFFFFFFFFu;
    /* a 20 x 20 panel at (0, 0) on a 10 x 10 screen */
    roundAA_fillPanel(screen, SW, 20, 20, 4, 0xFF000000u, 255, 0, 0, SW, SH);
    ASSERT_EQ(screen[SW * SH], 0xFFFFFFFFu); /* past the screen: untouched */
    ASSERT_EQ(screen[9 * SW + 9], 0xFF000000u);
}

/* A window made apart (keymon's message): the panel and the text on a
 * clear surface, then laid over the screen. */
TEST(a_window_made_apart_is_laid_over_the_screen)
{
    enum { WW = 30, WH = 20 };
    uint32_t win[WW * WH];
    for (int i = 0; i < WW * WH; i++)
        win[i] = 0;
    roundAA_fillPanel(win, WW, WW, WH, 6, 0xFF000000u, ROUND_PANEL_ALPHA, 0, 0, WW, WH);
    win[10 * WW + 15] = roundAA_textPixel(win[10 * WW + 15], 0xFFFFFF, 255); /* a text pixel */
    win[10 * WW + 16] = roundAA_textPixel(win[10 * WW + 16], 0xFFFFFF, 128); /* its edge */

    uint32_t bg = 0xFFC8C8C8u; /* light grey game */
    ASSERT_EQ(roundAA_over(win[0], bg), bg);                   /* the corner: the game */
    ASSERT_EQ(roundAA_over(win[10 * WW + 15], bg), 0xFFFFFFFFu); /* the text: white */
    uint32_t panel = roundAA_over(win[5 * WW + 5], bg);
    int g = panel & 0xff;
    ASSERT_TRUE(g > 140 && g < 160);                           /* 200 * 75 % */
    uint32_t edge = roundAA_over(win[10 * WW + 16], bg);
    int e = edge & 0xff;
    ASSERT_TRUE(e > g && e < 255);                             /* in between */
    ASSERT_EQ(roundAA_over(0xFF123456u, bg), 0xFF123456u);     /* opaque: as it is */
}

/* A rounded frame: on the edges, not inside, not in the outer corner */
TEST(a_rounded_frame_is_only_on_the_edges)
{
    enum { FW = 30, FH = 20 };
    uint32_t px[FW * FH];
    for (int i = 0; i < FW * FH; i++)
        px[i] = 0;
    roundAA_strokeFrame(px, FW, FW, FH, 8, 2, 0xFFFFFFFFu, 0, 0, FW, FH);
    ASSERT_EQ(px[0], 0u);                        /* the outer corner */
    ASSERT_EQ(px[FH / 2 * FW], 0xFFFFFFFFu);     /* the left edge */
    ASSERT_EQ(px[FH / 2 * FW + 1], 0xFFFFFFFFu); /* 2 wide */
    ASSERT_EQ(px[FH / 2 * FW + 2], 0u);          /* inside */
    ASSERT_EQ(px[FW / 2], 0xFFFFFFFFu);          /* the top edge */
    ASSERT_EQ(px[FH / 2 * FW + FW / 2], 0u);     /* the middle */
    int curve = 0;
    for (int y = 0; y < 8; y++)
        for (int x = 0; x < 8; x++)
            if (px[y * FW + x] != 0)
                curve++;
    ASSERT_TRUE(curve > 4 && curve < 40);        /* drawn on the curve, not the square */
}

/* The window's own pixels on a row: the clear corners left out */
TEST(a_rows_own_pixels)
{
    uint32_t row[8] = {0, 0, 0x40000000u, 0xFF000000u, 0xFF000000u, 0x80000000u, 0, 0};
    int x0, x1;
    roundAA_rowSpan(row, 8, &x0, &x1);
    ASSERT_EQ(x0, 2);
    ASSERT_EQ(x1, 6);
    uint32_t clear[4] = {0, 0, 0, 0};
    roundAA_rowSpan(clear, 4, &x0, &x1);
    ASSERT_EQ(x1 - x0, 0);
    uint32_t full[3] = {0xFF000000u, 0xFF000000u, 0xFF000000u};
    roundAA_rowSpan(full, 3, &x0, &x1);
    ASSERT_EQ(x0, 0);
    ASSERT_EQ(x1, 3);
}

/* The panel is the same pixel for pixel as working out every pixel's
 * coverage (only the corners' squares are, for speed) */
TEST(the_panel_matches_the_coverage_everywhere)
{
    enum { PW = 37, PH = 23, PR = 9, PA = 115 };
    uint32_t got[PW * PH], want[PW * PH];
    for (int i = 0; i < PW * PH; i++)
        got[i] = want[i] = 0xFF808080u + (uint32_t)(i * 7919u) % 0x7Fu;
    roundAA_fillPanel(got, PW, PW, PH, PR, 0xFF000000u, PA, 0, 0, PW, PH);
    for (int y = 0; y < PH; y++)
        for (int x = 0; x < PW; x++) {
            int cov = roundAA_coverage(PW, PH, PR, x, y);
            if (cov)
                want[y * PW + x] = roundAA_mix256(0xFF000000u, want[y * PW + x],
                                                  cov * PA * 256 / (ROUND_AA_SAMPLES * 255));
        }
    int diff = 0;
    for (int i = 0; i < PW * PH; i++)
        diff += got[i] != want[i];
    ASSERT_EQ(diff, 0);
}

/* A panel and a frame starting off the left and top of the screen (the
 * pop menu's panel at x -16): pix is the box's first pixel on screen */
TEST(a_box_off_the_left_and_top)
{
    enum { SW = 10, SH = 10, G = 16 };
    uint32_t buf[G + SW * SH + G];
    for (int i = 0; i < G + SW * SH + G; i++)
        buf[i] = 0xFFFFFFFFu;
    uint32_t *screen = buf + G;
    /* a 20 x 20 box at (-5, -5): its pixels (5, 5) to (15, 15) are on screen */
    roundAA_fillPanel(screen, SW, 20, 20, 4, 0xFF000000u, 255, 5, 5, 15, 15);
    ASSERT_EQ(screen[0], 0xFF000000u);
    ASSERT_EQ(screen[SW * SH - 1], 0xFF000000u);
    roundAA_strokeFrame(screen, SW, 20, 20, 4, 2, 0xFF00FF00u, 5, 5, 15, 15);
    ASSERT_EQ(screen[5 * SW + 5], 0xFF000000u); /* the box's (10, 10): inside, no frame */
    for (int i = 0; i < G; i++) {
        ASSERT_EQ(buf[i], 0xFFFFFFFFu);          /* nothing before the screen */
        ASSERT_EQ(buf[G + SW * SH + i], 0xFFFFFFFFu); /* nor after it */
    }
    /* the frame's edges (box x and y 0-1 and 18-19) are all off screen */
    int green = 0;
    for (int i = 0; i < SW * SH; i++)
        green += screen[i] == 0xFF00FF00u;
    ASSERT_EQ(green, 0);
}

int main(void)
{
    RUN_TEST(the_middle_and_the_straight_edges_are_whole);
    RUN_TEST(the_outer_corner_pixel_is_empty);
    RUN_TEST(the_curve_has_partly_covered_pixels);
    RUN_TEST(the_four_corners_are_alike);
    RUN_TEST(the_area_is_a_rounded_rectangles);
    RUN_TEST(no_radius_or_outside);
    RUN_TEST(a_rounded_picture_keeps_what_is_under_its_corners);
    RUN_TEST(mixing_is_each_byte_on_its_own);
    RUN_TEST(the_panel_is_see_through_and_rounded);
    RUN_TEST(the_panel_is_cut_at_the_screen);
    RUN_TEST(a_window_made_apart_is_laid_over_the_screen);
    RUN_TEST(a_rounded_frame_is_only_on_the_edges);
    RUN_TEST(a_rows_own_pixels);
    RUN_TEST(the_panel_matches_the_coverage_everywhere);
    RUN_TEST(a_box_off_the_left_and_top);
    TEST_REPORT();
    return test_failures;
}
