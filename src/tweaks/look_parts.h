#ifndef TWEAKS_LOOK_PARTS_H__
#define TWEAKS_LOOK_PARTS_H__

// The Look editor (Tweaks > Look > Look editor...,
// 4.6.2): the theme style taken apart. SDL-free, for its test.
//
// Theme style stays the starting point (config/display/themeStyle); what
// differs from it is in config/display/lookParts, one line read by
// script/accent_color.sh, 0 being the style's own:
//   background  1..10 style 0..9 (its background, bars and popups), 11..61
//               one of the others (theme/look_scene.h), 99 the picture
//   cards       1..10 style 0..9 (the home screen's), 11..20 one of the
//               others (theme/look_gen.h)
//   top bar     four digits, a after 9: shape + 1, color, fill, opacity
//   bottom bar  the same
//   row         the same (their values: theme/look_gen.h)
//   icons       six digits, one for each tab (LOOKGEN_TABS): 1..9, a..j
//               its other icons (theme/look_gen.h)
//   darken      the picture: 0 no, 1 a little, 2 a lot; the backgrounds
//               11..61: how strong, 0 strong, 1 medium, 2 light
//   picture     its name in the card's Backgrounds folder, to the end of
//               the line
// The numbers are on the card of who has the editor already: new values go
// at the end. The styles from 10 on have a line that says every part.

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "theme/look_gen.h"

#define LOOK_PARTS_CONFIG "display/lookParts"
#define LOOK_STYLES 20
#define LOOK_OWN_PICTURES 10 // the first ten styles have a background and cards of their own, numbered as they are
#define LOOK_BACKGROUNDS 61  // the ten styles', then fifty-one more
#define LOOK_CARDS_KINDS 20  // the ten styles', then ten more
#define LOOK_TABS LOOKGEN_TABS
#define LOOK_ICON_SETS (LOOKGEN_ICONS - 1)
#define LOOK_PICTURES_MAX 50
#define LOOK_PICTURE_NAME 81
#define LOOK_LINE_MAX 160

typedef enum { LOOK_LOOKS, // whole looks (look_looks.h), no value of its own
               LOOK_STYLE,
               LOOK_ACCENT,
               LOOK_BACKGROUND,
               LOOK_CARDS,
               LOOK_TOP,
               LOOK_BOTTOM,
               LOOK_ROW,
               LOOK_ICONS, // in icon[], one for each tab
               LOOK_LABELS,
               LOOK_PARTS,
               // behind X: the details of a part
               LOOK_DARKEN = LOOK_PARTS,
               LOOK_INTENSITY,
               LOOK_TOP_COLOUR,
               LOOK_TOP_FILL,
               LOOK_TOP_OPACITY,
               LOOK_BOTTOM_COLOUR,
               LOOK_BOTTOM_FILL,
               LOOK_BOTTOM_OPACITY,
               LOOK_ROW_COLOUR,
               LOOK_ROW_FILL,
               LOOK_ROW_OPACITY,
               LOOK_VALUES } LookPart;

// What the editor shows: background and cards are styles, never "as the
// style"; the bars and the row are shapes of look_gen.h
typedef struct {
    int value[LOOK_VALUES];
    int icon[LOOK_TABS]; // 0 the theme's own, 1..LOOK_ICON_SETS
} LookEdit;

// The user's pictures, by name: the backgrounds after LOOK_BACKGROUNDS
typedef struct {
    char name[LOOK_PICTURES_MAX][LOOK_PICTURE_NAME];
    int count;
} LookPictures;
static LookPictures look_pictures;

// A picture of the folder added; with the list full only the one in use
// (wanted), in the place of the last: not found, it was dropped at the next A
static inline void look_addPicture(LookPictures *p, const char *name, const char *wanted)
{
    if (strlen(name) >= LOOK_PICTURE_NAME)
        return;
    if (p->count < LOOK_PICTURES_MAX)
        strcpy(p->name[p->count++], name);
    else if (strcmp(name, wanted) == 0)
        strcpy(p->name[LOOK_PICTURES_MAX - 1], name);
}

// The picture of a line of parts, "" when it has none
static inline const char *look_linePicture(const char *line)
{
    int at = 0;
    return sscanf(line, "99 %*d %*s %*s %*s %*s %*d%n", &at) == 0 && at > 0 && line[at] == ' ' ? line + at + 1 : "";
}

// The tab whose icon is changed first: Games, or the first one shown
static inline int look_firstTab(const int *tabs, int count)
{
    for (int i = 0; i < count; i++)
        if (tabs[i] == 2)
            return 2;
    return count > 0 ? tabs[0] : 2;
}

static const char *const LOOK_PART_NAMES[LOOK_VALUES] = {
    "Looks", "Theme style", "Accent color", "Background", "Home cards", "Top bar", "Bottom bar", "Selected row",
    "Icons", "Icon labels", "Darken", "Intensity", "Color", "Fill", "Opacity", "Color", "Fill", "Opacity", "Color", "Fill", "Opacity"};
#define LOOK_OWN_NAMES "Classic", "Tinted", "Focus", "Minimal", "Dark", "Gradient", "Soft", "Outline", "Horizon", "Retro"
static const char *const LOOK_STYLE_NAMES[LOOK_STYLES] = {
    LOOK_OWN_NAMES, "Raised", "Inset", "Neon", "Glass", "Duotone", "Round", "Corners", "Racing", "Peaks", "Tiles"};
static const char *const LOOK_BACKGROUND_NAMES[LOOK_BACKGROUNDS] = {
    LOOK_OWN_NAMES, "Stripes", "Waves", "Stars", "App icons", "Line icons",
    "Satin", "Hexagons", "Bokeh", "Rays", "Mountains", "City", "Aurora", "Contours", "Checks", "Carbon",
    "Pixels", "Diamonds", "Circuit", "Rain", "Dunes", "Sunset", "Lightning", "Terrain", "Star map", "Low poly",
    "Equalizer", "Bricks", "Maze", "Gamepads", "Pines", "Snow", "Triangles", "Halftone",
    "Aliens", "Cartridges", "Cassettes", "Arcade", "Hearts", "Sound", "Polka dots", "Terrazzo", "Camo",
    "Crystals", "Rockets", "Comets", "Papercut", "Origami", "CRT", "Code rain", "Mosaic", "Puzzle"};
static const char *const LOOK_CARDS_NAMES[LOOK_CARDS_KINDS] = {
    LOOK_OWN_NAMES, "Raised", "Inset", "Neon", "Glass", "Duotone", "Round", "Corners", "Stripes", "Base", "Tiles"};

// The styles from Raised on are put together from the parts: lookParts'
// first five fields. In accent_color.sh too, for a style without its line.
static const char *const LOOK_STYLE_PARTS[LOOK_STYLES - LOOK_OWN_PICTURES] = {
    "16 11 0000 9000 7000",  // Raised
    "27 12 0000 a000 8000",  // Inset
    "21 13 b000 b000 9000",  // Neon
    "18 14 0000 8000 2000",  // Glass
    "22 15 0000 4390 2090",  // Duotone
    "19 16 0000 5000 3000",  // Round
    "17 17 g000 g000 c000",  // Corners
    "25 18 0000 f560 a060",  // Racing
    "20 19 0000 6000 5000",  // Peaks
    "26 20 0000 3500 0000"}; // Tiles

// The icons: a set changes all of them, and each can be chosen by itself
static const char *const LOOK_ICON_SET_NAMES[LOOK_ICON_SETS + 1] = {
    "Original", "Modern", "Arcade", "Retro", "Collector", "Quest", "Neon", "Pixel", "Pocket", "Studio",
    "Hi-fi", "Cinema", "Travel", "Space", "Garden", "School", "Workshop", "Treasure", "Lucky", "Hero"};
static const char *const LOOK_TAB_NAMES[LOOK_TABS] = {"Recents", "Favorites", "Games", "Expert", "Apps", "Settings"};
static const char *const LOOK_ICON_NAMES[LOOK_TABS][LOOK_ICON_SETS + 1] = {
    {"Original", "Clock", "Play", "Hourglass", "Stack", "History", "Rewind", "Floppy", "Watch", "Calendar",
     "Cassette", "Film", "Photo", "Moon", "Eye", "Digital", "Stopwatch", "Return", "Refresh", "Alarm"},
    {"Original", "Heart", "Trophy", "Crown", "Bookmark", "Diamond", "Flame", "Sparkle", "Medal", "Thumb",
     "Hearts", "Badge", "Flag", "Comet", "Flower", "Smile", "Pin", "Ring", "Clover", "Gift"},
    {"Original", "Gamepad", "Cabinet", "Joystick", "Cartridge", "Dice", "Ghost", "Invader", "D-pad", "Classic pad",
     "Disc", "TV", "Wheel", "Handheld", "Pawn", "Bricks", "Coin", "Cards", "Sword", "Bomb"},
    {"Original", "Chip", "Bolt", "Terminal", "Flask", "Key", "Atom", "Code", "Shield", "Target",
     "Plug", "Bulb", "Compass", "Robot", "Bug", "Cap", "Magnifier", "Padlock", "Branch", "Layers"},
    {"Original", "Blocks", "Rocket", "Puzzle", "Toolbox", "Cube", "Window", "Folder", "Bag", "Wand",
     "Music", "Camera", "Globe", "Planet", "Cloud", "Book", "Grid", "Shop", "Palette", "Plane"},
    {"Original", "Sliders", "Gear", "Wrench", "Switches", "Nut", "Gauge", "Knob", "Faders", "Tools",
     "Equalizer", "Speaker", "Gears", "Satellite", "Roller", "Hammer", "Lever", "Pencil", "Driver", "Checklist"}};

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

// LEFT and RIGHT on one icon
static inline void look_stepIcon(LookEdit *e, int tab, int dir)
{
    if (tab >= 0 && tab < LOOK_TABS)
        e->icon[tab] = (e->icon[tab] + (dir > 0 ? 1 : LOOK_ICON_SETS)) % (LOOK_ICON_SETS + 1);
}

// The accents are counted by the caller (their names are in Tweaks' list)
static inline int look_partCount(LookPart part, int accents)
{
    switch (part) {
    case LOOK_STYLE:
        return LOOK_STYLES;
    case LOOK_CARDS:
        return LOOK_CARDS_KINDS;
    case LOOK_ACCENT:
        return accents;
    case LOOK_BACKGROUND:
        return LOOK_BACKGROUNDS + look_pictures.count;
    case LOOK_TOP:
    case LOOK_BOTTOM:
        return LOOKGEN_BAR_SHAPES;
    case LOOK_ROW:
        return LOOKGEN_ROW_SHAPES;
    case LOOK_LABELS:
        return 2;
    case LOOK_DARKEN:
    case LOOK_INTENSITY:
        return 3;
    case LOOK_TOP_COLOUR:
    case LOOK_BOTTOM_COLOUR:
    case LOOK_ROW_COLOUR:
        return LOOKGEN_COLOURS;
    case LOOK_TOP_FILL:
    case LOOK_BOTTOM_FILL:
    case LOOK_ROW_FILL:
        return LOOKGEN_FILLS;
    case LOOK_TOP_OPACITY:
    case LOOK_BOTTOM_OPACITY:
    case LOOK_ROW_OPACITY:
        return LOOKGEN_OPACITIES;
    default:
        return 0;
    }
}

static inline bool look_isPicture(const LookEdit *e)
{
    return e->value[LOOK_BACKGROUND] >= LOOK_BACKGROUNDS;
}

// Stripes and the others that are only backgrounds
static inline bool look_isScene(const LookEdit *e)
{
    return e->value[LOOK_BACKGROUND] >= LOOK_OWN_PICTURES && !look_isPicture(e);
}

// The details X opens on a part as it is: the first one, or -1. How many.
static inline int look_details(const LookEdit *e, LookPart part, int *count)
{
    *count = 3;
    if (part == LOOK_BACKGROUND && look_isPicture(e)) {
        *count = 1;
        return LOOK_DARKEN;
    }
    if (part == LOOK_BACKGROUND && look_isScene(e)) {
        *count = 1;
        return LOOK_INTENSITY;
    }
    if (part == LOOK_TOP && e->value[LOOK_TOP] != LOOKGEN_NONE)
        return LOOK_TOP_COLOUR;
    if (part == LOOK_BOTTOM && e->value[LOOK_BOTTOM] != LOOKGEN_NONE)
        return LOOK_BOTTOM_COLOUR;
    if (part == LOOK_ROW)
        return LOOK_ROW_COLOUR;
    *count = 0;
    return -1;
}

// The rows of the page X opens on a part: the part itself, then its details
#define LOOK_ROWS_MAX 4
static inline int look_detailRows(const LookEdit *e, LookPart part, int rows[LOOK_ROWS_MAX])
{
    int count, first = look_details(e, part, &count);
    rows[0] = part;
    for (int i = 0; i < count; i++)
        rows[i + 1] = first + i;
    return count + 1;
}

static inline bool look_isColour(int part)
{
    return part == LOOK_TOP_COLOUR || part == LOOK_BOTTOM_COLOUR || part == LOOK_ROW_COLOUR;
}

// Where on a 640x480 screen a part is, for its small pictures, 4 by 3: the
// left end of a bar or of the rows; the whole screen for the others
static inline void look_partArea(int part, int area[4])
{
    static const int all[4] = {0, 0, 640, 480}, top[4] = {0, 0, 200, 150}, bottom[4] = {0, 330, 200, 150}, row[4] = {0, 75, 200, 150};
    const bool bars = part >= LOOK_TOP_COLOUR && part < LOOK_VALUES;
    const int *is = part == LOOK_TOP || (bars && part <= LOOK_TOP_OPACITY)                   ? top
                    : part == LOOK_BOTTOM || (bars && part <= LOOK_BOTTOM_OPACITY && part > LOOK_TOP_OPACITY) ? bottom
                    : part == LOOK_ROW || (bars && part > LOOK_BOTTOM_OPACITY)               ? row
                                                                                              : all;
    memcpy(area, is, 4 * sizeof(int));
}

// Outline's page can't be told from Dark's, so of the two only Dark's is
// offered: the places the backgrounds have, from 0, skip it. The style keeps
// it, and a look that has it does too.
#define LOOK_BACKGROUND_TWIN 7
static inline int look_backgroundAt(int place)
{
    return place + (place >= LOOK_BACKGROUND_TWIN ? 1 : 0);
}

static inline int look_backgroundPlace(int background)
{
    return background == LOOK_BACKGROUND_TWIN ? 4 : background - (background > LOOK_BACKGROUND_TWIN ? 1 : 0);
}

// The page with all the backgrounds, X on Background: rows of four small
// ones, three rows on the screen. The arrows go round: LEFT and RIGHT one by
// one, UP and DOWN by a row, to the last one where a row is shorter.
#define LOOK_GRID_COLUMNS 4
#define LOOK_GRID_ROWS 3
static inline int look_gridMove(int at, int count, int right, int down)
{
    const int last_row = (count - 1) / LOOK_GRID_COLUMNS * LOOK_GRID_COLUMNS, column = at % LOOK_GRID_COLUMNS;
    if (right != 0)
        return (at + (right > 0 ? 1 : count - 1)) % count;
    if (down > 0)
        at = at >= last_row ? column : at + LOOK_GRID_COLUMNS;
    else if (down < 0)
        at = at < LOOK_GRID_COLUMNS ? last_row + column : at - LOOK_GRID_COLUMNS;
    return at < count ? at : count - 1;
}

// The first row shown, moved only as much as it takes to show the one at
static inline int look_gridTop(int top, int at)
{
    const int row = at / LOOK_GRID_COLUMNS;
    return row < top ? row : row >= top + LOOK_GRID_ROWS ? row - LOOK_GRID_ROWS + 1 : top;
}

// The small backgrounds are drawn lighter than they are: made to stay behind
// white text, at that size they were lost in the dark page. What is darkest
// gets LOOK_THUMB_LIFT tenths of its light, the drawing over it as much as it
// takes to be seen, LOOK_THUMB_MOST at most; a colour keeps its hue.
#define LOOK_THUMB_LIFT 16
#define LOOK_THUMB_MOST 45
#define LOOK_THUMB_TOP 170
static inline void look_thumbLight(uint32_t *pixels, int count) // 32 bits, the high ones not a colour
{
    int many[256] = {0}, to[256], low = 0, high = 255;
#define LOOK_MOST(p) (((p) & 255) > ((p) >> 8 & 255) ? ((p) & 255) > ((p) >> 16 & 255) ? (p) & 255 : (p) >> 16 & 255 : ((p) >> 8 & 255) > ((p) >> 16 & 255) ? (p) >> 8 & 255 : (p) >> 16 & 255)
    for (int i = 0; i < count; i++)
        many[LOOK_MOST(pixels[i])]++;
    for (int sum = many[0]; low < 255 && sum * 20 < count;)
        sum += many[++low];
    for (int sum = many[255]; high > low && sum * 100 < count;)
        sum += many[--high];
    const int base = low * LOOK_THUMB_LIFT;
    int gain = high > low ? (LOOK_THUMB_TOP * 10 - base) / (high - low) : LOOK_THUMB_LIFT;
    gain = gain < LOOK_THUMB_LIFT ? LOOK_THUMB_LIFT : gain > LOOK_THUMB_MOST ? LOOK_THUMB_MOST : gain;
    for (int v = 0; v < 256; v++) {
        const int light = (v <= low ? v * LOOK_THUMB_LIFT : base + (v - low) * gain) / 10;
        to[v] = light > 255 ? 255 : light;
    }
    for (int i = 0; i < count; i++) {
        const uint32_t p = pixels[i], v = LOOK_MOST(p), t = to[v];
        if (v > 0)
            pixels[i] = (p & 0xff000000) | ((p >> 16 & 255) * t / v) << 16 | ((p >> 8 & 255) * t / v) << 8 | (p & 255) * t / v;
    }
#undef LOOK_MOST
}

// A palette's color has no name here (""): Tweaks reads it
static inline const char *look_valueName(LookPart part, int value)
{
    static const char *const bars[] = {"None", "Line", "Full", "Rounded", "Pill", "Fade", "Outline", "Glass",
                                       "Raised", "Inset", "Neon", "Double line", "Dotted", "Wave", "Slanted", "Corners"};
    static const char *const rows[] = {"Full", "Rounded", "Pill", "Outline", "Side line", "Underline",
                                       "Raised", "Inset", "Neon", "Slanted", "Arrow", "Corners"};
    static const char *const colours[] = {"Style", "Dark", "Light", "Accent", "Accent light", "Accent dark", "Grey", "Black"};
    static const char *const fills[] = {"Solid", "Shaded", "Left to right", "Glow", "Fade out",
                                        "Glossy", "Stripes", "Dots", "Metal", "Two tones"};
    static const char *const opacities[] = {"Auto", "100%", "75%", "50%", "25%"};
    static const char *const labels[] = {"Hidden", "Shown"};
    static const char *const darken[] = {"Off", "Light", "Strong"};
    static const char *const intensity[] = {"Strong", "Medium", "Light"};
    if (value < 0 || value >= look_partCount(part, 0))
        return "";
    switch (part) {
    case LOOK_BACKGROUND:
        if (value >= LOOK_BACKGROUNDS)
            return look_pictures.name[value - LOOK_BACKGROUNDS];
        return LOOK_BACKGROUND_NAMES[value];
    case LOOK_STYLE:
        return LOOK_STYLE_NAMES[value];
    case LOOK_CARDS:
        return LOOK_CARDS_NAMES[value];
    case LOOK_TOP:
    case LOOK_BOTTOM:
        return bars[value];
    case LOOK_ROW:
        return rows[value];
    case LOOK_LABELS:
        return labels[value];
    case LOOK_DARKEN:
        return darken[value];
    case LOOK_INTENSITY:
        return intensity[value];
    case LOOK_TOP_COLOUR:
    case LOOK_BOTTOM_COLOUR:
    case LOOK_ROW_COLOUR:
        return value < LOOKGEN_PALETTE ? colours[value] : "";
    case LOOK_TOP_FILL:
    case LOOK_BOTTOM_FILL:
    case LOOK_ROW_FILL:
        return fills[value];
    case LOOK_TOP_OPACITY:
    case LOOK_BOTTOM_OPACITY:
    case LOOK_ROW_OPACITY:
        return opacities[value];
    default:
        return "";
    }
}

// The style whose pictures a background or a kind of cards takes: its own
// up to Soft; those made on the console have the bars and the popups of
// Soft (Outline) or Gradient
static inline int look_baseStyle(int background)
{
    return background <= 6 ? background : background == 7 ? 6 : 5;
}

// The bottom bar a background's style comes with: Classic's is the whole
// width, the others' are rounded
static inline int look_ownBottom(int background)
{
    return background == 0 ? LOOKGEN_FULL : LOOKGEN_ROUNDED;
}

// The top bar it comes with: Dark's has a grey line under it, Focus's is a
// shade darker than the page. The others' can't be told from the page.
static inline int look_ownTop(int background)
{
    return background == 4 ? LOOKGEN_LINE : background == 2 ? LOOKGEN_FULL : LOOKGEN_NONE;
}

static inline LookgenBar look_bar(const LookEdit *e, LookPart part)
{
    const int first = part == LOOK_TOP ? LOOK_TOP_COLOUR : part == LOOK_BOTTOM ? LOOK_BOTTOM_COLOUR : LOOK_ROW_COLOUR;
    return (LookgenBar){e->value[part], e->value[first], e->value[first + 1], e->value[first + 2], 0};
}

// The bar or the row as the style draws it: nothing to make
static inline bool look_isOwn(const LookEdit *e, LookPart part)
{
    const LookgenBar b = look_bar(e, part);
    const int background = e->value[LOOK_BACKGROUND];
    const int own = part == LOOK_TOP ? look_ownTop(background) : part == LOOK_BOTTOM ? look_ownBottom(background) : 0;
    if (part == LOOK_TOP && b.shape == LOOKGEN_NONE) // whatever its details
        return own == LOOKGEN_NONE;
    return b.shape == own && b.colour == 0 && b.fill == 0 && b.opacity == 0;
}

static inline void look_loadBar(LookEdit *e, LookPart part, const char *spec)
{
    const int first = part == LOOK_TOP ? LOOK_TOP_COLOUR : part == LOOK_BOTTOM ? LOOK_BOTTOM_COLOUR : LOOK_ROW_COLOUR;
    LookgenBar b;
    if (strcmp(spec, "0000") == 0 ||
        !lookgen_parse(spec, (part == LOOK_ROW ? LOOKGEN_ROW_SHAPES : LOOKGEN_BAR_SHAPES) + 1, &b) || b.shape == 0)
        return;
    e->value[part] = b.shape - 1;
    e->value[first] = b.colour, e->value[first + 1] = b.fill, e->value[first + 2] = b.opacity;
}

static inline void look_setStyle(LookEdit *e, int style)
{
    int bg = style + 1, cards = style + 1;
    char top[5] = "0000", bottom[5] = "0000", row[5] = "0000";
    if (style >= LOOK_OWN_PICTURES)
        sscanf(LOOK_STYLE_PARTS[style - LOOK_OWN_PICTURES], "%d %d %4s %4s %4s", &bg, &cards, top, bottom, row);
    e->value[LOOK_STYLE] = style;
    e->value[LOOK_BACKGROUND] = bg - 1;
    e->value[LOOK_CARDS] = cards - 1;
    e->value[LOOK_ROW] = 0;
    e->value[LOOK_TOP] = look_ownTop(bg - 1);
    e->value[LOOK_BOTTOM] = look_ownBottom(bg - 1);
    for (int i = LOOK_PARTS; i < LOOK_VALUES; i++)
        e->value[i] = 0;
    look_loadBar(e, LOOK_TOP, top);
    look_loadBar(e, LOOK_BOTTOM, bottom);
    look_loadBar(e, LOOK_ROW, row);
}

// The parts from lookParts' line: a part damaged or missing is the style's
// own, and so is the background whose picture is no longer on the card.
// Accent and labels are left as they are.
static inline void look_load_parts(LookEdit *e, int style, const char *line)
{
    int bg = 0, cards = 0, darken = 0, at = 0;
    char top[6] = "", bottom[6] = "", row[6] = "", icons[LOOK_TABS + 2] = "";
    if (style < 0 || style >= LOOK_STYLES)
        style = 0;
    look_setStyle(e, style);
    memset(e->icon, 0, sizeof(e->icon));
    if (line == NULL || sscanf(line, "%d %d %5s %5s %5s %7s %d%n", &bg, &cards, top, bottom, row, icons, &darken, &at) != 7 ||
        strlen(top) != 4 || strlen(bottom) != 4 || strlen(row) != 4)
        return;
    bool known = strlen(icons) == LOOK_TABS;
    for (int i = 0; known && i < LOOK_TABS; i++)
        known = lookgen_value(icons[i]) >= 0 && lookgen_value(icons[i]) <= LOOK_ICON_SETS;
    for (int i = 0; known && i < LOOK_TABS; i++)
        e->icon[i] = lookgen_value(icons[i]);
    if (bg == 99 && line[at] == ' ')
        for (int i = 0; i < look_pictures.count; i++)
            if (strcmp(look_pictures.name[i], line + at + 1) == 0) {
                e->value[LOOK_BACKGROUND] = LOOK_BACKGROUNDS + i;
                e->value[LOOK_DARKEN] = darken >= 0 && darken <= 2 ? darken : 0;
            }
    if (bg > 0 && bg <= LOOK_BACKGROUNDS)
        e->value[LOOK_BACKGROUND] = bg - 1;
    if (look_isScene(e))
        e->value[LOOK_INTENSITY] = darken >= 0 && darken <= 2 ? darken : 0;
    if (cards > 0 && cards <= LOOK_CARDS_KINDS)
        e->value[LOOK_CARDS] = cards - 1;
    for (int i = LOOK_TOP_COLOUR; i < LOOK_VALUES; i++) // the style's own bars, when it has some
        e->value[i] = 0;
    e->value[LOOK_ROW] = 0;
    e->value[LOOK_TOP] = look_ownTop(e->value[LOOK_BACKGROUND]);
    e->value[LOOK_BOTTOM] = look_ownBottom(e->value[LOOK_BACKGROUND]);
    look_loadBar(e, LOOK_TOP, top);
    look_loadBar(e, LOOK_BOTTOM, bottom);
    look_loadBar(e, LOOK_ROW, row);
}

static inline void look_formatBar(const LookEdit *e, LookPart part, char out[5])
{
    const LookgenBar b = look_bar(e, part);
    if (look_isOwn(e, part)) {
        strcpy(out, "0000");
        return;
    }
    out[0] = lookgen_digit(b.shape + 1), out[1] = lookgen_digit(b.colour);
    out[2] = lookgen_digit(b.fill), out[3] = lookgen_digit(b.opacity), out[4] = '\0';
}

static inline void look_formatParts(const LookEdit *e, char *out, size_t size)
{
    const int *v = e->value;
    const bool picture = look_isPicture(e);
    const bool own = v[LOOK_STYLE] < LOOK_OWN_PICTURES; // 0 is the style's; the others' line says it all
    char top[5], bottom[5], row[5], icons[LOOK_TABS + 1] = "";
    for (int i = 0; i < LOOK_TABS; i++)
        icons[i] = lookgen_digit(e->icon[i]);
    look_formatBar(e, LOOK_TOP, top);
    look_formatBar(e, LOOK_BOTTOM, bottom);
    look_formatBar(e, LOOK_ROW, row);
    snprintf(out, size, "%d %d %s %s %s %s %d%s%s",
             picture ? 99 : own && v[LOOK_BACKGROUND] == v[LOOK_STYLE] ? 0 : v[LOOK_BACKGROUND] + 1,
             own && v[LOOK_CARDS] == v[LOOK_STYLE] ? 0 : v[LOOK_CARDS] + 1, top, bottom, row, icons,
             picture ? v[LOOK_DARKEN] : look_isScene(e) ? v[LOOK_INTENSITY] : 0, picture ? " " : "",
             picture ? look_pictures.name[v[LOOK_BACKGROUND] - LOOK_BACKGROUNDS] : "");
}

// The line of a whole style (Tweaks' Theme style): every part the style's
// own, the home icons of the line it replaces kept
static inline void look_styleParts(int style, const char *line, char *out, size_t size)
{
    LookEdit e = {.value = {0}};
    look_load_parts(&e, 0, line);
    look_setStyle(&e, style);
    look_formatParts(&e, out, size);
}

// A background chosen: each bar follows it while it is the one it comes
// with
static inline void look_setBackground(LookEdit *e, int background)
{
    const bool own_top = look_isOwn(e, LOOK_TOP), own = look_isOwn(e, LOOK_BOTTOM), was = look_isPicture(e);
    e->value[LOOK_BACKGROUND] = background;
    if (own_top)
        e->value[LOOK_TOP] = look_ownTop(background);
    if (own)
        e->value[LOOK_BOTTOM] = look_ownBottom(background);
    if (look_isPicture(e) != was) // a photo is often light, the text is white
        e->value[LOOK_DARKEN] = was ? 0 : 1;
    if (!look_isScene(e)) // kept from one to the other
        e->value[LOOK_INTENSITY] = 0;
}

// The one gone to on the page with all of them, from the one before it: no
// other than if LEFT or RIGHT had gone there
static inline void look_chooseBackground(LookEdit *e, int before)
{
    const int to = e->value[LOOK_BACKGROUND];
    e->value[LOOK_BACKGROUND] = before;
    if (to != before)
        look_setBackground(e, to);
}

// LEFT and RIGHT: round the values. A style puts every part back to its
// own.
static inline void look_step(LookEdit *e, LookPart part, int dir, int accents)
{
    int count = look_partCount(part, accents);
    if (count <= 0)
        return;
    int to = (e->value[part] + (dir > 0 ? 1 : count - 1)) % count;
    // a row's own color is the accent: not twice
    if (part == LOOK_ROW_COLOUR && to == LOOKGEN_ACCENT)
        to += dir > 0 ? 1 : -1;
    if (part == LOOK_BACKGROUND && to == LOOK_BACKGROUND_TWIN)
        to += dir > 0 ? 1 : -1;
    if (part == LOOK_STYLE)
        look_setStyle(e, to);
    else if (part == LOOK_BACKGROUND)
        look_setBackground(e, to);
    else
        e->value[part] = to;
}

// The choices round the one shown, in the order they are drawn before they
// are asked for: the next the same way, the one the other way, the one after
// the next. On Looks (their number in looks, else 0) all the others follow:
// whole looks take the longest, and there are few. 0: no more.
static inline int look_aheadStep(int i, int dir, bool squares, int looks)
{
    if (i < 3)
        return i == 0 ? dir : i == 1 && !squares ? -dir : 2 * dir; // squares: only those the keys go to
    return i < looks - 1 ? i * dir : 0;
}

// Everything drawn before it is asked for, the n-th: how many rows from the
// one shown, how many choices from the one it has. First what is on the
// screen, then the rows above and below (rows: there are some), each with the
// two beside its own, then the other looks. False: no more. At most
// LOOK_AHEAD_MAX, all kept together.
#define LOOK_AHEAD_MAX (LOOK_LIST_MAX + 9)
static inline bool look_aheadAt(int n, int dir, bool squares, int looks, bool rows, int *row, int *step)
{
    *row = *step = 0;
    if (n == 0)
        return true;
    if (n <= 3 && (*step = look_aheadStep(n - 1, dir, squares, looks)) != 0)
        return true;
    if (n <= 3)
        return false;
    if (rows && n < 10) {
        *row = n < 7 ? 1 : -1;
        *step = (n - 4) % 3 == 0 ? 0 : (n - 4) % 3 == 1 ? 1 : -1;
        return true;
    }
    return (*step = look_aheadStep(n - (rows ? 7 : 1), dir, squares, looks)) != 0;
}

// The rows whose small pictures are drawn ahead: the k-th, from the one shown
// to the farthest, dir (1 DOWN, -1 UP) first; round, as the keys go. -1: no more
static inline int look_sideRow(int k, int rows, int at, int dir)
{
    if (k >= rows)
        return -1;
    const int away = (k + 1) / 2 * (k % 2 == 1 ? dir : -dir);
    return ((at + away) % rows + rows) % rows;
}

// What other keys lead to (R, Y; one by one the tabs above and below) is
// drawn ahead too, after the rows and before the other looks: the number of
// it at the n-th place, or -1 with in *n the one of look_aheadAt.
#define LOOK_AHEAD_OTHERS 2
static inline int look_aheadOther(int *n, bool rows, int others)
{
    const int first = rows ? 10 : 4;
    if (*n >= first && *n < first + others)
        return *n - first;
    if (*n >= first + others)
        *n -= others;
    return -1;
}

// R: a surprise, for the part shown or (Looks) for all of them. Any value
// for one part; together, only what goes well: a whole look is drawn with
// quiet colors, and both bars and the cards suit the background.
static inline uint32_t look_random(uint32_t *seed, uint32_t n)
{
    *seed ^= *seed << 13;
    *seed ^= *seed >> 17;
    *seed ^= *seed << 5;
    return n > 0 ? *seed % n : 0;
}

static inline void look_surprise(LookEdit *e, LookPart part, int accents, uint32_t *seed)
{
    if (*seed == 0)
        *seed = 462;
    if (part == LOOK_ICONS) { // one by one, not a set
        for (int i = 0; i < LOOK_TABS; i++)
            e->icon[i] = (int)look_random(seed, LOOK_ICON_SETS + 1);
        return;
    }
    if (part != LOOK_LOOKS) {
        // the row's colors and the backgrounds are one less (look_step): never back to the same
        const int count = look_partCount(part, accents) - (part == LOOK_ROW_COLOUR || part == LOOK_BACKGROUND ? 1 : 0);
        for (int n = count > 1 ? 1 + (int)look_random(seed, (uint32_t)count - 1) : 0; n > 0; n--)
            look_step(e, part, 1, accents);
        return;
    }
    static const int cards[] = {3, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19}; // see-through: on any background
    static const int tops[] = {LOOKGEN_NONE, LOOKGEN_NONE, LOOKGEN_LINE, LOOKGEN_ROUNDED, LOOKGEN_FADE, LOOKGEN_GLASS, LOOKGEN_OUTLINE,
                               LOOKGEN_NONE, LOOKGEN_NONE, LOOKGEN_RAISED, LOOKGEN_NEON, LOOKGEN_DOUBLE, LOOKGEN_DOTTED, LOOKGEN_CORNERS};
    static const int bottoms[] = {LOOKGEN_ROUNDED, LOOKGEN_PILL, LOOKGEN_FADE, LOOKGEN_GLASS, LOOKGEN_OUTLINE, LOOKGEN_LINE, LOOKGEN_RAISED,
                                  LOOKGEN_INSET, LOOKGEN_NEON, LOOKGEN_DOUBLE, LOOKGEN_DOTTED, LOOKGEN_WAVE, LOOKGEN_SLANT, LOOKGEN_CORNERS};
    static const int colours[] = {LOOKGEN_STYLE, LOOKGEN_STYLE, LOOKGEN_DARK, LOOKGEN_ACCENT_DARK, LOOKGEN_ACCENT};
#define LOOK_ONE_OF(list) list[look_random(seed, sizeof(list) / sizeof(list[0]))]
    const int background = look_backgroundAt((int)look_random(seed, LOOK_BACKGROUNDS - 1));
    look_setStyle(e, background < LOOK_OWN_PICTURES ? background : 5);
    look_setBackground(e, background);
    if (look_isScene(e))
        e->value[LOOK_INTENSITY] = 1;
    if (look_random(seed, 3) > 0 || background >= LOOK_OWN_PICTURES)
        e->value[LOOK_CARDS] = LOOK_ONE_OF(cards);
    e->value[LOOK_ACCENT] = (int)look_random(seed, accents > 1 ? (uint32_t)accents - 1 : 1); // not Custom, the last
    e->value[LOOK_TOP] = LOOK_ONE_OF(tops);
    e->value[LOOK_BOTTOM] = LOOK_ONE_OF(bottoms);
    e->value[LOOK_TOP_COLOUR] = e->value[LOOK_BOTTOM_COLOUR] = LOOK_ONE_OF(colours);
    e->value[LOOK_TOP_FILL] = e->value[LOOK_BOTTOM_FILL] = look_random(seed, 3) == 0 ? 1 + (int)look_random(seed, LOOKGEN_FILLS - 1) : 0;
    e->value[LOOK_ROW] = (int)look_random(seed, LOOKGEN_ROW_SHAPES);
    e->value[LOOK_ROW_FILL] = look_random(seed, 3) == 0 ? 1 + (int)look_random(seed, LOOKGEN_FILLS - 1) : 0;
    if (e->value[LOOK_TOP] == LOOKGEN_NONE) // nothing left behind it
        e->value[LOOK_TOP_COLOUR] = e->value[LOOK_TOP_FILL] = 0;
    const int set = (int)look_random(seed, LOOK_ICON_SETS + 1);
    for (int i = 0; i < LOOK_TABS; i++)
        e->icon[i] = set;
#undef LOOK_ONE_OF
}

#endif // TWEAKS_LOOK_PARTS_H__
