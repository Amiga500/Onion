#ifndef PROMPT_CARDS_RENDER_H__
#define PROMPT_CARDS_RENDER_H__

#include "../tweaks/tiles_render.h"
#include "./prompt_cards.h"

// The cards of prompt_cards.h, drawn as Tweaks' tiles: the one selected in
// the accent
#define CARD_W 296
#define CARD_H 260
#define CARD_TOP 80
#define CARD_WIDE_H 56

static TTF_Font *cards_font(int size, TTF_Font **font)
{
    if (*font == NULL)
        *font = theme_loadFont(theme()->path, theme()->title.font, size);
    return *font != NULL ? *font : resource_getFont(TITLE);
}

static void prompt_renderCards(SDL_Surface *screen, const PromptCard *cards, const char *below, int pos)
{
    static TTF_Font *large_font = NULL, *note_font = NULL;
    TTF_Font *large = cards_font(50, &large_font), *note = cards_font(20, &note_font);
    TTF_Font *name = resource_getFont(TITLE);
    const int gap = TILE_GAP * g_scale, w = CARD_W * g_scale, h = CARD_H * g_scale, wide = 2 * w + gap;
    const int x0 = (640 * g_scale - wide) / 2, y0 = CARD_TOP * g_scale;
    const Uint32 panel = ui_map(screen, tiles_panelColour()), accent = ui_map(screen, ui_accent());

    theme_listValueScrolling = false; // no row of a list scrolls here
    SDL_Rect area = {0, 60 * g_scale, 640 * g_scale, 360 * g_scale}, at = area;
    SDL_BlitSurface(theme_background(), &area, screen, &at);

    for (int i = 0; i < PROMPT_CARDS; i++) {
        const SDL_Rect r = {x0 + i * (w + gap), y0, w, h};
        const SDL_Color fg = i == pos ? ui_onAccent() : ui_listText(), fg2 = i == pos ? ui_onAccent() : ui_secondary();
        const int cx = r.x + w / 2, max_w = w - 24 * g_scale;
        ui_fillRoundRect(screen, r, 14 * g_scale, i == pos ? accent : panel);
        tiles_text(screen, name, cards[i].name, fg, cx, r.y + 42 * g_scale, max_w);
        tiles_text(screen, large, cards[i].large, fg, cx, r.y + 112 * g_scale, max_w);
        char line[2][128];
        prompt_cardWrap(cards[i].note, line, max_w, tiles_textWidth, note);
        tiles_text(screen, note, line[0], fg2, cx, r.y + (line[1][0] ? 184 : 198) * g_scale, max_w);
        tiles_text(screen, note, line[1], fg2, cx, r.y + 212 * g_scale, max_w);
    }
    const SDL_Rect r = {x0, y0 + h + gap, wide, CARD_WIDE_H * g_scale};
    ui_fillRoundRect(screen, r, 14 * g_scale, pos == PROMPT_CARDS ? accent : panel);
    tiles_text(screen, name, below, pos == PROMPT_CARDS ? ui_onAccent() : ui_listText(), r.x + wide / 2, r.y + r.h / 2,
               wide - 24 * g_scale);
}

#endif // PROMPT_CARDS_RENDER_H__
