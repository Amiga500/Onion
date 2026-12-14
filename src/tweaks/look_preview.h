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

static SDL_Surface *look_preview = NULL;
static int look_preview_key = -1;

static SDL_Surface *look_load(const char *theme_path, const char *colour, int style, const char *rel)
{
    char paths[3][LOOK_PATH_MAX];
    int n = look_previewCandidates(paths, theme_path, ACCENT_RES, colour, style, rel);
    for (int i = 0; i < n; i++)
        if (exists(paths[i])) {
            // At the pictures' own size: theme_loadImageFile scales them
            // to the screen (g_scale), and the home screen is laid out
            // here at 640x480, then scaled once (Mini v4, Fable review)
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

// The home screen at full size (640x480), then made small
static SDL_Surface *look_makePreview(SDL_PixelFormat *f, int palette_index, int style)
{
    SDL_Color accent;
    char colour[32];
    if (!accent_paletteColour(palette_index, &accent, colour))
        return NULL;
    const char *path = theme()->path;
    size_t len = strlen(path);
    while (len > 0 && path[len - 1] == '/')
        len--;
    char theme_path[STR_MAX];
    snprintf(theme_path, sizeof(theme_path), "%.*s", (int)len, path);

    SDL_Surface *full = SDL_CreateRGBSurface(SDL_SWSURFACE, 640, 480, 32, f->Rmask, f->Gmask, f->Bmask, 0);
    if (full == NULL)
        return NULL;
    SDL_FillRect(full, NULL, SDL_MapRGB(full->format, 0, 0, 0));
    look_put(full, look_load(theme_path, colour, style, "skin/background.png"), 0, 0);
    look_put(full, look_load(theme_path, colour, style, "skin/bg-title.png"), 0, 0);
    SDL_Surface *logo = look_load(theme_path, colour, style, "skin/miyoo-topbar.png");
    if (logo != NULL)
        look_put(full, logo, 20, (60 - logo->h) / 2);
    look_put(full, look_load(theme_path, colour, style, "skin/tips-bar-bg.png"), 0, 420);

    static const char *const sections[4] = {"favorite", "game", "app", "setting"};
    static const char *const labels[4] = {"Favorites", "Games", "Apps", "Settings"};
    TTF_Font *font = TTF_OpenFont(theme()->grid.font, theme()->grid.grid1x4 > 0 ? theme()->grid.grid1x4 : 25);
    for (int i = 0; i < 4; i++) {
        bool selected = i == 1; // Games, as most often
        char rel[64];
        snprintf(rel, sizeof(rel), "skin/ic-%s-%c.png", sections[i], selected ? 'f' : 'n');
        int x = 10 + i * 155;
        SDL_Surface *card = look_load(theme_path, colour, style, rel);
        if (card != NULL)
            look_put(full, card, x + (155 - card->w) / 2, 60 + (360 - card->h) / 2 - 10);
        // Open MainUI draws no labels with the theme's "Hide icon labels"
        if (font != NULL && !theme()->hideLabels.icons) {
            SDL_Surface *text = TTF_RenderUTF8_Blended(
                font, labels[i], selected ? theme()->grid.selectedcolor : theme()->grid.color);
            if (text != NULL)
                look_put(full, text, x + (155 - text->w) / 2, 260 + (50 - text->h) / 2);
        }
    }
    if (font != NULL)
        TTF_CloseFont(font);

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
    SDL_Rect at = {x, y, 0, 0};
    SDL_BlitSurface(look_preview, NULL, dst, &at);
    // The picture's corners rounded too: what lies outside them is the
    // frame again, its edge pixels blended (round_aa.h, as the selection)
    if (dst->format->BytesPerPixel != 4 || (SDL_MUSTLOCK(dst) && SDL_LockSurface(dst) != 0))
        return;
    int w = look_preview->w, h = look_preview->h;
    for (int cy = 0; cy < radius; cy++)
        for (int cx = 0; cx < radius; cx++) {
            int out = ROUND_AA_SAMPLES - roundAA_coverage(w, h, radius, cx, cy);
            if (out <= 0)
                continue;
            ui_blendPixel(dst, x + cx, y + cy, edge_colour, out);
            ui_blendPixel(dst, x + w - 1 - cx, y + cy, edge_colour, out);
            ui_blendPixel(dst, x + cx, y + h - 1 - cy, edge_colour, out);
            ui_blendPixel(dst, x + w - 1 - cx, y + h - 1 - cy, edge_colour, out);
        }
    if (SDL_MUSTLOCK(dst))
        SDL_UnlockSurface(dst);
}

#endif // LOOK_PREVIEW_PURE

#endif // TWEAKS_LOOK_PREVIEW_H__
