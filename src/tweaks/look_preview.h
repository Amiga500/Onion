#ifndef TWEAKS_LOOK_PREVIEW_H__
#define TWEAKS_LOOK_PREVIEW_H__

// The home screen the Look editor shows (look_editor.h), with a colour and
// a style before they are applied. Drawn from the same pictures the colour
// and the style copy into the theme (script/accent_color.sh), laid out as
// Open MainUI's home (menu_view.c: four cards of 155 px from x 10, the
// labels at y 260). Silky RedOnion only, as the two options.

#include <stdbool.h>
#include <stdio.h>
#include <string.h>

// res/accent/<colour>/<style>/: Theme style 1..6 (0 is Classic, the
// colour's or the theme's own pictures)
static const char *const LOOK_STYLE_DIRS[7] = {NULL, "tinted", "focus", "minimal", "dark", "gradient", "soft"};

#define LOOK_PATH_MAX 512

// Where a picture of the theme (rel, e.g. "skin/background.png") comes
// from with this colour and style, the first that exists of: the style's
// for the colour, the colour's, the theme's (as accent_color.sh copies
// them). Returns how many were written to out.
static inline int look_previewCandidates(char out[3][LOOK_PATH_MAX], const char *theme_path,
                                         const char *accent_res, const char *colour, int style,
                                         const char *rel)
{
    int n = 0;
    if (style >= 1 && style <= 6)
        snprintf(out[n++], LOOK_PATH_MAX, "%s/%s/%s/%s", accent_res, colour, LOOK_STYLE_DIRS[style], rel);
    if (strcmp(colour, "red") != 0)
        snprintf(out[n++], LOOK_PATH_MAX, "%s/%s/%s", accent_res, colour, rel);
    snprintf(out[n++], LOOK_PATH_MAX, "%s/%s", theme_path, rel);
    return n;
}

#ifndef LOOK_PREVIEW_PURE

#include <SDL/SDL.h>
#include <SDL/SDL_image.h>
#include <SDL/SDL_rotozoom.h>
#include <SDL/SDL_ttf.h>

#include "./look_parts.h"
#include "theme/look_gen.h"

// The Custom accent's pictures: those accent_color.sh made, when they are
// of the colour in use; else (another look's colour, in the Look editor)
// the few drawn here, made in /tmp for the style asked, once a colour.
#define LOOK_CUSTOM_TMP "/tmp/look_custom"
static const char *look_customBase(const char *theme_path, int style, char *name, size_t size)
{
    const uint32_t rgb = accent_customColour()->rgb;
    if (!accentCustom_needsMaking(ACCENT_CUSTOM_MADE, rgb)) {
        snprintf(name, size, "accent-custom");
        return "/mnt/SDCARD/.tmp_update/config";
    }
    snprintf(name, size, "%06X", (unsigned int)rgb);
    const char *dir = style >= 1 && style <= 6 ? LOOK_STYLE_DIRS[style] : "classic";
    char mark[96], cmd[1200];
    snprintf(mark, sizeof(mark), LOOK_CUSTOM_TMP "/%s/.%s", name, dir);
    if (!exists(mark)) {
        snprintf(cmd, sizeof(cmd),
                 "cd /mnt/SDCARD/.tmp_update; d=" LOOK_CUSTOM_TMP "; [ -d $d/%s ] || rm -rf $d; mkdir -p $d/%s; "
                 "grep -E ' (%s/)?skin/(background|bg-title|tips-bar-bg|bg-list-s|miyoo-topbar|ic-(recent|favorite|game|retroarch|app|setting)-[nf])[.]png( |$)' "
                 "res/accent/editor/recipe.txt > $d/recipe; "
                 "bin/accentgen %s $d/recipe '%s' res/accent/red res/accent/editor $d/%s > /dev/null 2>&1; : > %s",
                 name, name, dir, name, theme_path, name, mark);
        system(cmd);
    }
    return LOOK_CUSTOM_TMP;
}

static SDL_Surface *look_load(const char *theme_path, const char *colour, int style, const char *rel)
{
    char paths[3][LOOK_PATH_MAX];
    char custom[32];
    const char *res = ACCENT_RES;
    if (strcmp(colour, "custom") == 0) {
        res = look_customBase(theme_path, style, custom, sizeof(custom));
        colour = custom;
    }
    int n = look_previewCandidates(paths, theme_path, res, colour, style, rel);
    for (int i = 0; i < n; i++)
        if (exists(paths[i])) {
            // At the pictures' own size: theme_loadImageFile scales them
            // to the screen (g_scale), and the home screen is laid out
            // here at 640x480, then scaled once (Mini v4, review)
            SDL_Surface *image = IMG_Load(paths[i]);
            if (image != NULL && image->format->BitsPerPixel != 32) {
                SDL_Surface *c = SDL_CreateRGBSurface(SDL_SWSURFACE, image->w, image->h, 32, 0x000000ff,
                                                      0x0000ff00, 0x00ff0000, 0xff000000);
                if (c != NULL)
                    SDL_BlitSurface(image, NULL, c, NULL);
                SDL_FreeSurface(image);
                image = c;
            }
            return image;
        }
    return NULL;
}

static void look_put(SDL_Surface *dst, SDL_Surface *s, int x, int y)
{
    if (s == NULL)
        return;
    SDL_Rect at = {x, y, 0, 0};
    SDL_BlitSurface(s, NULL, dst, &at);
    SDL_FreeSurface(s);
}

// The colour of a palette index and the theme's folder
static bool look_sources(int palette_index, SDL_Color *accent, char *colour, char *theme_path, size_t size)
{
    if (!accent_paletteColour(palette_index, accent, colour))
        return false;
    const char *path = theme()->path;
    size_t len = strlen(path);
    while (len > 0 && path[len - 1] == '/')
        len--;
    snprintf(theme_path, size, "%.*s", (int)len, path);
    return true;
}

// A bar or a row made as accentgen --look makes it, from the picture it
// replaces (freed): look_gen.h
static SDL_Surface *look_makeShape(SDL_Surface *src, LookgenShape shape, LookgenColour colour, SDL_Color accent)
{
    if (src == NULL || src->w <= 1 || src->h <= 1)
        return src;
    SDL_Surface *made = SDL_CreateRGBSurface(SDL_SWSURFACE, src->w, src->h, 32, 0x000000ff, 0x0000ff00,
                                             0x00ff0000, 0xff000000);
    if (made == NULL)
        return src;
    uint8_t mid[4], rgba[4];
    const uint8_t *at = (const uint8_t *)src->pixels + src->h / 2 * src->pitch + src->w / 2 * 4;
    SDL_GetRGBA(*(const Uint32 *)at, src->format, &mid[0], &mid[1], &mid[2], &mid[3]);
    lookgen_colour(shape, colour, (uint32_t)accent.r << 16 | accent.g << 8 | accent.b, mid, rgba);
    lookgen_draw((uint8_t *)made->pixels, made->w, made->h, shape, rgba);
    SDL_FreeSurface(src);
    return made;
}

// A 640x480 surface for a screen drawn as Open MainUI lays it out, with the
// background and the bars of the look
static SDL_Surface *look_makeScreen(SDL_PixelFormat *f, const LookEdit *e, const char *theme_path,
                                    const char *colour, SDL_Color accent)
{
    SDL_Surface *full = SDL_CreateRGBSurface(SDL_SWSURFACE, 640, 480, 32, f->Rmask, f->Gmask, f->Bmask, 0);
    if (full == NULL)
        return NULL;
    int style = e->value[LOOK_BACKGROUND];
    LookgenColour bars = e->value[LOOK_COLOUR];
    SDL_FillRect(full, NULL, SDL_MapRGB(full->format, 0, 0, 0));
    look_put(full, look_load(theme_path, colour, style, "skin/background.png"), 0, 0);
    static const LookgenShape tops[4] = {LOOKGEN_NONE, LOOKGEN_LINE, LOOKGEN_FULL, LOOKGEN_ROUNDED};
    static const LookgenShape bottoms[3] = {LOOKGEN_FULL, LOOKGEN_ROUNDED, LOOKGEN_PILL};
    if (e->value[LOOK_TOP] == 0)
        look_put(full, look_load(theme_path, colour, style, "skin/bg-title.png"), 0, 0);
    else
        look_put(full, look_makeShape(look_load(theme_path, colour, style, "skin/tips-bar-bg.png"), tops[e->value[LOOK_TOP]], bars, accent), 0, 0);
    SDL_Surface *tips = look_load(theme_path, colour, style, "skin/tips-bar-bg.png");
    if (!look_bottomIsOwn(e))
        tips = look_makeShape(tips, bottoms[e->value[LOOK_BOTTOM]], bars, accent);
    look_put(full, tips, 0, 420);
    return full;
}

// A tab's card with one of the other icons, from Games' card (freed) as
// accentgen --icons makes it: look_gen.h. The card itself, should the icons'
// picture be missing.
static SDL_Surface *look_makeIcon(SDL_Surface *games, int tab, int icon)
{
    static uint8_t *sheet = NULL;
    enum { SW = LOOKGEN_CELL * LOOKGEN_ICONS,
           SH = LOOKGEN_CELL * LOOKGEN_TABS };
    if (sheet == NULL) {
        SDL_Surface *s = IMG_Load(ACCENT_RES "/home-icons.png");
        if (s != NULL && s->w == SW && s->h == SH && s->format->BitsPerPixel == 8 && (sheet = malloc(SW * SH)) != NULL)
            for (int y = 0; y < SH; y++)
                for (int x = 0; x < SW; x++) {
                    uint8_t r, g, b;
                    SDL_GetRGB(((uint8_t *)s->pixels)[y * s->pitch + x], s->format, &r, &g, &b);
                    sheet[y * SW + x] = g;
                }
        if (s != NULL)
            SDL_FreeSurface(s);
    }
    if (sheet == NULL || games == NULL || games->w != LOOKGEN_CARD_W || games->h != LOOKGEN_CARD_H)
        return games;
    SDL_Surface *made = SDL_CreateRGBSurface(SDL_SWSURFACE, games->w, games->h, 32, 0x000000ff, 0x0000ff00,
                                             0x00ff0000, 0xff000000);
    if (made == NULL)
        return games;
    for (int y = 0; y < made->h; y++)
        for (int x = 0; x < made->w; x++) {
            const Uint32 px = *(const Uint32 *)((const uint8_t *)games->pixels + y * games->pitch + x * 4);
            uint8_t *to = (uint8_t *)made->pixels + y * made->pitch + x * 4;
            SDL_GetRGBA(px, games->format, &to[0], &to[1], &to[2], &to[3]);
        }
    lookgen_icon((uint8_t *)made->pixels, sheet, tab, icon);
    SDL_FreeSurface(games);
    return made;
}

// The tabs the user shows (Home > Tabs), in the home screen's order
static int look_tabsShown(int tabs[LOOK_TABS])
{
    int n = 0;
    for (int i = 0; i < LOOK_TABS; i++)
        if ((i != 0 || settings.show_recents) && (i != 3 || settings.show_expert))
            tabs[n++] = i;
    return n;
}

// The home screen; tab: the one selected, among those shown, or -1 (Games
// and the three around it, as most often)
static SDL_Surface *look_makeHome(SDL_PixelFormat *f, int palette_index, const LookEdit *e, int tab)
{
    int tabs[LOOK_TABS] = {1, 2, 4, 5}, first = 0;
    if (tab >= 0) { // the page moves by one, as Open MainUI's
        int n = look_tabsShown(tabs), at = 0;
        for (int i = 0; i < n; i++)
            if (tabs[i] == tab)
                at = i;
        first = at > 3 ? at - 3 : 0;
    }
    else
        tab = 2;
    SDL_Color accent;
    char colour[32], theme_path[STR_MAX];
    if (!look_sources(palette_index, &accent, colour, theme_path, sizeof(theme_path)))
        return NULL;
    SDL_Surface *full = look_makeScreen(f, e, theme_path, colour, accent);
    if (full == NULL)
        return NULL;
    SDL_Surface *logo = look_load(theme_path, colour, e->value[LOOK_BACKGROUND], "skin/miyoo-topbar.png");
    if (logo != NULL)
        look_put(full, logo, 20, (60 - logo->h) / 2);

    TTF_Font *font = TTF_OpenFont(theme()->grid.font, theme()->grid.grid1x4 > 0 ? theme()->grid.grid1x4 : 25);
    for (int i = 0; i < 4; i++) {
        const int t = tabs[first + i], icon = e->icon[t];
        bool selected = t == tab;
        char rel[64];
        snprintf(rel, sizeof(rel), "skin/ic-%s-%c.png", LOOKGEN_TAB_NAMES[icon > 0 ? 2 : t], selected ? 'f' : 'n');
        int x = 10 + i * 155;
        SDL_Surface *card = look_load(theme_path, colour, e->value[LOOK_CARDS], rel);
        if (icon > 0)
            card = look_makeIcon(card, t, icon);
        if (card != NULL)
            look_put(full, card, x + (155 - card->w) / 2, 60 + (360 - card->h) / 2 - 10);
        // Open MainUI draws no labels with the theme's "Hide icon labels"
        if (font != NULL && e->value[LOOK_LABELS]) {
            SDL_Surface *text = TTF_RenderUTF8_Blended(
                font, LOOK_TAB_NAMES[t], selected ? theme()->grid.selectedcolor : theme()->grid.color);
            if (text != NULL)
                look_put(full, text, x + (155 - text->w) / 2, 260 + (50 - text->h) / 2);
        }
    }
    if (font != NULL)
        TTF_CloseFont(font);
    return full;
}

// The parts saved, with a style chosen
static void look_readParts(LookEdit *e, int style)
{
    char line[64] = "";
    config_getString(LOOK_PARTS_CONFIG, line, sizeof(line));
    look_load_parts(e, style, line);
    e->value[LOOK_LABELS] = theme()->hideLabels.icons ? 0 : 1;
}

#endif // LOOK_PREVIEW_PURE

#endif // TWEAKS_LOOK_PREVIEW_H__
