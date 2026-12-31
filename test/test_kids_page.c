// Kids Mode's pages (kids_page.h): the quick ways of copying a picture give
// what working each pixel out gives, nothing is written outside the page, and
// the two floors slide without a row lost.

#include "onion_test.h"

#include <SDL/SDL.h>
#include <SDL/SDL_ttf.h>
#include <stdlib.h>
#include <string.h>

#define CUI_FONT_PATH "../static/build/miyoo/app/Exo-2-Bold-Italic.ttf"
#include "../src/kidsMode/kids_page.h"

// The same picture in the page's own pixels, or with red and blue exchanged
// (then nothing is copied as it is)
static SDL_Surface *picture(int w, int h, bool own, int clear)
{
    SDL_Surface *s = own ? SDL_CreateRGBSurface(SDL_SWSURFACE, w, h, 32, 0xFF0000, 0xFF00, 0xFF, 0xFF000000)
                         : SDL_CreateRGBSurface(SDL_SWSURFACE, w, h, 32, 0xFF, 0xFF00, 0xFF0000, 0xFF000000);
    srand(3);
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            uint32_t v = (uint32_t)rand() & 0xFFFFFF, a = clear && rand() % clear == 0 ? (uint32_t)rand() & 255 : 255;
            if (!own)
                v = (v & 0xFF00) | v >> 16 | (v & 0xFF) << 16;
            ((uint32_t *)((uint8_t *)s->pixels + y * s->pitch))[x] = a << 24 | v;
        }
    return s;
}

static int furthest(const uint32_t *a, const uint32_t *b)
{
    int most = 0;
    for (int i = 0; i < CUI_W * CUI_H; i++)
        for (int k = 0; k < 24; k += 8) {
            int d = abs((int)(a[i] >> k & 255) - (int)(b[i] >> k & 255));
            most = d > most ? d : most;
        }
    return most;
}

static uint32_t kept[CUI_W * CUI_H];

static void both_ways(int clear, bool beside, int x, int y)
{
    for (int own = 0; own < 2; own++) {
        SDL_Surface *s = picture(201, 137, own, clear);
        kp_clear();
        if (beside)
            kp_pictureBeside(s, x, y, 14);
        else
            kp_picture(s, x, y, 20);
        SDL_FreeSurface(s);
        if (!own)
            memcpy(kept, kp_page, sizeof(kept));
    }
}

TEST(a_copied_picture_is_the_same)
{
    static const int at[][2] = {{100, 100}, {-60, 20}, {560, 420}, {-300, -300}, {200, -40}, {0, 0}, {439, 343}};
    for (size_t i = 0; i < sizeof(at) / sizeof(at[0]); i++)
        for (int clear = 0; clear < 9; clear += 4) {
            both_ways(clear, false, at[i][0], at[i][1]);
            ASSERT_EQ(furthest(kept, kp_page), 0);
        }
}

TEST(the_pictures_beside_are_the_same)
{
    static const int at[][2] = {{100, 200}, {-60, 200}, {600, 200}, {-200, 200}, {700, 200}};
    for (size_t i = 0; i < sizeof(at) / sizeof(at[0]); i++)
        for (int clear = 0; clear < 9; clear += 4) {
            both_ways(clear, true, at[i][0], at[i][1]);
            ASSERT_TRUE(furthest(kept, kp_page) <= 2); // whole numbers in place of fractions
        }
}

TEST(pictures_with_other_pixels_or_none)
{
    kp_clear();
    memcpy(kept, kp_page, sizeof(kept));
    kp_picture(NULL, 10, 10, 20);
    kp_pictureBeside(NULL, 10, 200, 14);
    SDL_Surface *s = SDL_CreateRGBSurface(SDL_SWSURFACE, 30, 30, 24, 0xFF0000, 0xFF00, 0xFF, 0);
    kp_picture(s, 10, 10, 20);
    kp_pictureBeside(s, 10, 200, 14);
    SDL_FreeSurface(s);
    ASSERT_EQ(furthest(kept, kp_page), 0);
    s = picture(1, 1, true, 0);
    kp_picture(s, 0, 0, 20);
    kp_pictureBeside(s, 0, 200, 14); // two thirds of one: nothing
    SDL_FreeSurface(s);
}

TEST(the_floors_slide_whole)
{
    static uint32_t was[CUI_W * CUI_H], now[CUI_W * CUI_H];
    for (int y = 0; y < CUI_H; y++)
        for (int x = 0; x < CUI_W; x++) {
            was[y * CUI_W + x] = 1000 + y;
            now[y * CUI_W + x] = 5000 + y;
        }
    const int top = 60, bottom = 432, h = bottom - top;
    for (int down = 0; down < 2; down++)
        for (int gone = 0; gone <= h; gone += 31) {
            kp_slide(was, now, top, bottom, gone, down, kp_page);
            int wrong = 0;
            for (int y = 0; y < CUI_H; y++) {
                uint32_t want = 5000 + y;
                if (y >= top && y < bottom) {
                    int r = y - top;
                    if (down)
                        want = r < gone ? 5000 + top + h - gone + r : 1000 + top + r - gone;
                    else
                        want = r < h - gone ? 1000 + top + r + gone : 5000 + top + r - (h - gone);
                }
                wrong += kp_page[y * CUI_W] != want || kp_page[y * CUI_W + CUI_W - 1] != want;
            }
            ASSERT_EQ(wrong, 0);
        }
    kp_slide(was, now, top, bottom, h, true, kp_page);
    ASSERT_EQ(memcmp(kp_page, now, sizeof(now)), 0);
    kp_slide(was, now, top, bottom, h, false, kp_page);
    ASSERT_EQ(memcmp(kp_page, now, sizeof(now)), 0);
}

// Every piece with odd values: nothing outside the page (run with the
// sanitizers too), and something drawn
TEST(pieces_with_odd_values)
{
    char longest[256];
    memset(longest, 'W', 255);
    longest[255] = 0;
    kp_head(longest, "120 min -> no limit", 100, true);
    kp_head("", NULL, 0, false);
    KP_FOOT("500/500", "A", "Play", "X", "Restart", "B", "Back");
    KP_FOOT(longest, "A", longest);
    for (int n = 1; n <= KP_DOTS; n++)
        kp_dots(n - 1, n, 416);
    KpRow rows[8];
    for (int i = 0; i < 8; i++)
        rows[i] = (KpRow){.kind = (KpRowKind)(i % 4), .label = i % 2 ? longest : "", .value = i % 3 ? longest : NULL, .off = i == 5, .on = i % 2};
    for (int at = 0; at < 8; at++)
        kp_rows(rows, 8, at, longest);
    kp_rows(rows, 0, 0, NULL);
    const int digits[4] = {0, 9, 12, 3};
    kp_pin(digits, 4, 2, 220);
    for (int m = 0; m <= 120; m += 5)
        kp_minutes(m, 120, 222);
    kp_message(longest, longest, 290);
    kp_duration("10:59:59", 640, 480);
    kp_time(7200);
    kp_bear(0, 0, 66);
    kp_bear(630, 470, 66);
    kp_clear();
    kp_bear(320, 180, 66);
    ASSERT_TRUE(kp_page[180 * CUI_W + 280] != CUI_BG);
}

// The corner is empty: what the player does over a video, here too
TEST(the_corner_is_empty_until_it_matters)
{
    for (int left = -1; left <= 7200; left += 7201) {
        ASSERT_EQ(kp_corner(left, 80, false, false, 0), KP_EMPTY);
        ASSERT_EQ(kp_corner(left, 6, false, false, 0), KP_EMPTY);
        ASSERT_EQ(kp_corner(left, 5, false, false, 0), KP_BATTERY);
        ASSERT_EQ(kp_corner(left, 80, true, false, 0), KP_BATTERY);
    }
    ASSERT_EQ(kp_corner(301, 80, false, false, 0), KP_EMPTY);
    ASSERT_EQ(kp_corner(300, 80, false, false, 0), KP_TIME);
    ASSERT_EQ(kp_corner(1, 80, false, false, 0), KP_TIME);
    ASSERT_EQ(kp_corner(200, 3, false, false, 0), KP_BATTERY);
}

TEST(y_shows_the_time_and_the_battery_in_turn)
{
    ASSERT_EQ(kp_corner(1200, 80, false, true, 0), KP_TIME);
    ASSERT_EQ(kp_corner(1200, 80, false, true, 999), KP_TIME);
    ASSERT_EQ(kp_corner(1200, 80, false, true, 1000), KP_BATTERY);
    ASSERT_EQ(kp_corner(1200, 80, true, true, 2000), KP_TIME);
    // the last minutes are there already
    ASSERT_EQ(kp_corner(200, 80, false, true, 0), KP_BATTERY);
    ASSERT_EQ(kp_corner(200, 80, false, true, 1000), KP_TIME);
    // no timer, or time's up
    for (int ms = 0; ms < 4000; ms += 500) {
        ASSERT_EQ(kp_corner(-1, 80, false, true, ms), KP_BATTERY);
        ASSERT_EQ(kp_corner(0, 80, false, true, ms), KP_BATTERY);
        ASSERT_EQ(kp_corner(1200, 4, false, true, ms), KP_BATTERY);
    }
}

// Only the one played last has the accent round it
TEST(the_frame_is_the_last_played_ones)
{
    for (int last = 0; last < 2; last++) {
        kp_clear();
        kp_frame(100, 100, 300, 200, CUI_PANEL, last);
        ASSERT_EQ(kp_page[98 * CUI_W + 250], last ? CUI_ACCENT : CUI_BG);
        ASSERT_EQ(kp_page[200 * CUI_W + 250], CUI_PANEL);
    }
}

// Games as videos: from two on, few enough for the dots too
TEST(the_place_among_the_games)
{
    char s[24];
    ASSERT_TRUE(kp_at(s, sizeof s, 0, 1) == NULL);
    ASSERT_TRUE(kp_at(s, sizeof s, 0, 0) == NULL);
    ASSERT_STREQ(kp_at(s, sizeof s, 0, 2), "1/2");
    ASSERT_STREQ(kp_at(s, sizeof s, 7, 23), "8/23");
    ASSERT_STREQ(kp_at(s, sizeof s, 9998, 9999), "9999/9999");
}

// The time left has the height it has over a video (25), not the battery's 18
TEST(the_time_is_as_tall_as_over_a_video)
{
    kp_clear();
    kp_time(1200);
    int top = CUI_H, bottom = -1;
    for (int y = 0; y < 60; y++)
        for (int x = 480; x < CUI_W; x++)
            if (kp_page[y * CUI_W + x] == CUI_WHITE) {
                top = y < top ? y : top;
                bottom = y;
            }
    const int cap = cui_font(25)->cap_h;
    ASSERT_TRUE(cap > cui_font(18)->cap_h + 3);
    ASSERT_TRUE(bottom - top + 1 >= cap - 1 && bottom - top + 1 <= cap + 2);
}

TEST(a_themes_digits_are_readable_on_the_dark_page)
{
    ASSERT_EQ(kp_onDark(0, 0, 0), CUI_WHITE);
    ASSERT_EQ(kp_onDark(0x40, 0x40, 0x40), CUI_WHITE);
    ASSERT_EQ(kp_onDark(255, 255, 255), CUI_RGB(255, 255, 255));
    ASSERT_EQ(kp_onDark(0xdc, 0xdc, 0xdc), CUI_RGB(0xdc, 0xdc, 0xdc));
}

// The battery of any theme is where Open MainUI's header_battery has it
TEST(a_themes_battery_is_placed_as_in_the_menu)
{
    // Silky RedOnion: 88x48, number inside from 26, Exo 2 at 18 (27 high)
    KpBatteryPlace p = kp_batteryPlace(88, 48, 36, 27, true, 0, 26, -2);
    ASSERT_EQ(p.icon_x, CUI_BATTERY_X);
    ASSERT_EQ(p.icon_y, 6);
    ASSERT_EQ(p.text_x, CUI_BATTERY_TEXT_X);
    ASSERT_EQ(p.text_y, 14);
    // the stock theme: a 48x48 icon, the number at 24 on its right, or left
    p = kp_batteryPlace(48, 48, 50, 36, false, 0, 0, 0);
    ASSERT_EQ(p.icon_x, 596 - 79);
    ASSERT_EQ(p.text_x, 596 - 79 + 53);
    ASSERT_EQ(p.text_y, 12);
    p = kp_batteryPlace(48, 48, 50, 36, false, 2, 0, 0);
    ASSERT_EQ(p.icon_x, 596 - 79 + 55);
    ASSERT_EQ(p.text_x, 596 - 79);
    // inside, on the right and in the middle
    p = kp_batteryPlace(48, 48, 30, 20, true, 2, -6, 4);
    ASSERT_EQ(p.text_x, 572 + 18 - 6);
    ASSERT_EQ(p.text_y, 24);
    p = kp_batteryPlace(48, 48, 30, 20, false, 1, 0, 0);
    ASSERT_EQ(p.text_x, 572 + 9);
    // no number
    p = kp_batteryPlace(20, 10, 0, 0, false, 0, 0, 0);
    ASSERT_EQ(p.icon_x, 572);
    ASSERT_EQ(p.icon_y, 25);
}

int main(void)
{
    RUN_TEST(a_copied_picture_is_the_same);
    RUN_TEST(the_pictures_beside_are_the_same);
    RUN_TEST(pictures_with_other_pixels_or_none);
    RUN_TEST(the_floors_slide_whole);
    RUN_TEST(pieces_with_odd_values);
    RUN_TEST(the_corner_is_empty_until_it_matters);
    RUN_TEST(y_shows_the_time_and_the_battery_in_turn);
    RUN_TEST(the_frame_is_the_last_played_ones);
    RUN_TEST(the_place_among_the_games);
    RUN_TEST(a_themes_digits_are_readable_on_the_dark_page);
    RUN_TEST(a_themes_battery_is_placed_as_in_the_menu);
    RUN_TEST(the_time_is_as_tall_as_over_a_video);
    TEST_REPORT();
    return test_failures;
}
