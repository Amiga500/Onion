#ifndef THEME_ACCENT_CACHE_H__
#define THEME_ACCENT_CACHE_H__

// Pictures hold few colours (Silky RedOnion's charging animation: 395 in
// 24 full screens, 7.4 million pixels), and recolouring a pixel to the
// accent (accent_recolourPixel) costs two colour space conversions in
// floating point: on the console the first round of the charging
// animation crawled. accent_recolourSurface remembers each pixel value it
// recoloured here, keyed on the raw value, so the rest cost a lookup.
// Open addressing: a value goes in the first free slot of the few after
// its own; when they are all taken, it replaces the one in its own slot.

#include <stdbool.h>
#include <stdint.h>

#define ACCENT_CACHE_SIZE 4096 // a power of two
#define ACCENT_CACHE_PROBES 8

typedef struct {
    uint32_t key[ACCENT_CACHE_SIZE];
    uint32_t val[ACCENT_CACHE_SIZE];
    bool used[ACCENT_CACHE_SIZE];
} AccentCache;

static inline unsigned accent_cacheSlot(uint32_t key)
{
    key ^= key >> 16;
    key *= 0x45d9f3bu;
    key ^= key >> 16;
    return key & (ACCENT_CACHE_SIZE - 1);
}

static inline bool accent_cacheGet(const AccentCache *c, uint32_t key, uint32_t *val)
{
    unsigned i = accent_cacheSlot(key);
    for (int n = 0; n < ACCENT_CACHE_PROBES; n++) {
        unsigned j = (i + n) & (ACCENT_CACHE_SIZE - 1);
        if (!c->used[j])
            return false;
        if (c->key[j] == key) {
            *val = c->val[j];
            return true;
        }
    }
    return false;
}

static inline void accent_cachePut(AccentCache *c, uint32_t key, uint32_t val)
{
    unsigned i = accent_cacheSlot(key), j = i;
    for (int n = 0; n < ACCENT_CACHE_PROBES; n++) {
        unsigned k = (i + n) & (ACCENT_CACHE_SIZE - 1);
        if (!c->used[k] || c->key[k] == key) {
            j = k;
            break;
        }
    }
    c->key[j] = key;
    c->val[j] = val;
    c->used[j] = true;
}

#endif // THEME_ACCENT_CACHE_H__
