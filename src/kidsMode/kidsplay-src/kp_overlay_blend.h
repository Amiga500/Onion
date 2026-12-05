/* KidsPlay's video overlay (Parent Menu > Other options > Video overlay)
 * blended into each 640x480 ARGB8888 frame.
 *
 * Every frame went through each overlay pixel with six multiplications and
 * three divisions: with the LCD grid (75 % of the pixels drawn) the audio
 * crackled and the video stuttered (Veuks, beta 9). The result is the same
 * to the bit: d * (255 - a) + o * a, divided by 255 and rounded, per
 * channel, alpha 255 where the overlay draws. On ARM with NEON 16 pixels at a time;
 * elsewhere two channels per multiplication. Rows the overlay leaves
 * transparent are skipped (kp_overlay_rows_used, once when it is loaded),
 * and an overlay in one colour is read as its alpha alone.
 *
 * Dependency-free: included by kidsplay_ui.inc and by test/test_kp_overlay.c.
 */
#ifndef KP_OVERLAY_BLEND_H
#define KP_OVERLAY_BLEND_H

#include <stdint.h>
#include <string.h>

#if defined(__ARM_NEON) || defined(__ARM_NEON__)
#include <arm_neon.h>
#define KP_OVERLAY_NEON 1
#endif

/* Whether each row has a pixel the overlay draws (alpha > 0). */
static inline void kp_overlay_rows_used(const uint32_t *overlay, int w, int h,
                                        uint8_t *rows)
{
    int x, y;
    for (y = 0; y < h; y++) {
        rows[y] = 0;
        for (x = 0; x < w; x++) {
            if (overlay[y * w + x] >> 24) {
                rows[y] = 1;
                break;
            }
        }
    }
}

/* One pixel: what the per-channel formula gives, two channels at a time.
 * Each 16-bit lane holds at most 255 * 255 + 128 + 254: no carry between
 * lanes. */
static inline uint32_t kp_overlay_blend_px(uint32_t d, uint32_t o)
{
    uint32_t a = o >> 24, inv = 255 - a;
    uint32_t rb = (d & 0x00ff00ffu) * inv + (o & 0x00ff00ffu) * a + 0x00800080u;
    uint32_t g = ((d >> 8) & 0xffu) * inv + ((o >> 8) & 0xffu) * a + 0x80u;
    rb = ((rb + ((rb >> 8) & 0x00ff00ffu)) >> 8) & 0x00ff00ffu;
    g = ((g + (g >> 8)) >> 8) & 0xffu;
    /* where the overlay is transparent the pixel stays as it was, its
     * alpha too (the colour does: d * 255 / 255) */
    return (a ? 0xff000000u : d & 0xff000000u) | rb | g << 8;
}

static inline void kp_overlay_blend_row(uint32_t *row, const uint32_t *over, int w)
{
    int x = 0;
#ifdef KP_OVERLAY_NEON
    const uint16x8_t half = vdupq_n_u16(128);
    for (; x + 16 <= w; x += 16) {
        uint8x16x4_t d = vld4q_u8((const uint8_t *)(row + x));
        uint8x16x4_t o = vld4q_u8((const uint8_t *)(over + x));
        uint8x16_t a = o.val[3];
        uint8x16_t inv = vmvnq_u8(a);
        int c;
        for (c = 0; c < 3; c++) {
            uint16x8_t lo = vmull_u8(vget_low_u8(d.val[c]), vget_low_u8(inv));
            uint16x8_t hi = vmull_u8(vget_high_u8(d.val[c]), vget_high_u8(inv));
            lo = vmlal_u8(lo, vget_low_u8(o.val[c]), vget_low_u8(a));
            hi = vmlal_u8(hi, vget_high_u8(o.val[c]), vget_high_u8(a));
            lo = vaddq_u16(lo, half);
            hi = vaddq_u16(hi, half);
            /* (x + (x >> 8)) >> 8, as kp_div255 */
            d.val[c] = vcombine_u8(vaddhn_u16(lo, vshrq_n_u16(lo, 8)),
                                   vaddhn_u16(hi, vshrq_n_u16(hi, 8)));
        }
        /* 255 where the overlay draws; the frame's alpha elsewhere */
        d.val[3] = vorrq_u8(d.val[3], vtstq_u8(a, a));
        vst4q_u8((uint8_t *)(row + x), d);
    }
#endif
    for (; x < w; x++)
        row[x] = kp_overlay_blend_px(row[x], over[x]);
}

/* An overlay in one colour (both of Kids Mode's are black, as most of
 * MiniCinema's): its alpha alone, a byte a pixel, is a quarter of what is
 * read on each frame. False when it has two colours or draws nothing. */
static inline int kp_overlay_one_colour(const uint32_t *overlay, int n, uint32_t *rgb)
{
    int i, found = 0;
    uint32_t colour = 0;
    for (i = 0; i < n; i++) {
        if (!(overlay[i] >> 24))
            continue;
        if (!found) {
            colour = overlay[i] & 0x00ffffffu;
            found = 1;
        }
        else if ((overlay[i] & 0x00ffffffu) != colour)
            return 0;
    }
    if (found && rgb)
        *rgb = colour;
    return found;
}

static inline void kp_overlay_alpha_plane(const uint32_t *overlay, int n, uint8_t *alpha)
{
    int i;
    for (i = 0; i < n; i++)
        alpha[i] = overlay[i] >> 24;
}

static inline void kp_overlay_blend_alpha_row(uint32_t *row, const uint8_t *alpha,
                                              uint32_t rgb, int w)
{
    int x = 0;
#ifdef KP_OVERLAY_NEON
    const uint16x8_t half = vdupq_n_u16(128);
    uint8x8_t colour[3];
    colour[0] = vdup_n_u8(rgb & 0xff);
    colour[1] = vdup_n_u8((rgb >> 8) & 0xff);
    colour[2] = vdup_n_u8((rgb >> 16) & 0xff);
    for (; x + 16 <= w; x += 16) {
        uint8x16x4_t d = vld4q_u8((const uint8_t *)(row + x));
        uint8x16_t a = vld1q_u8(alpha + x);
        uint8x16_t inv = vmvnq_u8(a);
        int c;
        for (c = 0; c < 3; c++) {
            uint16x8_t lo = vmull_u8(vget_low_u8(d.val[c]), vget_low_u8(inv));
            uint16x8_t hi = vmull_u8(vget_high_u8(d.val[c]), vget_high_u8(inv));
            lo = vmlal_u8(lo, colour[c], vget_low_u8(a));
            hi = vmlal_u8(hi, colour[c], vget_high_u8(a));
            lo = vaddq_u16(lo, half);
            hi = vaddq_u16(hi, half);
            d.val[c] = vcombine_u8(vaddhn_u16(lo, vshrq_n_u16(lo, 8)),
                                   vaddhn_u16(hi, vshrq_n_u16(hi, 8)));
        }
        d.val[3] = vorrq_u8(d.val[3], vtstq_u8(a, a));
        vst4q_u8((uint8_t *)(row + x), d);
    }
#endif
    for (; x < w; x++)
        row[x] = kp_overlay_blend_px(row[x], (uint32_t)alpha[x] << 24 | rgb);
}

/* The one-colour overlay: alpha from kp_overlay_alpha_plane, rgb from
 * kp_overlay_one_colour; rows as for kp_overlay_blend. */
static inline void kp_overlay_blend_alpha(uint8_t *pixels, int pitch, const uint8_t *alpha,
                                          uint32_t rgb, const uint8_t *rows, int w, int h)
{
    int y;
    if (!pixels || !alpha)
        return;
    for (y = 0; y < h; y++) {
        if (rows && !rows[y])
            continue;
        kp_overlay_blend_alpha_row((uint32_t *)(pixels + (long)y * pitch), alpha + (long)y * w, rgb, w);
    }
}

/* rows: from kp_overlay_rows_used, or NULL for every row */
static inline void kp_overlay_blend(uint8_t *pixels, int pitch, const uint32_t *overlay,
                                    const uint8_t *rows, int w, int h)
{
    int y;
    if (!pixels || !overlay)
        return;
    for (y = 0; y < h; y++) {
        if (rows && !rows[y])
            continue;
        kp_overlay_blend_row((uint32_t *)(pixels + (long)y * pitch), overlay + (long)y * w, w);
    }
}

/* One row of a new frame, uploaded in a single pass (KidsPlay's
 * upload_texture). With the overlay on, the texture was locked three times
 * a frame: the frame copied in, the whole texture read back for the clean
 * copy, then read and written again by the blend; the Mini's texture memory
 * is slow to read and the audio crackled (Veuks; MiniCinema, which never
 * reads it back, did not). Here the texture row (dst) is only written:
 * the source row goes to the clean copy (the OSD and the resume picture,
 * without the overlay) and is blended in scratch, ordinary memory.
 * clean and scratch may be NULL; over (ARGB) or alpha (one colour, rgb)
 * NULL for a row the overlay leaves transparent, both NULL for none. */
static inline void kp_overlay_upload_row(uint8_t *dst, const uint8_t *src, int w,
                                         uint8_t *clean, uint32_t *scratch,
                                         const uint32_t *over, const uint8_t *alpha,
                                         uint32_t rgb)
{
    size_t bytes = (size_t)w * 4;
    if (!dst || !src || w <= 0)
        return;
    if (clean)
        memcpy(clean, src, bytes);
    if (scratch && (over || alpha)) {
        memcpy(scratch, src, bytes);
        if (alpha)
            kp_overlay_blend_alpha_row(scratch, alpha, rgb, w);
        else
            kp_overlay_blend_row(scratch, over, w);
        memcpy(dst, scratch, bytes);
    } else {
        memcpy(dst, src, bytes);
    }
}

#endif /* KP_OVERLAY_BLEND_H */
