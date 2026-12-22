#ifndef TWEAKS_ACCENT_PALETTE_H__
#define TWEAKS_ACCENT_PALETTE_H__

// Tweaks > Look and feel > Custom color...: the palette, the first page of
// the Custom accent (4.6.2). 14 hues and a column of greys in 5 rows, light
// to dark; hue, saturation and brightness by hand are behind X (Fine tune).
//
// The page opens on the cell closest to the colour in use, which stays the
// one shown until the cursor moves: a colour between the cells is not
// changed by opening the page and pressing A. A colour that cannot be read
// with white text is saved as Balance makes it (accent_balance.h), and the
// page shows both before A is pressed.

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "./accent_custom.h"

#define ACCENT_PAL_COLS 15
#define ACCENT_PAL_ROWS 5
#define ACCENT_PAL_CELLS (ACCENT_PAL_COLS * ACCENT_PAL_ROWS)

typedef enum { ACCENT_PAL_UP,
               ACCENT_PAL_DOWN,
               ACCENT_PAL_LEFT,
               ACCENT_PAL_RIGHT } AccentPalDir;

typedef struct {
    uint32_t start; // the colour in use when the page was opened
    int cell;
    bool moved; // the cell's colour is picked, not start
} AccentPalette;

static inline uint32_t accentPal_colour(int cell)
{
    static const int hues[ACCENT_PAL_COLS - 1] = {0, 18, 32, 46, 75, 115, 150, 172, 195, 215, 240, 265, 290, 325};
    static const double sv[ACCENT_PAL_ROWS][2] = {{.55, .95}, {.72, .88}, {.85, .74}, {.88, .60}, {.88, .46}};
    static const double grey[ACCENT_PAL_ROWS] = {.72, .60, .50, .42, .34};
    // Where these would be too dark (their light shade hard to read on the
    // dark panels): readable ones of the same hue instead, the last row less
    // saturated, or the blues would all be the same colour
    static const struct {
        int row, col;
        uint32_t rgb;
    } instead[] = {
        {1, 10, 0x4C4CEA}, {2, 10, 0x5F5FBD}, {2, 11, 0x7B4CBD}, {3, 0, 0xA42525}, {3, 9, 0x1651A3}, {3, 10, 0x3C3CBB}, {3, 11, 0x662DB7}, {3, 12, 0x8C23A1}, {3, 13, 0xA01F6A}, {4, 0, 0x874444}, {4, 1, 0x814B33}, {4, 2, 0x7E4F18}, {4, 8, 0x046180}, {4, 9, 0x415B81}, {4, 10, 0x4E4E93}, {4, 11, 0x65478F}, {4, 12, 0x7C4487}, {4, 13, 0x844269}, {4, 14, 0x545C6D}};
    int row = cell / ACCENT_PAL_COLS, col = cell % ACCENT_PAL_COLS;
    for (unsigned int i = 0; i < sizeof(instead) / sizeof(instead[0]); i++)
        if (instead[i].row == row && instead[i].col == col)
            return instead[i].rgb;
    if (col == ACCENT_PAL_COLS - 1)
        return agen_fromHsv(220 / 360.0, .10, grey[row]);
    return agen_fromHsv(hues[col] / 360.0, sv[row][0], sv[row][1]);
}

// Too light for white text: saved darker (the dot on its cell). The other
// cells are saved as they are.
static inline bool accentPal_tooLight(uint32_t rgb)
{
    return agen_contrast(0xFFFFFF, rgb) < AGEN_MIN_TEXT;
}

// The cell that looks closest to a colour (OKLab)
static inline int accentPal_nearest(uint32_t rgb)
{
    double want[3], best_d = -1;
    int best = 0;
    agen_oklab(rgb, want);
    for (int i = 0; i < ACCENT_PAL_CELLS; i++) {
        double lab[3], d = 0;
        agen_oklab(accentPal_colour(i), lab);
        for (int k = 0; k < 3; k++)
            d += (lab[k] - want[k]) * (lab[k] - want[k]);
        if (best_d < 0 || d < best_d) {
            best = i;
            best_d = d;
        }
    }
    return best;
}

static inline void accentPal_open(AccentPalette *p, uint32_t rgb)
{
    p->start = rgb & 0xFFFFFF;
    p->cell = accentPal_nearest(p->start);
    p->moved = false;
}

// LEFT and RIGHT go round in the row, UP and DOWN stop at the edges.
// False when nothing changed.
static inline bool accentPal_move(AccentPalette *p, AccentPalDir dir)
{
    int row = p->cell / ACCENT_PAL_COLS, col = p->cell % ACCENT_PAL_COLS;
    switch (dir) {
    case ACCENT_PAL_UP:
        row = row > 0 ? row - 1 : 0;
        break;
    case ACCENT_PAL_DOWN:
        row = row < ACCENT_PAL_ROWS - 1 ? row + 1 : row;
        break;
    case ACCENT_PAL_LEFT:
        col = (col + ACCENT_PAL_COLS - 1) % ACCENT_PAL_COLS;
        break;
    case ACCENT_PAL_RIGHT:
        col = (col + 1) % ACCENT_PAL_COLS;
        break;
    }
    int to = row * ACCENT_PAL_COLS + col;
    if (to == p->cell)
        return false;
    p->cell = to;
    p->moved = true;
    return true;
}

static inline uint32_t accentPal_picked(const AccentPalette *p)
{
    return p->moved ? accentPal_colour(p->cell) : p->start;
}

// The colour A saves: the one picked, or the closest readable one with its
// hue. The cells' answers are written here, for a held key on the console
// (test_accent_palette checks them against Balance).
static inline uint32_t accentPal_saved(const AccentPalette *p)
{
    static const uint32_t cells[ACCENT_PAL_CELLS] = {
        0xD64040,
        0xC1572A,
        0xB36206,
        0x947201,
        0x668019,
        0x138A08,
        0x228755,
        0x298478,
        0x0480A9,
        0x3C77C8,
        0x6666EB,
        0x9157E2,
        0xB93DD2,
        0xCC3E91,
        0x707785,
        0xDC3838,
        0xC65322,
        0xB36206,
        0x947200,
        0x628103,
        0x138A08,
        0x018945,
        0x1A8577,
        0x0480A9,
        0x3576D1,
        0x4C4CEA,
        0x823FE0,
        0xBD35D8,
        0xD53091,
        0x727780,
        0xBD1C1C,
        0xBD4C1C,
        0xB36204,
        0x937205,
        0x628103,
        0x128A06,
        0x018945,
        0x038674,
        0x0480A9,
        0x1C5FBD,
        0x5F5FBD,
        0x7B4CBD,
        0xA21CBD,
        0xBD1C7A,
        0x727780,
        0xA42525,
        0x993B12,
        0x995A12,
        0x947201,
        0x628104,
        0x138A07,
        0x018945,
        0x038674,
        0x127799,
        0x1651A3,
        0x3C3CBB,
        0x662DB7,
        0x8C23A1,
        0xA01F6A,
        0x60646B,
        0x874444,
        0x814B33,
        0x7E4F18,
        0x755D0E,
        0x5B750E,
        0x17750E,
        0x0E7542,
        0x0E7568,
        0x046180,
        0x415B81,
        0x4E4E93,
        0x65478F,
        0x7C4487,
        0x844269,
        0x545C6D,
    };
    return p->moved ? cells[p->cell] : accentCustom_saved(p->start);
}

#endif // TWEAKS_ACCENT_PALETTE_H__
