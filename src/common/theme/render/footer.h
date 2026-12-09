#ifndef RENDER_FOOTER_H__
#define RENDER_FOOTER_H__

#include <stdbool.h>
#include <unistd.h>

#include "theme/background.h"
#include "theme/config.h"
#include "theme/resources.h"

// Unified look: SELECT drawn as a pill (rounded ends, the theme's selection
// colour) with the word in it. The test (test_footer_layout) defines both
// hooks: its SDL stubs draw nothing.
#ifndef FOOTER_FILL_PILL
#include "./unified.h"
#define FOOTER_FILL_PILL(screen, rect) \
    ui_fillRoundRect((screen), (rect), (rect).h / 2, ui_map((screen), ui_accent()))
#endif
// The page pill: "<" and ">" drawn in it, in FOOTER_ON_ACCENT's colour.
#ifndef FOOTER_DRAW_CHEVRON
#include "./unified.h"
#define FOOTER_DRAW_CHEVRON(screen, x, cy, half, dir) \
    ui_drawChevron((screen), (x), (cy), (half), (dir), ui_map((screen), FOOTER_ON_ACCENT()))
#endif
// What is written on the pills: white, dark on a light selection colour.
#ifndef FOOTER_ON_ACCENT
#include "./unified.h"
#define FOOTER_ON_ACCENT() ui_onAccent()
#endif
#ifndef FOOTER_PILL_FONT
// The theme's hint font, smaller, to fit the pill; the hint font itself
// when it can't be opened.
static TTF_Font *_footer_pillFont(void)
{
    static bool tried = false;
    static TTF_Font *font = NULL;
    if (!tried) {
        tried = true;
        font = theme_loadFont(theme()->path, theme()->hint.font, 18.0 * g_scale);
    }
    return font ? font : resource_getFont(HINT);
}
#define FOOTER_PILL_FONT() _footer_pillFont()
#endif

// Footer layout, shared with Open MainUI 1.0.10 (Tweaks > Look and
// feel > Button hints at the bottom). Classic: hints A then B from the left, page number on the
// right. Alternative, when this flag exists: page number on the left, hints
// in button order, B then A, ending on the right.
#ifndef FOOTER_ALT_LAYOUT_FLAG
#define FOOTER_ALT_LAYOUT_FLAG "/mnt/SDCARD/.tmp_update/config/.mainuiFooterAltLayout"
#endif

// -1: not read yet. Read once per process; Tweaks sets it when it changes.
static int _footer_alt_layout = -1;

bool theme_footerAltLayout(void)
{
    if (_footer_alt_layout < 0)
        _footer_alt_layout = access(FOOTER_ALT_LAYOUT_FLAG, F_OK) == 0;
    return _footer_alt_layout == 1;
}

void theme_footerSetAltLayout(bool alt)
{
    _footer_alt_layout = alt ? 1 : 0;
}

// Cached hint label surfaces to avoid TTF_RenderUTF8_Blended every frame
static SDL_Surface *_cached_label_a = NULL;
static SDL_Surface *_cached_label_b = NULL;
static char _cached_label_a_str[STR_MAX] = "";
static char _cached_label_b_str[STR_MAX] = "";
static SDL_Surface *_cached_label_x = NULL;
static char _cached_label_x_str[STR_MAX] = "";
// The page number's side of the footer kept free of the SELECT hint: its
// margin (20) and room for "99/99".
#define FOOTER_STATUS_ROOM 100
static SDL_Surface *_cached_label_select = NULL;
static char _cached_label_select_str[STR_MAX] = "";
static SDL_Surface *_cached_select_word = NULL;

void theme_renderStandardHint_cleanup(void)
{
    if (_cached_label_a) {
        SDL_FreeSurface(_cached_label_a);
        _cached_label_a = NULL;
    }
    if (_cached_label_b) {
        SDL_FreeSurface(_cached_label_b);
        _cached_label_b = NULL;
    }
    if (_cached_label_x) {
        SDL_FreeSurface(_cached_label_x);
        _cached_label_x = NULL;
    }
    if (_cached_label_select) {
        SDL_FreeSurface(_cached_label_select);
        _cached_label_select = NULL;
    }
    if (_cached_select_word) {
        SDL_FreeSurface(_cached_select_word);
        _cached_select_word = NULL;
    }
    _cached_label_a_str[0] = '\0';
    _cached_label_b_str[0] = '\0';
    _cached_label_x_str[0] = '\0';
    _cached_label_select_str[0] = '\0';
}

static SDL_Surface *_footer_hintLabel(SDL_Surface **cache, char *cache_str,
                                      const char *str)
{
    if (strcmp(str, cache_str) != 0) {
        if (*cache)
            SDL_FreeSurface(*cache);
        TTF_Font *font_hint = resource_getFont(HINT);
        *cache = TTF_RenderUTF8_Blended(font_hint, str, theme()->hint.color);
        strncpy(cache_str, str, STR_MAX - 1);
        cache_str[STR_MAX - 1] = '\0';
    }
    return *cache;
}

// Button icon, 5 px, label: the width _footer_drawHint draws.
static int _footer_hintWidth(SDL_Surface *button, SDL_Surface *label)
{
    return (button ? button->w + 5 : 0) + (label ? label->w : 0);
}

static void _footer_drawHint(SDL_Surface *screen, SDL_Surface *button,
                             SDL_Surface *label, int x)
{
    if (button) {
        SDL_Rect button_rect = {x, 450.0 * g_scale - button->h / 2, 0, 0};
        SDL_BlitSurface(button, NULL, screen, &button_rect);
        x += button->w + 5;
    }
    if (label) {
        SDL_Rect label_rect = {x, 449.0 * g_scale - label->h / 2, 0, 0};
        SDL_BlitSurface(label, NULL, screen, &label_rect);
    }
}

// The SELECT pill: the word, white, 8 px in from each rounded end.
#define FOOTER_PILL_PAD 8
#define FOOTER_PILL_GAP 6
static SDL_Surface *_footer_selectWord(void)
{
    if (_cached_select_word == NULL)
        _cached_select_word = TTF_RenderUTF8_Blended(FOOTER_PILL_FONT(), "SELECT",
                                                     FOOTER_ON_ACCENT());
    return _cached_select_word;
}

// Half the height a text is drawn at, measured on its letters: the rows
// from the first to the last with ink (alpha over half). The font's box
// puts an italic's capitals low (more room above them than under them);
// without pixels to read, the box.
static int _footer_inkMiddle(SDL_Surface *s)
{
    if (!s->pixels || !s->format || s->format->BytesPerPixel != 4 || !s->format->Amask)
        return s->h / 2;
    int top = -1, bottom = -1;
    for (int y = 0; y < s->h; y++) {
        const Uint32 *row = (const Uint32 *)((const Uint8 *)s->pixels + y * s->pitch);
        for (int x = 0; x < s->w; x++) {
            if (((row[x] & s->format->Amask) >> s->format->Ashift) > 127) {
                if (top < 0)
                    top = y;
                bottom = y;
                break;
            }
        }
    }
    return top < 0 ? s->h / 2 : (top + bottom + 1) / 2;
}

static int _footer_selectWidth(SDL_Surface *word, SDL_Surface *label)
{
    return (word ? word->w + 2 * FOOTER_PILL_PAD * g_scale + FOOTER_PILL_GAP * g_scale : 0) +
           (label ? label->w : 0);
}

static void _footer_drawSelect(SDL_Surface *screen, SDL_Surface *word,
                               SDL_Surface *label, int x)
{
    if (word) {
        int h = 28.0 * g_scale;
        SDL_Rect pill = {x, 450.0 * g_scale - h / 2, word->w + 2 * FOOTER_PILL_PAD * g_scale, h};
        FOOTER_FILL_PILL(screen, pill);
        SDL_Rect word_rect = {x + FOOTER_PILL_PAD * g_scale, 450.0 * g_scale - _footer_inkMiddle(word), 0, 0};
        SDL_BlitSurface(word, NULL, screen, &word_rect);
        x += pill.w + FOOTER_PILL_GAP * g_scale;
    }
    if (label) {
        SDL_Rect label_rect = {x, 449.0 * g_scale - label->h / 2, 0, 0};
        SDL_BlitSurface(label, NULL, screen, &label_rect);
    }
}

// The page pill: "< >" in a pill as wide as it is tall plus 12 px, like
// the LEFT/RIGHT hint of Themes and Activity Tracker, then the label (PAGE).
#define FOOTER_NAV_PILL_W 40
static int _footer_navWidth(SDL_Surface *label)
{
    return FOOTER_NAV_PILL_W * g_scale + FOOTER_PILL_GAP * g_scale + (label ? label->w : 0);
}

static void _footer_drawNav(SDL_Surface *screen, SDL_Surface *label, int x)
{
    int h = 28.0 * g_scale;
    int cy = 450.0 * g_scale;
    SDL_Rect pill = {x, cy - h / 2, FOOTER_NAV_PILL_W * g_scale, h};
    FOOTER_FILL_PILL(screen, pill);
    int half = 6.0 * g_scale;
    FOOTER_DRAW_CHEVRON(screen, x + 17.0 * g_scale, cy, half, -1); // open side at 17
    FOOTER_DRAW_CHEVRON(screen, x + 28.0 * g_scale, cy, half, 1); // tip at 28
    if (label) {
        SDL_Rect label_rect = {x + pill.w + FOOTER_PILL_GAP * g_scale, 449.0 * g_scale - label->h / 2, 0, 0};
        SDL_BlitSurface(label, NULL, screen, &label_rect);
    }
}

// A, B, an optional X hint (btn_x_str NULL: none) and an optional SELECT
// hint (select_str NULL: none), or with nav the page pill instead of SELECT
// ("< >", then select_str). In the alternative layout they go right to
// left from A, otherwise left to right. Themes have no SELECT button image:
// it is drawn as a pill in the theme's selection colour with SELECT in it,
// then the label (INFO) in the hint font and colour; left out when the
// theme hides the hint labels.
static void _footer_renderHints(SDL_Surface *screen, const char *btn_a_str,
                                const char *btn_b_str, const char *btn_x_str,
                                const char *select_str, bool nav)
{
    char label_a_str[STR_MAX] = " ", label_b_str[STR_MAX] = " ", label_x_str[STR_MAX] = " ";

    if (!theme()->hideLabels.hints) {
        if (btn_a_str != NULL)
            strncpy(label_a_str, btn_a_str, STR_MAX - 1);
        if (btn_b_str != NULL)
            strncpy(label_b_str, btn_b_str, STR_MAX - 1);
        if (btn_x_str != NULL)
            strncpy(label_x_str, btn_x_str, STR_MAX - 1);
    }

    bool show_b = btn_b_str != NULL && label_b_str[0] != '\0';
    SDL_Surface *button_x = btn_x_str != NULL ? resource_getSurface(BUTTON_X) : NULL;
    bool show_x = button_x != NULL && label_x_str[0] != '\0';
    char label_select_str[STR_MAX] = "";
    if (select_str != NULL && select_str[0] != '\0' && !theme()->hideLabels.hints)
        snprintf(label_select_str, sizeof(label_select_str), "%s", select_str);
    bool show_select = label_select_str[0] != '\0';

    SDL_Surface *button_a = resource_getSurface(BUTTON_A);
    SDL_Surface *label_a = _footer_hintLabel(&_cached_label_a, _cached_label_a_str, label_a_str);
    SDL_Surface *button_b = show_b ? resource_getSurface(BUTTON_B) : NULL;
    SDL_Surface *label_b = show_b ? _footer_hintLabel(&_cached_label_b, _cached_label_b_str, label_b_str) : NULL;
    SDL_Surface *label_x = show_x ? _footer_hintLabel(&_cached_label_x, _cached_label_x_str, label_x_str) : NULL;
    SDL_Surface *label_select =
        show_select ? _footer_hintLabel(&_cached_label_select, _cached_label_select_str, label_select_str) : NULL;
    SDL_Surface *select_word = show_select && !nav ? _footer_selectWord() : NULL;
    int width_select = !show_select ? 0 : nav ? _footer_navWidth(label_select)
                                              : _footer_selectWidth(select_word, label_select);

    int gap = 30.0 * g_scale; // between two hints
    int width_a = _footer_hintWidth(button_a, label_a);
    int width_b = show_b ? _footer_hintWidth(button_b, label_b) : 0;

    if (theme_footerAltLayout()) {
        int x_a = 620.0 * g_scale - width_a;
        _footer_drawHint(screen, button_a, label_a, x_a);
        int x_next = x_a;
        if (show_b) {
            x_next -= gap + width_b;
            _footer_drawHint(screen, button_b, label_b, x_next);
        }
        if (show_x) {
            x_next -= gap + _footer_hintWidth(button_x, label_x);
            _footer_drawHint(screen, button_x, label_x, x_next);
        }
        // Only where it leaves room for the page number on the left (a long
        // translation of SELECT or BACK, a big theme font): left out else.
        if (show_select && label_select &&
            x_next - gap - width_select >= FOOTER_STATUS_ROOM * g_scale) {
            if (nav)
                _footer_drawNav(screen, label_select, x_next - gap - width_select);
            else
                _footer_drawSelect(screen, select_word, label_select, x_next - gap - width_select);
        }
        return;
    }

    int x_a = 20.0 * g_scale;
    _footer_drawHint(screen, button_a, label_a, x_a);
    int x_next = x_a + width_a + (label_a ? gap : 0);
    if (show_b) {
        _footer_drawHint(screen, button_b, label_b, x_next);
        x_next += width_b + gap;
    }
    if (show_x) {
        _footer_drawHint(screen, button_x, label_x, x_next);
        x_next += _footer_hintWidth(button_x, label_x) + gap;
    }
    // Only where it leaves room for the page number on the right.
    if (show_select && label_select &&
        x_next + width_select <= (640 - FOOTER_STATUS_ROOM) * g_scale) {
        if (nav)
            _footer_drawNav(screen, label_select, x_next);
        else
            _footer_drawSelect(screen, select_word, label_select, x_next);
    }
}

void theme_renderStandardHintX(SDL_Surface *screen, const char *btn_a_str,
                               const char *btn_b_str, const char *btn_x_str)
{
    _footer_renderHints(screen, btn_a_str, btn_b_str, btn_x_str, NULL, false);
}

// A and B, then "[SELECT] <select_str>" (NULL or empty: A and B only).
void theme_renderStandardHintSelect(SDL_Surface *screen, const char *btn_a_str,
                                    const char *btn_b_str, const char *select_str)
{
    _footer_renderHints(screen, btn_a_str, btn_b_str, NULL, select_str, false);
}

// A and B, then "< > <nav_str>": pages also turned with LEFT/RIGHT (the
// Info panel's pages: Quick Guide). Left out where it does not fit.
void theme_renderStandardHintNav(SDL_Surface *screen, const char *btn_a_str,
                                 const char *btn_b_str, const char *nav_str)
{
    _footer_renderHints(screen, btn_a_str, btn_b_str, NULL, nav_str, true);
}

void theme_renderStandardHint(SDL_Surface *screen, const char *btn_a_str,
                              const char *btn_b_str)
{
    theme_renderStandardHintX(screen, btn_a_str, btn_b_str, NULL);
}

// A list's preview-bg.png taller than the list (Silky RedOnion's runs on
// beneath Open MainUI's footer): the list sets this, and the footer draws
// the rest of the picture between the background and its bar, as Open
// MainUI does. The list cuts it at its bottom (render/list.h).
static bool footer_preview_bg = false;

// The part of that picture inside area (screen coordinates), over the
// background just put back there; nothing without one.
static void footer_previewBgUnder(SDL_Surface *screen, SDL_Rect area)
{
    if (!footer_preview_bg)
        return;
    SDL_Surface *preview_bg = resource_getSurface(PREVIEW_BG);
    if (preview_bg == NULL)
        return;
    int left = g_display.width - preview_bg->w, top = 60.0 * g_scale;
    int x0 = area.x > left ? area.x : left;
    int y0 = area.y > top ? area.y : top;
    int x1 = area.x + area.w < left + preview_bg->w ? area.x + area.w : left + preview_bg->w;
    int y1 = area.y + area.h < top + preview_bg->h ? area.y + area.h : top + preview_bg->h;
    if (x1 <= x0 || y1 <= y0)
        return;
    SDL_Rect src = {x0 - left, y0 - top, x1 - x0, y1 - y0};
    SDL_Rect dst = {x0, y0, 0, 0};
    SDL_BlitSurface(preview_bg, &src, screen, &dst);
}

void theme_renderFooter(SDL_Surface *screen)
{
    int footer_height = 60.0 * g_scale;
    SDL_Rect footer_rect = {0, g_display.height - footer_height, g_display.width, footer_height};
    SDL_BlitSurface(theme_background(), &footer_rect, screen, &footer_rect);
    footer_previewBgUnder(screen, footer_rect);
    SDL_BlitSurface(resource_getSurface(BG_FOOTER), NULL, screen, &footer_rect);
}

static int old_status_width = -1;
static int old_status_x = 0;
static bool old_status_alt = false;

static SDL_Surface *_footer_current_cache = NULL;
static SDL_Surface *_footer_total_cache = NULL;
static int _footer_current_num = -1;
static int _footer_total_num = -1;

void theme_renderFooterStatus(SDL_Surface *screen, int current_num,
                              int total_num)
{
    bool alt = theme_footerAltLayout();

    // Clear the previous number, only where it was drawn in this layout: after
    // a layout change the whole footer has been redrawn, and the old place now
    // holds hints.
    if (old_status_width != -1 && old_status_alt == alt) {
        SDL_Rect status_pos = theme_scaleRect((SDL_Rect){0, 420, 0, 60});
        status_pos.x = old_status_x;
        status_pos.w = old_status_width;

        SDL_Rect status_size = {status_pos.x, 0, old_status_width, 60.0 * g_scale};

        SDL_Rect status_area = status_pos;
        SDL_BlitSurface(theme_background(), &status_pos, screen, &status_pos);
        footer_previewBgUnder(screen, status_area);
        status_pos = status_area;
        SDL_BlitSurface(resource_getSurface(BG_FOOTER), &status_size, screen, &status_pos);
    }

    TTF_Font *font_hint = resource_getFont(HINT);

    if (total_num == 0)
        current_num = 0;

    // Cache current number surface — only re-render when value changes
    if (current_num != _footer_current_num) {
        if (_footer_current_cache)
            SDL_FreeSurface(_footer_current_cache);
        char current_str[16];
        snprintf(current_str, sizeof(current_str), "%d/", current_num);
        _footer_current_cache = TTF_RenderUTF8_Blended(font_hint, current_str, theme()->currentpage.color);
        _footer_current_num = current_num;
    }

    // Cache total number surface — only re-render when value changes
    if (total_num != _footer_total_num) {
        if (_footer_total_cache)
            SDL_FreeSurface(_footer_total_cache);
        char total_str[16];
        snprintf(total_str, sizeof(total_str), "%d", total_num);
        _footer_total_cache = TTF_RenderUTF8_Blended(font_hint, total_str, theme()->total.color);
        _footer_total_num = total_num;
    }

    if (_footer_total_cache) {
        int current_w = _footer_current_cache ? _footer_current_cache->w : 0;
        int current_x = alt ? (int)(20.0 * g_scale)
                            : (int)(620.0 * g_scale) - _footer_total_cache->w - current_w;
        SDL_Rect total_rect = {current_x + current_w, (int)(449.0 * g_scale) - _footer_total_cache->h / 2, 0, 0};

        SDL_BlitSurface(_footer_total_cache, NULL, screen, &total_rect);
        if (_footer_current_cache) {
            SDL_Rect current_rect = {current_x, (int)(449.0 * g_scale) - _footer_current_cache->h / 2, 0, 0};
            old_status_width = _footer_total_cache->w + current_w;
            old_status_x = current_x;
            old_status_alt = alt;
            SDL_BlitSurface(_footer_current_cache, NULL, screen, &current_rect);
        }
    }
}

void theme_renderListFooter(SDL_Surface *screen, int current_num, int total_num,
                            const char *label_a_str, const char *label_b_str)
{
    theme_renderFooter(screen);
    theme_renderStandardHint(screen, label_a_str, label_b_str);
    theme_renderFooterStatus(screen, current_num, total_num);
}

#endif // RENDER_FOOTER_H__
