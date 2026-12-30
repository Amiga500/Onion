#ifndef THEME_RESOURCES_H__
#define THEME_RESOURCES_H__

#include <SDL/SDL.h>
#include <SDL/SDL_ttf.h>
#include <stdbool.h>

#ifdef HAS_AUDIO
#include <SDL/SDL_mixer.h>

#include "./sound_load.h"
#else
#define Mix_Music void
#define Mix_Chunk void
#endif

#include "system/lang.h"
#include "utils/flags.h"
#include "utils/log.h"
#include "utils/surfaceSetAlpha.h"
#include "utils/swap_ab.h"

#include "./config.h"

#include "./button_x.h"
#include "./readable_hint.h"
#include "./resource_ids.h"

typedef struct Theme_Resources {
    Theme_s theme;
    Theme_s theme_back;
    bool _theme_loaded;
    SDL_Surface *surfaces[(int)images_count];
    TTF_Font *fonts[(int)fonts_count];
    SDL_Surface *background;
    bool _background_loaded;
    Mix_Music *bgm;
    Mix_Chunk *sound_change;
    bool _sound_change_read;
} Resources_s;

static Resources_s resources = {._theme_loaded = false,
                                .background = NULL,
                                ._background_loaded = false,
                                .bgm = NULL,
                                .sound_change = NULL,
                                ._sound_change_read = false};

typedef struct {
    SDL_Surface *toggle_off;
    SDL_Surface *toggle_on;
    SDL_Surface *arrow_left;
    SDL_Surface *arrow_right;
    SDL_Surface *arrow_left_faint;
    SDL_Surface *arrow_right_faint;
} HiddenItems_s;

static HiddenItems_s g_hidden_items;

Theme_s *theme(void)
{
    if (!resources._theme_loaded) {
        resources.theme = theme_load();
        resources.theme_back = theme_loadFromPath(resources.theme.path, false);
        resources._theme_loaded = true;
    }
    return &resources.theme;
}

SDL_Surface *resource_getSurface(ThemeImages request);

// True when a surface has no visible pixel: themes that draw their hints in
// the footer art leave icon-B-54.png empty.
static bool _surfaceIsBlank(SDL_Surface *surface)
{
    if (surface == NULL)
        return true;
    if (surface->format->BitsPerPixel != 32 || surface->format->Amask == 0)
        return false;
    bool blank = true;
    SDL_LockSurface(surface);
    for (int y = 0; blank && y < surface->h; y++) {
        const Uint32 *row = (const Uint32 *)((const Uint8 *)surface->pixels + y * surface->pitch);
        for (int x = 0; x < surface->w; x++) {
            if (row[x] & surface->format->Amask) {
                blank = false;
                break;
            }
        }
    }
    SDL_UnlockSurface(surface);
    return blank;
}

// The X button made from the theme's B button (theme/button_x.h), as a new
// 32-bit surface; NULL when that B is not a button it can read.
static SDL_Surface *_buttonXFromB(SDL_Surface *button_b)
{
    if (button_b == NULL || button_b->format->BitsPerPixel != 32)
        return NULL;
    int w = button_b->w, h = button_b->h;
    if (w < 8 || h < 8 || w > BUTTONX_MAX_SIDE || h > BUTTONX_MAX_SIDE)
        return NULL;
    uint8_t *src = malloc((size_t)w * h * 4);
    uint8_t *dst = malloc((size_t)w * h * 4);
    SDL_Surface *out = NULL;
    if (src == NULL || dst == NULL)
        goto done;
    SDL_LockSurface(button_b);
    for (int y = 0; y < h; y++) {
        const Uint32 *row = (const Uint32 *)((const Uint8 *)button_b->pixels +
                                             y * button_b->pitch);
        for (int x = 0; x < w; x++) {
            uint8_t *p = src + (y * w + x) * 4;
            SDL_GetRGBA(row[x], button_b->format, &p[0], &p[1], &p[2], &p[3]);
        }
    }
    SDL_UnlockSurface(button_b);
    if (!buttonx_generate(src, w, h, dst))
        goto done;
    out = SDL_CreateRGBSurface(SDL_SWSURFACE, w, h, 32, 0x000000ff, 0x0000ff00,
                               0x00ff0000, 0xff000000);
    if (out == NULL)
        goto done;
    SDL_SetAlpha(out, SDL_SRCALPHA, 255); // blitted with its own alpha
    SDL_LockSurface(out);
    for (int y = 0; y < h; y++) {
        Uint32 *row = (Uint32 *)((Uint8 *)out->pixels + y * out->pitch);
        for (int x = 0; x < w; x++) {
            const uint8_t *p = dst + (y * w + x) * 4;
            row[x] = SDL_MapRGBA(out->format, p[0], p[1], p[2], p[3]);
        }
    }
    SDL_UnlockSurface(out);
done:
    free(src);
    free(dst);
    return out;
}

// X button, the same everywhere it shows (GameSwitcher's Load: X DELETE,
// Kids Mode's RESTART and HELP); MainUI has none, so no stock skin has one:
// 1. the theme's (or the theme override's) skin/icon-X-54.png, then its
//    skin/extra/icon-X-54.png: a theme maker's own X comes first;
// 2. none when the theme's B button is empty: such themes draw their hints
//    in the footer art, a lone X button would not fit;
// 3. the one RedOnion ships for the theme, .tmp_update/res/theme-x/<theme
//    folder>.png (made by hand from the theme's B button);
// 4. one made now from the theme's B button (theme/button_x.h): same shape
//    and colours, an X where the B was;
// 5. .tmp_update/res/icon-X-54.png, for a B it can't make one from.
static SDL_Surface *_loadButtonX(Theme_s *t)
{
    if (theme_getImagePath(t->path, "icon-X-54", NULL) != 0)
        return theme_loadImage(t->path, "icon-X-54");
    if (theme_getImagePath(t->path, "extra/icon-X-54", NULL) != 0)
        return theme_loadImage(t->path, "extra/icon-X-54");
    // the picture of the B button itself, whichever role it has (swap_ab.h)
    SDL_Surface *button_b = resource_getSurface(swapab_on() ? BUTTON_A : BUTTON_B);
    if (_surfaceIsBlank(button_b))
        return NULL;
    char name[STR_MAX];
    if (theme_bundledButtonXName(t->path, name, sizeof(name))) {
        char path[STR_MAX * 2];
        theme_getImagePath(t->path, name, path);
        if (exists(path))
            return theme_loadImage(t->path, name);
    }
    SDL_Surface *made = _buttonXFromB(button_b);
    if (made != NULL)
        return made;
    return theme_loadImage(t->path, "extra/icon-X-54");
}

SDL_Surface *_loadImage(ThemeImages request)
{
    Theme_s *t = theme();
    int real_location, backup_location;

    if (request == BATTERY_0 ||
        request == BATTERY_20 ||
        request == BATTERY_50 ||
        request == BATTERY_80 ||
        request == BATTERY_100 ||
        request == BATTERY_CHARGING) {
        temp_flag_set("hasBatteryDisplay", true);
    }

    switch (request) {
    case BG_TITLE:
        return theme_loadImage(t->path, "bg-title");
    case LOGO:
        return theme_loadImage(t->path, "miyoo-topbar");
    case BATTERY_0:
        return theme_loadImage(t->path, "power-0%-icon");
    case BATTERY_20:
        return theme_loadImage(t->path, "power-20%-icon");
    case BATTERY_50:
        return theme_loadImage(t->path, "power-50%-icon");
    case BATTERY_80:
        return theme_loadImage(t->path, "power-80%-icon");
    case BATTERY_100:
        // "_back" is the copy an older battery percentage method left next
        // to the icon it had drawn on: used when it sits where the icon is
        // (both in the theme, or both overridden). Both missing (0, the stock
        // skin) is not that: the stock skin has no "_back", the icon was NULL
        // and every program that draws the battery crashed at 70 % or more
        // with a theme that leaves this icon to the stock skin.
        real_location = theme_getImagePath(t->path, "power-full-icon", NULL);
        backup_location =
            theme_getImagePath(t->path, "power-full-icon_back", NULL);
        return theme_loadImage(t->path, real_location == backup_location &&
                                                backup_location != 0
                                            ? "power-full-icon_back"
                                            : "power-full-icon");
    case BATTERY_CHARGING:
        return theme_loadImage(t->path, "ic-power-charge-100%");
    case BG_LIST_S:
        return theme_loadImage(t->path, "bg-list-s");
    case BG_LIST_L:
        return theme_loadImage(t->path, "bg-list-l");
    case HORIZONTAL_DIVIDER:
        return theme_loadImage(t->path, "div-line-h");
    case PROGRESS_DOT:
        return theme_loadImage(t->path, "progress-dot");
    case TOGGLE_ON:
        return theme_loadImage(t->path, "extra/toggle-on");
    case TOGGLE_OFF:
        return theme_loadImage(t->path, "extra/toggle-off");
    case BG_FOOTER:
        return theme_loadImage(t->path, "tips-bar-bg");
    // BUTTON_A and BUTTON_B are the confirm and back hints: with Swap A/B
    // in menus, the pictures of B and A (swap_ab.h)
    case BUTTON_A:
        return theme_loadImage(t->path, swapab_icon(SW_BTN_A));
    case BUTTON_B:
        return theme_loadImage(t->path, swapab_icon(SW_BTN_B));
    case BUTTON_X:
        return _loadButtonX(t);
    case LEFT_ARROW:
        return theme_loadImage(t->path, "icon-left-arrow-24");
    case RIGHT_ARROW:
        return theme_loadImage(t->path, "icon-right-arrow-24");
    case LEFT_ARROW_WB:
        return theme_loadImage(t->path, "extra/arrowLeft");
    case RIGHT_ARROW_WB:
        return theme_loadImage(t->path, "extra/arrowRight");
    case POP_BG:
        return theme_loadImage(t->path, "pop-bg");
    case EMPTY_BG:
        return theme_loadImage(t->path, "Empty");
    case PREVIEW_BG:
        return theme_loadImage(t->path, "preview-bg");
    case BRIGHTNESS_0:
        return theme_loadImage(t->path, "extra/lum0");
    case BRIGHTNESS_1:
        return theme_loadImage(t->path, "extra/lum1");
    case BRIGHTNESS_2:
        return theme_loadImage(t->path, "extra/lum2");
    case BRIGHTNESS_3:
        return theme_loadImage(t->path, "extra/lum3");
    case BRIGHTNESS_4:
        return theme_loadImage(t->path, "extra/lum4");
    case BRIGHTNESS_5:
        return theme_loadImage(t->path, "extra/lum5");
    case BRIGHTNESS_6:
        return theme_loadImage(t->path, "extra/lum6");
    case BRIGHTNESS_7:
        return theme_loadImage(t->path, "extra/lum7");
    case BRIGHTNESS_8:
        return theme_loadImage(t->path, "extra/lum8");
    case BRIGHTNESS_9:
        return theme_loadImage(t->path, "extra/lum9");
    case BRIGHTNESS_10:
        return theme_loadImage(t->path, "extra/lum10");
    case LEGEND_GAMESWITCHER:
        return theme_loadImage(t->path, "extra/gs-legend");
    case BG_POP_MENU_1:
        return theme_loadImage(t->path, "bg-pop-menu-1");
    case BG_POP_MENU_2:
        return theme_loadImage(t->path, "bg-pop-menu-2");
    case BG_POP_MENU_3:
        return theme_loadImage(t->path, "bg-pop-menu-3");
    case BG_POP_MENU_4:
        return theme_loadImage(t->path, "bg-pop-menu-4");
    case DOT_ACTIVE:
        return theme_loadImage(t->path, "dot-a");
    case DOT_NEUTRAL:
        return theme_loadImage(t->path, "dot-n");
    case BOOT_SCREEN:
        return theme_loadImage(t->path, "extra/bootScreen");
    case SCREEN_OFF:
        return theme_loadImage(t->path, "extra/Screen_Off");
    case SCREEN_OFF_SAVE:
        return theme_loadImage(t->path, "extra/Screen_Off_Save");
    case LOW_BAT:
        return theme_loadImage(t->path, "extra/lowBat");
    default:
        break;
    }
    return NULL;
}

TTF_Font *_loadFont(ThemeFonts request)
{
    Theme_s *t = theme();
    TTF_Font *font = NULL;

    switch (request) {
    case TITLE:
        return theme_loadFont(t->path, t->title.font, t->title.size);
    case HINT:
        return theme_loadFont(t->path, t->hint.font, t->hint.size);
    case GRID1x4:
        return theme_loadFont(t->path, t->grid.font, t->grid.grid1x4);
    case GRID3x4:
        return theme_loadFont(t->path, t->grid.font, t->grid.grid3x4);
    case LIST:
        font = theme_loadFont(t->path, t->list.font, t->list.size);
        TTF_SetFontStyle(font, TTF_STYLE_BOLD);
        return font;
    case BATTERY:
        return theme_loadFont(t->path, t->batteryPercentage.font,
                              t->batteryPercentage.size);
    default:
        break;
    }

    return NULL;
}

// A theme without an X button is looked up once, not at every frame.
static bool _button_x_absent = false;

SDL_Surface *resource_getSurface(ThemeImages request)
{
    if (request == BUTTON_X && _button_x_absent)
        return NULL;
    if (resources.surfaces[request] == NULL) {
        resources.surfaces[request] = _loadImage(request);
        if (request == BUTTON_X && resources.surfaces[request] == NULL)
            _button_x_absent = true;
    }
    return resources.surfaces[request];
}

// The theme images are loaded again when next used: Tweaks, after the
// accent colour has put other images in the theme overrides.
void resources_reloadImages(void)
{
    _button_x_absent = false;
    for (int i = 0; i < images_count; i++)
        if (resources.surfaces[i] != NULL) {
            SDL_FreeSurface(resources.surfaces[i]);
            resources.surfaces[i] = NULL;
        }
}

/**
 * @brief Remember to free manually !
 * 
 * @param request 
 * @return SDL_Surface* 
 */
SDL_Surface *resource_getSurfaceCopy(ThemeImages request)
{
    return _loadImage(request);
}

static void _loadFadedItem(SDL_Surface **surface, ThemeImages request, Uint8 alpha)
{
    if (!*surface) {
        *surface = resource_getSurfaceCopy(request);
        if (*surface)
            surfaceSetAlpha(*surface, alpha);
    }
}

static void _loadHiddenItem(SDL_Surface **surface, ThemeImages request)
{
    _loadFadedItem(surface, request, HIDDEN_ITEM_ALPHA);
}

void theme_loadHiddenItems()
{
    _loadHiddenItem(&g_hidden_items.toggle_off, TOGGLE_OFF);
    _loadHiddenItem(&g_hidden_items.toggle_on, TOGGLE_ON);
    _loadHiddenItem(&g_hidden_items.arrow_left, LEFT_ARROW);
    _loadHiddenItem(&g_hidden_items.arrow_right, RIGHT_ARROW);
}

// The arrows of a row that is not the selected one (list_arrows).
void theme_loadFaintArrows()
{
    _loadFadedItem(&g_hidden_items.arrow_left_faint, LEFT_ARROW, FAINT_ARROW_ALPHA);
    _loadFadedItem(&g_hidden_items.arrow_right_faint, RIGHT_ARROW, FAINT_ARROW_ALPHA);
}

static void _freeHiddenItems(HiddenItems_s *hidden)
{
    if (hidden->toggle_off)
        SDL_FreeSurface(hidden->toggle_off);
    if (hidden->toggle_on)
        SDL_FreeSurface(hidden->toggle_on);
    if (hidden->arrow_left)
        SDL_FreeSurface(hidden->arrow_left);
    if (hidden->arrow_right)
        SDL_FreeSurface(hidden->arrow_right);
    if (hidden->arrow_left_faint)
        SDL_FreeSurface(hidden->arrow_left_faint);
    if (hidden->arrow_right_faint)
        SDL_FreeSurface(hidden->arrow_right_faint);
}

TTF_Font *resource_getFont(ThemeFonts request)
{
    if (resources.fonts[request] == NULL)
        resources.fonts[request] = _loadFont(request);
    return resources.fonts[request];
}

// The hint font for text that must be read (readable_hint.h): the theme's,
// or its file at a readable size when the theme made it tiny. Kept until
// the program ends, as the other fonts.
TTF_Font *resource_getReadableHintFont(void)
{
    static TTF_Font *readable = NULL;
    int size = hint_readableSize(theme()->hint.size);
    if (size == 0)
        return resource_getFont(HINT);
    if (readable == NULL)
        readable = theme_loadFont(theme()->path, theme()->hint.font, size);
    return readable != NULL ? readable : resource_getFont(HINT);
}

void resource_reloadFont(ThemeFonts request)
{
    if (resources.fonts[request] != NULL)
        TTF_CloseFont(resources.fonts[request]);
    resources.fonts[request] = _loadFont(request);
}

Mix_Chunk *resource_getSoundChange(void)
{
#ifdef HAS_AUDIO
    if (resources.sound_change == NULL && !resources._sound_change_read) {
        resources._sound_change_read = true; // not again at every key
        char sound_path[STR_MAX * 2];
        snprintf(sound_path, STR_MAX * 2 - 1, "%ssound/change.wav",
                 theme()->path);
        resources.sound_change =
            sound_load(sound_path, "/mnt/SDCARD/miyoo/app/sound/change.wav");
    }
    return resources.sound_change;
#else
    return NULL;
#endif
}

Mix_Music *resource_getBGM(void)
{
#ifdef HAS_AUDIO
    if (resources.bgm == NULL) {
        char sound_path[STR_MAX * 2];
        snprintf(sound_path, STR_MAX * 2 - 1, "%ssound/bgm.mp3", theme()->path);
        if (!is_file(sound_path))
            strcpy(sound_path, "/mnt/SDCARD/miyoo/app/sound/bgm.mp3");
        if (is_file(sound_path))
            resources.bgm = Mix_LoadMUS(sound_path);
    }
    return resources.bgm;
#else
    return NULL;
#endif
}

SDL_Surface *resource_getPopMenuBg(int size)
{
    ThemeImages id = resource_popMenuBgId(size);
    if (id == NULL_IMAGE) {
        printf_debug("Invalid pop menu size: %i\n", size);
        return NULL;
    }
    return resource_getSurface(id);
}

SDL_Surface *resource_getBrightness(int brightness)
{
    ThemeImages id = resource_brightnessId(brightness);
    if (id == NULL_IMAGE)
        return NULL;
    return resource_getSurface(id);
}

void resources_free()
{
    temp_flag_set("hasBatteryDisplay", false);
    _button_x_absent = false;

    for (int i = 0; i < images_count; i++)
        if (resources.surfaces[i] != NULL)
            SDL_FreeSurface(resources.surfaces[i]);

    for (int i = 0; i < fonts_count; i++)
        if (resources.fonts[i] != NULL)
            TTF_CloseFont(resources.fonts[i]);

    if (resources._background_loaded)
        SDL_FreeSurface(resources.background);

    _freeHiddenItems(&g_hidden_items);

#ifdef HAS_AUDIO
    if (resources.sound_change != NULL)
        Mix_FreeChunk(resources.sound_change);

    if (resources.bgm != NULL)
        Mix_FreeMusic(resources.bgm);
#endif

    theme_saveOverrides();
    theme_freeOverrides();
}

#endif // THEME_RESOURCES_H__
