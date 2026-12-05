#ifndef THEME_RENDER_SELECTION_TEXT_H__
#define THEME_RENDER_SELECTION_TEXT_H__

// Whether the selected row's text sits on the list's own background rather
// than on the accent colour. It does when the theme's bg-list-s picture is
// drawn (it has visible rows) but its middle is see-through: a marker or an
// outline (RetroRama: 5 opaque rows on a transparent picture). The accent
// then falls back to a crimson the text was made to stand out on, white,
// while the row showed the beige background: white on beige (Amiga500).

#include <stdbool.h>

static inline bool selection_textOnList(int pic_w, int pic_h, int visible_rows,
                                        int middle_alpha)
{
    return pic_w > 1 && pic_h > 1 && visible_rows > 0 && middle_alpha < 128;
}

#endif // THEME_RENDER_SELECTION_TEXT_H__
