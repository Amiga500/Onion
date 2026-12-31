#ifndef KIDS_PAGE_H__
#define KIDS_PAGE_H__

// How kidui's pages look: drawn as the other in-house apps (canvas_ui.h: the
// same panels, letters, buttons and accent colour), on a 640x480 page that
// kidui copies to the screen. Nothing here reads files or keys.

#include <SDL/SDL.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "theme/render/canvas_ui.h"

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"

#define KP_FOOT_Y 432
#define KP_CARD_CY 200 // the middle of the carousel's pictures
#define KP_CARD_R 20
#define KP_DOTS 10 // the most games shown as dots too

static uint32_t kp_page[CUI_W * CUI_H];
static CuiCanvas kp_canvas = {kp_page, CUI_W};
static CuiCanvas *const kp = &kp_canvas;

static void kp_clear(void)
{
    cui_rect(kp, 0, 0, CUI_W, CUI_H, CUI_BG);
}

// ---- Small shapes ----

// An arrow up or down, as cui_chevron's left and right
static void kp_arrow(float cx, float cy, bool up, uint32_t color)
{
    float d = up ? 3.5f : -3.5f;
    cui_line(kp, cx - 7, cy + d, cx, cy - d, 3, color);
    cui_line(kp, cx, cy - d, cx + 7, cy + d, 3, color);
}

// The app's bear, small and white, in the header's badge
static void kp_bearMark(float cx, float cy)
{
    cui_disc(kp, cx - 7.5f, cy - 6.5f, 4.2f, CUI_WHITE);
    cui_disc(kp, cx + 7.5f, cy - 6.5f, 4.2f, CUI_WHITE);
    cui_disc(kp, cx, cy + 1.5f, 9.5f, CUI_WHITE);
    cui_disc(kp, cx - 3.5f, cy - 0.5f, 1.5f, CUI_ACCENT);
    cui_disc(kp, cx + 3.5f, cy - 0.5f, 1.5f, CUI_ACCENT);
    cui_disc(kp, cx, cy + 4.5f, 2.2f, CUI_ACCENT);
}

// The same bear, large, in the accent colour (r: half its face)
static void kp_bear(float cx, float cy, float r)
{
    const uint32_t dark = cui_mix(CUI_ACCENT, 0, 0.72f);
    const uint32_t face = cui_mix(CUI_ACCENT, CUI_WHITE, 0.84f);
    const float ear_x = 0.72f * r, ear_y = 0.68f * r, edge = 0.09f * r;
    for (int s = -1; s <= 1; s += 2)
        cui_disc(kp, cx + s * ear_x, cy - ear_y, 0.38f * r + edge, CUI_WHITE);
    cui_disc(kp, cx, cy, r + edge, CUI_WHITE);
    for (int s = -1; s <= 1; s += 2) {
        cui_disc(kp, cx + s * ear_x, cy - ear_y, 0.38f * r, CUI_ACCENT);
        cui_disc(kp, cx + s * ear_x, cy - ear_y, 0.2f * r, face);
    }
    cui_disc(kp, cx, cy, r, face);
    for (int s = -1; s <= 1; s += 2) {
        cui_disc(kp, cx + s * 0.36f * r, cy - 0.12f * r, 0.105f * r, dark);
        cui_disc(kp, cx + s * 0.32f * r, cy - 0.16f * r, 0.035f * r, CUI_WHITE);
        cui_disc(kp, cx + s * 0.62f * r, cy + 0.24f * r, 0.13f * r, cui_mix(CUI_ACCENT, CUI_WHITE, 0.35f));
    }
    cui_disc(kp, cx, cy + 0.36f * r, 0.33f * r, CUI_WHITE);
    cui_disc(kp, cx, cy + 0.24f * r, 0.105f * r, dark);
    const float w = 0.05f * r, my = cy + 0.44f * r;
    cui_line(kp, cx, cy + 0.26f * r, cx, my, w, dark);
    for (int s = -1; s <= 1; s += 2)
        cui_line(kp, cx, my, cx + s * 0.13f * r, my + 0.06f * r, w, dark);
}

// ---- Head and foot ----

// The battery, the same as everywhere: this app reads the cable by itself
// The battery and the time as the theme has them (kids_theme.h); NULL, or
// false and 0: RedOnion's own
static bool (*kp_battery_like_menu)(int percent, bool charging, int *left) = NULL;
static int (*kp_time_like_video)(const char *s, int right, int max_size, uint32_t color, bool draw) = NULL;

// Returns the battery's left edge
static int kp_battery(int percent, bool charging)
{
    int left = CUI_BATTERY_X;
    if (kp_battery_like_menu != NULL && kp_battery_like_menu(percent, charging, &left))
        return left;
    cui_charging = charging;
    cui_battery(kp, percent);
    return left;
}

// The pages are dark: white for digits meant for a theme's light header, as
// over a video
static uint32_t kp_onDark(int r, int g, int b)
{
    return 3 * r + 6 * g + b < 1000 ? CUI_WHITE : CUI_RGB(r, g, b);
}

// Where Open MainUI puts the theme's battery icon and its number
// (header_battery): centred together on 596,30. align: 0 left, 1 centre, 2
// right; text_w 0: no number.
typedef struct {
    int icon_x, icon_y, text_x, text_y;
} KpBatteryPlace;

static KpBatteryPlace kp_batteryPlace(int icon_w, int icon_h, int text_w, int text_h, bool fixed, int align, int offset_x, int offset_y)
{
    KpBatteryPlace p = {0, 0, 0, 0};
    int width = icon_w, height = icon_h;
    if (text_w) {
        const int inside = align == 2 ? icon_w - text_w : align == 1 ? (icon_w - text_w) / 2 : 0;
        const bool together = fixed || align == 1;
        width = !together ? 2 * (text_w + 5) + icon_w : icon_w > text_w ? icon_w : text_w;
        height = text_h > icon_h ? text_h : icon_w;
        p.icon_x = !together && align == 2 ? text_w + 5 : 0;
        p.text_x = (together ? inside : align == 2 ? 0 : icon_w + 5) + offset_x;
    }
    width = width + width % 2 < 48 ? 48 : width + width % 2;
    height = height + height % 2 < 48 ? 48 : height + height % 2;
    p.icon_x += 596 - width / 2;
    p.text_x += 596 - width / 2;
    p.icon_y = 30 - height / 2 + (height - icon_h) / 2;
    p.text_y = 30 - height / 2 + (height - text_h) / 2 + offset_y;
    return p;
}

// The top right corner over the carousel: empty, not to draw a child's eyes.
// As over a video (kp_draw_overlay in kidsplay_ui.inc): held, Y shows the
// time left and the battery in turn, a second each; by themselves only the
// battery at 5% or less, or on the charger, and the last five minutes.
typedef enum { KP_EMPTY, KP_TIME, KP_BATTERY } KpCorner;

static KpCorner kp_corner(int remaining, int percent, bool charging, bool y, uint32_t y_ms)
{
    const bool last_minutes = remaining > 0 && remaining <= 300;
    if (!charging && percent <= 5)
        return KP_BATTERY;
    if (y) {
        const bool second = y_ms / 1000 % 2;
        // the last minutes are there already: the battery comes first
        return remaining > 0 && second == last_minutes ? KP_TIME : KP_BATTERY;
    }
    return charging ? KP_BATTERY : last_minutes ? KP_TIME : KP_EMPTY;
}

// The size of the time left over a video: Silky RedOnion's hints
#define KP_TIME_SIZE 25

static void kp_time(int remaining)
{
    char s[24];
    snprintf(s, sizeof(s), "%d min", (remaining + 59) / 60);
    const uint32_t color = remaining <= 300 ? CUI_BAD : CUI_WHITE;
    if (kp_time_like_video == NULL || !kp_time_like_video(s, 620, 48, color, true))
        cui_text(kp, 620, 30, s, KP_TIME_SIZE, color, CUI_RIGHT);
}

// Returns the pill's left edge
static int kp_pill(int x, int align, const char *s, uint32_t color)
{
    const int themed = kp_time_like_video ? kp_time_like_video(s, 0, KP_TIME_SIZE, color, false) : 0;
    const int w = (themed ? themed : cui_text_width(s, KP_TIME_SIZE)) + 28;
    if (align == CUI_RIGHT)
        x -= w;
    cui_rrect(kp, x, 11, w, 38, 19, CUI_PANEL);
    if (themed)
        kp_time_like_video(s, x + w - 14, KP_TIME_SIZE, color, true);
    else
        cui_text(kp, x + 14, 30, s, KP_TIME_SIZE, color, CUI_LEFT);
    return x;
}

static void kp_head(const char *title, const char *pill, int percent, bool charging)
{
    char s[128];
    kp_clear();
    cui_header(kp, "", "", NULL, -1);
    kp_bearMark(32, 30);
    const int left = kp_battery(percent, charging);
    int right = left - 12 < 530 ? left - 12 : 530;
    if (pill)
        right = kp_pill(right, CUI_RIGHT, pill, CUI_WHITE) - 12;
    cui_fit(title, 25, right - 60, s, sizeof(s));
    cui_text(kp, 60, 30, s, 25, CUI_WHITE, CUI_LEFT);
}

// Buttons and what they do, in pairs, NULL at the end; right: at the other end
static void kp_foot(const char *right, const char *const *h)
{
    int room = CUI_W - 40 - (right ? cui_text_width(right, 20) + 20 : 0), x = 20, size = 21, w;
    do {
        w = 0;
        size--;
        for (const char *const *l = h; *l; l += 2)
            w += cui_hint_width(l[0], l[1], size);
    } while (w - 20 > room && size > 16);
    cui_rect(kp, 0, KP_FOOT_Y, CUI_W, CUI_H - KP_FOOT_Y, CUI_HEAD);
    for (; *h; h += 2)
        x += cui_hint(kp, x, 456, h[0], h[1], size);
    if (right)
        cui_text(kp, 620, 456, right, 20, CUI_GREY, CUI_RIGHT);
}

#define KP_FOOT(right, ...) kp_foot(right, (const char *const[]){__VA_ARGS__, NULL})

// ---- Pictures ----

static inline uint32_t kp_pixel(const SDL_Surface *s, int x, int y, unsigned *alpha)
{
    const SDL_PixelFormat *f = s->format;
    uint32_t v = ((const uint32_t *)((const uint8_t *)s->pixels + y * s->pitch))[x];
    *alpha = f->Amask ? (v & f->Amask) >> f->Ashift : 255;
    return CUI_RGB((v & f->Rmask) >> f->Rshift, (v & f->Gmask) >> f->Gshift, (v & f->Bmask) >> f->Bshift);
}

// How much of a pixel is inside a box w x h with round corners
static inline float kp_inside(int x, int y, int w, int h, float r)
{
    float dx = x < r ? r - x - 0.5f : x >= w - r ? x + 0.5f - (w - r) : 0;
    float dy = y < r ? r - y - 0.5f : y >= h - r ? y + 0.5f - (h - r) : 0;
    if (dx <= 0 || dy <= 0)
        return 1;
    float a = r + 0.5f - sqrtf(dx * dx + dy * dy);
    return a < 0 ? 0 : a > 1 ? 1 : a;
}

// Whether the picture's pixels are the page's own, with the alpha on top:
// then a row is copied instead of taken apart (every picture, in practice)
static inline bool kp_plain(const SDL_Surface *s)
{
    const SDL_PixelFormat *f = s->format;
    return f->Rmask == 0xFF0000 && f->Gmask == 0xFF00 && f->Bmask == 0xFF && (f->Amask == 0 || f->Amask == 0xFF000000);
}

// A picture as large as it is, with round corners
static void kp_picture(SDL_Surface *s, int x0, int y0, float r)
{
    if (s == NULL || s->format->BytesPerPixel != 4 || (SDL_MUSTLOCK(s) && SDL_LockSurface(s) != 0))
        return;
    const bool plain = kp_plain(s), opaque = s->format->Amask == 0;
    for (int y = y0 < 0 ? -y0 : 0; y < s->h && y0 + y < CUI_H; y++) {
        const uint32_t *from = (const uint32_t *)((const uint8_t *)s->pixels + y * s->pitch);
        uint32_t *to = kp_page + (y0 + y) * CUI_W + x0;
        const bool corner = y < r || y >= s->h - r;
        for (int x = x0 < 0 ? -x0 : 0; x < s->w && x0 + x < CUI_W; x++) {
            if (plain && (opaque || from[x] >= 0xFF000000) && (!corner || (x >= r && x < s->w - r))) {
                to[x] = from[x] & 0xFFFFFF;
                continue;
            }
            unsigned a;
            uint32_t v = kp_pixel(s, x, y, &a);
            if (a)
                cui_blend(kp, x0 + x, y0 + y, v, (corner ? kp_inside(x, y, s->w, s->h, r) : 1) * a / 255.0f);
        }
    }
    if (SDL_MUSTLOCK(s))
        SDL_UnlockSurface(s);
}

// A picture at two thirds and dimmed: the one before or after, cut by the
// screen's side. Each of its pixels is the mean of four.
#define KP_DIM 115 // of 256
static void kp_pictureBeside(SDL_Surface *s, int x0, int cy, float r)
{
    if (s == NULL || s->format->BytesPerPixel != 4 || (SDL_MUSTLOCK(s) && SDL_LockSurface(s) != 0))
        return;
    const bool plain = kp_plain(s), opaque = s->format->Amask == 0;
    const int w = s->w * 2 / 3, h = s->h * 2 / 3, y0 = cy - h / 2;
    const uint32_t paper_rb = CUI_BG & 0xFF00FF, paper_g = CUI_BG & 0xFF00;
    for (int y = 0; y < h; y++) {
        const int sy = y * 3 / 2, sy1 = sy + 1 < s->h ? sy + 1 : sy;
        const uint32_t *one = (const uint32_t *)((const uint8_t *)s->pixels + sy * s->pitch);
        const uint32_t *two = (const uint32_t *)((const uint8_t *)s->pixels + sy1 * s->pitch);
        const bool corner = y < r || y >= h - r;
        for (int x = x0 < 0 ? -x0 : 0; x < w && x0 + x < CUI_W; x++) {
            const int sx = x * 3 / 2, sx1 = sx + 1 < s->w ? sx + 1 : sx;
            if (plain && (opaque || (one[sx] & one[sx1] & two[sx] & two[sx1]) >= 0xFF000000) && (!corner || (x >= r && x < w - r))) {
                uint32_t rb = ((one[sx] & 0xFF00FF) + (one[sx1] & 0xFF00FF) + (two[sx] & 0xFF00FF) + (two[sx1] & 0xFF00FF)) >> 2 & 0xFF00FF;
                uint32_t g = ((one[sx] & 0xFF00) + (one[sx1] & 0xFF00) + (two[sx] & 0xFF00) + (two[sx1] & 0xFF00)) >> 2 & 0xFF00;
                rb = (rb * KP_DIM + paper_rb * (256 - KP_DIM)) >> 8 & 0xFF00FF;
                g = (g * KP_DIM + paper_g * (256 - KP_DIM)) >> 8 & 0xFF00;
                kp_page[(y0 + y) * CUI_W + x0 + x] = rb | g;
                continue;
            }
            unsigned a[4], red = 0, green = 0, blue = 0, sum = 0;
            uint32_t v[4] = {kp_pixel(s, sx, sy, &a[0]), kp_pixel(s, sx1, sy, &a[1]), kp_pixel(s, sx, sy1, &a[2]), kp_pixel(s, sx1, sy1, &a[3])};
            for (int i = 0; i < 4; i++) {
                red += (v[i] >> 16 & 255) * a[i];
                green += (v[i] >> 8 & 255) * a[i];
                blue += (v[i] & 255) * a[i];
                sum += a[i];
            }
            if (sum)
                cui_blend(kp, x0 + x, y0 + y, CUI_RGB(red / sum, green / sum, blue / sum), kp_inside(x, y, w, h, r) * KP_DIM / 256.0f * sum / (4 * 255.0f));
        }
    }
    if (SDL_MUSTLOCK(s))
        SDL_UnlockSurface(s);
}

// The frame of the card chosen, with the page's colour in it (a picture may
// be see-through)
static void kp_frame(int x, int y, int w, int h, uint32_t inside, bool last_played)
{
    if (last_played)
        cui_rrect(kp, x - 4, y - 4, w + 8, h + 8, KP_CARD_R + 4, CUI_ACCENT);
    cui_rrect(kp, x, y, w, h, KP_CARD_R, inside);
}

// How long the video is, on the card's lower corner
static void kp_duration(const char *s, int right, int bottom)
{
    int w = cui_text_width(s, 18) + 20;
    cui_rrect(kp, right - w - 10, bottom - 36, w, 26, 13, CUI_RGB(20, 20, 22));
    cui_text(kp, right - 20, bottom - 23, s, 18, CUI_WHITE, CUI_RIGHT);
}

// Which of the games or videos, at the footer's right; NULL for one alone
static const char *kp_at(char *s, size_t size, int at, int n)
{
    if (n < 2)
        return NULL;
    snprintf(s, size, "%d/%d", at + 1, n);
    return s;
}

// Which of the games, under the title
static void kp_dots(int at, int n, int cy)
{
    const int step = 18;
    float x = 320 - (n - 1) * step / 2.0f;
    for (int i = 0; i < n; i++, x += step)
        if (i == at)
            cui_rrect(kp, x - 8, cy - 4, 16, 8, 4, CUI_ACCENT);
        else
            cui_disc(kp, x, cy, 4, CUI_TRACK);
}

// Two lines in the middle of the page
static void kp_message(const char *title, const char *text, int cy)
{
    char s[256];
    int size = 40;
    while (size > 24 && cui_text_width(title, size) > 580)
        size -= 4;
    cui_text(kp, 320, cy, title, size, CUI_WHITE, CUI_CENTER);
    cui_fit(text, 22, 580, s, sizeof(s));
    cui_text(kp, 320, cy + 48, s, 22, CUI_GREY, CUI_CENTER);
}

// ---- Rows ----

static void kp_switch(int right, int cy, bool on, bool sel)
{
    const uint32_t track = on ? (sel ? CUI_WHITE : CUI_ACCENT) : (sel ? cui_mix(CUI_ACCENT, 0, 0.35f) : CUI_TRACK);
    cui_rrect(kp, right - 46, cy - 13, 46, 26, 13, track);
    cui_disc(kp, on ? right - 13 : right - 33, cy, 9, on && sel ? CUI_ACCENT : on ? CUI_WHITE : CUI_GREY);
}

typedef enum { KP_ROW_ACTION,
               KP_ROW_PAGE,
               KP_ROW_VALUE,
               KP_ROW_SWITCH } KpRowKind;

typedef struct {
    KpRowKind kind;
    const char *label, *value;
    bool on, off; // off: cannot be chosen
} KpRow;

// The rows in their panel, with what the one chosen is for under it
static void kp_rows(const KpRow *rows, int n, int at, const char *note)
{
    char s[256];
    const int step = 50;
    cui_rrect(kp, 20, 76, 600, n * step + 16, 14, CUI_PANEL);
    for (int i = 0; i < n; i++) {
        const KpRow *r = &rows[i];
        const bool sel = i == at;
        const int cy = 84 + i * step + step / 2;
        const uint32_t color = r->off ? CUI_DIM : CUI_WHITE, dim = r->off ? CUI_DIM : sel ? CUI_WHITE : CUI_GREY;
        if (sel)
            cui_rrect(kp, 28, cy - 24, 584, 48, 10, r->off ? CUI_TRACK : CUI_ACCENT);
        int right = 596;
        if (r->kind == KP_ROW_SWITCH) {
            kp_switch(right, cy, r->on, sel);
            right -= 60;
        }
        else {
            const bool choose = r->kind == KP_ROW_VALUE && sel;
            if (r->kind == KP_ROW_PAGE || choose) {
                cui_chevron(kp, right - 4, cy, 1, dim);
                right -= 22;
            }
            if (r->value && *r->value)
                right -= cui_text(kp, right, cy, r->value, 20, dim, CUI_RIGHT) + 18;
            if (choose) {
                cui_chevron(kp, right, cy, -1, dim);
                right -= 18;
            }
        }
        cui_fit(r->label, 24, right - 46, s, sizeof(s));
        cui_text(kp, 46, cy, s, 24, color, CUI_LEFT);
    }
    if (note) {
        char flat[256], lines[3][128];
        snprintf(flat, sizeof(flat), "%s", note);
        for (char *p = flat; *p; p++)
            if (*p == '\n')
                *p = ' ';
        int count = cui_wrap(flat, 18, 560, lines, 3);
        for (int i = 0; i < count; i++)
            cui_text(kp, 40, 76 + n * step + 16 + 24 + i * 24, lines[i], 18, CUI_GREY, CUI_LEFT);
    }
}

// ---- PIN and minutes ----

static void kp_pin(const int *digits, int count, int at, int cy)
{
    const int w = 88, h = 110, gap = 12, x0 = 320 - (count * w + (count - 1) * gap) / 2;
    for (int i = 0; i < count; i++) {
        const int x = x0 + i * (w + gap), cx = x + w / 2;
        cui_rrect(kp, x, cy - h / 2, w, h, 14, i == at ? CUI_ACCENT : CUI_PANEL);
        if (i != at) {
            cui_disc(kp, cx, cy, 7, CUI_GREY);
            continue;
        }
        const char s[2] = {(char)('0' + digits[i] % 10), 0};
        cui_text(kp, cx, cy, s, 48, CUI_WHITE, CUI_CENTER);
        kp_arrow(cx, cy - h / 2 + 15, true, CUI_WHITE);
        kp_arrow(cx, cy + h / 2 - 15, false, CUI_WHITE);
    }
}

// The minutes in a ring that fills up to most
static void kp_minutes(int minutes, int most, int cy)
{
    const float r = 105;
    cui_ring(kp, 320, cy, r + 7, 14, CUI_TRACK);
    const float end = 2 * (float)M_PI * minutes / most;
    for (float a = 0; minutes > 0; a += 0.03f) {
        if (a > end)
            a = end;
        cui_disc(kp, 320 + r * sinf(a), cy - r * cosf(a), 7, CUI_ACCENT);
        if (a >= end)
            break;
    }
    char s[16];
    snprintf(s, sizeof(s), "%d", minutes);
    if (minutes > 0) {
        cui_text(kp, 320, cy - 10, s, 64, CUI_WHITE, CUI_CENTER);
        cui_text(kp, 320, cy + 40, "minutes", 20, CUI_GREY, CUI_CENTER);
    }
    else
        cui_text(kp, 320, cy, "Off", 56, CUI_WHITE, CUI_CENTER);
    cui_chevron(kp, 160, cy, -1, CUI_WHITE);
    cui_chevron(kp, 480, cy, 1, CUI_WHITE);
}

// ---- Two floors, one sliding away for the other ----

// The rows from top to bottom move; the head and the foot are the new page's.
// gone: rows moved so far; down: the new one comes from above
static void kp_slide(const uint32_t *was, const uint32_t *now, int top, int bottom, int gone, bool down, uint32_t *out)
{
    const int h = bottom - top;
    memcpy(out, now, sizeof(kp_page));
    for (int y = 0; y < h; y++) {
        const uint32_t *from = down ? (y < gone ? now + (top + h - gone + y) * CUI_W : was + (top + y - gone) * CUI_W)
                                    : (y < h - gone ? was + (top + y + gone) * CUI_W : now + (top + y - (h - gone)) * CUI_W);
        memcpy(out + (top + y) * CUI_W, from, CUI_W * sizeof(uint32_t));
    }
}

#pragma GCC diagnostic pop

#endif // KIDS_PAGE_H__
