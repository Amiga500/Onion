#ifndef THEME_RENDER_PANEL_SLICES_H__
#define THEME_RENDER_PANEL_SLICES_H__

// A box of any size made from one square picture (theme_panel.h): a third
// of the picture is a corner, the middle third is repeated between the
// corners. Along one side of the box, from pos: where the next piece starts
// in the picture (src) and its length. No SDL here, so host tests can
// include it.

#include <stdbool.h>

// A picture that can make a box of w x h: square, with a middle, and its
// corners not over each other.
static inline bool panel_pictureUsable(int pic_w, int pic_h, int w, int h)
{
    int corner = pic_w / 3;
    return pic_w == pic_h && corner > 0 && w >= 2 * corner && h >= 2 * corner;
}

// The piece at pos (0 <= pos < size) of a side of size, its length as the
// result. The picture is usable (above).
static inline int panel_slice(int size, int pic, int pos, int *src)
{
    int corner = pic / 3, middle = pic - 2 * corner;
    if (pos < corner) {
        *src = pos;
        return corner - pos;
    }
    if (pos >= size - corner) {
        *src = pic - (size - pos);
        return size - pos;
    }
    *src = corner;
    int left = size - corner - pos;
    return left < middle ? left : middle;
}

#endif // THEME_RENDER_PANEL_SLICES_H__
