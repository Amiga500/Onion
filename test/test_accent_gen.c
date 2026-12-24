/**
 * @file test_accent_gen.c
 * @brief The custom accent's pictures, made as the generator makes them
 *
 * Runs theme/accent_gen.h, the steps src/accentgen takes on the console
 * for Tweaks' custom colour, on every line of res/accent/editor/recipe.txt
 * for each of the 14 colours tools/accent/gen_accent.py made, and compares
 * the result with that colour's picture: the same, pixel for pixel (Dark's
 * cards, from two layers, 1 off at most). Also the palette line (light and
 * dark shades) against palette.txt.
 *
 * Build and run: make -f Makefile.unit test_accent_gen
 */
#include "onion_test.h"
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#include "../src/pngresize/stb_image.h"

#include "../src/tweaks/accent_order.h"
#include "theme/accent_gen.h"

#define RES "../static/build/.tmp_update/res/accent"
// the colours with pictures come first in palette.txt, red the first (the
// theme's own); the others are made on the console
#define WITH_PICTURES ACCENT_WITH_PICTURES
#define THEME "../static/build/Themes/Silky RedOnion"

static uint8_t *load(const char *spec, int *w, int *h)
{
    char path[1024];
    int n;
    if (strncmp(spec, "theme:", 6) == 0)
        snprintf(path, sizeof(path), THEME "/%s", spec + 6);
    else if (strncmp(spec, "red:", 4) == 0)
        snprintf(path, sizeof(path), RES "/red/%s", spec + 4);
    else if (strncmp(spec, "editor:", 7) == 0)
        snprintf(path, sizeof(path), RES "/editor/%s", spec + 7);
    else
        snprintf(path, sizeof(path), RES "/%s", spec);
    return stbi_load(path, w, h, &n, 4);
}

typedef struct {
    char name[32];
    uint32_t rgb[3];
} Colour;

static int palette(Colour *out, int max)
{
    FILE *f = fopen(RES "/palette.txt", "r");
    if (f == NULL)
        return 0;
    char line[128];
    int n = 0;
    while (n < max && fgets(line, sizeof(line), f)) {
        unsigned int a, l, d;
        if (line[0] == '#' || sscanf(line, "%31s %6x %6x %6x", out[n].name, &a, &l, &d) != 4)
            continue;
        out[n].rgb[0] = a, out[n].rgb[1] = l, out[n].rgb[2] = d;
        n++;
    }
    fclose(f);
    return n;
}

TEST(the_palette_shades_as_the_generator)
{
    Colour c[32];
    int n = palette(c, 32);
    ASSERT_EQ(n, ACCENT_COUNT - 1); // and Custom, not in the file
    for (int i = 1; i < n; i++) {
        uint32_t got[3];
        agen_palette(c[i].rgb[0], got);
        if (got[1] != c[i].rgb[1] || got[2] != c[i].rgb[2])
            fprintf(stderr, "    %s: %06X %06X, palette.txt %06X %06X\n", c[i].name, got[1], got[2], c[i].rgb[1], c[i].rgb[2]);
        ASSERT_EQ(got[1], c[i].rgb[1]);
        ASSERT_EQ(got[2], c[i].rgb[2]);
    }
}

TEST(every_picture_as_the_generator)
{
    Colour c[32];
    int n = palette(c, 32);
    ASSERT_TRUE(n > WITH_PICTURES);
    n = WITH_PICTURES;
    FILE *f = fopen(RES "/editor/recipe.txt", "r");
    ASSERT_TRUE(f != NULL);
    if (f == NULL)
        return;
    char line[1024];
    int lines = 0, checked = 0, bad = 0;
    while (fgets(line, sizeof(line), f)) {
        AgenLine l;
        if (!agen_parseLine(line, &l))
            continue;
        lines++;
        for (int i = 1; i < n; i++) {
            char want_spec[512];
            snprintf(want_spec, sizeof(want_spec), "%s/%s", c[i].name, l.out);
            int ww, wh;
            uint8_t *want = load(want_spec, &ww, &wh);
            if (want == NULL) {
                fprintf(stderr, "    missing %s\n", want_spec);
                bad++;
                continue;
            }
            int w = AGEN_GRADIENT_W, h = AGEN_GRADIENT_H, w2, h2;
            uint8_t *got = NULL, *src2 = NULL;
            if (l.op == AGEN_GRADIENT)
                got = malloc((size_t)w * h * 4), agen_gradient(got, (const uint8_t[3]){c[i].rgb[0] >> 16, c[i].rgb[0] >> 8, c[i].rgb[0]});
            else {
                got = load(l.src, &w, &h);
                if (l.op == AGEN_LIN)
                    src2 = load(l.src2, &w2, &h2);
                if (got != NULL && (l.op != AGEN_LIN || src2 != NULL))
                    agen_apply(&l, got, src2, w, h, c[i].rgb[0]);
            }
            // Soft's glow is enlarged from a small picture and its icons
            // are of a mixed colour: a rounding more
            int tol = l.op != AGEN_LIN ? 0 : strncmp(l.out, "soft/", 5) == 0 ? 2 : 1, diff = 0;
            if (got == NULL || w != ww || h != wh)
                diff = 999;
            else
                for (size_t k = 0; k < (size_t)w * h * 4; k++) {
                    int d = abs((int)got[k] - (int)want[k]);
                    if (d > diff)
                        diff = d;
                }
            if (diff > tol) {
                if (bad < 10)
                    fprintf(stderr, "    %s: %d off\n", want_spec, diff);
                bad++;
            }
            checked++;
            free(got);
            free(src2);
            free(want);
        }
    }
    fclose(f);
    ASSERT_EQ(lines, 188);
    ASSERT_EQ(checked, 188 * 14);
    ASSERT_EQ(bad, 0);
}

TEST(recipe_lines_read_and_refused)
{
    AgenLine l;
    ASSERT_TRUE(agen_parseLine("recolour skin/a.png theme:skin/a.png\n", &l));
    ASSERT_EQ(l.op, AGEN_RECOLOUR);
    ASSERT_TRUE(agen_parseLine("tint tinted/skin/b.png editor:neutral/skin/b.png 0.07 40\n", &l));
    ASSERT_EQ(l.op, AGEN_TINT);
    ASSERT_EQ(l.limit, 40);
    ASSERT_TRUE(l.p == 0.07);
    ASSERT_TRUE(agen_parseLine("gradient soft/skin/background.png\n", &l));
    ASSERT_EQ(l.op, AGEN_GRADIENT);
    ASSERT_FALSE(agen_parseLine("# comment\n", &l));
    ASSERT_FALSE(agen_parseLine("recolour ../../etc/x theme:skin/a.png\n", &l));
    ASSERT_FALSE(agen_parseLine("lin dark/skin/a.png editor:a.png\n", &l));
    ASSERT_FALSE(agen_parseLine("erase skin/a.png theme:skin/a.png\n", &l));
}

// agen_recolour keeps each colour's result: the same as working out every
// pixel, colours sharing a place in its table included (alpha untouched)
TEST(recolour_kept_results_same_as_each_pixel)
{
    enum { N = 200000 };
    static uint8_t a[N * 4], b[N * 4];
    uint32_t x = 12345;
    for (int i = 0; i < N * 4; i++) {
        x = x * 1103515245u + 12345u;
        a[i] = (uint8_t)(x >> 16);
    }
    for (int i = 0; i < N / 2; i++) // repeated colours too
        memcpy(a + (N / 2 + i) * 4, a + (i % 997) * 4, 4);
    memcpy(b, a, sizeof(a));
    double t[3];
    agen_target(0x496FE3, t);
    agen_recolour(a, N, t);
    for (int i = 0; i < N; i++)
        agen_recolourPixel(b + i * 4, t);
    ASSERT_TRUE(memcmp(a, b, sizeof(a)) == 0);
}

// The app icons' rule: the crimson moves as in the other pictures, skin,
// wood and orange stay (Battery Monitor's hand, the toolbox, the folders)
TEST(icons_keep_skin_and_orange)
{
    double t[3];
    agen_target(0x1F6AD6, t);
    uint8_t skin[3] = {255, 183, 137}, plain[3] = {255, 183, 137};
    agen_recolourPixelBy(skin, t, agen_iconWeight);
    ASSERT_TRUE(skin[0] == 255 && skin[1] == 183 && skin[2] == 137);
    agen_recolourPixel(plain, t); // the other rule moves it
    ASSERT_FALSE(plain[0] == 255 && plain[1] == 183 && plain[2] == 137);
    uint8_t a[3] = {184, 14, 51}, b[3] = {184, 14, 51};
    agen_recolourPixelBy(a, t, agen_iconWeight);
    agen_recolourPixel(b, t);
    ASSERT_TRUE(a[2] > a[0]);
    ASSERT_TRUE(memcmp(a, b, 3) == 0);
}

// Every line of icons.txt: an icon there, the same as the theme's, and
// something in it changes
TEST(every_app_icon_recoloured)
{
    FILE *f = fopen(RES "/icons.txt", "r");
    ASSERT_TRUE(f != NULL);
    if (f == NULL)
        return;
    char line[1024], spec[300];
    int lines = 0;
    while (fgets(line, sizeof(line), f)) {
        AgenLine l;
        if (!agen_parseLine(line, &l))
            continue;
        lines++;
        ASSERT_EQ(l.op, AGEN_RECOLOUR_ICON);
        int w = 0, h = 0, w2 = 0, h2 = 0;
        snprintf(spec, sizeof(spec), "theme:%s", l.out);
        uint8_t *got = load(l.src, &w, &h), *theme = load(spec, &w2, &h2);
        ASSERT_TRUE(got != NULL && theme != NULL && w == w2 && h == h2);
        if (got != NULL && theme != NULL && w == w2 && h == h2) {
            ASSERT_TRUE(memcmp(got, theme, (size_t)w * h * 4) == 0);
            agen_apply(&l, got, NULL, w, h, 0x1F6AD6);
            ASSERT_FALSE(memcmp(got, theme, (size_t)w * h * 4) == 0);
        }
        free(got);
        free(theme);
    }
    fclose(f);
    ASSERT_TRUE(lines > 30);
}

// The Quick Guide's pages (tools/artwork/quick_guide_accent.py) in
// palette.txt's colours: blue, teal, coral and olive stayed in the ones they
// had before 4.6.0 beta 6
TEST(quick_guide_pages_in_the_palette_colours)
{
    const char *red = "../static/build/Themes/Silky RedOnion/system/App/PackageManager/data/App/Quick Guide/App/"
                      "Onion_Manual/home.png";
    Colour c[32];
    int n = palette(c, 32);
    ASSERT_TRUE(n > WITH_PICTURES);
    n = WITH_PICTURES;
    for (int i = 1; i < n; i++) {
        char path[512];
        snprintf(path, sizeof(path), "../static/packages/App/Quick Guide/App/Onion_Manual/accent/%s/home.png", c[i].name);
        int w = 0, h = 0, w2 = 0, h2 = 0, ch;
        uint8_t *got = stbi_load(red, &w, &h, &ch, 4), *page = stbi_load(path, &w2, &h2, &ch, 4);
        ASSERT_TRUE(got != NULL && page != NULL && w == w2 && h == h2);
        if (got != NULL && page != NULL && w == w2 && h == h2) {
            double t[3];
            agen_target(c[i].rgb[0], t);
            agen_recolour(got, (size_t)w * h, t);
            bool same = memcmp(got, page, (size_t)w * h * 4) == 0;
            if (!same)
                fprintf(stderr, "    %s: another colour\n", c[i].name);
            ASSERT_TRUE(same);
        }
        free(got);
        free(page);
    }
}

// The other way round: a folder of pictures left for a colour made on the
// console would be 188 files that nothing reads
TEST(no_pictures_for_the_colours_made_here)
{
    Colour c[32];
    int n = palette(c, 32);
    for (int i = WITH_PICTURES; i < n; i++) {
        char path[512];
        snprintf(path, sizeof(path), RES "/%s", c[i].name);
        ASSERT_TRUE(access(path, F_OK) != 0);
    }
}

int main(void)
{
    RUN_TEST(quick_guide_pages_in_the_palette_colours);
    RUN_TEST(icons_keep_skin_and_orange);
    RUN_TEST(every_app_icon_recoloured);
    RUN_TEST(recipe_lines_read_and_refused);
    RUN_TEST(the_palette_shades_as_the_generator);
    RUN_TEST(every_picture_as_the_generator);
    RUN_TEST(recolour_kept_results_same_as_each_pixel);
    RUN_TEST(no_pictures_for_the_colours_made_here);
    TEST_REPORT();
    return test_failures;
}
