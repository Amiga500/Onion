#ifndef TWEAKS_ACCENT_PALETTE_RENDER_H__
#define TWEAKS_ACCENT_PALETTE_RENDER_H__

#include "components/list.h"
#include "theme/theme.h"

#include "./accent_palette.h"

// The palette page (accent_palette.h), laid out at 640x480: the cells, a
// selected row in the colour, and a line on what is saved.
#define ACCENT_PAL_CELL_W 36
#define ACCENT_PAL_CELL_H 42
#define ACCENT_PAL_GAP 5
#define ACCENT_PAL_TOP 72
#define ACCENT_PAL_ROW_Y 318
#define ACCENT_PAL_ROW_H 44
#define ACCENT_PAL_NOTE_Y 390

static SDL_Color accentPal_sdl(uint32_t rgb)
{
    return (SDL_Color){(rgb >> 16) & 0xFF, (rgb >> 8) & 0xFF, rgb & 0xFF};
}

// Text from x (right_edge: up to x), centred on cy, cut at max_w. Its width.
static int accentPal_text(SDL_Surface *screen, TTF_Font *font, const char *text, SDL_Color fg,
                          int x, int cy, int max_w, bool right_edge)
{
    SDL_Surface *s = font != NULL && text[0] != '\0' ? TTF_RenderUTF8_Blended(font, text, fg) : NULL;
    if (s == NULL)
        return 0;
    int w = s->w > max_w ? max_w : s->w;
    SDL_Rect src = {0, 0, w, s->h};
    SDL_Rect dst = {right_edge ? x - w : x, cy - s->h / 2, 0, 0};
    SDL_BlitSurface(s, &src, screen, &dst);
    SDL_FreeSurface(s);
    return w;
}

void theme_renderAccentPalette(SDL_Surface *screen, const AccentPalette *p)
{
    // No row of a list scrolls here (as theme_renderTiles)
    theme_listValueScrolling = false;

    SDL_Rect area = {0, 60 * g_scale, 640 * g_scale, 360 * g_scale};
    SDL_Rect pos = area;
    SDL_BlitSurface(theme_background(), &area, screen, &pos);

    const SDL_Color white = {255, 255, 255};
    const int cw = ACCENT_PAL_CELL_W * g_scale, ch = ACCENT_PAL_CELL_H * g_scale, gap = ACCENT_PAL_GAP * g_scale;
    const int grid_w = ACCENT_PAL_COLS * cw + (ACCENT_PAL_COLS - 1) * gap;
    const int x0 = (int)(640 * g_scale - grid_w) / 2, y0 = ACCENT_PAL_TOP * g_scale;
    const int radius = 6 * g_scale, dot = 6 * g_scale, in = 5 * g_scale;

    SDL_Rect sel = {0, 0, 0, 0};
    for (int i = 0; i < ACCENT_PAL_CELLS; i++) {
        uint32_t rgb = accentPal_colour(i);
        SDL_Rect r = {x0 + (i % ACCENT_PAL_COLS) * (cw + gap), y0 + (i / ACCENT_PAL_COLS) * (ch + gap), cw, ch};
        ui_fillRoundRect(screen, r, radius, ui_map(screen, accentPal_sdl(rgb)));
        int change = accentPal_dot(rgb);
        if (change != 0) {
            SDL_Rect d = {r.x + cw - dot - in, r.y + ch - dot - in, dot, dot};
            ui_fillRoundRect(screen, d, dot / 2, ui_map(screen, change < 0 ? (SDL_Color){0, 0, 0} : (SDL_Color){205, 205, 210}));
        }
        if (i == p->cell)
            sel = r;
    }
    // The cell selected: a white frame around it, a dark one between the two
    // so it shows on the light cells too
    int b = 3 * g_scale;
    SDL_Rect frame = {sel.x - b, sel.y - b, sel.w + 2 * b, sel.h + 2 * b};
    ui_strokeRoundRect(screen, sel, radius, 2 * g_scale, ui_map(screen, (SDL_Color){0, 0, 0}));
    ui_strokeRoundRect(screen, frame, radius + b, b, ui_map(screen, ui_darkList() ? white : (SDL_Color){0, 0, 0}));

    // The selected row as it will be; a colour that changes when saved is
    // shown before it, as picked
    uint32_t picked = accentPal_picked(p), saved = accentPal_saved(p);
    TTF_Font *font = resource_getFont(LIST), *small = _theme_listDescFont();
    const int cy = (ACCENT_PAL_ROW_Y + ACCENT_PAL_ROW_H / 2) * g_scale;
    const int left = x0, right = x0 + grid_w, pad = 16 * g_scale;
    char hex[16];
    snprintf(hex, sizeof(hex), "#%06X", (unsigned int)saved);
    int row_right = right - accentPal_text(screen, font, hex, ui_listText(), right, cy, 130 * g_scale, true) - pad;
    SDL_Rect row = {left, ACCENT_PAL_ROW_Y * g_scale, row_right - left, ACCENT_PAL_ROW_H * g_scale};
    if (picked != saved) {
        SDL_Rect before = {left, row.y, 70 * g_scale, row.h};
        ui_fillRoundRect(screen, before, 10 * g_scale, ui_map(screen, accentPal_sdl(picked)));
        row.x += before.w + 8 * g_scale;
        row.w -= before.w + 8 * g_scale;
    }
    ui_fillRoundRect(screen, row, 10 * g_scale, ui_map(screen, accentPal_sdl(saved)));
    accentPal_text(screen, font, "Selected row", white, row.x + pad, cy, row.w - 2 * pad, false);

    char note[STR_MAX];
    bool too_light = accentPal_tooLight(picked);
    if (picked == saved)
        snprintf(note, sizeof(note), "White text is easy to read on this color");
    else
        snprintf(note, sizeof(note), "#%06X is too %s: saved %s, so text stays readable",
                 (unsigned int)picked, too_light ? "light" : "dark", too_light ? "darker" : "lighter");
    accentPal_text(screen, small, note, ui_secondary(), left, ACCENT_PAL_NOTE_Y * g_scale, grid_w, false);
}

#endif // TWEAKS_ACCENT_PALETTE_RENDER_H__
