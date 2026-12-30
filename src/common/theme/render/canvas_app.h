#ifndef CANVAS_APP_H__
#define CANVAS_APP_H__

// What the in-house apps share, so that they look and work the same: the
// window, the keys, lists, menus, questions, messages and the keyboard, on
// canvas_ui.h's drawing and accent colour. For programs of one .c file,
// which draw their own head (draw_head).
//
// The same keys everywhere: A opens or chooses, B goes back, X shows what
// can be done, SELECT marks, START goes somewhere else, L and R turn pages.

#include <SDL/SDL.h>
#include <SDL/SDL_ttf.h>
#include <signal.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "system/keymap_sw.h"
#include "theme/render/canvas_ui.h"
#include "utils/input_wait.h"
#include "utils/menu_key.h"
#include "utils/sdl_keymaps.h"
#include "utils/swap_ab.h"

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"

#define W CUI_W
#define H CUI_H
#define FOOT_Y 432

static uint32_t page[W * H], under[W * H];
static CuiCanvas canvas = {page, W}, *const c = &canvas;
static SDL_Surface *screen;
static volatile sig_atomic_t quit;

static void draw_head(void); // each app's own

// ---- Screen and keys ----

static void on_signal(int s)
{
    (void)s;
    quit = 1;
}

static SDLKey key_down; // held
static MenuKey menu_held;
static bool erase_repeats; // B held down erases on: with a keyboard open

static bool app_open(void)
{
    signal(SIGTERM, on_signal);
    signal(SIGINT, on_signal);
    if (SDL_Init(SDL_INIT_VIDEO) < 0) {
        fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
        return false;
    }
    SDL_ShowCursor(SDL_DISABLE);
    SDL_EnableKeyRepeat(300, 50);
    key_down = SDLK_UNKNOWN; // let go while another app had the screen
    menu_held = (MenuKey){0};
    input_wait(0); // opens the keys now: one pressed before the first pause ends it
    screen = SDL_SetVideoMode(W, H, 32, SDL_SWSURFACE);
    if (!screen) {
        fprintf(stderr, "SDL_SetVideoMode: %s\n", SDL_GetError());
        SDL_Quit();
        return false;
    }
    return true;
}

// The panel is mounted upside down: the last pixel comes first. Not with
// page_turnRow(): to ordinary memory, as here, it takes 0.4 ms more.
static void show(void)
{
    if (!screen || (SDL_MUSTLOCK(screen) && SDL_LockSurface(screen)))
        return;
    for (int y = 0; y < H; y++) {
        const uint32_t *from = page + (H - 1 - y) * W;
        uint32_t *to = (uint32_t *)((uint8_t *)screen->pixels + y * screen->pitch);
        for (int x = 0; x < W; x++)
            to[x] = from[W - 1 - x];
    }
    if (SDL_MUSTLOCK(screen))
        SDL_UnlockSurface(screen);
    SDL_Flip(screen);
}

// The key pressed, SDLK_UNKNOWN when none came in ms (-1: waits). Held down,
// only the arrows, L and R repeat. B is Ctrl, and SDL repeats no modifier:
// with erase_repeats it is repeated here. MENU comes when it is let go.
static SDLKey wait_key(int ms)
{
    static Uint32 erase_at;
    Uint32 start = SDL_GetTicks();
    SDL_Event e;
    while (!quit) {
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT)
                quit = 1;
            if (e.type != SDL_KEYDOWN && e.type != SDL_KEYUP)
                continue;
            SDLKey k = e.key.keysym.sym;
            if (e.type == SDL_KEYUP && k == key_down)
                key_down = SDLK_UNKNOWN;
            if (menu_let_go(&menu_held, k == SW_BTN_MENU, e.type == SDL_KEYDOWN))
                return SW_BTN_MENU;
            if (e.type == SDL_KEYUP || k == SW_BTN_MENU)
                continue;
            const bool again = k == key_down;
            key_down = k;
            k = swapab_key(k);
            if (again && (k == SW_BTN_A || k == SW_BTN_X || k == SW_BTN_Y || k == SW_BTN_START || k == SW_BTN_SELECT || (k == SW_BTN_B && erase_repeats)))
                continue;
            erase_at = SDL_GetTicks() + 300;
            return k;
        }
        if (erase_repeats && key_down != SDLK_UNKNOWN && swapab_key(key_down) == SW_BTN_B && (Sint32)(SDL_GetTicks() - erase_at) >= 0) {
            erase_at = SDL_GetTicks() + 40;
            return SW_BTN_B;
        }
        if (ms >= 0 && SDL_GetTicks() - start >= (Uint32)ms)
            break;
        if (key_down == SDLK_UNKNOWN && cui_battery_again(c))
            show(); // the page at rest: a new level, or the cable
        // At rest four looks a second, for a signal that came just
        // before and for the battery: a key ends the pause. SDL makes a held key's repeats when
        // it is asked: then every 10 ms.
        if (ms) {
            int pause = key_down == SDLK_UNKNOWN ? 250 : 10;
            if (ms > 0) {
                const int left = ms - (int)(SDL_GetTicks() - start);
                if (left < pause)
                    pause = left > 1 ? left : 1;
            }
            input_wait(pause);
        }
    }
    return SDLK_UNKNOWN;
}

// ---- Text on the screen ----

// s from its nth character, only what the font can take, at most size bytes
static char *clean(const char *s, int from, char *out, size_t size)
{
    size_t n = 0;
    const unsigned char *p = (const unsigned char *)s;
    while (*p && n + 5 < size) {
        int len = *p < 0x80 ? 1 : *p >= 0xC2 && *p < 0xE0 ? 2 : *p >= 0xE0 && *p < 0xF0 ? 3 : *p >= 0xF0 && *p < 0xF5 ? 4 : 0;
        for (int i = 1; i < len; i++)
            if ((p[i] & 0xC0) != 0x80)
                len = 0;
        if (from > 0)
            from--;
        else if (*p == '\t') {
            memcpy(out + n, "    ", 4);
            n += 4;
        }
        else if (len == 0 || *p < 32)
            out[n++] = '?';
        else {
            memcpy(out + n, p, len);
            n += len;
        }
        p += len ? len : 1;
    }
    out[n] = 0;
    return out;
}

// Cut with "..." to max pixels. By halves: a long name is not measured once
// for each of its letters.
static char *fit(const char *s, int size, int max, char *out, size_t room)
{
    clean(s, 0, out, room);
    int len = strlen(out);
    if (cui_text_width(out, size) <= max)
        return out;
    char full[512];
    snprintf(full, sizeof(full), "%s", out);
    if (len > (int)sizeof(full) - 1)
        len = sizeof(full) - 1;
    if (len > (int)room - 4)
        len = room - 4;
    int low = 0, high = len;
    while (low < high) {
        int mid = dialog_cutAt(full, (low + high + 1) / 2);
        if (mid <= low) // inside a letter: the next one
            for (mid = low + 1; mid < high && (full[mid] & 0xC0) == 0x80;)
                mid++;
        snprintf(out, room, "%.*s...", mid, full);
        if (cui_text_width(out, size) <= max)
            low = mid;
        else
            high = dialog_cutAt(full, mid - 1);
    }
    snprintf(out, room, "%.*s...", low, full);
    return out;
}

// ---- Lists ----

static void draw_mark(int x, int cy, bool on, bool sel)
{
    cui_rrect(c, x, cy - 10, 20, 20, 6, on || sel ? CUI_WHITE : CUI_GREY);
    if (on) {
        cui_line(c, x + 5, cy, x + 9, cy + 4, 2.6f, CUI_ACCENT);
        cui_line(c, x + 9, cy + 4, x + 15, cy - 4, 2.6f, CUI_ACCENT);
    }
    else
        cui_rrect(c, x + 2, cy - 8, 16, 16, 4, sel ? CUI_ACCENT : CUI_PANEL);
}

static void draw_foot(const char *const *h)
{
    int x = 20, size = 21, w;
    do { // as the other apps, smaller only when they do not all fit
        w = 0;
        size--;
        for (const char *const *l = h; *l; l += 2)
            w += cui_hint_width(l[0], l[1], size);
    } while (w - 20 > W - 40 && size > 14);
    cui_rect(c, 0, FOOT_Y, W, H - FOOT_Y, CUI_HEAD);
    for (; *h; h += 2)
        x += cui_hint(c, x, 456, h[0], h[1], size);
}

#define FOOT(...) draw_foot((const char *const[]){__VA_ARGS__, NULL})

static void draw_scroll(int first, int shown, int n, int y, int h)
{
    if (n <= shown)
        return;
    int len = h * shown / n;
    len = len < 24 ? 24 : len;
    cui_rrect(c, 623, y + (h - len) * first / (n - shown), 5, len, 2.5f, CUI_TRACK);
}

static void scroll_to(int at, int *first, int shown, int n)
{
    if (*first > n - shown)
        *first = n - shown;
    if (at < *first)
        *first = at;
    if (at >= *first + shown)
        *first = at - shown + 1;
    if (*first < 0)
        *first = 0;
}

// Up, down, a page, the first and the last after each other. true: moved
static bool move(SDLKey k, int *at, int n, int shown)
{
    int was = *at;
    if (n < 1)
        return false;
    if (k == SW_BTN_UP)
        *at = *at ? *at - 1 : n - 1;
    else if (k == SW_BTN_DOWN)
        *at = *at < n - 1 ? *at + 1 : 0;
    else if (k == SW_BTN_LEFT || k == SW_BTN_L1)
        *at = *at > shown ? *at - shown : 0;
    else if (k == SW_BTN_RIGHT || k == SW_BTN_R1)
        *at = *at + shown < n ? *at + shown : n - 1;
    else
        return false;
    return *at != was;
}

// ---- Boxes over the screen ----

static void dim(void)
{
    cui_shade(c, 60, CUI_BG, 0.72f);
    memcpy(under, page, sizeof(page));
}

typedef struct {
    const char *label, *right;
    bool off, bad;
} Choice;

// The key that ended it, with the choice in *at: A on one that is not off, a
// key to leave (B, X, START, SELECT, MENU). foot: what the keys do.
static SDLKey menu_key(const char *title, const char *right, const Choice *l, int n, int *at, const char *const *foot)
{
    const int shown = n < 8 ? n : 8, step = 38, h = 54 + shown * step + 10;
    const int y = 60 + (FOOT_Y - 60 - h) / 2;
    int first = 0;
    char s[200];
    dim();
    for (;;) {
        scroll_to(*at, &first, shown, n);
        memcpy(page, under, sizeof(page));
        cui_rrect(c, 120, y, 400, h, 16, CUI_PANEL);
        int w = right ? cui_text(c, 496, y + 28, right, 17, CUI_GREY, CUI_RIGHT) + 16 : 0;
        cui_text(c, 144, y + 28, fit(title, 22, 352 - w, s, sizeof(s)), 22, CUI_WHITE, CUI_LEFT);
        for (int i = 0; i < shown; i++) {
            const Choice *o = &l[first + i];
            int cy = y + 54 + i * step + step / 2;
            bool sel = first + i == *at;
            if (sel)
                cui_rrect(c, 132, cy - 18, 376, 36, 10, o->off ? CUI_TRACK : CUI_ACCENT);
            cui_text(c, 148, cy, o->label, 21, o->off ? CUI_DIM : o->bad && !sel ? CUI_BAD : CUI_WHITE, CUI_LEFT);
            if (o->right)
                cui_text(c, 496, cy, o->right, 17, o->off ? CUI_DIM : sel ? CUI_WHITE : CUI_GREY, CUI_RIGHT);
        }
        if (n > shown)
            cui_rrect(c, 511, y + 54 + (shown * step - 60) * first / (n - shown), 4, 60, 2, CUI_TRACK);
        draw_foot(foot);
        show();
        SDLKey k = wait_key(-1);
        if (quit || k == SW_BTN_B || k == SW_BTN_X || k == SW_BTN_START || k == SW_BTN_SELECT || k == SW_BTN_MENU)
            return quit ? SW_BTN_B : k;
        if (k == SW_BTN_A && !l[*at].off)
            return k;
        move(k, at, n, shown);
    }
}

// The one chosen, or -1
static int menu(const char *title, const char *right, const Choice *l, int n, int at)
{
    SDLKey k;
    do
        k = menu_key(title, right, l, n, &at, (const char *const[]){"A", "Choose", "B", "Close", NULL});
    while (k == SW_BTN_SELECT);
    return k == SW_BTN_A ? at : -1;
}

static bool ask_or(const char *title, const char *text, const char *no, const char *yes)
{
    cui_confirmBox(c, title, text, no, yes);
    show();
    for (;;) {
        SDLKey k = wait_key(-1);
        if (k == SW_BTN_A)
            return true;
        if (quit || k == SW_BTN_B || k == SW_BTN_MENU)
            return false;
    }
}

static bool ask(const char *title, const char *text, const char *yes) { return ask_or(title, text, "Cancel", yes); }

static void tell(const char *title, const char *text)
{
    char plain[1024], clean_text[1024], lines[8][128];
    snprintf(plain, sizeof(plain), "%s", text);
    for (char *p = plain; *p; p++)
        if (*p == '\n') // a script's note, on several lines
            *p = ' ';
    clean(plain, 0, clean_text, sizeof(clean_text));
    dim();
    int n = cui_wrap(clean_text, 20, 452, lines, 8), h = 60 + n * 27 + 16, y = 60 + (FOOT_Y - 60 - h) / 2;
    cui_rrect(c, 70, y, 500, h, 16, CUI_PANEL);
    cui_text(c, 94, y + 32, title, 24, CUI_WHITE, CUI_LEFT);
    for (int i = 0; i < n; i++)
        cui_text(c, 94, y + 70 + i * 27, lines[i], 20, CUI_RGB(200, 200, 206), CUI_LEFT);
    FOOT("A", "OK");
    show();
    for (;;) {
        SDLKey k = wait_key(-1);
        if (quit || k == SW_BTN_A || k == SW_BTN_B || k == SW_BTN_MENU)
            return;
    }
}

// ---- Keyboard ----

#define KEY_ROWS 4
#define KEY_COLS 10

static const char *const key_sets[4][KEY_ROWS][KEY_COLS] = {
    {{"1", "2", "3", "4", "5", "6", "7", "8", "9", "0"},
     {"q", "w", "e", "r", "t", "y", "u", "i", "o", "p"},
     {"a", "s", "d", "f", "g", "h", "j", "k", "l", "'"},
     {"z", "x", "c", "v", "b", "n", "m", ",", ".", "-"}},
    {{"1", "2", "3", "4", "5", "6", "7", "8", "9", "0"},
     {"Q", "W", "E", "R", "T", "Y", "U", "I", "O", "P"},
     {"A", "S", "D", "F", "G", "H", "J", "K", "L", "'"},
     {"Z", "X", "C", "V", "B", "N", "M", ",", ".", "_"}},
    {{"!", "@", "#", "$", "%", "^", "&", "*", "(", ")"},
     {"-", "_", "=", "+", "[", "]", "{", "}", "~", "`"},
     {"/", "\\", "|", ":", ";", "\"", "'", "<", ">", "?"},
     {",", ".", "\u20AC", "\u00A3", "\u00B0", "\u00A7", "\u00AB", "\u00BB", "\u00BF", "\u00A1"}},
    {{"\u00E0", "\u00E8", "\u00E9", "\u00EC", "\u00F2", "\u00F9", "\u00E7", "\u00F1", "\u00DF", "\u00E6"},
     {"\u00E1", "\u00ED", "\u00F3", "\u00FA", "\u00E2", "\u00EA", "\u00EE", "\u00F4", "\u00FB", "\u00F8"},
     {"\u00E4", "\u00EB", "\u00EF", "\u00F6", "\u00FC", "\u00E3", "\u00F5", "\u00E5", "\u00FD", "\u0153"},
     {"\u00C0", "\u00C8", "\u00C9", "\u00D9", "\u00C7", "\u00D1", "\u00C4", "\u00D6", "\u00DC", "\u00C5"}}};

static int next_letter(const char *s, int at)
{
    if (s[at])
        at++;
    while ((s[at] & 0xC0) == 0x80)
        at++;
    return at;
}

static int previous_letter(const char *s, int at)
{
    if (at > 0)
        at--;
    while (at > 0 && (s[at] & 0xC0) == 0x80)
        at--;
    return at;
}

// text: what is there first, and what was written. at: where the next letter
// goes. good: why the text cannot be used, or NULL. false: cancelled.
static bool keyboard(const char *title, char *text, size_t size, int at, const char *(*good)(const char *))
{
    static const char *const wide[] = {"Cancel", "abc / ABC", "#+=  \u00E0\u00E8", "Space", "Done"};
    int set = 0, row = 1, col = 0;
    const char *why = NULL;
    while (!quit) {
        char s[600], left[600];
        draw_head();
        cui_text(c, 20, 82, title, 20, CUI_WHITE, CUI_LEFT);
        cui_text(c, 620, 82, "L / R: move in the text", 17, CUI_GREY, CUI_RIGHT);
        cui_rrect(c, 20, 100, 600, 44, 10, CUI_WHITE);
        cui_rrect(c, 22, 102, 596, 40, 8, CUI_PANEL);
        // A long text: as much of it before the cursor as fits
        int from = 0;
        for (;;) {
            snprintf(s, sizeof(s), "%.*s", at - from, text + from);
            clean(s, 0, left, sizeof(left));
            if (from >= at || (at - from < 500 && cui_text_width(left, 22) <= 540))
                break;
            from = at - from > 500 ? at - 480 : next_letter(text, from);
            while (from < at && (text[from] & 0xC0) == 0x80)
                from++;
        }
        int x = 34 + cui_text(c, 34, 122, left, 22, CUI_WHITE, CUI_LEFT);
        cui_rect(c, x + 1, 109, 2, 27, CUI_ACCENT_LIGHT);
        cui_text(c, x + 5, 122, fit(text + at, 22, 604 - x, s, sizeof(s)), 22, CUI_WHITE, CUI_LEFT);

        for (int r = 0; r < KEY_ROWS; r++)
            for (int k = 0; k < KEY_COLS; k++) {
                bool sel = r == row && k == col;
                cui_rrect(c, 20 + k * 60.5f, 158 + r * 48, 55, 42, 9, sel ? CUI_ACCENT : CUI_PANEL);
                cui_text(c, 20 + k * 60.5f + 27, 179 + r * 48, key_sets[set][r][k], 22, CUI_WHITE, CUI_CENTER);
            }
        for (int k = 0; k < 5; k++) {
            bool sel = row == KEY_ROWS && k == col / 2;
            cui_rrect(c, 20 + k * 121, 350, 116, 42, 9, sel ? CUI_ACCENT : CUI_TRACK);
            cui_text(c, 78 + k * 121, 371, wide[k], 19, CUI_WHITE, CUI_CENTER);
        }
        if (why)
            cui_text(c, 320, 412, why, 18, CUI_WARN, CUI_CENTER);
        FOOT("A", "Type", "B", "Erase", "X", "Space", "Y", "Capitals", "START", "Done");
        show();

        erase_repeats = true;
        SDLKey k = wait_key(-1);
        erase_repeats = false;
        const char *type = NULL;
        int press = -1;
        if (k == SW_BTN_UP)
            row = row ? row - 1 : KEY_ROWS;
        else if (k == SW_BTN_DOWN)
            row = row < KEY_ROWS ? row + 1 : 0;
        else if (k == SW_BTN_LEFT || k == SW_BTN_RIGHT) {
            int d = row == KEY_ROWS ? 2 : 1;
            col = (col + (k == SW_BTN_LEFT ? KEY_COLS - d : d)) % KEY_COLS;
        }
        else if (k == SW_BTN_L1)
            at = previous_letter(text, at);
        else if (k == SW_BTN_R1)
            at = next_letter(text, at);
        else if (k == SW_BTN_B) {
            int to = previous_letter(text, at);
            memmove(text + to, text + at, strlen(text + at) + 1);
            at = to;
            why = NULL;
        }
        else if (k == SW_BTN_X)
            type = " ";
        else if (k == SW_BTN_Y)
            press = 1;
        else if (k == SW_BTN_START)
            press = 4;
        else if (k == SW_BTN_MENU)
            press = 0;
        else if (k == SW_BTN_A) {
            if (row == KEY_ROWS)
                press = col / 2;
            else
                type = key_sets[set][row][col];
        }
        if (press == 0)
            return false;
        if (press == 1)
            set = set == 0;
        if (press == 2)
            set = set == 2 ? 3 : 2;
        if (press == 3)
            type = " ";
        if (press == 4) {
            why = good ? good(text) : NULL;
            if (!why)
                return true;
        }
        if (type) {
            size_t n = strlen(type);
            if (strlen(text) + n < size) {
                memmove(text + at + n, text + at, strlen(text + at) + 1);
                memcpy(text + at, type, n);
                at += n;
                why = NULL;
            }
            else
                why = "There is no room for more";
        }
    }
    return false;
}

#pragma GCC diagnostic pop

#endif // CANVAS_APP_H__
