#ifndef THEME_RENDER_DIALOG_WIDTH_H__
#define THEME_RENDER_DIALOG_WIDTH_H__

// The width of the dialog box (dialog.h). A notice without buttons
// ("Done", "LOADING", "State saved") was a 500 px box with one short word
// in it: such a box is now as wide as its title or its longest line, plus
// the margins, between min_w and max_w. With buttons it stays max_w wide
// (the two buttons share it). Text is wrapped and shrunk at max_w as
// before, so a long message still makes the box max_w wide.

#include <stdbool.h>
#include <stddef.h>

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

// The width of the canvas apps' "working" notice (canvas_ui.h
// cui_noticeBox: Themes' "Loading themes...", "Installing the theme..."),
// by the same rule: as wide as its title or its text plus its 24 px
// margins, from 240 to 500 px. It was always 500 px, one short line in it.
static inline int dialog_noticeWidth(int title_w, int text_w)
{
    return dialog_boxWidth(title_w, text_w, 24, 240, 500, false);
}

// The left edge of A's button, bw wide: on the right, next to B's, or in
// the middle of the box when it is alone (a note closed with A: on the
// right it left an empty half; Rob, as in Open MainUI).
static inline int dialog_buttonAX(int box_x, int box_w, int pad, int bw,
                                  int gap, bool a_only)
{
    if (a_only)
        return box_x + (box_w - bw) / 2;
    return box_x + pad + bw + gap;
}

// Where to cut the UTF-8 text s for at most n bytes: between two characters.
// Half of one ("è" is two bytes) shows as a box, or takes the whole line away.
static inline size_t dialog_cutAt(const char *s, size_t n)
{
    while (n > 0 && ((unsigned char)s[n] & 0xc0) == 0x80)
        n--;
    return n;
}

#endif // THEME_RENDER_DIALOG_WIDTH_H__
