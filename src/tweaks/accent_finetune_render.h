#ifndef TWEAKS_ACCENT_FINETUNE_RENDER_H__
#define TWEAKS_ACCENT_FINETUNE_RENDER_H__

#include "components/list.h"
#include "theme/theme.h"

#include "./accent_custom.h"
#include "./accent_palette_render.h"

// Fine tune, behind X on the palette (accent_custom.h), laid out at 640x480:
// the colour on what takes it, and a bar for hue, saturation and brightness
// showing the colours each of its steps gives.
#define ACCENT_FT_X 15
#define ACCENT_FT_W 610
#define ACCENT_FT_TOP 68
#define ACCENT_FT_SAMPLE_H 116
#define ACCENT_FT_SWATCH_W 130
#define ACCENT_FT_BARS 192
#define ACCENT_FT_BAR_H 74
#define ACCENT_FT_TRACK_H 16
#define ACCENT_FT_KNOB 30
#define ACCENT_FT_PAD 16

// The colour a bar has at t (0 to 1), the other two values as they are.
// The hue's bar is always in full colours, to be found by any colour.
static uint32_t accentFt_barColour(const AccentCustom *c, int part, double t)
{
    switch (part) {
    case ACCENT_PART_HUE:
        return agen_fromHsv(t < 1 ? t : 0, 1, 1);
    case ACCENT_PART_SAT:
        return agen_fromHsv(c->hsv[0], t, c->hsv[2]);
    default:
        return agen_fromHsv(c->hsv[0], c->hsv[1], t);
    }
}

static void accentFt_bar(SDL_Surface *screen, const AccentCustom *c, int part, const char *label, bool selected)
{
    const int x = ACCENT_FT_X * g_scale, y = (ACCENT_FT_BARS + part * ACCENT_FT_BAR_H) * g_scale;
    const int w = ACCENT_FT_W * g_scale, h = (ACCENT_FT_BAR_H - 4) * g_scale, pad = ACCENT_FT_PAD * g_scale;
    if (selected) {
        ui_fillRoundRect(screen, (SDL_Rect){x, y, w, h}, 10 * g_scale, ui_map(screen, tiles_panelColour()));
        ui_strokeRoundRect(screen, (SDL_Rect){x, y, w, h}, 10 * g_scale, 2 * g_scale, ui_map(screen, ui_listText()));
    }

    TTF_Font *font = resource_getFont(LIST);
    char value[16];
    accentCustom_partText(c, part, value, sizeof(value));
    const int text_y = y + 21 * g_scale;
    accentPal_text(screen, font, label, ui_listText(), x + pad, text_y, w / 2, false);
    accentPal_text(screen, font, value, selected ? ui_listText() : ui_secondary(), x + w - pad, text_y, w / 3, true);

    const int tw = w - 2 * pad, th = ACCENT_FT_TRACK_H * g_scale, cy = y + 51 * g_scale;
    SDL_PixelFormat *f = screen->format;
    SDL_Surface *track = SDL_CreateRGBSurface(SDL_SWSURFACE, tw, th, f->BitsPerPixel, f->Rmask, f->Gmask, f->Bmask, 0);
    if (track != NULL) {
        for (int i = 0; i < tw; i++) {
            SDL_Rect column = {i, 0, 1, th};
            SDL_FillRect(track, &column, ui_map(track, accentPal_sdl(accentFt_barColour(c, part, (double)i / (tw - 1)))));
        }
        ui_blitRounded(track, screen, (SDL_Rect){x + pad, cy - th / 2, 0, 0}, th / 2);
        SDL_FreeSurface(track);
    }

    // The knob: the colour made, in a white ring with a dark edge
    const int d = (selected ? ACCENT_FT_KNOB : ACCENT_FT_KNOB - 8) * g_scale;
    const int kx = x + pad + (int)(accentCustom_partPos(c, part) * (tw - 1) + 0.5);
    const struct {
        int inset;
        SDL_Color colour;
    } rings[] = {{0, {0, 0, 0}}, {1, {255, 255, 255}}, {4, accentPal_sdl(c->rgb)}};
    for (int i = 0; i < 3; i++) {
        int in = rings[i].inset * g_scale, size = d - 2 * in;
        ui_fillRoundRect(screen, (SDL_Rect){kx - d / 2 + in, cy - d / 2 + in, size, size}, size / 2, ui_map(screen, rings[i].colour));
    }
}

// The colour made, and beside it the one saved (the same when it is
// readable) on a selected row, with its light shade as text, on the dark
// panel Balance measures it on
static void accentFt_sample(SDL_Surface *screen, const AccentCustom *c)
{
    const SDL_Color white = {255, 255, 255}, grey = {200, 200, 204};
    const int x = ACCENT_FT_X * g_scale, y = ACCENT_FT_TOP * g_scale;
    const int w = ACCENT_FT_W * g_scale, h = ACCENT_FT_SAMPLE_H * g_scale, sw = ACCENT_FT_SWATCH_W * g_scale;
    TTF_Font *font = resource_getFont(LIST);
    uint32_t pal[3];
    const uint32_t saved = accentCustom_saved(c->rgb);
    agen_palette(saved, pal);

    ui_fillRoundRect(screen, (SDL_Rect){x, y, w, h}, 12 * g_scale, ui_map(screen, accentPal_sdl(AGEN_PANEL)));
    ui_strokeRoundRect(screen, (SDL_Rect){x, y, w, h}, 12 * g_scale, g_scale < 1 ? 1 : (int)g_scale, ui_map(screen, (SDL_Color){70, 70, 74}));
    const int m = 10 * g_scale;
    ui_fillRoundRect(screen, (SDL_Rect){x + m, y + m, sw, h - 2 * m}, 10 * g_scale, ui_map(screen, accentPal_sdl(c->rgb)));

    const int rx = x + sw + 2 * m, rw = x + w - m - rx, rh = 44 * g_scale, pad = 14 * g_scale;
    ui_fillRoundRect(screen, (SDL_Rect){rx, y + m, rw, rh}, 10 * g_scale, ui_map(screen, accentPal_sdl(saved)));
    accentPal_text(screen, font, "Selected row", white, rx + pad, y + m + rh / 2, rw / 2, false);
    char text[32];
    snprintf(text, sizeof(text), "#%06X", (unsigned int)saved);
    accentPal_text(screen, font, text, white, rx + rw - pad, y + m + rh / 2, rw / 2, true);

    const int y2 = y + 83 * g_scale;
    accentPal_text(screen, font, "Text", accentPal_sdl(pal[1]), rx + pad, y2, rw / 4, false);
    if (saved == c->rgb)
        snprintf(text, sizeof(text), "Readable");
    else
        snprintf(text, sizeof(text), "Too %s, saved %s", accentPal_tooLight(c->rgb) ? "light" : "dark",
                 accentPal_tooLight(c->rgb) ? "darker" : "lighter");
    accentPal_text(screen, font, text, saved == c->rgb ? grey : (SDL_Color){255, 190, 90}, rx + rw - pad, y2, rw * 3 / 4, true);
}

void theme_renderAccentFineTune(SDL_Surface *screen, List *list, const AccentCustom *c)
{
    // No row of a list scrolls here (as theme_renderTiles)
    theme_listValueScrolling = false;

    SDL_Rect area = {0, 60 * g_scale, 640 * g_scale, 360 * g_scale};
    SDL_Rect pos = area;
    SDL_BlitSurface(theme_background(), &area, screen, &pos);

    accentFt_sample(screen, c);
    for (int i = 0; i < list->item_count; i++)
        accentFt_bar(screen, c, i, list->items[i].label, i == list->active_pos);
}

#endif // TWEAKS_ACCENT_FINETUNE_RENDER_H__
