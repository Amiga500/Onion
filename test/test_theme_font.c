/**
 * @file test_theme_font.c
 * @brief theme_loadFont (src/common/theme/load.h): a theme font that is
 * there but cannot be opened falls back to FALLBACK_FONT.
 *
 * Includes the production header, with SDL from test/stubs. TTF_OpenFont
 * is a stub that opens only the files named "good" and the fallback.
 *
 * Build and run: make -f Makefile.unit test_theme_font
 */

#include "onion_test.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "utils/log.h"
#include "theme/load.h"

SDL_Surface *IMG_Load(const char *file) { (void)file; return NULL; }
SDL_Surface *SDL_CreateRGBSurface(Uint32 flags, int width, int height, int depth,
                                  Uint32 Rmask, Uint32 Gmask, Uint32 Bmask, Uint32 Amask)
{
    (void)flags; (void)width; (void)height; (void)depth;
    (void)Rmask; (void)Gmask; (void)Bmask; (void)Amask;
    return NULL;
}
int SDL_BlitSurface(SDL_Surface *src, SDL_Rect *srcrect, SDL_Surface *dst, SDL_Rect *dstrect)
{
    (void)src; (void)srcrect; (void)dst; (void)dstrect;
    return 0;
}
void SDL_FreeSurface(SDL_Surface *surface) { (void)surface; }

/* A font: its file name ends in "good" or it is the fallback */
static TTF_Font *const GOOD = (TTF_Font *)0x1000;
static TTF_Font *const FALLBACK = (TTF_Font *)0x2000;
static int opens;
static char last_opened[512];
static int fallback_works = 1;

TTF_Font *TTF_OpenFont(const char *file, int ptsize)
{
    (void)ptsize;
    opens++;
    snprintf(last_opened, sizeof(last_opened), "%s", file);
    if (strcmp(file, FALLBACK_FONT) == 0)
        return fallback_works ? FALLBACK : NULL;
    size_t n = strlen(file);
    return n >= 4 && strcmp(file + n - 4, "good") == 0 ? GOOD : NULL;
}

#define DIR_ "/tmp/test_theme_font/"

static void put(const char *path)
{
    FILE *fp = fopen(path, "w");
    if (fp) {
        fputs("x", fp);
        fclose(fp);
    }
}

static void reset(void)
{
    opens = 0;
    last_opened[0] = '\0';
    fallback_works = 1;
    g_scale = 1.0;
}

/* A theme font that opens is used, nothing else tried */
TEST(a_good_theme_font_is_used)
{
    reset();
    put(DIR_ "font_good");
    ASSERT_TRUE(theme_loadFont(DIR_, "font_good", 24) == GOOD);
    ASSERT_EQ(opens, 1);
}

/* There but damaged: the fallback font instead of NULL */
TEST(a_damaged_theme_font_falls_back)
{
    reset();
    put(DIR_ "font_damaged");
    ASSERT_TRUE(theme_loadFont(DIR_, "font_damaged", 24) == FALLBACK);
    ASSERT_EQ(opens, 2);
    ASSERT_STREQ(last_opened, FALLBACK_FONT);
    /* given as an absolute path too */
    reset();
    ASSERT_TRUE(theme_loadFont("/unused/", DIR_ "font_damaged", 24) == FALLBACK);
}

/* Missing: the fallback, opened once, as before */
TEST(a_missing_theme_font_opens_the_fallback_once)
{
    reset();
    ASSERT_TRUE(theme_loadFont(DIR_, "no_such_font", 24) == FALLBACK);
    ASSERT_EQ(opens, 1);
}

/* The fallback itself broken: NULL, no loop */
TEST(no_font_at_all_gives_null)
{
    reset();
    fallback_works = 0;
    ASSERT_TRUE(theme_loadFont(DIR_, "font_damaged", 24) == NULL);
    ASSERT_EQ(opens, 2);
    reset();
    fallback_works = 0;
    ASSERT_TRUE(theme_loadFont("/", FALLBACK_FONT, 24) == NULL);
    ASSERT_EQ(opens, 1);
}

int main(void)
{
    mkdir(DIR_, 0755);
    RUN_TEST(a_good_theme_font_is_used);
    RUN_TEST(a_damaged_theme_font_falls_back);
    RUN_TEST(a_missing_theme_font_opens_the_fallback_once);
    RUN_TEST(no_font_at_all_gives_null);
    unlink(DIR_ "font_good");
    unlink(DIR_ "font_damaged");
    rmdir(DIR_);
    TEST_REPORT();
    return test_failures;
}
