#ifndef INFOPANEL_DIALOG_MODE_H__
#define INFOPANEL_DIALOG_MODE_H__

// A plain message of infoPanel ("Not available for this game", "Script
// not found", Netplay's questions...) in the dialog box of the other
// confirmations (theme/render/dialog.h), over the screen that was shown,
// instead of one line on a whole page with a header and a footer (dialog
// audit, Amiga500).

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

// Longer messages stay on the full page: in the box their font would be
// shrunk to fit five lines.
#define INFOPANEL_DIALOG_MAX_LINES 6

// Lines of a message, counting both real line breaks and the two
// characters "\n" that scripts pass (sh does not turn them into one).
static inline int infoPanel_lineCount(const char *message)
{
    if (message == NULL || message[0] == '\0')
        return 0;
    int lines = 1;
    for (const char *p = message; *p; p++) {
        if (*p == '\n')
            lines++;
        else if (p[0] == '\\' && p[1] == 'n') {
            lines++;
            p++;
        }
    }
    return lines;
}

// The dialog box is used for a message that is not:
// - --persistent: the Loading/saving screen "Message only" (the theme's
//   full panel is that option's look), and the status lines Netplay and
//   the Scraper show one after the other: each infoPanel starts from the
//   screen the last one left, so in the box the screen got darker each
//   time and the wider boxes before stayed around it (Fable review);
// - longer than INFOPANEL_DIALOG_MAX_LINES lines.
// Pictures, the card and --romscreen are decided before this.
static inline bool infoPanel_useDialog(const char *title, const char *message, bool persistent)
{
    (void)title;
    if (message == NULL || message[0] == '\0')
        return false;
    if (persistent)
        return false;
    return infoPanel_lineCount(message) <= INFOPANEL_DIALOG_MAX_LINES;
}

// The dialog's buttons: none when it does not wait (--auto), B and A for a
// question (Netplay's: B exits with 255), A alone and centred for a notice
// with nothing to cancel (--ok: "Kids Mode could not start", "Port not
// started"...; robcodedev, 10/12/2026). B still closes it.
#define INFOPANEL_BUTTONS_NONE 0
#define INFOPANEL_BUTTONS_B_A 1
#define INFOPANEL_BUTTONS_A 2

static inline int infoPanel_dialogButtons(bool wait_confirm, bool ok_only)
{
    if (!wait_confirm)
        return INFOPANEL_BUTTONS_NONE;
    return ok_only ? INFOPANEL_BUTTONS_A : INFOPANEL_BUTTONS_B_A;
}

// The two characters "\n" made into a line break, in place.
static inline void infoPanel_unescapeNewlines(char *message)
{
    if (message == NULL)
        return;
    char *out = message;
    for (const char *p = message; *p; p++) {
        if (p[0] == '\\' && p[1] == 'n') {
            *out++ = '\n';
            p++;
        }
        else
            *out++ = *p;
    }
    *out = '\0';
}

// A page of the framebuffer (stride in pixels) turned 180 degrees into
// w x h pixels: the panel is mounted upside down.
static inline void infoPanel_rotate180(uint32_t *dst, const uint32_t *src, int w, int h, int src_stride)
{
    for (int y = 0; y < h; y++) {
        const uint32_t *row = src + (size_t)y * (size_t)src_stride;
        uint32_t *out = dst + (size_t)(h - 1 - y) * (size_t)w;
        for (int x = 0; x < w; x++)
            out[w - 1 - x] = row[x];
    }
}

// True when every pixel is black (alpha ignored): nothing to show behind
// the box, the theme's background is used instead.
static inline bool infoPanel_allBlack(const uint32_t *pixels, size_t count)
{
    for (size_t i = 0; i < count; i++)
        if (pixels[i] & 0x00FFFFFF)
            return false;
    return true;
}

#ifdef PLATFORM_MIYOOMINI
#include <fcntl.h>
#include <linux/fb.h>
#include <stdlib.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <unistd.h>

// The page shown now, read before init(): display_init() pans back to page
// 0, which can hold an older frame. Returns w x h pixels (malloc'd, upright)
// or NULL.
static inline uint32_t *infoPanel_captureShownPage(int *w_out, int *h_out)
{
    uint32_t *pixels = NULL;
    int fd = open("/dev/fb0", O_RDONLY);
    if (fd < 0)
        return NULL;
    struct fb_var_screeninfo vinfo;
    struct fb_fix_screeninfo finfo;
    if (ioctl(fd, FBIOGET_VSCREENINFO, &vinfo) == 0 && ioctl(fd, FBIOGET_FSCREENINFO, &finfo) == 0 &&
        vinfo.bits_per_pixel == 32 && vinfo.xres > 0 && vinfo.yres > 0 &&
        finfo.line_length >= vinfo.xres * 4 &&
        (size_t)(vinfo.yoffset + vinfo.yres) * finfo.line_length <= finfo.smem_len) {
        void *fb = mmap(NULL, finfo.smem_len, PROT_READ, MAP_SHARED, fd, 0);
        if (fb != MAP_FAILED) {
            int w = (int)vinfo.xres, h = (int)vinfo.yres;
            pixels = (uint32_t *)malloc((size_t)w * (size_t)h * sizeof(uint32_t));
            if (pixels != NULL) {
                const uint32_t *page = (const uint32_t *)((const uint8_t *)fb + (size_t)vinfo.yoffset * finfo.line_length);
                infoPanel_rotate180(pixels, page, w, h, (int)(finfo.line_length / 4));
                *w_out = w;
                *h_out = h;
            }
            munmap(fb, finfo.smem_len);
        }
    }
    close(fd);
    return pixels;
}
#else
static inline uint32_t *infoPanel_captureShownPage(int *w_out, int *h_out)
{
    (void)w_out;
    (void)h_out;
    return NULL;
}
#endif

#endif // INFOPANEL_DIALOG_MODE_H__
