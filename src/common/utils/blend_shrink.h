#ifndef BLEND_SHRINK_H__
#define BLEND_SHRINK_H__

// A see-through picture laid over an opaque one, and a picture made smaller,
// on 32-bit pixels: what the Look editor's previews are made of. SDL's own
// blend took 6 ms for one card of the home screen on a Mini Plus. The plain
// loops give the same pixels, and are what a computer runs.

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#if defined(__ARM_NEON) || defined(__ARM_NEON__)
#include <arm_neon.h>
#define BLEND_SHRINK_NEON 1
#endif

static inline uint32_t blend_mix(uint32_t s, uint32_t d, uint32_t a)
{
    const uint32_t t = s * a + d * (255 - a) + 128;
    return (t + (t >> 8)) >> 8;
}

// count pixels of src over dst, the alpha in src's highest byte. swap: red
// and blue are the other way round in dst. dst's highest byte stays.
static inline void blend_over_plain(uint32_t *dst, const uint32_t *src, int count, bool swap)
{
    for (int i = 0; i < count; i++) {
        uint32_t s = src[i];
        const uint32_t d = dst[i], a = s >> 24;
        if (a == 0)
            continue;
        if (swap)
            s = (s & 0xff00ff00) | (s >> 16 & 0xff) | (s & 0xff) << 16;
        dst[i] = (d & 0xff000000) | blend_mix(s >> 16 & 0xff, d >> 16 & 0xff, a) << 16 |
                 blend_mix(s >> 8 & 0xff, d >> 8 & 0xff, a) << 8 | blend_mix(s & 0xff, d & 0xff, a);
    }
}

static inline void blend_over(uint32_t *dst, const uint32_t *src, int count, bool swap)
{
#ifdef BLEND_SHRINK_NEON
    for (; count >= 8; count -= 8, src += 8, dst += 8) {
        __builtin_prefetch(src + 48);
        uint8x8x4_t s = vld4_u8((const uint8_t *)src);
        const uint64_t alpha = vget_lane_u64(vreinterpret_u64_u8(s.val[3]), 0);
        if (alpha == 0) // most of a card or a bar's corners
            continue;
        if (swap) {
            const uint8x8_t t = s.val[0];
            s.val[0] = s.val[2];
            s.val[2] = t;
        }
        uint8x8x4_t d = vld4_u8((const uint8_t *)dst);
        if (alpha == ~0ull)
            for (int c = 0; c < 3; c++)
                d.val[c] = s.val[c];
        else {
            const uint8x8_t rest = vmvn_u8(s.val[3]);
            for (int c = 0; c < 3; c++) {
                const uint16x8_t t = vmlal_u8(vmull_u8(s.val[c], s.val[3]), d.val[c], rest);
                d.val[c] = vraddhn_u16(t, vrshrq_n_u16(t, 8));
            }
        }
        vst4_u8((uint8_t *)dst, d);
    }
#endif
    blend_over_plain(dst, src, count, swap);
}

// The mean of some rows of count pixels, pitch bytes apart, each with its
// share: 256 all together
static inline void shrink_down_plain(uint32_t *to, const void *rows, int pitch, const uint32_t *share, int n, int count)
{
    for (int x = 0; x < count; x++) {
        uint32_t even = 0x00800080, odd = 0x00800080; // two channels each
        for (int k = 0; k < n; k++) {
            const uint32_t p = ((const uint32_t *)((const uint8_t *)rows + k * pitch))[x];
            even += (p & 0x00ff00ff) * share[k];
            odd += (p >> 8 & 0x00ff00ff) * share[k];
        }
        to[x] = (even >> 8 & 0x00ff00ff) | (odd & 0xff00ff00);
    }
}

static inline void shrink_down(uint32_t *to, const void *rows, int pitch, const uint32_t *share, int n, int count)
{
    int x = 0;
#ifdef BLEND_SHRINK_NEON
    for (; x + 4 <= count; x += 4) {
        uint16x8_t sum = vdupq_n_u16(128);
        for (int k = 0; k < n; k++) {
            const uint8_t *row = (const uint8_t *)rows + k * pitch + x * 4;
            __builtin_prefetch(row + 128);
            sum = vmlaq_n_u16(sum, vmovl_u8(vld1_u8(row)), share[k]);
        }
        uint16x8_t next = vdupq_n_u16(128);
        for (int k = 0; k < n; k++)
            next = vmlaq_n_u16(next, vmovl_u8(vld1_u8((const uint8_t *)rows + k * pitch + x * 4 + 8)), share[k]);
        vst1q_u8((uint8_t *)(to + x), vcombine_u8(vshrn_n_u16(sum, 8), vshrn_n_u16(next, 8)));
    }
#endif
    shrink_down_plain(to + x, (const uint8_t *)rows + x * 4, pitch, share, n, count - x);
}

// The mean of n pixels side by side, each with its share
static inline uint32_t shrink_across_plain(const uint32_t *px, const uint32_t *share, int n)
{
    uint32_t even = 0x00800080, odd = 0x00800080;
    for (int k = 0; k < n; k++) {
        even += (px[k] & 0x00ff00ff) * share[k];
        odd += (px[k] >> 8 & 0x00ff00ff) * share[k];
    }
    return (even >> 8 & 0x00ff00ff) | (odd & 0xff00ff00);
}

static inline void shrink_across(uint32_t *to, const uint32_t *px, const uint32_t *share, int n)
{
#ifdef BLEND_SHRINK_NEON
    // from memory to memory: what goes through the other registers waits
    uint16x4_t sum = vdup_n_u16(128);
    for (int k = 0; k < n; k++)
        sum = vmla_u16(sum, vget_low_u16(vmovl_u8(vreinterpret_u8_u32(vld1_dup_u32(px + k)))), vld1_dup_u16((const uint16_t *)(share + k)));
    vst1_lane_u32(to, vreinterpret_u32_u8(vshrn_n_u16(vcombine_u16(sum, sum), 8)), 0);
#else
    *to = shrink_across_plain(px, share, n);
#endif
}

#endif // BLEND_SHRINK_H__
