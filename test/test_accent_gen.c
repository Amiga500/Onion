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
#include <stdlib.h>

#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#include "../src/pngresize/stb_image.h"

#include "theme/accent_gen.h"

#define RES "../static/build/.tmp_update/res/accent"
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
    ASSERT_EQ(n, 15);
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
            int tol = l.op == AGEN_LIN ? 1 : 0, diff = 0;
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

int main(void)
{
    RUN_TEST(recipe_lines_read_and_refused);
    RUN_TEST(the_palette_shades_as_the_generator);
    RUN_TEST(every_picture_as_the_generator);
    TEST_REPORT();
    return test_failures;
}
