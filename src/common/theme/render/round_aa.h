#ifndef RENDER_ROUND_AA_H__
#define RENDER_ROUND_AA_H__

/* Smooth edges for the rounded shapes of the new look (switches, the
 * selection, dialogs). How much of a pixel a rounded rectangle covers, so
 * its corners can be blended instead of cut to whole pixels (Rob: the
 * toggles looked pixelated). SDL-free so it can be unit tested. */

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

#endif // RENDER_ROUND_AA_H__
