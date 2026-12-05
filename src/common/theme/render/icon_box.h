#ifndef THEME_RENDER_ICON_BOX_H__
#define THEME_RENDER_ICON_BOX_H__

// The box of a theme picture's visible pixels (alpha above 0). Themes ship
// key icons that are fully transparent to hide them (NanoSwitch, 32x32),
// as wide as the screen (Analogue, M: 640x54), or with the drawing low in a
// bigger square (Onionboy HD: 56x56, drawing at 4,12-52,56). Laid out by
// their whole size they pushed the dialog's words aside, or out of the
// button, or (640 px) the buttons were not drawn at all (Amiga500).

#include <stdint.h>

typedef struct {
    int x, y, w, h; // w == 0: nothing visible
} IconBox;

// px: 32-bit pixels, pitch_px pixels per row, amask: the alpha bits.
static inline IconBox icon_visibleBox(const uint32_t *px, int w, int h, int pitch_px,
                                      uint32_t amask)
{
    IconBox b = {0, 0, 0, 0};
    int x0 = w, y0 = h, x1 = -1, y1 = -1;
    for (int y = 0; y < h; y++) {
        const uint32_t *row = px + (long)y * pitch_px;
        for (int x = 0; x < w; x++) {
            if (row[x] & amask) {
                if (x < x0)
                    x0 = x;
                if (x > x1)
                    x1 = x;
                if (y < y0)
                    y0 = y;
                y1 = y;
            }
        }
    }
    if (x1 < 0)
        return b;
    b.x = x0;
    b.y = y0;
    b.w = x1 - x0 + 1;
    b.h = y1 - y0 + 1;
    return b;
}

// The theme's drawing is used when there is one and it fits the button's
// height less a margin; otherwise the dialog draws its own key.
static inline int icon_fitsButton(IconBox b, int max_w, int max_h)
{
    return b.w > 0 && b.w <= max_w && b.h <= max_h;
}

#endif // THEME_RENDER_ICON_BOX_H__
