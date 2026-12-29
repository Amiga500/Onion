#ifndef RENDER_UNIFIED_H__
#define RENDER_UNIFIED_H__

// Unified look (test branch): the shapes the RedOnion apps share, drawn by
// code with the active theme's own colours, so every theme keeps its colours:
// - accent: the selected row (the middle of skin/bg-list-s.png),
// - bar: the header (the middle of skin/bg-title.png).
// Rounded boxes, the badge before the title, the on/off switch and the
// chevrons are drawn here instead of taken from theme images.

#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "theme/config.h"
#include "theme/background.h"
#include "theme/resources.h"
#include "round_aa.h"
#include "../accent.h"
#include "selection_fit.h"
#include <SDL/SDL_rotozoom.h>
#include "./selection_text.h"

#define UI_GREY_R 163
#define UI_GREY_G 163
#define UI_GREY_B 168

static inline Uint32 _ui_getPixel(SDL_Surface *s, int x, int y)
{
    if (s == NULL || x < 0 || y < 0 || x >= s->w || y >= s->h)
        return 0;
    Uint8 bpp = s->format->BytesPerPixel;
    Uint8 *p = (Uint8 *)s->pixels + y * s->pitch + x * bpp;
    switch (bpp) {
    case 1:
        return *p;
    case 2:
        return *(Uint16 *)p;
    case 3:
        return SDL_BYTEORDER == SDL_BIG_ENDIAN ? (p[0] << 16 | p[1] << 8 | p[2])
                                               : (p[0] | p[1] << 8 | p[2] << 16);
    case 4:
        return *(Uint32 *)p;
    default:
        return 0;
    }
}

// The colour in the middle of a theme image; fallback when it is missing
// or mostly transparent.
static inline SDL_Color ui_sampleColor(SDL_Surface *s, SDL_Color fallback)
{
    if (s == NULL || s->pixels == NULL)
        return fallback;
    if (SDL_MUSTLOCK(s) && SDL_LockSurface(s) != 0)
        return fallback;
    Uint8 r, g, b, a = 255;
    SDL_GetRGBA(_ui_getPixel(s, s->w / 2, s->h / 2), s->format, &r, &g, &b, &a);
    if (SDL_MUSTLOCK(s))
        SDL_UnlockSurface(s);
    if (a < 128)
        return fallback;
    return (SDL_Color){r, g, b};
}

// Sampled once; ui_resetColors() samples them again (Tweaks, after the
// accent colour changes the theme images).
static bool _ui_accent_done = false, _ui_bar_done = false;

// Tweaks' accent colour preview: while a colour is chosen, what is drawn
// in the accent (the selection, switches, badges) shows it at once; its
// pictures follow once it is applied (ui_resetColors ends the preview).
static bool _ui_accent_preview = false;
static SDL_Color _ui_accent_preview_colour;

static inline void ui_previewAccent(SDL_Color c)
{
    _ui_accent_preview = true;
    _ui_accent_preview_colour = c;
}

// The mean colour of the background behind the list (y 60 to 420), found
// once per background picture.
static inline SDL_Color ui_listBackgroundMean(void)
{
    static SDL_Surface *seen = NULL;
    static SDL_Color mean = {0, 0, 0};
    SDL_Surface *bg = theme_background();
    if (bg == NULL)
        return (SDL_Color){0, 0, 0};
    if (bg == seen)
        return mean;
    seen = bg;
    mean = (SDL_Color){0, 0, 0};
    long r_sum = 0, g_sum = 0, b_sum = 0, n = 0;
    if (SDL_MUSTLOCK(bg) && SDL_LockSurface(bg) != 0)
        return mean;
    int step = 8;
    for (int y = 60.0 * g_scale; y < 420.0 * g_scale && y < bg->h; y += step)
        for (int x = 0; x < bg->w; x += step) {
            Uint8 r, g, b;
            SDL_GetRGB(_ui_getPixel(bg, x, y), bg->format, &r, &g, &b);
            r_sum += r;
            g_sum += g;
            b_sum += b;
            n++;
        }
    if (SDL_MUSTLOCK(bg))
        SDL_UnlockSurface(bg);
    if (n)
        mean = (SDL_Color){r_sum / n, g_sum / n, b_sum / n};
    return mean;
}

static inline int _ui_colourDistance(SDL_Color a, SDL_Color b)
{
    return abs(a.r - b.r) + abs(a.g - b.g) + abs(a.b - b.b);
}

// The selection colour when the middle of bg-list-s is the list's own
// colour (80 of the 248 themes: an outline, a glow, a picture whose middle
// is see-through or the background's): the selection did not show. Then it
// is moved a quarter of the way toward the list's text colour: dark grey
// on a black list with white text, mid grey on NanoSwitch's light one.
// The theme's text on it stays readable, which the border or glow colour
// did not (white on white on 2CleanMini, TMNT, sharp...).
static inline SDL_Color _ui_visibleSelection(SDL_Color c)
{
    if (_ui_colourDistance(c, ui_listBackgroundMean()) >= 60)
        return c;
    SDL_Color t = theme()->list.color;
    return (SDL_Color){(c.r * 3 + t.r) / 4, (c.g * 3 + t.g) / 4, (c.b * 3 + t.b) / 4};
}

static inline SDL_Color ui_accent(void)
{
    static SDL_Color c;
    if (_ui_accent_preview)
        return _ui_accent_preview_colour;
    if (!_ui_accent_done) {
        // Silky RedOnion: the accent itself. The Look editor's rows can be
        // see-through (Outline, Side line, Underline) or of another color:
        // the badges and switches stayed red.
        if (accent_themeActive_now()) {
            const uint32_t accent = accent_rgb_now(ACCENT_MAIN);
            c = _ui_visibleSelection((SDL_Color){(Uint8)(accent >> 16), (Uint8)(accent >> 8), (Uint8)accent});
        }
        else
            c = _ui_visibleSelection(
                ui_sampleColor(resource_getSurface(BG_LIST_S), (SDL_Color){168, 41, 74}));
        _ui_accent_done = true;
    }
    return c;
}

static inline SDL_Color ui_bar(void)
{
    static SDL_Color c;
    if (!_ui_bar_done) {
        c = ui_sampleColor(resource_getSurface(BG_TITLE), (SDL_Color){28, 28, 30});
        _ui_bar_done = true;
    }
    return c;
}

// The selected row's picture made to the row's size (ui_selectionPicture).
static SDL_Surface *_ui_sel_pic = NULL, *_ui_sel_src = NULL;
static bool _ui_sel_owned = false;
static int _ui_sel_w = 0, _ui_sel_h = 0;
static SDL_Rect _ui_sel_crop;

static inline void _ui_selectionFree(void)
{
    if (_ui_sel_pic && _ui_sel_owned)
        SDL_FreeSurface(_ui_sel_pic);
    _ui_sel_pic = _ui_sel_src = NULL;
    _ui_sel_owned = false;
}

static bool _ui_sel_text_done = false;

static inline void ui_resetColors(void)
{
    _ui_sel_text_done = false;
    _ui_accent_done = false;
    _ui_bar_done = false;
    _ui_accent_preview = false;
    _ui_selectionFree(); // the accent colour changes bg-list-s.png too
}

// The rows of a picture that show (selectionRows): first and count.
static inline void ui_pictureRows(SDL_Surface *s, int *first, int *count)
{
    *first = 0;
    *count = s->h;
    unsigned char *row_alpha = calloc(s->h, 1);
    if (row_alpha == NULL)
        return;
    if (SDL_MUSTLOCK(s) && SDL_LockSurface(s) != 0) {
        free(row_alpha);
        return;
    }
    int bpp = s->format->BytesPerPixel;
    for (int y = 0; y < s->h; y++) {
        Uint8 *row = (Uint8 *)s->pixels + y * s->pitch;
        for (int x = 0; x < s->w; x++) {
            Uint32 p = bpp == 4 ? ((Uint32 *)row)[x] : bpp == 2 ? ((Uint16 *)row)[x] : row[x * bpp];
            Uint8 r, g, b, a;
            SDL_GetRGBA(p, s->format, &r, &g, &b, &a);
            if (a > row_alpha[y])
                row_alpha[y] = a;
        }
    }
    if (SDL_MUSTLOCK(s))
        SDL_UnlockSurface(s);
    selectionRows(row_alpha, s->h, first, count);
    free(row_alpha);
}

/* The theme's own picture for the selected row, as MainUI draws it (Rob:
 * use the theme's assets as much as possible): bg-list-l.png for large
 * rows, else bg-list-s.png. The part that shows is kept at its size and
 * centred in the w x h row when it fits (a 50 px bar in a 60 px picture,
 * 50 px in the 56 and 50 px rows), and made smaller only when it is taller
 * than the row (Silky RedOnion's full 60 px bar: 56 px on most pages, 50
 * with the note box); the width is the row's. Made once and kept. *crop is
 * the part of the returned surface to draw at the row's top left.
 * NULL when there is none worth drawing (a missing picture, a 1 x 1 or
 * see-through placeholder), or while Tweaks previews an accent colour its
 * pictures don't have yet: the drawn pill is used then. */
static inline SDL_Surface *ui_selectionPicture(bool large, int w, int h, SDL_Rect *crop)
{
    if (_ui_accent_preview || w <= 1 || h <= 1)
        return NULL;
    SDL_Surface *src = large ? resource_getSurface(BG_LIST_L) : NULL;
    if (src == NULL || src->w <= 1 || src->h <= 1)
        src = resource_getSurface(BG_LIST_S);
    if (src == NULL || src->w <= 1 || src->h <= 1)
        return NULL;
    if (!(_ui_sel_src == src && _ui_sel_w == w && _ui_sel_h == h)) {
        _ui_selectionFree();
        _ui_sel_src = src;
        _ui_sel_w = w;
        _ui_sel_h = h;
        int first, count;
        ui_pictureRows(src, &first, &count);
        if (count > 0) {
            double zx = (double)w / src->w, zy;
            int crop_y = selectionFit(first, count, h, &zy);
            if (zx == 1.0 && zy == 1.0) {
                _ui_sel_pic = src;
            }
            else {
                _ui_sel_pic = zoomSurface(src, zx, zy, SMOOTHING_ON);
                _ui_sel_owned = _ui_sel_pic != NULL;
            }
#ifdef PAGE_BY_CPU
            if (_ui_sel_owned)
                _ui_sel_pic = page_picture(_ui_sel_pic, SDL_GetVideoSurface());
#endif
            if (_ui_sel_pic)
                _ui_sel_crop = (SDL_Rect){0, crop_y, w, h};
        }
    }
    if (_ui_sel_pic == NULL)
        return NULL;
    *crop = _ui_sel_crop;
    return _ui_sel_pic;
}

// Themes other than dark ones: the white icons, the white words on the
// selection and the grey descriptions of the new look could hardly be seen
// on a light list (NanoSwitch: white list, light grey selection, #424242
// text; 4.5.1, Amiga500's photo), and the grey descriptions not at all on a
// coloured one (PSPmini Blue, Poketch...). On a dark list (Silky RedOnion)
// the colours stay as designed; on any other the theme's own list text
// colour is used, which the theme made to be read on it.
static inline int ui_luma(SDL_Color c)
{
    return (c.r * 299 + c.g * 587 + c.b * 114) / 1000;
}

// The mean brightness of the background behind the list.
static inline int ui_listBackgroundLuma(void)
{
    SDL_Color c = ui_listBackgroundMean();
    return (c.r * 299 + c.g * 587 + c.b * 114) / 1000;
}

// A dark list (the new look's own case): grey and white as designed.
// A list drawn on the new look's dark panel (the GameSwitcher's pop menu,
// pop_menu.h): its text as on a dark list, whatever the theme's colours.
static bool _ui_on_dark_panel = false;

static inline void ui_setOnDarkPanel(bool on)
{
    _ui_on_dark_panel = on;
}

// The list's text colour: the theme's, or white on the dark panel.
static inline SDL_Color ui_listText(void)
{
    return _ui_on_dark_panel ? (SDL_Color){244, 244, 245} : theme()->list.color;
}

static inline bool ui_darkList(void)
{
    if (_ui_on_dark_panel)
        return true;
    return ui_listBackgroundLuma() < 70;
}

// Kept for the callers: a list that is not dark.
static inline bool ui_lightList(void)
{
    return !ui_darkList();
}

// What is drawn on the selection (accent): the theme's list text colour,
// as the row's own name, when it stands out on it (white on Silky
// RedOnion's colours and the stock orange, #424242 on NanoSwitch's light
// grey); else white, or dark on a light selection.
static inline SDL_Color ui_onAccent(void)
{
    SDL_Color t = theme()->list.color;
    int a = ui_luma(ui_accent());
    if (abs(ui_luma(t) - a) >= 50)
        return t;
    return a > 140 ? (SDL_Color){28, 28, 30} : (SDL_Color){255, 255, 255};
}

// What is drawn on the selected row: as ui_onAccent, but the list's own
// text colour when the theme's selection picture has a see-through middle
// and the row shows the list's background (selection_text.h, RetroRama).
static inline SDL_Color ui_onSelection(void)
{
    static bool on_list = false;
    if (!_ui_sel_text_done) {
        on_list = false;
        SDL_Surface *s = resource_getSurface(BG_LIST_S);
        if (s != NULL && s->pixels != NULL && s->w > 1 && s->h > 1 &&
            !(SDL_MUSTLOCK(s) && SDL_LockSurface(s) != 0)) {
            Uint8 r, g, b, a = 255;
            SDL_GetRGBA(_ui_getPixel(s, s->w / 2, s->h / 2), s->format, &r, &g, &b, &a);
            if (SDL_MUSTLOCK(s))
                SDL_UnlockSurface(s);
            int first, count;
            ui_pictureRows(s, &first, &count);
            on_list = selection_textOnList(s->w, s->h, count, a);
        }
        _ui_sel_text_done = true;
    }
    if (on_list && !_ui_accent_preview)
        return ui_listText();
    return ui_onAccent();
}

// Descriptions and values beside the rows: grey on a dark list, else the
// theme's list text colour.
static inline SDL_Color ui_secondary(void)
{
    return ui_darkList() ? (SDL_Color){UI_GREY_R, UI_GREY_G, UI_GREY_B}
                         : theme()->list.color;
}

// A row's line icon: white on a dark list, else the list's text colour;
// the colour on the selection for the selected row.
static inline SDL_Color ui_iconColour(bool selected)
{
    if (selected)
        return ui_onSelection();
    return ui_darkList() ? (SDL_Color){255, 255, 255} : theme()->list.color;
}

// A white line icon in colour c (a copy, kept): the icon itself when c is
// white, or when the icon is not white (a picture, a coloured icon).
#define UI_TINT_CACHE 32
static struct {
    SDL_Surface *src, *tinted;
    int w, h;
    Uint32 key;
} _ui_tint[UI_TINT_CACHE];
static int _ui_tint_next = 0;

static inline SDL_Surface *ui_tinted(SDL_Surface *icon, SDL_Color c)
{
    if (icon == NULL || (c.r == 255 && c.g == 255 && c.b == 255))
        return icon;
    Uint32 key = (Uint32)c.r << 16 | (Uint32)c.g << 8 | c.b;
    for (int i = 0; i < UI_TINT_CACHE; i++)
        if (_ui_tint[i].src == icon && _ui_tint[i].w == icon->w && _ui_tint[i].h == icon->h &&
            _ui_tint[i].key == key)
            return _ui_tint[i].tinted ? _ui_tint[i].tinted : icon;
    SDL_Surface *out = NULL;
    bool white = false; // every visible pixel near white: a line icon
    if (icon->format->BytesPerPixel == 4 && SDL_LockSurface(icon) == 0) {
        white = true;
        for (int y = 0; y < icon->h && white; y++)
            for (int x = 0; x < icon->w; x++) {
                Uint8 r, g, b, a;
                SDL_GetRGBA(_ui_getPixel(icon, x, y), icon->format, &r, &g, &b, &a);
                if (a > 32 && (r < 200 || g < 200 || b < 200)) {
                    white = false;
                    break;
                }
            }
        SDL_UnlockSurface(icon);
    }
    // Made as resources.h makes the X button (which the device draws
    // right): ABGR, then told to blit with its own alpha. Without
    // SDL_SetAlpha the device's SDL drew it as a solid square (4.5.1,
    // Amiga500's photo): it does not set SDL_SRCALPHA by itself.
    if (white) {
        out = SDL_CreateRGBSurface(SDL_SWSURFACE, icon->w, icon->h, 32, 0x000000ff,
                                   0x0000ff00, 0x00ff0000, 0xff000000);
        if (out)
            SDL_SetAlpha(out, SDL_SRCALPHA, 255);
    }
    if (out && out->format->BytesPerPixel == 4 && SDL_LockSurface(out) == 0) {
        if (SDL_LockSurface(icon) == 0) {
            for (int y = 0; y < icon->h; y++) {
                Uint32 *row = (Uint32 *)((Uint8 *)out->pixels + y * out->pitch);
                for (int x = 0; x < icon->w; x++) {
                    Uint8 r, g, b, a;
                    SDL_GetRGBA(_ui_getPixel(icon, x, y), icon->format, &r, &g, &b, &a);
                    row[x] = SDL_MapRGBA(out->format, c.r, c.g, c.b, a);
                }
            }
            SDL_UnlockSurface(icon);
        }
        SDL_UnlockSurface(out);
    }
    else if (out) {
        SDL_FreeSurface(out);
        out = NULL;
    }
    int i = _ui_tint_next;
    _ui_tint_next = (_ui_tint_next + 1) % UI_TINT_CACHE;
    if (_ui_tint[i].tinted)
        SDL_FreeSurface(_ui_tint[i].tinted);
    _ui_tint[i].src = icon;
    _ui_tint[i].w = icon->w;
    _ui_tint[i].h = icon->h;
    _ui_tint[i].key = key;
    _ui_tint[i].tinted = out;
    return out ? out : icon;
}

// Every tinted copy forgotten. The cache knows an icon by its address:
// once the icons are freed and loaded again (Tweaks makes its lists again
// after a reset or a page switch), an icon at a freed one's address of
// the same size got that one's copy, another picture (review).
static inline void ui_tintedForget(void)
{
    for (int i = 0; i < UI_TINT_CACHE; i++) {
        if (_ui_tint[i].tinted)
            SDL_FreeSurface(_ui_tint[i].tinted);
        _ui_tint[i].src = NULL;
        _ui_tint[i].tinted = NULL;
    }
    _ui_tint_next = 0;
}

static inline Uint32 ui_map(SDL_Surface *screen, SDL_Color c)
{
    return SDL_MapRGB(screen->format, c.r, c.g, c.b);
}

// One pixel of a 32-bit surface, `color` laid over it at cov/ROUND_AA_SAMPLES.
static inline void ui_blendPixel(SDL_Surface *s, int x, int y, Uint32 color, int cov)
{
    SDL_Rect *c = &s->clip_rect;
    if (cov <= 0 || x < c->x || y < c->y || x >= c->x + c->w || y >= c->y + c->h)
        return;
    Uint32 *p = (Uint32 *)((Uint8 *)s->pixels + y * s->pitch) + x;
    if (cov >= ROUND_AA_SAMPLES) {
        *p = color;
        return;
    }
    Uint8 r, g, b, a, dr, dg, db, da;
    SDL_GetRGBA(color, s->format, &r, &g, &b, &a);
    SDL_GetRGBA(*p, s->format, &dr, &dg, &db, &da);
    int k = cov * 256 / ROUND_AA_SAMPLES;
    *p = SDL_MapRGBA(s->format, dr + ((r - dr) * k / 256), dg + ((g - dg) * k / 256),
                     db + ((b - db) * k / 256), da + ((255 - da) * k / 256));
}

// A picture drawn with rounded corners (radius in screen pixels): what
// was under the corners stays there. On a surface that is not 32-bit, or a
// picture not wholly on it, drawn square as before.
static inline void ui_blitRounded(SDL_Surface *src, SDL_Surface *dst, SDL_Rect at, int radius)
{
    int w = src->w, h = src->h;
    if (radius * 2 > w)
        radius = w / 2;
    if (radius * 2 > h)
        radius = h / 2;
    bool round = radius > 0 && dst->format->BytesPerPixel == 4 && at.x >= 0 && at.y >= 0 &&
                 at.x + w <= dst->w && at.y + h <= dst->h;
    uint32_t *saved = round ? (uint32_t *)malloc(sizeof(uint32_t) * 4 * radius * radius) : NULL;
    if (saved != NULL && SDL_MUSTLOCK(dst) && SDL_LockSurface(dst) != 0) {
        free(saved);
        saved = NULL;
    }
    int pitch = dst->pitch / 4;
    if (saved != NULL) {
        roundAA_saveCorners((uint32_t *)dst->pixels + at.y * pitch + at.x, pitch, w, h, radius, saved);
        if (SDL_MUSTLOCK(dst))
            SDL_UnlockSurface(dst);
    }
    SDL_BlitSurface(src, NULL, dst, &at);
    if (saved == NULL)
        return;
    if (!SDL_MUSTLOCK(dst) || SDL_LockSurface(dst) == 0) {
        roundAA_putCornersBack((uint32_t *)dst->pixels + at.y * pitch + at.x, pitch, w, h, radius, saved);
        if (SDL_MUSTLOCK(dst))
            SDL_UnlockSurface(dst);
    }
    free(saved);
}

// Filled box with rounded corners (radius in screen pixels). On a 32-bit
// surface the corners' edge pixels are blended with what is under them
// (round_aa.h), so curves are smooth instead of cut in steps.
static inline void ui_fillRoundRect(SDL_Surface *screen, SDL_Rect r, int radius, Uint32 color)
{
    if (r.w <= 0 || r.h <= 0)
        return;
    if (radius * 2 > r.w)
        radius = r.w / 2;
    if (radius * 2 > r.h)
        radius = r.h / 2;
    if (radius > 0 && screen->format->BytesPerPixel == 4) {
        // the rows between the corners, then the corners' straight middle
        SDL_Rect mid = {r.x, r.y + radius, r.w, r.h - 2 * radius};
        if (mid.h > 0)
            SDL_FillRect(screen, &mid, color);
        SDL_Rect band = {r.x + radius, r.y, r.w - 2 * radius, radius};
        if (band.w > 0) {
            SDL_FillRect(screen, &band, color);
            band.y = r.y + r.h - radius;
            SDL_FillRect(screen, &band, color);
        }
        if (SDL_MUSTLOCK(screen) && SDL_LockSurface(screen) != 0)
            return;
        for (int y = 0; y < radius; y++)
            for (int x = 0; x < radius; x++) {
                int cov = roundAA_coverage(r.w, r.h, radius, x, y);
                ui_blendPixel(screen, r.x + x, r.y + y, color, cov);
                ui_blendPixel(screen, r.x + r.w - 1 - x, r.y + y, color, cov);
                ui_blendPixel(screen, r.x + x, r.y + r.h - 1 - y, color, cov);
                ui_blendPixel(screen, r.x + r.w - 1 - x, r.y + r.h - 1 - y, color, cov);
            }
        if (SDL_MUSTLOCK(screen))
            SDL_UnlockSurface(screen);
        return;
    }
    for (int y = 0; y < r.h; y++) {
        int inset = 0;
        int row = y < radius ? y : (y >= r.h - radius ? r.h - 1 - y : -1);
        if (row >= 0) {
            // Doubled to stay in integers: the row's middle is (radius - row
            // - 0.5) from the corner circle's centre.
            int yy = 2 * (radius - row) - 1;
            int span = 4 * radius * radius - yy * yy, x2 = 0;
            while ((x2 + 1) * (x2 + 1) <= span)
                x2++;
            inset = radius - x2 / 2;
        }
        SDL_Rect line = {r.x + inset, r.y + y, r.w - inset * 2, 1};
        if (line.w > 0)
            SDL_FillRect(screen, &line, color);
    }
}

// A rounded frame, border pixels wide (round_aa.h), in color
static inline void ui_strokeRoundRect(SDL_Surface *dst, SDL_Rect r, int radius, int border, Uint32 color)
{
    if (r.w <= 0 || r.h <= 0 || border <= 0)
        return;
    if (dst->format->BytesPerPixel != 4) {
        SDL_Rect side[4] = {{r.x, r.y, r.w, border}, {r.x, r.y + r.h - border, r.w, border},
                            {r.x, r.y, border, r.h}, {r.x + r.w - border, r.y, border, r.h}};
        for (int i = 0; i < 4; i++)
            SDL_FillRect(dst, &side[i], color);
        return;
    }
    if (SDL_MUSTLOCK(dst) && SDL_LockSurface(dst) != 0)
        return;
    int pitch = dst->pitch / 4;
    // the box's first pixel on screen (a box may start off the left or top)
    int x0 = r.x < 0 ? -r.x : 0, y0 = r.y < 0 ? -r.y : 0;
    if (x0 < r.w && y0 < r.h && x0 < dst->w - r.x && y0 < dst->h - r.y) {
        uint32_t *at = (uint32_t *)dst->pixels + (long)(r.y + y0) * pitch + (r.x + x0);
        roundAA_strokeFrame(at, pitch, r.w, r.h, radius, border, color, x0, y0, dst->w - r.x, dst->h - r.y);
    }
    if (SDL_MUSTLOCK(dst))
        SDL_UnlockSurface(dst);
}

// A window's panel: see-through black (ROUND_PANEL_ALPHA) with rounded
// corners, as Open MainUI's (round_aa.h). radius in screen pixels. Drawn
// opaque, still rounded, on a surface that is not 32-bit.
static inline void ui_fillPanel(SDL_Surface *dst, SDL_Rect r, int radius)
{
    if (r.w <= 0 || r.h <= 0)
        return;
    Uint32 black = SDL_MapRGB(dst->format, 0, 0, 0);
    if (dst->format->BytesPerPixel != 4) {
        ui_fillRoundRect(dst, r, radius, black);
        return;
    }
    if (SDL_MUSTLOCK(dst) && SDL_LockSurface(dst) != 0)
        return;
    int pitch = dst->pitch / 4;
    // the part on screen, in the box's own pixels (a box may start off the
    // left or top: the pointer is its first pixel on screen)
    int x0 = r.x < 0 ? -r.x : 0, y0 = r.y < 0 ? -r.y : 0, x1 = dst->w - r.x, y1 = dst->h - r.y;
    if (x0 >= x1 || y0 >= y1 || x0 >= r.w || y0 >= r.h)
        goto done;
    uint32_t *at = (uint32_t *)dst->pixels + (long)(r.y + y0) * pitch + (r.x + x0);
    roundAA_fillPanel(at, pitch, r.w, r.h, radius, black, ROUND_PANEL_ALPHA, x0, y0, x1, y1);
done:
    if (SDL_MUSTLOCK(dst))
        SDL_UnlockSurface(dst);
}

// A chevron, ">" (dir 1) or "<" (dir -1), its tip at x when dir is 1 and
// its open side at x when dir is -1, centred on cy.
static inline void ui_drawChevron(SDL_Surface *screen, int x, int cy, int half, int dir, Uint32 color)
{
    int t = half / 3 > 2 ? half / 3 : 2;
    for (int k = 0; k <= half; k++) {
        int px = dir > 0 ? x - half + k : x - k;
        SDL_Rect a = {px - t / 2, cy - half + k - t / 2, t, t};
        SDL_Rect b = {px - t / 2, cy + half - k - t / 2, t, t};
        SDL_FillRect(screen, &a, color);
        SDL_FillRect(screen, &b, color);
    }
}

// The on/off switch, its right end at x_right. Width it uses.
static inline int ui_drawSwitch(SDL_Surface *screen, int x_right, int cy, bool on,
                         bool selected, bool disabled)
{
    int w = 52.0 * g_scale, h = 28.0 * g_scale, knob = 22.0 * g_scale,
        gap = 3.0 * g_scale;
    SDL_Color accent = ui_accent();
    SDL_Color track, dot;
    if (on) {
        // on the selection: the track in what stands out on it (white on
        // Silky RedOnion; it was always white, white on white on Analogue
        // Blanche's and NanoSwitch's light selections, System 9's lavender)
        track = selected ? ui_onSelection() : accent;
        dot = selected ? accent : (SDL_Color){255, 255, 255};
    }
    else {
        track = (SDL_Color){58, 58, 61};
        dot = (SDL_Color){UI_GREY_R, UI_GREY_G, UI_GREY_B};
    }
    if (disabled) {
        track = (SDL_Color){track.r / 2, track.g / 2, track.b / 2};
        dot = (SDL_Color){dot.r / 2, dot.g / 2, dot.b / 2};
    }
    SDL_Rect tr = {x_right - w, cy - h / 2, w, h};
    ui_fillRoundRect(screen, tr, h / 2, ui_map(screen, track));
    SDL_Rect kr = {on ? tr.x + w - gap - knob : tr.x + gap, cy - knob / 2, knob, knob};
    ui_fillRoundRect(screen, kr, knob / 2, ui_map(screen, dot));
    return w;
}

// "Startup..." opens a page: the label without its dots, and a chevron.
static inline bool ui_opensPage(const char *label)
{
    size_t n = label ? strlen(label) : 0;
    return n > 3 && strcmp(label + n - 3, "...") == 0;
}

// A page's title without the "..." of the entry that opened it ("Edit console
// icon..." is titled "Edit console icon"): s itself, or a copy in buf.
static inline const char *ui_pageTitle(const char *s, char *buf, size_t size)
{
    if (!ui_opensPage(s) || size == 0)
        return s;
    size_t n = strlen(s) - 3;
    if (n >= size)
        n = size - 1;
    memcpy(buf, s, n);
    buf[n] = '\0';
    return buf;
}

#endif // RENDER_UNIFIED_H__
