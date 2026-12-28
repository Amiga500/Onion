#ifndef INFOPANEL_CARD_H__
#define INFOPANEL_CARD_H__

/* infoPanel --card (Random Game, Amiga500): the theme's header with the
 * title, the image in a rounded panel on the left and, on the right, the
 * message's first line small and grey (the console) and the rest large
 * (the game), wrapped. Footer: A <a_label>, B CANCEL and, with an x_label,
 * X <x_label>. Before, the image was shown alone on black, small, with no
 * title, text or buttons: the text only came with Y, over the image.
 * Returns 0 for A, 2 for X, 255 for B or MENU. */

#include <SDL/SDL_rotozoom.h>
#include <stdio.h>
#include <string.h>

#include "appstate.h"
#include "system/battery.h"
#include "system/keymap_sw.h"
#include "system/lang.h"
#include "theme/theme.h"
#include "utils/input_wait.h"
#include "utils/msleep.h"
#include "utils/sdl_direct_fb.h"

#define CARD_EXIT_A 0
#define CARD_EXIT_X 2
#define CARD_EXIT_CANCEL 255

#define CARD_TITLE_LINES 4

/* Splits the message at its first line break ("\n" as two characters, as
 * the scripts pass it, or a real one): the console, then the game. A
 * message of one line is the game alone. */
static void card_splitMessage(const char *message, char *sub, size_t sub_size,
                              char *name, size_t name_size)
{
    const char *cut = NULL;
    size_t skip = 0;
    for (const char *p = message; *p; p++) {
        if (p[0] == '\\' && p[1] == 'n') {
            cut = p;
            skip = 2;
            break;
        }
        if (p[0] == '\n') {
            cut = p;
            skip = 1;
            break;
        }
    }
    if (cut == NULL) {
        snprintf(sub, sub_size, "%s", "");
        snprintf(name, name_size, "%s", message);
        return;
    }
    snprintf(sub, sub_size, "%.*s", (int)(cut - message), message);
    snprintf(name, name_size, "%s", cut + skip);
}

/* Draws text left-aligned at x, its line centred on cy. */
static void card_text(SDL_Surface *screen, TTF_Font *font, const char *text,
                      int x, int cy, SDL_Color color)
{
    if (font == NULL || text == NULL || text[0] == '\0')
        return;
    SDL_Surface *s = TTF_RenderUTF8_Blended(font, text, color);
    if (s == NULL)
        return;
    SDL_Rect pos = {x, cy - s->h / 2};
    SDL_BlitSurface(s, NULL, screen, &pos);
    SDL_FreeSurface(s);
}

/* The game's name in lines no wider than max_w, word by word (a word
 * longer than a line stays whole); the last line ends with "..." when
 * more is left. Returns the number of lines. */
static int card_wrap(TTF_Font *font, const char *text, int max_w,
                     char lines[][STR_MAX], int max_lines)
{
    int n = 0;
    const char *p = text;
    while (*p == ' ')
        p++;
    while (*p && n < max_lines) {
        char line[STR_MAX] = "";
        const char *end = p;
        const char *fit = NULL;
        while (1) {
            const char *word_end = end;
            while (*word_end == ' ')
                word_end++;
            while (*word_end && *word_end != ' ')
                word_end++;
            char tryline[STR_MAX];
            snprintf(tryline, sizeof(tryline), "%.*s", (int)(word_end - p), p);
            int w = 0, h = 0;
            TTF_SizeUTF8(font, tryline, &w, &h);
            if (w > max_w && fit != NULL)
                break;
            fit = word_end;
            snprintf(line, sizeof(line), "%s", tryline);
            if (w > max_w || *word_end == '\0')
                break;
            end = word_end;
        }
        p = fit;
        while (*p == ' ')
            p++;
        if (n == max_lines - 1 && *p) {
            size_t len = strlen(line);
            if (len + 3 < sizeof(line))
                strcat(line, "...");
        }
        snprintf(lines[n++], STR_MAX, "%s", line);
    }
    return n;
}

static void card_render(SDL_Surface *screen, const char *title, SDL_Surface *image,
                        const char *message, const char *a_label,
                        const char *x_label, int battery)
{
    SDL_BlitSurface(theme_background(), NULL, screen, NULL);
    theme_renderHeader(screen, title, false);
    theme_renderHeaderBattery(screen, battery);

    // The image, as large as fits its panel, its proportions kept
    SDL_Rect panel = {20.0 * g_scale, 76.0 * g_scale, 280.0 * g_scale, 328.0 * g_scale};
    ui_fillRoundRect(screen, panel, 14.0 * g_scale, SDL_MapRGB(screen->format, 46, 46, 49));
    if (image != NULL && image->w > 0 && image->h > 0) {
        double room_w = panel.w - 24.0 * g_scale, room_h = panel.h - 24.0 * g_scale;
        double scale = room_w / image->w;
        if (image->h * scale > room_h)
            scale = room_h / image->h;
        SDL_Surface *scaled = zoomSurface(image, scale, scale, SMOOTHING_ON);
        if (scaled != NULL) {
            SDL_Rect pos = {panel.x + (panel.w - scaled->w) / 2,
                            panel.y + (panel.h - scaled->h) / 2};
            // rounded as its panel (the new look)
            ui_blitRounded(scaled, screen, pos, (int)(10.0 * g_scale));
            SDL_FreeSurface(scaled);
        }
    }

    // The console small and grey, the game large and wrapped; on the
    // theme's background: grey and white on a dark one, the theme's list
    // colours on a light one (white on NanoSwitch, Analogue Blanche, System
    // 9, GBMini was not there)
    char sub[STR_MAX], name[STR_MAX];
    card_splitMessage(message, sub, sizeof(sub), name, sizeof(name));
    TTF_Font *sub_font = theme_loadFont(theme()->path, theme()->title.font, 17);
    TTF_Font *name_font = theme_loadFont(theme()->path, theme()->title.font, 30);
    int x = 324.0 * g_scale, max_w = 296.0 * g_scale;
    int y = 96.0 * g_scale;
    if (sub[0] != '\0') {
        card_text(screen, sub_font, sub, x, y, ui_secondary());
        y += 36.0 * g_scale;
    }
    if (name_font != NULL) {
        char lines[CARD_TITLE_LINES][STR_MAX];
        int n = card_wrap(name_font, name, max_w, lines, CARD_TITLE_LINES);
        for (int i = 0; i < n; i++) {
            card_text(screen, name_font, lines[i], x, y,
                      ui_darkList() ? (SDL_Color){255, 255, 255} : theme()->list.color);
            y += 36.0 * g_scale;
        }
    }
    if (sub_font != NULL)
        TTF_CloseFont(sub_font);
    if (name_font != NULL)
        TTF_CloseFont(name_font);

    theme_renderFooter(screen);
    theme_renderStandardHintX(screen, a_label,
                              lang_get(LANG_CANCEL, LANG_FALLBACK_CANCEL),
                              x_label);
}

static int card_run(const char *title, const char *image_path,
                    const char *message, const char *a_label,
                    const char *x_label)
{
    SDL_Surface *image = IMG_Load(image_path);
    int battery = battery_getPercentage();
    card_render(screen, title, image, message, a_label, x_label, battery);
    render();

    KeyState keystate[320] = {(KeyState)0};
    // appstate.h's quit, which sigHandler sets on SIGTERM/SIGINT: a local
    // one hid it, and the card stayed up when keymon closed the apps to
    // power off (review, Amiga500)
    quit = false;
    int result = CARD_EXIT_CANCEL;
    while (!quit) {
        SDLKey changed_key = SDLK_UNKNOWN;
        if (_updateKeystate(keystate, &quit, true, &changed_key) &&
            keystate[changed_key] == PRESSED) {
            if (changed_key == SW_BTN_A) {
                result = CARD_EXIT_A;
                break;
            }
            if (changed_key == SW_BTN_X && x_label != NULL) {
                result = CARD_EXIT_X;
                break;
            }
            if (changed_key == SW_BTN_B || changed_key == SW_BTN_MENU) {
                result = CARD_EXIT_CANCEL;
                break;
            }
        }
        if (battery_hasChanged(SDL_GetTicks(), &battery)) {
            card_render(screen, title, image, message, a_label, x_label, battery);
            render();
        }
        keystate_rest(15);
    }
    if (image != NULL)
        SDL_FreeSurface(image);
    return result;
}

#endif // INFOPANEL_CARD_H__
