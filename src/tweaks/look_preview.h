#ifndef TWEAKS_LOOK_PREVIEW_H__
#define TWEAKS_LOOK_PREVIEW_H__

// Tweaks > Look (the simple page): the home screen in small, with the
// accent color and theme style selected, made again at each change,
// before they are applied. Drawn from the same pictures the colour and
// the style copy into the theme (script/accent_color.sh), laid out as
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

// The key of a preview: made again only when the colour or the style
// changed
static inline int look_previewKey(int palette_index, int style)
{
    return palette_index * 8 + style;
}

#ifndef LOOK_PREVIEW_PURE

#include <SDL/SDL.h>
#include <SDL/SDL_image.h>
#include <SDL/SDL_rotozoom.h>
#include <SDL/SDL_ttf.h>

#include "./look_parts.h"
#include "theme/look_gen.h"

static SDL_Surface *look_preview = NULL;
static int look_preview_key = -1;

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
                 "grep -E ' (%s/)?skin/(background|bg-title|tips-bar-bg|bg-list-s|miyoo-topbar|ic-(favorite|game|app|setting)-[nf])[.]png( |$)' "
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

// The home screen
static SDL_Surface *look_makeHome(SDL_PixelFormat *f, int palette_index, const LookEdit *e)
{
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

    static const char *const sections[4] = {"favorite", "game", "app", "setting"};
    static const char *const labels[4] = {"Favorites", "Games", "Apps", "Settings"};
    TTF_Font *font = TTF_OpenFont(theme()->grid.font, theme()->grid.grid1x4 > 0 ? theme()->grid.grid1x4 : 25);
    for (int i = 0; i < 4; i++) {
        bool selected = i == 1; // Games, as most often
        char rel[64];
        snprintf(rel, sizeof(rel), "skin/ic-%s-%c.png", sections[i], selected ? 'f' : 'n');
        int x = 10 + i * 155;
        SDL_Surface *card = look_load(theme_path, colour, e->value[LOOK_CARDS], rel);
        if (card != NULL)
            look_put(full, card, x + (155 - card->w) / 2, 60 + (360 - card->h) / 2 - 10);
        // Open MainUI draws no labels with the theme's "Hide icon labels"
        if (font != NULL && e->value[LOOK_LABELS]) {
            SDL_Surface *text = TTF_RenderUTF8_Blended(
                font, labels[i], selected ? theme()->grid.selectedcolor : theme()->grid.color);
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

// The home screen, then made small
static SDL_Surface *look_makePreview(SDL_PixelFormat *f, int palette_index, int style)
{
    LookEdit e = {{0}};
    look_readParts(&e, style);
    SDL_Surface *full = look_makeHome(f, palette_index, &e);
    if (full == NULL)
        return NULL;
    double zoom = 0.4 * g_scale; // 256x192 on the 640x480 screens
    SDL_Surface *small = zoomSurface(full, zoom, zoom, SMOOTHING_ON);
    SDL_FreeSurface(full);
    return small;
}

void look_previewForget(void)
{
    if (look_preview != NULL)
        SDL_FreeSurface(look_preview);
    look_preview = NULL;
    look_preview_key = -1;
}

// Under the two rows of Look, above the note box (render/list.h: rows
// of 50 px from y 62 and the box at y 366 with it; rows of 60 px without)
void look_renderPreview(SDL_Surface *dst, int palette_index, int style)
{
    if (!accent_themeIsSilky())
        return;
    // the labels shown or not (Theme tweaks, changed while Tweaks is open)
    int key = look_previewKey(palette_index, style) + (theme()->hideLabels.icons ? 1000 : 0);
    if (key != look_preview_key) {
        look_previewForget();
        look_preview = look_makePreview(dst->format, palette_index, style);
        look_preview_key = key;
    }
    if (look_preview == NULL)
        return;
    int x = (640.0 * g_scale - look_preview->w) / 2;
    int top = (_list_note_box ? 166.0 : 184.0) * g_scale;
    int bottom = (_list_note_box ? 362.0 : 416.0) * g_scale;
    int y = top + (bottom - top - look_preview->h) / 2;
    int b = 2.0 * g_scale;
    int radius = 12.0 * g_scale; // the picture's corners; the frame's b more
    SDL_Color edge = ui_secondary();
    Uint32 edge_colour = SDL_MapRGB(dst->format, edge.r, edge.g, edge.b);
    SDL_Rect frame = {x - b, y - b, look_preview->w + 2 * b, look_preview->h + 2 * b};
    ui_fillRoundRect(dst, frame, radius + b, edge_colour);
    // The picture's corners rounded too, the frame kept under them (what is
    // outside the frame's own curve stays the page's background)
    ui_blitRounded(look_preview, dst, (SDL_Rect){x, y, 0, 0}, radius);
}

#endif // LOOK_PREVIEW_PURE

#endif // TWEAKS_LOOK_PREVIEW_H__
