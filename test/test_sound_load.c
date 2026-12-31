/**
 * @file test_sound_load.c
 * @brief Tests for src/common/theme/sound_load.h (production header)
 *
 * SDL_mixer 1.2.12 closes a sound it cannot read twice when it is asked to
 * close it: the stand-ins below do the same and count.
 *
 * Build and run: make -f Makefile.unit test_sound_load
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

typedef uint8_t Uint8;
typedef uint32_t Uint32;
typedef struct {
    int freq;
    Uint8 channels;
} SDL_AudioSpec;
typedef struct {
    int closed;
    bool readable;
    bool other;         // not a WAV (AIFF, OGG): only SDL_mixer reads it
    SDL_AudioSpec says; // its header
    int at;             // where it was read to
} SDL_RWops;
typedef struct {
    const SDL_RWops *from;
} Mix_Chunk;

static SDL_RWops files[2]; // "theme.wav" and "usual.wav"
static bool there[2];
static Mix_Chunk chunk;

static SDL_RWops *SDL_RWFromFile(const char *path, const char *mode)
{
    (void)mode;
    int i = strcmp(path, "theme.wav") == 0 ? 0 : 1;
    return there[i] ? &files[i] : NULL;
}

static int SDL_RWclose(SDL_RWops *file)
{
    file->closed++;
    return 0;
}

static int sound_data; // how many SDL_LoadWAV_RW gave and were not given back

static SDL_AudioSpec *SDL_LoadWAV_RW(SDL_RWops *file, int close, SDL_AudioSpec *spec, Uint8 **data,
                                     Uint32 *length)
{
    static Uint8 bytes[4];
    if (close)
        file->closed += file->readable ? 1 : 2;
    file->at = 100;
    if (!file->readable || file->other)
        return NULL;
    *spec = file->says;
    *data = bytes;
    *length = sizeof(bytes);
    sound_data++;
    return spec;
}

static void SDL_FreeWAV(Uint8 *data)
{
    (void)data;
    sound_data--;
}

static int SDL_RWseek(SDL_RWops *file, int offset, int whence)
{
    (void)whence;
    return file->at = offset;
}

static int converted_from; // the rate SDL_mixer was given last
static Mix_Chunk *Mix_LoadWAV_RW(SDL_RWops *file, int close)
{
    if (file->at != 0)
        return NULL;
    converted_from = file->says.freq;
    if (close)
        file->closed += file->readable ? 1 : 2;
    chunk.from = file;
    return file->readable ? &chunk : NULL;
}

#include "../src/common/theme/sound_load.h"
#include "onion_test.h"

static Mix_Chunk *load(bool theme_there, bool theme_readable, bool usual_there, bool usual_readable)
{
    files[0] = (SDL_RWops){0, theme_readable, false, {44100, 2}, 0};
    files[1] = (SDL_RWops){0, usual_readable, false, {48000, 2}, 0};
    there[0] = theme_there;
    there[1] = usual_there;
    return sound_load("theme.wav", "usual.wav");
}

TEST(theme_sound)
{
    ASSERT_TRUE(load(true, true, true, true) == &chunk && chunk.from == &files[0]);
    ASSERT_EQ(files[0].closed, 1);
    ASSERT_EQ(files[1].closed, 0);
}

TEST(not_readable_the_usual_one)
{
    ASSERT_TRUE(load(true, false, true, true) == &chunk && chunk.from == &files[1]);
    ASSERT_EQ(files[0].closed, 1);
    ASSERT_EQ(files[1].closed, 1);
}

TEST(none_in_the_theme_the_usual_one)
{
    ASSERT_TRUE(load(false, false, true, true) == &chunk && chunk.from == &files[1]);
    ASSERT_EQ(files[1].closed, 1);
}

TEST(neither_readable_no_sound)
{
    ASSERT_NULL(load(true, false, true, false));
    ASSERT_EQ(files[0].closed, 1);
    ASSERT_EQ(files[1].closed, 1);
    ASSERT_NULL(load(false, false, false, false));
}

static bool theme_played(int freq, int channels, bool other)
{
    load(true, true, true, true);
    files[0] = (SDL_RWops){0, true, other, {freq, (Uint8)channels}, 0};
    files[1].closed = 0;
    converted_from = -1;
    const Mix_Chunk *sound = sound_load("theme.wav", "usual.wav");
    return sound == &chunk && chunk.from == &files[0];
}

TEST(a_rate_sdl_cannot_convert_the_usual_one)
{
    const int damaged[] = {0, 1, 200, 999, -1};
    for (int i = 0; i < 5; i++) {
        ASSERT_FALSE(theme_played(damaged[i], 1, false));
        ASSERT_TRUE(chunk.from == &files[1]);
        ASSERT_EQ(converted_from, 48000);
        ASSERT_EQ(files[0].closed, 1);
        ASSERT_EQ(files[1].closed, 1);
    }
    ASSERT_EQ(sound_data, 0);
}

// Tried with SDL 1.2's own SDL_BuildAudioCVT: each of these passes its 10
TEST(a_rate_too_high_or_no_channels_too)
{
    const int damaged[][2] = {{7000000, 1}, {100000000, 2}, {INT32_MAX, 2},
                              {44100, 0},   {48000, 0},     {1000, 128}};
    for (int i = 0; i < 6; i++) {
        ASSERT_FALSE(theme_played(damaged[i][0], damaged[i][1], false));
        ASSERT_TRUE(chunk.from == &files[1]);
        ASSERT_EQ(files[0].closed, 1);
    }
    ASSERT_EQ(sound_data, 0);
}

TEST(usual_rates_and_other_kinds_as_before)
{
    const int good[] = {8000, 11025, 22050, 44100, 48000, 96000, 192000};
    for (int i = 0; i < 7; i++)
        ASSERT_TRUE(theme_played(good[i], 1 + i % 2, false));
    ASSERT_TRUE(theme_played(0, 0, true));
    ASSERT_EQ(files[0].closed, 1);
    ASSERT_EQ(sound_data, 0);
}

// Used for the theme's sound, read once and not again at every key
TEST(tweaks_reads_it_once)
{
    static char text[40000];
    FILE *fp = fopen("../src/common/theme/resources.h", "r");
    ASSERT_NOT_NULL(fp);
    text[fread(text, 1, sizeof(text) - 1, fp)] = '\0';
    fclose(fp);
    ASSERT_NULL(strstr(text, "Mix_LoadWAV"));
    char *once = strstr(text, "!resources._sound_change_read");
    ASSERT_NOT_NULL(once);
    ASSERT_NOT_NULL(strstr(once, "_sound_change_read = true"));
    ASSERT_NOT_NULL(strstr(once, "sound_load(sound_path"));
}

int main(void)
{
    RUN_TEST(theme_sound);
    RUN_TEST(not_readable_the_usual_one);
    RUN_TEST(none_in_the_theme_the_usual_one);
    RUN_TEST(neither_readable_no_sound);
    RUN_TEST(a_rate_sdl_cannot_convert_the_usual_one);
    RUN_TEST(a_rate_too_high_or_no_channels_too);
    RUN_TEST(usual_rates_and_other_kinds_as_before);
    RUN_TEST(tweaks_reads_it_once);
    TEST_REPORT();
    return test_failures;
}
