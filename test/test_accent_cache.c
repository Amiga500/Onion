/**
 * @file test_accent_cache.c
 * @brief Each colour of a picture recoloured once (theme/accent_cache.h)
 *
 * accent_recolourSurface remembers the pixel values it recoloured: the
 * first round of the charging animation crawled on the console while every
 * pixel went through accent_recolourPixel (395 colours in 7.4 million
 * pixels). A value put is found again, also next to another on the same
 * slot; a value never put is not.
 *
 * Build and run: make -f Makefile.unit test_accent_cache
 */
#include "onion_test.h"
#include <stdlib.h>

#include "theme/accent_cache.h"

TEST(a_colour_put_is_found)
{
    AccentCache *c = calloc(1, sizeof(AccentCache));
    uint32_t v = 0;
    ASSERT_FALSE(accent_cacheGet(c, 0x9E2C45, &v));
    accent_cachePut(c, 0x9E2C45, 0xA83A78);
    ASSERT_TRUE(accent_cacheGet(c, 0x9E2C45, &v));
    ASSERT_EQ(v, 0xA83A78u);
    // black, the most common pixel, is a key like any other
    ASSERT_FALSE(accent_cacheGet(c, 0, &v));
    accent_cachePut(c, 0, 0);
    ASSERT_TRUE(accent_cacheGet(c, 0, &v));
    ASSERT_EQ(v, 0u);
    free(c);
}

/* two colours on the same slot are both kept (the charging frames have
 * such pairs side by side, and a direct-mapped cache thrashed on them) */
TEST(colours_on_the_same_slot_are_both_kept)
{
    AccentCache *c = calloc(1, sizeof(AccentCache));
    uint32_t a = 0x123456, b = a + 1, v;
    while (accent_cacheSlot(b) != accent_cacheSlot(a))
        b++;
    accent_cachePut(c, a, 1);
    accent_cachePut(c, b, 2);
    ASSERT_TRUE(accent_cacheGet(c, a, &v));
    ASSERT_EQ(v, 1u);
    ASSERT_TRUE(accent_cacheGet(c, b, &v));
    ASSERT_EQ(v, 2u);
    free(c);
}

/* a full run of slots: the newest replaces the one in its own slot */
TEST(a_full_run_replaces_the_own_slot)
{
    AccentCache *c = calloc(1, sizeof(AccentCache));
    uint32_t keys[ACCENT_CACHE_PROBES + 1], k = 1, v;
    unsigned slot = accent_cacheSlot(k);
    int n = 0;
    for (; n <= ACCENT_CACHE_PROBES; k++)
        if (accent_cacheSlot(k) == slot)
            keys[n++] = k;
    for (n = 0; n <= ACCENT_CACHE_PROBES; n++)
        accent_cachePut(c, keys[n], n + 100);
    ASSERT_FALSE(accent_cacheGet(c, keys[0], &v));
    ASSERT_TRUE(accent_cacheGet(c, keys[ACCENT_CACHE_PROBES], &v));
    ASSERT_EQ(v, (uint32_t)(ACCENT_CACHE_PROBES + 100));
    ASSERT_TRUE(accent_cacheGet(c, keys[1], &v));
    free(c);
}

static char *read_all(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (f == NULL)
        return NULL;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    char *s = malloc(n + 1);
    size_t got = fread(s, 1, n, f);
    s[got] = '\0';
    fclose(f);
    return s;
}

/* accent_recolourSurface looks a value up before recolouring it */
TEST(the_surface_recolour_uses_the_cache)
{
    char *src = read_all("../src/common/theme/render/accent_surface.h");
    ASSERT_TRUE(src != NULL);
    char *get = strstr(src, "accent_cacheGet(cache, v, &out)");
    char *pixel = strstr(src, "accent_recolourPixel(&r, &g, &b)");
    char *put = strstr(src, "accent_cachePut(cache, v, out)");
    ASSERT_TRUE(get != NULL && pixel != NULL && put != NULL);
    ASSERT_TRUE(get < pixel && pixel < put);
    free(src);
}

int main(void)
{
    RUN_TEST(a_colour_put_is_found);
    RUN_TEST(colours_on_the_same_slot_are_both_kept);
    RUN_TEST(a_full_run_replaces_the_own_slot);
    RUN_TEST(the_surface_recolour_uses_the_cache);
    TEST_REPORT();
    return test_failures;
}
