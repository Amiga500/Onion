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
#include <string.h>

typedef struct {
    int closed;
    bool readable;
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

static Mix_Chunk *Mix_LoadWAV_RW(SDL_RWops *file, int close)
{
    if (close)
        file->closed += file->readable ? 1 : 2;
    chunk.from = file;
    return file->readable ? &chunk : NULL;
}

#include "../src/common/theme/sound_load.h"
#include "onion_test.h"

static Mix_Chunk *load(bool theme_there, bool theme_readable, bool usual_there, bool usual_readable)
{
    files[0] = (SDL_RWops){0, theme_readable};
    files[1] = (SDL_RWops){0, usual_readable};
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
    RUN_TEST(tweaks_reads_it_once);
    TEST_REPORT();
    return test_failures;
}
