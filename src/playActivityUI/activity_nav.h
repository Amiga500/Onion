#ifndef PLAY_ACTIVITY_UI_NAV_H__
#define PLAY_ACTIVITY_UI_NAV_H__

// The Activity Tracker's cursor: one game of the list chosen, so that X can
// remove it (robcodedev, after OnionUI/Onion#1430). UP and DOWN move one
// game, LEFT and RIGHT a page (as before: the page follows the cursor).

#define ACTIVITY_PER_PAGE 4

typedef enum { ACTIVITY_UP, ACTIVITY_DOWN, ACTIVITY_LEFT, ACTIVITY_RIGHT } ActivityMove;

// The game chosen after the move; 0 in an empty list
static inline int activity_move(int selected, int count, ActivityMove move)
{
    if (count <= 0)
        return 0;
    switch (move) {
    case ACTIVITY_UP:
        selected--;
        break;
    case ACTIVITY_DOWN:
        selected++;
        break;
    case ACTIVITY_LEFT:
        selected -= ACTIVITY_PER_PAGE;
        break;
    case ACTIVITY_RIGHT:
        // the next page, or the last game when the next page is shorter
        if (selected / ACTIVITY_PER_PAGE < (count - 1) / ACTIVITY_PER_PAGE)
            selected += ACTIVITY_PER_PAGE;
        break;
    }
    if (selected < 0)
        selected = 0;
    if (selected > count - 1)
        selected = count - 1;
    return selected;
}

static inline int activity_page(int selected)
{
    return selected / ACTIVITY_PER_PAGE;
}

#endif // PLAY_ACTIVITY_UI_NAV_H__
