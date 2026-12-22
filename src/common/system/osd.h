#ifndef SYSTEM_OSD_H__
#define SYSTEM_OSD_H__

#include <SDL/SDL.h>
#include <pthread.h>
#include <sched.h>
#include <time.h>

#include "utils/config.h"
#include "utils/log.h"
#include "utils/msleep.h"
#include "utils/timer.h"

#include "../theme/accent.h"
#include "../theme/render/round_aa.h"
#include "./clock.h"
#include "./display.h"
#include "./osd_panel.h"

#define CHR_WIDTH (3 * 4 + 4)
#define CHR_HEIGHT (5 * 4)

#define OSD_COLOR_WHITE 0x00FFFFFF
#define OSD_COLOR_RED 0x00F80355
#define OSD_COLOR_GREEN 0x001CD577
#define OSD_COLOR_CYAN 0x0000ffD7
#define OSD_COLOR_YELLOW 0x00DCFF62

#define OSD_COLOR_GREY 0x006A6A70 // darker than the graphite accent (838A98)

#define OSD_BRIGHTNESS_COLOR OSD_COLOR_WHITE
// Onion's volume and mute colours, kept with a theme other than Silky
// RedOnion (osd_volumeColor).
#define OSD_VOLUME_COLOR OSD_COLOR_GREEN
#define OSD_MUTE_ON_COLOR OSD_COLOR_RED
// 80 % and 90 % of the volume on that bar (osd_volume_level): orange, then
// a red more orange than the mute's pinkish red, to tell them apart
#define OSD_VOLUME_LOUD_COLOR 0x00FF9F0A
#define OSD_VOLUME_LOUDEST_COLOR 0x00FF3B1E
// Mute with Silky RedOnion: grey, as red looked like the volume with the
// red accent
#define OSD_MUTE_ACCENT_COLOR OSD_COLOR_GREY

#ifndef CLOCK_MONOTONIC
#define CLOCK_MONOTONIC 1
#endif

static volatile bool osd_thread_active = false;
// Asks the OSD thread to end now (osd_hideBar). pthread_cancel() only acts at
// a cancellation point, and the panel's wait loop (sched_yield) has none:
// the join then blocked keymon until the indicator's 2 s were over.
static volatile bool osd_stop = false;
static pthread_t osd_pt;
// osd_pt was created and not joined yet (it may have finished on its own)
static bool osd_thread_joinable = false;

typedef struct {
    SDL_Surface *surface;
    int destX;
    int destY;
    int duration_ms;
    bool rotate;
    bool useMask;
    display_t display;
} overlay_thread_data;

typedef struct {
    bool cancelled;
    pthread_t thread_id;
    pthread_mutex_t lock;
} task_t;

static task_t g_overlay_task = {true, 0, PTHREAD_MUTEX_INITIALIZER};

/**
 * @brief Cancels the overlay and cleans up resources.
 *
 * Called by overlay_surface() if there is an existing overlay, or manually by
 * the user to cancel an overlay. (future use - gameswitcher :))
 */
void cancel_overlay()
{
    if (g_overlay_task.thread_id == 0) {
        print_debug("No overlay to cancel\n");
        return;
    }
    // Mark abort
    pthread_mutex_lock(&g_overlay_task.lock);
    pthread_t thread_to_join = g_overlay_task.thread_id;
    if (thread_to_join == 0) { // ended by itself just now, and detached
        pthread_mutex_unlock(&g_overlay_task.lock);
        return;
    }
    printf_debug("Cancelling overlay thread ID %ld\n", thread_to_join);
    g_overlay_task.cancelled = true;
    pthread_mutex_unlock(&g_overlay_task.lock);

    pthread_join(thread_to_join, NULL);

    printf_debug("Cancelled overlay thread ID %ld\n", thread_to_join);
}

static void free_overlay_data(overlay_thread_data *data)
{
    if (data->surface) {
        SDL_FreeSurface(data->surface);
        data->surface = NULL;
    }
    display_free(&data->display);
    free(data);
}

static void *_overlay_draw_thread(void *arg)
{
    overlay_thread_data *data = (overlay_thread_data *)arg;

    // Backup original fb content
    START_TIMER(framebuffer_backup);
    int numBuffers = data->display.vinfo.yres > 0
        ? data->display.vinfo.yres_virtual / data->display.vinfo.yres
        : 1;
    unsigned int **originalPixels = malloc(numBuffers * sizeof(unsigned int *));
    if (!originalPixels) {
        return NULL;
    }
    for (int b = 0; b < numBuffers; b++) {
        originalPixels[b] = malloc(data->surface->w * data->surface->h * sizeof(unsigned int));
        if (!originalPixels[b]) {
            for (int i = 0; i < b; i++) {
                free(originalPixels[i]);
            }
            free(originalPixels);
            return NULL;
        }
    }

    rect_t rect = {data->destX, data->destY, data->surface->w, data->surface->h};

    display_readBuffers(&data->display, originalPixels, rect, data->rotate, data->useMask);
    END_TIMER(framebuffer_backup);

    // A rounded window (premultiplied, theme_createTextOverlay): only its
    // pixels are written, row by row, so the screen outside its corners
    // stays the game's, live. Its edge pixels are laid once over what the
    // screen showed there. A square one is written whole, as it was.
    uint32_t *px = (uint32_t *)data->surface->pixels;
    int pitch = data->surface->pitch / 4;
    int *span = malloc(2 * data->surface->h * sizeof(int));
    if (!span) {
        for (int b = 0; b < numBuffers; b++)
            free(originalPixels[b]);
        free(originalPixels);
        return NULL;
    }
    {
        // what the screen shows: the buffer on display
        int shown = data->display.vinfo.yres > 0 ? data->display.vinfo.yoffset / data->display.vinfo.yres : 0;
        if (shown < 0 || shown >= numBuffers)
            shown = 0;
        for (int y = 0; y < data->surface->h; y++) {
            roundAA_rowSpan(&px[y * pitch], data->surface->w, &span[2 * y], &span[2 * y + 1]);
            for (int x = span[2 * y]; x < span[2 * y + 1]; x++)
                px[y * pitch + x] = roundAA_over(px[y * pitch + x], originalPixels[shown][y * data->surface->w + x]);
        }
    }
    printf_debug("Backup buffer total size: %d KiB\n",
                 (numBuffers * data->surface->w * data->surface->h * sizeof(unsigned int)) / 1024);

    struct timespec start, now;
    clock_gettime(CLOCK_MONOTONIC, &start);
    long elapsed_ms = -1;
    int draw_count = 0;

    // Continuously blit the overlay to each buffer
    while (true) {
        clock_gettime(CLOCK_MONOTONIC, &now);
        elapsed_ms =
            (long)(now.tv_sec - start.tv_sec) * 1000L +
            (long)(now.tv_nsec - start.tv_nsec) / 1000000L;

        // Timeout
        if (data->duration_ms > 0 && elapsed_ms >= data->duration_ms)
            break;

        // Abort
        pthread_mutex_lock(&g_overlay_task.lock);
        bool local_abort = g_overlay_task.cancelled;
        pthread_mutex_unlock(&g_overlay_task.lock);
        if (local_abort)
            break;

        // Draw to each buffer
        numBuffers = data->display.vinfo.yres > 0
            ? data->display.vinfo.yres_virtual / data->display.vinfo.yres
            : 1;
        for (int b = 0; b < numBuffers; b++) {
            draw_count++;
            for (int y = 0; y < data->surface->h; y++) {
                rect_t row = {rect.x + span[2 * y], rect.y + y, span[2 * y + 1] - span[2 * y], 1};
                if (row.w > 0)
                    display_writeBuffer(b, &data->display, &px[y * pitch + span[2 * y]], row, data->rotate, false);
            }
        }

        // Throttle the draw loop to avoid a full-throttle busy-wait
        msleep(2);
    }

    printf_debug("Draw count: %d\n", draw_count);
    printf_debug("Draw speed: %f\n", (float)draw_count / (float)elapsed_ms * 1000.0f);

    // Restore original framebuffer content after overlay
    // TODO: If the content "behind" the overlay has changed, this will not restore it correctly, causing a 1 frame glitch. How to fix? Only backup if the overlay is (partially) outside the game screen?
    // TODO: Theoretically the backup/restore is only needed if the position of the overlay is outside the game screen because that part of the screen is not updated by the game.

    START_TIMER(framebuffer_restore);
    // the same pixels as were written
    for (int b = 0; b < numBuffers; b++)
        for (int y = 0; y < data->surface->h; y++) {
            rect_t row = {rect.x + span[2 * y], rect.y + y, span[2 * y + 1] - span[2 * y], 1};
            if (row.w > 0)
                display_writeBuffer(b, &data->display, &originalPixels[b][y * data->surface->w + span[2 * y]], row,
                                    data->rotate, data->useMask);
        }
    free(span);

    // Free buffer backups
    numBuffers = data->display.vinfo.yres > 0
        ? data->display.vinfo.yres_virtual / data->display.vinfo.yres
        : 1;
    for (int b = 0; b < numBuffers; b++) {
        free(originalPixels[b]);
    }
    free(originalPixels);
    END_TIMER(framebuffer_restore);

    free_overlay_data(data);

    // Clean up thread data
    pthread_mutex_lock(&g_overlay_task.lock);
    // Its time over, nobody joins it: without this every message kept its
    // stack until no thread could be made. Cancelled: cancel_overlay joins.
    if (!g_overlay_task.cancelled)
        pthread_detach(pthread_self());
    g_overlay_task.cancelled = true;
    g_overlay_task.thread_id = 0;
    pthread_mutex_unlock(&g_overlay_task.lock);

    pthread_exit(NULL);
}

/**
 * @brief Overlays an SDL_Surface onto the framebuffer at a specified position and duration.
 *
 * Flickering is minimized by drawing to all buffers in the framebuffer.
 * Should work regardless of the count of buffers (double, triple, etc. buffering).
 * 
 * @param surface The SDL_Surface to overlay. Freed by this function, unless it fails.
 * @param destX The X coordinate on the screen where the overlay should be placed.
 * @param destY The Y coordinate on the screen where the overlay should be placed.
 * @param duration_ms The duration in milliseconds for which the overlay should be displayed. 0 for indefinite.
 * @param rotate Should the overlay be rotated 180 degrees? 
 * @return int Returns 0 on success, -1 on failure.
 */
int overlay_surface(SDL_Surface *surface, int destX, int destY, int duration_ms, bool rotate)
{
    printf_debug("Overlaying surface at %d, %d, size %dx%d, duration %d\n, rotate %d\n",
                 destX, destY, surface->w, surface->h, duration_ms, rotate);
    display_init(false);

    // If there's an existing thread, abort it
    if (g_overlay_task.thread_id != 0) {
        print_debug("Cancelling existing overlay\n");
        cancel_overlay();
    }

    // Data for thread
    overlay_thread_data *data = (overlay_thread_data *)calloc(1, sizeof(overlay_thread_data));
    if (!data) {
        perror("Failed to allocate overlay_thread_data\n");
        return -1;
    }

    display_t *display = &data->display;
    display->finfo = g_display.finfo;

    // Query FB info
    if (ioctl(fb_fd, FBIOGET_VSCREENINFO, &display->vinfo) == -1) {
        perror("Error reading variable screen info");
        free(data);
        return -1;
    }

    if (display->vinfo.bits_per_pixel != 32) {
        perror("Only 32bpp is supported for now\n");
        free(data);
        return -1;
    }

    data->surface = surface;
    data->destX = destX;
    data->destY = destY;
    data->duration_ms = duration_ms;
    data->rotate = rotate;
    data->useMask = false; // TODO: Use mask dependent on running application

    // Need to map every time in case of buffer changes
    display->fb_size = (long)g_display.finfo.line_length * (long)display->vinfo.yres_virtual;
    display->fb_addr = mmap(NULL, display->fb_size, PROT_READ | PROT_WRITE, MAP_SHARED, fb_fd, 0);
    if (display->fb_addr == MAP_FAILED) {
        perror("Failed to mmap framebuffer");
        data->surface = NULL; // on failure the caller frees it
        free_overlay_data(data);
        return -1;
    }

    // Create the thread
    print_debug("Creating overlay drawing thread\n");
    pthread_mutex_lock(&g_overlay_task.lock);
    g_overlay_task.cancelled = false;
    int rc = pthread_create(&g_overlay_task.thread_id, NULL, _overlay_draw_thread, data);
    if (rc != 0) {
        fprintf(stderr, "Failed to create overlay drawing thread\n");
        data->surface = NULL;
        g_overlay_task.thread_id = 0;
        free_overlay_data(data);
        pthread_mutex_unlock(&g_overlay_task.lock);
        return -1;
    }

    printf_debug("Thread ID %ld created\n", g_overlay_task.thread_id);
    pthread_mutex_unlock(&g_overlay_task.lock);

    return 0;
}

static int meterWidth = 4;
static volatile bool osd_bar_activated = false;
static volatile long _bar_timer = 0;
static volatile int _bar_value = 0;
static volatile int _bar_max = 0;
static volatile uint32_t _bar_color = 0x00FFFFFF;
static volatile int _bar_kind = OSD_PANEL_BRIGHTNESS;
static volatile bool _bar_mute = false;
#ifdef PLATFORM_MIYOOMINI
static uint32_t *_bar_savebuf;
// the screen it was saved from: a game started or left meanwhile can change
// the size (752x560 panels), and rows of the old one are not put back
static int _bar_save_w, _bar_save_h;
static int _bar_save_meter;
#endif

// The indicator's look, read when it appears (like meterWidth) and kept
// while it is on screen: in a game Onion's bar on the left edge, elsewhere
// a panel at the bottom, at the top with .osdPanelTop; with .osdEdgeBar
// the edge bar everywhere. meterWidth 0 hides them all. (.osdPanel, the
// old choice of the panel, is no longer read: it is on cards from before,
// and its absence meant the edge bar.)
#define OSD_PANEL_FLAG ".osdPanel"
#define OSD_EDGE_BAR_FLAG ".osdEdgeBar"
// Tweaks' "Volume bar color": Onion puts Onion's colours in the panel and
// on the edge bar; without it (the default, Amiga500) the accent
// (osd_volume_in_accent)
#define OSD_VOLUME_ONION_FLAG ".osdVolumeOnion"

// What is on screen, told by keymon before a volume or brightness key: in
// a game the edge bar is shown instead of the panel (osd_panel_used).
// Tweaks leaves it unknown (the panel), but sets it to a game for a moment
// to show the edge bar's width.
static SystemState osd_state = MODE_UNKNOWN;

void osd_setState(SystemState state)
{
    osd_state = state;
}
#define OSD_PANEL_TOP_FLAG ".osdPanelTop"
static bool _osd_panel = false;
static bool _osd_edge_fast = false; // osd_edge_bar_fast, when it appears
static bool _osd_panel_top = false;
#ifdef PLATFORM_MIYOOMINI
#define OSD_PANEL_MAX_BUFFERS 3
static osd_panel_rect_t _panel_rect;
static uint32_t *_panel_px;  // the picture, screen orientation
static uint32_t *_panel_rot; // the same, each row reversed (the screen is turned 180 degrees)
// What is behind the panel on each buffer, framebuffer order: each buffer
// gets its own back, as a program may show any of them.
static uint32_t *_panel_save[OSD_PANEL_MAX_BUFFERS];
// The panel is on that buffer as _panel_rot is now: a pixel there that
// differs from it was drawn by the program since.
static bool _panel_on[OSD_PANEL_MAX_BUFFERS];
// The program drew over the panel on that buffer while it showed: what was
// saved behind it may be old (see _panel_restoreBehind).
static bool _panel_redrawn[OSD_PANEL_MAX_BUFFERS];
// The program drew the panel over by itself once it went (no need to put
// the saved picture back there).
static bool _panel_covered[OSD_PANEL_MAX_BUFFERS];
static int _panel_drawn_kind = -1, _panel_drawn_value = -1, _panel_drawn_max = -1;
static uint32_t _panel_drawn_color;
static bool _panel_drawn_mute;
#endif

#ifdef PLATFORM_MIYOOMINI
// The screen the panel was placed on, taken when it appears and kept until
// it goes: keymon's g_display follows a mode change (SIGUSR1, 640x480 <->
// 752x560), and the rows and buffers must not move under the saved back.
// Rows are finfo.line_length apart, as display_readOrWriteBuffer() has
// them; each buffer is yres rows; only the buffers inside the mapping.
static int _panel_W, _panel_H, _panel_stride, _panel_nbuf;

static bool _panel_take_screen(void)
{
    _panel_W = g_display.width;
    _panel_H = g_display.height;
    _panel_stride = (int)(g_display.finfo.line_length / sizeof(uint32_t));
    if (_panel_stride < _panel_W)
        _panel_stride = _panel_W;
    if (!g_display.fb_addr || _panel_W <= 0 || _panel_H <= 0)
        return false;
    long one = (long)_panel_stride * _panel_H;
    long n = g_display.fb_size > 0 ? g_display.fb_size / (long)sizeof(uint32_t) / one : 1;
    _panel_nbuf = n > OSD_PANEL_MAX_BUFFERS ? OSD_PANEL_MAX_BUFFERS : (int)n;
    return _panel_nbuf >= 1;
}

// The panel's pixel (x, y) is on the framebuffer at row H-1-(r.y+y) and
// column W-1-(r.x+x): the screen is upside down. With each row reversed
// (_panel_rot), the panel's row is one run of the framebuffer row from
// column W-r.x-r.w, so it is copied with memcpy.
static inline uint32_t *_panel_fb_row(int buf, int y)
{
    int fy = _panel_H - 1 - (_panel_rect.y + y);
    return g_display.fb_addr + ((size_t)buf * _panel_H + (size_t)fy) * _panel_stride +
           (_panel_W - _panel_rect.x - _panel_rect.w);
}

static void _panel_render_if_changed(void)
{
    const int kind = _bar_kind, value = _bar_value, max = _bar_max;
    const uint32_t color = _bar_color;
    const bool mute = _bar_mute;
    if (kind == _panel_drawn_kind && value == _panel_drawn_value && max == _panel_drawn_max &&
        color == _panel_drawn_color && mute == _panel_drawn_mute)
        return;
    const int w = _panel_rect.w, h = _panel_rect.h;
    osd_panel_render(_panel_px, w, h, kind, value, max, mute, color);
    for (int y = 0; y < h; y++) {
        const uint32_t *src = _panel_px + (size_t)y * w;
        uint32_t *dst = _panel_rot + (size_t)y * w;
        for (int x = 0; x < w; x++)
            dst[w - 1 - x] = src[x];
    }
    // The buffers show the old picture: not a sign of the program drawing.
    for (int b = 0; b < OSD_PANEL_MAX_BUFFERS; b++)
        _panel_on[b] = false;
    _panel_drawn_kind = kind;
    _panel_drawn_value = value;
    _panel_drawn_max = max;
    _panel_drawn_color = color;
    _panel_drawn_mute = mute;
}

// Has the program drawn over the panel on this buffer? Nine pixels, so a
// pass stays fast: reading the framebuffer is slow, and while a pass is
// slow the panel misses frames of a game or of a menu that redraws all the
// time, and flickers.
static bool _panel_overdrawn(int buf)
{
    const int w = _panel_rect.w, h = _panel_rect.h;
    const int ys[3] = {h / 4, h / 2, 3 * h / 4}, xs[3] = {w / 4, w / 2, 3 * w / 4};
    for (int j = 0; j < 3; j++) {
        const uint32_t *fb = _panel_fb_row(buf, ys[j]);
        const uint32_t *rot = _panel_rot + (size_t)ys[j] * w;
        for (int i = 0; i < 3; i++)
            if (fb[xs[i]] != rot[xs[i]])
                return true;
    }
    return false;
}

// Each pass looks at nine pixels of the panel on every buffer and draws it
// again only where something drew over it (a game's new frame, a menu
// redrawing): cheap enough to run every 100 us, so the panel is back
// within a fraction of a frame (see _panel_wait). Copying it to the
// buffers on every pass would load the memory bus while a game runs.
static void _print_panel(void)
{
    if (!_panel_px)
        return;
    _panel_render_if_changed();
    const int w = _panel_rect.w, h = _panel_rect.h, nbuf = _panel_nbuf;
    for (int buf = 0; buf < nbuf; buf++) {
        if (!_panel_save[buf])
            continue;
        if (_panel_on[buf]) {
            if (!_panel_overdrawn(buf))
                continue;
            _panel_redrawn[buf] = true;
        }
        for (int y = 0; y < h; y++) {
            int inset = osd_panel_row_inset(w, h, y);
            if (w - 2 * inset <= 0)
                continue;
            memcpy(_panel_fb_row(buf, y) + inset, _panel_rot + (size_t)y * w + inset,
                   (size_t)(w - 2 * inset) * sizeof(uint32_t));
        }
        _panel_on[buf] = true;
        // Drawn again (a key came during _panel_settle): if it is hidden
        // now, this buffer needs its picture back.
        _panel_covered[buf] = false;
    }
}

static long _osd_now_us(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * 1000000L + t.tv_nsec / 1000;
}

// Waits about 100 us between the panel's passes. usleep(100) can sleep a
// whole timer tick instead (10 ms with a 100 Hz kernel without high
// resolution timers): the panel then came back only every few frames of a
// game and flickered. If usleep(100) takes over 2 ms three times in a row,
// the panel's next waits spin on the clock instead, yielding the CPU to the
// other threads. Measured again each time the indicator appears: one
// usleep made long by a busy game kept the spin, and its CPU cost on a
// single core, for good.
#define PANEL_SLOW_SLEEPS 3
static bool _panel_coarse_sleep = false;
static int _panel_slow_sleeps = 0;

static void _panel_wait(void)
{
    long t0 = _osd_now_us();
    if (!_panel_coarse_sleep) {
        usleep(100);
        if (_osd_now_us() - t0 > 2000) {
            if (++_panel_slow_sleeps >= PANEL_SLOW_SLEEPS)
                _panel_coarse_sleep = true;
        }
        else {
            _panel_slow_sleeps = 0;
        }
        return;
    }
    while (_osd_now_us() - t0 < 100)
        sched_yield();
}

static void _panel_free(void)
{
    free(_panel_px);
    free(_panel_rot);
    _panel_px = _panel_rot = NULL;
    for (int b = 0; b < OSD_PANEL_MAX_BUFFERS; b++) {
        free(_panel_save[b]);
        _panel_save[b] = NULL;
        _panel_on[b] = false;
        _panel_redrawn[b] = false;
        _panel_covered[b] = false;
    }
    _panel_drawn_kind = -1;
}

static void _panel_saveBehind(void)
{
    if (!_panel_take_screen())
        return;
    _panel_rect = osd_panel_geometry(_panel_W, _panel_H, _osd_panel_top);
    const size_t n = (size_t)_panel_rect.w * _panel_rect.h;
    const int nbuf = _panel_nbuf;
    _panel_px = malloc(n * sizeof(uint32_t));
    _panel_rot = malloc(n * sizeof(uint32_t));
    bool ok = n > 0 && _panel_px && _panel_rot;
    for (int b = 0; b < nbuf && ok; b++)
        ok = (_panel_save[b] = malloc(n * sizeof(uint32_t))) != NULL;
    if (!ok) {
        _panel_free();
        return;
    }
    _panel_drawn_kind = -1;
    for (int b = 0; b < nbuf; b++) {
        _panel_on[b] = false;
        _panel_redrawn[b] = false;
        for (int y = 0; y < _panel_rect.h; y++)
            memcpy(_panel_save[b] + (size_t)y * _panel_rect.w, _panel_fb_row(b, y),
                   (size_t)_panel_rect.w * sizeof(uint32_t));
    }
}

static void _panel_put_back(int buf)
{
    const int w = _panel_rect.w, h = _panel_rect.h;
    // Only where the panel was: the corners were never drawn on.
    for (int y = 0; y < h; y++) {
        int inset = osd_panel_row_inset(w, h, y);
        if (w - 2 * inset <= 0)
            continue;
        memcpy(_panel_fb_row(buf, y) + inset, _panel_save[buf] + (size_t)y * w + inset,
               (size_t)(w - 2 * inset) * sizeof(uint32_t));
    }
}

// When the panel goes, where the program never drew over it (a still menu,
// the border around a Game Boy game) what was behind it goes back. Where it
// did (a game, a menu with moving titles or a video), what was saved may be
// old: _panel_settle() first waits a little for the program to draw there
// again by itself, which covers the panel with the right picture, and only
// the buffers where it doesn't get the saved picture back.
#define OSD_PANEL_SETTLE_MS 100

// Returns false if a key brought the panel back meanwhile (keep drawing).
static bool _panel_settle(void)
{
    if (!_panel_px)
        return true;
    bool any = false;
    for (int b = 0; b < _panel_nbuf; b++) {
        _panel_covered[b] = false;
        any = any || (_panel_save[b] && _panel_redrawn[b]);
    }
    for (int t = 0; any && t < OSD_PANEL_SETTLE_MS; t += 5) {
        usleep(5000);
        if (osd_stop)
            return true;
        if (getMilliseconds() - _bar_timer < 2000)
            return false;
        any = false;
        for (int b = 0; b < _panel_nbuf; b++) {
            if (!_panel_save[b] || !_panel_redrawn[b] || _panel_covered[b])
                continue;
            if (_panel_overdrawn(b))
                _panel_covered[b] = true;
            else
                any = true;
        }
    }
    return true;
}

static void _panel_restoreBehind(void)
{
    if (_panel_px)
        for (int b = 0; b < _panel_nbuf; b++)
            if (_panel_save[b] && !_panel_covered[b])
                _panel_put_back(b);
    _panel_free();
}
#endif

// The columns the edge bar takes, its border too
static inline int _edge_strip(void)
{
    int strip = meterWidth + OSD_EDGE_BORDER;
    return strip > (int)g_display.width ? (int)g_display.width : strip;
}

void _print_bar(void)
{
#ifdef PLATFORM_MIYOOMINI
    if (_osd_panel) {
        _print_panel();
        return;
    }
    uint32_t *ofs = g_display.fb_addr;
    const uint32_t height = g_display.height;
    // Snapshot volatile values into locals for consistent use within this frame
    const int bar_max = _bar_max;
    const int bar_value = _bar_value;
    const uint32_t percentage = bar_max > 0 ? (uint32_t)bar_value * height / (uint32_t)bar_max : 0;
    const uint32_t active_color = _bar_color;

    // OSD_EDGE_BORDER black pixels on the game's side (the screen is turned
    // 180 degrees: here before the bar), then the bar
    const uint32_t strip = (uint32_t)_edge_strip();
    ofs += g_display.width - strip;
    // Triple-buffer: write same pattern to 3 consecutive framebuffers
    for (uint32_t buf = 0; buf < 3; buf++) {
        uint32_t *row = ofs + buf * height * g_display.width;
        for (uint32_t i = 0; i < height; i++, row += g_display.width) {
            const uint32_t curr = i < percentage ? active_color : 0;
            for (uint32_t j = 0; j < strip; j++)
                row[j] = j < strip - (uint32_t)meterWidth ? 0 : curr;
        }
    }
#endif
}

void _bar_restoreBufferBehind(void)
{
#ifdef PLATFORM_MIYOOMINI
    if (_osd_panel) {
        _panel_restoreBehind();
        return;
    }
    _bar_value = 0;
    _bar_max = 0;
    _bar_color = 0;
    _print_bar();
    if (_bar_savebuf) {
        const int strip = _edge_strip();
        if (_bar_save_w == g_display.width && _bar_save_h == g_display.height && _bar_save_meter == strip) {
            uint32_t *ofs = g_display.fb_addr + g_display.width - strip;
            const uint32_t *ofss = _bar_savebuf;
            const size_t row_bytes = strip * sizeof(uint32_t);
            for (uint32_t i = 0; i < g_display.height; i++, ofs += g_display.width, ofss += strip) {
                memcpy(ofs, ofss, row_bytes);
            }
        }
        free(_bar_savebuf);
        _bar_savebuf = NULL;
    }
#endif
}

void _bar_saveBufferBehind(void)
{
#ifdef PLATFORM_MIYOOMINI
    if (_osd_panel) {
        _panel_saveBehind();
        return;
    }
    // Compact buffer: only the strip's pixels (was width * height)
    const int strip = _edge_strip();
    if ((_bar_savebuf = (uint32_t *)malloc(strip * g_display.height *
                                           sizeof(uint32_t)))) {
        _bar_save_w = g_display.width;
        _bar_save_h = g_display.height;
        _bar_save_meter = strip;
        const uint32_t *ofs = g_display.fb_addr + g_display.width - strip;
        uint32_t *ofss = _bar_savebuf;
        const size_t row_bytes = strip * sizeof(uint32_t);
        for (uint32_t i = 0; i < g_display.height; i++, ofs += g_display.width, ofss += strip) {
            memcpy(ofss, ofs, row_bytes);
        }
    }
#endif
}

//
//    OSD draw thread
//
// The panel waits a little for the program to cover it (see
// _panel_settle); false if a key brought it back meanwhile.
static bool _osd_settled(void)
{
#ifdef PLATFORM_MIYOOMINI
    return !_osd_panel || _panel_settle();
#else
    return true;
#endif
}

static void *_osd_thread(void *_)
{
    do {
        while (!osd_stop && getMilliseconds() - _bar_timer < 2000) {
            _print_bar();
            // The game redraws the framebuffer every frame and the bar is
            // drawn over it, unsynchronised with the game's page flips.
            // Redrawing once per frame (16 ms) left it missing from many
            // frames, so it flickered; Onion's 100 us keeps it on screen. The
            // loop only runs for the 2 s after a volume or brightness key.
#ifdef PLATFORM_MIYOOMINI
            if (_osd_panel || _osd_edge_fast) {
                _panel_wait();
                continue;
            }
#endif
            usleep(100);
        }
    } while (!osd_stop && !_osd_settled());
    _bar_restoreBufferBehind();
    osd_thread_active = false;
    return 0;
}

/**
 * @brief Show OSD percentage bar
 * 
 * @param value 
 * @param value_max 
 * @param color 
 */
static void _osd_showIndicator(int kind, int value, int value_max, uint32_t color, bool mute)
{
    _bar_timer = getMilliseconds();
    _bar_kind = kind;
    _bar_value = value;
    _bar_max = value_max;
    _bar_color = color;
    _bar_mute = mute;
    osd_bar_activated = true;

    if (osd_thread_active)
        return;

    // Read meterWidth and the look when the bar appears, not on every step:
    // a cached value would go stale on theme change, but it must not change
    // while the bar is on screen either, since the saved strip behind the
    // bar (_bar_savebuf, or the panel's) is that size and is restored with it.
    config_get("display/meterWidth", CONFIG_INT, &meterWidth);
    if (meterWidth <= 0) {
        osd_bar_activated = false;
        return;
    }
    _osd_panel = osd_panel_used(config_flag_get(OSD_EDGE_BAR_FLAG), osd_state);
    _osd_edge_fast = osd_edge_bar_fast(_osd_panel, osd_state);
    _osd_panel_top = config_flag_get(OSD_PANEL_TOP_FLAG);
#ifdef PLATFORM_MIYOOMINI
    _panel_coarse_sleep = false;
    _panel_slow_sleeps = 0;
#endif

    // The previous bar's thread ends on its own after 2 s and nobody joined
    // it: every bar leaked a thread (stack and descriptor) in keymon until
    // pthread_create failed and the bar never showed again. Join it here.
    if (osd_thread_joinable) {
        pthread_join(osd_pt, NULL);
        osd_thread_joinable = false;
    }

    _bar_saveBufferBehind();
    if (pthread_create(&osd_pt, NULL, _osd_thread, _print_bar) != 0) {
        _bar_restoreBufferBehind();
        return;
    }
    osd_thread_joinable = true;
    osd_thread_active = true;
}

void osd_hideBar(void)
{
    osd_bar_activated = false;
    if (!osd_thread_active)
        return;
    // The thread puts back what was behind the indicator before it ends.
    osd_stop = true;
    pthread_join(osd_pt, NULL);
    osd_stop = false;
    osd_thread_joinable = false;
    osd_thread_active = false;
}

void osd_showBar(int value, int value_max, uint32_t color)
{
    _osd_showIndicator(OSD_PANEL_BRIGHTNESS, value, value_max, color, false);
}

// The volume with Tweaks' Volume bar color on Accent: the accent's light
// colour, mute grey. On Onion, and with another theme than Silky RedOnion:
// Onion's green, orange and red, mute red (osd_volume_in_accent). The same
// in the panel and on the edge bar (Amiga500), where a dark accent is made
// brighter (osd_edge_accent). Read at each key: keymon
// runs from the boot, and the colour or the theme can change meanwhile.
static uint32_t osd_volumeColor(int volume, bool mute, bool panel)
{
    if (!osd_volume_in_accent(accent_themeActive_now(), !config_flag_get(OSD_VOLUME_ONION_FLAG))) {
        if (mute)
            return OSD_MUTE_ON_COLOR;
        switch (osd_volume_level(volume, 20)) {
        case OSD_VOLUME_LOUDEST:
            return OSD_VOLUME_LOUDEST_COLOR;
        case OSD_VOLUME_LOUD:
            return OSD_VOLUME_LOUD_COLOR;
        default:
            return OSD_VOLUME_COLOR;
        }
    }
    if (mute)
        return OSD_MUTE_ACCENT_COLOR;
    uint32_t light = accent_rgb_now(ACCENT_LIGHT);
    return panel ? light : osd_edge_accent(light);
}

void osd_showVolumeBar(int volume, bool mute)
{
    // The look on screen, or the one _osd_showIndicator picks as it appears
    bool panel = osd_thread_active ? _osd_panel
                                   : osd_panel_used(config_flag_get(OSD_EDGE_BAR_FLAG), osd_state);
    _osd_showIndicator(OSD_PANEL_VOLUME, volume, 20, osd_volumeColor(volume, mute, panel), mute);
}

void osd_showBrightnessBar(int brightness)
{
    _osd_showIndicator(OSD_PANEL_BRIGHTNESS, brightness, 10, OSD_BRIGHTNESS_COLOR, false);
}

#endif // SYSTEM_OSD_H__
