#ifndef DISPLAY_H__
#define DISPLAY_H__

#include <linux/fb.h>
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <sys/mman.h>

#include "system.h"
#include "utils/file.h"
#include "utils/log.h"
#include "utils/neon_pixel.h"

#ifdef PLATFORM_MIYOOMINI
#define DEFAULT_WIDTH 640
#define DEFAULT_HEIGHT 480
#else
#define DEFAULT_WIDTH 752
#define DEFAULT_HEIGHT 560
#endif

#define display_on() display_setScreen(true)
#define display_off() display_setScreen(false)

static int fb_fd;
static int DISPLAY_WIDTH = DEFAULT_WIDTH; // physical screen resolution
static int DISPLAY_HEIGHT = DEFAULT_HEIGHT;
struct timeval start_time, end_time;

typedef struct Display {
    long fb_size;
    int width;
    int height;
    int bpp;
    int stride;
    uint32_t *fb_addr;
    uint8_t *fb_ofs;
    struct fb_fix_screeninfo finfo;
    struct fb_var_screeninfo vinfo;
    uint8_t *savebuf;
    bool enabled;
    bool init_done;
} display_t;

static display_t g_display = {
    .width = DEFAULT_WIDTH,
    .height = DEFAULT_HEIGHT,
    .bpp = 32,
    .stride = 0,
    .fb_size = 0,
    .fb_addr = NULL,
    .fb_ofs = NULL,
    .enabled = true,
    .init_done = false,
};

static uint32_t _cached_brightness_raw = UINT32_MAX; // UINT32_MAX = no cached value

typedef struct Rect {
    int x;
    int y;
    int w;
    int h;
} rect_t;

void display_clear(void)
{
    if (g_display.fb_addr) {
        memset(g_display.fb_addr, 0, g_display.fb_size);
    }
}

// An alternative from robcodedev, documented here and NOT in use. It only
// pans the visible page back to zero (FBIOPAN_DISPLAY) instead of setting
// the whole screen mode again (FBIOPUT_VSCREENINFO), and does nothing when
// /dev/fb0 cannot be opened, its info cannot be read, or page zero is
// already shown. With it, kill_mainUI() would not need to skip
// display_reset() on the Mini Flip (it froze there; it works for robcodedev),
// but it is riskier, so the simple fix in kill_mainUI() is used instead.
//
// void display_reset(void)
// {
//     if (fb_fd < 0) {
//         fb_fd = open("/dev/fb0", O_RDWR);
//         if (fb_fd < 0)
//             return;
//     }
//
//     if (ioctl(fb_fd, FBIOGET_VSCREENINFO, &g_display.vinfo) < 0)
//         return;
//
//     // Already displaying page zero.
//     if (g_display.vinfo.yoffset == 0)
//         return;
//
//     // Only change the visible framebuffer page.
//     g_display.vinfo.yoffset = 0;
//
//     if (ioctl(fb_fd, FBIOPAN_DISPLAY, &g_display.vinfo) < 0) {
//         perror("display_reset: FBIOPAN_DISPLAY");
//     }
// }
void display_reset(void)
{
    if (fb_fd < 0)
        fb_fd = open("/dev/fb0", O_RDWR);
    ioctl(fb_fd, FBIOGET_VSCREENINFO, &g_display.vinfo);
    g_display.vinfo.yoffset = 0;
    ioctl(fb_fd, FBIOPUT_VSCREENINFO, &g_display.vinfo);
}

//
//    Get render resolution
//
void display_getRenderResolution()
{
    if (fb_fd < 0)
        fb_fd = open("/dev/fb0", O_RDWR);
    if (ioctl(fb_fd, FBIOGET_VSCREENINFO, &g_display.vinfo) == 0) {
        g_display.width = g_display.vinfo.xres;
        g_display.height = g_display.vinfo.yres;
    }
    // Row pitch belongs to the current mode: display_readOrWriteBuffer()
    // uses finfo.line_length, so a process that initialised in one mode
    // (e.g. 752x560) and is told of a change (SIGUSR1) must not keep the
    // old pitch.
    ioctl(fb_fd, FBIOGET_FSCREENINFO, &g_display.finfo);
    printf_debug("Render resolution: %dx%d\n", g_display.width, g_display.height);
}

//
//    Get physical screen resolution
//
void display_getResolution(void)
{
    FILE *file = fopen("/tmp/screen_resolution", "r");
    if (file == NULL) {
        printf("Failed to open screen resolution file\n");
        return;
    }
    if (fscanf(file, "%dx%d", &DISPLAY_WIDTH, &DISPLAY_HEIGHT) != 2)
        printf("Failed to get screen resolution\n");
    fclose(file);
}

// Set before display_init() by batmon and keymon: they can start or end over
// a game, and must leave the page it shows (they draw on every page or read
// the shown one themselves). The front ends pan to page 0 and draw there.
static bool display_keepPage = false;

void display_init(bool map_fb)
{
    if (g_display.init_done)
        return;

    // Open and mmap FB
    fb_fd = open("/dev/fb0", O_RDWR);
    ioctl(fb_fd, FBIOGET_FSCREENINFO, &g_display.finfo);

    if (!display_keepPage)
        display_reset();

    if (map_fb) {
        g_display.fb_size = g_display.finfo.smem_len;
        g_display.fb_addr = (uint32_t *)mmap(0, g_display.fb_size, PROT_READ | PROT_WRITE, MAP_SHARED, fb_fd, 0);
    }
    else {
        g_display.fb_addr = NULL;
    }

    display_getResolution();
    display_getRenderResolution();

    g_display.init_done = true;
}

//
//    Save/Clear Display area
//
void display_save(void)
{
    ioctl(fb_fd, FBIOGET_VSCREENINFO, &g_display.vinfo);
    g_display.bpp = g_display.vinfo.bits_per_pixel / 8; // byte per pixel
    g_display.stride = g_display.vinfo.xres_virtual * g_display.bpp;
    g_display.fb_ofs = (uint8_t *)g_display.fb_addr + (g_display.vinfo.yoffset * g_display.stride);

    // Save display area and clear
    size_t save_size = (size_t)g_display.width * (size_t)g_display.bpp * (size_t)g_display.height;
    if (save_size > 0 && save_size / g_display.width / g_display.bpp == (size_t)g_display.height &&
        (g_display.savebuf = (uint8_t *)malloc(save_size))) {
        uint32_t i, ofss, ofsd;
        ofss = ofsd = 0;
        for (i = g_display.height; i > 0;
             i--, ofss += g_display.stride, ofsd += g_display.width * g_display.bpp) {
            memcpy(g_display.savebuf + ofsd, g_display.fb_ofs + ofss, g_display.width * g_display.bpp);
            memset(g_display.fb_ofs + ofss, 0, g_display.width * g_display.bpp);
        }
    }
}

//
//    Restore Display area
//
void display_restore(void)
{
    // Restore display area
    if (g_display.savebuf) {
        uint32_t i, ofss, ofsd;
        ofss = ofsd = 0;
        for (i = g_display.height; i > 0;
             i--, ofsd += g_display.stride, ofss += g_display.width * g_display.bpp) {
            memcpy(g_display.fb_ofs + ofsd, g_display.savebuf + ofss, g_display.width * g_display.bpp);
        }
        free(g_display.savebuf);
        g_display.savebuf = NULL;
    }
}

void display_free(display_t *display)
{
    if (display->savebuf) {
        free(display->savebuf);
        display->savebuf = NULL;
    }
    if (display->fb_addr) {
        munmap(display->fb_addr, display->fb_size);
        display->fb_addr = NULL;
    }
}

//
//    Screen On/Off
//
void display_setScreen(bool enabled)
{
    // export gpio4, direction: out
    file_write(GPIO_DIR1 "export", "4", 1);
    file_write(GPIO_DIR2 "gpio4/direction", "out", 3);

    // screen on/off
    file_write(GPIO_DIR2 "gpio4/value", enabled ? "1" : "0", 1);

    // unexport gpio4
    file_write(GPIO_DIR1 "unexport", "4", 1);

    if (enabled) {
        // re-enable brightness control
        file_write(PWM_DIR "export", "0", 1);
        file_write(PWM_DIR "pwm0/enable", "0", 1);
        file_write(PWM_DIR "pwm0/enable", "1", 1);
        _cached_brightness_raw = UINT32_MAX; // invalidate cache after PWM re-export
        display_restore();
    }
    else {
        display_save();
    }
    g_display.enabled = enabled;
}

void display_toggle(void) { display_setScreen(!g_display.enabled); }

uint32_t display_getBrightnessRaw()
{
    uint32_t duty_cycle = 0;
    FILE *fp;

    if (exists(PWM_DIR "pwm0/duty_cycle")) {
        file_get(fp, PWM_DIR "pwm0/duty_cycle", "%u", &duty_cycle);
    }
    return duty_cycle;
}

// Brightness level (0 - 10) to PWM duty cycle: exponential curve.
static inline int display_brightnessToRaw(uint32_t value)
{
    return round(3.0 * exp(0.350656 * value));
}

// PWM duty cycle to brightness level (0 - 10), the inverse of the curve.
static inline int display_brightnessFromRaw(int value_raw)
{
    if (value_raw <= 0)
        return 0;
    return round((log(value_raw / 3.0) / 0.350656));
}

// Get display brightness from raw (0 - 10)
int display_getBrightnessFromRaw()
{
    return display_brightnessFromRaw(display_getBrightnessRaw());
}
//
//    Set Brightness (Raw)
//
void display_setBrightnessRaw(uint32_t value)
{
    // No write-skipping cache: keymon writes duty_cycle from its own process
    // (display_setBrightnessRaw(0) on screen off), so a per-process cached
    // value can go stale behind our back and suppress a needed write (either
    // a screen-off 0 or a restore of the previous level). The sysfs write is
    // cheap; correctness across processes wins.
    FILE *fp;
    file_put_sync(fp, PWM_DIR "pwm0/duty_cycle", "%u", value);
    _cached_brightness_raw = value;
    printf_debug("Raw brightness: %d\n", value);
}

// Set display brightness (0 - 10)
void display_setBrightness(uint32_t value)
{
    // Linear curve
    // int value_raw = (value == 0) ? 3 : (value * 10);

    // Exponential curve
    display_setBrightnessRaw(display_brightnessToRaw(value));
}

/**
 * @brief Read from or write to a framebuffer buffer.
 *
 * This function reads from or writes to a specific buffer in the framebuffer.
 * It supports optional rotation of the buffer content.
 *
 * @param index The index of the buffer to read/write.
 * @param display The display structure.
 * @param pixels Pointer to the pixel data.
 * @param rect The rectangle area to read/write.
 * @param rotate Whether to rotate the buffer content.
 * @param write Whether to write to the buffer (true) or read from it (false).
 * @param mask Whether to use a mask when writing to the buffer.
 */
void display_readOrWriteBuffer(int index, display_t *display, uint32_t *pixels, rect_t rect, bool rotate, bool mask, bool write)
{
    int bufferPos = index * display->vinfo.yres;
    int fb_stride_pixels = (int)(display->finfo.line_length / (int)sizeof(uint32_t));
    if (fb_stride_pixels < (int)display->vinfo.xres)
        fb_stride_pixels = (int)display->vinfo.xres;

    for (int oy = 0; oy < rect.h; oy++) {
        int y = rect.y + oy;

        if (y < 0 || y >= (int)display->vinfo.yres)
            continue;

        int virtualY = bufferPos + (rotate ? (display->vinfo.yres - 1) - y : y);
        long baseOffset = (long)virtualY * fb_stride_pixels;
        int baseIndex = oy * rect.w;

        // Fast path: non-rotated, non-masked, contiguous row — use memcpy
        if (!rotate && !mask && rect.x >= 0 && rect.x + rect.w <= (int)display->vinfo.xres) {
            long rowOffset = baseOffset + (long)rect.x;
            if (write) {
                memcpy(&display->fb_addr[rowOffset], &pixels[baseIndex], rect.w * sizeof(uint32_t));
            }
            else {
                memcpy(&pixels[baseIndex], &display->fb_addr[rowOffset], rect.w * sizeof(uint32_t));
            }
            continue;
        }

        // Fast path: rotated (180°), non-masked, row fully on screen. The
        // framebuffer row is the source row reversed; this is the path of
        // every GameSwitcher frame (all buffers), so do it with NEON rather
        // than pixel by pixel with per-pixel bounds checks.
        if (rotate && !mask && rect.x >= 0 && rect.x + rect.w <= (int)display->vinfo.xres) {
            long rowOffset = baseOffset + (long)display->vinfo.xres - rect.x - rect.w;
            if (write) {
                neon_reverse_copy_u32(&display->fb_addr[rowOffset], &pixels[baseIndex], rect.w);
            }
            else {
                neon_reverse_copy_u32(&pixels[baseIndex], &display->fb_addr[rowOffset], rect.w);
            }
            continue;
        }

        for (int ox = 0; ox < rect.w; ox++) {
            int x = rect.x + ox;

            if (rotate) {
                x = (display->vinfo.xres - 1) - x;
            }

            if (x < 0 || x >= (int)display->vinfo.xres)
                continue;

            long offset = baseOffset + (long)x;
            int index = baseIndex + ox;
            if (write) {
                if (mask) {
                    if (pixels[index] != 0) {
                        display->fb_addr[offset] = 0;
                    }
                }
                else {
                    display->fb_addr[offset] = pixels[index];
                }
            }
            else {
                if (mask) {
                    pixels[index] = display->fb_addr[offset] == 0 ? 1 : 0;
                }
                else {
                    pixels[index] = display->fb_addr[offset];
                }
            }
        }
    }
}

/**
 * @brief Read from the current framebuffer buffer.
 * 
 * This function reads from the current buffer in the framebuffer.
 * It supports optional rotation of the buffer content.
 * 
 * @param display The display structure.
 * @param pixels Pointer to the pixel data.
 * @param rect The rectangle area to read/write.
 * @param rotate Whether to rotate the buffer content.
 * @param mask Whether to use a mask when writing to the buffer.
 */
void display_readCurrentBuffer(display_t *display, uint32_t *pixels, rect_t rect, bool rotate, bool mask)
{
    if (display->vinfo.yres == 0)
        return;
    int index = display->vinfo.yoffset / display->vinfo.yres;
    display_readOrWriteBuffer(index, display, pixels, rect, rotate, mask, false);
}

/** 
 * @brief Read from a framebuffer buffer.
 *
 * This function reads from a specific buffer in the framebuffer.
 * It supports optional rotation of the buffer content.
 *
 * @param index The index of the buffer to read.
 * @param display The display structure.
 * @param pixels Pointer to the pixel data.
 * @param rect The rectangle area to read/write.
 * @param rotate Whether to rotate the buffer content.
 * @param mask Whether to use a mask when writing to the buffer.
 */
void display_readBuffer(int index, display_t *display, uint32_t *pixels, rect_t rect, bool rotate, bool mask)
{
    display_readOrWriteBuffer(index, display, pixels, rect, rotate, mask, false);
}

/** 
 * @brief Write to a framebuffer buffer.
 *
 * This function writes to a specific buffer in the framebuffer.
 * It supports optional rotation of the buffer content.
 *
 * @param index The index of the buffer to write.
 * @param display The display structure.
 * @param pixels Pointer to the pixel data.
 * @param rect The rectangle area to read/write.
 * @param rotate Whether to rotate the buffer content.
 * @param mask Whether to use a mask when writing to the buffer.
 */
void display_writeBuffer(int index, display_t *display, uint32_t *pixels, rect_t rect, bool rotate, bool mask)
{
    display_readOrWriteBuffer(index, display, pixels, rect, rotate, mask, true);
}

/**
 * @brief Read from or write to multiple framebuffer buffers.
 *
 * This function reads from or writes to multiple buffers in the framebuffer.
 * It supports optional rotation of the buffer content.
 *
 * @param display The display structure.
 * @param pixels Array of pointers to the pixel data for each buffer.
 * @param rect The rectangle area to read/write.
 * @param rotate Whether to rotate the buffer content.
 * @param write Whether to write to the buffers (true) or read from them (false).
 * @param mask Whether to use a mask when writing to the buffers.
 */
void display_readOrWriteBuffers(display_t *display, uint32_t **pixels, rect_t rect, bool rotate, bool mask, bool write)
{
    if (display->vinfo.yres == 0)
        return;
    int numBuffers = display->vinfo.yres_virtual / display->vinfo.yres;

    for (int b = 0; b < numBuffers; b++) {
        display_readOrWriteBuffer(b, display, pixels[b], rect, rotate, mask, write);
    }
}

/** 
 * @brief Read from multiple framebuffer buffers.
 *
 * This function reads from multiple buffers in the framebuffer.
 * It supports optional rotation of the buffer content.
 *
 * @param display The display structure.
 * @param pixels Array of pointers to the pixel data for each buffer.
 * @param rect The rectangle area to read/write.
 * @param rotate Whether to rotate the buffer content.
 * @param mask Whether to use a mask when writing to the buffers.
 */
void display_readBuffers(display_t *display, uint32_t **pixels, rect_t rect, bool rotate, bool mask)
{
    display_readOrWriteBuffers(display, pixels, rect, rotate, mask, false);
}

/** 
 * @brief Write to multiple framebuffer buffers.
 *
 * This function writes to multiple buffers in the framebuffer.
 * It supports optional rotation of the buffer content.
 *
 * @param display The display structure.
 * @param pixels Array of pointers to the pixel data for each buffer.
 * @param rect The rectangle area to read/write.
 * @param rotate Whether to rotate the buffer content.
 * @param mask Whether to use a mask when writing to the buffers.
 */
void display_writeBuffers(display_t *display, uint32_t **pixels, rect_t rect, bool rotate, bool mask)
{
    display_readOrWriteBuffers(display, pixels, rect, rotate, mask, true);
}

//
//    Draw frame, fixed 640x480x32bpp for now
//
void display_drawFrame(uint32_t color)
{
    uint32_t *ofs = g_display.fb_addr;
    uint32_t i;
    int w = g_display.width;
    int h = g_display.height;
    for (i = 0; i < (uint32_t)w; i++) {
        ofs[i] = color;
    }
    ofs += w * (h - 1);
    for (i = 0; i < (uint32_t)w * 2; i++) {
        ofs[i] = color;
    }
    ofs += w * h;
    for (i = 0; i < (uint32_t)w * 2; i++) {
        ofs[i] = color;
    }
    ofs += w * h;
    for (i = 0; i < (uint32_t)w; i++) {
        ofs[i] = color;
    }
    ofs = g_display.fb_addr + w - 1;
    for (i = 0; i < (uint32_t)(h * 3 - 1); i++, ofs += w) {
        ofs[0] = color;
        ofs[1] = color;
    }
}

//
//    Draw a battery icon
//
void display_drawBatteryIcon(uint32_t color, int x, int y, int level,
                             uint32_t fillColor)
{
    uint32_t *ofs = g_display.fb_addr;
    int i, j;

    // Draw battery body wireframe
    for (i = x; i < x + 30; i++) {
        ofs[i + y * g_display.width] = color;        // Top border
        ofs[i + (y + 14) * g_display.width] = color; // Bottom border
    }
    for (j = y; j < y + 15; j++) {
        ofs[x + j * g_display.width] = color;      // Left border
        ofs[x + 29 + j * g_display.width] = color; // Right border
    }

    // Draw battery charge level
    int levelWidth = (level * 26) / 100;
    for (i = x + 3 + 26 - levelWidth; i < x + 1 + 26; i++) {
        for (j = y + 3; j < y + 12; j++) {
            ofs[i + j * g_display.width] = fillColor;
        }
    }

    // Draw battery head wireframe
    for (i = x - 4; i < x; i++) {
        for (j = y + 2; j < y + 13; j++) {
            ofs[i + j * g_display.width] = color;
        }
    }
}

void display_close(void)
{
    if (!display_keepPage)
        display_reset();
    display_free(&g_display);

    if (fb_fd >= 0)
        close(fb_fd);
}

#endif // DISPLAY_H__
