#ifndef KIDS_ARTWORK_PREFETCH_H__
#define KIDS_ARTWORK_PREFETCH_H__

// kidui's carousel: the pictures next to the selected one prepared while
// nothing is pressed, so LEFT/RIGHT finds them in the artwork cache.
// Each step decoded, scaled and rotated its picture (a game's PNG, a
// video's poster) before anything moved on screen: 40-80 ms on the Mini,
// more for a poster seen the first time (Veuks asked for a faster Kids
// Mode). Dependency-free: tested on the PC (test/test_kids_prefetch.c).

#include <stdbool.h>
#include <stdint.h>

#define ARTWORK_PREFETCH_IDLE_MS 150
#define ARTWORK_PREFETCH_AHEAD 1u  // the next one in the direction of travel
#define ARTWORK_PREFETCH_BEHIND 2u // the one the other way

// Which picture to prepare now, or -1: none while a key was pressed in
// the last ARTWORK_PREFETCH_IDLE_MS, the one ahead (direction +1 = RIGHT,
// -1 = LEFT; the carousel wraps around) first, then the one behind, each
// once (`tried`, the bits already done for this selection; *bit gets the
// one to add). Nothing with fewer than two items; with two, ahead and
// behind are the same, prepared once.
static inline int artwork_prefetch_pick(int current, int count, int direction,
                                        uint32_t idle_ms, unsigned tried,
                                        unsigned *bit)
{
    if (count < 2 || current < 0 || current >= count ||
        idle_ms < ARTWORK_PREFETCH_IDLE_MS)
        return -1;
    int step = direction < 0 ? -1 : 1;
    int ahead = (current + step + count) % count;
    int behind = (current - step + count) % count;
    if (!(tried & ARTWORK_PREFETCH_AHEAD)) {
        if (bit)
            *bit = ARTWORK_PREFETCH_AHEAD | (behind == ahead ? ARTWORK_PREFETCH_BEHIND : 0u);
        return ahead;
    }
    if (!(tried & ARTWORK_PREFETCH_BEHIND)) {
        if (bit)
            *bit = ARTWORK_PREFETCH_BEHIND;
        return behind;
    }
    return -1;
}

// Holding LEFT/RIGHT (a step every 50 ms) each step waited for its picture
// to be decoded, so the carousel moved 8-12 items a second instead of 20.
// While the key repeats, a picture not in the cache is left out (the card
// without it, at once); it is decoded once no step has come for
// ARTWORK_SCROLL_SETTLE_MS, the key released or held at an end.
#define ARTWORK_SCROLL_SETTLE_MS 120

static inline bool artwork_scroll_settled(uint32_t now, uint32_t last_step)
{
    return (uint32_t)(now - last_step) >= ARTWORK_SCROLL_SETTLE_MS;
}

#endif // KIDS_ARTWORK_PREFETCH_H__
