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
