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

int main(void)
{
    RUN_TEST(the_middle_and_the_straight_edges_are_whole);
    RUN_TEST(the_outer_corner_pixel_is_empty);
    RUN_TEST(the_curve_has_partly_covered_pixels);
    RUN_TEST(the_four_corners_are_alike);
    RUN_TEST(the_area_is_a_rounded_rectangles);
    RUN_TEST(no_radius_or_outside);
    TEST_REPORT();
    return test_failures;
}
