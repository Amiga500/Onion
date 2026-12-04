/**
 * @file test_pm_accent.c
 * @brief Package Manager: the waiting screen in the accent colour (Veuks)
 *
 * pm_waitingTakesAccent (src/packageManager/pm_accent.h) decides whether
 * the screen shown while the changes are applied is recoloured: only the
 * theme's own picture, while the theme follows the accent. apply.h must
 * use it and recolour the picture before it is shown.
 *
 * Build and run: make -f Makefile.unit test_pm_accent
 */
#include "onion_test.h"
#include <stdlib.h>

#include "../src/packageManager/pm_accent.h"

TEST(the_theme_picture_takes_the_accent)
{
    ASSERT_TRUE(pm_waitingTakesAccent(true, true));
}

TEST(another_theme_keeps_its_picture)
{
    ASSERT_FALSE(pm_waitingTakesAccent(true, false));
}

TEST(the_installer_copy_stays)
{
    ASSERT_FALSE(pm_waitingTakesAccent(false, true));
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

/* apply.h: the theme's copy noted, then the decision, the recolour, and
 * only then the picture shown */
TEST(apply_recolours_before_showing)
{
    char *src = read_all("../src/packageManager/apply.h");
    ASSERT_TRUE(src != NULL);
    char *load = strstr(src, "IMG_Load(\"/mnt/SDCARD/App/PackageManager/res/waitingBG.png\")");
    char *noted = strstr(src, "bool from_theme = surfaceBackground != NULL;");
    char *decide = strstr(src, "pm_waitingTakesAccent(from_theme, accent_themeActive_now())");
    char *recolour = strstr(src, "accent_recolourSurface(surfaceBackground)");
    char *blit = strstr(src, "SDL_BlitSurface(surfaceBackground, NULL, screen");
    ASSERT_TRUE(load && noted && decide && recolour && blit);
    ASSERT_TRUE(load < noted);
    ASSERT_TRUE(noted < decide);
    ASSERT_TRUE(decide < recolour);
    ASSERT_TRUE(recolour < blit);
    free(src);
}

int main(void)
{
    RUN_TEST(the_theme_picture_takes_the_accent);
    RUN_TEST(another_theme_keeps_its_picture);
    RUN_TEST(the_installer_copy_stays);
    RUN_TEST(apply_recolours_before_showing);
    TEST_REPORT();
    return test_failures;
}
