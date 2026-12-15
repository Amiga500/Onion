#ifndef RENDER_ROUND_AA_H__
#define RENDER_ROUND_AA_H__

/* Smooth edges for the rounded shapes of the new look (switches, the
 * selection, dialogs). How much of a pixel a rounded rectangle covers, so
 * its corners can be blended instead of cut to whole pixels (Rob: the
 * toggles looked pixelated). SDL-free so it can be unit tested. */

#include <stdbool.h>
#include <stdint.h>

#define ROUND_AA_SAMPLES 16 // a pixel is looked at in 4 x 4 points

/* Points (0..ROUND_AA_SAMPLES) of pixel (x, y) inside a w x h rectangle
 * whose corners are rounded with radius r. Pixels outside the corners'
 * squares are always whole. */
static inline int roundAA_coverage(int w, int h, int r, int x, int y)
{
    if (x < 0 || y < 0 || x >= w || y >= h)
        return 0;
    if (r <= 0)
        return ROUND_AA_SAMPLES;
    // In eighths of a pixel: a point's middle is 8x + 2i + 1.
    int cx = x < r ? 8 * r : (x >= w - r ? 8 * (w - r) : -1);
    int cy = y < r ? 8 * r : (y >= h - r ? 8 * (h - r) : -1);
    if (cx < 0 || cy < 0)
        return ROUND_AA_SAMPLES;
    long rr = 64L * r * r;
    int n = 0;
    for (int j = 0; j < 4; j++) {
        long dy = 8L * y + 2 * j + 1 - cy;
        // only the half away from the rectangle's middle is cut
        if ((y < r && dy > 0) || (y >= h - r && dy < 0))
            dy = 0;
        for (int i = 0; i < 4; i++) {
            long dx = 8L * x + 2 * i + 1 - cx;
            if ((x < r && dx > 0) || (x >= w - r && dx < 0))
                dx = 0;
            if (dx * dx + dy * dy <= rr)
                n++;
        }
    }
    return n;
}

/* A picture with rounded corners, put on a 32-bit screen: what is under the
 * corners is kept before the picture is drawn, then put back over it, the
 * curve's pixels blended (each byte on its own, whatever the colour order).
 * pix: the picture's top left pixel on screen, pitch: a screen row in
 * pixels, w x h the picture, r the radius (at most half of w and of h).
 * saved: room for 4 * r * r pixels. */
static inline void roundAA_cornerOrigin(int corner, int w, int h, int r, int *ox, int *oy)
{
    *ox = (corner & 1) ? w - r : 0;
    *oy = (corner & 2) ? h - r : 0;
}

static inline void roundAA_saveCorners(const uint32_t *pix, int pitch, int w, int h, int r,
                                       uint32_t *saved)
{
    for (int c = 0; c < 4; c++) {
        int ox, oy;
        roundAA_cornerOrigin(c, w, h, r, &ox, &oy);
        for (int y = 0; y < r; y++)
            for (int x = 0; x < r; x++)
                saved[(c * r + y) * r + x] = pix[(oy + y) * pitch + ox + x];
    }
}

static inline uint32_t roundAA_mix(uint32_t fg, uint32_t bg, int cov)
{
    uint32_t out = 0;
    for (int shift = 0; shift < 32; shift += 8) {
        int f = (fg >> shift) & 0xff, b = (bg >> shift) & 0xff;
        out |= (uint32_t)(b + (f - b) * cov / ROUND_AA_SAMPLES) << shift;
    }
    return out;
}

static inline void roundAA_putCornersBack(uint32_t *pix, int pitch, int w, int h, int r,
                                          const uint32_t *saved)
{
    for (int c = 0; c < 4; c++) {
        int ox, oy;
        roundAA_cornerOrigin(c, w, h, r, &ox, &oy);
        for (int y = 0; y < r; y++)
            for (int x = 0; x < r; x++) {
                int cov = roundAA_coverage(w, h, r, ox + x, oy + y);
                uint32_t *p = &pix[(oy + y) * pitch + ox + x];
                if (cov < ROUND_AA_SAMPLES)
                    *p = roundAA_mix(*p, saved[(c * r + y) * r + x], cov);
            }
    }
}

/* The windows' panel: black at 45 %, as Open MainUI draws behind its
 * previews (Rob's preview.json), always with rounded corners. */
#define ROUND_PANEL_ALPHA 115 // of 255
#define ROUND_PANEL_RADIUS 14 // in 640 x 480 pixels, as the menus

/* fg over bg, k of 256 (each byte on its own) */
static inline uint32_t roundAA_mix256(uint32_t fg, uint32_t bg, int k)
{
    uint32_t out = 0;
    for (int shift = 0; shift < 32; shift += 8) {
        int f = (fg >> shift) & 0xff, b = (bg >> shift) & 0xff;
        out |= (uint32_t)(b + (f - b) * k / 256) << shift;
    }
    return out;
}

/* A see-through panel: colour laid at alpha (of 255) over a w x h box
 * whose corners are rounded with radius r, the curve fading out. Only the
 * box's pixels in [x0, x1) x [y0, y1) are touched (the part that is on
 * screen, x0 and y0 at least 0); pix is the box's pixel (x0, y0) and
 * pitch a row in pixels. */
static inline void roundAA_fillPanel(uint32_t *pix, int pitch, int w, int h, int r, uint32_t colour,
                                     int alpha, int x0, int y0, int x1, int y1)
{
    if (r * 2 > w)
        r = w / 2;
    if (r * 2 > h)
        r = h / 2;
    if (x0 < 0) { // pix stays the box's pixel (x0, y0)
        pix -= x0;
        x0 = 0;
    }
    if (y0 < 0) {
        pix -= (long)y0 * pitch;
        y0 = 0;
    }
    if (x1 > w)
        x1 = w;
    if (y1 > h)
        y1 = h;
    int whole = alpha * 256 / 255;
    for (int y = y0; y < y1; y++) {
        bool middle_row = y >= r && y < h - r;
        for (int x = x0; x < x1; x++) {
            // only the four corners' squares need their coverage worked out
            int k = whole;
            if (!middle_row && (x < r || x >= w - r)) {
                int cov = roundAA_coverage(w, h, r, x, y);
                if (cov == 0)
                    continue;
                k = cov * alpha * 256 / (ROUND_AA_SAMPLES * 255);
            }
            uint32_t *p = &pix[(y - y0) * pitch + (x - x0)];
            *p = roundAA_mix256(colour, *p, k);
        }
    }
}

/* A rounded frame, border pixels wide, round a w x h box (radius r): the
 * colour where the box is and its inside (inset by border) is not. Only
 * the box's pixels in [x0, x1) x [y0, y1) are touched (x0 and y0 at least
 * 0); pix is the box's pixel (x0, y0). */
static inline void roundAA_strokeFrame(uint32_t *pix, int pitch, int w, int h, int r, int border,
                                       uint32_t colour, int x0, int y0, int x1, int y1)
{
    if (r * 2 > w)
        r = w / 2;
    if (r * 2 > h)
        r = h / 2;
    int ir = r > border ? r - border : 0;
    if (x0 < 0) { // pix stays the box's pixel (x0, y0)
        pix -= x0;
        x0 = 0;
    }
    if (y0 < 0) {
        pix -= (long)y0 * pitch;
        y0 = 0;
    }
    if (x1 > w)
        x1 = w;
    if (y1 > h)
        y1 = h;
    for (int y = y0; y < y1; y++)
        for (int x = x0; x < x1; x++) {
            // only near the edges: the inside is whole there
            if (x >= border + ir && x < w - border - ir && y >= border && y < h - border)
                continue;
            if (y >= border + ir && y < h - border - ir && x >= border && x < w - border)
                continue;
            int cov = roundAA_coverage(w, h, r, x, y) -
                      roundAA_coverage(w - 2 * border, h - 2 * border, ir, x - border, y - border);
            if (cov <= 0)
                continue;
            uint32_t *p = &pix[(y - y0) * pitch + (x - x0)];
            *p = roundAA_mix256(colour, *p, cov * 256 / ROUND_AA_SAMPLES);
        }
}

/* For a window made apart and laid on the framebuffer later (keymon's
 * messages, osd.h): its pixels are premultiplied 0xAARRGGBB, made by
 * roundAA_fillPanel on a clear (0) surface and roundAA_textPixel. */

/* Text of colour rgb (0xRRGGBB) covering t (of 255) of a pixel */
static inline uint32_t roundAA_textPixel(uint32_t dst, uint32_t rgb, int t)
{
    return roundAA_mix256(0xFF000000u | rgb, dst, t * 256 / 255);
}

/* A premultiplied pixel over what the screen shows there */
static inline uint32_t roundAA_over(uint32_t src, uint32_t bg)
{
    int a = src >> 24;
    if (a == 255)
        return src;
    uint32_t out = 0xFF000000u;
    for (int shift = 0; shift < 24; shift += 8) {
        int c = ((src >> shift) & 0xff) + ((bg >> shift) & 0xff) * (255 - a) / 255;
        out |= (uint32_t)(c > 255 ? 255 : c) << shift;
    }
    return out;
}

/* The pixels of a row that are not clear (alpha 0): [*x0, *x1), empty
 * (x0 == x1) when the whole row is clear */
static inline void roundAA_rowSpan(const uint32_t *row, int w, int *x0, int *x1)
{
    int a = 0, b = w;
    while (a < w && (row[a] >> 24) == 0)
        a++;
    while (b > a && (row[b - 1] >> 24) == 0)
        b--;
    *x0 = a;
    *x1 = b;
}

#endif // RENDER_ROUND_AA_H__
