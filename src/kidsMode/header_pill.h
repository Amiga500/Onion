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

#endif // KIDS_HEADER_PILL_H__
