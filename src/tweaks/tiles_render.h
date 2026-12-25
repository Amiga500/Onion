#ifndef TWEAKS_TILES_RENDER_H__
#define TWEAKS_TILES_RENDER_H__

#include "components/list.h"
#include "theme/render/theme_panel.h"
#include "theme/theme.h"

#include "./simple_mode.h"

// The tiles page (simple_mode.h): rows of three tiles over the theme's
// background, each with its big line icon (res/tile, 56 px), its name and
// a line on what it holds. The selected tile is filled with the accent, as
// the selected row of a list; the others are a little lighter than the
// background (darker on a light theme). A theme may have its own pictures
// for both (theme_panel.h): the text on them is in the list's colour.
#define TILE_W 196
#define TILE_H 160
#define TILE_GAP 12
#define TILE_TOP 76

static SDL_Color tiles_panelColour(void)
{
    SDL_Color m = ui_listBackgroundMean();
    if (ui_darkList())
        return (SDL_Color){m.r + (255 - m.r) * 8 / 100, m.g + (255 - m.g) * 8 / 100,
                           m.b + (255 - m.b) * 8 / 100};
    return (SDL_Color){m.r * 92 / 100, m.g * 92 / 100, m.b * 92 / 100};
}

// The theme's picture of a tile, NULL to draw it: only with both of them,
// at a tile's size.
static SDL_Surface *tiles_picture(bool selected, int w, int h)
{
    static bool loaded = false;
    static SDL_Surface *pics[2] = {NULL, NULL};
    if (!loaded) {
        loaded = true;
        pics[0] = themePanel_load("extra/tweaks-tile-n");
        pics[1] = themePanel_load("extra/tweaks-tile-f");
        for (int i = 0; i < 2; i++) {
            if (pics[i] != NULL && abs(pics[i]->w - w) <= 1 && abs(pics[i]->h - h) <= 1)
                continue;
            SDL_FreeSurface(pics[0]);
            SDL_FreeSurface(pics[1]);
            pics[0] = pics[1] = NULL;
            break;
        }
    }
    return pics[selected ? 1 : 0];
}

static int tiles_textWidth(const char *text, void *font)
{
    int w = 0;
    return TTF_SizeUTF8((TTF_Font *)font, text, &w, NULL) == 0 ? w : -1;
}

static void tiles_text(SDL_Surface *screen, TTF_Font *font, const char *text,
                       SDL_Color fg, int cx, int cy, int max_w)
{
    if (font == NULL || text == NULL || text[0] == '\0')
        return;
    // Too wide for the tile with this theme's font: shortened with "..."
    // (it was cut at the edge, review)
    char fit[STR_MAX];
    snprintf(fit, sizeof(fit), "%s", text);
    tiles_shorten(fit, sizeof(fit), max_w, tiles_textWidth, font);
    SDL_Surface *s = TTF_RenderUTF8_Blended(font, fit, fg);
    if (s == NULL)
        return;
    SDL_Rect src = {0, 0, s->w > max_w ? max_w : s->w, s->h};
    SDL_Rect dst = {cx - src.w / 2, cy - s->h / 2, 0, 0};
    SDL_BlitSurface(s, &src, screen, &dst);
    SDL_FreeSurface(s);
}

// moved_from: only the selection moved since the last time, from this tile;
// -1 draws the whole page (tiles_redrawn). Every tile at every move was
// slow with see-through pictures.
void theme_renderTiles(SDL_Surface *screen, List *list, int moved_from)
{
    // No row of a list scrolls here: the main loop would draw one
    // over the tiles (tweaks.c, theme_renderListActiveRow)
    theme_listValueScrolling = false;

    SDL_Rect area = {0, 60 * g_scale, 640 * g_scale, 360 * g_scale};
    SDL_Rect pos = area;
    if (moved_from < 0)
        SDL_BlitSurface(theme_background(), &area, screen, &pos);

    const int tw = TILE_W * g_scale, th = TILE_H * g_scale, gap = TILE_GAP * g_scale;
    const int x0 = (640 * g_scale - TILES_COLS * tw - (TILES_COLS - 1) * gap) / 2;
    const int y0 = TILE_TOP * g_scale;
    for (int i = 0; moved_from >= 0 && i < list->item_count; i++) {
        if (!tiles_redrawn(i, list->active_pos, moved_from))
            continue;
        // half the gap around it, for a picture a pixel larger
        SDL_Rect under = {x0 + (i % TILES_COLS) * (tw + gap) - gap / 2,
                          y0 + (i / TILES_COLS) * (th + gap) - gap / 2, tw + gap, th + gap};
        SDL_Rect at = under;
        SDL_BlitSurface(theme_background(), &under, screen, &at);
    }
    const Uint32 panel = ui_map(screen, tiles_panelColour());
    const Uint32 accent = ui_map(screen, ui_accent());
    TTF_Font *name_font = resource_getFont(LIST);
    TTF_Font *desc_font = _theme_listDescFont();

    for (int i = 0; i < list->item_count; i++) {
        ListItem *item = &list->items[i];
        if (!tiles_redrawn(i, list->active_pos, moved_from))
            continue;
        bool selected = i == list->active_pos;
        SDL_Rect r = {x0 + (i % TILES_COLS) * (tw + gap), y0 + (i / TILES_COLS) * (th + gap), tw, th};
        SDL_Surface *pic = tiles_picture(selected, tw, th);
        if (pic != NULL) {
            SDL_Rect at = r;
            SDL_BlitSurface(pic, NULL, screen, &at);
        }
        else
            ui_fillRoundRect(screen, r, 14 * g_scale, selected ? accent : panel);
        // on the accent the colour that stands out on it, on a picture the
        // list's
        const bool on_accent = selected && pic == NULL;

        if (item->icon_ptr != NULL) {
            // On the selected tile the colour of its text: the tile is
            // always filled with the accent, even with a theme whose
            // selection picture is see-through (ui_onSelection gives the
            // list's colour there, review)
            SDL_Surface *icon = ui_tinted((SDL_Surface *)item->icon_ptr,
                                          on_accent ? ui_onAccent() : ui_iconColour(false));
            if (icon != NULL && icon->w > 1) {
                SDL_Rect ir = {r.x + (tw - icon->w) / 2, r.y + 22 * g_scale, 0, 0};
                SDL_BlitSurface(icon, NULL, screen, &ir);
            }
        }
        SDL_Color fg = on_accent ? ui_onAccent() : ui_listText();
        SDL_Color fg2 = on_accent ? ui_onAccent() : (pic != NULL ? ui_listText() : ui_secondary());
        tiles_text(screen, name_font, item->label, fg, r.x + tw / 2, r.y + 104 * g_scale, tw - 12 * g_scale);
        tiles_text(screen, desc_font, item->description, fg2, r.x + tw / 2, r.y + 134 * g_scale, tw - 12 * g_scale);
    }
}

#endif // TWEAKS_TILES_RENDER_H__
