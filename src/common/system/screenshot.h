#ifndef SCREENSHOT_H__
#define SCREENSHOT_H__

#include <png/png.h>
#include <setjmp.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>

#include "./display.h"
#include "./romscreen_cover.h"
#include "./screenshot_path.h"
#include "./state.h"
#include "utils/config.h"
#include "utils/file.h"
#include "utils/hash.h"
#include "utils/log.h"
#include "utils/neon_pixel.h"
#include "utils/process.h"
#include "utils/str.h"

#define SCREENSHOT_PATH_MAX 512

bool __get_path_recent(char *path_out)
{
    char name[STR_MAX] = "";
    char *no_extension;

    system_state_update();

    if (system_state == MODE_GAME && (process_searchpid("retroarch") != 0 || process_searchpid("ra32") != 0)) {
        char file_path[STR_MAX];
        if (history_getRecentPath(file_path) != NULL) {
            no_extension = file_removeExtension(basename(file_path));
            if (no_extension != NULL) {
                strncpy(name, no_extension, sizeof(name) - 1);
                name[sizeof(name) - 1] = '\0';
                free(no_extension);
            }
        }
    }
    else if (system_state == MODE_SWITCHER)
        strncpy(name, "GameSwitcher", sizeof(name) - 1);
    else if (system_state == MODE_MAIN_UI)
        strncpy(name, "MainUI", sizeof(name) - 1);
    else if ((system_state == MODE_GAME || system_state == MODE_APPS) && exists(CMD_TO_RUN_PATH)) {
        char cmd[PATH_MAX + STR_MAX];
        if (!file_read_line(CMD_TO_RUN_PATH, cmd, sizeof(cmd)))
            return screenshot_numberedPath(path_out, SCREENSHOT_PATH_MAX, SCREENSHOTS_DIR, name);
        printf_debug("cmd: '%s'\n", cmd);

        char app_name[STR_MAX] = "";

        if (strstr(cmd, "; chmod") != NULL)
            state_getAppName(app_name, cmd);
        else {
            no_extension = file_removeExtension(basename(cmd));
            if (no_extension != NULL) {
                strncpy(app_name, no_extension, sizeof(app_name) - 1);
                app_name[sizeof(app_name) - 1] = '\0';
                free(no_extension);
            }
        }
        printf_debug("app: '%s'\n", app_name);
        strncpy(name, app_name, sizeof(name) - 1);
        name[sizeof(name) - 1] = '\0';
    }

    return screenshot_numberedPath(path_out, SCREENSHOT_PATH_MAX, SCREENSHOTS_DIR, name);
}

uint32_t *__screenshot_buffer(void)
{
    display_getRenderResolution();
    ioctl(fb_fd, FBIOGET_VSCREENINFO, &g_display.vinfo);
    ioctl(fb_fd, FBIOGET_FSCREENINFO, &g_display.finfo);

    int width = g_display.width;
    int height = g_display.height;
    if (width <= 0 || height <= 0)
        return NULL;

    int fb_stride_pixels = (int)(g_display.finfo.line_length / sizeof(uint32_t));
    if (fb_stride_pixels < width)
        fb_stride_pixels = width;

    size_t buffer_size = (size_t)width * (size_t)height * sizeof(uint32_t);
    uint32_t *buffer = (uint32_t *)malloc(buffer_size);
    if (buffer == NULL)
        return NULL;

    const uint32_t *fb = g_display.fb_addr + (long)g_display.vinfo.yoffset * fb_stride_pixels;
    for (int y = 0; y < height; y++) {
        memcpy(buffer + (size_t)y * (size_t)width,
               fb + (size_t)y * (size_t)fb_stride_pixels,
               (size_t)width * sizeof(uint32_t));
    }

    return buffer;
}

/**
 * @brief Screenshot (640x480x32bpp only, rotate180, png)
 * 
 * @param buffer pointer to the frame buffer
 * @param screenshot_path image file save path
 * @return true Screenshot was saved
 * @return false Screenshot was not saved
 */
bool screenshot_save_stride(const uint32_t *buffer, const char *screenshot_path,
                            bool do_rotate180, int src_stride_pixels)
{
    // make sure render resolution is up to date
    display_getRenderResolution();

    // Guard against zero dimensions — the VLA below would be UB otherwise
    if (buffer == NULL || g_display.width == 0 || g_display.height == 0)
        return false;

    int row_stride = (src_stride_pixels > 0) ? src_stride_pixels : g_display.width;

    uint32_t line_buffer[g_display.width], x, y;

    FILE *fp;
    png_structp png_ptr;
    png_infop info_ptr;

    // Written to "<path>.tmp" and renamed at the end: a write that fails
    // leaves the previous picture (the GameSwitcher's, for one) in place.
    char tmp_path[PATH_MAX];
    int n = snprintf(tmp_path, sizeof(tmp_path), "%s.tmp", screenshot_path);
    if (n < 0 || (size_t)n >= sizeof(tmp_path))
        return false;

    if (!(fp = file_open_ensure_path(tmp_path, "wb"))) {
        return false;
    }

    png_ptr = png_create_write_struct(PNG_LIBPNG_VER_STRING, 0, 0, 0);
    if (!png_ptr) {
        fclose(fp);
        remove(tmp_path);
        return false;
    }
    info_ptr = png_create_info_struct(png_ptr);
    if (!info_ptr) {
        png_destroy_write_struct(&png_ptr, NULL);
        fclose(fp);
        remove(tmp_path);
        return false;
    }

    // A write error (card full, I/O error) ends in libpng's error handler,
    // which without this aborts the process: keymon died, with the screen
    // left black after MENU+POWER, a game left paused or never closed by
    // the standby power-off or the low battery exit.
    if (setjmp(png_jmpbuf(png_ptr))) {
        png_destroy_write_struct(&png_ptr, &info_ptr);
        fclose(fp);
        remove(tmp_path);
        return false;
    }

    png_init_io(png_ptr, fp);
    png_set_IHDR(png_ptr, info_ptr, g_display.width, g_display.height, 8,
                 PNG_COLOR_TYPE_RGBA, PNG_INTERLACE_NONE,
                 PNG_COMPRESSION_TYPE_DEFAULT, PNG_FILTER_TYPE_DEFAULT);
    // Same picture, written about three times faster than with libpng's
    // defaults (level 6, five filters tried on every row).
    png_set_compression_level(png_ptr, 3);
    png_set_filter(png_ptr, PNG_FILTER_TYPE_BASE, PNG_FILTER_NONE);
    png_write_info(png_ptr, info_ptr);

    if (do_rotate180) {
        /* Bottom-to-top + reverse each row, then NEON ARGB→RGBA */
        for (y = 0; y < g_display.height; y++) {
            const uint32_t *row_start =
                (const uint32_t *)((const uint8_t *)buffer + (size_t)(g_display.height - 1 - y) * (size_t)row_stride * sizeof(uint32_t));
            for (x = 0; x < g_display.width; x++) {
                line_buffer[x] = row_start[g_display.width - 1 - x];
            }
            neon_swap_rb_inplace(line_buffer, g_display.width);
            /* Stock Onion forced opaque alpha on screenshots */
            for (x = 0; x < g_display.width; x++) {
                line_buffer[x] |= 0xFF000000;
            }
            png_write_row(png_ptr, (png_bytep)line_buffer);
        }
    }
    else {
        for (y = 0; y < g_display.height; y++) {
            const uint32_t *row =
                (const uint32_t *)((const uint8_t *)buffer + (size_t)y * (size_t)row_stride * sizeof(uint32_t));
            neon_argb_to_rgba(line_buffer, row, g_display.width);
            for (x = 0; x < g_display.width; x++) {
                line_buffer[x] |= 0xFF000000;
            }
            png_write_row(png_ptr, (png_bytep)line_buffer);
        }
    }

    png_write_end(png_ptr, info_ptr);
    png_destroy_write_struct(&png_ptr, &info_ptr);

    // fflush + fsync + rename + directory fsync; removes tmp on failure.
    return file_atomic_commit(fp, tmp_path, screenshot_path);
}

bool screenshot_save(const uint32_t *buffer, const char *screenshot_path, bool do_rotate180)
{
    return screenshot_save_stride(buffer, screenshot_path, do_rotate180, 0);
}

/**
 * @brief Save a tightly packed ARGB8888 buffer (width * height pixels) as PNG,
 *        atomically: the PNG is written to "<path>.tmp", fsynced, then renamed
 *        over <path> and the directory fsynced. An interrupted write never
 *        leaves a truncated PNG at <path>.
 *
 * Safe to call from a worker thread: unlike screenshot_save_stride() it does
 * not read or update g_display, so the caller's buffer size and the encoded
 * size can never disagree.
 */
// As screenshot_save_buffer_atomic, with a text chunk key=text before the
// picture data (none when key or text is NULL): the mark of a cover made
// here (romscreen_cover.h).
bool screenshot_save_buffer_atomic_text(const uint32_t *buffer, const char *path,
                                        uint32_t width, uint32_t height,
                                        const char *key, const char *text)
{
    if (buffer == NULL || path == NULL || width == 0 || height == 0)
        return false;

    char tmp_path[PATH_MAX];
    int n = snprintf(tmp_path, sizeof(tmp_path), "%s.tmp", path);
    if (n < 0 || (size_t)n >= sizeof(tmp_path))
        return false;

    uint32_t *line_buffer = (uint32_t *)malloc((size_t)width * sizeof(uint32_t));
    if (line_buffer == NULL)
        return false;

    FILE *fp = file_open_ensure_path(tmp_path, "wb");
    if (fp == NULL) {
        free(line_buffer);
        return false;
    }

    png_structp png_ptr = png_create_write_struct(PNG_LIBPNG_VER_STRING, 0, 0, 0);
    png_infop info_ptr = png_ptr ? png_create_info_struct(png_ptr) : NULL;
    if (png_ptr == NULL || info_ptr == NULL || setjmp(png_jmpbuf(png_ptr))) {
        // libpng error (e.g. SD write failure): drop the temp file and keep
        // whatever PNG was there before.
        png_destroy_write_struct(&png_ptr, &info_ptr);
        fclose(fp);
        remove(tmp_path);
        free(line_buffer);
        return false;
    }

    png_init_io(png_ptr, fp);
    png_set_IHDR(png_ptr, info_ptr, width, height, 8,
                 PNG_COLOR_TYPE_RGBA, PNG_INTERLACE_NONE,
                 PNG_COMPRESSION_TYPE_DEFAULT, PNG_FILTER_TYPE_DEFAULT);
    // Same picture, written about three times faster than with libpng's
    // defaults (level 6, five filters tried on every row).
    png_set_compression_level(png_ptr, 3);
    png_set_filter(png_ptr, PNG_FILTER_TYPE_BASE, PNG_FILTER_NONE);
    if (key != NULL && text != NULL) {
        png_text chunk;
        memset(&chunk, 0, sizeof(chunk));
        chunk.compression = PNG_TEXT_COMPRESSION_NONE;
        chunk.key = (png_charp)key;
        chunk.text = (png_charp)text;
        png_set_text(png_ptr, info_ptr, &chunk, 1);
    }
    png_write_info(png_ptr, info_ptr);

    for (uint32_t y = 0; y < height; y++) {
        neon_argb_to_rgba(line_buffer, buffer + (size_t)y * width, width);
        for (uint32_t x = 0; x < width; x++)
            line_buffer[x] |= 0xFF000000; // stock Onion forced opaque alpha
        png_write_row(png_ptr, (png_bytep)line_buffer);
    }

    png_write_end(png_ptr, info_ptr);
    png_destroy_write_struct(&png_ptr, &info_ptr);
    free(line_buffer);

    // fflush + fsync + rename + directory fsync; removes tmp on failure.
    return file_atomic_commit(fp, tmp_path, path);
}

bool screenshot_save_buffer_atomic(const uint32_t *buffer, const char *path,
                                   uint32_t width, uint32_t height)
{
    return screenshot_save_buffer_atomic_text(buffer, path, width, height, NULL, NULL);
}

// Whether the cover at path is one made here (its text chunk).
static bool _screenshot_coverIsOurs(const char *path)
{
    unsigned char head[ROMSCREEN_COVER_HEAD];
    FILE *fp = fopen(path, "rb");
    if (fp == NULL)
        return false;
    size_t n = fread(head, 1, sizeof(head), fp);
    fclose(fp);
    return romscreen_cover_isOurs(head, n);
}

bool __screenshot_perform(bool(get_path)(char *), pid_t p_id)
{
    bool retval = false;
    char path[SCREENSHOT_PATH_MAX];
    uint32_t *buffer;

    if (p_id != 0) {
        kill(p_id, SIGSTOP);
    }

    buffer = __screenshot_buffer();

    if (p_id != 0) {
        kill(p_id, SIGCONT);
    }

    if (buffer != NULL && get_path(path)) {
        retval = screenshot_save(buffer, path, true);
    }

    free(buffer);
    return retval;
}

pid_t get_game_pid(void)
{
    pid_t p_id = process_searchpid("retroarch");
    if (p_id == 0) {
        p_id = process_searchpid("drastic");
    }
    return p_id;
}

bool screenshot_recent(void)
{
    return __screenshot_perform(__get_path_recent, get_game_pid());
}

// The game's cover from the frame just saved as its GameSwitcher picture
// (see romscreen_cover.h): only with the option on, and only when the game
// has no cover yet. `buffer` is w x h, tightly packed ARGB; `rotate180` as
// the frame buffer is (keymon) or not (the GameSwitcher's own copy).
bool screenshot_romscreen_cover(const uint32_t *buffer, int w, int h, bool rotate180,
                                const char *rom_path)
{
    if (buffer == NULL || rom_path == NULL || w <= 0 || h <= 0 ||
        !config_flag_get(ROMSCREEN_COVER_FLAG))
        return false;

    // A game launched from Search: "<console>:<path>", as in state.h
    const char *colon = strchr(rom_path, ':');
    if (colon != NULL)
        rom_path = colon + 1;

    char cover[PATH_MAX];
    if (!romscreen_cover_path(rom_path, cover, sizeof(cover)))
        return false;
    // a picture already there: replaced only when it is a cover made here
    // and the option keeps them updated (never scraped or hand-made ones)
    bool there = exists(cover);
    if (!romscreen_cover_shouldWrite(there,
                                     there && _screenshot_coverIsOurs(cover),
                                     config_flag_get(ROMSCREEN_COVER_UPDATE_FLAG)))
        return false;

    int cw = 0, ch = 0;
    uint32_t *pixels = romscreen_cover_make(buffer, w, h, w, rotate180, &cw, &ch);
    bool saved = pixels != NULL &&
                 screenshot_save_buffer_atomic_text(pixels, cover, (uint32_t)cw, (uint32_t)ch,
                                                    ROMSCREEN_COVER_TEXT_KEY,
                                                    ROMSCREEN_COVER_TEXT);
    free(pixels);
    printf_debug("romscreen cover %s: %s\n", saved ? "saved" : "not saved", cover);
    return saved;
}

bool screenshot_system(void)
{
    pid_t p_id = get_game_pid();
    if (p_id == 0)
        return false;

    // As __screenshot_perform(history_getRomscreenPath, p_id), keeping the
    // frame for the cover.
    char path[SCREENSHOT_PATH_MAX];
    kill(p_id, SIGSTOP);
    uint32_t *buffer = __screenshot_buffer();
    kill(p_id, SIGCONT);

    bool retval = false;
    if (buffer != NULL && history_getRomscreenPath(path)) {
        retval = screenshot_save(buffer, path, true);
        char rom_path[STR_MAX];
        // The cover goes to the top entry of the recent list. Kids Mode
        // starts its games without adding them there (/tmp/kidsmode while
        // it runs): that entry is the parent's last game, which got a
        // picture of the child's game as its cover, for good.
        if (retval && config_flag_get(ROMSCREEN_COVER_FLAG) &&
            !exists("/tmp/kidsmode") &&
            history_getTopRecentPath(rom_path) != NULL)
            screenshot_romscreen_cover(buffer, g_display.width, g_display.height, true, rom_path);
    }
    free(buffer);
    return retval;
}

#endif // SCREENSHOT_H__
