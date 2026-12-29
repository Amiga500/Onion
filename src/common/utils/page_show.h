#ifndef UTILS_PAGE_SHOW_H__
#define UTILS_PAGE_SHOW_H__

// A page made in ordinary memory, copied to the screen by the CPU.
//
// In the graphics chip's memory each rectangle of a page is one more wait for
// the chip, now and then 20 to 25 ms long, and what is read back (text over a
// picture) is slow. Copied from there to the screen by SDL, a page is also
// turned: the panel is mounted upside down, its last pixel comes first. From
// ordinary memory SDL copies it as it is, so it is turned here.

#include <SDL/SDL.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "utils/page_turn.h"

#ifndef PAGE_TURNED
#ifdef PLATFORM_MIYOOMINI
#define PAGE_TURNED 1
#else
#define PAGE_TURNED 0
#endif
#endif

// A surface for a page: of the screen's size and format
static inline SDL_Surface *page_make(const SDL_Surface *to)
{
    const SDL_PixelFormat *f = to->format;
    return SDL_CreateRGBSurface(SDL_SWSURFACE, to->w, to->h, f->BitsPerPixel, f->Rmask, f->Gmask, f->Bmask, 0);
}

// A picture that goes on pages again and again, in the page's own order of
// colours. The files' is another: SDL then works out pixel after pixel, and
// a background, blended too though nothing shows through it, took 40 to 86 ms
// at every key. The picture itself is freed, or given back as it is when it
// cannot be done. Without its transparency when every pixel is solid.
static inline SDL_Surface *page_picture(SDL_Surface *s, const SDL_Surface *to)
{
    if (s == NULL || to == NULL || to->format->BitsPerPixel != 32 || s->format->BytesPerPixel != 4 ||
        (s->flags & SDL_SRCCOLORKEY) || (s->format->Amask == 0 && (s->flags & SDL_SRCALPHA)))
        return s;
    const SDL_PixelFormat *f = s->format, *t = to->format;
    const uint32_t a = t->Amask ? t->Amask : ~(t->Rmask | t->Gmask | t->Bmask);
    if (SDL_MUSTLOCK(s) && SDL_LockSurface(s) != 0)
        return s;
    bool solid = true;
    if (f->Amask != 0 && (s->flags & SDL_SRCALPHA))
        for (int y = 0; y < s->h && solid; y++) {
            const uint32_t *row = (const uint32_t *)((const uint8_t *)s->pixels + y * s->pitch);
            uint32_t all = f->Amask;
            for (int x = 0; x < s->w; x++)
                all &= row[x];
            solid = all == f->Amask;
        }
    SDL_Surface *out = SDL_CreateRGBSurface(SDL_SWSURFACE, s->w, s->h, 32, t->Rmask, t->Gmask, t->Bmask, solid ? 0 : a);
    if (out != NULL) {
        for (int y = 0; y < s->h; y++) {
            const uint32_t *from = (const uint32_t *)((const uint8_t *)s->pixels + y * s->pitch);
            uint32_t *at = (uint32_t *)((uint8_t *)out->pixels + y * out->pitch);
            for (int x = 0; x < s->w; x++) {
                const uint32_t p = from[x];
                at[x] = ((p & f->Rmask) >> f->Rshift) << t->Rshift | ((p & f->Gmask) >> f->Gshift) << t->Gshift |
                        ((p & f->Bmask) >> f->Bshift) << t->Bshift |
                        (solid ? 0 : ((p & f->Amask) >> f->Ashift) * (a & (~a + 1)));
            }
        }
    }
    if (SDL_MUSTLOCK(s))
        SDL_UnlockSurface(s);
    if (out == NULL)
        return s;
    SDL_FreeSurface(s);
    return out;
}

// A part of the page (NULL: all of it), at its place on the screen; not shown
// before SDL_Flip. Both are of 32 bits and of one size (page_make).
static inline void page_put(SDL_Surface *page, SDL_Surface *to, const SDL_Rect *part)
{
    int x = 0, y = 0, right = page->w, bottom = page->h;
    if (part != NULL) {
        x = part->x > 0 ? part->x : 0, y = part->y > 0 ? part->y : 0;
        if (part->x + part->w < right)
            right = part->x + part->w;
        if (part->y + part->h < bottom)
            bottom = part->y + part->h;
    }
    if (x >= right || y >= bottom || SDL_LockSurface(to) != 0)
        return;
    for (; y < bottom; y++) {
        const uint32_t *from = (const uint32_t *)((const uint8_t *)page->pixels + y * page->pitch) + x;
        if (PAGE_TURNED)
            page_turnRow((uint32_t *)((uint8_t *)to->pixels + (to->h - 1 - y) * to->pitch) + to->w - right, from, right - x);
        else
            memcpy((uint32_t *)((uint8_t *)to->pixels + y * to->pitch) + x, from, (size_t)(right - x) * 4);
    }
    SDL_UnlockSurface(to);
}

static inline void page_show(SDL_Surface *page, SDL_Surface *to)
{
    page_put(page, to, NULL);
    SDL_Flip(to);
}

#endif // UTILS_PAGE_SHOW_H__
