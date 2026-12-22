#ifndef TWEAKS_LOOK_PARTS_H__
#define TWEAKS_LOOK_PARTS_H__

// The Look editor (Tweaks > Look > Look editor...,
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
// and, when an icon of the home screen is not the theme's own, six digits,
// one for each tab (LOOKGEN_TABS): 1..4 its other icons (theme/look_gen.h).

#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#define LOOK_PARTS_CONFIG "display/lookParts"
#define LOOK_STYLES 7
#define LOOK_TABS 6  // as LOOKGEN_TABS and LOOKGEN_ICONS (theme/look_gen.h)
#define LOOK_ICON_SETS 4

typedef enum { LOOK_LOOKS, // whole looks (look_looks.h), no value of its own
               LOOK_STYLE,
               LOOK_ACCENT,
               LOOK_BACKGROUND,
               LOOK_CARDS,
               LOOK_TOP,
               LOOK_BOTTOM,
               LOOK_COLOUR,
               LOOK_ROW,
               LOOK_ICONS, // in icon[], one for each tab
               LOOK_LABELS,
               LOOK_PARTS } LookPart;

// What the editor shows: background and cards are styles, never "as the
// style"; bottom is 0 rectangular, 1 rounded, 2 pill
typedef struct {
    int value[LOOK_PARTS];
    int icon[LOOK_TABS]; // 0 the theme's own, 1..4
} LookEdit;

static const char *const LOOK_PART_NAMES[LOOK_PARTS] = {"Looks", "Theme style", "Accent color", "Background", "Home cards", "Top bar", "Bottom bar", "Bars color", "Selected row", "Icons", "Icon labels"};
static const char *const LOOK_STYLE_NAMES[LOOK_STYLES] = {"Classic", "Tinted", "Focus", "Minimal", "Dark", "Gradient", "Soft"};

// The icons: a set changes all of them, and each can be chosen by itself
static const char *const LOOK_ICON_SET_NAMES[LOOK_ICON_SETS + 1] = {"Original", "Modern", "Arcade", "Retro", "Collector"};
static const char *const LOOK_TAB_NAMES[LOOK_TABS] = {"Recents", "Favorites", "Games", "Expert", "Apps", "Settings"};
static const char *const LOOK_ICON_NAMES[LOOK_TABS][LOOK_ICON_SETS + 1] = {
    {"Original", "Clock", "Play", "Hourglass", "Stack"},
    {"Original", "Heart", "Trophy", "Crown", "Bookmark"},
    {"Original", "Gamepad", "Cabinet", "Joystick", "Cartridge"},
    {"Original", "Chip", "Bolt", "Terminal", "Flask"},
    {"Original", "Blocks", "Rocket", "Puzzle", "Toolbox"},
    {"Original", "Sliders", "Gear", "Wrench", "Switches"}};

// The set all the icons are of, or -1 (mixed)
static inline int look_iconSet(const int icon[LOOK_TABS])
{
    for (int i = 1; i < LOOK_TABS; i++)
        if (icon[i] != icon[0])
            return -1;
    return icon[0];
}

// LEFT and RIGHT on Icons: the sets, then the user's mix when there is one,
// so that looking at the sets does not lose it
static inline void look_stepIcons(LookEdit *e, int mix[LOOK_TABS], int dir)
{
    const int now = look_iconSet(e->icon);
    if (now < 0)
        memcpy(mix, e->icon, sizeof(e->icon));
    const int count = LOOK_ICON_SETS + 1 + (look_iconSet(mix) < 0 ? 1 : 0);
    const int to = ((now < 0 ? LOOK_ICON_SETS + 1 : now) + (dir > 0 ? 1 : count - 1)) % count;
    for (int i = 0; i < LOOK_TABS; i++)
        e->icon[i] = to > LOOK_ICON_SETS ? mix[i] : to;
}

// UP and DOWN on one icon
static inline void look_stepIcon(LookEdit *e, int tab, int dir)
{
    if (tab >= 0 && tab < LOOK_TABS)
        e->icon[tab] = (e->icon[tab] + (dir > 0 ? 1 : LOOK_ICON_SETS)) % (LOOK_ICON_SETS + 1);
}

// The accents are counted by the caller (their names are in Tweaks' list)
static inline int look_partCount(LookPart part, int accents)
{
    static const int counts[LOOK_PARTS] = {0, LOOK_STYLES, 0, LOOK_STYLES, LOOK_STYLES, 4, 3, 4, 2, 0, 2};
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
// one, is the style's own; the icons' digits missing or damaged, the
// theme's. Accent and labels are left as they are.
static inline void look_load_parts(LookEdit *e, int style, const char *line)
{
    static const int max[6] = {LOOK_STYLES, LOOK_STYLES, 3, 3, 3, 1};
    int n[6] = {0}, at = 0;
    char icons[LOOK_TABS + 2] = "";
    if (style < 0 || style >= LOOK_STYLES)
        style = 0;
    look_setStyle(e, style);
    memset(e->icon, 0, sizeof(e->icon));
    if (line == NULL || sscanf(line, "%d %d %d %d %d %d%n", &n[0], &n[1], &n[2], &n[3], &n[4], &n[5], &at) != 6)
        return;
    if (sscanf(line + at, " %7s", icons) == 1 && strlen(icons) == LOOK_TABS && strspn(icons, "01234") == LOOK_TABS)
        for (int i = 0; i < LOOK_TABS; i++)
            e->icon[i] = icons[i] - '0';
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
    if (look_iconSet(e->icon) == 0)
        return; // as before the icons: nothing to make again at an update
    size_t len = strlen(out);
    snprintf(out + len, size - len, " %d%d%d%d%d%d", e->icon[0], e->icon[1], e->icon[2], e->icon[3], e->icon[4], e->icon[5]);
}

// The line of a whole style (Tweaks' Theme style): every part the style's
// own, the home icons of the line it replaces kept
static inline void look_styleParts(const char *line, char *out, size_t size)
{
    LookEdit e = {.value = {0}};
    look_load_parts(&e, 0, line);
    look_setStyle(&e, 0);
    look_formatParts(&e, out, size);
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
