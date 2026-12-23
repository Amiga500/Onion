#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include <SDL/SDL.h>
#include <SDL/SDL_image.h>
#include <SDL/SDL_rotozoom.h>

#include "theme/render/round_aa.h"
#include "utils/log.h"

static SDL_Surface *g_image_cache_prev = NULL;
static SDL_Surface *g_image_cache_current = NULL;
static SDL_Surface *g_image_cache_next = NULL;

#ifdef LOG_DEBUG
#define DEBUG_PRINT(x) printf x
#else
#define DEBUG_PRINT(x) \
    do {               \
    } while (0)
#endif

#define MIN(a, b) (a < b) ? (a) : (b)

SDL_Surface *scaleImageIfNecessary(SDL_Surface *image, SDL_Rect target, bool stretch)
{
    if (image->w > target.w || image->h > target.h || (stretch && (image->w < target.w || image->h < target.h))) {
        double ratio_x = (double)target.w / image->w;
        double ratio_y = (double)target.h / image->h;
        double scale = MIN(ratio_x, ratio_y);

        SDL_Surface *scaledImage = zoomSurface(image, scale, scale, SMOOTHING_OFF);

        if (scaledImage) {
            printf_debug("scaled image from %dx%d to %dx%d\n", image->w, image->h, scaledImage->w, scaledImage->h);
            return scaledImage;
        }
        else {
            printf("zoomSurface failed: %s\n", SDL_GetError());
        }
    }

    return NULL;
}

SDL_Surface *loadImage(const char *image_path, SDL_Surface *screen)
{
    DEBUG_PRINT(("loadImage: %s\n", image_path));
    if (!image_path) {
        printf("Error: Image path is NULL\n");
        return NULL;
    }
    if (strlen(image_path) == 0) {
        printf("Error: Image path is empty\n");
        return NULL;
    }
    if (!screen) {
        printf("Error: Screen is NULL\n");
        return NULL;
    }
    DEBUG_PRINT(("Loading image: %s\n", image_path));
    SDL_Surface *image = IMG_Load(image_path);

    if (!image) {
        printf("Error loading image: %s\n", image_path);
        return NULL;
    }

    SDL_Surface *scaledImage = scaleImageIfNecessary(image, screen->clip_rect, false);
    if (scaledImage) {
        SDL_FreeSurface(image);
        return scaledImage;
    }

    return image;
}

SDL_Rect getCenterPos(SDL_Surface *image, SDL_Rect target)
{
    SDL_Rect image_pos = {
        target.x + (target.w - image->w) / 2,
        target.y + (target.h - image->h) / 2};

    return image_pos;
}

static SDL_Surface *g_scaled_cache = NULL;
static int g_scaled_cache_w = 0;
static int g_scaled_cache_h = 0;
static int g_scaled_cache_src_w = 0;
static int g_scaled_cache_src_h = 0;
static uint32_t g_scaled_cache_src_checksum = 0;

static void freeScaledCache(void)
{
    if (g_scaled_cache) {
        SDL_FreeSurface(g_scaled_cache);
        g_scaled_cache = NULL;
    }
    g_scaled_cache_w = 0;
    g_scaled_cache_h = 0;
    g_scaled_cache_src_w = 0;
    g_scaled_cache_src_h = 0;
    g_scaled_cache_src_checksum = 0;
}

// Content fingerprint of the source pixels. Pointer identity is not enough:
// a freed SDL_Surface address can be recycled for a different image.
static uint32_t image_checksum(SDL_Surface *image)
{
    const uint8_t *bytes = (const uint8_t *)image->pixels;
    size_t len = (size_t)image->h * (size_t)image->pitch;
    uint32_t hash = 2166136261u;
    for (size_t i = 0; i < len; i++) {
        hash ^= bytes[i];
        hash *= 16777619u;
    }
    return hash;
}

// A picture smaller than the screen, wholly on it, gets rounded corners as
// the new look's windows; one that fills the screen (a help page, a theme's
// picture) is drawn as it is.
#define VIEWER_RADIUS_MAX 20 // 14 on 640 x 480, at the v4's 752 x 560 too
static void blitImage(SDL_Surface *image, SDL_Surface *screen, SDL_Rect pos)
{
    int w = image->w, h = image->h, r = 14 * screen->w / 640;
    if (r > VIEWER_RADIUS_MAX)
        r = VIEWER_RADIUS_MAX;
    bool round = screen->format->BytesPerPixel == 4 && w < screen->w && h < screen->h &&
                 pos.x >= 0 && pos.y >= 0 && pos.x + w <= screen->w && pos.y + h <= screen->h &&
                 w >= 2 * r && h >= 2 * r;
    uint32_t corners[4 * VIEWER_RADIUS_MAX * VIEWER_RADIUS_MAX];
    bool saved = false;
    if (round && (!SDL_MUSTLOCK(screen) || SDL_LockSurface(screen) == 0)) {
        uint32_t *at = (uint32_t *)screen->pixels + pos.y * (screen->pitch / 4) + pos.x;
        roundAA_saveCorners(at, screen->pitch / 4, w, h, r, corners);
        saved = true;
        if (SDL_MUSTLOCK(screen))
            SDL_UnlockSurface(screen);
    }
    SDL_BlitSurface(image, NULL, screen, &pos);
    if (saved && (!SDL_MUSTLOCK(screen) || SDL_LockSurface(screen) == 0)) {
        // the pixels may have moved while the screen was unlocked
        uint32_t *at = (uint32_t *)screen->pixels + pos.y * (screen->pitch / 4) + pos.x;
        roundAA_putCornersBack(at, screen->pitch / 4, w, h, r, corners);
        if (SDL_MUSTLOCK(screen))
            SDL_UnlockSurface(screen);
    }
}

void drawImage(SDL_Surface *image, SDL_Surface *screen, const SDL_Rect *frame)
{
    if (!image)
        return;

    SDL_Rect target = {0, 0, screen->w, screen->h};

    if (frame != NULL) {
        target = *frame;
    }

    SDL_Surface *scaledImage = NULL;
    if (image->w > target.w || image->h > target.h) {
        // Reuse the cached scaled surface only when the same source content
        // is drawn to the same target size (avoids zoomSurface on every
        // redraw). Keyed on dimensions + pixel checksum, not on the
        // SDL_Surface pointer: a freed address can be recycled by a
        // different image. Checksum runs only when the cheap fields match.
        bool can_hit = g_scaled_cache != NULL && g_scaled_cache_w == target.w &&
                       g_scaled_cache_h == target.h &&
                       g_scaled_cache_src_w == image->w &&
                       g_scaled_cache_src_h == image->h;
        uint32_t checksum = can_hit ? image_checksum(image) : 0;
        if (can_hit && g_scaled_cache_src_checksum == checksum) {
            scaledImage = g_scaled_cache;
        }
        else {
            freeScaledCache();
            scaledImage = scaleImageIfNecessary(image, target, false);
            if (scaledImage) {
                g_scaled_cache = scaledImage;
                g_scaled_cache_w = target.w;
                g_scaled_cache_h = target.h;
                g_scaled_cache_src_w = image->w;
                g_scaled_cache_src_h = image->h;
                g_scaled_cache_src_checksum = image_checksum(image);
            }
        }
    }

    if (scaledImage) {
        blitImage(scaledImage, screen, getCenterPos(scaledImage, target));
        return;
    }

    blitImage(image, screen, getCenterPos(image, target));
}

char *drawImageByIndex(const int new_image_index, const int image_index,
                       char **images_paths, const int images_paths_count,
                       SDL_Surface *screen, SDL_Rect *frame, bool *cache_used)
{
    DEBUG_PRINT(("image_index: %d, new_image_index: %d\n", image_index,
                 new_image_index));

    if (!images_paths || images_paths_count <= 0 || !cache_used || !screen) {
        return NULL;
    }

    if (new_image_index < 0 || new_image_index >= images_paths_count) {
        // out of range, draw nothing
        printf("out of range, draw nothing\n");
        return NULL;
    }
    char *image_path_to_draw = images_paths[new_image_index];
    DEBUG_PRINT(("image_path_to_draw: %s\n", image_path_to_draw));
    if (new_image_index == image_index) {
        if (g_image_cache_current == NULL) {
            DEBUG_PRINT(("invalidating cache\n"));
            g_image_cache_prev =
                new_image_index == 0
                    ? NULL
                    : loadImage(images_paths[new_image_index - 1], screen);
            g_image_cache_current = loadImage(images_paths[new_image_index], screen);
            g_image_cache_next =
                new_image_index == images_paths_count - 1
                    ? NULL
                    : loadImage(images_paths[new_image_index + 1], screen);

            drawImage(g_image_cache_current, screen, frame);

            *cache_used = false;
            return image_path_to_draw;
        }
    }
    if (abs(new_image_index - image_index) > 1) {
        DEBUG_PRINT(("random jump, not implemented yet\n"));
        return NULL;
    }

    int move_direction = new_image_index - image_index;

    if (move_direction > 0) {
        DEBUG_PRINT(("moving forward\n"));
        if (g_image_cache_prev)
            SDL_FreeSurface(g_image_cache_prev);
        g_image_cache_prev = g_image_cache_current;
        g_image_cache_current = g_image_cache_next;
        if (new_image_index == images_paths_count - 1) {
            g_image_cache_next = NULL;
        }
        else {
            const int next_image_index = new_image_index + 1;
            char *image_path_to_load = images_paths[next_image_index];
            DEBUG_PRINT(("preloading next image '%s' for index #%d\n",
                         image_path_to_load, next_image_index));
            g_image_cache_next = loadImage(image_path_to_load, screen);
        }
        *cache_used = true;
    }
    else if (move_direction < 0) {
        DEBUG_PRINT(("moving backward\n"));

        if (g_image_cache_next)
            SDL_FreeSurface(g_image_cache_next);
        g_image_cache_next = g_image_cache_current;
        g_image_cache_current = g_image_cache_prev;
        if (new_image_index == 0) {
            g_image_cache_prev = NULL;
        }
        else {
            const int prev_image_index = new_image_index - 1;
            char *image_path_to_load = images_paths[prev_image_index];
            DEBUG_PRINT(("preloading prev image '%s' for index #%d\n",
                         image_path_to_load, prev_image_index));
            g_image_cache_prev = loadImage(image_path_to_load, screen);
        }

        *cache_used = true;
    }
    else {
        DEBUG_PRINT(("same slide\n"));
        *cache_used = true;
    }

    drawImage(g_image_cache_current, screen, frame);

    return image_path_to_draw;
}

void cleanImagesCache()
{
    DEBUG_PRINT(("cleaning images cache\n"));
    freeScaledCache();
    if (g_image_cache_prev) {
        SDL_FreeSurface(g_image_cache_prev);
        g_image_cache_prev = NULL;
    }
    if (g_image_cache_current) {
        SDL_FreeSurface(g_image_cache_current);
        g_image_cache_current = NULL;
    }
    if (g_image_cache_next) {
        SDL_FreeSurface(g_image_cache_next);
        g_image_cache_next = NULL;
    }
}
