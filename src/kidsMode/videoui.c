// kidui - unified games and videos carousel for Onion OS
//
// Shows the device's favorites (/mnt/SDCARD/Roms/favourite.json) one game
// at a time: big box art, big label, left/right to browse, A to play.
// Holding SELECT+START for 3 seconds opens a 4-digit PIN entry.
//
// All screens render through Onion's own theme engine (common/theme/*):
// the active theme's fonts, colors, background, header/footer bars, list
// rows and button hints — so Kids Mode looks native next to MainUI/Tweaks.
//
// Output protocol (written to /tmp/kidmode_ui_result, consumed by
// kid_mode_loop.sh; stdout is NOT used for results because the device's
// SDL/driver stack prints noise there):
//   exit 0:  "LAUNCH" \n <launch path> \n <rom path>        (resume)
//            "LAUNCH_FRESH" \n <launch path> \n <rom path>  (start over)
//   exit 3:  "PIN" \n <4 digits>
//   exit 5:  "MENU" \n "UNLOCK"
//            "MENU" \n "ADDTIME" \n <minutes>   (inline add-time selector)
//            "MENU" \n "NOTIMER"                (turn the play timer off)
//            "MENU" \n "SWITCHPROFILE" \n Main|Guest
//            "TIMER" \n <minutes>               (--pick-timer mode)
//            "PROFILE" \n Main|Guest \n <minutes> (--pick-profile mode)
//   exit 7:  "POWEROFF"  (5 minutes after the timer reached zero)
//   exit 1:  canceled / error / nothing selected (result file removed)
//
// PIN screens: UP/DOWN changes the digit, LEFT/RIGHT moves, A confirms
// (START is a silent alias). --notice "..." shows a short message under the
// PIN boxes (e.g. "Wrong PIN - try again"); it clears when the screen is
// left. --start-pin opens the carousel directly on its PIN screen, so a
// failed attempt can retry in place instead of bouncing to the kid screen.
//
// Modes:
//   kidui [--start-pin] [-t "..."] [--notice "..."]
//                                  carousel (default)
//   kidui --set-pin -t "..." [--notice "..."]
//                                  PIN entry only (for initial PIN setup)
//   kidui --parent-menu --remaining S
//                                  post-PIN parent menu (S = seconds left,
//                                  -1 = timer off). "Add play time" is an
//                                  Onion-style value selector: LEFT/RIGHT
//                                  picks 5-120 min, A/START applies, and the
//                                  info line previews the new remaining time.
//   kidui --pick-timer [--no-off] -t "..."
//                                  minutes picker; with --no-off B cancels
//                                  (exit 1) instead of choosing 0
//   kidui --pick-profile --current-profile Main|Guest
//                                  startup profile and session-timer picker
//
// Play timer: kid_mode_loop.sh's ticker writes the remaining seconds to
// /tmp/kidmode_remaining. The carousel shows it as a small chip and flips
// to a friendly "Time's up!" screen at zero (SELECT+START still works).
// If that screen is left alone for 5 minutes, kidui exits with code 7 and
// the loop powers the device off cleanly.

#include <SDL/SDL.h>
#include <SDL/SDL_image.h>
#include <SDL/SDL_rotozoom.h>
#include <SDL/SDL_ttf.h>
#include <dirent.h>
#include <fcntl.h>
#include <limits.h>
#include <signal.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <strings.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#include "artwork_large.h"
#include "artwork_prefetch.h"
#include "artwork_scaler.h"
#include "artwork_size.h"
#include "duration_probe.h"

#include "components/JsonGameEntry.h"
#include "components/list.h"
#include "system/battery.h"
#include "header_pill.h"
#include "parent_menu.h"
#include "system/display.h"
#include "system/keymap_sw.h"
#include "theme/background.h"
#include "theme/theme.h"
#include "utils/config.h"
#include "utils/keystate.h"
#include "utils/log.h"
#include "utils/msleep.h"
#include "utils/sdl_init.h"
#include "utils/str.h"

#define MAX_GAMES 500
#define MAX_FOLDER_DEPTH 16
#define PIN_LEN 4
#define UNLOCK_HOLD_MS 3000
#define UNLOCK_BAR_SHOW_MS 800
#define PIN_IDLE_TIMEOUT_MS 30000
#define REMAINING_POLL_MS 2000
#define SELECTION_WRITE_DELAY_MS 300
#define TIMESUP_OFF_SECONDS (5 * 60)
#define TIMESUP_SINCE_FILE "/tmp/kidsmode_timesup_since"
#define CAROUSEL_DIM_DELAY_MS 30000
#define CAROUSEL_OFF_DELAY_MS 45000
#define CAROUSEL_DIM_RAW 3
#define CAROUSEL_DIMMED_FLAG "/tmp/kidsmode_carousel_dimmed"
#define REMAINING_FILE "/tmp/kidsmode_remaining"
#define RESULT_FILE "/tmp/kidsmode_ui_result"
#define DEFAULT_VIDEOS_DIR "/mnt/SDCARD/Media/KidsMode/Main"
#define FAVORITES_PATH "/mnt/SDCARD/Roms/favourite.json"
#define SCREEN_REFLECTION_PATH \
    "/mnt/SDCARD/App/KidsMode/screen-reflection.png"

typedef enum { SCREEN_CAROUSEL,
               SCREEN_PIN,
               SCREEN_EMPTY,
               SCREEN_TIMESUP,
               SCREEN_MENU,
               SCREEN_CAROUSEL_SETTINGS,
               SCREEN_OTHER_OPTIONS,
               SCREEN_CATEGORIES,
               SCREEN_PICKTIMER,
               SCREEN_PICKPROFILE,
               SCREEN_CONFIRM_RESTART,
               SCREEN_HELP,
               SCREEN_CONFIRM_START,
               SCREEN_INFO } Screen;

#define CAROUSEL_FLOORS 0
#define CAROUSEL_CATEGORIES 1
#define CATEGORY_MOVIES 0
#define CATEGORY_MUSIC 1
#define CATEGORY_CARTOONS 2
#define CATEGORY_SERIES 3
#define CATEGORY_STORIES 4
#define LOCKFLOOR_RESULT_FILE "/tmp/kidsmode_lockfloor_result"
#define CATEGORIES_RESULT_FILE "/tmp/kidsmode_categories_result"
#define SAVESTATES_RESULT_FILE "/tmp/kidsmode_savestates_result"
#define FLOOR_STATE_FILE "/tmp/kidsmode_floor"
#define SELECTION_STATE_FILE "/tmp/kidsmode_selection"
#define GAME_SELECTION_STATE_FILE "/tmp/kidsmode_game_selection"
#define VIDEO_SELECTION_STATE_FILE "/tmp/kidsmode_video_selection"
#define FOLDER_STATE_FILE "/tmp/kidsmode_folder"
#define FOLDER_HISTORY_FILE "/tmp/kidsmode_folder_history"
#define DEFAULT_FOLDER_SELECTIONS_DIR \
    "/mnt/SDCARD/Saves/KidsMode/Main/series_selections"
#define DEFAULT_VIDEO_THUMBNAIL_CACHE_DIR \
    "/mnt/SDCARD/Saves/KidsMode/Main/artwork_cache"
#define VIDEO_THUMBNAIL_RENDER_VERSION 2
#define KIDSPLAY_PATH "/mnt/SDCARD/App/KidsMode/bin/kidsplay"
#define KIDSPLAY_LIB_DIR "/mnt/SDCARD/App/KidsMode/lib"
#define TIMER_STEP 5
#define TIMER_MAX 120

// Big kid-facing text sizes (the theme's own sizes are used for header,
// list rows and hints via resource_getFont)
#define GAME_LABEL_FONT_SIZE 30
#define EPISODE_MIN_FONT_SIZE 14
#define EPISODE_MAX_LINES 6
#define EPISODE_MAX_WORDS 128
#define BIG_VALUE_FONT_SIZE 48
// Longer helper sentences use the theme's LIST font (the readable upright
// face Onion pairs with its display font in the Apps menu) at a controlled
// size — theme hint fonts are display faces sized for short labels
#define INFO_FONT_SIZE 22

static bool quit = false;
static bool dirty = true; // set by any render function that needs to keep
                          // animating (e.g. a scrolling title) on the next
                          // loop tick, even with no new input
static KeyState keystate[320] = {(KeyState)0};

// Carousel backlight timer. This deliberately controls PWM brightness only:
// it never clears, redraws or flips a framebuffer page. POWER remains owned
// entirely by Onion, so normal system sleep/wake is not replaced by kidui.
static uint32_t carousel_last_activity;
static uint32_t carousel_last_backlight_check;
static uint32_t carousel_last_loop_tick;
static int carousel_backlight_stage; // 0 = lit, 1 = dim, 2 = off
static long carousel_saved_brightness = -1;
static bool carousel_was_active;
static bool carousel_system_screen_off;

static void setCarouselDimmedFlag(bool enabled)
{
    if (!enabled) {
        unlink(CAROUSEL_DIMMED_FLAG);
        return;
    }
    FILE *fp = fopen(CAROUSEL_DIMMED_FLAG, "w");
    if (fp != NULL)
        fclose(fp);
}

static void restoreCarouselBacklight(void)
{
    if (carousel_backlight_stage != 0 && carousel_saved_brightness > 0)
        display_setBrightnessRaw((uint32_t)carousel_saved_brightness);
    carousel_backlight_stage = 0;
    carousel_system_screen_off = false;
    setCarouselDimmedFlag(false);
}

static void stopCarouselDimmer(void)
{
    // During shutdown the Onion splash must be drawn while the backlight
    // remains black. Restoring here would briefly expose the last carousel
    // frame before kid_mode_loop.sh has finished painting that splash.
    if (access("/tmp/.offOrder", F_OK) == 0 ||
        access("/tmp/shutting_down", F_OK) == 0) {
        carousel_backlight_stage = 0;
        carousel_system_screen_off = false;
        setCarouselDimmedFlag(false);
    }
    else {
        restoreCarouselBacklight();
    }
    carousel_was_active = false;
    carousel_last_loop_tick = 0;
}

static void updateCarouselDimmer(uint32_t ticks, bool carousel_active)
{
    if (!carousel_active) {
        if (carousel_was_active || carousel_backlight_stage != 0)
            stopCarouselDimmer();
        return;
    }

    if (!carousel_was_active) {
        carousel_was_active = true;
        carousel_last_activity = ticks;
        long current = display_getBrightnessRaw();
        if (current > 0)
            carousel_saved_brightness = current;
    }

    // keymon suspends kidui during a real system sleep, so kidui may never
    // observe the brief zero-brightness interval itself. A long gap between
    // two loop iterations is therefore also treated as a wake: preserve the
    // brightness restored by Onion and restart the inactivity timer.
    if (carousel_last_loop_tick != 0 &&
        ticks - carousel_last_loop_tick > 1000) {
        long current = display_getBrightnessRaw();
        if (current > 0) {
            carousel_saved_brightness = current;
            carousel_backlight_stage = 0;
            carousel_system_screen_off = false;
            setCarouselDimmedFlag(false);
        }
        carousel_last_activity = ticks;
    }
    carousel_last_loop_tick = ticks;

    // Detect Onion's own display-off/display-on transition without touching
    // its POWER handling. While Onion reports zero, park our timer. Once it
    // restores the configured brightness, begin a fresh 30/15-second cycle.
    if (ticks - carousel_last_backlight_check >= 250) {
        carousel_last_backlight_check = ticks;
        long current = display_getBrightnessRaw();

        if (carousel_system_screen_off) {
            if (current > 0) {
                carousel_system_screen_off = false;
                carousel_backlight_stage = 0;
                carousel_saved_brightness = current;
                carousel_last_activity = ticks;
                setCarouselDimmedFlag(false);
            }
            else {
                carousel_last_activity = ticks;
            }
            return;
        }

        if (carousel_backlight_stage == 0 && current == 0) {
            carousel_system_screen_off = true;
            carousel_last_activity = ticks;
            return;
        }

        if (carousel_backlight_stage == 1) {
            if (current == 0) {
                carousel_system_screen_off = true;
                carousel_last_activity = ticks;
                return;
            }
            if (current > CAROUSEL_DIM_RAW) {
                carousel_backlight_stage = 0;
                carousel_saved_brightness = current;
                carousel_last_activity = ticks;
                setCarouselDimmedFlag(false);
            }
        }
        else if (carousel_backlight_stage == 2 && current > 0) {
            carousel_backlight_stage = 0;
            carousel_saved_brightness = current;
            carousel_last_activity = ticks;
            setCarouselDimmedFlag(false);
        }
    }

    if (carousel_saved_brightness <= 0)
        return;

    uint32_t idle = ticks - carousel_last_activity;
    if (carousel_backlight_stage == 0 && idle >= CAROUSEL_DIM_DELAY_MS) {
        long current = display_getBrightnessRaw();
        if (current > 0)
            carousel_saved_brightness = current;
        display_setBrightnessRaw(CAROUSEL_DIM_RAW);
        carousel_backlight_stage = 1;
        setCarouselDimmedFlag(true);
    }
    if (carousel_backlight_stage == 1 && idle >= CAROUSEL_OFF_DELAY_MS) {
        display_setBrightnessRaw(0);
        carousel_backlight_stage = 2;
        setCarouselDimmedFlag(true);
    }
}

typedef struct {
    JsonGameEntry item;
    bool is_folder;
    bool hide_label;
} VideoEntry;

static VideoEntry games[MAX_GAMES];
static int games_count = 0;
static int current = 0;
static char current_folder[STR_MAX] = "";
static char single_media_root[STR_MAX] = "";
static bool single_media_root_checked;

typedef enum { FLOOR_GAMES = 0, FLOOR_VIDEOS = 1 } ContentFloor;
static ContentFloor current_floor = FLOOR_GAMES;
static int game_selection = 0;
static int video_selection = 0;
static char videos_dir[STR_MAX] = DEFAULT_VIDEOS_DIR;
static char folder_selections_dir[STR_MAX] = DEFAULT_FOLDER_SELECTIONS_DIR;
static char folder_selections_index[STR_MAX] = "";
static char video_thumbnail_cache_dir[STR_MAX] =
    DEFAULT_VIDEO_THUMBNAIL_CACHE_DIR;
static char game_select_path[STR_MAX] = "";
static char video_select_path[STR_MAX] = "";
static char last_game_path[STR_MAX] = "";
static char last_media_index_path[STR_MAX] = "";
static int content_offset_y = 0;
static bool floor_locked = false;
static bool show_stories = true;
static bool show_movies = true;
static bool show_series = true;
static bool show_music = true;
static bool show_cartoons = true;
static bool selection_state_dirty;
static uint32_t selection_changed_at;

#define MAX_FOLDER_MEMORY 128
#define MAX_VIDEO_DIR_CACHE 512
#define MAX_ARTWORK_DIR_CACHE 64
#define VIDEO_ARTWORK_CACHE_SIZE 12
#define VIDEO_LIST_CACHE_SIZE 6
typedef struct {
    char folder[STR_MAX];
    char selection[STR_MAX];
} FolderSelectionMemory;
typedef struct {
    char folder[STR_MAX];
    char media[STR_MAX];
} LastMediaMemory;
typedef struct {
    char path[STR_MAX];
    bool has_media;
} VideoDirCacheEntry;
typedef struct {
    char label[STR_MAX];
    char path[STR_MAX];
    int priority;
} ArtworkIndexEntry;
typedef struct {
    char folder[STR_MAX];
    ArtworkIndexEntry *entries;
    int count;
    int capacity;
} ArtworkDirIndex;
typedef struct {
    char folder[STR_MAX];
    VideoEntry *entries;
    int count;
    unsigned long age;
} VideoListCacheEntry;
static FolderSelectionMemory folder_memory[MAX_FOLDER_MEMORY];
static int folder_memory_count;
static LastMediaMemory last_media_memory[MAX_FOLDER_MEMORY];
static int last_media_memory_count;
static VideoDirCacheEntry video_dir_cache[MAX_VIDEO_DIR_CACHE];
static int video_dir_cache_count;
static ArtworkDirIndex artwork_dir_cache[MAX_ARTWORK_DIR_CACHE];
static int artwork_dir_cache_count;
static VideoListCacheEntry video_list_cache[VIDEO_LIST_CACHE_SIZE];
static unsigned long video_list_cache_age;

static SDL_Surface *artwork = NULL;
// Share a bounded LRU between floors; their image layouts remain distinct.
typedef struct {
    char path[STR_MAX];
    int floor;
    SDL_Surface *surface;
    unsigned long age;
} VideoArtworkCacheEntry;
static VideoArtworkCacheEntry video_artwork_cache[VIDEO_ARTWORK_CACHE_SIZE];
static unsigned long video_artwork_cache_age;
static bool thumbnail_cache_dir_ready;
// Video durations (duration_probe.h): the one probe running, the video
// waiting for one, and the last duration read (the card is drawn on every
// frame: no file read each time).
static pid_t duration_probe_pid;
static char duration_probe_cache[STR_MAX];
static char duration_wanted_source[STR_MAX];
static char duration_wanted_cache[STR_MAX];
static uint32_t duration_wanted_since;
static char duration_known_source[STR_MAX];
static int duration_known_seconds = DURATION_NONE;
static SDL_Surface *crt_fallback = NULL;
static SDL_Surface *screen_reflection = NULL;
static bool screen_reflection_checked = false;
static SDL_Surface *arrow_up = NULL;
static SDL_Surface *arrow_down = NULL;
static bool vertical_arrows_checked = false;
static int artwork_index = -1;
// The pictures next to the selected one, prepared while idle
// (artwork_prefetch.h): the bits done for this selection, and the way the
// carousel last moved (+1 RIGHT, -1 LEFT).
static unsigned artwork_prefetch_tried;
static int artwork_prefetch_direction = 1;
// Holding LEFT/RIGHT (artwork_prefetch.h): pictures not in the cache left
// out until the steps stop; artwork_deferred, the selected one was.
static bool artwork_scroll_fast;
static bool artwork_deferred;

// Cached title layout: a game title too long for one line is split into
// two balanced lines instead (see splitTwoLines below). Recomputed only
// when the selected game changes.
static int title_for_index = -1;
static bool title_two_lines = false;
static char title_line1[STR_MAX] = "";
static char title_line2[STR_MAX] = "";
static int episode_title_for_index = -1;
static int episode_title_line_count = 0;
static TTF_Font *episode_title_font = NULL;
static char episode_title_lines[EPISODE_MAX_LINES][STR_MAX] = {{0}};

static int pin_digits[PIN_LEN] = {0, 0, 0, 0};
static int pin_cursor = 0;
static char pin_notice[STR_MAX] = ""; // short message under the PIN boxes

static TTF_Font *font_gamelabel = NULL; // theme list font, large + bold
// Smaller versions of the same face are loaded only for exceptionally long
// episode titles. Most titles keep the normal large carousel font.
static TTF_Font *font_episode_sizes[GAME_LABEL_FONT_SIZE + 1] = {NULL};
static TTF_Font *font_bigvalue = NULL;  // theme title font, large
static TTF_Font *font_info = NULL;      // theme list font, sentence-sized
static TTF_Font *font_help_key = NULL;  // theme hint font, sentence-sized

// Fonts are loaded lazily (on first actual use) rather than all three
// unconditionally at startup: each screen (PIN, timer picker, menu,
// carousel...) only needs one or two of them, and every kidui invocation
// is a separate process — loading all three every single time, even for
// screens that use none of them, was pure waste that added up across the
// several process launches a single arm sequence goes through.
static TTF_Font *getFontGameLabel(void)
{
    if (font_gamelabel == NULL) {
        font_gamelabel = theme_loadFont(theme()->path, theme()->list.font,
                                        GAME_LABEL_FONT_SIZE);
        if (font_gamelabel != NULL)
            TTF_SetFontStyle(font_gamelabel, TTF_STYLE_BOLD);
    }
    return font_gamelabel;
}

static TTF_Font *getEpisodeFont(int size)
{
    if (size >= GAME_LABEL_FONT_SIZE)
        return getFontGameLabel();
    if (size < EPISODE_MIN_FONT_SIZE)
        size = EPISODE_MIN_FONT_SIZE;
    if (font_episode_sizes[size] == NULL) {
        font_episode_sizes[size] =
            theme_loadFont(theme()->path, theme()->list.font, size);
        if (font_episode_sizes[size] != NULL)
            TTF_SetFontStyle(font_episode_sizes[size], TTF_STYLE_BOLD);
    }
    return font_episode_sizes[size];
}

static TTF_Font *getFontBigValue(void)
{
    if (font_bigvalue == NULL)
        font_bigvalue = theme_loadFont(theme()->path, theme()->title.font,
                                       BIG_VALUE_FONT_SIZE);
    return font_bigvalue;
}

static TTF_Font *getFontInfo(void)
{
    if (font_info == NULL)
        font_info =
            theme_loadFont(theme()->path, theme()->list.font, INFO_FONT_SIZE);
    return font_info;
}

// Controls & tips: the keys in the theme's hint face (the one of the
// footer's button labels), at the size of the sentences next to them.
static TTF_Font *getFontHelpKey(void)
{
    if (font_help_key == NULL)
        font_help_key =
            theme_loadFont(theme()->path, theme()->hint.font, INFO_FONT_SIZE);
    return font_help_key;
}

// Solid panels drawn over the theme background (PIN boxes, art fallback).
// Fixed dark slate so white text stays readable on any theme.
static const SDL_Color COLOR_WHITE = {255, 255, 255};
static const SDL_Color COLOR_WARNING_RED = {255, 64, 64};
static const SDL_Color COLOR_TIMESUP_GREEN = {76, 217, 100};
static const uint32_t FALLBACK_BG = 0x1A1B26; // if the theme background fails
static const uint32_t PIN_BOX_COLOR = 0x2E3350;
// The PIN boxes as Clock's: the panels' grey, the active one in the accent
static const uint32_t PIN_DIGIT_PANEL = 0x2E2E31;

// Accent = the active theme's "current page" color (what MainUI uses to
// highlight the active tab number)
static SDL_Color accentColor(void)
{
    return theme()->currentpage.color;
}

// Words drawn on the theme's background in the accent (Time's up!, the
// timer's value, the PIN notice, the unlock bar): helpAccent, which falls
// back to RedOnion red where the theme's colour would not show.
static SDL_Color helpAccent(void);

static uint32_t accentHex(void)
{
    SDL_Color c = accentColor();
    return ((uint32_t)c.r << 16) | ((uint32_t)c.g << 8) | c.b;
}

static int s_battery = -1;

static int batteryPercentage(void)
{
    if (s_battery < 0)
        s_battery = battery_getPercentage();
    return s_battery;
}

// On the Miyoo, image files come out of the loader 180°-rotated relative
// to text rendering — Onion's own theme_backgroundLoad() corrects this by
// rotating the loaded background (see common/theme/background.h). Do the
// same for box art. Rects and TTF text must NOT be rotated.
static void rotate180InPlace(SDL_Surface *surface)
{
    if (surface == NULL || surface->format->BytesPerPixel != 4)
        return;
    uint32_t *pixels = (uint32_t *)surface->pixels;
    int pitch = surface->pitch / 4;
    int total = surface->h * pitch;
    for (int i = 0, j = total - 1; i < j; i++, j--) {
        uint32_t tmp = pixels[i];
        pixels[i] = pixels[j];
        pixels[j] = tmp;
    }
}

// The device's libSDL_rotozoom flips zoomed surfaces vertically, so scale
// box art ourselves (simple bilinear, ARGB8888 in and out).
static SDL_Surface *scaleSurface(SDL_Surface *src, int dst_w, int dst_h)
{
    if (src == NULL || dst_w < 1 || dst_h < 1)
        return NULL;

    SDL_Surface *src32 = SDL_CreateRGBSurface(
        SDL_SWSURFACE, src->w, src->h, 32, 0x00FF0000, 0x0000FF00, 0x000000FF,
        0xFF000000);
    if (src32 == NULL)
        return NULL;
    SDL_SetAlpha(src, 0, 255); // copy alpha channel as-is
    SDL_BlitSurface(src, NULL, src32, NULL);

    SDL_Surface *dst = SDL_CreateRGBSurface(
        SDL_SWSURFACE, dst_w, dst_h, 32, 0x00FF0000, 0x0000FF00, 0x000000FF,
        0xFF000000);
    if (dst == NULL) {
        SDL_FreeSurface(src32);
        return NULL;
    }

    uint32_t *sp = (uint32_t *)src32->pixels;
    uint32_t *dp = (uint32_t *)dst->pixels;
    int sw = src32->w, sh = src32->h;
    int spitch = src32->pitch / 4, dpitch = dst->pitch / 4;

    // Precompute horizontal sampling once. The former implementation used
    // floating-point divisions and sixteen floating multiplies per output
    // pixel, which made the first display of a large poster noticeably slow
    // on the Cortex-A7. Fixed-point bilinear interpolation produces the same
    // smooth result with integer arithmetic.
    int *sample_x = malloc((size_t)dst_w * 3 * sizeof(*sample_x));
    if (sample_x == NULL) {
        SDL_FreeSurface(src32);
        SDL_FreeSurface(dst);
        return NULL;
    }
    int *x0_map = sample_x;
    int *x1_map = sample_x + dst_w;
    int *wx_map = sample_x + dst_w * 2;
    for (int x = 0; x < dst_w; x++) {
        long long position =
            ((long long)(2 * x + 1) * sw * 256) / (2 * dst_w) - 128;
        if (position <= 0) {
            x0_map[x] = x1_map[x] = 0;
            wx_map[x] = 0;
        }
        else {
            int x0 = (int)(position / 256);
            if (x0 >= sw - 1) {
                x0_map[x] = x1_map[x] = sw - 1;
                wx_map[x] = 0;
            }
            else {
                x0_map[x] = x0;
                x1_map[x] = x0 + 1;
                wx_map[x] = (int)(position - (long long)x0 * 256);
            }
        }
    }

    for (int y = 0; y < dst_h; y++) {
        long long position =
            ((long long)(2 * y + 1) * sh * 256) / (2 * dst_h) - 128;
        int y0, y1, wy;
        if (position <= 0) {
            y0 = y1 = 0;
            wy = 0;
        }
        else {
            y0 = (int)(position / 256);
            if (y0 >= sh - 1) {
                y0 = y1 = sh - 1;
                wy = 0;
            }
            else {
                y1 = y0 + 1;
                wy = (int)(position - (long long)y0 * 256);
            }
        }
        artworkScaleRow(dp + y * dpitch, sp + y0 * spitch,
                        sp + y1 * spitch, dst_w, x0_map, x1_map, wx_map, wy);
    }
    free(sample_x);

    SDL_FreeSurface(src32);
    return dst;
}

static uint32_t readSurfacePixel(SDL_Surface *surface, int x, int y)
{
    int bpp = surface->format->BytesPerPixel;
    uint8_t *pixel = (uint8_t *)surface->pixels + y * surface->pitch + x * bpp;
    switch (bpp) {
    case 1:
        return *pixel;
    case 2:
        return *(uint16_t *)pixel;
    case 3:
#if SDL_BYTEORDER == SDL_BIG_ENDIAN
        return pixel[0] << 16 | pixel[1] << 8 | pixel[2];
#else
        return pixel[0] | pixel[1] << 8 | pixel[2] << 16;
#endif
    default:
        return *(uint32_t *)pixel;
    }
}

// Theme JSON exposes text colors, not the colored button accent visible in
// the footer. Derive that accent from the theme's A-button artwork so the
// marker is violet on the current theme and follows other themes correctly.
static uint32_t markerAccentHex(void)
{
    static bool ready;
    static uint32_t cached;
    if (ready)
        return cached;
    ready = true;
    cached = accentHex(); // neutral/missing button art: use theme, not violet

    SDL_Surface *button = resource_getSurface(BUTTON_A);
    if (button == NULL)
        return cached;
    bool locked = SDL_MUSTLOCK(button);
    if (locked && SDL_LockSurface(button) != 0)
        return cached;

    unsigned long red_sum = 0, green_sum = 0, blue_sum = 0, count = 0;
    for (int y = 0; y < button->h; y++) {
        for (int x = 0; x < button->w; x++) {
            uint8_t red, green, blue, alpha;
            SDL_GetRGBA(readSurfacePixel(button, x, y), button->format,
                        &red, &green, &blue, &alpha);
            uint8_t maximum = red > green ? red : green;
            if (blue > maximum)
                maximum = blue;
            uint8_t minimum = red < green ? red : green;
            if (blue < minimum)
                minimum = blue;
            // Ignore transparent pixels and the white A glyph/outline.
            if (alpha < 96 || maximum < 48 || maximum - minimum < 36)
                continue;
            red_sum += red;
            green_sum += green;
            blue_sum += blue;
            count++;
        }
    }
    if (locked)
        SDL_UnlockSurface(button);
    if (count > 0) {
        uint32_t red = (uint32_t)(red_sum / count);
        uint32_t green = (uint32_t)(green_sum / count);
        uint32_t blue = (uint32_t)(blue_sum / count);
        cached = (red << 16) | (green << 8) | blue;
    }
    return cached;
}

static void writeSurfacePixel(SDL_Surface *surface, int x, int y,
                              uint32_t value)
{
    int bpp = surface->format->BytesPerPixel;
    uint8_t *pixel = (uint8_t *)surface->pixels + y * surface->pitch + x * bpp;
    switch (bpp) {
    case 1:
        *pixel = (uint8_t)value;
        break;
    case 2:
        *(uint16_t *)pixel = (uint16_t)value;
        break;
    case 3:
#if SDL_BYTEORDER == SDL_BIG_ENDIAN
        pixel[0] = (value >> 16) & 0xFF;
        pixel[1] = (value >> 8) & 0xFF;
        pixel[2] = value & 0xFF;
#else
        pixel[0] = value & 0xFF;
        pixel[1] = (value >> 8) & 0xFF;
        pixel[2] = (value >> 16) & 0xFF;
#endif
        break;
    default:
        *(uint32_t *)pixel = value;
        break;
    }
}

// Alpha-safe bilinear scaler for overlays. scaleSurface's fast conversion is
// ideal for opaque artwork, but SDL 1.2 can turn fully transparent source
// pixels opaque during that preliminary blit on the Miyoo build. Read RGBA
// explicitly here so the reflection can never cover the video image in black.
static SDL_Surface *scaleAlphaSurface(SDL_Surface *src, int dst_w, int dst_h)
{
    if (src == NULL || dst_w < 1 || dst_h < 1)
        return NULL;
    SDL_Surface *dst = SDL_CreateRGBSurface(
        SDL_SWSURFACE, dst_w, dst_h, 32, 0x00FF0000, 0x0000FF00, 0x000000FF,
        0xFF000000);
    if (dst == NULL)
        return NULL;
    if (SDL_MUSTLOCK(src) && SDL_LockSurface(src) != 0) {
        SDL_FreeSurface(dst);
        return NULL;
    }

    uint32_t *out = (uint32_t *)dst->pixels;
    int out_pitch = dst->pitch / 4;
    for (int y = 0; y < dst_h; y++) {
        double fy = ((double)y + 0.5) * src->h / dst_h - 0.5;
        int y0 = (int)fy;
        if (y0 < 0)
            y0 = 0;
        int y1 = y0 + 1 < src->h ? y0 + 1 : src->h - 1;
        double wy = fy - y0;
        if (wy < 0)
            wy = 0;
        for (int x = 0; x < dst_w; x++) {
            double fx = ((double)x + 0.5) * src->w / dst_w - 0.5;
            int x0 = (int)fx;
            if (x0 < 0)
                x0 = 0;
            int x1 = x0 + 1 < src->w ? x0 + 1 : src->w - 1;
            double wx = fx - x0;
            if (wx < 0)
                wx = 0;

            uint8_t r[4], g[4], b[4], a[4];
            SDL_GetRGBA(readSurfacePixel(src, x0, y0), src->format,
                        &r[0], &g[0], &b[0], &a[0]);
            SDL_GetRGBA(readSurfacePixel(src, x1, y0), src->format,
                        &r[1], &g[1], &b[1], &a[1]);
            SDL_GetRGBA(readSurfacePixel(src, x0, y1), src->format,
                        &r[2], &g[2], &b[2], &a[2]);
            SDL_GetRGBA(readSurfacePixel(src, x1, y1), src->format,
                        &r[3], &g[3], &b[3], &a[3]);

            uint8_t *channels[] = {r, g, b, a};
            uint32_t packed[4];
            for (int c = 0; c < 4; c++) {
                double value = channels[c][0] * (1 - wx) * (1 - wy) +
                               channels[c][1] * wx * (1 - wy) +
                               channels[c][2] * (1 - wx) * wy +
                               channels[c][3] * wx * wy;
                packed[c] = (uint32_t)(value + 0.5);
            }
            out[y * out_pitch + x] = (packed[3] << 24) | (packed[0] << 16) |
                                     (packed[1] << 8) | packed[2];
        }
    }
    if (SDL_MUSTLOCK(src))
        SDL_UnlockSurface(src);
    return dst;
}

// ScreenScraper Mix V1 bakes the same glass highlight into every square.
// Our tiny source asset is a greyscale matte on black: after resizing, turn
// its luminance into alpha (black = transparent, grey = reflected light).
// This avoids SDL 1.2 ever interpreting a transparent PNG as an opaque tile.
static SDL_Surface *loadScreenReflection(int size)
{
    if (screen_reflection_checked)
        return screen_reflection;
    screen_reflection_checked = true;

    SDL_Surface *raw = IMG_Load(SCREEN_REFLECTION_PATH);
    if (raw == NULL)
        return NULL;
    SDL_Surface *scaled = scaleAlphaSurface(raw, size, size);
    SDL_FreeSurface(raw);
    if (scaled == NULL)
        return NULL;

    // scaleAlphaSurface produces ARGB8888. This matte was extracted from the
    // pixels common to several ScreenScraper Mix V1 images, so its luminance
    // already is the reference reflection's exact opacity.
    uint32_t *pixels = (uint32_t *)scaled->pixels;
    int pitch = scaled->pitch / 4;
    for (int y = 0; y < scaled->h; y++) {
        for (int x = 0; x < scaled->w; x++) {
            uint32_t pixel = pixels[y * pitch + x];
            uint32_t red = (pixel >> 16) & 0xFF;
            uint32_t green = (pixel >> 8) & 0xFF;
            uint32_t blue = pixel & 0xFF;
            uint32_t alpha =
                (red * 30 + green * 59 + blue * 11 + 50) / 100;
            if (alpha < 2)
                alpha = 0;
            pixels[y * pitch + x] = (alpha << 24) | 0x00FFFFFF;
        }
    }

    // Keep the known ARGB8888 mask. Do not pass it through SDL's alpha
    // conversion/blitter: that path is inconsistent on the Miyoo SDL build.
    // Unlike IMG blits, the manual screen blend below already uses logical
    // screen coordinates, so rotating this mask would put the shine in the
    // opposite corner.
    screen_reflection = scaled;
    return screen_reflection;
}

// Blend the white reflection into the already-rendered screen ourselves.
// This deliberately bypasses SDL_BlitSurface: on-device it can ignore the
// mask's per-pixel alpha and turn the whole square white.
static void blendReflection(SDL_Surface *destination,
                            SDL_Surface *reflection, int dst_x, int dst_y)
{
    if (destination == NULL || reflection == NULL ||
        reflection->format->BytesPerPixel != 4)
        return;
    bool destination_locked = SDL_MUSTLOCK(destination);
    bool reflection_locked = SDL_MUSTLOCK(reflection);
    if (destination_locked && SDL_LockSurface(destination) != 0)
        return;
    if (reflection_locked && SDL_LockSurface(reflection) != 0) {
        if (destination_locked)
            SDL_UnlockSurface(destination);
        return;
    }

    uint32_t *mask = (uint32_t *)reflection->pixels;
    int mask_pitch = reflection->pitch / 4;
    for (int y = 0; y < reflection->h; y++) {
        int destination_y = dst_y + y;
        if (destination_y < 0 || destination_y >= destination->h)
            continue;
        for (int x = 0; x < reflection->w; x++) {
            int destination_x = dst_x + x;
            if (destination_x < 0 || destination_x >= destination->w)
                continue;
            uint32_t alpha = (mask[y * mask_pitch + x] >> 24) & 0xFF;
            if (alpha == 0)
                continue;

            uint8_t red, green, blue;
            SDL_GetRGB(readSurfacePixel(destination, destination_x,
                                        destination_y),
                       destination->format, &red, &green, &blue);
            // The reference samples use a neutral white reflection. The
            // apparent tint in some covers comes from the artwork below it.
            // Screen-blend towards white so the exact matte remains visible
            // without muddying or darkening the artwork.
            red += ((255 - red) * 255 * alpha + 32512) / 65025;
            green += ((255 - green) * 255 * alpha + 32512) / 65025;
            blue += ((255 - blue) * 255 * alpha + 32512) / 65025;
            writeSurfacePixel(destination, destination_x, destination_y,
                              SDL_MapRGB(destination->format, red, green,
                                         blue));
        }
    }

    if (reflection_locked)
        SDL_UnlockSurface(reflection);
    if (destination_locked)
        SDL_UnlockSurface(destination);
}

// Results go through a file: stdout is unreliable on-device (SDL/driver
// messages land there ahead of anything we print).
static void writeResult(const char *l1, const char *l2, const char *l3)
{
    FILE *fp = fopen(RESULT_FILE, "w");
    if (fp == NULL)
        return;
    fprintf(fp, "%s\n", l1);
    if (l2 != NULL)
        fprintf(fp, "%s\n", l2);
    if (l3 != NULL)
        fprintf(fp, "%s\n", l3);
    fclose(fp);
}

static void sigHandler(int sig)
{
    switch (sig) {
    case SIGINT:
    case SIGTERM:
        quit = true;
        break;
    default:
        break;
    }
}

static bool hasMediaExtension(const char *name)
{
    const char *dot = strrchr(name, '.');
    if (dot == NULL)
        return false;
    return strcasecmp(dot, ".mp4") == 0 || strcasecmp(dot, ".mkv") == 0 ||
           strcasecmp(dot, ".avi") == 0 || strcasecmp(dot, ".mov") == 0 ||
           strcasecmp(dot, ".m4v") == 0 || strcasecmp(dot, ".webm") == 0 ||
           strcasecmp(dot, ".mp3") == 0 || strcasecmp(dot, ".m4a") == 0 ||
           strcasecmp(dot, ".aac") == 0 || strcasecmp(dot, ".flac") == 0 ||
           strcasecmp(dot, ".ogg") == 0 || strcasecmp(dot, ".opus") == 0 ||
           strcasecmp(dot, ".wav") == 0 || strcasecmp(dot, ".wma") == 0;
}

static void resetEntries(void)
{
    games_count = 0;
    current = 0;
    // The LRU owns artwork. Detach it while replacing the entry list, keeping
    // already prepared surfaces alive for fast horizontal/vertical swipes.
    artwork = NULL;
    artwork_index = -1;
    title_for_index = -1;
    episode_title_for_index = -1;
}

// Keep filenames untouched while presenting apostrophes consistently in the
// UI. Some Onion theme fonts give the typographic apostrophe a very wide
// advance, so display either form as a compact ASCII apostrophe and discard
// accidental whitespace immediately after it ("l'  oie" -> "l'oie").
static void normalizeDisplayTitle(char *text, size_t text_size)
{
    char normalized[STR_MAX];
    size_t source = 0;
    size_t destination = 0;

    while (text[source] != '\0' && destination + 1 < sizeof(normalized)) {
        bool straight = text[source] == '\'';
        bool curly = (unsigned char)text[source] == 0xe2 &&
                     (unsigned char)text[source + 1] == 0x80 &&
                     (unsigned char)text[source + 2] == 0x99;
        if (straight || curly) {
            normalized[destination++] = '\'';
            source += straight ? 1 : 3;
            while (text[source] == ' ' || text[source] == '\t')
                source++;
            continue;
        }
        normalized[destination++] = text[source++];
    }
    normalized[destination] = '\0';
    snprintf(text, text_size, "%s", normalized);
}

// Onion's Favorites can include Apps as well as games. Apps stay in Onion's
// list, but never belong on Kids Mode's games floor.
static int compareFavoriteGames(const void *a, const void *b)
{
    const VideoEntry *left = (const VideoEntry *)a;
    const VideoEntry *right = (const VideoEntry *)b;
    return strcasecmp(left->item.label, right->item.label);
}

static void loadFavorites(void)
{
    FILE *fp = fopen(FAVORITES_PATH, "r");
    if (fp == NULL)
        return;

    char line[STR_MAX * 6];
    while (games_count < MAX_GAMES && fgets(line, sizeof(line), fp) != NULL) {
        if (strlen(line) < 2)
            continue;
        JsonGameEntry entry = JsonGameEntry_fromJson(line);
        if (entry.launch[0] == '\0' || entry.rompath[0] == '\0')
            continue;
        if (strstr(entry.launch, "/App/") != NULL ||
            strstr(entry.rompath, "/App/") != NULL ||
            access(entry.rompath, F_OK) != 0)
            continue;
        if (entry.label[0] == '\0')
            snprintf(entry.label, sizeof(entry.label), "???");
        normalizeDisplayTitle(entry.label, sizeof(entry.label));
        games[games_count].item = entry;
        games[games_count].is_folder = false;
        games[games_count].hide_label = false;
        games_count++;
    }
    fclose(fp);
    qsort(games, games_count, sizeof(games[0]), compareFavoriteGames);
}

static int compareVideos(const void *a, const void *b)
{
    const VideoEntry *va = (const VideoEntry *)a;
    const VideoEntry *vb = (const VideoEntry *)b;
    if (!current_folder[0] && va->is_folder && vb->is_folder) {
        // Keep the five supplied media categories in a deliberate order.
        // Additional user folders remain alphabetically sorted afterwards.
        static const char *categories[] = {
            "Movies", "Music", "Cartoons", "Series", "Stories"};
        int order_a = 100;
        int order_b = 100;
        for (int i = 0; i < 5; i++) {
            if (strcasecmp(va->item.label, categories[i]) == 0)
                order_a = i;
            if (strcasecmp(vb->item.label, categories[i]) == 0)
                order_b = i;
        }
        if (order_a != order_b)
            return order_a - order_b;
    }
    return strcasecmp(va->item.label, vb->item.label);
}

static const char *visibleFolderName(const char *name)
{
    if (name != NULL && name[0] == '_' && name[1] != '\0')
        return name + 1;
    return name;
}

static void loadRuntimePaths(void)
{
    const char *value = getenv("KIDSMODE_MEDIA_DIR");
    if (value != NULL && value[0] != '\0')
        snprintf(videos_dir, sizeof(videos_dir), "%s", value);
    value = getenv("KIDSMODE_FOLDER_SELECTIONS_DIR");
    if (value != NULL && value[0] != '\0')
        snprintf(folder_selections_dir, sizeof(folder_selections_dir), "%s",
                 value);
    value = getenv("KIDSMODE_ARTWORK_CACHE_DIR");
    if (value != NULL && value[0] != '\0')
        snprintf(video_thumbnail_cache_dir,
                 sizeof(video_thumbnail_cache_dir), "%s", value);
    value = getenv("KIDSMODE_LAST_MEDIA_INDEX");
    if (value != NULL && value[0] != '\0')
        snprintf(last_media_index_path, sizeof(last_media_index_path), "%s",
                 value);
    snprintf(folder_selections_index, sizeof(folder_selections_index),
             "%s/selections.tsv", folder_selections_dir);
}

static const char *folderBrowsePath(void)
{
    return current_folder[0] ? current_folder : videos_dir;
}

static void rememberFolderInMemory(const char *folder, const char *selection,
                                   bool record_change)
{
    if (folder == NULL || selection == NULL || folder[0] == '\0' ||
        selection[0] == '\0')
        return;
    size_t folder_len = strlen(folder);
    if (strncmp(selection, folder, folder_len) != 0 ||
        selection[folder_len] != '/' ||
        strchr(selection + folder_len + 1, '/') != NULL)
        return;
    int slot = -1;
    for (int i = 0; i < folder_memory_count; i++) {
        if (strcmp(folder_memory[i].folder, folder) == 0) {
            slot = i;
            break;
        }
    }
    if (slot < 0) {
        if (folder_memory_count >= MAX_FOLDER_MEMORY)
            return;
        slot = folder_memory_count++;
        snprintf(folder_memory[slot].folder,
                 sizeof(folder_memory[slot].folder), "%s", folder);
    }
    snprintf(folder_memory[slot].selection,
             sizeof(folder_memory[slot].selection), "%s", selection);
    if (record_change) {
        FILE *fp = fopen(FOLDER_HISTORY_FILE, "a");
        if (fp != NULL) {
            fprintf(fp, "%s\t%s\n", folder, selection);
            fclose(fp);
        }
    }
}

static const char *rememberedFolderSelection(const char *folder)
{
    for (int i = 0; i < folder_memory_count; i++)
        if (strcmp(folder_memory[i].folder, folder) == 0)
            return folder_memory[i].selection;
    return NULL;
}

static void loadPersistedFolderSelections(void)
{
    FILE *index = fopen(folder_selections_index, "r");
    if (index != NULL) {
        char line[STR_MAX * 2 + 2];
        while (fgets(line, sizeof(line), index) != NULL) {
            line[strcspn(line, "\r\n")] = '\0';
            char *tab = strchr(line, '\t');
            if (tab == NULL)
                continue;
            *tab = '\0';
            rememberFolderInMemory(line, tab + 1, false);
        }
        fclose(index);
        return;
    }

    // One-time migration from the older one-file-per-folder layout.
    DIR *dir = opendir(folder_selections_dir);
    if (dir == NULL)
        return;
    struct dirent *de;
    while ((de = readdir(dir)) != NULL) {
        if (de->d_name[0] == '.' ||
            strcmp(de->d_name, "selections.tsv") == 0)
            continue;
        char path[STR_MAX];
        snprintf(path, sizeof(path), "%s/%s", folder_selections_dir,
                 de->d_name);
        FILE *fp = fopen(path, "r");
        if (fp == NULL)
            continue;
        char selection[STR_MAX] = "";
        if (fgets(selection, sizeof(selection), fp) != NULL) {
            selection[strcspn(selection, "\r\n")] = '\0';
            char folder[STR_MAX];
            snprintf(folder, sizeof(folder), "%s", selection);
            char *slash = strrchr(folder, '/');
            if (slash != NULL) {
                *slash = '\0';
                rememberFolderInMemory(folder, selection, false);
            }
        }
        fclose(fp);
    }
    closedir(dir);

    char tmp_index[STR_MAX];
    snprintf(tmp_index, sizeof(tmp_index), "%s.tmp", folder_selections_index);
    index = fopen(tmp_index, "w");
    if (index != NULL) {
        for (int i = 0; i < folder_memory_count; i++)
            fprintf(index, "%s\t%s\n", folder_memory[i].folder,
                    folder_memory[i].selection);
        fclose(index);
        remove(folder_selections_index);
        rename(tmp_index, folder_selections_index);
    }
}

static void loadLastMediaSelections(void)
{
    if (last_media_index_path[0] == '\0')
        return;
    FILE *index = fopen(last_media_index_path, "r");
    if (index == NULL)
        return;
    char line[STR_MAX * 2 + 2];
    while (last_media_memory_count < MAX_FOLDER_MEMORY &&
           fgets(line, sizeof(line), index) != NULL) {
        line[strcspn(line, "\r\n")] = '\0';
        char *tab = strchr(line, '\t');
        if (tab == NULL)
            continue;
        *tab = '\0';
        const char *media = tab + 1;
        if (line[0] == '\0' || media[0] == '\0')
            continue;
        LastMediaMemory *entry = &last_media_memory[last_media_memory_count++];
        snprintf(entry->folder, sizeof(entry->folder), "%s", line);
        snprintf(entry->media, sizeof(entry->media), "%s", media);
    }
    fclose(index);
}

static const char *lastMediaForFolder(const char *folder)
{
    for (int i = 0; i < last_media_memory_count; i++)
        if (strcmp(last_media_memory[i].folder, folder) == 0)
            return last_media_memory[i].media;
    return NULL;
}

static bool currentItemWasLastPlayed(void)
{
    if (games_count <= 0 || current < 0 || current >= games_count)
        return false;
    const char *path = games[current].item.rompath;
    if (current_floor == FLOOR_GAMES)
        return last_game_path[0] != '\0' && strcmp(path, last_game_path) == 0;
    if (games[current].is_folder)
        return false;
    const char *last_media = lastMediaForFolder(folderBrowsePath());
    return last_media != NULL && strcmp(path, last_media) == 0;
}

static bool entryType(const char *path, const struct dirent *entry,
                      bool *is_regular, bool *is_directory)
{
    *is_regular = false;
    *is_directory = false;
#ifdef DT_REG
    if (entry->d_type == DT_REG) {
        *is_regular = true;
        return true;
    }
    if (entry->d_type == DT_DIR) {
        *is_directory = true;
        return true;
    }
    if (entry->d_type != DT_UNKNOWN)
        return true;
#endif
    struct stat st;
    if (lstat(path, &st) != 0)
        return false;
    *is_regular = S_ISREG(st.st_mode);
    *is_directory = S_ISDIR(st.st_mode);
    return true;
}

static bool directoryHasVideos(const char *path, int depth)
{
    for (int i = 0; i < video_dir_cache_count; i++)
        if (strcmp(video_dir_cache[i].path, path) == 0)
            return video_dir_cache[i].has_media;
    if (depth > MAX_FOLDER_DEPTH)
        return false;
    DIR *dir = opendir(path);
    if (dir == NULL)
        return false;
    struct dirent *de;
    bool found = false;
    while ((de = readdir(dir)) != NULL) {
        if (strcmp(de->d_name, ".") == 0 || strcmp(de->d_name, "..") == 0)
            continue;
        char child[STR_MAX];
        snprintf(child, sizeof(child), "%s/%s", path, de->d_name);
        bool is_regular, is_directory;
        if (!entryType(child, de, &is_regular, &is_directory))
            continue;
        if (de->d_name[0] == '.')
            continue;
        if (is_regular && hasMediaExtension(de->d_name) &&
            strcasecmp(de->d_name, "FFplay controls.mp4") != 0) {
            found = true;
            break;
        }
        if (is_directory && strcasecmp(de->d_name, "Imgs") != 0 &&
            directoryHasVideos(child, depth + 1)) {
            found = true;
            break;
        }
    }
    closedir(dir);
    if (video_dir_cache_count < MAX_VIDEO_DIR_CACHE) {
        snprintf(video_dir_cache[video_dir_cache_count].path,
                 sizeof(video_dir_cache[video_dir_cache_count].path), "%s",
                 path);
        video_dir_cache[video_dir_cache_count].has_media = found;
        video_dir_cache_count++;
    }
    return found;
}

static int artworkExtensionPriority(const char *name)
{
    const char *dot = strrchr(name, '.');
    if (dot == NULL)
        return -1;
    if (strcasecmp(dot, ".bmp") == 0)
        return 0;
    if (strcasecmp(dot, ".png") == 0)
        return 1;
    if (strcasecmp(dot, ".jpg") == 0)
        return 2;
    if (strcasecmp(dot, ".jpeg") == 0)
        return 3;
    return -1;
}

static ArtworkDirIndex *artworkIndexForFolder(const char *folder)
{
    for (int i = 0; i < artwork_dir_cache_count; i++)
        if (strcmp(artwork_dir_cache[i].folder, folder) == 0)
            return &artwork_dir_cache[i];
    if (artwork_dir_cache_count >= MAX_ARTWORK_DIR_CACHE)
        return NULL;

    ArtworkDirIndex *index = &artwork_dir_cache[artwork_dir_cache_count++];
    memset(index, 0, sizeof(*index));
    snprintf(index->folder, sizeof(index->folder), "%s", folder);

    char imgs_dir[STR_MAX];
    snprintf(imgs_dir, sizeof(imgs_dir), "%s/Imgs", folder);
    DIR *dir = opendir(imgs_dir);
    if (dir == NULL)
        return index; // Cache the missing Imgs directory too.

    struct dirent *de;
    while ((de = readdir(dir)) != NULL) {
        int priority = artworkExtensionPriority(de->d_name);
        if (priority < 0)
            continue;
        char label[STR_MAX];
        snprintf(label, sizeof(label), "%s", de->d_name);
        char *dot = strrchr(label, '.');
        if (dot == NULL)
            continue;
        *dot = '\0';

        int existing = -1;
        for (int i = 0; i < index->count; i++)
            if (strcmp(index->entries[i].label, label) == 0) {
                existing = i;
                break;
            }
        if (existing >= 0 && index->entries[existing].priority <= priority)
            continue;
        if (existing < 0) {
            if (index->count >= index->capacity) {
                int capacity = index->capacity == 0 ? 16 : index->capacity * 2;
                ArtworkIndexEntry *grown = realloc(
                    index->entries, (size_t)capacity * sizeof(*grown));
                if (grown == NULL)
                    break;
                index->entries = grown;
                index->capacity = capacity;
            }
            existing = index->count++;
        }
        snprintf(index->entries[existing].label,
                 sizeof(index->entries[existing].label), "%s", label);
        snprintf(index->entries[existing].path,
                 sizeof(index->entries[existing].path), "%s/%s", imgs_dir,
                 de->d_name);
        index->entries[existing].priority = priority;
    }
    closedir(dir);
    return index;
}

static bool findArtworkInFolder(const char *folder, const char *label,
                                char *out, size_t out_size)
{
    if (folder == NULL || folder[0] == '\0' || label == NULL ||
        label[0] == '\0')
        return false;
    ArtworkDirIndex *index = artworkIndexForFolder(folder);
    if (index == NULL)
        return false;
    for (int i = 0; i < index->count; i++)
        if (strcmp(index->entries[i].label, label) == 0) {
            snprintf(out, out_size, "%s", index->entries[i].path);
            return true;
        }
    return false;
}

static bool rootCategoryVisible(const char *name)
{
    if (strcasecmp(name, "Stories") == 0)
        return show_stories;
    if (strcasecmp(name, "Movies") == 0)
        return show_movies;
    if (strcasecmp(name, "Series") == 0)
        return show_series;
    if (strcasecmp(name, "Music") == 0)
        return show_music;
    if (strcasecmp(name, "Cartoons") == 0)
        return show_cartoons;
    return true;
}

// Detect once per kidui process. Parent changes start a new process with
// fresh visibility flags. Count only entries the normal root browser would
// show; empty/hidden categories, Imgs and the control video do not count.
static void findSingleMediaRoot(void)
{
    if (single_media_root_checked)
        return;
    single_media_root_checked = true;
    DIR *dir = opendir(videos_dir);
    if (dir == NULL)
        return;
    int count = 0;
    char candidate[STR_MAX] = "";
    struct dirent *de;
    while ((de = readdir(dir)) != NULL) {
        if (de->d_name[0] == '.')
            continue;
        char path[STR_MAX];
        int length = snprintf(path, sizeof(path), "%s/%s", videos_dir, de->d_name);
        if (length < 0 || length >= (int)sizeof(path))
            continue;
        bool regular, directory;
        if (!entryType(path, de, &regular, &directory))
            continue;
        bool folder = directory && rootCategoryVisible(de->d_name) &&
                      strcasecmp(de->d_name, "Imgs") != 0 &&
                      directoryHasVideos(path, 1);
        bool media = regular && hasMediaExtension(de->d_name) &&
                     strcasecmp(de->d_name, "FFplay controls.mp4") != 0;
        if (!folder && !media)
            continue;
        count++;
        if (count > 1)
            break;
        snprintf(candidate, sizeof(candidate), "%s", folder ? path : "");
    }
    closedir(dir);
    if (count == 1)
        snprintf(single_media_root, sizeof(single_media_root), "%s", candidate);
}

static bool canLeaveVideoFolder(void)
{
    return current_folder[0] != '\0' &&
           (single_media_root[0] == '\0' ||
            strcmp(current_folder, single_media_root) != 0);
}

static bool findNearestFolderArtwork(const char *folder, char *out,
                                     size_t out_size)
{
    if (folder == NULL || folder[0] == '\0')
        return false;

    char cursor[STR_MAX];
    snprintf(cursor, sizeof(cursor), "%s", folder);
    while (strcmp(cursor, videos_dir) != 0) {
        char *slash = strrchr(cursor, '/');
        if (slash == NULL || slash[1] == '\0')
            break;
        const char *folder_label = visibleFolderName(slash + 1);

        // Accept both supported cover layouts:
        //   Folder/Imgs/Folder.png
        //   Parent/Imgs/Folder.png
        if (findArtworkInFolder(cursor, folder_label, out, out_size))
            return true;
        char parent[STR_MAX];
        size_t parent_len = (size_t)(slash - cursor);
        if (parent_len >= sizeof(parent))
            break;
        memcpy(parent, cursor, parent_len);
        parent[parent_len] = '\0';
        if (findArtworkInFolder(parent, folder_label, out, out_size))
            return true;

        *slash = '\0';
        if (strncmp(cursor, videos_dir, strlen(videos_dir)) != 0)
            break;
    }
    return false;
}

static void findArtwork(const char *browse_dir, const char *item_path,
                        const char *label, bool is_folder, char *out,
                        size_t out_size)
{
    out[0] = '\0';

    // A folder can carry its own cover in Folder/Imgs/Folder.png. This
    // keeps category and series artwork beside the media it describes.
    if (is_folder &&
        findArtworkInFolder(item_path, label, out, out_size))
        return;

    // Item-specific artwork always comes from the Imgs directory beside
    // that item: Films/Imgs/Movie.jpg, Series/Show/Imgs/Episode.png, etc.
    if (findArtworkInFolder(browse_dir, label, out, out_size))
        return;

    // Keep older layouts working while local exact-name artwork takes
    // priority.
    if (strcmp(browse_dir, videos_dir) != 0 &&
        findArtworkInFolder(videos_dir, label, out, out_size))
        return;

    // An item without its own image reuses the nearest available folder
    // cover. Search upwards until the category at the media root, so content
    // can fall back to Films.png, Series.png, Songs.png, etc. Exact artwork
    // above always wins.
    if (findNearestFolderArtwork(browse_dir, out, out_size))
        return;
}

static bool loadCachedVideoList(const char *folder)
{
    for (int i = 0; i < VIDEO_LIST_CACHE_SIZE; i++) {
        if (video_list_cache[i].entries != NULL &&
            strcmp(video_list_cache[i].folder, folder) == 0) {
            games_count = video_list_cache[i].count;
            memcpy(games, video_list_cache[i].entries,
                   (size_t)games_count * sizeof(games[0]));
            video_list_cache[i].age = ++video_list_cache_age;
            return true;
        }
    }
    return false;
}

static void storeVideoList(const char *folder)
{
    if (games_count <= 0)
        return;
    int slot = -1;
    unsigned long oldest = 0;
    for (int i = 0; i < VIDEO_LIST_CACHE_SIZE; i++) {
        if (video_list_cache[i].entries == NULL) {
            slot = i;
            break;
        }
        if (slot < 0 || video_list_cache[i].age < oldest) {
            slot = i;
            oldest = video_list_cache[i].age;
        }
    }
    if (slot < 0)
        return;
    VideoEntry *copy = malloc((size_t)games_count * sizeof(*copy));
    if (copy == NULL)
        return;
    memcpy(copy, games, (size_t)games_count * sizeof(*copy));
    free(video_list_cache[slot].entries);
    snprintf(video_list_cache[slot].folder,
             sizeof(video_list_cache[slot].folder), "%s", folder);
    video_list_cache[slot].entries = copy;
    video_list_cache[slot].count = games_count;
    video_list_cache[slot].age = ++video_list_cache_age;
}

static void loadVideos(void)
{
    findSingleMediaRoot();
    if (current_folder[0] == '\0' && single_media_root[0] != '\0') {
        snprintf(current_folder, sizeof(current_folder), "%s", single_media_root);
        const char *saved = rememberedFolderSelection(current_folder);
        if (saved != NULL && (video_select_path[0] == '\0' ||
                              strcmp(video_select_path, single_media_root) == 0))
            snprintf(video_select_path, sizeof(video_select_path), "%s", saved);
        video_selection = 0;
    }
    const char *browse_dir = current_folder[0] ? current_folder : videos_dir;
    if (loadCachedVideoList(browse_dir))
        return;
    DIR *dir = opendir(browse_dir);
    if (dir == NULL)
        return;
    struct dirent *de;
    while (games_count < MAX_GAMES && (de = readdir(dir)) != NULL) {
        if (strcmp(de->d_name, ".") == 0 || strcmp(de->d_name, "..") == 0)
            continue;
        char fullpath[STR_MAX];
        snprintf(fullpath, sizeof(fullpath), "%s/%s", browse_dir, de->d_name);
        bool is_regular, is_directory;
        if (!entryType(fullpath, de, &is_regular, &is_directory))
            continue;
        if (!current_folder[0] && is_directory &&
            !rootCategoryVisible(de->d_name))
            continue;
        bool captionless_folder =
            is_directory && de->d_name[0] == '_' &&
            de->d_name[1] != '\0';
        if (de->d_name[0] == '.')
            continue;
        bool is_media = is_regular && hasMediaExtension(de->d_name);
        bool is_folder = false;
        if (is_directory && strcasecmp(de->d_name, "Imgs") != 0)
            is_folder = directoryHasVideos(fullpath, 1);
        if (!is_media && !is_folder)
            continue;
        if (is_media && strcasecmp(de->d_name, "FFplay controls.mp4") == 0)
            continue;
        JsonGameEntry entry;
        memset(&entry, 0, sizeof(entry));
        snprintf(entry.rompath, sizeof(entry.rompath), "%s", fullpath);
        snprintf(entry.label, sizeof(entry.label), "%s",
                 captionless_folder ? de->d_name + 1 : de->d_name);
        if (is_media) {
            char *dot = strrchr(entry.label, '.');
            if (dot != NULL)
                *dot = '\0';
        }
        findArtwork(browse_dir, fullpath, entry.label, is_folder,
                    entry.imgpath, sizeof(entry.imgpath));
        normalizeDisplayTitle(entry.label, sizeof(entry.label));
        games[games_count].item = entry;
        games[games_count].is_folder = is_folder;
        games[games_count].hide_label = captionless_folder;
        games_count++;
    }
    closedir(dir);
    qsort(games, games_count, sizeof(games[0]), compareVideos);
    storeVideoList(browse_dir);
}

static void loadCurrentFloor(void)
{
    int wanted = current_floor == FLOOR_GAMES ? game_selection : video_selection;
    const char *wanted_path = current_floor == FLOOR_GAMES
                                  ? game_select_path
                                  : video_select_path;
    resetEntries();
    if (current_floor == FLOOR_GAMES)
        loadFavorites();
    else
        loadVideos();
    if (games_count > 0) {
        if (wanted < 0)
            wanted = 0;
        if (wanted >= games_count)
            wanted = games_count - 1;
        current = wanted;
        if (wanted_path[0] != '\0') {
            for (int i = 0; i < games_count; i++) {
                if (strcmp(games[i].item.rompath, wanted_path) == 0) {
                    current = i;
                    break;
                }
            }
        }
    }
}

static void rememberSelection(void)
{
    if (current_floor == FLOOR_GAMES)
        game_selection = current;
    else
        video_selection = current;
    if (games_count > 0) {
        snprintf(current_floor == FLOOR_GAMES ? game_select_path
                                              : video_select_path,
                 STR_MAX, "%s", games[current].item.rompath);
    }
    selection_state_dirty = true;
    selection_changed_at = SDL_GetTicks();
}

static void writeFloorState(void);
static void writeSelectionState(void);
static void writeFolderState(void);

static void rememberCurrentVideoFolder(void)
{
    if (current_floor != FLOOR_VIDEOS || games_count <= 0)
        return;
    rememberFolderInMemory(folderBrowsePath(), games[current].item.rompath,
                           true);
}

static bool enterCurrentVideoFolder(void)
{
    if (current_floor != FLOOR_VIDEOS || games_count <= 0 ||
        !games[current].is_folder)
        return false;
    char next_folder[STR_MAX];
    snprintf(next_folder, sizeof(next_folder), "%s",
             games[current].item.rompath);
    rememberCurrentVideoFolder();
    snprintf(current_folder, sizeof(current_folder), "%s", next_folder);
    const char *saved = rememberedFolderSelection(current_folder);
    video_selection = 0;
    snprintf(video_select_path, sizeof(video_select_path), "%s",
             saved != NULL ? saved : "");
    loadCurrentFloor();
    rememberSelection();
    writeFloorState();
    writeSelectionState();
    writeFolderState();
    dirty = true;
    return true;
}

static bool leaveCurrentVideoFolder(void)
{
    if (current_floor != FLOOR_VIDEOS || !canLeaveVideoFolder())
        return false;
    rememberCurrentVideoFolder();
    char leaving_folder[STR_MAX];
    snprintf(leaving_folder, sizeof(leaving_folder), "%s", current_folder);
    char *slash = strrchr(current_folder, '/');
    if (slash == NULL)
        current_folder[0] = '\0';
    else {
        *slash = '\0';
        if (strcmp(current_folder, videos_dir) == 0)
            current_folder[0] = '\0';
    }
    video_selection = 0;
    snprintf(video_select_path, sizeof(video_select_path), "%s",
             leaving_folder);
    loadCurrentFloor();
    rememberSelection();
    writeFloorState();
    writeSelectionState();
    writeFolderState();
    dirty = true;
    return true;
}

static void writeFloorState(void)
{
    FILE *fp = fopen(FLOOR_STATE_FILE, "w");
    if (fp != NULL) {
        fprintf(fp, "%s\n", current_floor == FLOOR_VIDEOS ? "videos" : "games");
        fclose(fp);
    }
}

static void writeSelectionState(void)
{
    FILE *fp = fopen(SELECTION_STATE_FILE, "w");
    if (fp != NULL) {
        if (games_count > 0)
            fprintf(fp, "%s\n", games[current].item.rompath);
        else
            fprintf(fp, "\n");
        fclose(fp);
    }

    // The launcher process can visit both floors before it exits. Persist
    // both exact paths, not only the currently visible one, so browsing
    // Videos, returning to Games and launching a game does not lose the
    // last video selection (and vice versa).
    fp = fopen(GAME_SELECTION_STATE_FILE, "w");
    if (fp != NULL) {
        fprintf(fp, "%s\n", game_select_path);
        fclose(fp);
    }
    fp = fopen(VIDEO_SELECTION_STATE_FILE, "w");
    if (fp != NULL) {
        fprintf(fp, "%s\n", video_select_path);
        fclose(fp);
    }
    selection_state_dirty = false;
}

static void writeFolderState(void)
{
    FILE *fp = fopen(FOLDER_STATE_FILE, "w");
    if (fp != NULL) {
        fprintf(fp, "%s\n", current_folder);
        fclose(fp);
    }
}

typedef enum { TEXT_LEFT,
               TEXT_CENTER,
               TEXT_RIGHT } TextAlignMode;

// One character less of the text, then "...": the cut never falls inside a
// UTF-8 character (an accented letter or a kana was cut in half before, and
// shown as a wrong sign). Returns how many bytes of the text are kept.
static size_t ellipsizeStep(char *buf, const char *text, size_t keep)
{
    if (keep > STR_MAX - 4)
        keep = STR_MAX - 4;
    while (keep > 0) {
        keep--;
        if (((unsigned char)text[keep] & 0xC0) != 0x80)
            break;
    }
    memcpy(buf, text, keep);
    memcpy(buf + keep, "...", 4);
    return keep;
}

static void drawTextAlign(const char *text, int x, int center_y,
                          TTF_Font *font, SDL_Color color, int max_width,
                          TextAlignMode align)
{
    if (font == NULL || text == NULL || strlen(text) == 0)
        return;

    char buf[STR_MAX];
    strncpy(buf, text, STR_MAX - 1);
    buf[STR_MAX - 1] = '\0';

    // Truncate with ellipsis until it fits
    if (max_width > 0) {
        int w = 0, h = 0;
        TTF_SizeUTF8(font, buf, &w, &h);
        size_t keep = strlen(buf);
        while (w > max_width && keep > 1) {
            keep = ellipsizeStep(buf, text, keep);
            TTF_SizeUTF8(font, buf, &w, &h);
        }
    }

    SDL_Surface *surface = TTF_RenderUTF8_Blended(font, buf, color);
    if (surface == NULL)
        return;

    SDL_Rect pos = {x, center_y - surface->h / 2};
    if (align == TEXT_CENTER)
        pos.x = x - surface->w / 2;
    else if (align == TEXT_RIGHT)
        pos.x = x - surface->w;
    SDL_BlitSurface(surface, NULL, screen, &pos);
    SDL_FreeSurface(surface);
}

static void drawText(const char *text, int center_x, int center_y,
                     TTF_Font *font, SDL_Color color, int max_width)
{
    drawTextAlign(text, center_x, center_y, font, color, max_width,
                  TEXT_CENTER);
}

static void drawGlowingText(const char *text, int center_x, int center_y,
                            TTF_Font *font, SDL_Color color, int max_width)
{
    SDL_Color glow = {(Uint8)(color.r / 3), (Uint8)(color.g / 3),
                      (Uint8)(color.b / 3)};
    const int offsets[][2] = {{-2, 0}, {2, 0}, {0, -2}, {0, 2},
                              {-1, -1}, {1, -1}, {-1, 1}, {1, 1}};
    for (size_t i = 0; i < sizeof(offsets) / sizeof(offsets[0]); i++)
        drawText(text, center_x + offsets[i][0], center_y + offsets[i][1],
                 font, glow, max_width);
    drawText(text, center_x, center_y, font, color, max_width);
}

// Splits a too-long title into exactly two lines, breaking at whichever
// space lands closest to balancing the two lines' rendered widths (not
// just character count) — used by both the carousel and the "Start over?"
// dialog so long titles wrap the same way in both places. Falls back to a
// plain middle-of-string split if there's no space to break at (a single
// very long word).
static void splitTwoLines(const char *text, TTF_Font *font, char *out1,
                          size_t out1_size, char *out2, size_t out2_size)
{
    size_t len = strlen(text);
    size_t best_split = 0;
    int best_diff = -1;
    bool found = false;

    for (size_t i = 0; i < len; i++) {
        if (text[i] != ' ')
            continue;

        char part1[STR_MAX], part2[STR_MAX];
        size_t l1 = i < sizeof(part1) - 1 ? i : sizeof(part1) - 1;
        memcpy(part1, text, l1);
        part1[l1] = '\0';
        snprintf(part2, sizeof(part2), "%s", text + i + 1);

        int w1 = 0, h1 = 0, w2 = 0, h2 = 0;
        TTF_SizeUTF8(font, part1, &w1, &h1);
        TTF_SizeUTF8(font, part2, &w2, &h2);
        int diff = w1 > w2 ? w1 - w2 : w2 - w1;

        if (!found || diff < best_diff) {
            found = true;
            best_diff = diff;
            best_split = i;
        }
    }

    if (found) {
        size_t l1 = best_split < out1_size - 1 ? best_split : out1_size - 1;
        memcpy(out1, text, l1);
        out1[l1] = '\0';
        snprintf(out2, out2_size, "%s", text + best_split + 1);
    }
    else {
        // No space anywhere (one long word) — split at the middle char
        size_t mid = len / 2;
        while (mid > 0 && ((unsigned char)text[mid] & 0xC0) == 0x80)
            mid--; // not inside a UTF-8 character
        size_t l1 = mid < out1_size - 1 ? mid : out1_size - 1;
        memcpy(out1, text, l1);
        out1[l1] = '\0';
        snprintf(out2, out2_size, "%s", text + mid);
    }
}

static void copyTrimmedRange(const char *start, size_t length, char *out,
                             size_t out_size)
{
    while (length > 0 && *start == ' ') {
        start++;
        length--;
    }
    while (length > 0 && start[length - 1] == ' ')
        length--;
    if (length >= out_size)
        length = out_size - 1;
    memcpy(out, start, length);
    out[length] = '\0';
}

static int textWidth(TTF_Font *font, const char *text)
{
    int width = 0, height = 0;
    if (font != NULL && text != NULL)
        TTF_SizeUTF8(font, text, &width, &height);
    return width;
}

// Lay an episode title out on one to six balanced lines. Dynamic programming
// finds the fewest lines that fit and then the least ragged arrangement for
// that line count. The caller only tries a smaller font when six lines are
// not enough (or their combined height cannot fit inside the card).
static int layoutEpisodeTitle(const char *text, TTF_Font *font, int max_width,
                              char lines[EPISODE_MAX_LINES][STR_MAX])
{
    const char *word_starts[EPISODE_MAX_WORDS];
    size_t word_lengths[EPISODE_MAX_WORDS];
    int word_widths[EPISODE_MAX_WORDS];
    int word_count = 0;
    const char *cursor = text;

    for (int i = 0; i < EPISODE_MAX_LINES; i++)
        lines[i][0] = '\0';

    while (*cursor != '\0' && word_count < EPISODE_MAX_WORDS) {
        while (*cursor == ' ')
            cursor++;
        if (*cursor == '\0')
            break;
        const char *start = cursor;
        while (*cursor != '\0' && *cursor != ' ')
            cursor++;
        word_starts[word_count] = start;
        word_lengths[word_count] = (size_t)(cursor - start);
        word_count++;
    }
    if (word_count == 0) {
        snprintf(lines[0], STR_MAX, "%s", text);
        return 1;
    }

    // A title can never reach this in normal use, but preserve all remaining
    // text if a deliberately extreme filename contains more than 128 words.
    if (*cursor != '\0')
        word_lengths[word_count - 1] = strlen(word_starts[word_count - 1]);

    int prefix_widths[EPISODE_MAX_WORDS + 1] = {0};
    for (int i = 0; i < word_count; i++) {
        char word[STR_MAX];
        copyTrimmedRange(word_starts[i], word_lengths[i], word, sizeof(word));
        word_widths[i] = textWidth(font, word);
        prefix_widths[i + 1] = prefix_widths[i] + word_widths[i];
    }
    int space_width = textWidth(font, " ");

    const long long infinity = LLONG_MAX / 4;
    long long costs[EPISODE_MAX_LINES + 1][EPISODE_MAX_WORDS + 1];
    int previous[EPISODE_MAX_LINES + 1][EPISODE_MAX_WORDS + 1];
    for (int line = 0; line <= EPISODE_MAX_LINES; line++) {
        for (int end = 0; end <= word_count; end++) {
            costs[line][end] = infinity;
            previous[line][end] = -1;
        }
    }
    costs[0][0] = 0;

    int selected_lines = 0;
    for (int line = 1; line <= EPISODE_MAX_LINES; line++) {
        for (int end = line; end <= word_count; end++) {
            for (int start = line - 1; start < end; start++) {
                if (costs[line - 1][start] == infinity)
                    continue;
                int width = prefix_widths[end] - prefix_widths[start] +
                            (end - start - 1) * space_width;
                if (width > max_width)
                    continue;
                long long slack = max_width - width;
                long long cost = costs[line - 1][start] + slack * slack;
                if (cost < costs[line][end]) {
                    costs[line][end] = cost;
                    previous[line][end] = start;
                }
            }
        }
        if (costs[line][word_count] != infinity) {
            selected_lines = line;
            break;
        }
    }
    if (selected_lines == 0) {
        // A single long token (for example an underscore-separated episode
        // name) cannot be wrapped at spaces. Fall back to UTF-8-safe character
        // wrapping, still using all six lines before asking for a smaller
        // font. This also ensures such a title never disappears completely.
        const char *line_start = text;
        int line_count = 0;
        while (*line_start != '\0') {
            while (*line_start == ' ')
                line_start++;
            if (*line_start == '\0')
                break;
            if (line_count >= EPISODE_MAX_LINES)
                return 0;

            const char *scan = line_start;
            const char *best_end = NULL;
            const char *last_space = NULL;
            while (*scan != '\0') {
                const char *next = scan + 1;
                while ((*next & 0xC0) == 0x80)
                    next++;
                char candidate[STR_MAX];
                copyTrimmedRange(line_start, (size_t)(next - line_start),
                                 candidate, sizeof(candidate));
                if (textWidth(font, candidate) > max_width)
                    break;
                best_end = next;
                if (*scan == ' ')
                    last_space = scan;
                scan = next;
            }
            if (best_end == NULL)
                return 0;

            const char *line_end = best_end;
            if (*best_end != '\0' && last_space != NULL &&
                last_space > line_start)
                line_end = last_space;
            copyTrimmedRange(line_start, (size_t)(line_end - line_start),
                             lines[line_count], STR_MAX);
            line_count++;
            line_start = line_end;
        }
        return line_count;
    }

    int boundaries[EPISODE_MAX_LINES + 1];
    boundaries[selected_lines] = word_count;
    for (int line = selected_lines; line > 0; line--)
        boundaries[line - 1] = previous[line][boundaries[line]];

    for (int line = 0; line < selected_lines; line++) {
        int first_word = boundaries[line];
        int last_word = boundaries[line + 1] - 1;
        const char *start = word_starts[first_word];
        const char *end = word_starts[last_word] + word_lengths[last_word];
        copyTrimmedRange(start, (size_t)(end - start), lines[line], STR_MAX);
    }
    return selected_lines;
}

static void drawOutlinedText(const char *text, int center_x, int center_y,
                             TTF_Font *font, SDL_Color color)
{
    SDL_Color outline_color = {0, 0, 0};
    int outline = (int)(1.0 * g_scale + 0.5);
    if (outline < 1)
        outline = 1;
    const int directions[][2] = {{-1, 0}, {1, 0},  {0, -1}, {0, 1},
                                  {-1, -1}, {1, -1}, {-1, 1}, {1, 1}};
    for (size_t i = 0; i < sizeof(directions) / sizeof(directions[0]); i++)
        drawText(text, center_x + directions[i][0] * outline,
                 center_y + directions[i][1] * outline, font, outline_color,
                 0);
    drawText(text, center_x, center_y, font, color, 0);
}

static void drawAdaptiveCardTitle(const char *text, int center_x,
                                  int art_center_y, int tile_size,
                                  SDL_Color color, bool glow)
{
    int max_width = tile_size - (int)(28.0 * g_scale);
    int max_height = tile_size - (int)(24.0 * g_scale);
    if (episode_title_for_index != current) {
        episode_title_for_index = current;
        episode_title_font = NULL;
        episode_title_line_count = 1;
        for (int size = GAME_LABEL_FONT_SIZE; size >= EPISODE_MIN_FONT_SIZE;
             size -= 2) {
            TTF_Font *candidate = getEpisodeFont(size);
            if (candidate == NULL)
                continue;
            episode_title_font = candidate;
            episode_title_line_count = layoutEpisodeTitle(
                text, candidate, max_width, episode_title_lines);
            if (episode_title_line_count == 0)
                continue;
            int widest = 0;
            for (int i = 0; i < episode_title_line_count; i++) {
                int width = textWidth(candidate, episode_title_lines[i]);
                if (width > widest)
                    widest = width;
            }
            if (widest <= max_width &&
                episode_title_line_count * TTF_FontLineSkip(candidate) <=
                    max_height)
                break;
        }
    }
    if (episode_title_font == NULL)
        return;

    int line_height = TTF_FontLineSkip(episode_title_font);
    int block_center_y = art_center_y;
    int first_y = block_center_y -
                  (episode_title_line_count - 1) * line_height / 2;
    for (int i = 0; i < episode_title_line_count; i++) {
        if (glow)
            drawGlowingText(episode_title_lines[i], center_x,
                            first_y + i * line_height, episode_title_font,
                            color, max_width);
        else
            drawOutlinedText(episode_title_lines[i], center_x,
                             first_y + i * line_height, episode_title_font,
                             color);
    }
}

static SDL_Surface *createCrtSurface(int width, int height)
{
    SDL_Surface *surface = SDL_CreateRGBSurface(
        SDL_SWSURFACE, width, height, 32, 0x000000ff, 0x0000ff00,
        0x00ff0000, 0xff000000);
    if (surface == NULL)
        return NULL;
    SDL_FillRect(surface, NULL, SDL_MapRGBA(surface->format, 3, 2, 8, 255));
    return surface;
}

static SDL_Surface *cachedArtwork(const char *path)
{
    for (int i = 0; i < VIDEO_ARTWORK_CACHE_SIZE; i++) {
        if (video_artwork_cache[i].surface != NULL &&
            video_artwork_cache[i].floor == (int)current_floor &&
            strcmp(video_artwork_cache[i].path, path) == 0) {
            video_artwork_cache[i].age = ++video_artwork_cache_age;
            return video_artwork_cache[i].surface;
        }
    }
    return NULL;
}

static SDL_Surface *storeArtwork(const char *path, SDL_Surface *surface)
{
    int slot = -1;
    unsigned long oldest = 0;
    for (int i = 0; i < VIDEO_ARTWORK_CACHE_SIZE; i++) {
        if (video_artwork_cache[i].surface == NULL) {
            slot = i;
            break;
        }
        if (slot < 0 || video_artwork_cache[i].age < oldest) {
            slot = i;
            oldest = video_artwork_cache[i].age;
        }
    }
    if (slot < 0)
        return surface;
    if (video_artwork_cache[slot].surface != NULL)
        SDL_FreeSurface(video_artwork_cache[slot].surface);
    snprintf(video_artwork_cache[slot].path,
             sizeof(video_artwork_cache[slot].path), "%s", path);
    video_artwork_cache[slot].surface = surface;
    video_artwork_cache[slot].floor = (int)current_floor;
    video_artwork_cache[slot].age = ++video_artwork_cache_age;
    return surface;
}

static unsigned long artworkPathHash(const char *path)
{
    unsigned long hash = 2166136261u;
    for (const unsigned char *p = (const unsigned char *)path; *p; p++) {
        hash ^= *p;
        hash *= 16777619u;
        hash &= 0xffffffffu;
    }
    return hash;
}

static void ensureVideoThumbnailCacheDir(void)
{
    if (thumbnail_cache_dir_ready)
        return;
    mkdir("/mnt/SDCARD/Saves/KidsMode", 0777);
    mkdir(video_thumbnail_cache_dir, 0777);
    thumbnail_cache_dir_ready = true;
}

static bool videoThumbnailCachePaths(const char *source, int width, int height,
                                     char *bitmap, size_t bitmap_size,
                                     char *metadata, size_t metadata_size)
{
    int written = snprintf(bitmap, bitmap_size, "%s/cover-%08lx-%dx%d.bmp",
                           video_thumbnail_cache_dir,
                           artworkPathHash(source), width, height);
    if (written < 0 || written >= (int)bitmap_size)
        return false;
    written = snprintf(metadata, metadata_size, "%s.meta", bitmap);
    return written >= 0 && written < (int)metadata_size;
}

static bool videoThumbnailIsCurrent(const char *source, const char *bitmap,
                                    const char *metadata)
{
    if (access(bitmap, R_OK) != 0)
        return false;
    struct stat source_state;
    if (stat(source, &source_state) != 0)
        return false;
    FILE *fp = fopen(metadata, "r");
    if (fp == NULL)
        return false;
    int render_version = 0;
    long long source_size = -1;
    long long source_mtime = -1;
    int fields = fscanf(fp, "%d %lld %lld", &render_version, &source_size,
                        &source_mtime);
    fclose(fp);
    return fields == 3 &&
           render_version == VIDEO_THUMBNAIL_RENDER_VERSION &&
           source_size == (long long)source_state.st_size &&
           source_mtime == (long long)source_state.st_mtime;
}

static void saveVideoThumbnail(SDL_Surface *surface, const char *path,
                               const char *metadata, const char *source)
{
    if (surface == NULL || path == NULL || path[0] == '\0' ||
        metadata == NULL || metadata[0] == '\0')
        return;
    ensureVideoThumbnailCacheDir();
    char temporary[STR_MAX];
    if (snprintf(temporary, sizeof(temporary), "%s.tmp", path) >=
        (int)sizeof(temporary))
        return;
    remove(temporary);
    if (SDL_SaveBMP(surface, temporary) == 0) {
        remove(path);
        if (rename(temporary, path) != 0) {
            remove(temporary);
            return;
        }
        struct stat source_state;
        if (stat(source, &source_state) != 0)
            return;
        char metadata_temporary[STR_MAX];
        if (snprintf(metadata_temporary, sizeof(metadata_temporary),
                     "%s.tmp", metadata) >= (int)sizeof(metadata_temporary))
            return;
        FILE *fp = fopen(metadata_temporary, "w");
        if (fp != NULL) {
            fprintf(fp, "%d %lld %lld\n", VIDEO_THUMBNAIL_RENDER_VERSION,
                    (long long)source_state.st_size,
                    (long long)source_state.st_mtime);
            fclose(fp);
            remove(metadata);
            if (rename(metadata_temporary, metadata) != 0)
                remove(metadata_temporary);
        }
    }
}

// KidsPlay already contains FFmpeg's demuxers, so use its lightweight
// duration-only mode rather than starting a second FFprobe build. Durations
// are cached beside the artwork cache and discovered in the background: a
// long movie never makes left/right navigation wait.
static bool videoDurationCachePath(const char *source, char *cache,
                                   size_t cache_size)
{
    struct stat state;
    if (source == NULL || stat(source, &state) != 0)
        return false;
    ensureVideoThumbnailCacheDir();
    int written = snprintf(cache, cache_size,
                           "%s/duration-%08lx-%lld-%lld.txt",
                           video_thumbnail_cache_dir, artworkPathHash(source),
                           (long long)state.st_size,
                           (long long)state.st_mtime);
    return written >= 0 && written < (int)cache_size;
}

// The cached duration: seconds, DURATION_FAILED, or DURATION_NONE (no file)
static int readCachedVideoDuration(const char *cache)
{
    char text[32] = "";
    FILE *fp = fopen(cache, "r");
    if (fp == NULL)
        return DURATION_NONE;
    if (fgets(text, sizeof(text), fp) == NULL)
        text[0] = '\0';
    fclose(fp);
    return duration_parse(text);
}

// Started only by serviceVideoDurationProbe: one at a time. KidsPlay prints
// into "<cache>.part"; the cache itself is written once it has ended.
static void startVideoDurationProbe(const char *source, const char *cache)
{
    char part[STR_MAX + 8];
    snprintf(part, sizeof(part), "%s.part", cache);
    pid_t pid = fork();
    if (pid < 0)
        return;
    if (pid == 0) {
        int output = open(part, O_WRONLY | O_CREAT | O_TRUNC, 0666);
        int nullout = open("/dev/null", O_WRONLY);
        if (output < 0)
            _exit(127);
        dup2(output, STDOUT_FILENO);
        if (nullout >= 0)
            dup2(nullout, STDERR_FILENO);
        close(output);
        if (nullout >= 0)
            close(nullout);
        setenv("LD_LIBRARY_PATH", KIDSPLAY_LIB_DIR ":/config/lib:/customer/lib",
               1);
        execl(KIDSPLAY_PATH, "kidsplay", "-kidsplay-duration", source,
              (char *)NULL);
        _exit(127);
    }
    duration_probe_pid = pid;
    snprintf(duration_probe_cache, sizeof(duration_probe_cache), "%s", cache);
}

// From the main loop: the probe that has ended written to its cache (its
// seconds, or "x"), and the waiting video's probe started once none runs.
// True when a duration was written (the card can show it).
static bool serviceVideoDurationProbe(uint32_t now)
{
    bool written = false;
    // SIGCHLD is ignored: an ended child is gone at once
    if (duration_probe_pid > 0 && kill(duration_probe_pid, 0) != 0) {
        char part[STR_MAX + 8], printed[32] = "", text[16];
        snprintf(part, sizeof(part), "%s.part", duration_probe_cache);
        FILE *fp = fopen(part, "r");
        if (fp != NULL) {
            if (fgets(printed, sizeof(printed), fp) == NULL)
                printed[0] = '\0';
            fclose(fp);
        }
        duration_finish(printed, text, sizeof(text));
        fp = fopen(duration_probe_cache, "w");
        if (fp != NULL) {
            fputs(text, fp);
            fclose(fp);
        }
        unlink(part);
        duration_probe_pid = 0;
        duration_probe_cache[0] = '\0';
        written = true;
    }
    if (duration_should_start(duration_probe_pid > 0, duration_wanted_source[0] != '\0',
                              duration_wanted_since, now)) {
        startVideoDurationProbe(duration_wanted_source, duration_wanted_cache);
        duration_wanted_source[0] = '\0';
        duration_wanted_cache[0] = '\0';
    }
    return written;
}

static int videoDurationSeconds(const char *source)
{
    if (duration_known_source[0] != '\0' && strcmp(duration_known_source, source) == 0)
        return duration_known_seconds >= 0 ? duration_known_seconds : -1;
    char cache[STR_MAX];
    if (!videoDurationCachePath(source, cache, sizeof(cache)))
        return -1;
    int seconds = readCachedVideoDuration(cache);
    if (seconds != DURATION_NONE) {
        snprintf(duration_known_source, sizeof(duration_known_source), "%s", source);
        duration_known_seconds = seconds;
        return seconds >= 0 ? seconds : -1;
    }
    // Not probed yet: this video waits for its probe (a new selection
    // starts the wait again; the one running is left to finish)
    if (strcmp(duration_wanted_cache, cache) != 0 &&
        strcmp(duration_probe_cache, cache) != 0) {
        snprintf(duration_wanted_source, sizeof(duration_wanted_source), "%s", source);
        snprintf(duration_wanted_cache, sizeof(duration_wanted_cache), "%s", cache);
        duration_wanted_since = SDL_GetTicks();
    }
    return -1;
}

static void drawOutlinedTextRight(const char *text, int right_x, int center_y,
                                  TTF_Font *font, SDL_Color color)
{
    SDL_Color outline_color = {0, 0, 0, 255};
    int outline = (int)(1.0 * g_scale + 0.5);
    if (outline < 1)
        outline = 1;
    const int directions[][2] = {{-1, 0}, {1, 0},  {0, -1}, {0, 1},
                                  {-1, -1}, {1, -1}, {-1, 1}, {1, 1}};
    for (size_t i = 0; i < sizeof(directions) / sizeof(directions[0]); i++)
        drawTextAlign(text, right_x + directions[i][0] * outline,
                      center_y + directions[i][1] * outline, font,
                      outline_color, 0, TEXT_RIGHT);
    drawTextAlign(text, right_x, center_y, font, color, 0, TEXT_RIGHT);
}

static void drawVideoDurationOnCard(const char *source, int right_x,
                                    int bottom_y)
{
    int seconds = videoDurationSeconds(source);
    if (seconds < 0)
        return;
    char duration[24];
    if (seconds >= 3600)
        snprintf(duration, sizeof(duration), "%d:%02d:%02d", seconds / 3600,
                 (seconds / 60) % 60, seconds % 60);
    else
        snprintf(duration, sizeof(duration), "%d:%02d", seconds / 60,
                 seconds % 60);
    drawOutlinedTextRight(duration, right_x, bottom_y,
                          resource_getReadableHintFont(), COLOR_WHITE);
}

// The picture of games[index], from the artwork cache or prepared (and
// cached): the selected one (loadArtwork) or one next to it, while idle.
// A cover too large to open whole (artwork_size.h) is read a row at a time
// and made smaller on the way (artwork_large.h). One that cannot be (damaged,
// interlaced, over ARTWORK_LARGE_SIDE) is not loaded: the card's own picture
// is drawn instead.
static SDL_Surface *loadLargeArtwork(const char *path)
{
    SDL_Surface *surface = NULL;
    FILE *fp = fopen(path, "rb");
    if (fp == NULL)
        return NULL;
    ArtworkLarge large;
    if (artworkLarge_open(&large, fp))
        surface = SDL_CreateRGBSurface(
            SDL_SWSURFACE, (int)large.out_w, (int)large.out_h, 32, 0x000000ff,
            0x0000ff00, 0x00ff0000, 0xff000000);
    if (surface != NULL &&
        !artworkLarge_read(&large, surface->pixels, surface->pitch)) {
        SDL_FreeSurface(surface);
        surface = NULL;
    }
    fclose(fp);
    return surface;
}

static SDL_Surface *loadArtworkImage(const char *path)
{
    unsigned char head[ARTWORK_HEAD_BYTES];
    size_t n = 0;
    FILE *fp = fopen(path, "rb");
    if (fp != NULL) {
        n = fread(head, 1, sizeof(head), fp);
        fclose(fp);
    }
    unsigned w, h;
    if (!artwork_size_ok(head, n, &w, &h)) {
        SDL_Surface *large = loadLargeArtwork(path);
        if (large == NULL)
            fprintf(stderr, "Large cover (%ux%u) not shown: %s\n", w, h, path);
        return large;
    }
    return IMG_Load(path);
}

static SDL_Surface *prepareArtwork(int index)
{
    SDL_Surface *prepared = NULL;
    const char *imgpath = games[index].item.imgpath;
    // The same small LRU now serves both floors. Games previously kept only
    // the latest prepared image, so moving back one item decoded, scaled and
    // rotated it all over again. Twelve display-sized surfaces stay well
    // within the Mini's memory budget and remove that repeated CPU burst.
    if (imgpath[0] != '\0') {
        prepared = cachedArtwork(imgpath);
        if (prepared != NULL)
            return prepared;
    }
    if (imgpath[0] == '\0')
        return prepared;
    int target_h = (int)(g_display.height * 0.58);
    int target_w = target_h;
    char thumbnail_path[STR_MAX] = "";
    char thumbnail_metadata[STR_MAX] = "";
    if (current_floor == FLOOR_VIDEOS)
        ensureVideoThumbnailCacheDir();
    bool thumbnail_ready = current_floor == FLOOR_VIDEOS &&
        videoThumbnailCachePaths(imgpath, target_w, target_h, thumbnail_path,
                                 sizeof(thumbnail_path), thumbnail_metadata,
                                 sizeof(thumbnail_metadata)) &&
        videoThumbnailIsCurrent(imgpath, thumbnail_path, thumbnail_metadata);
    SDL_Surface *raw = loadArtworkImage(thumbnail_ready ? thumbnail_path : imgpath);
    if (raw == NULL && thumbnail_ready) {
        // A partially written/corrupt cache must never hide the real poster.
        remove(thumbnail_path);
        remove(thumbnail_metadata);
        thumbnail_ready = false;
        raw = loadArtworkImage(imgpath);
    }
    if (raw == NULL)
        return prepared;

    // Keep the original Kids Mode artwork behaviour on the GAMES floor:
    // preserve each image's aspect ratio and fit it inside the historical
    // art box.
    if (current_floor == FLOOR_GAMES) {
        double max_w = g_display.width * 0.62;
        double max_h = g_display.height * 0.58;
        double scale_w = max_w / raw->w;
        double scale_h = max_h / raw->h;
        double scale = scale_w < scale_h ? scale_w : scale_h;
        SDL_Surface *scaled = scaleSurface(
            raw, (int)(raw->w * scale + 0.5),
            (int)(raw->h * scale + 0.5));
        if (scaled != NULL) {
            SDL_FreeSurface(raw);
            raw = scaled;
        }
#ifdef PLATFORM_MIYOOMINI
        rotate180InPlace(raw);
#endif
        prepared = SDL_DisplayFormatAlpha(raw);
        if (prepared == NULL)
            prepared = raw;
        else
            SDL_FreeSurface(raw);
        storeArtwork(imgpath, prepared);
        return prepared;
    }

    if (thumbnail_ready && raw->w == target_w && raw->h == target_h) {
        prepared = SDL_DisplayFormatAlpha(raw);
        if (prepared == NULL)
            prepared = raw;
        else
            SDL_FreeSurface(raw);
#ifdef PLATFORM_MIYOOMINI
        /* Cached covers are stored in normal file orientation.  Apply the
         * Miyoo display correction only to the in-memory copy, exactly once.
         * SDL_SaveBMP writes a 24-bit bitmap; convert it to the 32-bit display
         * format first because rotate180InPlace deliberately ignores other
         * pixel layouts. */
        rotate180InPlace(prepared);
#endif
        storeArtwork(imgpath, prepared);
        return prepared;
    }

    // ScreenScraper Mix V1 artwork is square once fitted to the historical
    // Kids Mode art height. Give videos that same square footprint. Fit the
    // complete image without cropping or stretching, filling the unused area
    // with black (normally pillar-boxing around a portrait poster).
    double scale_w = (double)target_w / raw->w;
    double scale_h = (double)target_h / raw->h;
    double scale = scale_w < scale_h ? scale_w : scale_h;
    int scaled_w = (int)(raw->w * scale + 0.5);
    int scaled_h = (int)(raw->h * scale + 0.5);
    if (scaled_w < 1)
        scaled_w = 1;
    if (scaled_h < 1)
        scaled_h = 1;
    SDL_Surface *scaled = scaleSurface(raw, scaled_w, scaled_h);
    SDL_FreeSurface(raw);
    if (scaled == NULL)
        return prepared;

    SDL_Surface *framed = SDL_CreateRGBSurface(
        SDL_SWSURFACE, target_w, target_h, 32, 0x000000ff, 0x0000ff00,
        0x00ff0000, 0xff000000);
    if (framed == NULL) {
        SDL_FreeSurface(scaled);
        return prepared;
    }
    SDL_FillRect(framed, NULL, SDL_MapRGBA(framed->format, 0, 0, 0, 255));
    SDL_Rect image_pos = {(target_w - scaled->w) / 2,
                          (target_h - scaled->h) / 2, 0, 0};
    SDL_BlitSurface(scaled, NULL, framed, &image_pos);
    SDL_FreeSurface(scaled);
    // Bake the CRT reflection into the prepared tile once. Previously the
    // launcher blended roughly 77k pixels again on every carousel redraw.
    // Blend before the Miyoo image correction so artwork and reflection are
    // rotated together; blending afterwards displayed only the reflection
    // upside down on the physical panel.
    SDL_Surface *reflection = loadScreenReflection(target_w);
    if (reflection != NULL)
        blendReflection(framed, reflection, 0, 0);
    /* Keep the persistent bitmap canonical.  Older caches baked the Miyoo
     * correction into the file itself, so freshly generated and reloaded
     * artwork could take different paths and occasionally appear inverted. */
    if (thumbnail_path[0] != '\0')
        saveVideoThumbnail(framed, thumbnail_path, thumbnail_metadata,
                           imgpath);
#ifdef PLATFORM_MIYOOMINI
    rotate180InPlace(framed);
#endif
    prepared = SDL_DisplayFormatAlpha(framed);
    if (prepared == NULL)
        prepared = framed;
    else
        SDL_FreeSurface(framed);
    storeArtwork(imgpath, prepared);
    return prepared;
}

static void loadArtwork(void)
{
    artwork_deferred = false;
    if (artwork_index == current && artwork != NULL)
        return;
    if (artwork_scroll_fast && games_count > 0) {
        // Holding LEFT/RIGHT: only a picture already prepared; the others
        // once the steps stop (the main loop draws again then)
        const char *imgpath = games[current].item.imgpath;
        artwork = imgpath[0] != '\0' ? cachedArtwork(imgpath) : NULL;
        if (artwork != NULL) {
            artwork_index = current;
            artwork_prefetch_tried = 0;
            return;
        }
        artwork_index = -1;
        artwork_deferred = imgpath[0] != '\0';
        return;
    }
    artwork_index = current;
    artwork = NULL;
    artwork_prefetch_tried = 0;
    if (games_count == 0)
        return;
    artwork = prepareArtwork(current);
}

// One picture next to the selected one, prepared while nothing is pressed
// (one per loop pass), so the next LEFT/RIGHT finds it in the cache.
static void prefetchArtwork(uint32_t now)
{
    if (artwork_index != current || games_count < 2)
        return;
    unsigned bit = 0;
    int next = artwork_prefetch_pick(current, games_count,
                                     artwork_prefetch_direction,
                                     now - carousel_last_activity,
                                     artwork_prefetch_tried, &bit);
    if (next < 0)
        return;
    artwork_prefetch_tried |= bit;
    // The selected picture the most recent in the cache: never the one
    // a new picture takes the place of while it is on screen
    if (games[current].item.imgpath[0] != '\0')
        cachedArtwork(games[current].item.imgpath);
    prepareArtwork(next);
}

static SDL_Surface *loadCrtFallback(int width, int height)
{
    if (crt_fallback != NULL)
        return crt_fallback;
    SDL_Surface *surface = createCrtSurface(width, height);
    if (surface == NULL)
        return NULL;
#ifdef PLATFORM_MIYOOMINI
    rotate180InPlace(surface);
#endif
    crt_fallback = SDL_DisplayFormatAlpha(surface);
    if (crt_fallback == NULL)
        crt_fallback = surface;
    else
        SDL_FreeSurface(surface);
    return crt_fallback;
}

static void fillRect(int x, int y, int w, int h, uint32_t color)
{
    SDL_Rect rect = {x, y, w, h};
    SDL_FillRect(screen, &rect,
                 SDL_MapRGB(screen->format, (color >> 16) & 0xFF,
                            (color >> 8) & 0xFF, color & 0xFF));
}

// The carousel's cards (a game's picture, the "?" tile, the black card)
// with rounded corners, as the new look's windows
#define KIDS_CARD_RADIUS ((int)(ROUND_PANEL_RADIUS * g_scale))

static void fillRoundRect(int x, int y, int w, int h, uint32_t color)
{
    ui_fillRoundRect(screen, (SDL_Rect){x, y, w, h}, KIDS_CARD_RADIUS,
                     SDL_MapRGB(screen->format, (color >> 16) & 0xFF, (color >> 8) & 0xFF,
                                color & 0xFF));
}

static void drawLastPlayedMarker(int x, int y, int w, int h)
{
    if (w <= 0 || h <= 0)
        return;
    int border = (int)(1.0 * g_scale);
    if (border < 1)
        border = 1;
    uint32_t color = markerAccentHex();
    // round as the card it frames
    ui_strokeRoundRect(screen, (SDL_Rect){x, y, w, h}, KIDS_CARD_RADIUS, border,
                       SDL_MapRGB(screen->format, (color >> 16) & 0xFF, (color >> 8) & 0xFF,
                                  color & 0xFF));
}

// Active theme background, like every native Onion screen (guarded: a
// broken theme must not crash the kid launcher)
// The background as renderBase draws it, made once: every redraw filled the
// screen and blended the theme's background over it pixel by pixel (its
// PNG has an alpha channel). Same format and flags as the screen, without
// SDL_SRCALPHA, so drawing it is a plain copy of the same pixels.
static SDL_Surface *base_surface = NULL;

static void renderBase(void)
{
    if (base_surface != NULL &&
        (base_surface->w != screen->w || base_surface->h != screen->h ||
         base_surface->format->BitsPerPixel != screen->format->BitsPerPixel ||
         base_surface->format->Rmask != screen->format->Rmask ||
         base_surface->format->Gmask != screen->format->Gmask ||
         base_surface->format->Bmask != screen->format->Bmask ||
         base_surface->format->Amask != screen->format->Amask)) {
        SDL_FreeSurface(base_surface);
        base_surface = NULL;
    }
    if (base_surface == NULL) {
        base_surface = SDL_CreateRGBSurface(
            screen->flags & SDL_HWSURFACE, screen->w, screen->h,
            screen->format->BitsPerPixel, screen->format->Rmask,
            screen->format->Gmask, screen->format->Bmask,
            screen->format->Amask);
        if (base_surface != NULL) {
            SDL_SetAlpha(base_surface, 0, 0);
            // Clear it completely first. Some theme backgrounds contain
            // transparent pixels; blitting them directly over the previous
            // folder left parts of its artwork visible as a ghost image.
            SDL_FillRect(base_surface, NULL,
                         SDL_MapRGB(base_surface->format,
                                    (FALLBACK_BG >> 16) & 0xFF,
                                    (FALLBACK_BG >> 8) & 0xFF,
                                    FALLBACK_BG & 0xFF));
            SDL_Surface *bg = theme_background();
            if (bg != NULL)
                SDL_BlitSurface(bg, NULL, base_surface, NULL);
        }
    }
    if (base_surface != NULL) {
        SDL_BlitSurface(base_surface, NULL, screen, NULL);
        return;
    }
    // No memory for it: as before, on the screen itself
    fillRect(0, 0, g_display.width, g_display.height, FALLBACK_BG);
    SDL_Surface *bg = theme_background();
    if (bg != NULL)
        SDL_BlitSurface(bg, NULL, screen, NULL);
}

// Remaining play time in seconds; -1 = timer off (file absent/invalid)
static int readRemaining(void)
{
    FILE *fp = fopen(REMAINING_FILE, "r");
    if (fp == NULL)
        return -1;
    char buf[32] = "";
    int result = -1;
    if (fgets(buf, sizeof(buf), fp) != NULL && strlen(buf) > 0 &&
        (buf[0] == '-' || (buf[0] >= '0' && buf[0] <= '9')))
        result = atoi(buf);
    fclose(fp);
    return result;
}

static long readTimesUpSince(void)
{
    FILE *fp = fopen(TIMESUP_SINCE_FILE, "r");
    if (fp == NULL)
        return 0;
    char buffer[32] = "";
    bool valid = fgets(buffer, sizeof(buffer), fp) != NULL;
    fclose(fp);
    if (!valid)
        return 0;
    char *end = NULL;
    long value = strtol(buffer, &end, 10);
    return end != buffer && value > 0 ? value : 0;
}

static long ensureTimesUpSince(void)
{
    long started = readTimesUpSince();
    if (started > 0)
        return started;
    started = (long)time(NULL);
    FILE *fp = fopen(TIMESUP_SINCE_FILE, "w");
    if (fp != NULL) {
        fprintf(fp, "%ld\n", started);
        fclose(fp);
    }
    return started;
}

static bool batteryIsChargingFast(void)
{
    FILE *fp = fopen("/tmp/.axp_result", "r");
    if (fp != NULL) {
        char buf[160] = "";
        bool charging = false;
        if (fgets(buf, sizeof(buf), fp) != NULL) {
            char *field = strstr(buf, "\"charging\"");
            char *separator = field != NULL ? strchr(field, ':') : NULL;
            charging = separator != NULL && atoi(separator + 1) != 0;
            if (!charging)
                charging = strstr(buf, "\"battery\":500") != NULL;
        }
        fclose(fp);
        return charging;
    }
    return battery_isCharging();
}

static int batteryPercentageFast(void)
{
    int percentage = battery_getPercentage();
    if (percentage >= 0 && percentage <= 100) {
        s_battery = percentage;
        return percentage;
    }

    // Charging can temporarily expose Onion's sentinel value (500).
    // Recover the real percentage from axp_test's cached JSON when possible.
    FILE *fp = fopen("/tmp/.axp_result", "r");
    if (fp != NULL) {
        char buf[160] = "";
        if (fgets(buf, sizeof(buf), fp) != NULL) {
            char *field = strstr(buf, "\"battery\"");
            char *separator = field != NULL ? strchr(field, ':') : NULL;
            if (separator != NULL) {
                int axp_percentage = atoi(separator + 1);
                if (axp_percentage >= 0 && axp_percentage <= 100) {
                    fclose(fp);
                    s_battery = axp_percentage;
                    return axp_percentage;
                }
            }
        }
        fclose(fp);
    }
    return s_battery >= 0 && s_battery <= 100 ? s_battery : 0;
}

static bool carousel_battery_charging;
static int carousel_battery_percentage;

// This is Onion's normal battery-surface layout with one deliberate change:
// BATTERY_CHARGING is used for the icon without hiding the percentage. Keeping
// the composition inside one transparent surface makes charging pixel-for-
// pixel identical to the normal gauge and avoids direct-TTF white rectangles.
static SDL_Surface *batterySurfaceWithIcon(int percentage,
                                           ThemeImages icon_request)
{
    SDL_Surface *icon = resource_getSurface(icon_request);
    TTF_Font *font = resource_getFont(BATTERY);
    BatteryPercentage_s *style = &theme()->batteryPercentage;
    if (icon == NULL || font == NULL)
        return NULL;

    int offset_y = style->offsetY;
    const char *family = TTF_FontFaceFamilyName(font);
    if (family != NULL && strncmp(family, "Exo 2", 5) == 0)
        offset_y -= (int)(0.075 * TTF_FontHeight(font));

    char buffer[8];
    snprintf(buffer, sizeof(buffer), "%d%%", percentage);
    SDL_Surface *text =
        TTF_RenderUTF8_Blended(font, buffer, style->color);
    if (text == NULL)
        return NULL;
    SDL_SetAlpha(text, 0, SDL_ALPHA_TRANSPARENT);

    bool visible = style->visible && icon->w <= 640;
    const int spacer = 5;
    int image_width = 2 * (text->w + spacer) + icon->w;
    int image_height = text->h > icon->h ? text->h : icon->w;
    if (!visible) {
        image_width = icon->w;
        image_height = icon->h;
    }
    else if (style->fixed || style->textAlign == CENTER) {
        image_width = icon->w > text->w ? icon->w : text->w;
    }
    if (image_width % 2 != 0)
        image_width++;
    if (image_height % 2 != 0)
        image_height++;
    if (image_width < 48)
        image_width = 48;
    if (image_height < 48)
        image_height = 48;

    SDL_Surface *image = SDL_CreateRGBSurface(
        0, image_width, image_height, 32, 0x00ff0000, 0x0000ff00,
        0x000000ff, 0xff000000);
    if (image == NULL) {
        SDL_FreeSurface(text);
        return NULL;
    }
    SDL_FillRect(image, NULL, SDL_MapRGBA(image->format, 0, 0, 0, 0));

    SDL_Rect icon_pos = {0, (image_height - icon->h) / 2};
    SDL_Rect text_pos = {0, (image_height - text->h) / 2 + offset_y};
    if (visible) {
        if (style->fixed) {
            if (style->textAlign == RIGHT)
                text_pos.x = icon->w - text->w + style->offsetX;
            else if (style->textAlign == CENTER)
                text_pos.x = (icon->w - text->w) / 2 + style->offsetX;
            else
                text_pos.x = style->offsetX;
        }
        else if (style->textAlign == RIGHT) {
            icon_pos.x = text->w + spacer;
            text_pos.x = style->offsetX;
        }
        else if (style->textAlign == CENTER) {
            text_pos.x = (icon->w - text->w) / 2 + style->offsetX;
        }
        else {
            text_pos.x = icon->w + spacer + style->offsetX;
        }
    }

    SDL_Surface *converted_icon = SDL_ConvertSurface(icon, image->format, 0);
    if (converted_icon != NULL) {
        SDL_SetAlpha(converted_icon, 0, SDL_ALPHA_TRANSPARENT);
        SDL_BlitSurface(converted_icon, NULL, image, &icon_pos);
        SDL_FreeSurface(converted_icon);
    }
    if (visible)
        SDL_BlitSurface(text, NULL, image, &text_pos);
    SDL_FreeSurface(text);
    return image;
}

static SDL_Surface *chargingBatterySurface(int percentage)
{
    return batterySurfaceWithIcon(percentage, BATTERY_CHARGING);
}

static SDL_Surface *criticalBatterySurface(int percentage)
{
    return batterySurfaceWithIcon(percentage, BATTERY_0);
}

// Small "12 min" chip in the top-right corner (where MainUI keeps its
// battery), switching to the theme accent for the last 5 minutes
static void renderTimeChip(int remaining)
{
    bool critical_battery = !carousel_battery_charging &&
                            carousel_battery_percentage <= 5;
    bool battery_peek = keystate[SW_BTN_Y] != RELEASED ||
                        carousel_battery_charging || critical_battery;
    if (remaining < 0 && !battery_peek)
        return;

    if (battery_peek) {
        // Y held, or charging: show the theme's battery gauge in Onion's
        // header area whether or not a timer is running.
        // Read live rather than a cached value, since a play session can
        // run long enough for it to actually change. (Continued redraw
        // while held is re-armed in main()'s loop, same reasoning as the
        // scrolling title above.)
        if (carousel_battery_charging)
        {
            SDL_Surface *batt =
                chargingBatterySurface(carousel_battery_percentage);
            if (batt != NULL) {
                SDL_Rect pos = {(int)(590.0 * g_scale) - batt->w / 2,
                                (int)(30.0 * g_scale) - batt->h / 2};
                SDL_BlitSurface(batt, NULL, screen, &pos);
                SDL_FreeSurface(batt);
            }
        }
        else if (critical_battery) {
            SDL_Surface *batt =
                criticalBatterySurface(carousel_battery_percentage);
            if (batt != NULL) {
                SDL_Rect pos = {(int)(590.0 * g_scale) - batt->w / 2,
                                (int)(30.0 * g_scale) - batt->h / 2};
                SDL_BlitSurface(batt, NULL, screen, &pos);
                SDL_FreeSurface(batt);
            }
        }
        else {
            int pct = carousel_battery_percentage;
            SDL_Surface *batt = theme_batterySurface(pct);
            if (batt != NULL) {
                SDL_Rect pos = {(int)(590.0 * g_scale) - batt->w / 2,
                                (int)(30.0 * g_scale) - batt->h / 2};
                SDL_BlitSurface(batt, NULL, screen, &pos);
                SDL_FreeSurface(batt);
            }
        }
        return;
    }

    int mins = (remaining + 59) / 60;
    char chip[32];
    snprintf(chip, sizeof(chip), "%d min", mins);
    // The colour the theme gave the battery's percentage, beside it: the
    // hint colour is the footer's, often the background's own (NanoSwitch)
    SDL_Color color = mins <= 5 ? COLOR_WARNING_RED : theme()->batteryPercentage.color;
    TTF_Font *battery_font = resource_getFont(BATTERY);
    int timer_y = (int)(30.0 * g_scale) + theme()->batteryPercentage.offsetY;
    const char *family = battery_font != NULL
                             ? TTF_FontFaceFamilyName(battery_font)
                             : NULL;
    if (family != NULL && strncmp(family, "Exo 2", 5) == 0)
        timer_y -= (int)(0.075 * TTF_FontHeight(battery_font));
    drawTextAlign(chip, (int)(620.0 * g_scale), timer_y,
                  battery_font != NULL ? battery_font : resource_getFont(HINT),
                  color, 0, TEXT_RIGHT);
}

static void renderFloorIndicator(void)
{
    if (!floor_locked) {
        if (!vertical_arrows_checked) {
            SDL_Surface *right = resource_getSurface(RIGHT_ARROW);
            if (right != NULL) {
                arrow_up = rotozoomSurface(right, 90.0, 1.0, 1);
                arrow_down = rotozoomSurface(right, -90.0, 1.0, 1);
            }
            vertical_arrows_checked = true;
        }
        if (arrow_up != NULL || arrow_down != NULL) {
            int x = g_display.width / 2;
            if (current_floor == FLOOR_GAMES && arrow_up != NULL) {
                SDL_Rect pos = {x - arrow_up->w / 2,
                                (int)(30.0 * g_scale) - arrow_up->h / 2};
                SDL_BlitSurface(arrow_up, NULL, screen, &pos);
            }
            if (current_floor == FLOOR_VIDEOS && arrow_down != NULL) {
                // Keep the floor arrow visually attached to the title. The
                // second title line is centred at y=400; y=422 puts the
                // arrow just below it instead of mixing it with the footer
                // hints (PLAY / RESTART), which are centred at y=450.
                SDL_Rect pos = {x - arrow_down->w / 2,
                                (int)(422.0 * g_scale) - arrow_down->h / 2};
                SDL_BlitSurface(arrow_down, NULL, screen, &pos);
            }
        }
    }
}

// Footer hints in the order given (the first is A), placed as
// theme_renderStandardHintX places them: from the left in the classic layout,
// ending on the right (A last) in the alternative one (Tweaks > Look and
// feel > Button hints at the bottom). Kids Mode adds an X hint (the X button
// of theme/resources.h) that the standard hints can't place: drawn
// from the left only, it stayed there while PLAY moved to the right.
typedef struct {
    SDL_Surface *icon;
    const char *label;
    bool select_pill; // "[SELECT] label", the pill Tweaks draws for SELECT INFO
} FooterHint;

// Returns where the hints end: their right edge in the classic layout, their
// left edge in the alternative one.
static int renderFooterHints(const FooterHint *hints, int count)
{
    TTF_Font *font = resource_getFont(HINT);
    int gap = (int)(30.0 * g_scale);
    int cy = (int)(450.0 * g_scale);
    // A theme that hides the hint labels (hideLabels.hints, or Tweaks'
    // override of it) has its own hints in its footer art, often A and B
    // only, and blank button images (zazzagone, "nanoswitch"): the labels
    // covered that art. Then only the theme's A and B images, as MainUI and
    // the standard hints draw them, and no X: the art has no room for it.
    bool hide_labels = theme()->hideLabels.hints;
    SDL_Surface *button_a = resource_getSurface(BUTTON_A);
    SDL_Surface *button_b = resource_getSurface(BUTTON_B);
    FooterHint shown[4];
    int widths[4] = {0};
    int n = 0;
    if (count > 4)
        count = 4;
    for (int i = 0; i < count; i++) {
        FooterHint h = hints[i];
        if (hide_labels) {
            h.label = NULL;
            if (h.select_pill || h.icon == NULL ||
                (h.icon != button_a && h.icon != button_b))
                continue;
        }
        int w = 0, th = 0;
        if (h.label != NULL)
            TTF_SizeUTF8(font, h.label, &w, &th);
        widths[n] = h.select_pill ? _footer_selectWidth(_footer_selectWord(), NULL) + w
                                  : (h.icon ? h.icon->w + 5 : 0) + w;
        shown[n++] = h;
    }
    n = kids_hints_that_fit(widths, n, (int)(600.0 * g_scale), (int)(12.0 * g_scale), &gap);
    bool alt = theme_footerAltLayout();
    int x = alt ? (int)(620.0 * g_scale) : (int)(20.0 * g_scale);
    int edge = x;
    for (int i = 0; i < n; i++) {
        if (alt)
            x -= widths[i];
        int hx = x;
        if (shown[i].select_pill) {
            _footer_drawSelect(screen, _footer_selectWord(), NULL, hx);
            hx += _footer_selectWidth(_footer_selectWord(), NULL);
        }
        else if (shown[i].icon != NULL) {
            SDL_Rect pos = {hx, cy - shown[i].icon->h / 2};
            SDL_BlitSurface(shown[i].icon, NULL, screen, &pos);
            hx += shown[i].icon->w + 5;
        }
        if (shown[i].label != NULL)
            drawTextAlign(shown[i].label, hx, cy - 1, font, theme()->hint.color, 0,
                          TEXT_LEFT);
        edge = alt ? x : x + widths[i];
        x = alt ? x - gap : x + widths[i] + gap;
    }
    return edge;
}

// The X button the GameSwitcher shows too (theme/resources.h: the theme's
// own, or one made from its B button), owned by the theme resources. A theme
// with an empty B button (hints drawn in its footer art) has none, and the
// GameSwitcher leaves out its X hint; RESTART and HELP still need to show
// their button: the plain X then (.tmp_update/res/icon-X-54.png).
static SDL_Surface *icon_x_plain = NULL;
static bool icon_x_plain_checked = false;

// SELECT INFO in the footer: on a row with a note, unless Tweaks > Look and
// feel > SELECT INFO in the footer is off (config/.tweaksInfoHintOff, as
// Tweaks and the GLO prompt). SELECT opens the note either way.
static bool footerShowsInfo(List *list)
{
    return list_hasInfoNote(list) && !config_flag_get(".tweaksInfoHintOff");
}

static SDL_Surface *footerIconX(void)
{
    SDL_Surface *icon = resource_getSurface(BUTTON_X);
    if (icon != NULL)
        return icon;
    if (!icon_x_plain_checked) {
        icon_x_plain_checked = true;
        icon_x_plain = theme_loadImage(theme()->path, "extra/icon-X-54");
    }
    return icon_x_plain;
}

static void renderCarousel(int remaining)
{
    renderBase();
    loadArtwork();

    int cx = g_display.width / 2;
    // The artwork and its caption form one vertical block. Lift both floors
    // by the same amount to keep a clear gap above the lower floor arrow,
    // without changing the artwork format used by the games carousel.
    int content_lift = (int)(6.0 * g_scale);
    int art_cy = (int)(g_display.height * 0.40) + content_offset_y -
                 content_lift;
    int fixed_art_cy = (int)(g_display.height * 0.40) - content_lift;

    if (artwork != NULL) {
        SDL_Rect pos = {cx - artwork->w / 2, art_cy - artwork->h / 2};
        ui_blitRounded(artwork, screen, pos, KIDS_CARD_RADIUS);
    }
    else {
        if (current_floor == FLOOR_GAMES) {
            int tile_w = (int)(g_display.width * 0.55);
            int tile_h = (int)(g_display.height * 0.50);
            fillRoundRect(cx - tile_w / 2, art_cy - tile_h / 2, tile_w, tile_h,
                          PIN_BOX_COLOR);
            // "?" is for a game without a picture, not one still to come
            if (!artwork_deferred)
                drawText("?", cx, art_cy, getFontBigValue(), COLOR_WHITE, 0);
        }
        else {
        // Missing artwork: use a clean black card. For a file inside a
        // folder, this represents the folder's automatic cover; the selected
        // file name remains in the caption below.
        const char *fallback_label = games[current].item.label;
        if (current_folder[0] && !games[current].is_folder) {
            const char *slash = strrchr(current_folder, '/');
            fallback_label = visibleFolderName(
                slash != NULL ? slash + 1 : current_folder);
        }
        SDL_Color fallback_color = COLOR_WHITE; // on the black card
        int tile_h = (int)(g_display.height * 0.58);
        int tile_w = tile_h;
        SDL_Surface *crt = loadCrtFallback(tile_w, tile_h);
        if (crt != NULL) {
            SDL_Rect crt_pos = {cx - tile_w / 2, art_cy - tile_h / 2};
            ui_blitRounded(crt, screen, crt_pos, KIDS_CARD_RADIUS);
        }
        else {
            fillRoundRect(cx - tile_w / 2, art_cy - tile_h / 2, tile_w, tile_h,
                          0x000000);
        }

        drawAdaptiveCardTitle(fallback_label, cx, art_cy, tile_w,
                              fallback_color, true);
        }
    }

    // Games already contain this highlight in their ScreenScraper artwork.
    // Add it only to video/folder squares (including the no-image fallback).
    if (current_floor == FLOOR_VIDEOS && artwork == NULL) {
        int reflection_size = (int)(g_display.height * 0.58);
        SDL_Surface *reflection = loadScreenReflection(reflection_size);
        if (reflection != NULL) {
            blendReflection(screen, reflection, cx - reflection->w / 2,
                            art_cy - reflection->h / 2);
        }
        // Supplied artwork, including an inherited folder cover, stays
        // untouched. The selected file or folder name is shown below it.
    }

    if (currentItemWasLastPlayed()) {
        int card_w;
        int card_h;
        if (artwork != NULL) {
            card_w = artwork->w;
            card_h = artwork->h;
        }
        else if (current_floor == FLOOR_GAMES) {
            card_w = (int)(g_display.width * 0.55);
            card_h = (int)(g_display.height * 0.50);
        }
        else {
            card_w = card_h = (int)(g_display.height * 0.58);
        }
        drawLastPlayedMarker(cx - card_w / 2, art_cy - card_h / 2,
                             card_w, card_h);
    }

    // A media duration is read once in the background by KidsPlay, then
    // cached. It appears on the lower-right corner of the selected artwork
    // using the active theme's own hint font, without delaying navigation.
    if (current_floor == FLOOR_VIDEOS && !games[current].is_folder) {
        int card_height = artwork != NULL ? artwork->h
                                          : (int)(g_display.height * 0.58);
        int card_width = artwork != NULL ? artwork->w
                                         : (int)(g_display.height * 0.58);
        drawVideoDurationOnCard(games[current].item.rompath,
                                cx + card_width / 2 - (int)(10.0 * g_scale),
                                art_cy + card_height / 2 -
                                    (int)(15.0 * g_scale));
    }

    // Game title in the theme's list font (big + bold). Short titles now
    // sit on the top line instead of the bottom one; a title too long to
    // fit still splits into two balanced-width lines (top + bottom,
    // unchanged) instead of scrolling or truncating.
    if (!(current_floor == FLOOR_VIDEOS && games[current].hide_label)) {
        int avail_w = g_display.width - (int)(90.0 * g_scale);
        // Keep the caption visually attached to the card. Its baseline is
        // lifted a little more than the artwork, leaving the larger safety
        // gap on the lower floor arrow side.
        int bottom_y = (int)(394.0 * g_scale) + content_offset_y - content_lift;
        int line_h = TTF_FontLineSkip(getFontGameLabel());
        int top_y = bottom_y - line_h;
        // Folder captions use only the folder name. Files always keep their
        // own movie/episode name below the image, including when they inherit
        // a cover from the current folder or one of its parents.
        const char *display_title = games[current].item.label;

        // Recompute only when the selection changes — TTF measuring/
        // rendering isn't free, no need to redo it every frame.
        if (title_for_index != current) {
            title_for_index = current;
            int w = 0, h = 0;
            TTF_SizeUTF8(getFontGameLabel(), display_title, &w, &h);
            if (w <= avail_w) {
                title_two_lines = false;
                snprintf(title_line1, sizeof(title_line1), "%s",
                         display_title);
            }
            else {
                title_two_lines = true;
                splitTwoLines(display_title, getFontGameLabel(),
                             title_line1, sizeof(title_line1), title_line2,
                             sizeof(title_line2));
            }
        }

        if (!title_two_lines) {
            drawText(title_line1, cx, top_y, getFontGameLabel(),
                     theme()->list.color, avail_w);
        }
        else {
            drawText(title_line1, cx, top_y, getFontGameLabel(),
                     theme()->list.color, avail_w);
            drawText(title_line2, cx, bottom_y, getFontGameLabel(),
                     theme()->list.color, avail_w);
        }
    }

    // Browse arrows stay fixed while the central content slides.
    if (games_count > 1) {
        SDL_Surface *arrow_left = resource_getSurface(LEFT_ARROW);
        SDL_Surface *arrow_right = resource_getSurface(RIGHT_ARROW);
        if (arrow_left != NULL) {
            SDL_Rect pos = {(int)(10.0 * g_scale),
                            fixed_art_cy - arrow_left->h / 2};
            SDL_BlitSurface(arrow_left, NULL, screen, &pos);
        }
        if (arrow_right != NULL) {
            SDL_Rect pos = {g_display.width - (int)(10.0 * g_scale) -
                                arrow_right->w,
                            fixed_art_cy - arrow_right->h / 2};
            SDL_BlitSurface(arrow_right, NULL, screen, &pos);
        }
    }

    // Footer: A opens a folder or plays; X restarts a game or video; B goes
    // back one folder (a folder, or a video inside one). Kid-facing order
    // A:PLAY, X:RESTART, B:BACK, in either footer layout.
    theme_renderFooter(screen);
    {
        FooterHint hints[3];
        int n = 0;
        bool folder = games[current].is_folder;
        hints[n++] = (FooterHint){resource_getSurface(BUTTON_A), folder ? "OPEN" : "PLAY"};
        if (!folder)
            hints[n++] = (FooterHint){footerIconX(), "RESTART"};
        if (canLeaveVideoFolder() && (folder || current_floor == FLOOR_VIDEOS))
            hints[n++] = (FooterHint){resource_getSurface(BUTTON_B), "BACK"};
        renderFooterHints(hints, n);
    }
    if (games_count > 1)
        theme_renderFooterStatus(screen, current + 1, games_count);

    renderTimeChip(remaining);
    renderFloorIndicator();
}

static void renderEmpty(void)
{
    renderBase();
    int cx = g_display.width / 2;
    const bool videos = current_floor == FLOOR_VIDEOS;
    drawText(videos ? "No media yet!" : "No favorite games yet!", cx,
             (int)(g_display.height * 0.42),
             getFontBigValue(), theme()->list.color, g_display.width - 40);
    drawText(videos ? "Add media to Media/KidsMode"
                    : "Add games to your Favorites",
             cx,
             (int)(g_display.height * 0.58), getFontInfo(),
             theme()->list.color, g_display.width - 40);
    // No footer: it has no button to show, and stood as an empty grey bar
    // (Amiga500)
    renderFloorIndicator();
}

static void renderConfirmRestart(const char *label, int remaining)
{
    // Dialog pops over the carousel, exactly like Onion's own prompts
    renderCarousel(remaining);

    // The item's name, then the question, as the dialog's own text lines.
    // A name wider than the dialog's text is broken into two balanced
    // lines; the dialog makes the text smaller if it still does not fit.
    // (It drew "Start over?" and the name over blank lines, at places
    // taken from pop-bg.png and the old dialog's width: they missed the
    // new box, and a theme without pop-bg.png crashed here.)
    char label_line1[STR_MAX] = "";
    char label_line2[STR_MAX] = "";
    int w = 0, h = 0;
    TTF_SizeUTF8(resource_getFont(TITLE), label, &w, &h);
    if (w <= theme_dialogTextWidth())
        snprintf(label_line1, sizeof(label_line1), "%s", label);
    else
        splitTwoLines(label, resource_getFont(TITLE), label_line1,
                      sizeof(label_line1), label_line2, sizeof(label_line2));

    char message[STR_MAX * 2 + 64];
    snprintf(message, sizeof(message), "%s%s%s\n\nStart from the beginning?\n%s",
             label_line1, label_line2[0] ? "\n" : "", label_line2,
             current_floor == FLOOR_GAMES ? "In-game saves are kept."
                                          : "Saved progress will be reset.");
    theme_renderDialog(screen, "Start over?", message, true);
}

static void renderTimesUp(void)
{
    renderBase();
    theme_renderHeader(screen, "Kids Mode", false);

    int cx = g_display.width / 2;
    drawText("Time's up!", cx, (int)(g_display.height * 0.4),
             getFontBigValue(), helpAccent(), g_display.width - 40);
    drawText("See you next time.", cx, (int)(g_display.height * 0.55),
             getFontInfo(), COLOR_TIMESUP_GREEN, g_display.width - 40);
    // No footer: no button to show, only an empty grey bar (Amiga500)
}

static void formatAddMinutes(void *self, char *out_label)
{
    ListItem *item = (ListItem *)self;
    if (item->value == 0)
        sprintf(out_label, "Off");
    else
        sprintf(out_label, "+%d min", item->value * TIMER_STEP);
}

static void onLockFloorToggle(void *self)
{
    ListItem *item = (ListItem *)self;
    FILE *fp = fopen(LOCKFLOOR_RESULT_FILE, "w");
    if (fp != NULL) {
        fprintf(fp, "%d\n", item->value);
        fclose(fp);
    }
}

static void formatCarouselFloors(void *self, char *out_label)
{
    int value = ((ListItem *)self)->value;
    strcpy(out_label, value == 1 ? "Games only" : value == 2 ? "Media only" : "Games&Media");
}

// The video overlay (Other options), for videos only: kid_mode_loop.sh hands
// its PNG (App/KidsMode/overlays, copies of MiniCinema's) to KidsPlay as
// VC_OVERLAY. Kept as a file next to Kids Mode's other state, so it outlives
// the app's updates; none is Off, the default.
#define VIDEO_OVERLAY_FILE "/mnt/SDCARD/Saves/KidsMode/video_overlay"
#define VIDEO_OVERLAY_OFF 0
#define VIDEO_OVERLAY_LCD_GRID 1
#define VIDEO_OVERLAY_SCANLINES 2

static int videoOverlayChoice(void)
{
    char line[32] = "";
    FILE *fp = fopen(VIDEO_OVERLAY_FILE, "r");
    if (fp == NULL)
        return VIDEO_OVERLAY_OFF;
    if (fgets(line, sizeof(line), fp) == NULL)
        line[0] = '\0';
    fclose(fp);
    line[strcspn(line, "\r\n")] = '\0';
    if (strcmp(line, "lcd_grid") == 0)
        return VIDEO_OVERLAY_LCD_GRID;
    if (strcmp(line, "scanlines") == 0)
        return VIDEO_OVERLAY_SCANLINES;
    return VIDEO_OVERLAY_OFF;
}

static void formatVideoOverlay(void *self, char *out_label)
{
    int value = ((ListItem *)self)->value;
    strcpy(out_label, value == VIDEO_OVERLAY_LCD_GRID    ? "LCD grid"
                      : value == VIDEO_OVERLAY_SCANLINES ? "Scanlines"
                                                         : "Off");
}

static void onVideoOverlayChange(void *self)
{
    int value = ((ListItem *)self)->value;
    if (value != VIDEO_OVERLAY_LCD_GRID && value != VIDEO_OVERLAY_SCANLINES) {
        remove(VIDEO_OVERLAY_FILE);
        return;
    }
    mkdir("/mnt/SDCARD/Saves/KidsMode", 0777);
    FILE *fp = fopen(VIDEO_OVERLAY_FILE, "w");
    if (fp == NULL)
        return;
    fputs(value == VIDEO_OVERLAY_LCD_GRID ? "lcd_grid\n" : "scanlines\n", fp);
    fclose(fp);
}

static void onSaveStatesToggle(void *self)
{
    FILE *fp = fopen(SAVESTATES_RESULT_FILE, "w");
    if (fp != NULL) {
        fprintf(fp, "%d\n", ((ListItem *)self)->value ? 1 : 0);
        fclose(fp);
    }
}

static void writeCategoryToggle(const char *name, int value)
{
    FILE *fp = fopen(CATEGORIES_RESULT_FILE, "a");
    if (fp != NULL) {
        fprintf(fp, "%s=%d\n", name, value ? 1 : 0);
        fclose(fp);
    }
}

static void onStoriesToggle(void *self)
{
    writeCategoryToggle("stories", ((ListItem *)self)->value);
}

static void onMoviesToggle(void *self)
{
    writeCategoryToggle("movies", ((ListItem *)self)->value);
}

static void onSeriesToggle(void *self)
{
    writeCategoryToggle("series", ((ListItem *)self)->value);
}

static void onMusicToggle(void *self)
{
    writeCategoryToggle("music", ((ListItem *)self)->value);
}

static void onCartoonsToggle(void *self)
{
    writeCategoryToggle("cartoons", ((ListItem *)self)->value);
}

// The parent menu is a real Onion list: full-width rows, the theme's list
// font and selection background, and an Apps-menu-style value selector on
// the "Add play time" row.
static void renderMenu(List *list, int remaining)
{
    renderBase();

    // The time left, and, on the add-time row, what it becomes, in the
    // header's pill below (forms from the longest to the shortest).
    int rem_min = remaining >= 0 ? (remaining + 59) / 60 : -1;
    char forms[3][64];
    int nforms = 0;
    if (list->active_pos == MENU_ADDTIME) {
        int add_min = list->items[MENU_ADDTIME].value * TIMER_STEP;
        if (add_min == 0 && rem_min >= 0) {
            snprintf(forms[nforms++], 64, "%d min -> no limit", rem_min);
            snprintf(forms[nforms++], 64, "No limit");
        }
        else if (add_min == 0)
            snprintf(forms[nforms++], 64, "No timer");
        else if (rem_min >= 0) {
            snprintf(forms[nforms++], 64, "%d -> %d min", rem_min,
                     rem_min + add_min);
            snprintf(forms[nforms++], 64, "-> %d min", rem_min + add_min);
        }
        else {
            snprintf(forms[nforms++], 64, "No timer -> %d min", add_min);
            snprintf(forms[nforms++], 64, "-> %d min", add_min);
        }
    }
    else if (rem_min >= 0) {
        snprintf(forms[nforms++], 64, "Time left: %d min", rem_min);
        snprintf(forms[nforms++], 64, "%d min left", rem_min);
        snprintf(forms[nforms++], 64, "%d min", rem_min);
    }
    else {
        snprintf(forms[nforms++], 64, "No timer set");
        snprintf(forms[nforms++], 64, "No timer");
    }

    // The timer in the header, a status pill left of the battery, as
    // Activity Tracker's total and SD Card Doctor's MOUNTED RW: in the
    // footer it ran into SELECT INFO (Amiga500). The longest form that fits
    // between the title and the battery; none fits: the shortest.
    static TTF_Font *chip_font = NULL;
    if (chip_font == NULL)
        chip_font = theme_loadFont(theme()->path, theme()->hint.font, 18);
    SDL_Rect pill = {0};
    int pad = (int)(12.0 * g_scale), h = (int)(28.0 * g_scale), cy = (int)(30.0 * g_scale);
    int pick = nforms - 1;
    const char *title = "Kids Mode - Parent Menu";
    if (chip_font != NULL) {
        int right = (int)(540.0 * g_scale);
        SDL_Surface *battery = theme_batterySurface(batteryPercentage());
        if (battery != NULL) {
            right = kids_pill_right((int)(596.0 * g_scale), battery->w,
                                    (int)(8.0 * g_scale), (int)(200.0 * g_scale), right);
            SDL_FreeSurface(battery);
        }
        int room = (int)(170.0 * g_scale) - 2 * pad;
        int tw = 0, th = 0;
        for (int i = 0; i < nforms; i++) {
            if (TTF_SizeUTF8(chip_font, forms[i], &tw, &th) == 0 && tw <= room) {
                pick = i;
                break;
            }
        }
        TTF_SizeUTF8(chip_font, forms[pick], &tw, &th);
        pill = (SDL_Rect){right - tw - 2 * pad, cy - h / 2, tw + 2 * pad, h};

        int title_w = 0;
        TTF_SizeUTF8(resource_getFont(TITLE), title, &title_w, NULL);
        // the title moves or ends before the pill, also when it is centered
        // on a bar with art (header.h)
        _header_right_limit = pill.x - (int)(8.0 * g_scale);
        int title_x = _header_titlebarHasArt() ? _header_classicX(title_w)
                                               : (int)(60.0 * g_scale);
        if (kids_title_under_pill(title_x, title_w, pill.x, (int)(8.0 * g_scale)))
            title = "Parent Menu";
    }

    theme_renderHeader(screen, title, false);
    _header_right_limit = 0;
    theme_renderHeaderBattery(screen, batteryPercentage());
    theme_renderList(screen, list);
    theme_renderFooter(screen);
    // SELECT INFO as in Tweaks: with the notes box off (Tweaks > Look and
    // feel) nothing said that SELECT shows the row's note (Amiga500)
    FooterHint hints[] = {{resource_getSurface(BUTTON_A), "OK"},
                          {resource_getSurface(BUTTON_B), "BACK"},
                          {footerIconX(), "HELP"},
                          {NULL, "INFO", true}};
    renderFooterHints(hints, footerShowsInfo(list) ? 4 : 3);

    if (chip_font == NULL)
        return;
    ui_fillRoundRect(screen, pill, h / 2,
                     SDL_MapRGB(screen->format, KIDS_PILL_FILL_R, KIDS_PILL_FILL_G,
                                KIDS_PILL_FILL_B));
    drawTextAlign(forms[pick], pill.x + pad, cy, chip_font,
                  (SDL_Color){KIDS_PILL_TEXT_R, KIDS_PILL_TEXT_G, KIDS_PILL_TEXT_B},
                  0, TEXT_LEFT);
}

static void renderSettingsList(List *list, const char *title)
{
    renderBase();
    theme_renderHeader(screen, title, false);
    theme_renderHeaderBattery(screen, batteryPercentage());
    theme_renderList(screen, list);
    theme_renderFooter(screen);
    // SELECT INFO whenever the option has a note, as in Tweaks (4.5.1,
    // Amiga500).
    theme_renderStandardHintSelect(screen, "OK", "BACK",
                                   footerShowsInfo(list) ? "INFO" : NULL);
    theme_renderFooterStatus(screen, list->active_pos + 1, list->item_count);
}

// "Controls & tips" (X in the parent menu and in Start Kids Mode): the
// shortcuts that are hard to find without the README, on read-only pages
// (LEFT/RIGHT). A or B goes back to the screen it was opened from. Checked
// against kidsplay_ui.inc (player) and the carousel's own keys.
// Each page: section titles with a line under them, then the keys in a
// column (accent color) and what they do next to them (the theme's list
// color, so a light theme gets dark text).
#define HELP_PAGES 3
static int help_page = 0;
static Screen help_return = SCREEN_MENU;

typedef struct {
    const char *key; // NULL: a section title (text); "": the line above goes on
    const char *text;
} HelpLine;

static const HelpLine help_page1[] = {
    {NULL, "Open the parent menu"},
    {"SELECT+START", "hold 3 seconds, then the PIN"},
    {NULL, "On the carousel"},
    {"LEFT/RIGHT", "browse"},
    {"UP/DOWN", "games <-> videos"},
    {"A", "play, or open a folder"},
    {"B", "back one folder"},
    {"X", "start over (asks first)"},
    {"Hold Y", "battery (instead of the time left)"},
};
static const HelpLine help_page2[] = {
    {NULL, "In a video or audio"},
    {"B / A", "pause / resume"},
    {"MENU", "back (pressed alone)"},
    {"MENU+LEFT/RIGHT", "10 s  (held: 1 min)"},
    {"MENU+UP/DOWN", "5 min  (held: 10 min)"},
    {"MENU+X+Y", "paused only: this frame becomes"},
    {"", "the video's picture in the carousel"},
    {"Hold Y", "battery (and time left if timed)"},
};
static const HelpLine help_page3[] = {
    {NULL, "In a game"},
    {"MENU", "saves and goes back to the carousel"},
    {NULL, "Files"},
    {"Media", "SD card > Media/KidsMode"},
    {"Forgot the PIN?", "App/KidsMode/CHANGE-PIN.txt"},
};

// KidsPlay's progress bar in the colour of the carousel's marks (the
// theme's A button): kid_mode_loop.sh passes it on as VC_ACCENT (RRGGBB).
// One too dark to see on the player's black bar: none, KidsPlay keeps its
// violet.
static void writePlayerAccent(void)
{
    const char *path = "/tmp/kidsmode_accent";
    uint32_t hex = markerAccentHex();
    unsigned r = (hex >> 16) & 255, g = (hex >> 8) & 255, b = hex & 255;
    unsigned hi = r > g ? r : g;
    if (b > hi)
        hi = b;
    if (hi < 64) {
        remove(path);
        return;
    }
    FILE *f = fopen("/tmp/kidsmode_accent.tmp", "w");
    if (f == NULL)
        return;
    bool ok = fprintf(f, "%06X\n", (unsigned)(hex & 0xFFFFFF)) > 0;
    ok = fclose(f) == 0 && ok;
    if (!ok || rename("/tmp/kidsmode_accent.tmp", path) != 0)
        remove("/tmp/kidsmode_accent.tmp");
}

// The page's text: the colour of the theme's list, which the theme picks to
// read on its own background (white on a dark theme, dark on a light one).
static SDL_Color helpTextColor(void)
{
    return theme()->list.color;
}

static int colorLuma(SDL_Color c)
{
    return (c.r * 299 + c.g * 587 + c.b * 114) / 1000;
}

// The color of the theme's buttons, as the last-played marker and the
// player's progress bar use (red in Silky RedOnion, violet in a violet
// theme), or RedOnion red where that would not stand out: as light as light
// text, or on the background's side (light keys under dark text on a light
// theme, dark keys under light text on a dark one).
static SDL_Color helpAccent(void)
{
    const SDL_Color fallback = {0xC4, 0x3B, 0x59};
    uint32_t hex = markerAccentHex();
    SDL_Color c = {(hex >> 16) & 255, (hex >> 8) & 255, hex & 255};
    int accent = colorLuma(c);
    if (colorLuma(helpTextColor()) >= 128) {
        if (accent < 70 || (c.r > 200 && c.g > 200 && c.b > 200))
            c = fallback;
    }
    else if (accent > 170)
        c = fallback;
    // Little of either shows on some backgrounds (yellow on RetroRama's
    // paper, dark green on Onionboy HD's): the list's own colour there.
    SDL_Color bg = ui_listBackgroundMean();
    if (!kids_colorShows(c.r, c.g, c.b, bg.r, bg.g, bg.b)) {
        c = fallback;
        if (!kids_colorShows(c.r, c.g, c.b, bg.r, bg.g, bg.b))
            c = helpTextColor();
    }
    return c;
}

static void renderHelp(int page)
{
    const HelpLine *lines = help_page1;
    int count = (int)(sizeof(help_page1) / sizeof(help_page1[0]));
    if (page == 1) {
        lines = help_page2;
        count = (int)(sizeof(help_page2) / sizeof(help_page2[0]));
    }
    else if (page == 2) {
        lines = help_page3;
        count = (int)(sizeof(help_page3) / sizeof(help_page3[0]));
    }

    renderBase();
    theme_renderHeader(screen, "Controls & tips", false);
    theme_renderHeaderBattery(screen, batteryPercentage());

    TTF_Font *title_font = resource_getFont(TITLE);
    TTF_Font *key_font = getFontHelpKey();
    TTF_Font *text_font = getFontInfo();
    SDL_Color accent = helpAccent();
    SDL_Color text_color = helpTextColor();
    uint32_t accent_hex = ((uint32_t)accent.r << 16) |
                          ((uint32_t)accent.g << 8) | accent.b;

    int left = (int)(32.0 * g_scale);
    int right = g_display.width - left;
    int indent = left + (int)(12.0 * g_scale);
    int gap = (int)(18.0 * g_scale);

    // The key column: as wide as the page's widest key
    int key_w = 0;
    for (int i = 0; i < count; i++) {
        int w = 0, h = 0;
        if (lines[i].key != NULL && key_font != NULL &&
            TTF_SizeUTF8(key_font, lines[i].key, &w, &h) == 0 && w > key_w)
            key_w = w;
    }
    int text_x = indent + key_w + gap;

    int y = (int)(84.0 * g_scale);
    int row = (int)(30.0 * g_scale);
    int title_row = (int)(34.0 * g_scale);
    for (int i = 0; i < count; i++) {
        if (lines[i].key == NULL) {
            if (i > 0)
                y += (int)(10.0 * g_scale); // space before a new section
            drawTextAlign(lines[i].text, left, y, title_font, text_color,
                          right - left, TEXT_LEFT);
            int line_h = (int)(2.0 * g_scale);
            fillRect(left, y + (int)(16.0 * g_scale), right - left,
                     line_h > 0 ? line_h : 1, accent_hex);
            y += title_row;
        }
        else {
            // Same baseline as the sentence (the two faces differ)
            int key_y = y;
            if (key_font != NULL && text_font != NULL)
                key_y += (TTF_FontAscent(text_font) - TTF_FontHeight(text_font) / 2) -
                         (TTF_FontAscent(key_font) - TTF_FontHeight(key_font) / 2);
            drawTextAlign(lines[i].key, indent, key_y, key_font, accent, key_w,
                          TEXT_LEFT);
            drawTextAlign(lines[i].text, text_x, y, text_font, text_color,
                          right - text_x, TEXT_LEFT);
            y += row;
        }
    }

    theme_renderFooter(screen);
    // "< > PAGE" as the Info panel's pages: nothing said LEFT/RIGHT turns
    // them (Amiga500)
    theme_renderStandardHintNav(screen, "OK", "BACK", "PAGE");
    theme_renderFooterStatus(screen, page + 1, HELP_PAGES);
}

// How far below the line's middle the glyph's own drawing sits: text is
// centred on the font's line, which keeps room under it for g, p, y, so a
// digit sat ~4 px low, nearer the down arrow than the up one (Amiga500)
static int pinInkOffset(TTF_Font *font, char ch)
{
    int minx, maxx, miny, maxy, advance;
    if (font == NULL || TTF_GlyphMetrics(font, (Uint16)(unsigned char)ch, &minx,
                                         &maxx, &miny, &maxy, &advance) != 0)
        return 0;
    return TTF_FontAscent(font) - TTF_FontHeight(font) / 2 - (maxy + miny) / 2;
}

// A small white triangle, as Clock's, pointing up or down, centred on cx, cy
static void pinArrow(int cx, int cy, bool up, SDL_Color c)
{
    uint32_t hex = ((uint32_t)c.r << 16) | ((uint32_t)c.g << 8) | c.b;
    for (int row = 0; row < 6; row++) {
        int half = (int)((up ? row : 5 - row) * 0.9 + 0.4);
        fillRect(cx - half, cy - 3 + row, half * 2 + 1, 1, hex);
    }
}

static void renderPin(const char *title, bool show_intro)
{
    renderBase();
    theme_renderHeader(screen, title, false);
    theme_renderHeaderBattery(screen, batteryPercentage());

    int cx = g_display.width / 2;

    if (show_intro) {
        drawText("Kids Mode shows favorite games", cx,
                 (int)(88.0 * g_scale), getFontInfo(), theme()->list.color,
                 g_display.width - 40);
        drawText("and videos with kid-simple controls.", cx,
                 (int)(114.0 * g_scale), getFontInfo(), theme()->list.color,
                 g_display.width - 40);
    }

    // Rounded boxes as Clock's (88 x 110, radius 14): the active one in the
    // selection's accent with arrows up and down on it, the others in the
    // panels' grey; the arrows say UP/DOWN changes it, the footer's < > that
    // LEFT/RIGHT moves (was square blue boxes and a line of help, Amiga500)
    int box_w = (int)(88.0 * g_scale);
    int box_h = (int)(110.0 * g_scale);
    int gap = (int)(12.0 * g_scale);
    int radius = (int)(14.0 * g_scale);
    int total_w = PIN_LEN * box_w + (PIN_LEN - 1) * gap;
    int x0 = cx - total_w / 2;
    int box_cy = (int)(g_display.height * 0.45);
    SDL_Color sel = ui_accent();
    Uint32 sel_px = SDL_MapRGB(screen->format, sel.r, sel.g, sel.b);
    Uint32 panel_px = SDL_MapRGB(screen->format, (PIN_DIGIT_PANEL >> 16) & 0xFF,
                                 (PIN_DIGIT_PANEL >> 8) & 0xFF, PIN_DIGIT_PANEL & 0xFF);

    for (int i = 0; i < PIN_LEN; i++) {
        int x = x0 + i * (box_w + gap);
        bool active = i == pin_cursor;
        ui_fillRoundRect(screen, (SDL_Rect){x, box_cy - box_h / 2, box_w, box_h},
                         radius, active ? sel_px : panel_px);

        char digit[8];
        if (active)
            snprintf(digit, sizeof(digit), "%d", pin_digits[i]);
        else
            snprintf(digit, sizeof(digit), "*");
        drawText(digit, x + box_w / 2, box_cy - pinInkOffset(getFontBigValue(), digit[0]),
                 getFontBigValue(), active ? ui_onAccent() : COLOR_WHITE, 0);

        // on the accent: its own text colour (dark on System 9's lavender)
        if (active) {
            int step = (int)(18.0 * g_scale);
            pinArrow(x + box_w / 2, box_cy - box_h / 2 + step, true, ui_onAccent());
            pinArrow(x + box_w / 2, box_cy + box_h / 2 - step, false, ui_onAccent());
        }
    }

    if (strlen(pin_notice) > 0)
        drawText(pin_notice, cx, (int)(g_display.height * 0.62), getFontInfo(),
                 helpAccent(), g_display.width - 40);

    if (show_intro)
        drawText("Hold SELECT+START for the parent menu", cx,
                 (int)(g_display.height * 0.725), getFontInfo(),
                 theme()->list.color, g_display.width - 30);

    theme_renderFooter(screen);
    theme_renderStandardHintNav(screen, "OK", "BACK", "MOVE");
}

// B in the carousel: how a parent leaves, over the title for a moment. The
// PIN is what keeps the child in, not this.
static void renderExitNote(void)
{
    int w = (int)(540.0 * g_scale);
    int h = (int)(84.0 * g_scale);
    int cx = g_display.width / 2;
    int cy = (int)(372.0 * g_scale);
    fillRoundRect(cx - w / 2, cy - h / 2, w, h, PIN_BOX_COLOR);
    drawText("Parents: hold SELECT + START", cx, cy - (int)(17.0 * g_scale),
             getFontInfo(), COLOR_WHITE, w - (int)(24.0 * g_scale));
    drawText("for 3 seconds to leave", cx, cy + (int)(17.0 * g_scale),
             getFontInfo(), COLOR_WHITE, w - (int)(24.0 * g_scale));
}

static void renderHoldBar(uint32_t held_ms)
{
    if (held_ms < UNLOCK_BAR_SHOW_MS)
        return;
    int full_w = g_display.width;
    int w = (int)((double)full_w * ((double)held_ms / UNLOCK_HOLD_MS));
    if (w > full_w)
        w = full_w;
    SDL_Color bar = helpAccent();
    fillRect(0, 0, w, 6, ((uint32_t)bar.r << 16) | ((uint32_t)bar.g << 8) | bar.b);
}

static void renderPickTimer(const char *title, int minutes, bool no_off)
{
    renderBase();
    theme_renderHeader(screen, title, false);
    theme_renderHeaderBattery(screen, batteryPercentage());

    int cx = g_display.width / 2;
    int value_cy = (int)(g_display.height * 0.42);

    char value[32];
    if (minutes > 0)
        snprintf(value, sizeof(value), "%d min", minutes);
    else
        snprintf(value, sizeof(value), "Off");
    drawText(value, cx, value_cy, getFontBigValue(), helpAccent(), 0);

    SDL_Surface *arrow_left = resource_getSurface(LEFT_ARROW);
    SDL_Surface *arrow_right = resource_getSurface(RIGHT_ARROW);
    if (arrow_left != NULL) {
        SDL_Rect pos = {(int)(g_display.width * 0.24),
                        value_cy - arrow_left->h / 2};
        SDL_BlitSurface(arrow_left, NULL, screen, &pos);
    }
    if (arrow_right != NULL) {
        SDL_Rect pos = {(int)(g_display.width * 0.76) - arrow_right->w,
                        value_cy - arrow_right->h / 2};
        SDL_BlitSurface(arrow_right, NULL, screen, &pos);
    }

    drawText(no_off ? "How much play time to add?"
                    : "Play time for this session",
             cx, (int)(g_display.height * 0.62), getFontInfo(),
             theme()->list.color, g_display.width - 40);

    theme_renderFooter(screen);
    theme_renderStandardHint(screen, no_off ? "CONFIRM" : "START",
                             no_off ? "CANCEL" : "NO TIMER");
}

static void formatProfile(void *self, char *out_label)
{
    ListItem *item = (ListItem *)self;
    sprintf(out_label, "%s", item->value == 0 ? "Main" : "Guest");
}

static void formatSessionTimer(void *self, char *out_label)
{
    ListItem *item = (ListItem *)self;
    if (item->value == 0)
        sprintf(out_label, "Off");
    else
        sprintf(out_label, "%d min", item->value * TIMER_STEP);
}

static void renderPickProfile(List *list)
{
    renderBase();
    theme_renderHeader(screen, "Start Kids Mode", false);
    theme_renderHeaderBattery(screen, batteryPercentage());
    theme_renderList(screen, list);
    theme_renderFooter(screen);
    FooterHint hints[] = {{resource_getSurface(BUTTON_A), "START"},
                          {resource_getSurface(BUTTON_B), "CANCEL"},
                          {footerIconX(), "HELP"},
                          {NULL, "INFO", true}};
    renderFooterHints(hints, footerShowsInfo(list) ? 4 : 3);
}

// Before Kids Mode starts (Veuks): how to get out of it again. The PIN
// setup says it too, but only the first time. On by default; "Reminder" in
// the parent menu's Other options turns it off (zazzagone: on Start Kids Mode, A on the row
// started Kids Mode instead), kept as a file next to Kids Mode's other state
// so it outlives the app's updates.
#define NO_START_REMINDER_FILE "/mnt/SDCARD/Saves/KidsMode/no_start_reminder"

static bool startReminderEnabled(void)
{
    return access(NO_START_REMINDER_FILE, F_OK) != 0;
}

static void onStartReminderToggle(void *self)
{
    if (((ListItem *)self)->value) {
        remove(NO_START_REMINDER_FILE);
        return;
    }
    mkdir("/mnt/SDCARD/Saves/KidsMode", 0777);
    FILE *fp = fopen(NO_START_REMINDER_FILE, "w");
    if (fp != NULL)
        fclose(fp);
}

// Start Kids Mode's answer for kid_mode_loop.sh: the profile and the
// session's minutes (0: no timer)
static void writeStartResult(List *list)
{
    char minutes_str[16];
    snprintf(minutes_str, sizeof(minutes_str), "%d",
             list->items[1].value * TIMER_STEP);
    writeResult("PROFILE", list->items[0].value == 0 ? "Main" : "Guest",
                minutes_str);
}

static void renderConfirmStart(List *list)
{
    renderPickProfile(list);
    theme_renderDialog(screen, "Start Kids Mode",
                       "To leave Kids Mode later:\n"
                       "in the carousel, hold SELECT+START\n"
                       "for 3 seconds, enter the PIN,\n"
                       "then choose Exit Kids Mode.",
                       true);
}

static void flip(void)
{
    SDL_BlitSurface(screen, NULL, video, NULL);
    SDL_Flip(video);
    // The Miyoo framebuffer has two pages. A previous FFplay audio screen is
    // drawn in panel-native orientation and can otherwise resurface inverted
    // on a later page change. Prime both pages with the first complete kidui
    // frame instead of flipping FFplay's surface while it is being destroyed.
    // Two identical kidui frames are safe and visually indistinguishable.
    static bool framebuffer_primed = false;
    if (!framebuffer_primed) {
        SDL_BlitSurface(screen, NULL, video, NULL);
        SDL_Flip(video);
        framebuffer_primed = true;
    }
#ifdef KIDUI_SCREENSHOT_DIR
    // Dev/preview builds only (never defined on device): dump every
    // rendered frame so screens can be inspected without hardware
    static int frame_no = 0;
    char shot_path[512];
    snprintf(shot_path, sizeof(shot_path), KIDUI_SCREENSHOT_DIR "/frame%03d.bmp",
             ++frame_no);
    SDL_SaveBMP(screen, shot_path);
#endif
}

static SDL_Surface *copyScreenSurface(void)
{
    SDL_Surface *copy = SDL_CreateRGBSurface(
        SDL_SWSURFACE, g_display.width, g_display.height, 32,
        0x00FF0000, 0x0000FF00, 0x000000FF, 0xFF000000);
    if (copy != NULL)
        SDL_BlitSurface(screen, NULL, copy, NULL);
    return copy;
}

static void blitMovingRegion(SDL_Surface *frame, SDL_Rect region, int offset)
{
    if (frame == NULL)
        return;
    int src_y = region.y;
    int dst_y = region.y + offset;
    int height = region.h;
    int bottom = region.y + region.h;
    if (dst_y < region.y) {
        int cut = region.y - dst_y;
        src_y += cut;
        height -= cut;
        dst_y = region.y;
    }
    if (dst_y + height > bottom)
        height = bottom - dst_y;
    if (height <= 0)
        return;
    SDL_Rect src = {region.x, src_y, region.w, height};
    SDL_Rect dst = {region.x, dst_y, region.w, height};
    SDL_BlitSurface(frame, &src, screen, &dst);
}

static bool switchFloor(ContentFloor target, int remaining)
{
    if (target == current_floor)
        return games_count > 0;
    if (current_floor == FLOOR_VIDEOS)
        rememberCurrentVideoFolder();
    rememberSelection();
    int direction = target == FLOOR_VIDEOS ? 1 : -1;

    // Render each floor only once. The animation then moves cached pixels,
    // avoiding font, image and theme work on every frame (far smoother on
    // the Miyoo's small CPU).
    SDL_Surface *old_frame = NULL;
    if (games_count > 0) {
        content_offset_y = 0;
        renderCarousel(remaining);
        old_frame = copyScreenSurface();
    }
    current_floor = target;
    writeFloorState();
    writeFolderState();
    loadCurrentFloor();
    writeFolderState(); // loadVideos may have skipped a single category root
    rememberSelection();
    writeSelectionState();
    if (games_count == 0) {
        content_offset_y = 0;
        if (old_frame != NULL)
            SDL_FreeSurface(old_frame);
        dirty = true;
        return false;
    }

    content_offset_y = 0;
    renderCarousel(remaining);
    SDL_Surface *new_frame = copyScreenSurface();

    // A third cached frame contains only fixed chrome: moving the content
    // far outside the viewport leaves arrows, timer and footer in place.
    content_offset_y = g_display.height * 2;
    renderCarousel(remaining);
    SDL_Surface *chrome_frame = copyScreenSurface();
    content_offset_y = 0;

    if (new_frame == NULL || chrome_frame == NULL) {
        if (old_frame != NULL)
            SDL_FreeSurface(old_frame);
        if (new_frame != NULL)
            SDL_FreeSurface(new_frame);
        if (chrome_frame != NULL)
            SDL_FreeSurface(chrome_frame);
        dirty = true;
        return true;
    }

    SDL_Rect region = {(int)(45.0 * g_scale), (int)(55.0 * g_scale),
                       g_display.width - (int)(90.0 * g_scale),
                       (int)(365.0 * g_scale)};
    if (region.y + region.h > g_display.height)
        region.h = g_display.height - region.y;
    // Eight short steps stay visibly smooth while avoiding the sluggish
    // pause of the original longer transition on Miyoo hardware.
    const int frames = 8;
    for (int i = 1; i <= frames; i++) {
        int progress = region.h * i / frames;
        SDL_BlitSurface(chrome_frame, NULL, screen, NULL);
        blitMovingRegion(old_frame, region, direction * progress);
        blitMovingRegion(new_frame, region,
                         direction * (progress - region.h));
        flip();
        msleep(2);
    }
    if (old_frame != NULL)
        SDL_FreeSurface(old_frame);
    SDL_FreeSurface(new_frame);
    SDL_FreeSurface(chrome_frame);
    dirty = true;
    return true;
}

int main(int argc, char *argv[])
{
    // Duration probes are intentionally fire-and-forget. Do not retain a
    // zombie process after a cover's duration has been cached.
    signal(SIGCHLD, SIG_IGN);
    loadRuntimePaths();
    bool set_pin_mode = false;
    bool menu_mode = false;
    bool pick_timer_mode = false;
    bool pick_profile_mode = false;
    bool picker_no_off = false;
    bool start_on_pin = false;
    ParentMenuRow menu_row = MENU_UNLOCK;
    int menu_timer_minutes = 0;
    int menu_remaining = -1;
    int menu_lock_floor = 0;
    int menu_allow_save_states = 0;
    char menu_switch_profile[16] = "";
    char current_profile[16] = "Main";
    int main_profile_available = 1;
    int guest_profile_available = 1;
    char pin_title[STR_MAX] = "";
    char select_rompath[STR_MAX] = "";

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--set-pin") == 0)
            set_pin_mode = true;
        else if (strcmp(argv[i], "--parent-menu") == 0)
            menu_mode = true;
        else if (strcmp(argv[i], "--menu-row") == 0 && i + 1 < argc)
            menu_row = parentMenu_rowFromName(argv[++i]);
        else if (strcmp(argv[i], "--pick-timer") == 0)
            pick_timer_mode = true;
        else if (strcmp(argv[i], "--pick-profile") == 0)
            pick_profile_mode = true;
        else if (strcmp(argv[i], "--current-profile") == 0 && i + 1 < argc)
            strncpy(current_profile, argv[++i], sizeof(current_profile) - 1);
        else if (strcmp(argv[i], "--main-available") == 0 && i + 1 < argc)
            main_profile_available = atoi(argv[++i]) != 0;
        else if (strcmp(argv[i], "--guest-available") == 0 && i + 1 < argc)
            guest_profile_available = atoi(argv[++i]) != 0;
        else if (strcmp(argv[i], "--no-off") == 0)
            picker_no_off = true;
        else if (strcmp(argv[i], "--start-pin") == 0)
            start_on_pin = true;
        else if (strcmp(argv[i], "--notice") == 0 && i + 1 < argc)
            strncpy(pin_notice, argv[++i], STR_MAX - 1);
        else if (strcmp(argv[i], "--timer") == 0 && i + 1 < argc)
            menu_timer_minutes = atoi(argv[++i]);
        else if (strcmp(argv[i], "--remaining") == 0 && i + 1 < argc)
            menu_remaining = atoi(argv[++i]);
        else if (strcmp(argv[i], "--lock-floor") == 0 && i + 1 < argc)
            menu_lock_floor = atoi(argv[++i]);
        else if (strcmp(argv[i], "--allow-save-states") == 0 && i + 1 < argc)
            menu_allow_save_states = atoi(argv[++i]) != 0;
        else if (strcmp(argv[i], "--switch-profile") == 0 && i + 1 < argc)
            strncpy(menu_switch_profile, argv[++i],
                    sizeof(menu_switch_profile) - 1);
        else if (strcmp(argv[i], "--show-stories") == 0 && i + 1 < argc)
            show_stories = atoi(argv[++i]) != 0;
        else if (strcmp(argv[i], "--show-movies") == 0 && i + 1 < argc)
            show_movies = atoi(argv[++i]) != 0;
        else if (strcmp(argv[i], "--show-series") == 0 && i + 1 < argc)
            show_series = atoi(argv[++i]) != 0;
        else if (strcmp(argv[i], "--show-music") == 0 && i + 1 < argc)
            show_music = atoi(argv[++i]) != 0;
        else if (strcmp(argv[i], "--show-cartoons") == 0 && i + 1 < argc)
            show_cartoons = atoi(argv[++i]) != 0;
        else if (strcmp(argv[i], "--floor-locked") == 0)
            floor_locked = true;
        else if (strcmp(argv[i], "--select") == 0 && i + 1 < argc)
            strncpy(select_rompath, argv[++i], STR_MAX - 1);
        else if (strcmp(argv[i], "--game-select") == 0 && i + 1 < argc)
            strncpy(game_select_path, argv[++i], STR_MAX - 1);
        else if (strcmp(argv[i], "--video-select") == 0 && i + 1 < argc)
            strncpy(video_select_path, argv[++i], STR_MAX - 1);
        else if (strcmp(argv[i], "--last-game") == 0 && i + 1 < argc)
            strncpy(last_game_path, argv[++i], STR_MAX - 1);
        else if (strcmp(argv[i], "--folder") == 0 && i + 1 < argc)
            strncpy(current_folder, argv[++i], STR_MAX - 1);
        else if (strcmp(argv[i], "--floor") == 0 && i + 1 < argc)
            current_floor = strcasecmp(argv[++i], "VIDEOS") == 0
                                ? FLOOR_VIDEOS
                                : FLOOR_GAMES;
        else if ((strcmp(argv[i], "-t") == 0 ||
                  strcmp(argv[i], "--title") == 0) &&
                 i + 1 < argc)
            strncpy(pin_title, argv[++i], STR_MAX - 1);
    }

    if (menu_timer_minutes < 0)
        menu_timer_minutes = 0;
    if (menu_timer_minutes > TIMER_MAX)
        menu_timer_minutes = TIMER_MAX;

    signal(SIGINT, sigHandler);
    signal(SIGTERM, sigHandler);

    log_setName("kidui");
    remove(RESULT_FILE); // no stale results from a previous run

    if (!SDL_InitDefault())
        return 1;
    // SDL 1.2 does not generate held-key events unless repetition is enabled.
    // Repeats are accepted below for LEFT/RIGHT timer values and horizontal
    // navigation on both carousels. PIN entry and ordinary menus still
    // require individual presses.
    // A single, steady repeat speed keeps long media lists and timer values
    // quick to browse without the abrupt jumps of staged acceleration.
    SDL_EnableKeyRepeat(350, 50);
    writeFloorState();
    writePlayerAccent();
    // Tweaks > Look and feel > Notes under the list: the parent menu and
    // the other lists follow it, as Tweaks and the prompt do; off, SELECT
    // shows the note (Amiga500)
    theme_listSetNoteBox(!config_flag_get(".tweaksNoteBoxOff"));

    Screen active_screen = SCREEN_CAROUSEL;
    int remaining = -1;

    // Parent menu list (native Onion list component)
    // The rows in ParentMenuRow's order (parent_menu.h)
    List menu_list = list_create(MENU_ROWS, LIST_SMALL);
    // SELECT on an item: its note (as in Tweaks), SELECT, A or B hides it
    list_addItemWithInfoNote(&menu_list,
                             (ListItem){.label = "Exit Kids Mode",
                                        .item_type = ACTION},
                             "Restore RedOnion and go back to\n"
                             "its normal interface.");
    if (strcmp(menu_switch_profile, "Main") == 0)
        list_addItemWithInfoNote(&menu_list,
                                 (ListItem){.label = "Switch to Main profile",
                                            .item_type = ACTION},
                                 "Kids Mode goes on with the Main\n"
                                 "profile's games and saves.");
    else if (strcmp(menu_switch_profile, "Guest") == 0)
        list_addItemWithInfoNote(&menu_list,
                                 (ListItem){.label = "Switch to Guest profile",
                                            .item_type = ACTION},
                                 "Kids Mode goes on with the Guest\n"
                                 "profile's games and saves.");
    else
        list_addItemWithInfoNote(&menu_list,
                                 (ListItem){.label = "Profile switch unavailable",
                                            .item_type = ACTION,
                                            .disabled = true},
                                 "The other profile's folder is missing\n"
                                 "(Saves/GuestProfile or MainProfile).");
    list_addItemWithInfoNote(&menu_list,
                             (ListItem){.label = "Add play time",
                                        .item_type = MULTIVALUE,
                                        .value_min = 0,
                                        .value_max = TIMER_MAX / TIMER_STEP,
                                        .value = 1,
                                        .value_formatter = formatAddMinutes},
                             "LEFT/RIGHT picks the minutes, A adds\n"
                             "them to this session.\n"
                             "Off: no time limit for the rest\n"
                             "of the session.");
    list_addItemWithInfoNote(&menu_list,
                             (ListItem){.label = "Carousel settings...",
                                        .item_type = ACTION},
                             "What the carousel shows: games,\n"
                             "media or both, and which media\n"
                             "folders.");
    list_addItemWithInfoNote(&menu_list,
                             (ListItem){.label = "Other options...",
                                        .item_type = ACTION},
                             "Save/load states, video overlay\n"
                             "and the reminder before Kids Mode\n"
                             "starts.");

    if (!menu_list.items[menu_row].disabled)
        menu_list.active_pos = menu_row;

    List other_options_list = list_create(3, LIST_SMALL);
    list_addItemWithInfoNote(&other_options_list,
                             (ListItem){.label = "Save/load states",
                                        .item_type = TOGGLE,
                                        .value = menu_allow_save_states,
                                        .action = onSaveStatesToggle},
                             "Let the child use RetroArch's save\n"
                             "and load state hotkeys in games,\n"
                             "or keep them locked.");
    list_addItemWithInfoNote(&other_options_list,
                             (ListItem){.label = "Video overlay",
                                        .item_type = MULTIVALUE,
                                        .value_min = VIDEO_OVERLAY_OFF,
                                        .value_max = VIDEO_OVERLAY_SCANLINES,
                                        .value = videoOverlayChoice(),
                                        .value_formatter = formatVideoOverlay,
                                        .action = onVideoOverlayChange},
                             "A screen effect over videos: an LCD\n"
                             "grid or scanlines. Not over games\n"
                             "or music. Off by default.");
    list_addItemWithInfoNote(&other_options_list,
                             (ListItem){.label = "Reminder",
                                        .item_type = TOGGLE,
                                        .value = startReminderEnabled() ? 1 : 0,
                                        .action = onStartReminderToggle},
                             "Before Kids Mode starts, a message\n"
                             "says how to leave it again.\n"
                             "Off: Kids Mode starts without it.");

    List carousel_settings_list = list_create(2, LIST_SMALL);
    list_addItemWithInfoNote(&carousel_settings_list,
                             (ListItem){.label = "Content access",
                                        .item_type = MULTIVALUE,
                                        .value_min = 0,
                                        .value_max = 2,
                                        .value = menu_lock_floor >= 0 &&
                                                         menu_lock_floor <= 2
                                                     ? menu_lock_floor
                                                     : 0,
                                        .value_formatter = formatCarouselFloors,
                                        .action = onLockFloorToggle},
                             "Which floors the child can reach\n"
                             "with UP/DOWN: Games&Media,\n"
                             "Games only or Media only.");
    list_addItemWithInfoNote(&carousel_settings_list,
                             (ListItem){.label = "Media folders...",
                                        .item_type = ACTION},
                             "Show or hide Movies, Music,\n"
                             "Cartoons, Series and Stories.");
    // The note open (SCREEN_INFO): its list and the screen under it
    List *info_list = NULL;
    Screen info_return = SCREEN_MENU;

    // Every row with a note, as in Tweaks (Amiga500)
    List category_list = list_create(5, LIST_SMALL);
    list_addItemWithInfoNote(&category_list,
                             (ListItem){.label = "Movies",
                                        .item_type = TOGGLE,
                                        .value = show_movies ? 1 : 0,
                                        .action = onMoviesToggle},
                             "The Movies folder on the media\n"
                             "floor: on, the child sees it; off,\n"
                             "it is hidden. Its files stay.");
    list_addItemWithInfoNote(&category_list,
                             (ListItem){.label = "Music",
                                        .item_type = TOGGLE,
                                        .value = show_music ? 1 : 0,
                                        .action = onMusicToggle},
                             "The Music folder on the media\n"
                             "floor: on, the child sees it; off,\n"
                             "it is hidden. Its files stay.");
    list_addItemWithInfoNote(&category_list,
                             (ListItem){.label = "Cartoons",
                                        .item_type = TOGGLE,
                                        .value = show_cartoons ? 1 : 0,
                                        .action = onCartoonsToggle},
                             "The Cartoons folder on the media\n"
                             "floor: on, the child sees it; off,\n"
                             "it is hidden. Its files stay.");
    list_addItemWithInfoNote(&category_list,
                             (ListItem){.label = "Series",
                                        .item_type = TOGGLE,
                                        .value = show_series ? 1 : 0,
                                        .action = onSeriesToggle},
                             "The Series folder on the media\n"
                             "floor: on, the child sees it; off,\n"
                             "it is hidden. Its files stay.");
    list_addItemWithInfoNote(&category_list,
                             (ListItem){.label = "Stories",
                                        .item_type = TOGGLE,
                                        .value = show_stories ? 1 : 0,
                                        .action = onStoriesToggle},
                             "The Stories folder on the media\n"
                             "floor: on, the child sees it; off,\n"
                             "it is hidden. Its files stay.");

    // Start Kids Mode: every row with a note, as in Tweaks (Amiga500)
    List profile_list = list_create(2, LIST_SMALL);
    list_addItemWithInfoNote(&profile_list,
                             (ListItem){.label = "Profile",
                                        .item_type = MULTIVALUE,
                                        .value_min = main_profile_available ? 0 : 1,
                                        .value_max = guest_profile_available ? 1 : 0,
                                        .value = strcmp(current_profile, "Guest") == 0 ? 1 : 0,
                                        .value_formatter = formatProfile},
                             "Whose games and saves Kids Mode\n"
                             "uses: the Main profile's or the\n"
                             "Guest profile's.");
    list_addItemWithInfoNote(&profile_list,
                             (ListItem){.label = "Play timer",
                                        .item_type = MULTIVALUE,
                                        .value_min = 0,
                                        .value_max = TIMER_MAX / TIMER_STEP,
                                        .value = 0,
                                        .value_formatter = formatSessionTimer},
                             "How long the child can play in\n"
                             "this session. Off: no limit. The\n"
                             "parent menu can add time later.");

    if (set_pin_mode) {
        active_screen = SCREEN_PIN;
    }
    else if (menu_mode) {
        active_screen = SCREEN_MENU;
        remaining = menu_remaining;
    }
    else if (pick_timer_mode) {
        active_screen = SCREEN_PICKTIMER;
        // Arm flow defaults to no timer; add-time flow starts at one step
        menu_timer_minutes = picker_no_off ? TIMER_STEP : 0;
        if (strlen(pin_title) == 0)
            strncpy(pin_title, "Play timer", STR_MAX - 1);
        if (picker_no_off)
            remaining = readRemaining();
    }
    else if (pick_profile_mode) {
        active_screen = SCREEN_PICKPROFILE;
    }
    else {
        loadPersistedFolderSelections();
        loadLastMediaSelections();
        if (select_rompath[0] != '\0')
            snprintf(current_floor == FLOOR_GAMES ? game_select_path
                                                  : video_select_path,
                     STR_MAX, "%s", select_rompath);
        if (current_floor == FLOOR_VIDEOS && video_select_path[0] != '\0')
            rememberFolderInMemory(folderBrowsePath(), video_select_path,
                                   false);
        loadCurrentFloor();

        // An empty floor must not prevent Kids Mode from opening when the
        // other floor contains usable content. Respect an explicit parent
        // lock, but otherwise start directly on the non-empty floor.
        if (games_count == 0 && !floor_locked) {
            ContentFloor requested_floor = current_floor;
            current_floor = current_floor == FLOOR_GAMES
                                ? FLOOR_VIDEOS
                                : FLOOR_GAMES;
            loadCurrentFloor();
            if (games_count == 0) {
                current_floor = requested_floor;
                loadCurrentFloor();
            }
        }

        fprintf(stderr, "kidui: loaded %d entries on %s floor\n",
                games_count,
                current_floor == FLOOR_VIDEOS ? "VIDEOS" : "GAMES");
        rememberSelection();
        writeSelectionState();
        writeFolderState();
        remaining = readRemaining();
        if (remaining == 0)
            active_screen = SCREEN_TIMESUP;
        else if (games_count == 0)
            active_screen = SCREEN_EMPTY;
        // Wrong-PIN retry: reopen straight on the PIN screen (B backs out
        // to the kid screen decided above)
        if (start_on_pin)
            active_screen = SCREEN_PIN;
    }

    if (strlen(pin_title) == 0)
        strncpy(pin_title, "Enter PIN", STR_MAX - 1);

    int exit_code = 1;
    dirty = true;
    uint32_t menu_shown_at = 0;   // parent_menu.h
    uint32_t exit_note_until = 0; // parent_menu.h
    uint32_t hold_started = 0;
    uint32_t last_hold_ms = 0;
    uint32_t pin_last_input = SDL_GetTicks();
    uint32_t last_remaining_poll = SDL_GetTicks();
    uint32_t last_charging_poll = 0;
    long timesup_since = remaining == 0 ? ensureTimesUpSince() : 0;
    carousel_battery_charging = batteryIsChargingFast();
    carousel_battery_percentage = batteryPercentageFast();

    while (!quit) {
        SDLKey changed_key = SDLK_UNKNOWN;
        uint32_t ticks = SDL_GetTicks();
        if (ticks - last_charging_poll >= 2000) {
            last_charging_poll = ticks;
            bool charging = batteryIsChargingFast();
            int percentage = batteryPercentageFast();
            if (charging != carousel_battery_charging ||
                percentage != carousel_battery_percentage) {
                carousel_battery_charging = charging;
                carousel_battery_percentage = percentage;
                if (active_screen == SCREEN_CAROUSEL)
                    dirty = true;
            }
        }

        bool key_changed = updateKeystate(keystate, &quit, true, &changed_key);

        // Make the visual transition to Onion sleep immediate and uniform.
        // Only the PWM is changed here: no clear, render or framebuffer flip.
        // The POWER event itself continues untouched to Onion's keymon.
        if (key_changed && active_screen == SCREEN_CAROUSEL &&
            changed_key == SW_BTN_POWER &&
            keystate[changed_key] == PRESSED &&
            carousel_backlight_stage == 0) {
            long current = display_getBrightnessRaw();
            if (carousel_saved_brightness <= 0 && current > 0)
                carousel_saved_brightness = current;
            display_setBrightnessRaw(0);
            carousel_backlight_stage = 2;
            carousel_last_activity = ticks;
        }

        // While merely dimmed, any ordinary button restores the backlight.
        // Once fully black, only MENU does; POWER is handled separately by
        // Onion's Kids Mode keymon. The waking press is always swallowed so
        // it cannot also act on the carousel behind the dimmed display.
        if (key_changed && active_screen == SCREEN_CAROUSEL &&
            carousel_backlight_stage != 0 &&
            keystate[changed_key] == PRESSED &&
            changed_key != SW_BTN_POWER) {
            if (carousel_backlight_stage == 1 ||
                changed_key == SW_BTN_MENU) {
                restoreCarouselBacklight();
                carousel_last_activity = ticks;
            }
            keystate[changed_key] = RELEASED;
            key_changed = false;
        }
        if (key_changed && changed_key == SW_BTN_Y)
            dirty = true;
        bool timer_repeat_context =
            (active_screen == SCREEN_PICKTIMER ||
             (active_screen == SCREEN_PICKPROFILE &&
              profile_list.active_pos == 1) ||
             (active_screen == SCREEN_MENU &&
              menu_list.active_pos == MENU_ADDTIME));
        bool carousel_repeat_context = active_screen == SCREEN_CAROUSEL;
        bool timer_value_repeat =
            key_changed && keystate[changed_key] == REPEATING &&
            (changed_key == SW_BTN_LEFT || changed_key == SW_BTN_RIGHT) &&
            timer_repeat_context;
        bool carousel_navigation_repeat =
            key_changed && keystate[changed_key] == REPEATING &&
            (changed_key == SW_BTN_LEFT || changed_key == SW_BTN_RIGHT) &&
            carousel_repeat_context;
        if (key_changed &&
            (keystate[changed_key] == PRESSED || timer_value_repeat ||
             carousel_navigation_repeat)) {
            pin_last_input = ticks;
            if (active_screen == SCREEN_CAROUSEL)
                carousel_last_activity = ticks;
            if (exit_note_until != 0) { // any key takes the note away
                exit_note_until = 0;
                dirty = true;
            }

            if (active_screen == SCREEN_CAROUSEL && games_count > 0) {
                switch (changed_key) {
                case SW_BTN_RIGHT:
                    current = (current + 1) % games_count;
                    artwork_prefetch_direction = 1;
                    artwork_scroll_fast = carousel_navigation_repeat;
                    rememberSelection();
                    dirty = true;
                    break;
                case SW_BTN_LEFT:
                    current = (current + games_count - 1) % games_count;
                    artwork_prefetch_direction = -1;
                    artwork_scroll_fast = carousel_navigation_repeat;
                    rememberSelection();
                    dirty = true;
                    break;
                case SW_BTN_UP:
                    if (!floor_locked && current_floor == FLOOR_GAMES)
                        active_screen = switchFloor(FLOOR_VIDEOS, remaining)
                                            ? SCREEN_CAROUSEL
                                            : SCREEN_EMPTY;
                    break;
                case SW_BTN_DOWN:
                    if (!floor_locked && current_floor == FLOOR_VIDEOS)
                        active_screen = switchFloor(FLOOR_GAMES, remaining)
                                            ? SCREEN_CAROUSEL
                                            : SCREEN_EMPTY;
                    break;
                case SW_BTN_A:
                    if (current_floor == FLOOR_GAMES)
                        writeResult("LAUNCH", games[current].item.launch,
                                    games[current].item.rompath);
                    else if (games[current].is_folder) {
                        enterCurrentVideoFolder();
                        break;
                    }
                    else
                        writeResult("PLAY", games[current].item.rompath,
                                    games[current].item.imgpath);
                    exit_code = 0;
                    quit = true;
                    break;
                case SW_BTN_X:
                    if (!games[current].is_folder) {
                        active_screen = SCREEN_CONFIRM_RESTART;
                        dirty = true;
                    }
                    break;
                case SW_BTN_B:
                    if (current_floor == FLOOR_VIDEOS && canLeaveVideoFolder())
                        leaveCurrentVideoFolder();
                    else {
                        exit_note_until = exitNote_until(ticks);
                        dirty = true;
                    }
                    break;
                case SW_BTN_MENU:
                    // Carousel: MENU is intentionally ignored. Parent exit
                    // is only SELECT+START -> PIN -> parent menu.
                    break;
                default:
                    // Everything else is a no-op: no dead-ends for the kid
                    break;
                }
            }
            else if (active_screen == SCREEN_EMPTY) {
                if (changed_key == SW_BTN_B && current_floor == FLOOR_VIDEOS &&
                    canLeaveVideoFolder()) {
                    leaveCurrentVideoFolder();
                }
                else if (changed_key == SW_BTN_B) {
                    exit_note_until = exitNote_until(ticks);
                    dirty = true;
                }
                else if (!floor_locked && changed_key == SW_BTN_UP &&
                    current_floor == FLOOR_GAMES)
                    active_screen = switchFloor(FLOOR_VIDEOS, remaining)
                                        ? SCREEN_CAROUSEL
                                        : SCREEN_EMPTY;
                else if (!floor_locked && changed_key == SW_BTN_DOWN &&
                         current_floor == FLOOR_VIDEOS)
                    active_screen = switchFloor(FLOOR_GAMES, remaining)
                                        ? SCREEN_CAROUSEL
                                        : SCREEN_EMPTY;
            }
            else if (active_screen == SCREEN_CONFIRM_RESTART) {
                switch (changed_key) {
                case SW_BTN_A:
                    if (current_floor == FLOOR_GAMES)
                        writeResult("LAUNCH_FRESH", games[current].item.launch,
                                    games[current].item.rompath);
                    else
                        writeResult("RESTART", games[current].item.rompath,
                                    games[current].item.imgpath);
                    exit_code = 0;
                    quit = true;
                    break;
                case SW_BTN_B:
                    active_screen = SCREEN_CAROUSEL;
                    dirty = true;
                    break;
                default:
                    break;
                }
            }
            else if (active_screen == SCREEN_PICKTIMER) {
                switch (changed_key) {
                case SW_BTN_RIGHT:
                case SW_BTN_UP:
                    menu_timer_minutes += TIMER_STEP;
                    if (menu_timer_minutes > TIMER_MAX)
                        menu_timer_minutes = TIMER_MAX;
                    dirty = true;
                    break;
                case SW_BTN_LEFT:
                case SW_BTN_DOWN:
                    menu_timer_minutes -= TIMER_STEP;
                    if (menu_timer_minutes < (picker_no_off ? TIMER_STEP : 0))
                        menu_timer_minutes = picker_no_off ? TIMER_STEP : 0;
                    dirty = true;
                    break;
                case SW_BTN_A:
                case SW_BTN_START: {
                    char minutes_str[16];
                    snprintf(minutes_str, sizeof(minutes_str), "%d",
                             menu_timer_minutes);
                    writeResult("TIMER", minutes_str, NULL);
                    exit_code = 5;
                    quit = true;
                    break;
                }
                case SW_BTN_B:
                    if (picker_no_off) {
                        // add-time flow: B cancels
                        exit_code = 1;
                        quit = true;
                    }
                    else {
                        // arm flow: B = the default, no timer
                        writeResult("TIMER", "0", NULL);
                        exit_code = 5;
                        quit = true;
                    }
                    break;
                default:
                    break;
                }
            }
            else if (active_screen == SCREEN_PICKPROFILE) {
                switch (changed_key) {
                case SW_BTN_SELECT:
                    if (list_hasInfoNote(&profile_list)) {
                        info_list = &profile_list;
                        info_return = SCREEN_PICKPROFILE;
                        active_screen = SCREEN_INFO;
                        dirty = true;
                    }
                    break;
                case SW_BTN_UP:
                    list_keyUp(&profile_list, false);
                    dirty = true;
                    break;
                case SW_BTN_DOWN:
                    list_keyDown(&profile_list, false);
                    dirty = true;
                    break;
                case SW_BTN_LEFT:
                    if (list_keyLeft(&profile_list, false))
                        dirty = true;
                    break;
                case SW_BTN_RIGHT:
                    if (list_keyRight(&profile_list, false))
                        dirty = true;
                    break;
                case SW_BTN_A:
                case SW_BTN_START:
                    if (startReminderEnabled()) {
                        active_screen = SCREEN_CONFIRM_START;
                        dirty = true;
                        break;
                    }
                    writeStartResult(&profile_list);
                    exit_code = 5;
                    quit = true;
                    break;
                case SW_BTN_X:
                    help_page = 0;
                    help_return = SCREEN_PICKPROFILE;
                    active_screen = SCREEN_HELP;
                    dirty = true;
                    break;
                case SW_BTN_B:
                    exit_code = 1;
                    quit = true;
                    break;
                default:
                    break;
                }
            }
            else if (active_screen == SCREEN_CONFIRM_START) {
                switch (changed_key) {
                case SW_BTN_A:
                    writeStartResult(&profile_list);
                    exit_code = 5;
                    quit = true;
                    break;
                case SW_BTN_B:
                    active_screen = SCREEN_PICKPROFILE;
                    dirty = true;
                    break;
                default:
                    break;
                }
            }
            else if (active_screen == SCREEN_MENU) {
                switch (changed_key) {
                case SW_BTN_SELECT:
                    if (list_hasInfoNote(&menu_list)) {
                        info_list = &menu_list;
                        info_return = SCREEN_MENU;
                        active_screen = SCREEN_INFO;
                        dirty = true;
                    }
                    break;
                case SW_BTN_X:
                    // "X HELP" in the footer
                    help_page = 0;
                    help_return = SCREEN_MENU;
                    active_screen = SCREEN_HELP;
                    dirty = true;
                    break;
                case SW_BTN_UP:
                    list_keyUp(&menu_list, false);
                    dirty = true;
                    break;
                case SW_BTN_DOWN:
                    list_keyDown(&menu_list, false);
                    dirty = true;
                    break;
                case SW_BTN_LEFT:
                    // Value selector on the add-time row (Apps-menu style)
                    if (list_keyLeft(&menu_list, false))
                        dirty = true;
                    break;
                case SW_BTN_RIGHT:
                    if (list_keyRight(&menu_list, false))
                        dirty = true;
                    break;
                case SW_BTN_A:
                case SW_BTN_START:
                    if (parentMenu_tooSoon(ticks, menu_shown_at))
                        break;
                    if (menu_list.active_pos == MENU_UNLOCK) {
                        writeResult("MENU", "UNLOCK", NULL);
                        exit_code = 5;
                        quit = true;
                    }
                    else if (menu_list.active_pos == MENU_ADDTIME) {
                        int add_minutes =
                            menu_list.items[MENU_ADDTIME].value * TIMER_STEP;
                        if (add_minutes == 0) {
                            writeResult("MENU", "NOTIMER", NULL);
                        }
                        else {
                            char minutes_str[16];
                            snprintf(minutes_str, sizeof(minutes_str), "%d",
                                     add_minutes);
                            writeResult("MENU", "ADDTIME", minutes_str);
                        }
                        exit_code = 5;
                        quit = true;
                    }
                    else if (menu_list.active_pos == MENU_CAROUSEL_SETTINGS) {
                        active_screen = SCREEN_CAROUSEL_SETTINGS;
                        dirty = true;
                    }
                    else if (menu_list.active_pos == MENU_OTHER_OPTIONS) {
                        active_screen = SCREEN_OTHER_OPTIONS;
                        dirty = true;
                    }
                    else if (menu_list.active_pos == MENU_SWITCHPROFILE &&
                             menu_switch_profile[0] != '\0') {
                        writeResult("MENU", "SWITCHPROFILE",
                                    menu_switch_profile);
                        exit_code = 5;
                        quit = true;
                    }
                    break;
                case SW_BTN_B:
                    exit_code = 1;
                    quit = true;
                    break;
                default:
                    break;
                }
            }
            else if (active_screen == SCREEN_HELP) {
                // LEFT/RIGHT: the previous or next page. A (OK) or B (BACK):
                // back to the screen the help was opened from.
                if (changed_key == SW_BTN_RIGHT) {
                    help_page = (help_page + 1) % HELP_PAGES;
                    dirty = true;
                }
                else if (changed_key == SW_BTN_LEFT) {
                    help_page = (help_page + HELP_PAGES - 1) % HELP_PAGES;
                    dirty = true;
                }
                else if (changed_key == SW_BTN_A || changed_key == SW_BTN_B) {
                    active_screen = help_return;
                    dirty = true;
                }
            }
            else if (active_screen == SCREEN_INFO) {
                // SELECT again, A or B: back to the list (as in Tweaks)
                if (changed_key == SW_BTN_SELECT || changed_key == SW_BTN_A ||
                    changed_key == SW_BTN_B) {
                    active_screen = info_return;
                    dirty = true;
                }
            }
            else if (active_screen == SCREEN_CAROUSEL_SETTINGS) {
                switch (changed_key) {
                case SW_BTN_SELECT:
                    if (list_hasInfoNote(&carousel_settings_list)) {
                        info_list = &carousel_settings_list;
                        info_return = SCREEN_CAROUSEL_SETTINGS;
                        active_screen = SCREEN_INFO;
                        dirty = true;
                    }
                    break;
                case SW_BTN_UP:
                    list_keyUp(&carousel_settings_list, false);
                    dirty = true;
                    break;
                case SW_BTN_DOWN:
                    list_keyDown(&carousel_settings_list, false);
                    dirty = true;
                    break;
                case SW_BTN_LEFT:
                    if (list_keyLeft(&carousel_settings_list, false))
                        dirty = true;
                    break;
                case SW_BTN_RIGHT:
                    if (list_keyRight(&carousel_settings_list, false))
                        dirty = true;
                    break;
                case SW_BTN_A:
                case SW_BTN_START:
                    if (carousel_settings_list.active_pos == CAROUSEL_CATEGORIES)
                        active_screen = SCREEN_CATEGORIES;
                    else
                        list_activateItem(&carousel_settings_list);
                    dirty = true;
                    break;
                case SW_BTN_B:
                    active_screen = SCREEN_MENU;
                    dirty = true;
                    break;
                default:
                    break;
                }
            }
            else if (active_screen == SCREEN_OTHER_OPTIONS) {
                switch (changed_key) {
                case SW_BTN_SELECT:
                    if (list_hasInfoNote(&other_options_list)) {
                        info_list = &other_options_list;
                        info_return = SCREEN_OTHER_OPTIONS;
                        active_screen = SCREEN_INFO;
                        dirty = true;
                    }
                    break;
                case SW_BTN_UP:
                    list_keyUp(&other_options_list, false);
                    dirty = true;
                    break;
                case SW_BTN_DOWN:
                    list_keyDown(&other_options_list, false);
                    dirty = true;
                    break;
                case SW_BTN_LEFT:
                    if (list_keyLeft(&other_options_list, false))
                        dirty = true;
                    break;
                case SW_BTN_RIGHT:
                    if (list_keyRight(&other_options_list, false))
                        dirty = true;
                    break;
                case SW_BTN_A:
                case SW_BTN_START:
                    list_activateItem(&other_options_list);
                    dirty = true;
                    break;
                case SW_BTN_B:
                    active_screen = SCREEN_MENU;
                    dirty = true;
                    break;
                default:
                    break;
                }
            }
            else if (active_screen == SCREEN_CATEGORIES) {
                switch (changed_key) {
                case SW_BTN_SELECT:
                    if (list_hasInfoNote(&category_list)) {
                        info_list = &category_list;
                        info_return = SCREEN_CATEGORIES;
                        active_screen = SCREEN_INFO;
                        dirty = true;
                    }
                    break;
                case SW_BTN_UP:
                    list_keyUp(&category_list, false);
                    dirty = true;
                    break;
                case SW_BTN_DOWN:
                    list_keyDown(&category_list, false);
                    dirty = true;
                    break;
                case SW_BTN_LEFT:
                    if (list_keyLeft(&category_list, false))
                        dirty = true;
                    break;
                case SW_BTN_RIGHT:
                    if (list_keyRight(&category_list, false))
                        dirty = true;
                    break;
                case SW_BTN_A:
                case SW_BTN_START:
                    list_activateItem(&category_list);
                    dirty = true;
                    break;
                case SW_BTN_B:
                    active_screen = SCREEN_CAROUSEL_SETTINGS;
                    dirty = true;
                    break;
                default:
                    break;
                }
            }
            else if (active_screen == SCREEN_PIN) {
                switch (changed_key) {
                case SW_BTN_UP:
                    pin_digits[pin_cursor] = (pin_digits[pin_cursor] + 1) % 10;
                    dirty = true;
                    break;
                case SW_BTN_DOWN:
                    pin_digits[pin_cursor] = (pin_digits[pin_cursor] + 9) % 10;
                    dirty = true;
                    break;
                case SW_BTN_RIGHT:
                    pin_cursor = (pin_cursor + 1) % PIN_LEN;
                    dirty = true;
                    break;
                case SW_BTN_LEFT:
                    pin_cursor = (pin_cursor + PIN_LEN - 1) % PIN_LEN;
                    dirty = true;
                    break;
                case SW_BTN_A:
                case SW_BTN_START: {
                    // A confirms, like everywhere else in Onion (START kept
                    // as a silent alias for old muscle memory)
                    char pin_str[8];
                    snprintf(pin_str, sizeof(pin_str), "%d%d%d%d",
                             pin_digits[0], pin_digits[1], pin_digits[2],
                             pin_digits[3]);
                    writeResult("PIN", pin_str, NULL);
                    exit_code = 3;
                    quit = true;
                    break;
                }
                case SW_BTN_B:
                    if (set_pin_mode) {
                        exit_code = 1;
                        quit = true;
                    }
                    else {
                        active_screen = remaining == 0    ? SCREEN_TIMESUP
                                        : games_count > 0 ? SCREEN_CAROUSEL
                                                          : SCREEN_EMPTY;
                        pin_digits[0] = pin_digits[1] = pin_digits[2] =
                            pin_digits[3] = 0;
                        pin_cursor = 0;
                        pin_notice[0] = '\0';
                        dirty = true;
                    }
                    break;
                default:
                    break;
                }
            }
        }

        // SELECT+START held: parent unlock gesture (any kid-facing screen)
        if (!set_pin_mode && !menu_mode && !pick_timer_mode &&
            !pick_profile_mode &&
            active_screen != SCREEN_PIN) {
            bool combo_held = keystate[SW_BTN_SELECT] != RELEASED &&
                              keystate[SW_BTN_START] != RELEASED;
            if (combo_held) {
                if (hold_started == 0)
                    hold_started = ticks;
                uint32_t held_ms = ticks - hold_started;
                if (held_ms >= UNLOCK_HOLD_MS) {
                    active_screen = SCREEN_PIN;
                    pin_digits[0] = pin_digits[1] = pin_digits[2] =
                        pin_digits[3] = 0;
                    pin_cursor = 0;
                    hold_started = 0;
                    last_hold_ms = 0;
                    pin_last_input = ticks;
                }
                if (held_ms - last_hold_ms > 40) {
                    last_hold_ms = held_ms;
                    dirty = true;
                }
            }
            else if (hold_started != 0) {
                hold_started = 0;
                last_hold_ms = 0;
                dirty = true;
            }
        }

        // PIN screen idle timeout back to the kid screen (not in set-pin mode)
        if (!set_pin_mode && active_screen == SCREEN_PIN &&
            ticks - pin_last_input > PIN_IDLE_TIMEOUT_MS) {
            active_screen = remaining == 0    ? SCREEN_TIMESUP
                            : games_count > 0 ? SCREEN_CAROUSEL
                                              : SCREEN_EMPTY;
            pin_digits[0] = pin_digits[1] = pin_digits[2] = pin_digits[3] = 0;
            pin_cursor = 0;
            pin_notice[0] = '\0';
            dirty = true;
        }

        // Poll the play-timer file and switch screens on expiry/refill
        if (!set_pin_mode && !menu_mode && !pick_timer_mode &&
            !pick_profile_mode &&
            ticks - last_remaining_poll > REMAINING_POLL_MS) {
            last_remaining_poll = ticks;
            int prev_remaining = remaining;
            remaining = readRemaining();

            if (active_screen != SCREEN_PIN) {
                if (remaining == 0 && active_screen != SCREEN_TIMESUP) {
                    active_screen = SCREEN_TIMESUP;
                    dirty = true;
                }
                else if (remaining != 0 && active_screen == SCREEN_TIMESUP) {
                    active_screen =
                        games_count > 0 ? SCREEN_CAROUSEL : SCREEN_EMPTY;
                    dirty = true;
                }
            }

            // Redraw the chip when the displayed minute count changes
            if (active_screen == SCREEN_CAROUSEL &&
                (prev_remaining + 59) / 60 != (remaining + 59) / 60)
                dirty = true;
        }

        // Video durations: one probe at a time, for a video kept selected
        // (duration_probe.h); the card is redrawn once it is known.
        if (serviceVideoDurationProbe(ticks) && active_screen == SCREEN_CAROUSEL)
            dirty = true;

        // Parent screens run in their own kidui process. Keep observing the
        // shared timer there as well, otherwise entering the menu just before
        // zero could postpone the absolute power-off deadline indefinitely.
        if ((menu_mode || (pick_timer_mode && picker_no_off)) &&
            ticks - last_remaining_poll > REMAINING_POLL_MS) {
            last_remaining_poll = ticks;
            int previous = remaining;
            remaining = readRemaining();
            if (menu_mode) {
                menu_remaining = remaining;
                if ((previous + 59) / 60 != (remaining + 59) / 60)
                    dirty = true;
            }
        }

        // Five minutes after the timer reaches zero, power off regardless of
        // button activity or navigation through PIN/parent screens. Selecting
        // OFF or adding time exits this UI first; the shell then removes the
        // deadline together with the expired timer state.
        if (!quit && remaining == 0) {
            if (timesup_since == 0)
                timesup_since = ensureTimesUpSince();
            long now = (long)time(NULL);
            if (now >= timesup_since + TIMESUP_OFF_SECONDS) {
                writeResult("POWEROFF", NULL, NULL);
                exit_code = 7;
                quit = true;
            }
        }
        else if (remaining != 0) {
            timesup_since = 0;
        }

        if (selection_state_dirty &&
            ticks - selection_changed_at >= SELECTION_WRITE_DELAY_MS)
            writeSelectionState();

        updateCarouselDimmer(ticks, active_screen == SCREEN_CAROUSEL);

        if (exitNote_ended(ticks, exit_note_until)) {
            exit_note_until = 0;
            dirty = true;
        }

        if (quit)
            break;

        if (dirty) {
            switch (active_screen) {
            case SCREEN_CAROUSEL:
                renderCarousel(remaining);
                break;
            case SCREEN_EMPTY:
                renderEmpty();
                break;
            case SCREEN_PIN:
                renderPin(pin_title, set_pin_mode);
                break;
            case SCREEN_TIMESUP:
                renderTimesUp();
                break;
            case SCREEN_MENU:
                renderMenu(&menu_list, menu_remaining);
                break;
            case SCREEN_CATEGORIES:
                renderSettingsList(&category_list, "Visible media folders");
                break;
            case SCREEN_CAROUSEL_SETTINGS:
                renderSettingsList(&carousel_settings_list, "Carousel settings");
                break;
            case SCREEN_OTHER_OPTIONS:
                renderSettingsList(&other_options_list, "Other options");
                break;
            case SCREEN_HELP:
                renderHelp(help_page);
                break;
            case SCREEN_PICKTIMER:
                renderPickTimer(pin_title, menu_timer_minutes, picker_no_off);
                break;
            case SCREEN_PICKPROFILE:
                renderPickProfile(&profile_list);
                break;
            case SCREEN_CONFIRM_RESTART:
                renderConfirmRestart(games[current].item.label, remaining);
                break;
            case SCREEN_CONFIRM_START:
                renderConfirmStart(&profile_list);
                break;
            case SCREEN_INFO:
                if (info_return == SCREEN_CAROUSEL_SETTINGS)
                    renderSettingsList(&carousel_settings_list,
                                       "Carousel settings");
                else if (info_return == SCREEN_OTHER_OPTIONS)
                    renderSettingsList(&other_options_list, "Other options");
                else if (info_return == SCREEN_CATEGORIES)
                    renderSettingsList(&category_list, "Visible media folders");
                else if (info_return == SCREEN_PICKPROFILE)
                    renderPickProfile(&profile_list);
                else
                    renderMenu(&menu_list, menu_remaining);
                if (info_list != NULL && list_currentItem(info_list) != NULL) {
                    // As Tweaks' notes: wrapped to the window, the title
                    // centred (4.5.1, Amiga500). Titled without the "..." of
                    // a row that opens a page.
                    char note_title[STR_MAX];
                    theme_renderDialogWrapped(screen,
                                              ui_pageTitle(list_currentItem(info_list)->label,
                                                           note_title, sizeof(note_title)),
                                              list_currentItem(info_list)->info_note);
                }
                break;
            }
            if (exit_note_until != 0 && (active_screen == SCREEN_CAROUSEL ||
                                         active_screen == SCREEN_EMPTY))
                renderExitNote();
            if (hold_started != 0)
                renderHoldBar(ticks - hold_started);
            flip();
            dirty = false;
            if (active_screen == SCREEN_MENU && menu_shown_at == 0)
                menu_shown_at = SDL_GetTicks();
        }
        // Held LEFT/RIGHT has stopped: draw again with the picture
        if (artwork_scroll_fast &&
            artwork_scroll_settled(SDL_GetTicks(), carousel_last_activity)) {
            artwork_scroll_fast = false;
            if (active_screen == SCREEN_CAROUSEL && artwork_index != current)
                dirty = true;
        }
        // Idle on the carousel: prepare the pictures next to the selected one
        if (active_screen == SCREEN_CAROUSEL && !dirty)
            prefetchArtwork(SDL_GetTicks());
        // OnionPlus uses an idle frame deadline instead of spinning at full
        // speed. kidui already redraws only when dirty, so a 15 ms input poll
        // keeps controls effectively instantaneous while cutting idle loop
        // wake-ups from roughly 100 to 67 per second.
        msleep(15);
    }

    stopCarouselDimmer();
    if (selection_state_dirty)
        writeSelectionState();
    artwork = NULL;
    for (int i = 0; i < VIDEO_ARTWORK_CACHE_SIZE; i++)
        if (video_artwork_cache[i].surface != NULL)
            SDL_FreeSurface(video_artwork_cache[i].surface);
    for (int i = 0; i < artwork_dir_cache_count; i++)
        free(artwork_dir_cache[i].entries);
    for (int i = 0; i < VIDEO_LIST_CACHE_SIZE; i++)
        free(video_list_cache[i].entries);
    if (crt_fallback != NULL)
        SDL_FreeSurface(crt_fallback);
    if (base_surface != NULL)
        SDL_FreeSurface(base_surface);
    if (screen_reflection != NULL)
        SDL_FreeSurface(screen_reflection);
    if (arrow_up != NULL)
        SDL_FreeSurface(arrow_up);
    if (arrow_down != NULL)
        SDL_FreeSurface(arrow_down);
    if (font_gamelabel != NULL)
        TTF_CloseFont(font_gamelabel);
    for (int size = EPISODE_MIN_FONT_SIZE; size < GAME_LABEL_FONT_SIZE;
         size++) {
        if (font_episode_sizes[size] != NULL)
            TTF_CloseFont(font_episode_sizes[size]);
    }
    if (font_bigvalue != NULL)
        TTF_CloseFont(font_bigvalue);
    if (font_info != NULL)
        TTF_CloseFont(font_info);
    if (font_help_key != NULL)
        TTF_CloseFont(font_help_key);
    list_free(&menu_list);
    list_free(&carousel_settings_list);
    list_free(&other_options_list);
    list_free(&category_list);
    list_free(&profile_list);
    if (icon_x_plain != NULL)
        SDL_FreeSurface(icon_x_plain);
    resources_free();

    // NB: deliberately no final clear+flip here — an extra page flip on the
    // device can leave the visible framebuffer page out of sync with the
    // next process (MainUI painting an invisible page after unlock).
    TTF_Quit();
    SDL_Quit();

    return exit_code;
}
