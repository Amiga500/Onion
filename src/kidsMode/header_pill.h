#ifndef KIDS_HEADER_PILL_H__
#define KIDS_HEADER_PILL_H__

#include <stdbool.h>

// The timer pill in the parent menu's header: its own colours, never the
// theme's. The fill is the unified look's dark panel; the text is the grey
// the dialogs use on it. With the theme's hint colour, a theme with dark
// text left the pill unreadable, dark on dark (zazzagone).
#define KIDS_PILL_FILL_R 46
#define KIDS_PILL_FILL_G 46
#define KIDS_PILL_FILL_B 49
#define KIDS_PILL_TEXT_R 200
#define KIDS_PILL_TEXT_G 200
#define KIDS_PILL_TEXT_B 206

// The pill's right edge: left of the header's battery, whose width depends
// on the theme (a percentage on the left of the icon, as NanoSwitch has it,
// made it reach under the pill's old fixed edge at 540 px).
// A battery picture wider than max_w is not a battery but a frame (System
// 9: 982x900, drawn over the whole screen): the edge stays at fixed_right.
static inline int kids_pill_right(int battery_center_x, int battery_w, int gap,
                                  int max_w, int fixed_right)
{
    if (battery_w > max_w)
        return fixed_right;
    return battery_center_x - battery_w / 2 - gap;
}

// The menu's title gives way to the pill: "Kids Mode - Parent Menu" ran under
// it with about half of the official themes. True when a
// title title_w wide, from title_x on, would touch the pill.
static inline bool kids_title_under_pill(int title_x, int title_w, int pill_x, int gap)
{
    return title_x + title_w + gap > pill_x;
}

// The footer's hints from left to right: how many fit in room, and the gap
// between them, made smaller before a hint is left out (INFO was cut at the
// screen's edge with the big hint fonts). The first is always shown.
static inline int kids_hints_that_fit(const int *widths, int count, int room,
                                      int min_gap, int *gap)
{
    for (int n = count; n > 1; n--) {
        int total = 0;
        for (int i = 0; i < n; i++)
            total += widths[i];
        int most = (room - total) / (n - 1);
        if (total <= room && most >= min_gap) {
            if (most < *gap)
                *gap = most;
            return n;
        }
    }
    return count > 0 ? 1 : 0;
}

// Whether words in one colour can be told from the background (Controls &
// tips, "Wrong PIN"): the WCAG contrast, with the square in place of the
// exact curve, of at least 2.2, or 3 for a dull colour (Onionboy HD's
// green, TechDweeb's brown). Silky RedOnion's red (9E2E46 on 1C1C1E) shows,
// as designed.
static inline double kids_colorLight(int r, int g, int b)
{
    return (0.2126 * r * r + 0.7152 * g * g + 0.0722 * b * b) / (255.0 * 255.0);
}

static inline bool kids_colorShows(int r, int g, int b, int bg_r, int bg_g, int bg_b)
{
    double a = kids_colorLight(r, g, b) + 0.05, c = kids_colorLight(bg_r, bg_g, bg_b) + 0.05;
    int high = r > g ? r : g, low = r < g ? r : g;
    high = b > high ? b : high;
    low = b < low ? b : low;
    return (a > c ? a / c : c / a) >= (high - low < 70 ? 3.0 : 2.2);
}

#endif // KIDS_HEADER_PILL_H__
