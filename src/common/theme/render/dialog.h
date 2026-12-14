#ifndef THEME_RENDER_DIALOG_H__
#define THEME_RENDER_DIALOG_H__

#include "theme/config.h"
#include "theme/resources.h"
#include "utils/surfaceSetAlpha.h"

#include "./dialog_width.h"
#include "./icon_box.h"
#include "./progress_dot.h"
#include "./textbox.h"
#include "./unified.h"

#define DIALOG_WIDTH 450
#define DIALOG_LINE_HEIGHT 30
#define DIALOG_BOX_WIDTH 500
#define DIALOG_PADDING 24

/* The width theme_renderDialog gives its message's lines: a caller that
 * breaks a long line itself (Kids Mode's "Start over?") measures against it. */
static inline int theme_dialogTextWidth(void)
{
    return (int)(DIALOG_BOX_WIDTH * g_scale) - 2 * (int)(DIALOG_PADDING * g_scale);
}

static int dialog_progress = 0;
// theme_renderDialogBusy(): room for the dots under the text, and where
// their middle went
static int _dialog_dots_room = 0;
static int _dialog_dots_y = 0;

// Cached dialog surfaces to avoid per-call allocation
static SDL_Surface *_dialog_transparent_bg = NULL;
static SDL_Surface *_dialog_label_ok = NULL;
static SDL_Surface *_dialog_label_cancel = NULL;

void theme_renderDialog_cleanup(void)
{
    if (_dialog_transparent_bg) {
        SDL_FreeSurface(_dialog_transparent_bg);
        _dialog_transparent_bg = NULL;
    }
    if (_dialog_label_ok) {
        SDL_FreeSurface(_dialog_label_ok);
        _dialog_label_ok = NULL;
    }
    if (_dialog_label_cancel) {
        SDL_FreeSurface(_dialog_label_cancel);
        _dialog_label_cancel = NULL;
    }
}

/* One button of a dialog: a rounded box with the theme's button image and
 * its word. Both look the same, a thin white outline: the safe one (B) had
 * a thicker outline and a lighter fill and looked selected, though A and B
 * are pressed, not chosen (zazzagone). The colour is in the key icons. */
/* The visible part of a key icon (icon_box.h), worked out once per icon */
static IconBox _dialog_iconBox(SDL_Surface *icon)
{
    static SDL_Surface *seen[2] = {NULL, NULL};
    static IconBox boxes[2];
    for (int i = 0; i < 2; i++)
        if (seen[i] == icon)
            return boxes[i];
    IconBox b = {0, 0, icon->w, icon->h};
    if (icon->format->BytesPerPixel == 4 && icon->format->Amask) {
        if (SDL_MUSTLOCK(icon))
            SDL_LockSurface(icon);
        b = icon_visibleBox((const uint32_t *)icon->pixels, icon->w, icon->h,
                            icon->pitch / 4, icon->format->Amask);
        if (SDL_MUSTLOCK(icon))
            SDL_UnlockSurface(icon);
    }
    int slot = seen[0] == NULL ? 0 : 1;
    seen[slot] = icon;
    boxes[slot] = b;
    return b;
}

/* A key drawn by the dialog when the theme's icon is hidden, missing or
 * does not fit: its letter in a disc of the accent colour, as the footer's
 * SELECT pill, drawn on the button at x (left edge), cy (middle). */
static void _dialog_drawKey(SDL_Surface *screen, const char *key, int x, int cy, int d)
{
    static TTF_Font *font = NULL;
    if (font == NULL)
        font = theme_loadFont(theme()->path, theme()->hint.font, 16);
    TTF_Font *f = font ? font : resource_getReadableHintFont();
    ui_fillRoundRect(screen, (SDL_Rect){x, cy - d / 2, d, d}, d / 2, ui_map(screen, ui_accent()));
    SDL_Surface *letter = f ? TTF_RenderUTF8_Blended(f, key, ui_onAccent()) : NULL;
    if (letter) {
        SDL_Rect lr = {x + (d - letter->w) / 2, cy - letter->h / 2};
        SDL_BlitSurface(letter, NULL, screen, &lr);
        SDL_FreeSurface(letter);
    }
}

static void _dialog_button(SDL_Surface *screen, SDL_Rect r, SDL_Surface *button,
                           SDL_Surface *label, bool safe, const char *key)
{
    (void)safe;
    int rad = 10.0 * g_scale, line = 2.0 * g_scale;
    Uint32 edge = SDL_MapRGB(screen->format, 255, 255, 255);
    Uint32 fill = SDL_MapRGB(screen->format, 46, 46, 49);
    ui_fillRoundRect(screen, r, rad, edge);
    SDL_Rect in = {r.x + line, r.y + line, r.w - 2 * line, r.h - 2 * line};
    ui_fillRoundRect(screen, in, rad - line, fill);
    int gap = 8.0 * g_scale;
    // The theme's drawing alone (its empty margins left out); a hidden,
    // missing or oversized icon: the dialog's own key.
    SDL_Rect crop = {0, 0, 0, 0};
    if (button) {
        IconBox b = _dialog_iconBox(button);
        if (icon_fitsButton(b, r.w / 3, r.h - (int)(8.0 * g_scale)))
            crop = (SDL_Rect){b.x, b.y, b.w, b.h};
        else
            button = NULL;
    }
    int key_d = (button == NULL && key != NULL) ? (int)(26.0 * g_scale) : 0;
    int icon_w = button ? crop.w : key_d;
    int w = (icon_w ? icon_w + gap : 0) + (label ? label->w : 0);
    int x = r.x + (r.w - w) / 2, cy = r.y + r.h / 2;
    if (button) {
        SDL_Rect br = {x, cy - crop.h / 2};
        SDL_BlitSurface(button, &crop, screen, &br);
    }
    else if (key_d)
        _dialog_drawKey(screen, key, x, cy, key_d);
    if (icon_w)
        x += icon_w + gap;
    if (label) {
        SDL_Rect lr = {x, cy - label->h / 2};
        SDL_BlitSurface(label, NULL, screen, &lr);
    }
}

/* The words on the dialog's buttons, in capitals as in the footer */
static SDL_Surface *_dialog_label(const char *text, SDL_Color color)
{
    char up[64];
    int n = 0;
    for (; text[n] && n < 63; n++)
        up[n] = (text[n] >= 'a' && text[n] <= 'z') ? text[n] - 32 : text[n];
    up[n] = '\0';
    return TTF_RenderUTF8_Blended(resource_getReadableHintFont(), up, color);
}

// The next dialog's message wrapped to the window's width (an info note
// written in short lines), see theme_renderDialogWrapped.
static bool _dialog_wrap = false;

// The next dialog's button words and message height, see
// theme_renderDialogAsk (NULL: OK and CANCEL, 5 lines).
static const char *_dialog_word_a = NULL;
static const char *_dialog_word_b = NULL;
static int _dialog_lines = 5;
// The next dialog has A's button alone (theme_renderDialogNote).
static bool _dialog_a_only = false;

void theme_renderDialog(SDL_Surface *screen, const char *title_str, const char *message_str, bool show_hint)
{
    // Cache transparent background — avoids CreateRGBSurface+FillRect+FreeSurface per call
    if (_dialog_transparent_bg == NULL) {
        _dialog_transparent_bg = SDL_CreateRGBSurface(0, g_display.width, g_display.height, 32, 0x00FF0000, 0x0000FF00, 0x000000FF, 0xFF000000);
        SDL_FillRect(_dialog_transparent_bg, NULL, /* 66% black */ 0xAA000000);
    }
    SDL_BlitSurface(_dialog_transparent_bg, NULL, screen, NULL);

    /* New look: a box in the middle, as tall as its text. The title in
     * capitals on the left, the message under it in light grey, and, when
     * the dialog asks something, two buttons: B (safe, already chosen) on
     * the left, A (the action) on the right. */
    int pad = DIALOG_PADDING * g_scale, box_w = DIALOG_BOX_WIDTH * g_scale, btn_h = 46.0 * g_scale;
    int inner_w = theme_dialogTextWidth();

    char title_up[STR_MAX], title_page[STR_MAX];
    title_str = title_str ? ui_pageTitle(title_str, title_page, sizeof(title_page)) : NULL;
    int n = 0;
    for (; title_str && title_str[n] && n < STR_MAX - 1; n++)
        title_up[n] = (title_str[n] >= 'a' && title_str[n] <= 'z') ? title_str[n] - 32 : title_str[n];
    title_up[n] = '\0';
    SDL_Surface *title = n > 0 && strcmp(title_up, " ") != 0
                             ? TTF_RenderUTF8_Blended(resource_getFont(TITLE), title_up, (SDL_Color){244, 244, 245})
                             : NULL;
    /* A title wider than the box (a reset named as in its menu, "RESET
     * RETROARCH MAIN CONFIGURATION") in a smaller size of the same font,
     * down to TEXTBOX_FIT_MIN_SIZE, not cut at the box's edge (4.5.1,
     * Amiga500). */
    if (title && title->w > inner_w) {
        // The size found is kept with its font: a progress dialog draws its
        // title again at each step, and opening fonts from the SD card each
        // time slowed it down.
        static char fit_title[STR_MAX] = "";
        static TTF_Font *fit_font = NULL;
        if (fit_font == NULL || strcmp(fit_title, title_up) != 0) {
            if (fit_font)
                TTF_CloseFont(fit_font);
            fit_font = NULL;
            fit_title[0] = '\0';
            for (int size = theme()->title.size - 1; size >= TEXTBOX_FIT_MIN_SIZE; size--) {
                TTF_Font *smaller = theme_loadFont(theme()->path, theme()->title.font, size);
                if (!smaller)
                    break;
                int w = 0;
                TTF_SizeUTF8(smaller, title_up, &w, NULL);
                if (w <= inner_w || size == TEXTBOX_FIT_MIN_SIZE) {
                    fit_font = smaller;
                    snprintf(fit_title, sizeof(fit_title), "%s", title_up);
                    break;
                }
                TTF_CloseFont(smaller);
            }
        }
        SDL_Surface *fit = fit_font ? TTF_RenderUTF8_Blended(fit_font, title_up, (SDL_Color){244, 244, 245}) : NULL;
        if (fit) {
            SDL_FreeSurface(title);
            title = fit;
        }
    }
    /* No title and no buttons (the LOADING and SAVING screens over the
     * game's picture): the message alone, centred in the box. */
    bool centred = title == NULL && !show_hint;
    // a busy dialog with no text: its dots right under the title
    bool no_text = _dialog_dots_room > 0 && (message_str == NULL || !*message_str);
    SDL_Surface *textbox =
        no_text ? NULL :
        _dialog_wrap ? theme_textboxSurfaceWrap(message_str, (SDL_Color){200, 200, 206, 0},
                                                centred ? ALIGN_CENTER : ALIGN_LEFT, inner_w,
                                                (int)(9 * DIALOG_LINE_HEIGHT * g_scale))
                     : theme_textboxSurfaceFit(message_str, (SDL_Color){200, 200, 206, 0},
                                               centred ? ALIGN_CENTER : ALIGN_LEFT, inner_w,
                                               (int)(_dialog_lines * DIALOG_LINE_HEIGHT * g_scale));
    SDL_Surface *button_a = resource_getSurface(BUTTON_A);
    SDL_Surface *button_b = resource_getSurface(BUTTON_B);
    // A theme whose key icons are hidden (transparent, or as wide as the
    // screen: Analogue, M) still gets its buttons, with drawn keys.
    bool buttons = show_hint;

    /* Without buttons the box is as wide as its title or its longest line
     * ("Done", "SAVING" were a 500 px box with one word), at least 240 px
     * (the three dots of a progress dialog, 64 px apart, stay inside it).
     * The text was fitted to the widest box, so a long one keeps it. */
    box_w = dialog_boxWidth(title ? title->w : 0, textbox ? textbox->w : 0, pad,
                            (int)(240.0 * g_scale), box_w, buttons);
    inner_w = box_w - 2 * pad;

    // An info note's title 4 px further from its text (Rob).
    int title_gap = (_dialog_wrap ? 14.0 : 10.0) * g_scale;
    int box_h = pad + (title ? title->h + title_gap : 0) + (textbox ? textbox->h : 0) +
                (buttons ? 22.0 * g_scale + btn_h : 0) + _dialog_dots_room + pad;
    SDL_Rect box = {(g_display.width - box_w) / 2, (g_display.height - box_h) / 2, box_w, box_h};
    ui_fillRoundRect(screen, box, (int)(16.0 * g_scale), SDL_MapRGB(screen->format, 46, 46, 49));

    int y = box.y + pad;
    if (title) {
        // On the left, like the text under it (an info note's title was
        // centred: Rob asked for it on the left).
        SDL_Rect r = {box.x + pad, y};
        SDL_Rect crop = {0, 0, inner_w, title->h};
        SDL_BlitSurface(title, &crop, screen, &r);
        y += title->h + title_gap;
        SDL_FreeSurface(title);
    }
    if (textbox) {
        SDL_Rect r = {box.x + pad + (centred && textbox->w < inner_w ? (inner_w - textbox->w) / 2 : 0), y};
        SDL_BlitSurface(textbox, NULL, screen, &r);
        y += textbox->h;
        SDL_FreeSurface(textbox);
    }
    _dialog_dots_y = y + _dialog_dots_room / 2;
    if (buttons) {
        y += 22.0 * g_scale;
        if (_dialog_label_ok == NULL)
            _dialog_label_ok = _dialog_label(lang_get(LANG_OK, LANG_FALLBACK_OK), (SDL_Color){244, 244, 245});
        if (_dialog_label_cancel == NULL)
            _dialog_label_cancel = _dialog_label(lang_get(LANG_CANCEL, LANG_FALLBACK_CANCEL), (SDL_Color){244, 244, 245});
        SDL_Surface *word_b = _dialog_word_b ? _dialog_label(_dialog_word_b, (SDL_Color){244, 244, 245}) : NULL;
        SDL_Surface *word_a = _dialog_word_a ? _dialog_label(_dialog_word_a, (SDL_Color){244, 244, 245}) : NULL;
        int gap = 12.0 * g_scale, bw = (inner_w - gap) / 2;
        if (!_dialog_a_only)
            _dialog_button(screen, (SDL_Rect){box.x + pad, y, bw, btn_h}, button_b, word_b ? word_b : _dialog_label_cancel, true, swapab_letter(SW_BTN_B));
        _dialog_button(screen, (SDL_Rect){dialog_buttonAX(box.x, box_w, pad, bw, gap, _dialog_a_only), y, bw, btn_h}, button_a, word_a ? word_a : _dialog_label_ok, false, swapab_letter(SW_BTN_A));
        if (word_b)
            SDL_FreeSurface(word_b);
        if (word_a)
            SDL_FreeSurface(word_a);
    }
}

/* A dialog whose message is an info note: wrapped to the window's width
 * instead of kept in the lines it was written in (Tweaks' and the prompt's
 * SELECT notes, the first-run tooltip). */
void theme_renderDialogWrapped(SDL_Surface *screen, const char *title_str, const char *message_str)
{
    _dialog_wrap = true;
    theme_renderDialog(screen, title_str, message_str, false);
    _dialog_wrap = false;
}

/* A note closed with A (All games' result in Tweaks): wrapped as an info
 * note, with A's button where a question has it, on the right, and no B
 * (Rob: "Press A to close" in the text was not like the other dialogs).
 * word_a NULL: OK. */
void theme_renderDialogNote(SDL_Surface *screen, const char *title_str, const char *message_str,
                            const char *word_a)
{
    _dialog_wrap = true;
    _dialog_a_only = true;
    _dialog_word_a = word_a;
    theme_renderDialog(screen, title_str, message_str, true);
    _dialog_wrap = false;
    _dialog_a_only = false;
    _dialog_word_a = NULL;
}

/* A notice closed with A (infoPanel --ok): its text in its lines as in
 * theme_renderDialog, A's button alone and centred, no B. */
void theme_renderDialogOk(SDL_Surface *screen, const char *title_str, const char *message_str)
{
    _dialog_a_only = true;
    theme_renderDialog(screen, title_str, message_str, true);
    _dialog_a_only = false;
}

/* A question with its own button words (prompt --dialog): B's on the
 * left, A's on the right, and room for a message of up to 9 lines (the
 * Scraper's warning before a long scraping). */
void theme_renderDialogAsk(SDL_Surface *screen, const char *title_str, const char *message_str,
                           const char *word_b, const char *word_a)
{
    _dialog_word_b = word_b;
    _dialog_word_a = word_a;
    _dialog_lines = 9;
    theme_renderDialog(screen, title_str, message_str, true);
    _dialog_word_b = NULL;
    _dialog_word_a = NULL;
    _dialog_lines = 5;
}

/* The three dots, one more at each call, their middle at y, drawn
 * (progress_dot.h): the theme's picture could be dark or empty. */
static void _dialog_dots(SDL_Surface *screen, int y)
{
    SDL_Color a = ui_accent();
    SDL_Color c = progress_dotUsesAccent(a.r, a.g, a.b) ? a : (SDL_Color){244, 244, 245};
    int d = 8.0 * g_scale;
    SDL_Rect dot_rect = {(g_display.width - d) / 2 - 32.0 * g_scale, y - d / 2, d, d};
    for (int i = 1; i <= 3; i++) {
        if (dialog_progress >= i)
            ui_fillRoundRect(screen, dot_rect, d / 2, ui_map(screen, c));
        dot_rect.x += 32.0 * g_scale;
    }

    dialog_progress = (dialog_progress + 1) % 4;
}

void theme_renderDialogProgress(SDL_Surface *screen, const char *title_str,
                                const char *message_str, bool show_hint)
{
    theme_renderDialog(screen, title_str, message_str, show_hint);
    // in the middle of the card (the screen's middle)
    _dialog_dots(screen, g_display.height / 2 + 10.0 * g_scale);
}

/* Busy dialogs (Tweaks' "Making the list...", "Applying tool...", the
 * GameSwitcher's "Saving" with no text): the dots in the box, right under
 * the text (or the title), and the box closed under them. With
 * empty lines under the text for the dots in the screen's middle, the box
 * was half the screen high (Amiga500). */
#define DIALOG_DOTS_ROOM 30.0
void theme_renderDialogBusy(SDL_Surface *screen, const char *title_str, const char *message_str)
{
    _dialog_dots_room = DIALOG_DOTS_ROOM * g_scale;
    theme_renderDialog(screen, title_str, message_str, false);
    _dialog_dots_room = 0;
    _dialog_dots(screen, _dialog_dots_y);
}

void theme_clearDialogProgress(void) { dialog_progress = 0; }

void theme_renderInfoPanel(SDL_Surface *screen, const char *title_str, const char *message_str, bool use_dialog)
{
    bool has_title = title_str != NULL && title_str[0] != '\0';
    bool has_message = message_str != NULL && message_str[0] != '\0';

    if (use_dialog) {
        theme_renderDialog(screen, has_title ? title_str : " ", has_message ? message_str : " ", false);
        return;
    }

    theme_renderHeader(screen, has_title ? title_str : NULL, false);

    if (has_message) {
        SDL_Surface *message = NULL;
        char message_newline[4096];
        strncpy(message_newline, message_str, sizeof(message_newline) - 1);
        message_newline[sizeof(message_newline) - 1] = '\0';
        char *str = str_replace(message_newline, "\\n", "\n");
        // Between the header and the bottom margin, 20 px from each side.
        message = theme_textboxSurfaceFit(str ? str : message_newline, theme()->list.color, ALIGN_CENTER,
                                          g_display.width - (int)(40.0 * g_scale),
                                          g_display.height - (int)(120.0 * g_scale));
        if (message) {
            SDL_Rect message_rect = {(g_display.width) / 2, (g_display.height) / 2};
            message_rect.x -= message->w / 2;
            message_rect.y -= message->h / 2;
            SDL_BlitSurface(message, NULL, screen, &message_rect);
            SDL_FreeSurface(message);
        }
        free(str);
    }
}

#endif // THEME_RENDER_DIALOG_H__
