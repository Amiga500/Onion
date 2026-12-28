#ifndef TWEAKS_CODE_RAIN_H__
#define TWEAKS_CODE_RAIN_H__

#include <SDL/SDL.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cjson/cJSON.h"
#include "theme/background.h"
#include "theme/theme.h"
#include "utils/file.h"
#include "utils/sdl_init.h"

// The moving background of a theme with "rain" in its config.json and
// skin/rain-glyphs.png, as Open MainUI's code-rain branch draws it (rain.c,
// the same drops and colours).
//
// Tweaks draws over the background picture and only when something changes.
// Drawing a whole page 25 times a second would be too slow, so a page is
// drawn twice when it changes, over black and over white: from the two, how
// much of the background each pixel lets through. Then a frame of the rain
// only mixes the cells (16x20) whose glyph changed.

enum {
    RAIN_CELL_W = 16,
    RAIN_CELL_H = 20,
    RAIN_COLUMNS = 40,
    RAIN_ROWS = 24,
    RAIN_LEVELS = 48,
    RAIN_FRAME_MS = 40
};

typedef struct {
    int head, speed, length, light; // head and speed in 1/256 of a row
} RainDrop;

typedef struct {
    bool on;
    SDL_Surface *background;              // the rain itself
    SDL_Surface *stand_in;                // what theme_background() gives: the rain's last frame, black or white
    SDL_Surface *over_black, *over_white; // the page over each
    uint8_t *through;                     // 0 to 255: how much of the background a pixel shows
    uint8_t *glyphs;
    int count;
    uint32_t seed, due, drawn_at;
    RainDrop drops[RAIN_COLUMNS][2];
    uint8_t glyph[RAIN_ROWS][RAIN_COLUMNS];
    uint32_t shown[RAIN_ROWS][RAIN_COLUMNS];
    bool changed[RAIN_ROWS][RAIN_COLUMNS];
    uint32_t colors[3][256]; // trail, below the head, head
} CodeRain;

static CodeRain code_rain;
static SDL_Surface *_rain_screen = NULL; // the real one, while a layer is drawn

static int _rain_pick(int low, int high)
{
    uint32_t x = code_rain.seed;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    code_rain.seed = x;
    return low + (int)(x % (uint32_t)(high - low + 1));
}

static void _rain_restart(RainDrop *drop, bool far)
{
    drop->length = _rain_pick(9, 22);
    drop->speed = _rain_pick(45, 125); // 4 to 12 rows a second
    drop->light = far ? _rain_pick(90, 150) : _rain_pick(170, 256);
    drop->head = -256 * _rain_pick(1, far ? 40 : 22);
}

static void _rain_move(void)
{
    for (int c = 0; c < RAIN_COLUMNS; c++)
        for (int n = 0; n < 2; n++) {
            RainDrop *drop = &code_rain.drops[c][n];
            int before = drop->head >> 8;
            drop->head += drop->speed;
            int row = drop->head >> 8;
            if (row != before && row >= 0 && row < RAIN_ROWS)
                code_rain.glyph[row][c] = (uint8_t)_rain_pick(0, code_rain.count - 1);
            if (row - drop->length > RAIN_ROWS)
                _rain_restart(drop, n);
        }
    for (int i = 0; i < 5; i++) {
        int row = _rain_pick(0, RAIN_ROWS - 1), column = _rain_pick(0, RAIN_COLUMNS - 1);
        code_rain.glyph[row][column] = (uint8_t)_rain_pick(0, code_rain.count - 1);
    }
}

static void _rain_drawCell(int row, int column, int light, int kind)
{
    const uint8_t *from = code_rain.glyphs + code_rain.glyph[row][column] * RAIN_CELL_W * RAIN_CELL_H;
    const uint32_t *colors = code_rain.colors[kind];
    const int step = code_rain.background->pitch / 4;
    uint32_t *to = (uint32_t *)code_rain.background->pixels + row * RAIN_CELL_H * step + column * RAIN_CELL_W;
    for (int y = 0; y < RAIN_CELL_H; y++, to += step, from += RAIN_CELL_W)
        for (int x = 0; x < RAIN_CELL_W; x++)
            to[x] = colors[light ? (from[x] * light) >> 8 : 0];
}

static void _rain_draw(void)
{
    for (int c = 0; c < RAIN_COLUMNS; c++)
        for (int r = 0; r < RAIN_ROWS; r++) {
            int light = 0, kind = 0;
            for (int n = 0; n < 2; n++) {
                const RainDrop *drop = &code_rain.drops[c][n];
                int behind = drop->head - r * 256, length = drop->length * 256;
                if (behind < 0 || behind >= length)
                    continue;
                int value, is;
                if (behind < 256) {
                    value = behind; // the head fades in where it falls
                    is = 2;
                }
                else {
                    int left = (length - behind) / drop->length; // 0..256
                    value = (left * left / 256 + left) / 2;
                    is = behind < 512 ? 1 : 0;
                }
                value = value * drop->light / 256;
                if (value > light) {
                    light = value;
                    kind = is;
                }
            }
            light = (light * RAIN_LEVELS / 256) * 256 / RAIN_LEVELS;
            uint32_t key = light ? 1u + code_rain.glyph[r][c] + ((uint32_t)light << 8) + ((uint32_t)kind << 20) : 0;
            code_rain.changed[r][c] = key != code_rain.shown[r][c];
            if (code_rain.changed[r][c]) {
                code_rain.shown[r][c] = key;
                _rain_drawCell(r, c, light, kind);
            }
        }
}

static uint8_t _rain_between(uint8_t from, uint8_t to, int part)
{
    return (uint8_t)(from + (to - from) * part / 255);
}

static SDL_Surface *_rain_surface(void)
{
    return SDL_CreateRGBSurface(SDL_SWSURFACE, 640, 480, 32, screen->format->Rmask, screen->format->Gmask,
                                screen->format->Bmask, 0);
}

static void codeRain_close(void)
{
    SDL_FreeSurface(code_rain.stand_in);
    SDL_FreeSurface(code_rain.background);
    SDL_FreeSurface(code_rain.over_black);
    SDL_FreeSurface(code_rain.over_white);
    free(code_rain.through);
    free(code_rain.glyphs);
    memset(&code_rain, 0, sizeof(code_rain));
}

static bool _rain_loadGlyphs(const char *theme_path)
{
    char path[STR_MAX * 2];
    snprintf(path, sizeof(path), "%sskin/rain-glyphs.png", theme_path);
    SDL_Surface *pic = IMG_Load(path);
    bool ok = pic != NULL && pic->format->BytesPerPixel == 4 && pic->format->Amask != 0 &&
              pic->h == RAIN_CELL_H && pic->w >= RAIN_CELL_W;
    if (ok) {
        code_rain.count = pic->w / RAIN_CELL_W > 200 ? 200 : pic->w / RAIN_CELL_W;
        code_rain.glyphs = malloc((size_t)code_rain.count * RAIN_CELL_W * RAIN_CELL_H);
        ok = code_rain.glyphs != NULL;
    }
    for (int i = 0; ok && i < code_rain.count; i++)
        for (int y = 0; y < RAIN_CELL_H; y++) {
            const uint32_t *row = (const uint32_t *)((const uint8_t *)pic->pixels + y * pic->pitch);
            for (int x = 0; x < RAIN_CELL_W; x++)
                code_rain.glyphs[(i * RAIN_CELL_H + y) * RAIN_CELL_W + x] =
                    (uint8_t)((row[i * RAIN_CELL_W + x] & pic->format->Amask) >> pic->format->Ashift);
        }
    SDL_FreeSurface(pic);
    return ok;
}

// Once the screen is open. Nothing for a theme without "rain", on another
// screen size, or with config/.tweaksRainOff.
static void codeRain_open(void)
{
    char theme_path[STR_MAX], path[STR_MAX * 2];
    if (screen == NULL || screen->w != 640 || screen->h != 480 || screen->format->BytesPerPixel != 4 ||
        config_flag_get(".tweaksRainOff"))
        return;
    theme_getPath(theme_path);
    snprintf(path, sizeof(path), "%sconfig.json", theme_path);
    char *text = exists(path) ? file_read(path) : NULL;
    cJSON *root = text != NULL ? cJSON_Parse(text) : NULL;
    free(text);
    cJSON *rain = cJSON_GetObjectItem(root, "rain");
    if (cJSON_IsObject(rain)) {
        SDL_Color back = {1, 10, 5}, trail = {34, 197, 94}, head = {216, 255, 228};
        int light = 70;
        json_color(rain, "back", &back);
        json_color(rain, "trail", &trail);
        json_color(rain, "head", &head);
        json_getInt(rain, "light", &light);
        if (light < 1 || light > 100)
            light = 70;
        code_rain.background = _rain_surface();
        code_rain.stand_in = _rain_surface();
        code_rain.over_black = _rain_surface();
        code_rain.over_white = _rain_surface();
        code_rain.through = malloc(640 * 480);
        code_rain.on = _rain_loadGlyphs(theme_path) && code_rain.background != NULL && code_rain.stand_in != NULL &&
                       code_rain.over_black != NULL && code_rain.over_white != NULL && code_rain.through != NULL;
        if (code_rain.on) {
            const SDL_Color second = {_rain_between(trail.r, head.r, 90), _rain_between(trail.g, head.g, 90),
                                      _rain_between(trail.b, head.b, 90)};
            const SDL_Color ends[3] = {trail, second, head};
            for (int kind = 0; kind < 3; kind++)
                for (int i = 0; i < 256; i++) {
                    int bright = light + kind * 10 > 100 ? 100 : light + kind * 10;
                    int part = i * bright / 100;
                    code_rain.colors[kind][i] =
                        SDL_MapRGB(screen->format, _rain_between(back.r, ends[kind].r, part),
                                   _rain_between(back.g, ends[kind].g, part), _rain_between(back.b, ends[kind].b, part));
                }
            code_rain.seed = 0x9e3779b9u ^ SDL_GetTicks();
            memset(code_rain.shown, 0xFF, sizeof(code_rain.shown));
            for (int r = 0; r < RAIN_ROWS; r++)
                for (int c = 0; c < RAIN_COLUMNS; c++)
                    code_rain.glyph[r][c] = (uint8_t)_rain_pick(0, code_rain.count - 1);
            for (int c = 0; c < RAIN_COLUMNS; c++) {
                _rain_restart(&code_rain.drops[c][0], false);
                _rain_restart(&code_rain.drops[c][1], true);
            }
            for (int i = 0; i < 260; i++) // already raining when it opens
                _rain_move();
            _rain_draw();
        }
        else {
            codeRain_close();
        }
    }
    cJSON_Delete(root);
}

static void _rain_copy(SDL_Surface *from, SDL_Surface *to)
{
    memcpy(to->pixels, from->pixels, (size_t)from->pitch * from->h);
}

// The theme's background is a new picture (the first time, or the look
// was applied again): the rain's takes its place.
static void _rain_takeBackground(void)
{
    if (theme_background() == code_rain.stand_in)
        return;
    SDL_FreeSurface(resources.background);
    code_rain.stand_in->refcount++; // freed there and here
    resources.background = code_rain.stand_in;
    _rain_copy(code_rain.background, code_rain.stand_in);
}

// How a page is drawn: "for (int pass = codeRain_first(all); pass >= 0; pass =
// codeRain_next(pass))" around what draws on `screen`. Without rain, once.
// With it, over black (1) and white (2); before them, for the whole page,
// over the rain (0), so that what is found once in the background's picture
// (its mean colour, the title bar's art) is found in the real one.
static int _rain_layer(int pass)
{
    if (_rain_screen == NULL)
        _rain_screen = screen;
    screen = pass == 1 ? code_rain.over_black : pass == 2 ? code_rain.over_white
                                                          : _rain_screen;
    if (pass > 0)
        memset(code_rain.stand_in->pixels, pass == 1 ? 0 : 0xFF, (size_t)code_rain.stand_in->pitch * 480);
    // a text that scrolls moves once, not at each pass
    theme_listScrollHeld = pass == 2;
    return pass;
}

static int codeRain_first(bool all)
{
    if (!code_rain.on)
        return 0;
    _rain_takeBackground();
    return _rain_layer(all ? 0 : 1);
}

static int codeRain_next(int pass)
{
    if (!code_rain.on)
        return -1;
    if (pass < 2)
        return _rain_layer(pass + 1);
    screen = _rain_screen;
    _rain_screen = NULL;
    theme_listScrollHeld = false;
    _rain_copy(code_rain.background, code_rain.stand_in);
    return -1;
}

// The rain seen through the page. These two run over the whole page at each
// move of the cursor: with the compiler's NEON loops.
#define RAIN_FAST __attribute__((optimize("O3", "tree-vectorize")))
RAIN_FAST static void _rain_mixLine(uint32_t *__restrict to, const uint32_t *__restrict back,
                                    const uint32_t *__restrict page, const uint8_t *__restrict through, int w)
{
    for (int x = 0; x < w; x++) {
        uint32_t t = through[x];
        t += t >> 7; // 0..256
        to[x] = page[x] + (((((back[x] & 0xFF00FF) * t) >> 8) & 0xFF00FF) |
                           ((((back[x] >> 8) & 0xFF) * t) & 0xFF00));
    }
}

RAIN_FAST static void _rain_throughLine(uint8_t *__restrict through, const uint32_t *__restrict black,
                                        const uint32_t *__restrict white, int w)
{
    for (int x = 0; x < w; x++) {
        int t = (int)((white[x] >> 8) & 0xFF) - (int)((black[x] >> 8) & 0xFF);
        through[x] = t < 0 ? 0 : t;
    }
}

static void _rain_mix(int x0, int y0, int w, int h)
{
    const int step = code_rain.background->pitch / 4, to_step = screen->pitch / 4;
    for (int y = y0; y < y0 + h; y++)
        _rain_mixLine((uint32_t *)screen->pixels + y * to_step + x0,
                      (const uint32_t *)code_rain.background->pixels + y * step + x0,
                      (const uint32_t *)code_rain.over_black->pixels + y * step + x0,
                      code_rain.through + y * 640 + x0, w);
}

// After the passes: what changed on the page, y0 to y1, on the screen.
static void codeRain_page(int y0, int y1)
{
    if (!code_rain.on)
        return;
    const int step = code_rain.over_black->pitch / 4;
    for (int y = y0; y < y1; y++)
        _rain_throughLine(code_rain.through + y * 640, (const uint32_t *)code_rain.over_black->pixels + y * step,
                          (const uint32_t *)code_rain.over_white->pixels + y * step, 640);
    if (SDL_LockSurface(screen) != 0)
        return;
    _rain_mix(0, y0, 640, y1 - y0);
    SDL_UnlockSurface(screen);
}

// The next frame of the rain is due: moved, and mixed in on the screen where
// it changed. After a pause (a dialog, the Look editor) the whole page is.
static bool codeRain_frame(uint32_t now)
{
    if (!code_rain.on || (int32_t)(now - code_rain.due) < -5)
        return false;
    const bool whole = now - code_rain.drawn_at > 250;
    code_rain.due = now - code_rain.due > RAIN_FRAME_MS ? now + RAIN_FRAME_MS : code_rain.due + RAIN_FRAME_MS;
    code_rain.drawn_at = now;
    _rain_move();
    _rain_draw();
    if (SDL_LockSurface(screen) != 0)
        return false;
    if (whole)
        _rain_mix(0, 0, 640, 480);
    else
        for (int r = 0; r < RAIN_ROWS; r++)
            for (int c = 0; c < RAIN_COLUMNS; c++)
                if (code_rain.changed[r][c])
                    _rain_mix(c * RAIN_CELL_W, r * RAIN_CELL_H, RAIN_CELL_W, RAIN_CELL_H);
    SDL_UnlockSurface(screen);
    return true;
}

#endif // TWEAKS_CODE_RAIN_H__
