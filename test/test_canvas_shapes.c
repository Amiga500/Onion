// The drawing of the in-house apps (canvas_ui.h): the quick ways of filling a
// round rectangle, of darkening the page behind a dialog, of a line and of a
// text give the same pixels as working each one out, which took 30 ms for a large panel on the
// Mini Plus.

#include "onion_test.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define CUI_FONT_PATH "../static/build/miyoo/app/Exo-2-Bold-Italic.ttf"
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

static void line_eachPixel(CuiCanvas *c, float x0, float y0, float x1, float y1, float width, uint32_t color)
{
    float r = width / 2, vx = x1 - x0, vy = y1 - y0, len2 = vx * vx + vy * vy;
    for (int y = 0; y < CUI_H; y++)
        for (int x = 0; x < CUI_W; x++) {
            float px = x + 0.5f - x0, py = y + 0.5f - y0;
            float t = len2 > 0 ? (px * vx + py * vy) / len2 : 0;
            t = t < 0 ? 0 : t > 1 ? 1 : t;
            float a = 0.5f - (hypotf(px - t * vx, py - t * vy) - r);
            cui_blend(c, x, y, color, a > 1 ? 1 : a);
        }
}

TEST(lines_as_each_pixel)
{
    static const float w[] = {0.5f, 1, 2.4f, 3, 4.5f, 14};
    srand(6);
    paper();
    for (int i = 0; i < 60; i++) {
        float x0 = part(660) - 10, y0 = part(500) - 10, x1 = i % 9 ? x0 + part(90) - 45 : x0, y1 = i % 9 ? y0 + part(90) - 45 : y0;
        uint32_t color = (uint32_t)rand() & 0xFFFFFF;
        cui_line(&q, x0, y0, x1, y1, w[i % 6], color);
        line_eachPixel(&s, x0, y0, x1, y1, w[i % 6], color);
    }
    ASSERT_TRUE(furthest() <= 1);
}

// As cui_text() drew: each pixel mixed with what is under it
static void text_eachPixel(CuiCanvas *c, int x, float cy, const char *text, int size, uint32_t color)
{
    CuiFont *f = cui_font(size);
    SDL_Surface *t = TTF_RenderUTF8_Blended(f->font, text, (SDL_Color){color >> 16 & 255, color >> 8 & 255, color & 255, 0});
    int oy = (int)(cy - f->cap_top - f->cap_h / 2.0f + 0.5f);
    for (int y = 0; y < t->h; y++)
        for (int xx = 0; xx < t->w; xx++) {
            uint32_t v = *(uint32_t *)((uint8_t *)t->pixels + y * t->pitch + xx * 4);
            cui_blend(c, x + xx, oy + y, color, ((v & t->format->Amask) >> t->format->Ashift) / 255.0f);
        }
    SDL_FreeSurface(t);
}

TEST(text_as_each_pixel)
{
    static const int at[][2] = {{40, 200}, {-60, 100}, {560, 300}, {100, 2}, {100, 477}, {-900, 50}, {700, 50}, {100, -80}, {100, 600}};
    srand(7);
    paper(); // over a picture
    for (int lap = 0; lap < 2; lap++) {
        for (size_t i = 0; i < sizeof(at) / sizeof(at[0]); i++) {
            cui_text(&q, at[i][0], at[i][1], "The quick brown fox, 1986", 16 + (int)i * 2, 0x2CA8F1 + i, CUI_LEFT);
            text_eachPixel(&s, at[i][0], at[i][1], "The quick brown fox, 1986", 16 + (int)i * 2, 0x2CA8F1 + i);
        }
        cui_rect(&q, 0, 0, CUI_W, CUI_H, CUI_BG); // then over plain colours
        cui_rect(&s, 0, 0, CUI_W, CUI_H, CUI_BG);
        cui_rrect(&q, 20, 90, 300, 300, 14, CUI_PANEL);
        cui_rrect(&s, 20, 90, 300, 300, 14, CUI_PANEL);
    }
    ASSERT_EQ(furthest(), 0);
}

// The texts kept give what they gave the first time, and stay within their room
TEST(texts_drawn_again)
{
    char line[300];
    srand(8);
    paper();
    for (int i = 0; i < 1500; i++) {
        const int k = rand() % 4 ? rand() % 20 : rand() % 400, size = 16 + k % 7 * 3;
        snprintf(line, sizeof(line), k % 50 == 7 ? "%d a text too long to be kept, that goes on and on and on, and on" : k % 9 ? "Game %d" : "%d", k);
        const int x = rand() % 700 - 40, y = rand() % 520 - 20;
        const uint32_t color = (uint32_t)rand() & 0xFFFFFF;
        const int w = cui_text(&q, x, y, line, size, color, CUI_LEFT);
        text_eachPixel(&s, x, y, line, size, color);
        ASSERT_EQ(w, cui_text_width(line, size));
        int room = 0;
        for (int n = 0; n < CUI_KEPT_TEXTS; n++)
            room += cui_texts[n].cover ? cui_texts[n].w * cui_texts[n].h : 0;
        ASSERT_EQ(room, cui_texts_room);
        ASSERT_TRUE(room <= CUI_KEPT_ROOM);
    }
    ASSERT_EQ(furthest(), 0);
    // Large ones fill the room before the places
    for (int i = 0; i < 300; i++) {
        snprintf(line, sizeof(line), "%d MMMMMMMMMMMMMMMM", i);
        cui_text(&q, 0, 100, line, 34, CUI_WHITE, CUI_LEFT);
        ASSERT_TRUE(cui_texts_room <= CUI_KEPT_ROOM);
    }
}

int main(void)
{
    if (!cui_font(22))
        return 1;
    RUN_TEST(round_rectangles_as_each_pixel);
    RUN_TEST(the_panels_apps_draw_are_the_same);
    RUN_TEST(darkening_the_page_as_each_pixel);
    RUN_TEST(lines_as_each_pixel);
    RUN_TEST(text_as_each_pixel);
    RUN_TEST(texts_drawn_again);
    TEST_REPORT();
    return test_failures;
}
