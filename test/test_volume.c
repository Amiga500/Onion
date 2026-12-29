/**
 * @file test_volume.c
 * @brief Unit tests for volume curve calculations in system/volume.h
 *
 * Tests the pure-math volume curve function setVolume(), which converts
 * a user-facing volume level (0–20) into a raw hardware value using a
 * logarithmic curve: raw = round(48 * log10(1 + volume)).
 *
 * The volume curve is critical because:
 * - It maps perceived volume (linear 0–20 slider) to logarithmic dB values
 * - Boundary values (0 and 20) control mute and max volume
 * - The curve must be monotonically increasing
 *
 * Build and run: make -f Makefile.unit test_volume
 */

#include "onion_test.h"
#include <math.h>

/* Production code: the volume clamp and curve from system/volume.h (the
 * ioctl part, setVolumeRaw, is not called). */
#define VOLUME_LOUD_FILE "/tmp/onion_test_volume_loud"
#include "system/volume.h"

#define volume_to_raw volume_toRaw

/* ---- Tests: volume clamping ---- */

TEST(volume_clamp_normal_range) {
    for (int v = 0; v <= 20; v++) {
        ASSERT_EQ(volume_clamp(v), v);
    }
}

TEST(volume_clamp_negative) {
    ASSERT_EQ(volume_clamp(-1), 0);
    ASSERT_EQ(volume_clamp(-100), 0);
}

TEST(volume_clamp_above_max) {
    ASSERT_EQ(volume_clamp(21), 20);
    ASSERT_EQ(volume_clamp(100), 20);
}

/* ---- Tests: volume curve at boundaries ---- */

TEST(volume_zero_is_silent) {
    ASSERT_EQ(volume_to_raw(0), 0);
}

TEST(volume_max_is_highest) {
    int raw = volume_to_raw(20);
    /* log10(21) ≈ 1.3222, 48 * 1.3222 ≈ 63.47, round → 63 */
    ASSERT_EQ(raw, 63);
}

TEST(volume_one_is_lowest_audible) {
    int raw = volume_to_raw(1);
    /* log10(2) ≈ 0.3010, 48 * 0.3010 ≈ 14.45, round → 14 */
    ASSERT_EQ(raw, 14);
}

/* ---- Tests: volume curve is monotonically increasing ---- */

TEST(volume_curve_monotonic) {
    int prev = volume_to_raw(0);
    for (int v = 1; v <= 20; v++) {
        int curr = volume_to_raw(v);
        ASSERT_GT(curr, prev);
        prev = curr;
    }
}

/* ---- Tests: specific volume curve points ---- */

TEST(volume_curve_midpoint) {
    int raw = volume_to_raw(10);
    /* log10(11) ≈ 1.0414, 48 * 1.0414 ≈ 49.99, round → 50 */
    ASSERT_EQ(raw, 50);
}

TEST(volume_curve_quarter) {
    int raw = volume_to_raw(5);
    /* log10(6) ≈ 0.7782, 48 * 0.7782 ≈ 37.35, round → 37 */
    ASSERT_EQ(raw, 37);
}

TEST(volume_curve_three_quarter) {
    int raw = volume_to_raw(15);
    /* log10(16) ≈ 1.2041, 48 * 1.2041 ≈ 57.80, round → 58 */
    ASSERT_EQ(raw, 58);
}

/* ---- Tests: all volume values produce expected raw values ---- */

TEST(volume_curve_all_values) {
    /* Verify the complete volume curve matches expected values.
     * These values define the audio experience for users. */
    int expected[] = {
        0,   /* vol  0 → silent */
        14,  /* vol  1 → round(48 * log10(2))  = 14 */
        23,  /* vol  2 → round(48 * log10(3))  = 23 */
        29,  /* vol  3 → round(48 * log10(4))  = 29 */
        34,  /* vol  4 → round(48 * log10(5))  = 34 */
        37,  /* vol  5 → round(48 * log10(6))  = 37 */
        41,  /* vol  6 → round(48 * log10(7))  = 41 */
        43,  /* vol  7 → round(48 * log10(8))  = 43 */
        46,  /* vol  8 → round(48 * log10(9))  = 46 */
        48,  /* vol  9 → round(48 * log10(10)) = 48 */
        50,  /* vol 10 → round(48 * log10(11)) = 50 */
        52,  /* vol 11 → round(48 * log10(12)) = 52 */
        53,  /* vol 12 → round(48 * log10(13)) = 53 */
        55,  /* vol 13 → round(48 * log10(14)) = 55 */
        56,  /* vol 14 → round(48 * log10(15)) = 56 */
        58,  /* vol 15 → round(48 * log10(16)) = 58 */
        59,  /* vol 16 → round(48 * log10(17)) = 59 */
        60,  /* vol 17 → round(48 * log10(18)) = 60 */
        61,  /* vol 18 → round(48 * log10(19)) = 61 */
        62,  /* vol 19 → round(48 * log10(20)) = 62 */
        63,  /* vol 20 → round(48 * log10(21)) = 63 */
    };

    for (int v = 0; v <= 20; v++) {
        int raw = volume_to_raw(v);
        if (raw != expected[v]) {
            fprintf(stderr, "    Volume %d: expected raw %d, got %d\n",
                    v, expected[v], raw);
        }
        ASSERT_EQ(raw, expected[v]);
    }
}

/* ---- Tests: negative and over-range inputs ---- */

TEST(volume_negative_treated_as_zero) {
    ASSERT_EQ(volume_to_raw(-1), 0);
    ASSERT_EQ(volume_to_raw(-100), 0);
}

TEST(volume_over_max_treated_as_max) {
    ASSERT_EQ(volume_to_raw(21), volume_to_raw(20));
    ASSERT_EQ(volume_to_raw(100), volume_to_raw(20));
}

/* ---- Tests: Mini Flip (at most -3 dB; with .volumeLoud the others' curve) ---- */

static void volume_loud(bool on)
{
    remove(VOLUME_LOUD_FILE);
    if (on)
        fclose(fopen(VOLUME_LOUD_FILE, "w"));
}

TEST(volume_flip_loud_is_the_others_curve) {
    volume_loud(true);
    int others[21];
    for (int v = 0; v <= 20; v++)
        others[v] = volume_to_raw(v);
    DEVICE_ID = MIYOO285;
    for (int v = 0; v <= 20; v++)
        ASSERT_EQ(volume_to_raw(v), others[v]);
    volume_loud(false);
    DEVICE_ID = 0;
}

TEST(volume_flip_limited_is_the_others_curve_lower) {
    volume_loud(false);
    DEVICE_ID = MIYOO285;
    ASSERT_EQ(volume_to_raw(0), 0);
    ASSERT_EQ(volume_to_raw(10), 45);
    ASSERT_EQ(volume_to_raw(20), 57);
    for (int v = 1; v <= 20; v++)
        ASSERT_GT(volume_to_raw(v), volume_to_raw(v - 1));
    DEVICE_ID = 0;
}

TEST(volume_flip_limited_never_above_minus_3_db) {
    volume_loud(false);
    DEVICE_ID = MIYOO285;
    for (int v = 0; v <= 20; v++) {
        ASSERT_TRUE(volume_to_raw(v) + MIN_RAW_VALUE <= -3);
    }
    DEVICE_ID = 0;
}

TEST(volume_mini_plus_has_no_limit) {
    volume_loud(false);
    DEVICE_ID = MIYOO354;
    ASSERT_EQ(volume_to_raw(20), 63);
    DEVICE_ID = 0;
}

/* ---- Tests: the boost (START + R2, +3 dB at every press) has a limit ---- */

static int boosted(int volume, int presses)
{
    int raw = volume_nextRaw(0, volume_to_raw(volume), 0);
    while (presses-- > 0)
        raw = volume_nextRaw(raw, 0, +3);
    return raw;
}

TEST(volume_boost_stops_at_9_db) {
    const int models[] = {MIYOO283, MIYOO354};
    for (int i = 0; i < 2; i++) {
        DEVICE_ID = models[i];
        ASSERT_EQ(boosted(20, 0), 3);
        ASSERT_EQ(boosted(20, 1), 6);
        ASSERT_EQ(boosted(20, 50), 9);
        ASSERT_EQ(boosted(5, 50), 9);
    }
    DEVICE_ID = 0;
}

TEST(volume_boost_never_above_the_top_on_flip) {
    DEVICE_ID = MIYOO285;
    ASSERT_EQ(boosted(20, 50), -3);
    ASSERT_EQ(boosted(10, 1), -12);
    ASSERT_EQ(boosted(10, 50), -3);
    volume_loud(true);
    ASSERT_EQ(boosted(20, 50), 3);
    volume_loud(false);
    DEVICE_ID = 0;
}

TEST(volume_every_step_is_below_the_limit) {
    const int models[] = {MIYOO283, MIYOO354, MIYOO285};
    for (int i = 0; i < 3; i++) {
        DEVICE_ID = models[i];
        for (int v = 0; v <= 20; v++)
            ASSERT_EQ(boosted(v, 0), volume_to_raw(v) + MIN_RAW_VALUE);
    }
    DEVICE_ID = 0;
}

TEST(volume_boost_down) {
    ASSERT_EQ(volume_nextRaw(9, 0, -3), 6);
    ASSERT_EQ(volume_nextRaw(30, 0, -3), 9); /* set by something else */
    ASSERT_EQ(volume_nextRaw(-59, 0, -3), -60);
}

/* ---- main ---- */

int main(void)
{
    printf("\n=== Volume Curve Unit Tests ===\n\n");

    /* Clamping */
    RUN_TEST(volume_clamp_normal_range);
    RUN_TEST(volume_clamp_negative);
    RUN_TEST(volume_clamp_above_max);

    /* Boundaries */
    RUN_TEST(volume_zero_is_silent);
    RUN_TEST(volume_max_is_highest);
    RUN_TEST(volume_one_is_lowest_audible);

    /* Curve shape */
    RUN_TEST(volume_curve_monotonic);
    RUN_TEST(volume_curve_midpoint);
    RUN_TEST(volume_curve_quarter);
    RUN_TEST(volume_curve_three_quarter);
    RUN_TEST(volume_curve_all_values);

    /* Edge cases */
    RUN_TEST(volume_negative_treated_as_zero);
    RUN_TEST(volume_over_max_treated_as_max);

    /* Mini Flip curve: last, as they set DEVICE_ID */
    RUN_TEST(volume_flip_loud_is_the_others_curve);
    RUN_TEST(volume_flip_limited_is_the_others_curve_lower);
    RUN_TEST(volume_flip_limited_never_above_minus_3_db);
    RUN_TEST(volume_mini_plus_has_no_limit);

    /* Boost */
    RUN_TEST(volume_boost_stops_at_9_db);
    RUN_TEST(volume_boost_never_above_the_top_on_flip);
    RUN_TEST(volume_every_step_is_below_the_limit);
    RUN_TEST(volume_boost_down);

    TEST_REPORT();
    return test_failures;
}
