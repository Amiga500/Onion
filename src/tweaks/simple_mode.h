#ifndef TWEAKS_SIMPLE_MODE_H__
#define TWEAKS_SIMPLE_MODE_H__

#include <stdbool.h>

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

// Once, for someone who used Tweaks before the tiles: a note on where
// the options went (tweaks.c). Not with the welcome of a first visit,
// which comes instead; config/.tweaksTilesIntro once shown.
#define TWEAKS_TILES_INTRO_FLAG ".tweaksTilesIntro"

static inline bool tiles_introDue(bool used_before, bool intro_shown)
{
    return used_before && !intro_shown;
}

#endif // TWEAKS_SIMPLE_MODE_H__
