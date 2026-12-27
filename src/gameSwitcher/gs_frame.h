#ifndef GAME_SWITCHER_FRAME_H__
#define GAME_SWITCHER_FRAME_H__

#include <stdbool.h>

// What the GameSwitcher main loop has to draw in a frame.
typedef enum {
    GS_FRAME_SKIP,      // nothing changed on screen
    GS_FRAME_NAME_ONLY, // only the scrolling game name moves
    GS_FRAME_FULL       // state changed: redraw and present everything
} GsFrame_e;

// changed:      something set appState.changed (input, timeouts, loads).
// name_shown:   the name bar is drawn (not full screen, no pop menu,
//               at least one game).
// name_scrolls: the name is wider than its bar, so it scrolls.
//
// A scrolling name that is not shown (full-screen view, pop menu open)
// used to redraw and present the whole screen every frame, and so did
// the 2 s after every brightness change: the slider is drawn by the
// frame that changes it, and the frame after the timeout removes it.
static GsFrame_e gs_frameKind(bool changed, bool name_shown, bool name_scrolls)
{
    if (changed)
        return GS_FRAME_FULL;
    if (name_shown && name_scrolls)
        return GS_FRAME_NAME_ONLY;
    return GS_FRAME_SKIP;
}

// The main loop can end at once: nothing is waiting to be drawn, or nothing
// may be (no_draw: the screen goes black on the way to the menu, or RetroArch
// ended under the overlay and runtime.sh draws now). A key that quits was followed by
// the rest of the frame's wait, up to 33 ms (robcodedev). Otherwise (another
// game chosen in the same read, a dialog just closed, before the first frame)
// the main loop draws that frame first, without the wait: the background
// shown on the way out is the chosen game's.
static bool gs_quitNow(bool quit, bool changed, bool first_render, bool no_draw)
{
    return quit && !first_render && (!changed || no_draw);
}

// A game name wider than its bar scrolls (renderGameName): scroll_x goes
// from -start * speed up by speed each frame; the part shown starts at
// scroll_x kept within 0..name_w - shown_w, so it rests start frames at
// the beginning and end frames at the end, then starts over.

// Where the part shown starts for scroll_x.
static int gs_nameOffset(int scroll_x, int name_w, int shown_w)
{
    int max = name_w - shown_w;
    return scroll_x < max ? (scroll_x > 0 ? scroll_x : 0) : max;
}

// scroll_x for the next frame.
static int gs_nameScrollNext(int scroll_x, int speed, int name_w, int shown_w,
                             int start, int end)
{
    scroll_x += speed;
    if (scroll_x > name_w - shown_w + end * speed)
        scroll_x = -start * speed;
    return scroll_x;
}

#endif // GAME_SWITCHER_FRAME_H__
