#ifndef TWEAKS_LOOK_LOOKS_H__
#define TWEAKS_LOOK_LOOKS_H__

// The Look editor's first entry, Looks: whole looks to start from, six
// ready ones and the user's three (config/display/myLook1..3). SDL-free,
// for its test. Icon labels are not part of a look.

#include <stdint.h>
#include <string.h>

#include "./look_parts.h"

typedef struct {
    LookEdit edit;
    uint32_t rgb; // the Custom accent's, when it is the accent
} Look;

#define LOOK_READY 6
#define LOOK_MINE 3
#define LOOK_LIST_MAX (LOOK_READY + LOOK_MINE + 1)

static const char *const LOOK_READY_NAMES[LOOK_READY] = {"RedOnion", "Midnight", "Neon", "Sunset", "Forest", "Mono"};

// style, accent (its place in Tweaks' list), background, cards, top bar,
// bottom bar, bars color, row
static const int LOOK_READY_VALUES[LOOK_READY][8] = {
    {0, 0, 0, 0, 0, 0, 0, 0},   // Classic, Red: as RedOnion comes
    {5, 10, 5, 5, 1, 2, 1, 1},  // Gradient, Navy
    {4, 12, 4, 4, 1, 2, 3, 1},  // Dark, Fuchsia
    {5, 2, 5, 5, 0, 2, 1, 1},   // Gradient, Orange
    {1, 6, 1, 1, 3, 1, 3, 1},   // Tinted, Green
    {3, 14, 3, 5, 0, 1, 2, 1}}; // Minimal with Gradient's white cards, Graphite

static inline void look_ready(int i, Look *out)
{
    memset(out, 0, sizeof(*out));
    memcpy(&out->edit.value[LOOK_STYLE], LOOK_READY_VALUES[i], sizeof(LOOK_READY_VALUES[i]));
}

// The same look on the screen: the style it started from does not count,
// nor the labels
static inline bool look_same(const Look *a, const Look *b, int custom)
{
    for (int p = LOOK_ACCENT; p <= LOOK_ROW; p++)
        if (a->edit.value[p] != b->edit.value[p])
            return false;
    if (memcmp(a->edit.icon, b->edit.icon, sizeof(a->edit.icon)) != 0)
        return false;
    return a->edit.value[LOOK_ACCENT] != custom || a->rgb == b->rgb;
}

// A look of the user's: "style accent RRGGBB" and lookParts' line
static inline void look_formatMine(const Look *l, char *out, size_t size)
{
    char parts[64];
    look_formatParts(&l->edit, parts, sizeof(parts));
    snprintf(out, size, "%d %d %06X %s", l->edit.value[LOOK_STYLE], l->edit.value[LOOK_ACCENT],
             (unsigned int)(l->rgb & 0xFFFFFF), parts);
}

static inline bool look_parseMine(const char *line, int accents, Look *out)
{
    int style, accent, at = 0;
    unsigned int rgb;
    memset(out, 0, sizeof(*out));
    if (line == NULL || sscanf(line, "%d %d %6x %n", &style, &accent, &rgb, &at) != 3 || at == 0 ||
        style < 0 || style >= LOOK_STYLES || accent < 0 || accent >= accents)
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
