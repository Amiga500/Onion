#ifndef THEME_LOAD_H__
#define THEME_LOAD_H__

#include <SDL/SDL.h>
#include <SDL/SDL_image.h>
#include <SDL/SDL_ttf.h>

#include "utils/file.h"
#include "utils/json.h"
#include "utils/str.h"

#include "./image_path.h"

#define SYSTEM_CONFIG "/mnt/SDCARD/system.json"
#define FALLBACK_FONT "/customer/app/Exo-2-Bold-Italic.ttf"
#define FALLBACK_THEME_PATH "/mnt/SDCARD/miyoo/app/"

typedef SDL_Surface *(*ScaleSurfaceFunc)(SDL_Surface *surface, double xScale, double yScale, int smoothing);

static ScaleSurfaceFunc scaleSurfaceFunc = NULL;

void theme_initScaling(double scale, ScaleSurfaceFunc scaleSurface)
{
    g_scale = scale;
    scaleSurfaceFunc = scaleSurface;
}

// A picture file as the theme's are loaded: 32 bits with alpha, scaled for
// the screen. NULL when it can't be loaded.
SDL_Surface *theme_loadImageFile(const char *image_path)
{
    printf_debug("Loading image: %s\n", image_path);

    SDL_Surface *image = IMG_Load(image_path);

    if (!image) {
        printf_debug("Failed to load image: %s\n", image_path);
        return NULL;
    }

    if (image->format->BitsPerPixel != 32) {
        // Normalize to 32-bit surface with alpha channel
        SDL_Surface *converted = SDL_CreateRGBSurface(SDL_SWSURFACE, image->w, image->h, 32,
                                                      0x000000ff, 0x0000ff00, 0x00ff0000, 0xff000000);
        SDL_BlitSurface(image, NULL, converted, NULL);
        SDL_FreeSurface(image);
        image = converted;
    }

    if (g_scale != 1.0 && scaleSurfaceFunc) {
        SDL_Surface *scaled = scaleSurfaceFunc(image, g_scale, g_scale, 1);
        SDL_FreeSurface(image);
        image = scaled;
    }

    return image;
}

SDL_Surface *theme_loadImage(const char *theme_path, const char *name)
{
    char image_path[512];
    theme_getImagePath(theme_path, name, image_path);
    return theme_loadImageFile(image_path);
}

TTF_Font *theme_loadFont(const char *theme_path, const char *font, int size)
{
    char font_path[STR_MAX * 2];
    if (font[0] == '/')
        strncpy(font_path, font, STR_MAX * 2 - 1);
    else
        snprintf(font_path, STR_MAX * 2, "%s%s", theme_path, font);
    if (g_scale != 1.0)
        size = (int)(size * g_scale);
    TTF_Font *opened = TTF_OpenFont(exists(font_path) ? font_path : FALLBACK_FONT, size);
    // A theme font that is there but cannot be opened (damaged, cut, not a
    // font) gave NULL to every program, which drew no text or crashed
    // (stability review b3): the fallback font instead.
    if (opened == NULL && strcmp(font_path, FALLBACK_FONT) != 0)
        opened = TTF_OpenFont(FALLBACK_FONT, size);
    return opened;
}

char *theme_getPath(char *theme_path)
{
    cJSON *j = json_load(SYSTEM_CONFIG);
    json_getString(j, "theme", theme_path);
    cJSON_Delete(j);

    if (strcmp(theme_path, "./") == 0 || !is_dir(theme_path)) {
        strcpy(theme_path, FALLBACK_THEME_PATH);
    }

    return theme_path;
}

#endif // THEME_LOAD_H__
