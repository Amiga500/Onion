#ifndef THEME_BACKGROUND_H__
#define THEME_BACKGROUND_H__

#include <SDL/SDL.h>
#include <SDL/SDL_ttf.h>
#include <stdbool.h>

#include "./load.h"
#include "./resources.h"
#include "utils/page_show.h"
#include "utils/rotate180.h"

void theme_backgroundLoad(void)
{
    char theme_path[STR_MAX];
    resources.background =
        rotate180(theme_loadImage(theme_getPath(theme_path), "background"));
#ifdef PAGE_BY_CPU // it goes on pages in ordinary memory (utils/page_show.h)
    resources.background = page_picture(resources.background, SDL_GetVideoSurface());
#endif
    resources._background_loaded = true;
}

SDL_Surface *theme_background(void)
{
    if (!resources._background_loaded)
        theme_backgroundLoad();
    return resources.background;
}

void theme_backgroundBlit(SDL_Surface *video)
{
    SDL_BlitSurface(theme_background(), NULL, video, NULL);
}

#endif // THEME_BACKGROUND_H__
