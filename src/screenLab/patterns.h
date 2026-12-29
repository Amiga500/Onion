// Screen Lab's pictures, drawn at the screen's own size: one pixel here is
// one pixel of the panel. No SDL, no device: tested on the PC.
#ifndef SCREENLAB_PATTERNS_H__
#define SCREENLAB_PATTERNS_H__

#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

typedef struct {
    uint32_t *px;
    int w, h;
} Frame;

typedef enum { COLORS,
               SOLID,
               SHARP,
               LIGHT,
               SCROLL,
               GHOST,
               DELAY,
               SOUND,
               NTESTS } Test;

static const char *const test_title[NTESTS] = {
    "Colors and grays", "Solid colors", "Sharpness", "Backlight",
    "Scrolling", "Ghosting", "Button delay", "Sound in time"};
static const char *const test_what[NTESTS] = {
    "bars, gray steps", "stuck or dead pixels", "grid, lines, checks", "is the light even?",
    "tearing, jumps", "trails behind things", "press on the beat", "flash and beep"};

// The pictures of each test (Left / Right) and what to look for.
static const char *const page_text[NTESTS][6] = {
    [COLORS] = {"All 16 gray steps should differ", "No visible steps in the fades", "Which squares can you see?"},
    [SOLID] = {"White: look for dark dots", "Red", "Green", "Blue", "Black: look for lit dots", "Gray: look for stains"},
    [SHARP] = {"A round circle, the red edge visible", "One pixel yes, one no: an even gray", "Vertical lines, one pixel each", "Horizontal lines, one pixel each", "Colors that stay in their pixels"},
    [LIGHT] = {"Nine squares, equally bright", "Black: light from the edges?", "White: an even light?"},
    [SCROLL] = {"Sideways", "Up"},
    [GHOST] = {"On gray", "On black", "On white", "The shadow should look see-through"},
    [DELAY] = {"Press on the beat", "Hold A"},
};

static inline int test_pages(Test test)
{
    int n = 0;
    while (n < 6 && page_text[test][n])
        n++;
    return n;
}

#define PX(r, g, b) ((uint32_t)(((r) << 16) | ((g) << 8) | (b)))
#define GRAY(v) PX(v, v, v)

static inline void fill(Frame *f, int x, int y, int w, int h, uint32_t color)
{
    int x1 = x + w > f->w ? f->w : x + w, y1 = y + h > f->h ? f->h : y + h;
    if (x < 0)
        x = 0;
    if (y < 0)
        y = 0;
    for (; y < y1; y++)
        for (int i = x; i < x1; i++)
            f->px[y * f->w + i] = color;
}

static const uint32_t solid_color[] = {0xffffff, 0xff0000, 0x00ff00, 0x0000ff, 0, 0x808080};

// n columns (or steps) that fill the width whatever it divides by
static inline int part(int i, int n, int size) { return i * size / n; }

static inline void draw_colors(Frame *f, int page)
{
    int w = f->w, h = f->h;
    if (page == 0) {
        static const uint32_t bars[8] = {0xffffff, 0xffff00, 0x00ffff, 0x00ff00, 0xff00ff, 0xff0000, 0x0000ff, 0};
        int y1 = h / 2, y2 = h * 17 / 24;
        for (int i = 0; i < 8; i++)
            fill(f, part(i, 8, w), 0, part(i + 1, 8, w) - part(i, 8, w), y1, bars[i]);
        for (int x = 0; x < w; x++)
            fill(f, x, y1, 1, y2 - y1, GRAY(x * 255 / (w - 1)));
        for (int i = 0; i < 16; i++)
            fill(f, part(i, 16, w), y2, part(i + 1, 16, w) - part(i, 16, w), h - y2, GRAY(i * 17));
    }
    else if (page == 1) {
        for (int x = 0; x < w; x++) {
            int v = x * 255 / (w - 1);
            uint32_t c[4] = {PX(v, 0, 0), PX(0, v, 0), PX(0, 0, v), GRAY(v)};
            for (int i = 0; i < 4; i++)
                fill(f, x, part(i, 4, h), 1, part(i + 1, 4, h) - part(i, 4, h), c[i]);
        }
    }
    else { // 8 squares close to black, 8 close to white
        fill(f, 0, 0, w, h / 2, 0);
        fill(f, 0, h / 2, w, h - h / 2, 0xffffff);
        int side = w / 11;
        for (int i = 0; i < 8; i++) {
            int x = part(2 * i + 1, 16, w) - side / 2, v = (i + 1) * 4;
            fill(f, x, h / 4 - side / 2, side, side, GRAY(v));
            fill(f, x, h * 3 / 4 - side / 2, side, side, GRAY(255 - v));
        }
    }
}

static inline void draw_sharp(Frame *f, int page)
{
    int w = f->w, h = f->h;
    if (page == 4) { // each color as lines, then as single pixels
        static const uint32_t c[4] = {0xff0000, 0x00ff00, 0x0000ff, 0xffffff};
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++) {
                bool dots = y * 8 / h & 1;
                f->px[y * w + x] = (dots ? x + y : x) & 1 ? c[y * 4 / h] : 0;
            }
        return;
    }
    for (int y = 0; page && y < h; y++)
        for (int x = 0; x < w; x++)
            f->px[y * w + x] = (page == 1 ? x + y : page == 2 ? x
                                                              : y) & 1
                                   ? 0xffffff
                                   : 0;
    if (page)
        return;
    int cx = w / 2, cy = h / 2, r = h * 5 / 12;
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            int dx = x - cx, dy = y - cy, d = dx * dx + dy * dy;
            f->px[y * w + x] = x == 0 || y == 0 || x == w - 1 || y == h - 1 ? 0xff3c3c
                               : d <= r * r && d >= (r - 2) * (r - 2)       ? 0xffffff
                               : dx % 40 == 0 || dy % 40 == 0               ? GRAY(150)
                                                                            : 0;
        }
    for (int y = cy - 40; y < cy + 40; y++)
        for (int x = cx - 80; x < cx + 80; x++)
            f->px[y * w + x] = (x < cx ? x + y : x) & 1 ? 0xffffff : 0;
}

static inline void draw_light(Frame *f, int page)
{
    fill(f, 0, 0, f->w, f->h, page == 2 ? 0xffffff : 0);
    int side = f->h / 16;
    for (int i = 0; page == 0 && i < 9; i++)
        fill(f, part(2 * (i % 3) + 1, 6, f->w) - side / 2, part(2 * (i / 3) + 1, 6, f->h) - side / 2, side, side, 0xffffff);
}

// The scrolling picture comes back every SCROLL_PERIOD pixels, so it is
// drawn once, that much larger than the screen, and each frame copies rows.
#define SCROLL_PERIOD 160

static inline uint32_t scroll_pixel(int along, int across, int size)
{
    int a = along % SCROLL_PERIOD;
    if (a < 2)
        return 0xffffff;
    if (a % 40 == 0)
        return PX(120, 130, 170);
    int ground = size * 11 / 16, hill = ground - (a < 80 ? a : 160 - a) * 3 / 2;
    if (across >= ground)
        return across < ground + 20 && a % 40 < 20 ? PX(110, 170, 130) : PX(58, 92, 74);
    return across >= hill ? PX(44, 54, 92) : PX(22, 26, 48);
}

static inline int scroll_strip_size(int w, int h)
{
    int side = (w + SCROLL_PERIOD) * h, up = w * (h + SCROLL_PERIOD);
    return side > up ? side : up;
}

static inline void scroll_strip(uint32_t *strip, int w, int h, int page)
{
    int sw = page ? w : w + SCROLL_PERIOD, sh = page ? h + SCROLL_PERIOD : h;
    for (int y = 0; y < sh; y++)
        for (int x = 0; x < sw; x++)
            strip[y * sw + x] = page ? scroll_pixel(y, x, w) : scroll_pixel(x, y, h);
}

static inline void draw_scroll(Frame *f, const uint32_t *strip, int page, unsigned moved)
{
    int at = moved % SCROLL_PERIOD;
    if (page)
        memcpy(f->px, strip + at * f->w, (size_t)f->w * f->h * 4);
    else
        for (int y = 0; y < f->h; y++)
            memcpy(f->px + y * f->w, strip + y * (f->w + SCROLL_PERIOD) + at, (size_t)f->w * 4);
}

// Only sharp blocks: the trails, when there are, are the panel's own. The
// last page is a shadow drawn on every other frame, as old games did: a slow
// panel shows it gray, a frame lost makes it blink.
static inline void draw_ghost(Frame *f, int page, unsigned moved, unsigned count)
{
    static const uint32_t back[3] = {0x5a5a5e, 0, 0xffffff};
    static const uint32_t block[3][3] = {{0, 0xffffff, 0xc63a59}, {0x5a5a5e, 0xffffff, 0xc63a59}, {0, 0xa3a3a8, 0xc63a59}};
    int side = f->h / 6;
    if (page == 3) {
        int x = (int)(moved % (unsigned)(f->w + 2 * side)) - 2 * side, y = f->h / 3;
        for (int i = 0; i < f->h; i++)
            for (int j = 0; j < f->w; j++)
                f->px[i * f->w + j] = (i / 20 + j / 20) & 1 ? PX(110, 170, 130) : PX(58, 92, 74);
        if (count & 1)
            fill(f, x + side / 2, y + side / 2, side, side, 0);
        fill(f, x, y, side, side, 0xc63a59);
        return;
    }
    fill(f, 0, 0, f->w, f->h, back[page]);
    for (int i = 0; i < 3; i++) {
        int x = (int)((moved + (unsigned)(i * f->w / 3)) % (unsigned)(f->w + side)) - side;
        fill(f, x, part(2 * i + 1, 6, f->h) - side / 2, side, side, block[page][i]);
    }
}

// ---- Frames on time ----

typedef struct {
    int64_t last;  // us
    float period;  // us, the screen's own, measured
    int shown, late;
} FrameClock;

// Called after each flip. A frame that stayed for two or more is late once
// for each one lost. A second and more is a standby, not the screen.
static inline void frame_shown(FrameClock *c, int64_t now)
{
    int64_t d = now - c->last;
    if (c->last && d > 0) {
        if (!c->period)
            c->period = 16667;
        if (d > c->period / 2 && d < c->period * 3 / 2)
            c->period += (d - c->period) / 32;
        else if (d >= c->period * 3 / 2 && d < 1000000 && c->shown > 30) // the first ones settle
            c->late += (int)(d / c->period + 0.5f) - 1;
    }
    c->last = now;
    c->shown++;
}

// ---- On the beat ----

#define BEAT_US 1000000

// How far a time is from the beat closest to it: negative before it.
static inline int beat_offset(int64_t t, int64_t start)
{
    int64_t d = (t - start) % BEAT_US;
    if (d < 0)
        d += BEAT_US;
    return (int)(d >= BEAT_US / 2 ? d - BEAT_US : d);
}

// The beep: samples of a buffer that starts playing at t. *left: samples of
// the beep still to play, *beat: the last one played.
#define BEEP_MS 30
static inline void beep_samples(int16_t *out, int frames, int rate, int64_t t, int64_t start, int64_t offset, int *left, int64_t *beat)
{
    int64_t length = (int64_t)frames * 1000000 / rate, since = t - start - offset;
    int64_t next = since <= 0 ? 0 : (since + BEAT_US - 1) / BEAT_US;
    int at = -1;
    // The buffers come a little early or late: a beat just missed is played
    // now, one already played is not played twice.
    if (next > 0 && next - 1 > *beat && since - (next - 1) * BEAT_US < length)
        next--;
    int64_t in = next * BEAT_US - since;
    if (next > *beat && in < length) {
        at = in > 0 ? (int)(in * rate / 1000000) : 0;
        *beat = next;
    }
    int total = rate * BEEP_MS / 1000;
    for (int i = 0; i < frames; i++) {
        if (i == at)
            *left = total;
        int v = 0;
        if (*left > 0) {
            int n = total - (*left)--;
            float edge = n < total / 8 ? n * 8.0f / total : *left < total / 8 ? *left * 8.0f / total
                                                                              : 1;
            v = (int)(9000 * edge * sinf(n * 6.2831853f * 1000 / rate));
        }
        out[2 * i] = out[2 * i + 1] = (int16_t)v;
    }
}

#endif // SCREENLAB_PATTERNS_H__
