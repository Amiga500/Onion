#ifndef THEME_RENDER_THEME_PANEL_H__
#define THEME_RENDER_THEME_PANEL_H__

// Pictures a theme may have for what the programs otherwise draw in one
// colour. All are optional, and only the theme's own (or the overrides')
// are used: without them nothing changes.
//
//   skin/extra/dialog-panel.png   the box of the dialogs, the info notes and
//                                 the pop menus: square, a third of it a
//                                 corner (panel_slices.h). Its middle is
//                                 opaque: the text on it is always light,
//                                 so a dark one.
//   skin/extra/tweaks-tile-n.png  a tile of Tweaks' first page, 196x160
//   skin/extra/tweaks-tile-f.png  the selected one, the same size

#include "theme/load.h"
#include "theme/resources.h"

#include "./panel_slices.h"
#include "./unified.h"

static inline SDL_Surface *themePanel_load(const char *name)
{
    if (theme_getImagePath(theme()->path, name, NULL) == 0)
        return NULL;
    return theme_loadImage(theme()->path, name);
}

// The box's picture, NULL without one or when its middle is see-through
static inline SDL_Surface *themePanel_picture(void)
{
    static bool loaded = false;
    static SDL_Surface *pic = NULL;
    if (!loaded) {
        loaded = true;
        pic = themePanel_load("extra/dialog-panel");
        if (pic != NULL) {
            Uint8 r, g, b, a = 0;
            if (panel_pictureUsable(pic->w, pic->h, pic->w, pic->h) && pic->format->BytesPerPixel == 4) {
                Uint32 mid = *(Uint32 *)((Uint8 *)pic->pixels + pic->h / 2 * pic->pitch + pic->w / 2 * 4);
                SDL_GetRGBA(mid, pic->format, &r, &g, &b, &a);
            }
            if (a != 255) {
                SDL_FreeSurface(pic);
                pic = NULL;
            }
        }
    }
    return pic;
}

// The colour of the box, for what is drawn on it (a dialog's buttons)
static inline Uint32 themePanel_colour(SDL_Surface *screen)
{
    SDL_Surface *pic = themePanel_picture();
    Uint8 r = 46, g = 46, b = 49;
    if (pic != NULL)
        SDL_GetRGB(*(Uint32 *)((Uint8 *)pic->pixels + pic->h / 2 * pic->pitch + pic->w / 2 * 4),
                   pic->format, &r, &g, &b);
    return SDL_MapRGB(screen->format, r, g, b);
}

static inline void themePanel_draw(SDL_Surface *screen, SDL_Rect box, int radius)
{
    SDL_Surface *pic = themePanel_picture();
    if (pic == NULL || !panel_pictureUsable(pic->w, pic->h, box.w, box.h)) {
        ui_fillRoundRect(screen, box, radius, themePanel_colour(screen));
        return;
    }
    int sx, sy;
    for (int y = 0, h; y < box.h; y += h) {
        h = panel_slice(box.h, pic->h, y, &sy);
        for (int x = 0, w; x < box.w; x += w) {
            w = panel_slice(box.w, pic->w, x, &sx);
            SDL_Rect src = {sx, sy, w, h}, dst = {box.x + x, box.y + y, 0, 0};
            SDL_BlitSurface(pic, &src, screen, &dst);
        }
    }
}

#endif // THEME_RENDER_THEME_PANEL_H__
