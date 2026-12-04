#ifndef RENDER_ACCENT_SURFACE_H__
#define RENDER_ACCENT_SURFACE_H__

// A picture's red accent moved to the accent chosen in Tweaks, pixel by
// pixel (accent_recolourPixel in theme/accent.h: other hues, greys and
// white left alone, transparency kept). Nothing to do with red. Same as
// the Battery Monitor's own copy; for the programs' pictures that are not
// theme images (installUI's tips).

#include <SDL/SDL.h>
#include <stdlib.h>

#include "../accent.h"
#include "../accent_cache.h"

static inline void accent_recolourSurface(SDL_Surface *s)
{
    if (s == NULL || !accent_isCustom())
        return;
    int bpp = s->format->BytesPerPixel;
    if (bpp != 3 && bpp != 4)
        return;
    // each colour recoloured once (accent_cache.h); calloc: 36 KB
    AccentCache *cache = calloc(1, sizeof(AccentCache));
    if (SDL_MUSTLOCK(s) && SDL_LockSurface(s) != 0) {
        free(cache);
        return;
    }
    for (int y = 0; y < s->h; y++) {
        Uint8 *row = (Uint8 *)s->pixels + y * s->pitch;
        for (int x = 0; x < s->w; x++) {
            Uint8 *p = row + x * bpp;
            Uint32 v = bpp == 4 ? *(Uint32 *)p : (Uint32)(p[0] | p[1] << 8 | p[2] << 16);
            Uint32 out;
            if (cache && accent_cacheGet(cache, v, &out)) {
                if (out == v)
                    continue;
                v = out;
            }
            else {
                Uint8 r, g, b, a;
                SDL_GetRGBA(v, s->format, &r, &g, &b, &a);
                if (a == 0)
                    continue;
                accent_recolourPixel(&r, &g, &b);
                out = SDL_MapRGBA(s->format, r, g, b, a);
                if (cache)
                    accent_cachePut(cache, v, out);
                if (out == v)
                    continue;
                v = out;
            }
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
    free(cache);
}

#endif // RENDER_ACCENT_SURFACE_H__
