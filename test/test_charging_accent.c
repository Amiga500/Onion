/**
 * @file test_charging_accent.c
 * @brief The charging animation in the accent colour (Veuks, 4.6.0-b2)
 *
 * charging_framesTakeAccent (src/chargingState/charging_accent.h) decides
 * whether chargingState recolours its frames: only Silky RedOnion's own
 * frames, while the theme follows the accent and a colour other than red
 * is chosen. chargingState.c must use it and recolour each frame before
 * it is shown.
 *
 * Build and run: make -f Makefile.unit test_charging_accent
 */
#include "onion_test.h"
#include <stdlib.h>

#include "../src/chargingState/charging_accent.h"

#define SILKY "/mnt/SDCARD/Themes/Silky RedOnion/"
#define SILKY_FRAMES SILKY "skin/extra"
#define OVERRIDES_FRAMES "/mnt/SDCARD/Saves/CurrentProfile/theme/skin/extra"

TEST(silky_frames_take_a_chosen_colour)
{
    ASSERT_TRUE(charging_framesTakeAccent(SILKY_FRAMES, SILKY, true, true));
}

TEST(red_leaves_them_alone)
{
    ASSERT_FALSE(charging_framesTakeAccent(SILKY_FRAMES, SILKY, true, false));
}

TEST(another_theme_keeps_its_frames)
{
    ASSERT_FALSE(charging_framesTakeAccent(SILKY_FRAMES, SILKY, false, true));
}

TEST(default_and_override_frames_stay)
{
    ASSERT_FALSE(charging_framesTakeAccent("res", SILKY, true, true));
    ASSERT_FALSE(charging_framesTakeAccent(OVERRIDES_FRAMES, SILKY, true, true));
    ASSERT_FALSE(charging_framesTakeAccent(SILKY_FRAMES, "", true, true));
    ASSERT_FALSE(charging_framesTakeAccent(NULL, SILKY, true, true));
}

static char *read_all(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (f == NULL)
        return NULL;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    char *s = malloc(n + 1);
    size_t got = fread(s, 1, n, f);
    s[got] = '\0';
    fclose(f);
    return s;
}

/* chargingState decides once and recolours a frame before blitting it */
TEST(charging_state_recolours_before_showing)
{
    char *src = read_all("../src/chargingState/chargingState.c");
    ASSERT_TRUE(src != NULL);
    char *decide = strstr(src, "charging_framesTakeAccent(image_dir, settings.theme");
    char *recolour = strstr(src, "accent_recolourSurface(frame)");
    char *blit = strstr(src, "SDL_BlitSurface(frame, NULL, screen");
    ASSERT_TRUE(decide != NULL);
    ASSERT_TRUE(recolour != NULL);
    ASSERT_TRUE(blit != NULL);
    ASSERT_TRUE(decide < recolour);
    ASSERT_TRUE(recolour < blit);
    free(src);
}

int main(void)
{
    RUN_TEST(silky_frames_take_a_chosen_colour);
    RUN_TEST(red_leaves_them_alone);
    RUN_TEST(another_theme_keeps_its_frames);
    RUN_TEST(default_and_override_frames_stay);
    RUN_TEST(charging_state_recolours_before_showing);
    TEST_REPORT();
    return test_failures;
}
