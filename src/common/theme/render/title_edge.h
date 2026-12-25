#ifndef RENDER_TITLE_EDGE_H__
#define RENDER_TITLE_EDGE_H__

// Where the header's title (and the path before it) must end: at 540 px,
// or before the battery when the theme's battery reaches further left (a
// percentage beside the icon, as NanoSwitch has it, went under the title).
// A battery picture wider than max_w is not a battery but a frame (System
// 9: 982x900, drawn over the whole screen): the edge stays at fixed_right.
// As the Kids Mode parent menu's timer (kids_pill_right, header_pill.h).
static inline int header_titleRight(int battery_center_x, int battery_w, int gap,
                                    int max_w, int fixed_right)
{
    if (battery_w > max_w)
        return fixed_right;
    int edge = battery_center_x - battery_w / 2 - gap;
    return edge < fixed_right ? edge : fixed_right;
}

// The same edge with something else drawn before the battery, from limit on
// (0: nothing).
static inline int header_titleRightLimit(int right, int limit)
{
    return limit > 0 && limit < right ? limit : right;
}

#endif // RENDER_TITLE_EDGE_H__
