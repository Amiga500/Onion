#ifndef TWEAKS_SIMPLE_MODE_H__
#define TWEAKS_SIMPLE_MODE_H__

#include <stdbool.h>
#include <stdio.h>
#include <string.h>

// Tweaks opens on six tiles (Look, Home, Play, Screen, System, All
// settings), each a short list of the options most people change; X or the
// "All settings" tile opens every option in menus, as before. The page
// last used is kept: config/.tweaksAllSettings while it is All settings.
#define TWEAKS_ALL_SETTINGS_FLAG ".tweaksAllSettings"

#define TILES_COLS 3

enum {
    TILES_UP,
    TILES_DOWN,
    TILES_LEFT,
    TILES_RIGHT
};

// The tile a direction leads to from pos, of count tiles in rows of
// TILES_COLS. LEFT and RIGHT go along the tiles in reading order, so the
// end of a row leads to the next one; UP and DOWN go to the tile above or
// below, or to the last tile when the row below is shorter. At an edge:
// pos itself.
static inline int tiles_move(int pos, int count, int dir)
{
    if (count <= 0)
        return 0;
    if (pos < 0 || pos >= count)
        return 0;
    switch (dir) {
    case TILES_LEFT:
        return pos > 0 ? pos - 1 : pos;
    case TILES_RIGHT:
        return pos < count - 1 ? pos + 1 : pos;
    case TILES_UP:
        return pos >= TILES_COLS ? pos - TILES_COLS : pos;
    case TILES_DOWN:
        if (pos + TILES_COLS < count)
            return pos + TILES_COLS;
        // a shorter row below: its last tile
        if (pos / TILES_COLS < (count - 1) / TILES_COLS)
            return count - 1;
        return pos;
    default:
        return pos;
    }
}

// A tile's text wider than max_w: characters taken off the end (whole
// UTF-8 characters, then spaces and commas) until it fits with "...".
// width(text, ctx): its width in pixels, negative when it can't be said
// (the text is left as it is then).
static inline void tiles_shorten(char *text, size_t size, int max_w,
                                 int (*width)(const char *, void *), void *ctx)
{
    if (text == NULL || size < 4)
        return;
    int w = width(text, ctx);
    if (w < 0 || w <= max_w)
        return;
    size_t len = strlen(text);
    while (len > 0) {
        do // one UTF-8 character less
            len--;
        while (len > 0 && ((unsigned char)text[len] & 0xC0) == 0x80);
        while (len > 0 && (text[len - 1] == ' ' || text[len - 1] == ','))
            len--;
        if (len + 4 > size)
            continue;
        memcpy(text + len, "...", 4);
        w = width(text, ctx);
        if (w < 0 || w <= max_w)
            return;
    }
}

// The first page in use, read from the flag once. "Reset system tweaks"
// empties the config folder, flag included, then menu_resetAll makes the
// lists again and replays the path: read again there, the flag switched
// to the tiles under a path of All settings (a freed list activated,
// Fable review). A flag that can't be written (card read-only) no longer
// keeps X on the same page either.
typedef struct {
    bool known;
    bool all;
} TweaksRoot;

static inline bool tweaksRoot_all(TweaksRoot *r, bool flag_now)
{
    if (!r->known) {
        r->known = true;
        r->all = flag_now;
    }
    return r->all;
}

// To the other page: the new one (true: All settings)
static inline bool tweaksRoot_switch(TweaksRoot *r, bool flag_now)
{
    r->all = !tweaksRoot_all(r, flag_now);
    return r->all;
}

// Back from the search keyboard (tweaks --search): the search is a row of
// All settings, so Tweaks opens there whatever the flag says now (a reset
// deleted it, a read-only card did not keep it), or the results were lost.
static inline void tweaksRoot_searchReturn(TweaksRoot *r)
{
    r->known = true;
    r->all = true;
}

// Once, for someone who used Tweaks before the tiles: a note on where
// the options went (tweaks.c). Not with the welcome of a first visit,
// which comes instead; config/.tweaksTilesIntro once shown.
#define TWEAKS_TILES_INTRO_FLAG ".tweaksTilesIntro"

static inline bool tiles_introDue(bool used_before, bool intro_shown)
{
    return used_before && !intro_shown;
}

#endif // TWEAKS_SIMPLE_MODE_H__
