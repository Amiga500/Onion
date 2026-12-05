#ifndef THEME_RENDER_POP_MENU_SIZE_H__
#define THEME_RENDER_POP_MENU_SIZE_H__

// The pop menu's panel (pop_menu.h) takes the size of the theme's
// bg-pop-menu-N picture for N rows, as MainUI does. Some themes ship a full
// screen picture there (M: 640x480 for every N; RetroRama, GBMini: 640x480
// for 1-2 or 1-3 rows): the grey panel then covered the whole screen, the
// footer drawn just before included, with rows over 100 px high. Such a
// picture is not used for the size: the panel is 320 x rows*60 as without
// one.

#include <stdbool.h>

static inline bool popmenu_pictureSizeUsable(int pic_w, int pic_h, int rows, double scale)
{
    return pic_w <= (int)(400.0 * scale) && pic_h <= (int)(rows * 70.0 * scale);
}

#endif // THEME_RENDER_POP_MENU_SIZE_H__
