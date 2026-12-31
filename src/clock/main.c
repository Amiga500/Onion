/*
Copyright (c) 2020 Gameblabla

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
*/

/* Clock (RedOnion, new UI): one box per value - day, month, year, hour,
 * minute - left/right to move, up/down to change, START saves, B or MENU
 * leaves without saving. Seconds are set to 00 when saving. Drawn with the
 * shared canvas look (theme/render/canvas_ui.h), like SD Card Doctor. */

#include <SDL/SDL.h>
#include <SDL/SDL_ttf.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "clock_value.h"
#include "system/keymap_sw.h"
#include "theme/render/canvas_ui.h"
#include "utils/keystate.h"
#include "utils/page_show.h"
#include "utils/sdl_keymaps.h"

static int value[F_COUNT];
static int cursor = F_MIN;
static bool changed = false;

static void step(int field, int delta)
{
    clock_step(value, field, delta);
    changed = true;
}

static void triangle(CuiCanvas *c, float cx, float cy, bool up, uint32_t color, float alpha)
{
    for (int row = 0; row < 6; row++) {
        float half = (up ? row : 5 - row) * 0.9f + 0.4f;
        for (int x = (int)(cx - half + 0.5f); x <= (int)(cx + half); x++)
            cui_blend(c, x, (int)cy - 3 + row, color, alpha);
    }
}

static void triangle_side(CuiCanvas *c, float cx, float cy, bool right, uint32_t color)
{
    for (int col = 0; col < 6; col++) {
        float half = (right ? 5 - col : col) * 0.9f + 0.4f;
        for (int y = (int)(cy - half + 0.5f); y <= (int)(cy + half); y++)
            cui_blend(c, (int)cx - 3 + col, y, color, 1);
    }
}

/* A d-pad hint: a grey key with two small arrows, then its word. */
static int dpad_hint(CuiCanvas *c, int x, float cy, bool vertical, const char *label)
{
    /* an accent pill as the other buttons and the footers' "< >": it was
       grey (Amiga500) */
    cui_rrect(c, x, cy - 13, 40, 26, 13, CUI_ACCENT);
    if (vertical) {
        triangle(c, x + 13, cy, true, CUI_WHITE, 1);
        triangle(c, x + 27, cy, false, CUI_WHITE, 1);
    }
    else {
        triangle_side(c, x + 13, cy, false, CUI_WHITE);
        triangle_side(c, x + 27, cy, true, CUI_WHITE);
    }
    int lw = cui_text(c, x + 47, cy, label, 20, CUI_WHITE, CUI_LEFT);
    return 40 + 7 + lw + 20;
}

static void draw(CuiCanvas *c, int battery)
{
    static const char *months[] = {"JAN", "FEB", "MAR", "APR", "MAY", "JUN",
                                   "JUL", "AUG", "SEP", "OCT", "NOV", "DEC"};
    static const char *labels[] = {"DAY", "MONTH", "YEAR", "HOUR", "MIN"};
    static const int widths[] = {88, 104, 124, 88, 88};
    cui_rect(c, 0, 0, CUI_W, CUI_H, CUI_BG);
    cui_header(c, "clock", "Clock", changed ? "Not saved" : NULL, battery);

    int gap = 12, total = 0;
    for (int i = 0; i < F_COUNT; i++)
        total += widths[i] + (i ? gap : 0);
    int x = (CUI_W - total) / 2, top = 150;
    for (int i = 0; i < F_COUNT; i++) {
        int w = widths[i], cx = x + w / 2;
        bool sel = i == cursor;
        cui_text(c, cx, top - 22, labels[i], CUI_LABEL_SIZE, CUI_GREY, CUI_CENTER); /* 13 was hard to read */
        cui_rrect(c, x, top, w, 120, 14, sel ? CUI_ACCENT : CUI_PANEL);
        char text[8];
        if (i == F_MONTH)
            snprintf(text, sizeof text, "%s", months[value[i] - 1]);
        else if (i == F_YEAR)
            snprintf(text, sizeof text, "%04d", value[i]);
        else
            snprintf(text, sizeof text, "%02d", value[i]);
        cui_text(c, cx, top + 60, text, 40, CUI_WHITE, CUI_CENTER);
        triangle(c, cx, top + 18, true, CUI_WHITE, sel ? 0.9f : 0.45f);
        triangle(c, cx, top + 102, false, CUI_WHITE, sel ? 0.9f : 0.45f);
        x += w + gap;
    }
    cui_text(c, CUI_W / 2, 318, "The time shown stays still while you edit it.", 17, CUI_GREY, CUI_CENTER);
    cui_text(c, CUI_W / 2, 344, "Saving sets it, with the seconds at 00.", 17, CUI_GREY, CUI_CENTER);

    cui_rect(c, 0, 420, CUI_W, 60, CUI_HEAD);
    int hx = 16;
    /* the buttons first, then the arrows, as the other apps' footers */
    hx += cui_hint(c, hx, 450, "START", "SAVE", 20);
    hx += cui_hint(c, hx, 450, "B", "CANCEL", 20);
    hx += dpad_hint(c, hx, 450, false, "MOVE");
    dpad_hint(c, hx, 450, true, "CHANGE");
}

int main(int argc, char *argv[])
{
    SDL_Init(SDL_INIT_VIDEO);
    SDL_ShowCursor(SDL_DISABLE);
    TTF_Init();
    SDL_Surface *video = SDL_SetVideoMode(640, 480, 32, SDL_HWSURFACE);
    SDL_Surface *screen = video ? page_make(video) : NULL;
    if (!video || !screen) {
        printf("Can't set video mode\n");
        return 0;
    }

    time_t t = time(NULL);
    // the clock was lost: another year is shown than the console has
    bool year_lost = clock_now(value, localtime(&t));

    SDL_EnableKeyRepeat(500, 50);
    bool quit = false, save = false, dirty = true;
    // B or MENU with the time changed: asked first, the change was lost to
    // one key (Amiga500); A leaves without saving, B stays
    bool asking = false;
    // B and MENU repeat while held: the question opened and closed every
    // 50 ms. After either opens or closes it, the next must be a new press.
    bool back_held = false;
    int battery = cui_batteryLevel();
    Uint32 battery_at = SDL_GetTicks();
    while (!quit) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_QUIT) {
                quit = true;
                break;
            }
            // A and B exchanged with Swap A/B in menus (swap_ab.h)
            if (event.type == SDL_KEYDOWN || event.type == SDL_KEYUP)
                event.key.keysym.sym = swapab_key(event.key.keysym.sym);
            if (event.type == SDL_KEYUP &&
                (event.key.keysym.sym == SW_BTN_B || event.key.keysym.sym == SW_BTN_MENU))
                back_held = false;
            if (event.type != SDL_KEYDOWN)
                continue;
            if (back_held &&
                (event.key.keysym.sym == SW_BTN_B || event.key.keysym.sym == SW_BTN_MENU))
                continue;
            if (asking) {
                if (event.key.keysym.sym == SW_BTN_A)
                    quit = true;
                else if (event.key.keysym.sym == SW_BTN_B || event.key.keysym.sym == SW_BTN_MENU) {
                    asking = false;
                    back_held = true;
                    dirty = true;
                }
                continue;
            }
            switch (event.key.keysym.sym) {
            case SW_BTN_UP:
                step(cursor, 1);
                dirty = true;
                break;
            case SW_BTN_DOWN:
                step(cursor, -1);
                dirty = true;
                break;
            case SW_BTN_LEFT:
                if (cursor > 0)
                    cursor--;
                dirty = true;
                break;
            case SW_BTN_RIGHT:
                if (cursor < F_COUNT - 1)
                    cursor++;
                dirty = true;
                break;
            case SW_BTN_START:
                // nothing changed: saving would only put the seconds at 00
                save = changed || year_lost;
                quit = true;
                break;
            case SW_BTN_B:
            case SW_BTN_MENU:
                if (changed) {
                    asking = true;
                    back_held = true;
                    dirty = true;
                }
                else
                    quit = true;
                break;
            default: /* nothing to draw again; a redraw already asked for
                      * (first frame, an earlier key) stays asked */
                break;
            }
        }
        // until a value is changed the clock goes on, also when the internet
        // sets it meanwhile
        if (!changed && time(NULL) != t) {
            int shown[F_COUNT];
            memcpy(shown, value, sizeof shown);
            t = time(NULL);
            year_lost = clock_now(value, localtime(&t));
            dirty |= memcmp(shown, value, sizeof shown) != 0;
        }
        if (SDL_GetTicks() - battery_at > 1000) {
            const bool charged = cui_charging;
            int b = cui_batteryLevel();
            dirty |= b != battery || cui_charging != charged;
            battery = b;
            battery_at = SDL_GetTicks();
        }
        if (dirty && !quit) {
            CuiCanvas c = {(uint32_t *)screen->pixels, screen->pitch / 4};
            draw(&c, battery);
            if (asking)
                cui_confirmBox(&c, "Discard the new time?", "The clock keeps the time it has now.",
                               "KEEP", "DISCARD");
            page_show(screen, video);
            dirty = false;
        }
        keystate_rest(16);
    }

    SDL_FreeSurface(screen);
    TTF_Quit();
    SDL_Quit();

    if (save) {
        char cmd[128];
        snprintf(cmd, sizeof cmd, "date -s '%d-%d-%d %d:%d:00';hwclock --utc -w",
                 value[F_YEAR], value[F_MONTH], value[F_DAY], value[F_HOUR], value[F_MIN]);
        execlp("/bin/sh", "/bin/sh", "-c", cmd, (char *)NULL);
    }
    return 0;
}
