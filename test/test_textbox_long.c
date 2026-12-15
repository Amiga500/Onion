/**
 * @file test_textbox_long.c
 * @brief Tests for src/common/theme/render/textbox.h (production header)
 *
 * prompt and the dialogs draw their message with theme_textboxSurface,
 * which copied it into char[STR_MAX]: past 255 bytes the rest was lost.
 * Seen on the Mini Plus (4/12) with the SD card notice ("Shown once; o");
 * the Scraper's warning before "Scrape all favorites/consoles" lost its
 * last line ("If it freezes, hold POWER for 10 seconds."), the
 * ScreenScraper limits screen its last three, "Delete cover and media"
 * the end of its list of files.
 *
 * SDL and SDL_ttf are stubs here: each line drawn is recorded.
 *
 * Build and run: make -f Makefile.unit test_textbox_long
 */

#include "onion_test.h"
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "SDL/SDL.h"     /* test/stubs */
#include "SDL/SDL_ttf.h" /* test/stubs */
#include "utils/str.h"

/* ---- theme and SDL stubs (textbox.h's dependencies) ---- */
#define THEME_CONFIG_H__
#define THEME_RESOURCES_H__
#define RENDER_HEADER_H__

struct _TTF_Font {
    int size;
};
static TTF_Font fake_font = {20};

typedef enum { TITLE,
               LIST } FontType;
typedef struct {
    char path[STR_MAX];
    struct {
        char font[STR_MAX];
        int size;
    } title, list;
} FakeTheme;
static FakeTheme fake_theme = {"", {"title.ttf", 20}, {"list.ttf", 20}};
static FakeTheme *theme(void) { return &fake_theme; }
static double g_scale = 1.0;

#define SDL_SWSURFACE 0
#define TTF_STYLE_BOLD 1

/* Every line drawn, one after the other, each ending in '\n'. */
static char drawn[8192];

static TTF_Font *resource_getFont(FontType type) { (void)type; return &fake_font; }
static TTF_Font *theme_loadFont(const char *path, const char *font, int size)
{
    (void)path, (void)font, (void)size;
    return &fake_font;
}
static int TTF_Init(void) { return 0; }
static void TTF_CloseFont(TTF_Font *f) { (void)f; }
static void TTF_SetFontStyle(TTF_Font *f, int s) { (void)f, (void)s; }
static int TTF_FontLineSkip(TTF_Font *f) { (void)f; return 20; }
static int TTF_SizeUTF8(TTF_Font *f, const char *t, int *w, int *h)
{
    (void)f;
    if (w)
        *w = 8 * (int)strlen(t);
    if (h)
        *h = 20;
    return 0;
}
static const char *TTF_GetError(void) { return ""; }
static SDL_Surface *new_surface(int w, int h)
{
    SDL_Surface *s = calloc(1, sizeof(SDL_Surface));
    s->w = w;
    s->h = h;
    return s;
}
static SDL_Surface *TTF_RenderUTF8_Blended(TTF_Font *f, const char *t, SDL_Color c)
{
    (void)f, (void)c;
    strncat(drawn, t, sizeof(drawn) - strlen(drawn) - 2);
    strcat(drawn, "\n");
    return new_surface(8 * (int)strlen(t), 20);
}
static SDL_Surface *SDL_CreateRGBSurface(Uint32 fl, int w, int h, int d, Uint32 r, Uint32 g, Uint32 b, Uint32 a)
{
    (void)fl, (void)d, (void)r, (void)g, (void)b, (void)a;
    return new_surface(w, h);
}
static int SDL_FillRect(SDL_Surface *s, SDL_Rect *r, Uint32 c) { (void)s, (void)r, (void)c; return 0; }
static int SDL_BlitSurface(SDL_Surface *a, SDL_Rect *r, SDL_Surface *b, SDL_Rect *d)
{
    (void)a, (void)r, (void)b, (void)d;
    return 0;
}
static Uint32 SDL_MapRGBA(SDL_PixelFormat *f, Uint8 r, Uint8 g, Uint8 b, Uint8 a)
{
    (void)f, (void)r, (void)g, (void)b, (void)a;
    return 0;
}
void SDL_FreeSurface(SDL_Surface *s) { free(s); }
int SDL_LockSurface(SDL_Surface *s) { (void)s; return 0; }
void SDL_UnlockSurface(SDL_Surface *s) { (void)s; }
int SDL_SetAlpha(SDL_Surface *s, Uint32 f, Uint8 a) { (void)s, (void)f, (void)a; return 0; }

#include "theme/render/textbox.h"

/* 12 lines of 33 characters: 407 bytes with the breaks. */
static void long_message(char *out, size_t n)
{
    out[0] = '\0';
    for (int i = 1; i <= 12; i++) {
        char line[64];
        snprintf(line, sizeof(line), "%sline %02d of the long message ..end", i > 1 ? "\n" : "", i);
        strncat(out, line, n - strlen(out) - 1);
    }
}

TEST(a_long_message_is_drawn_to_its_last_line)
{
    char msg[1024];
    long_message(msg, sizeof(msg));
    ASSERT_TRUE(strlen(msg) > 255);
    drawn[0] = '\0';
    SDL_Surface *s = theme_textboxSurface(msg, &fake_font, (SDL_Color){0}, ALIGN_LEFT);
    ASSERT_TRUE(s != NULL);
    ASSERT_TRUE(strstr(drawn, "line 12 of the long message ..end\n") != NULL);
    // 12 lines of 24 px (1.2 x 20)
    ASSERT_EQ(s->h, 12 * 24);
    SDL_FreeSurface(s);
}

TEST(the_fitted_textbox_draws_it_whole)
{
    char msg[1024];
    long_message(msg, sizeof(msg));
    drawn[0] = '\0';
    SDL_Surface *s = theme_textboxSurfaceFit(msg, (SDL_Color){0}, ALIGN_LEFT, 600, 1000);
    ASSERT_TRUE(s != NULL);
    ASSERT_TRUE(strstr(drawn, "line 12 of the long message ..end\n") != NULL);
    SDL_FreeSurface(s);
}

TEST(the_wrapped_textbox_draws_it_whole)
{
    // a dialog (prompt --dialog): the Scraper's warning with its first line
    const char *msg = "12 consoles to scrape: this may take hours.\n"
                      "Long scraping sessions are not recommended:\n"
                      "the device works hard for a long time,\n"
                      "heats up and drains the battery.\n"
                      "For large collections, a PC is faster and safer.\n"
                      "It runs in the background once this menu closes.\n"
                      "If it freezes, hold POWER for 10 seconds.";
    ASSERT_TRUE(strlen(msg) > 255);
    drawn[0] = '\0';
    SDL_Surface *s = theme_textboxSurfaceWrap(msg, (SDL_Color){0}, ALIGN_LEFT, 452, 1000);
    ASSERT_TRUE(s != NULL);
    ASSERT_TRUE(strstr(drawn, "10 seconds.") != NULL);
    SDL_FreeSurface(s);
}

TEST(a_short_message_is_unchanged)
{
    drawn[0] = '\0';
    SDL_Surface *s = theme_textboxSurface("Done\n\nAll good", &fake_font, (SDL_Color){0}, ALIGN_CENTER);
    ASSERT_TRUE(s != NULL);
    ASSERT_STREQ(drawn, "Done\nAll good\n");
    // two lines and a paragraph gap (half a line)
    ASSERT_EQ(s->h, 2 * 24 + 10);
    SDL_FreeSurface(s);
}

int main(void)
{
    RUN_TEST(a_long_message_is_drawn_to_its_last_line);
    RUN_TEST(the_fitted_textbox_draws_it_whole);
    RUN_TEST(the_wrapped_textbox_draws_it_whole);
    RUN_TEST(a_short_message_is_unchanged);
    TEST_REPORT();
    return test_failures;
}
