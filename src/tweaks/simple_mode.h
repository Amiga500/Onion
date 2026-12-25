#ifndef TWEAKS_SIMPLE_MODE_H__
#define TWEAKS_SIMPLE_MODE_H__

#include <stdbool.h>
#include <stdio.h>
#include <string.h>

// Tweaks opens on six tiles (Look, Home, Games, Buttons, Screen, System):
// every option is under one of them, and X searches for it by name.
#define TILES_COLS 3

// Home > Tabs and menus > Tweaks first page: List, the same six pages as the
// rows of a list
#define TWEAKS_FIRST_LIST_FLAG ".tweaksFirstPageList"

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

// The tiles to draw after a move from one to another: those two, the others
// did not change. moved_from -1: all of them (the page just opened, or
// something else changed on the screen).
static inline bool tiles_redrawn(int tile, int pos, int moved_from)
{
    return moved_from < 0 || tile == pos || tile == moved_from;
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

// Once, for someone who used Tweaks before every option was in the tiles
// (4.6.2): a note on where they went (tweaks.c). Not with the welcome of a
// first visit, which comes instead; config/.tweaksMenuIntro once shown.
#define TWEAKS_TILES_INTRO_FLAG ".tweaksMenuIntro"

static inline bool tiles_introDue(bool used_before, bool intro_shown)
{
    return used_before && !intro_shown;
}

#endif // TWEAKS_SIMPLE_MODE_H__
