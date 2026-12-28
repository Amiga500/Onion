#ifndef UTILS_PAGE_TURN_H__
#define UTILS_PAGE_TURN_H__

// A row of a page for a panel mounted upside down (utils/page_show.h)

#include <stdint.h>
#if defined(__ARM_NEON) || defined(__ARM_NEON__)
#include <arm_neon.h>
#define PAGE_TURN_NEON
#endif

// n pixels, the last first. For the screen's memory: a page in 1.0 ms on a
// Mini Plus, 1.4 without NEON; to ordinary memory it is the plain loop that is
// faster, 1.5 against 1.9.
static inline void page_turnRow(uint32_t *to, const uint32_t *from, int n)
{
    int i = 0;
#ifdef PAGE_TURN_NEON
    for (; i + 8 <= n; i += 8) {
        if (i % 16 == 0 && n - i >= 48) // read backwards: not foreseen
            __builtin_prefetch(from + n - i - 48);
        const uint32x4_t a = vrev64q_u32(vld1q_u32(from + n - i - 4)), b = vrev64q_u32(vld1q_u32(from + n - i - 8));
        vst1q_u32(to + i, vcombine_u32(vget_high_u32(a), vget_low_u32(a)));
        vst1q_u32(to + i + 4, vcombine_u32(vget_high_u32(b), vget_low_u32(b)));
    }
#endif
    for (; i < n; i++)
        to[i] = from[n - 1 - i];
}

#endif // UTILS_PAGE_TURN_H__
