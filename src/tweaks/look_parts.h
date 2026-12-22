#ifndef TWEAKS_LOOK_PARTS_H__
#define TWEAKS_LOOK_PARTS_H__

// The Look editor (Tweaks > Look, X, or Look and feel > Look editor...,
// 4.6.2): the theme style taken apart. SDL-free, for its test.
//
// Theme style stays the starting point (config/display/themeStyle); what
// differs from it is in config/display/lookParts, six numbers on a line,
// read by script/accent_color.sh, 0 being the style's own:
//   background  1..7: style 0..6 (its background, bars and popups)
//   cards       1..7: style 0..6 (the home screen's)
//   top bar     1 line, 2 full, 3 rounded
//   bottom bar  1 rectangular, 2 rounded, 3 pill
//   bars color  1 dark, 2 light, 3 accent (for the bars made here)
//   row         1 rounded

#include <stdbool.h>
#include <stdio.h>

#define LOOK_PARTS_CONFIG "display/lookParts"
#define LOOK_STYLES 7

typedef enum { LOOK_LOOKS, // whole looks (look_looks.h), no value of its own
               LOOK_STYLE,
               LOOK_ACCENT,
               LOOK_BACKGROUND,
               LOOK_CARDS,
               LOOK_TOP,
               LOOK_BOTTOM,
               LOOK_COLOUR,
               LOOK_ROW,
               LOOK_LABELS,
               LOOK_PARTS } LookPart;

// What the editor shows: background and cards are styles, never "as the
// style"; bottom is 0 rectangular, 1 rounded, 2 pill
typedef struct {
    int value[LOOK_PARTS];
} LookEdit;

static const char *const LOOK_PART_NAMES[LOOK_PARTS] = {"Looks", "Theme style", "Accent color", "Background", "Home cards", "Top bar", "Bottom bar", "Bars color", "Selected row", "Icon labels"};
static const char *const LOOK_STYLE_NAMES[LOOK_STYLES] = {"Classic", "Tinted", "Focus", "Minimal", "Dark", "Gradient", "Soft"};

// The accents are counted by the caller (their names are in Tweaks' list)
static inline int look_partCount(LookPart part, int accents)
{
    static const int counts[LOOK_PARTS] = {0, LOOK_STYLES, 0, LOOK_STYLES, LOOK_STYLES, 4, 3, 4, 2, 2};
    return part == LOOK_ACCENT ? accents : counts[part];
}

static inline const char *look_valueName(LookPart part, int value)
{
    static const char *const top[] = {"None", "Line", "Full", "Rounded"};
    static const char *const bottom[] = {"Rectangular", "Rounded", "Pill"};
    static const char *const colour[] = {"Style", "Dark", "Light", "Accent"};
    static const char *const row[] = {"Full", "Rounded"};
    static const char *const labels[] = {"Hidden", "Shown"};
    if (value < 0 || value >= look_partCount(part, 0))
        return "";
    switch (part) {
    case LOOK_STYLE:
    case LOOK_BACKGROUND:
    case LOOK_CARDS:
        return LOOK_STYLE_NAMES[value];
    case LOOK_TOP:
        return top[value];
    case LOOK_BOTTOM:
        return bottom[value];
    case LOOK_COLOUR:
        return colour[value];
    case LOOK_ROW:
        return row[value];
    case LOOK_LABELS:
        return labels[value];
    default:
        return "";
    }
}

// The bottom bar a background's style comes with: Classic's is the whole
// width, the others' are rounded
static inline int look_ownBottom(int background)
{
    return background == 0 ? 0 : 1;
}

// The bottom bar as the style draws it: nothing to make
static inline bool look_bottomIsOwn(const LookEdit *e)
{
    return e->value[LOOK_BOTTOM] == look_ownBottom(e->value[LOOK_BACKGROUND]) && e->value[LOOK_COLOUR] == 0;
}

static inline void look_setStyle(LookEdit *e, int style)
{
    e->value[LOOK_STYLE] = e->value[LOOK_BACKGROUND] = e->value[LOOK_CARDS] = style;
    e->value[LOOK_TOP] = e->value[LOOK_COLOUR] = e->value[LOOK_ROW] = 0;
    e->value[LOOK_BOTTOM] = look_ownBottom(style);
}

// The parts from lookParts' line: a number out of range, or a missing
// one, is the style's own. Accent and labels are left as they are.
static inline void look_load_parts(LookEdit *e, int style, const char *line)
{
    static const int max[6] = {LOOK_STYLES, LOOK_STYLES, 3, 3, 3, 1};
    int n[6] = {0};
    if (style < 0 || style >= LOOK_STYLES)
        style = 0;
    look_setStyle(e, style);
    if (line == NULL || sscanf(line, "%d %d %d %d %d %d", &n[0], &n[1], &n[2], &n[3], &n[4], &n[5]) != 6)
        return;
    for (int i = 0; i < 6; i++)
        if (n[i] < 0 || n[i] > max[i])
            n[i] = 0;
    if (n[0] > 0)
        e->value[LOOK_BACKGROUND] = n[0] - 1;
    if (n[1] > 0)
        e->value[LOOK_CARDS] = n[1] - 1;
    e->value[LOOK_TOP] = n[2];
    e->value[LOOK_BOTTOM] = n[3] > 0 ? n[3] - 1 : look_ownBottom(e->value[LOOK_BACKGROUND]);
    e->value[LOOK_COLOUR] = n[4];
    e->value[LOOK_ROW] = n[5];
}

static inline void look_formatParts(const LookEdit *e, char *out, size_t size)
{
    const int *v = e->value;
    snprintf(out, size, "%d %d %d %d %d %d",
             v[LOOK_BACKGROUND] == v[LOOK_STYLE] ? 0 : v[LOOK_BACKGROUND] + 1,
             v[LOOK_CARDS] == v[LOOK_STYLE] ? 0 : v[LOOK_CARDS] + 1, v[LOOK_TOP],
             look_bottomIsOwn(e) ? 0 : v[LOOK_BOTTOM] + 1, v[LOOK_COLOUR], v[LOOK_ROW]);
}

// LEFT and RIGHT: round the values. A style puts every part back to its
// own; the bottom bar follows the background while it is the one it
// comes with.
static inline void look_step(LookEdit *e, LookPart part, int dir, int accents)
{
    int count = look_partCount(part, accents);
    if (count <= 0)
        return;
    int to = (e->value[part] + (dir > 0 ? 1 : count - 1)) % count;
    if (part == LOOK_STYLE) {
        look_setStyle(e, to);
        return;
    }
    bool own = look_bottomIsOwn(e);
    e->value[part] = to;
    if (part == LOOK_BACKGROUND && own)
        e->value[LOOK_BOTTOM] = look_ownBottom(to);
}

#endif // TWEAKS_LOOK_PARTS_H__
