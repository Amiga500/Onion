#ifndef TWEAKS_LOOK_LOOKS_H__
#define TWEAKS_LOOK_LOOKS_H__

// The Look editor's first entry, Looks: whole looks to start from, twenty-one
// ready ones and the user's three (config/display/myLook1..3). SDL-free,
// for its test. Icon labels are not part of a look.

#include <stdint.h>
#include <string.h>

#include "./accent_order.h"
#include "./look_parts.h"

typedef struct {
    LookEdit edit;
    uint32_t rgb; // the Custom accent's, when it is the accent
} Look;

#define LOOK_READY 21
#define LOOK_MINE 3
#define LOOK_LIST_MAX (LOOK_READY + LOOK_MINE + 1)

static const char *const LOOK_READY_NAMES[LOOK_READY] = {
    "RedOnion", "RedOnion blue", "Midnight", "Neon", "Sunset", "Forest", "Mono", "Synthwave", "Ocean", "Galaxy", "Aurora",
    "Downtown", "Motherboard", "Summit", "Honey", "Game room", "Northern lights", "Racer", "Storm", "Stage", "Velvet"};

// style, accent (its line in palette.txt), icon set, and lookParts' first
// five fields
static const struct {
    int style, accent, icons;
    const char *parts;
} LOOK_READY_VALUES[LOOK_READY] = {
    {0, 0, 0, "0 0 0000 0000 0000"},     // Classic, Red: as RedOnion came up to 4.6.1
    {3, 1, 2, "17 0 3000 8000 0000"},    // Hexagons with Minimal's cards, Blue: a new installation (new_look in install.sh)
    {5, 13, 0, "0 0 2100 5100 2000"},    // Gradient, Navy
    {4, 14, 0, "0 0 2400 5500 2000"},    // Dark, Fuchsia
    {8, 5, 0, "0 0 0000 5100 2040"},     // Horizon, Orange
    {1, 6, 0, "0 0 4500 4500 2000"},     // Tinted, Green
    {3, 8, 0, "0 6 0000 4200 2000"},     // Minimal with Gradient's white cards, Graphite
    {9, 14, 7, "0 0 6000 7000 4000"},    // Retro, Fuchsia
    {6, 12, 1, "12 0 0000 8000 3000"},   // Waves with Soft's glass, Cyan
    {5, 2, 5, "13 9 0000 7000 5000"},    // Stars with Horizon's cards, Purple
    {6, 3, 6, "0 0 8300 8300 2010"},     // Soft, Teal
    {12, 14, 11, "21 13 b000 b000 9000"}, // City with Neon's cards, Fuchsia
    {16, 6, 13, "28 17 g000 g000 c000"},  // Circuit with Corners' cards, Green
    {13, 1, 12, "20 14 0000 8000 2050"},  // Mountains with Glass's cards, Blue
    {18, 7, 14, "17 19 0000 6000 5000"},  // Hexagons with Base's cards, Gold
    {19, 2, 2, "24 20 0000 3500 b000"},   // Checks with Tiles' cards, Purple
    {14, 3, 18, "22 15 0000 e390 2090"},  // Aurora with Duotone's cards, Teal
    {17, 0, 19, "25 18 0000 f560 a060"},  // Carbon with Stripes' cards, Red
    {11, 8, 16, "29 12 0000 a000 8000"},  // Rain with Inset's cards, Graphite
    {15, 4, 10, "18 16 0000 5000 3000"},  // Bokeh with Round's cards, Pink
    {10, 13, 17, "16 11 0000 9000 7000"}}; // Satin with Raised's cards, Navy

static inline void look_ready(int i, Look *out)
{
    memset(out, 0, sizeof(*out));
    char line[LOOK_LINE_MAX];
    const char set = lookgen_digit(LOOK_READY_VALUES[i].icons);
    snprintf(line, sizeof(line), "%s %c%c%c%c%c%c 0", LOOK_READY_VALUES[i].parts, set, set, set, set, set, set);
    look_load_parts(&out->edit, LOOK_READY_VALUES[i].style, line);
    out->edit.value[LOOK_ACCENT] = accent_findPosition(LOOK_READY_VALUES[i].accent);
}

// The same look on the screen: the style it started from does not count,
// nor the labels
static inline bool look_same(const Look *a, const Look *b, int custom)
{
    for (int p = LOOK_ACCENT; p < LOOK_VALUES; p++)
        if (p != LOOK_LABELS && a->edit.value[p] != b->edit.value[p])
            return false;
    if (memcmp(a->edit.icon, b->edit.icon, sizeof(a->edit.icon)) != 0)
        return false;
    return a->edit.value[LOOK_ACCENT] != custom || a->rgb == b->rgb;
}

// A look of the user's: "style accent RRGGBB" and lookParts' line, the
// accent as accent_fromLook reads it
static inline void look_formatMine(const Look *l, char *out, size_t size)
{
    char parts[LOOK_LINE_MAX];
    look_formatParts(&l->edit, parts, sizeof(parts));
    snprintf(out, size, "%d %d %06X %s", l->edit.value[LOOK_STYLE], ACCENT_IN_LOOK + ACCENT_ORDER[l->edit.value[LOOK_ACCENT]],
             (unsigned int)(l->rgb & 0xFFFFFF), parts);
}

static inline bool look_parseMine(const char *line, Look *out)
{
    int style, accent, at = 0;
    unsigned int rgb;
    memset(out, 0, sizeof(*out));
    if (line == NULL || sscanf(line, "%d %d %6x %n", &style, &accent, &rgb, &at) != 3 || at == 0 ||
        style < 0 || style >= LOOK_STYLES || (accent = accent_fromLook(accent)) < 0)
        return false;
    look_load_parts(&out->edit, style, line + at);
    out->edit.value[LOOK_ACCENT] = accent;
    out->rgb = rgb;
    return true;
}

// What LEFT and RIGHT go through: the ready looks, the user's, and last the
// one being made when it is none of them, so that looking at the others
// does not lose it
typedef struct {
    Look look[LOOK_LIST_MAX];
    int mine[LOOK_LIST_MAX]; // 0..2 for the user's, -1 for the others
    int count;
} LookList;

static inline void look_listAdd(LookList *l, const Look *look, int mine)
{
    if (l->count >= LOOK_LIST_MAX)
        return;
    l->look[l->count] = *look;
    l->mine[l->count++] = mine;
}

static inline int look_listFind(const LookList *l, const Look *look, int custom)
{
    for (int i = 0; i < l->count; i++)
        if (look_same(&l->look[i], look, custom))
            return i;
    return -1;
}

// The one some steps on or back (below 0) from at
static inline int look_listStep(const LookList *l, int at, int steps)
{
    return ((at + steps) % l->count + l->count) % l->count;
}

static inline void look_name(const LookList *l, int i, char *out, size_t size)
{
    if (i < 0 || i >= l->count || (i >= LOOK_READY && l->mine[i] < 0))
        snprintf(out, size, "Custom");
    else if (l->mine[i] >= 0)
        snprintf(out, size, "My look %d", l->mine[i] + 1);
    else
        snprintf(out, size, "%s", LOOK_READY_NAMES[i]);
}

#endif // TWEAKS_LOOK_LOOKS_H__
