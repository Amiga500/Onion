/**
 * @file test_kp_overlay.c
 * @brief Tests for src/kidsMode/kidsplay-src/kp_overlay_blend.h (production header)
 *
 * KidsPlay's video overlay was blended with six multiplications and three
 * divisions per pixel on every frame: with the LCD grid the audio crackled
 * and the video stuttered (Veuks, beta 9). The faster blend must give the
 * same frame to the bit. Also built for ARM with NEON and run under qemu
 * (make -f Makefile.unit unit-test-neon-arm).
 *
 * Build and run: make -f Makefile.unit test_kp_overlay
 */

#include <string.h>

#include "../src/kidsMode/kidsplay-src/kp_overlay_blend.h"
#include "onion_test.h"

#define W 640
#define H 480

/* KidsPlay's blend before the change (kidsplay_ui.inc), the reference */
static uint32_t ref_div255(uint32_t x)
{
    x += 128;
    return (x + (x >> 8)) >> 8;
}

static void ref_blend(uint8_t *pixels, int pitch, const uint32_t *overlay)
{
    int x, y;
    for (y = 0; y < H; y++) {
        uint32_t *row = (uint32_t *)(pixels + y * pitch);
        const uint32_t *over = overlay + y * W;
        for (x = 0; x < W; x++) {
            uint32_t o = over[x], a = o >> 24, inv, d;
            if (!a)
                continue;
            inv = 255 - a;
            d = row[x];
            row[x] = 0xFF000000u |
                     ref_div255(((d >> 16) & 255) * inv + ((o >> 16) & 255) * a) << 16 |
                     ref_div255(((d >> 8) & 255) * inv + ((o >> 8) & 255) * a) << 8 |
                     ref_div255((d & 255) * inv + (o & 255) * a);
        }
    }
}

static uint32_t rnd_state = 12345;
static uint32_t rnd(void)
{
    rnd_state = rnd_state * 1103515245u + 12345u;
    return (rnd_state >> 8) ^ (rnd_state << 13);
}

static uint32_t frame_a[W * H], frame_b[W * H], overlay[W * H];
static uint8_t rows[H];

/* The frame's own alpha: 255 from the decoder; any value must still end
 * as 255 where the overlay draws, as before. */
static void fill_frame(void)
{
    int i;
    for (i = 0; i < W * H; i++)
        frame_a[i] = rnd();
    memcpy(frame_b, frame_a, sizeof(frame_a));
}

static int frames_equal(void)
{
    return memcmp(frame_a, frame_b, sizeof(frame_a)) == 0;
}

TEST(random_overlay_same_frame)
{
    int i;
    fill_frame();
    for (i = 0; i < W * H; i++)
        overlay[i] = rnd();
    ref_blend((uint8_t *)frame_a, W * 4, overlay);
    kp_overlay_blend((uint8_t *)frame_b, W * 4, overlay, NULL, W, H);
    ASSERT_TRUE(frames_equal());
}

TEST(every_alpha_and_channel_extreme)
{
    int i;
    fill_frame();
    for (i = 0; i < W * H; i++) {
        uint32_t a = i & 255, c = (i >> 8) & 1 ? 0x00ffffffu : 0;
        uint32_t d = (i >> 9) & 1 ? 0xffffffffu : 0xff000000u;
        overlay[i] = a << 24 | (c ^ (rnd() & 0x00ffffffu & -(uint32_t)((i >> 10) & 1)));
        frame_a[i] = frame_b[i] = (i >> 11) & 1 ? rnd() : d;
    }
    ref_blend((uint8_t *)frame_a, W * 4, overlay);
    kp_overlay_blend((uint8_t *)frame_b, W * 4, overlay, NULL, W, H);
    ASSERT_TRUE(frames_equal());
}

/* As the two overlays shipped: the LCD grid (black, alpha 36 on 3 pixels
 * in 4) and the scanlines (alpha 56 on every other row). */
TEST(lcd_grid_and_scanlines)
{
    int x, y;
    fill_frame();
    for (y = 0; y < H; y++)
        for (x = 0; x < W; x++)
            overlay[y * W + x] = (x % 2 && y % 2) ? 0 : 36u << 24;
    kp_overlay_rows_used(overlay, W, H, rows);
    ref_blend((uint8_t *)frame_a, W * 4, overlay);
    kp_overlay_blend((uint8_t *)frame_b, W * 4, overlay, rows, W, H);
    ASSERT_TRUE(frames_equal());

    fill_frame();
    for (y = 0; y < H; y++)
        for (x = 0; x < W; x++)
            overlay[y * W + x] = y % 2 ? 56u << 24 : 0;
    kp_overlay_rows_used(overlay, W, H, rows);
    ASSERT_EQ(rows[0], 0);
    ASSERT_EQ(rows[1], 1);
    ref_blend((uint8_t *)frame_a, W * 4, overlay);
    kp_overlay_blend((uint8_t *)frame_b, W * 4, overlay, rows, W, H);
    ASSERT_TRUE(frames_equal());
}

/* A transparent row is skipped, and left exactly as it was */
TEST(transparent_rows_untouched)
{
    int x;
    fill_frame();
    memset(overlay, 0, sizeof(overlay));
    for (x = 0; x < W; x++)
        overlay[100 * W + x] = 0x80ff0000u;
    kp_overlay_rows_used(overlay, W, H, rows);
    kp_overlay_blend((uint8_t *)frame_b, W * 4, overlay, rows, W, H);
    ASSERT_TRUE(memcmp(frame_a, frame_b, 100 * W * 4) == 0);
    ASSERT_TRUE(memcmp(frame_a + 101 * W, frame_b + 101 * W, (H - 101) * W * 4) == 0);
    ASSERT_FALSE(memcmp(frame_a + 100 * W, frame_b + 100 * W, W * 4) == 0);
}

/* A texture pitch wider than the frame, as SDL may give */
TEST(wider_pitch)
{
    static uint32_t big_a[(W + 16) * H], big_b[(W + 16) * H];
    int i;
    for (i = 0; i < (W + 16) * H; i++)
        big_a[i] = big_b[i] = rnd();
    for (i = 0; i < W * H; i++)
        overlay[i] = rnd();
    ref_blend((uint8_t *)big_a, (W + 16) * 4, overlay);
    kp_overlay_blend((uint8_t *)big_b, (W + 16) * 4, overlay, NULL, W, H);
    ASSERT_TRUE(memcmp(big_a, big_b, sizeof(big_a)) == 0);
}

TEST(no_overlay_no_frame)
{
    fill_frame();
    kp_overlay_blend((uint8_t *)frame_b, W * 4, NULL, NULL, W, H);
    ASSERT_TRUE(frames_equal());
    kp_overlay_blend(NULL, W * 4, overlay, NULL, W, H); /* no crash */
}

/* One colour: read as its alpha alone, the same frame */
static uint8_t alpha_plane[W * H];

TEST(one_colour_same_frame)
{
    static const uint32_t colours[3] = {0x000000u, 0xff8c28u, 0x12abefu};
    int k, i;
    for (k = 0; k < 3; k++) {
        uint32_t rgb = 0xdeadu;
        fill_frame();
        for (i = 0; i < W * H; i++) {
            uint32_t a = rnd() & 255;
            if ((rnd() & 3) == 0)
                a = 0;
            overlay[i] = a << 24 | (a ? colours[k] : rnd() & 0x00ffffffu);
        }
        ASSERT_TRUE(kp_overlay_one_colour(overlay, W * H, &rgb));
        ASSERT_EQ(rgb, colours[k]);
        kp_overlay_alpha_plane(overlay, W * H, alpha_plane);
        kp_overlay_rows_used(overlay, W, H, rows);
        ref_blend((uint8_t *)frame_a, W * 4, overlay);
        kp_overlay_blend_alpha((uint8_t *)frame_b, W * 4, alpha_plane, rgb, rows, W, H);
        ASSERT_TRUE(frames_equal());
    }
}

TEST(two_colours_or_none_are_not_one)
{
    uint32_t rgb = 0;
    memset(overlay, 0, sizeof(overlay));
    ASSERT_FALSE(kp_overlay_one_colour(overlay, W * H, &rgb)); /* draws nothing */
    overlay[5] = 0x40000000u;
    overlay[W * H - 1] = 0x40010000u;
    ASSERT_FALSE(kp_overlay_one_colour(overlay, W * H, &rgb));
    overlay[W * H - 1] = 0x00010000u; /* transparent: its colour does not count */
    ASSERT_TRUE(kp_overlay_one_colour(overlay, W * H, &rgb));
    ASSERT_EQ(rgb, 0u);
}

TEST(one_colour_wider_pitch_and_null)
{
    static uint32_t big_a[(W + 16) * H], big_b[(W + 16) * H];
    int i;
    for (i = 0; i < (W + 16) * H; i++)
        big_a[i] = big_b[i] = rnd();
    for (i = 0; i < W * H; i++)
        overlay[i] = (rnd() & 0xff000000u);
    kp_overlay_alpha_plane(overlay, W * H, alpha_plane);
    ref_blend((uint8_t *)big_a, (W + 16) * 4, overlay);
    kp_overlay_blend_alpha((uint8_t *)big_b, (W + 16) * 4, alpha_plane, 0, NULL, W, H);
    ASSERT_TRUE(memcmp(big_a, big_b, sizeof(big_a)) == 0);
    fill_frame();
    kp_overlay_blend_alpha((uint8_t *)frame_b, W * 4, NULL, 0, NULL, W, H);
    ASSERT_TRUE(frames_equal());
}

/* The single-pass upload (kp_overlay_upload_row): the texture row the same
 * as copying then blending in place, the clean copy the frame without the
 * overlay, and the texture only written (dst never read: filled with junk
 * first, the result must not depend on it). */
static uint32_t src_frame[W * H], tex[W * H], clean[W * H], scratch[W];

static void upload_all(const uint32_t *ov, const uint8_t *alpha, uint32_t rgb,
                       const uint8_t *used, int with_clean)
{
    int y;
    for (y = 0; y < W * H; y++)
        tex[y] = rnd(); /* junk: must be overwritten, never read */
    for (y = 0; y < H; y++) {
        int draw = used ? used[y] : 1;
        kp_overlay_upload_row((uint8_t *)(tex + y * W), (const uint8_t *)(src_frame + y * W), W,
                              with_clean ? (uint8_t *)(clean + y * W) : NULL, scratch,
                              draw && ov ? ov + y * W : NULL,
                              draw && alpha ? alpha + y * W : NULL, rgb);
    }
}

TEST(upload_row_same_frame_and_clean_copy)
{
    int i;
    for (i = 0; i < W * H; i++) {
        src_frame[i] = rnd();
        overlay[i] = (rnd() & 3) ? (rnd() & 0xff000000u) | (rnd() & 0xffffffu) : 0;
    }
    kp_overlay_rows_used(overlay, W, H, rows);
    memcpy(frame_a, src_frame, sizeof(frame_a));
    ref_blend((uint8_t *)frame_a, W * 4, overlay);
    upload_all(overlay, NULL, 0, rows, 1);
    ASSERT_TRUE(memcmp(tex, frame_a, sizeof(tex)) == 0);
    ASSERT_TRUE(memcmp(clean, src_frame, sizeof(clean)) == 0);
}

TEST(upload_row_one_colour_lcd_grid)
{
    int x, y;
    uint32_t rgb = 1;
    for (y = 0; y < H; y++)
        for (x = 0; x < W; x++) {
            src_frame[y * W + x] = rnd();
            overlay[y * W + x] = (x % 2 && y % 2) ? 0 : 36u << 24;
        }
    ASSERT_TRUE(kp_overlay_one_colour(overlay, W * H, &rgb));
    kp_overlay_alpha_plane(overlay, W * H, alpha_plane);
    kp_overlay_rows_used(overlay, W, H, rows);
    memcpy(frame_a, src_frame, sizeof(frame_a));
    ref_blend((uint8_t *)frame_a, W * 4, overlay);
    upload_all(NULL, alpha_plane, rgb, rows, 1);
    ASSERT_TRUE(memcmp(tex, frame_a, sizeof(tex)) == 0);
    ASSERT_TRUE(memcmp(clean, src_frame, sizeof(clean)) == 0);
}

/* No overlay, or a row it leaves transparent: a plain copy */
TEST(upload_row_without_overlay)
{
    int i;
    for (i = 0; i < W * H; i++)
        src_frame[i] = rnd();
    upload_all(NULL, NULL, 0, NULL, 0);
    ASSERT_TRUE(memcmp(tex, src_frame, sizeof(tex)) == 0);
    kp_overlay_upload_row(NULL, (const uint8_t *)src_frame, W, NULL, NULL, NULL, NULL, 0);
    kp_overlay_upload_row((uint8_t *)tex, NULL, W, NULL, NULL, NULL, NULL, 0); /* no crash */
}

int main(void)
{
    printf("\n=== kp_overlay_blend.h Unit Tests (%s) ===\n\n",
#ifdef KP_OVERLAY_NEON
           "NEON"
#else
           "C"
#endif
    );
    RUN_TEST(random_overlay_same_frame);
    RUN_TEST(every_alpha_and_channel_extreme);
    RUN_TEST(lcd_grid_and_scanlines);
    RUN_TEST(transparent_rows_untouched);
    RUN_TEST(wider_pitch);
    RUN_TEST(no_overlay_no_frame);
    RUN_TEST(one_colour_same_frame);
    RUN_TEST(two_colours_or_none_are_not_one);
    RUN_TEST(one_colour_wider_pitch_and_null);
    RUN_TEST(upload_row_same_frame_and_clean_copy);
    RUN_TEST(upload_row_one_colour_lcd_grid);
    RUN_TEST(upload_row_without_overlay);
    TEST_REPORT();
    return test_failures;
}
