/* Screen Lab: every pixel of its pictures is drawn, on the 640x480 panels and
 * on the Mini v4's 752x560, the scrolling has no jumps, late frames are
 * counted and the beep comes once a second, on time. */
#include <stdio.h>
#include <stdlib.h>

#include "../src/screenLab/patterns.h"
#include "onion_test.h"

#define UNDRAWN 0xdeadbeef

static const int sizes[2][2] = {{640, 480}, {752, 560}};

static Frame new_frame(int k)
{
    Frame f = {NULL, sizes[k][0], sizes[k][1]};
    f.px = malloc((size_t)f.w * f.h * 4);
    return f;
}

TEST(every_pixel_is_drawn)
{
    for (int k = 0; k < 2; k++) {
        Frame f = new_frame(k);
        uint32_t *strip = malloc((size_t)scroll_strip_size(f.w, f.h) * 4);
        for (int t = COLORS; t < DELAY; t++) {
            ASSERT_GT(test_pages(t), 0);
            for (int p = 0; t != SOLID && p < test_pages(t); p++) {
                int left = 0;
                for (int i = 0; i < f.w * f.h; i++)
                    f.px[i] = UNDRAWN;
                if (t == COLORS)
                    draw_colors(&f, p);
                else if (t == SHARP)
                    draw_sharp(&f, p);
                else if (t == LIGHT)
                    draw_light(&f, p);
                else if (t == SCROLL) {
                    scroll_strip(strip, f.w, f.h, p);
                    draw_scroll(&f, strip, p, 37);
                }
                else
                    draw_ghost(&f, p, 500);
                for (int i = 0; i < f.w * f.h; i++)
                    left += f.px[i] == UNDRAWN;
                ASSERT_EQ(left, 0);
            }
        }
        free(strip);
        free(f.px);
    }
}

TEST(one_pixel_yes_one_no)
{
    for (int k = 0; k < 2; k++) {
        Frame f = new_frame(k);
        for (int p = 1; p <= 3; p++) {
            int lit = 0;
            draw_sharp(&f, p);
            for (int i = 0; i < f.w * f.h; i++)
                lit += f.px[i] != 0;
            ASSERT_EQ(lit, f.w * f.h / 2);
        }
        free(f.px);
    }
}

TEST(scrolling_has_no_jumps)
{
    for (int k = 0; k < 2; k++) {
        Frame f = new_frame(k), next = new_frame(k);
        uint32_t *strip = malloc((size_t)scroll_strip_size(f.w, f.h) * 4);
        for (int p = 0; p < 2; p++) {
            int wrong = 0;
            scroll_strip(strip, f.w, f.h, p);
            // past the end of the strip and round again
            for (int m = 0; m <= SCROLL_PERIOD; m++) {
                draw_scroll(&f, strip, p, m);
                draw_scroll(&next, strip, p, m + 1);
                for (int y = 0; y < f.h - 1; y += 7)
                    for (int x = 0; x < f.w - 1; x += 3)
                        wrong += next.px[y * f.w + x] != f.px[p ? (y + 1) * f.w + x : y * f.w + x + 1];
            }
            ASSERT_EQ(wrong, 0);
        }
        free(strip);
        free(f.px);
        free(next.px);
    }
}

TEST(late_frames)
{
    FrameClock c = {0};
    int64_t t = 1000;
    for (int i = 0; i < 600; i++)
        frame_shown(&c, t += i % 2 ? 16900 : 16500);
    ASSERT_EQ(c.late, 0);
    ASSERT_TRUE(fabsf(c.period - 16700) < 60);
    frame_shown(&c, t += 16700 * 3); // shown for three refreshes
    ASSERT_EQ(c.late, 2);
    frame_shown(&c, t += 16700);
    ASSERT_EQ(c.late, 2);
}

TEST(distance_from_the_beat)
{
    ASSERT_EQ(beat_offset(5030000, 1000000), 30000);
    ASSERT_EQ(beat_offset(4960000, 1000000), -40000);
    ASSERT_EQ(beat_offset(999000, 1000000), -1000);
    ASSERT_EQ(beat_offset(3000000, 1000000), 0);
}

// Buffers asked for up to 4 ms late, as the audio server does.
TEST(one_beep_each_second)
{
    static int16_t b[4096];
    const int64_t start = 1000000;
    srand(1);
    for (int offset = -300; offset <= 300; offset += 50)
        for (int size = 512; size <= 2048; size *= 2) {
            int left = 0, beeps = 0, late = 0;
            int64_t beat = -1, last = -1000000;
            for (double t = 0; t < 9500000; t += size * 1e6 / 48000) {
                beep_samples(b, size, 48000, (int64_t)t + rand() % 4000, start, offset * 1000LL, &left, &beat);
                for (int i = 0; i < size; i++) {
                    int64_t at = (int64_t)(t + i * 1e6 / 48000);
                    if (!b[2 * i] || at - last < 200000)
                        continue;
                    int64_t off = at - (start + offset * 1000LL + beeps * 1000000LL);
                    late += off > 5000 || off < -5000;
                    beeps++;
                    last = at;
                }
            }
            ASSERT_EQ(beeps, 9);
            ASSERT_EQ(late, 0);
        }
}

int main(void)
{
    RUN_TEST(every_pixel_is_drawn);
    RUN_TEST(one_pixel_yes_one_no);
    RUN_TEST(scrolling_has_no_jumps);
    RUN_TEST(late_frames);
    RUN_TEST(distance_from_the_beat);
    RUN_TEST(one_beep_each_second);
    TEST_REPORT();
    return test_failures == 0 ? 0 : 1;
}
