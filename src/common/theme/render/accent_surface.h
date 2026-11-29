#ifndef RENDER_ACCENT_SURFACE_H__
#define RENDER_ACCENT_SURFACE_H__

// A picture's red accent moved to the accent chosen in Tweaks, pixel by
// pixel (accent_recolourPixel in theme/accent.h: other hues, greys and
// white left alone, transparency kept). Nothing to do with red. Same as
// the Battery Monitor's own copy; for the programs' pictures that are not
// theme images (installUI's tips).

#include <SDL/SDL.h>

#include "../accent.h"

static inline void accent_recolourSurface(SDL_Surface *s)
{
    if (s == NULL || !accent_isCustom())
        return;
    int bpp = s->format->BytesPerPixel;
    if (bpp != 3 && bpp != 4)
        return;
    if (SDL_MUSTLOCK(s) && SDL_LockSurface(s) != 0)
        return;
    for (int y = 0; y < s->h; y++) {
        Uint8 *row = (Uint8 *)s->pixels + y * s->pitch;
        for (int x = 0; x < s->w; x++) {
            Uint8 *p = row + x * bpp;
            Uint32 v = bpp == 4 ? *(Uint32 *)p : (Uint32)(p[0] | p[1] << 8 | p[2] << 16);
            Uint8 r, g, b, a;
            SDL_GetRGBA(v, s->format, &r, &g, &b, &a);
            if (a == 0)
                continue;
            accent_recolourPixel(&r, &g, &b);
            v = SDL_MapRGBA(s->format, r, g, b, a);
            if (bpp == 4)
                *(Uint32 *)p = v;
            else {
                p[0] = v & 0xFF;
                p[1] = (v >> 8) & 0xFF;
                p[2] = (v >> 16) & 0xFF;
            }
        }
    }
    if (SDL_MUSTLOCK(s))
        SDL_UnlockSurface(s);
}

#endif // RENDER_ACCENT_SURFACE_H__
