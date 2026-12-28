// The panels of the in-house apps (canvas_ui.h): the quick way of filling a
// round rectangle, and of darkening the page behind a dialog, gives the same
// pixels as working each one out, which took 30 ms for a large panel on the
// Mini Plus.

#include "onion_test.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "../src/common/theme/render/canvas_ui.h"

static uint32_t quick[CUI_W * CUI_H], slow[CUI_W * CUI_H];
static CuiCanvas q = {quick, CUI_W}, s = {slow, CUI_W};

static void rrect_eachPixel(CuiCanvas *c, float x, float y, float w, float h, float r, uint32_t color)
{
    if (w <= 0 || h <= 0)
        return;
    if (r > w / 2)
        r = w / 2;
    if (r > h / 2)
        r = h / 2;
    int x0 = (int)floorf(x), y0 = (int)floorf(y), x1 = (int)ceilf(x + w), y1 = (int)ceilf(y + h);
    float cx = x + w / 2, cy = y + h / 2, hw = w / 2 - r, hh = h / 2 - r;
    for (int yy = y0; yy < y1; yy++)
        for (int xx = x0; xx < x1; xx++) {
            float dx = fabsf(xx + 0.5f - cx) - hw, dy = fabsf(yy + 0.5f - cy) - hh;
            float ox = dx > 0 ? dx : 0, oy = dy > 0 ? dy : 0;
            float d = sqrtf(ox * ox + oy * oy) + (dx > dy ? (dx < 0 ? dx : 0) : (dy < 0 ? dy : 0)) - r;
            float a = 0.5f - d;
            cui_blend(c, xx, yy, color, a > 1 ? 1 : a);
        }
}

static float part(int most) // with a quarter or a half now and then
{
    return rand() % most + (rand() % 3 ? 0 : rand() % 4 / 4.0f);
}

static void paper(void)
{
    for (int i = 0; i < CUI_W * CUI_H; i++)
        quick[i] = slow[i] = (uint32_t)rand() & 0xFFFFFF;
}

// The furthest a channel is from the other page's
static int furthest(void)
{
    int most = 0;
    for (int i = 0; i < CUI_W * CUI_H; i++)
        for (int k = 0; k < 24; k += 8) {
            int d = abs((int)(quick[i] >> k & 255) - (int)(slow[i] >> k & 255));
            most = d > most ? d : most;
        }
    return most;
}

TEST(round_rectangles_as_each_pixel)
{
    srand(5);
    paper();
    for (int i = 0; i < 1500; i++) {
        float x = part(700) - 30, y = part(540) - 30, w = part(i % 3 ? 90 : 640), h = part(i % 3 ? 90 : 400);
        float r = rand() % 4 ? part(30) : rand() % 3 ? w / 2 : 0;
        uint32_t color = (uint32_t)rand() & 0xFFFFFF;
        cui_rrect(&q, x, y, w, h, r, color);
        rrect_eachPixel(&s, x, y, w, h, r, color);
    }
    ASSERT_TRUE(furthest() <= 1); // the roots' last digit
}

TEST(the_panels_apps_draw_are_the_same)
{
    paper();
    static const float panels[][5] = {{20, 76, 600, 350, 14}, {28, 85, 584, 48, 10}, {70, 60, 500, 372, 16}, {132, 100, 376, 36, 10}, {616, 14, 5, 60, 2.5f}, {118, 57, 404, 286, 24}};
    for (size_t i = 0; i < sizeof(panels) / sizeof(panels[0]); i++) {
        const float *p = panels[i];
        cui_rrect(&q, p[0], p[1], p[2], p[3], p[4], 0x9E2E46 + i);
        rrect_eachPixel(&s, p[0], p[1], p[2], p[3], p[4], 0x9E2E46 + i);
    }
    ASSERT_EQ(furthest(), 0);
}

TEST(darkening_the_page_as_each_pixel)
{
    paper();
    cui_shade(&q, 60, CUI_BG, 0.72f);
    cui_shade(&q, 0, 0, 0xAA / 255.0f);
    for (int i = 60 * CUI_W; i < CUI_W * CUI_H; i++)
        slow[i] = cui_mix(slow[i], CUI_BG, 0.72f);
    for (int i = 0; i < CUI_W * CUI_H; i++)
        slow[i] = cui_mix(slow[i], 0, 0xAA / 255.0f);
    ASSERT_EQ(furthest(), 0);
}

int main(void)
{
    RUN_TEST(round_rectangles_as_each_pixel);
    RUN_TEST(the_panels_apps_draw_are_the_same);
    RUN_TEST(darkening_the_page_as_each_pixel);
    TEST_REPORT();
    return test_failures;
}
