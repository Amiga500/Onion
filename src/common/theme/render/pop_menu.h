#ifndef THEME_RENDER_POP_MENU_H__
#define THEME_RENDER_POP_MENU_H__

#include "theme/config.h"
#include "theme/resources.h"

#include "components/list.h"
#include "utils/log.h"

#include "footer.h"
#include "list.h"
#include "pop_menu_size.h"
#include "unified.h"

// x_hint: label of an X hint in the footer, or NULL for none.
void theme_renderPopMenuX(SDL_Surface *screen, int y_pos, List *list, SDL_Surface *transparent_bg,
                          const char *x_hint)
{
    int size = list->scroll_height < 4 ? list->scroll_height : 4;
    SDL_Surface *bg = resource_getPopMenuBg(size);
    if (bg && !popmenu_pictureSizeUsable(bg->w, bg->h, size, g_scale))
        bg = NULL; // a full screen picture (M, RetroRama): the plain size

    if (bg && bg->h > (g_display.height - y_pos - 60.0 * g_scale)) {
        y_pos = 0;
    }

    SDL_Rect bg_rect = {0, y_pos, g_display.width, g_display.height - y_pos};

    if (transparent_bg) {
        SDL_BlitSurface(transparent_bg, NULL, screen, &bg_rect);
    }

    theme_renderFooter(screen);
    theme_renderStandardHintX(screen, lang_get(LANG_SELECT, LANG_FALLBACK_SELECT), lang_get(LANG_BACK, LANG_FALLBACK_BACK), x_hint);

    /* Test branch (unified look): a panel like Tweaks' instead of the
     * theme's bg-pop-menu image, its right corners rounded, the list on it. */
    {
        int h = bg ? bg->h : (int)((double)size * 60.0 * g_scale);
        int w = bg ? bg->w : (int)(320.0 * g_scale);
        SDL_Rect panel = {-(int)(16.0 * g_scale), y_pos, (Uint16)(w + 16.0 * g_scale), (Uint16)h};
        // opaque (Amiga500: not see-through), rounded
        ui_fillRoundRect(screen, panel, (int)(ROUND_PANEL_RADIUS * g_scale), SDL_MapRGB(screen->format, 46, 46, 49));
    }

    ListRenderParams_s params = {
        .background = NULL,
        .dim = {0, 0, 320.0 * g_scale, (double)size * 60.0 * g_scale},
        .pos = {0, y_pos},
        .show_dividers = false,
        .stretch_y = true,
        .preview_bg = false,
        .preview_stretch = true,
        .preview_width = 320,
        .preview_smoothing = false,
    };

    if (bg) {
        params.dim.w = bg->w;
        params.dim.h = bg->h;
    }

    // On the dark panel, whatever the theme's list colours (dark text on
    // it with NanoSwitch, Analogue Blanche, System 9, RetroRama)
    ui_setOnDarkPanel(true);
    theme_renderListCustom(screen, list, params);
    ui_setOnDarkPanel(false);
}

void theme_renderPopMenu(SDL_Surface *screen, int y_pos, List *list, SDL_Surface *transparent_bg)
{
    theme_renderPopMenuX(screen, y_pos, list, transparent_bg, NULL);
}

#endif // THEME_RENDER_POP_MENU_H__
