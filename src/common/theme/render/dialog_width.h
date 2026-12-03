#ifndef THEME_RENDER_DIALOG_WIDTH_H__
#define THEME_RENDER_DIALOG_WIDTH_H__

// The width of the dialog box (dialog.h). A notice without buttons
// ("Done", "LOADING", "State saved") was a 500 px box with one short word
// in it: such a box is now as wide as its title or its longest line, plus
// the margins, between min_w and max_w. With buttons it stays max_w wide
// (the two buttons share it). Text is wrapped and shrunk at max_w as
// before, so a long message still makes the box max_w wide.

#include <stdbool.h>

static inline int dialog_boxWidth(int title_w, int text_w, int pad, int min_w,
                                  int max_w, bool buttons)
{
    if (buttons)
        return max_w;
    int w = (title_w > text_w ? title_w : text_w) + 2 * pad;
    if (w < min_w)
        w = min_w;
    if (w > max_w)
        w = max_w;
    return w;
}

#endif // THEME_RENDER_DIALOG_WIDTH_H__
