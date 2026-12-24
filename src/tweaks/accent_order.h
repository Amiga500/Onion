#ifndef TWEAKS_ACCENT_ORDER_H__
#define TWEAKS_ACCENT_ORDER_H__

// Tweaks lists the accent colours in rainbow order; the number saved
// (config/display/accentColor) is the colour's line in
// res/accent/palette.txt, where new colours are added at the end so a saved
// choice keeps its colour: red, blue, purple, teal, pink, orange, green,
// gold, graphite, coral, brown, olive, cyan, navy, fuchsia, then (4.6.2)
// scarlet, forest, petrol, indigo, violet, orchid, plum, rose.
// Custom (4.6.2) last, after them: its colour is chosen in Custom color...
// (accent_custom.h), number 99, past palette.txt's lines.

#include <stdbool.h>

#define ACCENT_CUSTOM_INDEX 99
static const int ACCENT_ORDER[] = {0, 15, 9, 5, 10, 7, 11, 16, 6, 3, 12, 17, 1, 13, 18, 2, 19, 20, 21, 14, 4, 22, 8, ACCENT_CUSTOM_INDEX};
#define ACCENT_COUNT ((int)(sizeof(ACCENT_ORDER) / sizeof(ACCENT_ORDER[0])))

// The colours with their pictures in res/accent; the ones after them are
// made on the console, as Custom's
#define ACCENT_WITH_PICTURES 15
static inline bool accent_isMade(int palette_index)
{
    return palette_index >= ACCENT_WITH_PICTURES;
}

// The row of Tweaks' list for a saved colour, -1 for an unknown one
static inline int accent_findPosition(int palette_index)
{
    for (int i = 0; i < ACCENT_COUNT; i++)
        if (ACCENT_ORDER[i] == palette_index)
            return i;
    return -1;
}

// The accent of the user's looks (look_looks.h) was written as its row in
// the list of 4.6.2-tester1; now as its number + 100. -1 for neither
#define ACCENT_IN_LOOK 100
static inline int accent_fromLook(int saved)
{
    static const int rows[] = {0, 9, 5, 10, 7, 11, 6, 3, 12, 1, 13, 2, 14, 4, 8, ACCENT_CUSTOM_INDEX};
    if (saved >= 0 && saved < (int)(sizeof(rows) / sizeof(rows[0])))
        return accent_findPosition(rows[saved]);
    return saved >= ACCENT_IN_LOOK ? accent_findPosition(saved - ACCENT_IN_LOOK) : -1;
}

#endif // TWEAKS_ACCENT_ORDER_H__
