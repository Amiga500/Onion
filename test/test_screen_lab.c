/* Screen Lab: every pixel of its pictures is drawn, on the 640x480 panels and
 * on the Mini v4's 752x560, the scrolling has no jumps, late frames are
 * counted and the beep comes once a second, on time. The core that gives the
 * same pictures to RetroArch is run here as RetroArch does. */
#include <stdio.h>
#include <stdlib.h>

#include "../src/screenLab/core/core.c"
#include "onion_test.h"

#define UNDRAWN 0xdeadbeef

static const int panels[2][2] = {{640, 480}, {752, 560}};

static Frame new_frame(int k)
{
    Frame f = {NULL, panels[k][0], panels[k][1]};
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
                    draw_ghost(&f, p, 500, 1);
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
        for (int p = 1; p <= 4; p++) {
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
    frame_shown(&c, t += 3000000); // a standby: 180 late frames for ever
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

// A shadow on every other frame, the rest of the picture still.
TEST(shadow_every_other_frame)
{
    Frame f = new_frame(0), next = new_frame(0);
    int differ = 0, dark = 0;
    draw_ghost(&f, 3, 400, 1);
    draw_ghost(&next, 3, 400, 2);
    for (int i = 0; i < f.w * f.h; i++)
        if (f.px[i] != next.px[i]) {
            differ++;
            dark += f.px[i] == 0;
        }
    ASSERT_EQ(differ, 80 * 80 * 3 / 4); // the block covers a quarter of it
    ASSERT_EQ(dark, differ);
    free(f.px);
    free(next.px);
}

/* RetroArch's side of the core */
static bool pad[PAD_COUNT], closed;
static int messages, long_messages, geometries, bad_frames, samples_given, beeps_heard, quiet = RATE;
static uint32_t top_left;

static bool fake_env(unsigned what, void *data)
{
    if (what == ENV_SHUTDOWN)
        closed = true;
    if (what == ENV_SET_MESSAGE) {
        messages++;
        long_messages += strlen(((struct retro_message *)data)->msg) > LINE;
    }
    if (what == ENV_SET_GEOMETRY) {
        struct retro_game_geometry *g = data;
        geometries++;
        bad_frames += g->base_width > g->max_width || g->base_height > g->max_height;
    }
    return true;
}

static void fake_video(const void *px, unsigned w, unsigned h, size_t pitch)
{
    const uint32_t *p = px;
    bad_frames += (int)w != sizes[size][0] || (int)h != sizes[size][1] || pitch != w * 4;
    for (unsigned i = 0; i < w * h; i++)
        if (p[i] == UNDRAWN) {
            bad_frames++;
            break;
        }
    top_left = p[0];
    for (int i = 0; i < MAX_W * MAX_H; i++)
        pixels[i] = UNDRAWN;
}

static size_t fake_audio(const int16_t *s, size_t n)
{
    samples_given += n;
    for (size_t i = 0; i < n; i++) {
        if (s[2 * i]) {
            beeps_heard += quiet > RATE / 2;
            quiet = 0;
        }
        else
            quiet++;
    }
    return n;
}

static void fake_poll(void) {}
static int16_t fake_state(unsigned port, unsigned device, unsigned index, unsigned id)
{
    return port == 0 && device == DEVICE_JOYPAD && index == 0 && pad[id];
}

static void press(int id)
{
    pad[id] = true;
    retro_run();
    pad[id] = false;
    retro_run();
}

static void start_core(int t)
{
    char s[4];
    snprintf(s, sizeof(s), "%d", t);
    setenv("SCREENLAB_TEST", s, 1);
    retro_set_environment(fake_env);
    retro_set_video_refresh(fake_video);
    retro_set_audio_sample_batch(fake_audio);
    retro_set_input_poll(fake_poll);
    retro_set_input_state(fake_state);
    bad_frames = geometries = messages = long_messages = 0;
    closed = false;
    ASSERT_TRUE(retro_load_game(NULL));
}

TEST(core_every_test_page_and_size)
{
    for (int t = 0; t < NTESTS; t++) {
        start_core(t);
        ASSERT_EQ(test, t);
        for (int s = 0; s < NSIZES; s++) {
            for (int p = 0; p < 7; p++) {
                for (int i = 0; i < 40; i++)
                    retro_run();
                press(PAD_RIGHT);
            }
            press(PAD_X);
        }
        ASSERT_GT(messages, 28); // one for each key
        ASSERT_EQ(long_messages, 0);
        ASSERT_EQ(size, 0); // all of them, and round again
        ASSERT_TRUE(geometries >= NSIZES);
        ASSERT_EQ(bad_frames, 0);
    }
}

TEST(core_a_wrong_test_opens_the_first)
{
    start_core(99);
    ASSERT_EQ(test, 0);
    start_core(-3);
    ASSERT_EQ(test, 0);
}

TEST(core_keys)
{
    start_core(DELAY);
    retro_run();
    ASSERT_EQ(top_left, 0x1c1c1e);
    pad[PAD_A] = true;
    retro_run(); // white in the same frame the key is read in
    ASSERT_EQ(top_left, 0xffffff);
    pad[PAD_A] = false;
    retro_run();
    ASSERT_EQ(top_left, 0x1c1c1e);
    press(PAD_B);
    ASSERT_TRUE(closed);

    start_core(SCROLL); // B still down from the menu: not a new press
    pad[PAD_B] = true;
    retro_run();
    retro_run();
    pad[PAD_B] = false;
    ASSERT_FALSE(closed);
    for (int i = 0; i < 20; i++)
        press(PAD_UP);
    ASSERT_EQ(speed, 16);
    for (int i = 0; i < 20; i++)
        press(PAD_DOWN);
    ASSERT_EQ(speed, 1);
}

TEST(core_sound)
{
    start_core(SOUND);
    samples_given = beeps_heard = 0;
    for (int i = 0; i < FPS * 10; i++)
        retro_run();
    ASSERT_EQ(samples_given, RATE * 10); // as many as the frames ask for
    ASSERT_EQ(beeps_heard, 9);
    ASSERT_EQ(bad_frames, 0);
}

int main(void)
{
    RUN_TEST(every_pixel_is_drawn);
    RUN_TEST(one_pixel_yes_one_no);
    RUN_TEST(scrolling_has_no_jumps);
    RUN_TEST(late_frames);
    RUN_TEST(distance_from_the_beat);
    RUN_TEST(one_beep_each_second);
    RUN_TEST(shadow_every_other_frame);
    RUN_TEST(core_every_test_page_and_size);
    RUN_TEST(core_a_wrong_test_opens_the_first);
    RUN_TEST(core_keys);
    RUN_TEST(core_sound);
    TEST_REPORT();
    return test_failures == 0 ? 0 : 1;
}
