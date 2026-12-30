// The charger in the header of the in-house apps: batmon leaves a file while
// it is connected (charging_flag.h), the header draws the menu's charging
// battery, with a bolt in the accent colour (canvas_ui.h). The Mini has
// no level then (batmon's 500): the battery only.

#include "onion_test.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define CHARGING_FLAG_PATH "/tmp/onion_test_charging"
#define BATTERY_PERCBAT_PATH "/tmp/onion_test_percbat"
#define CUI_FONT_PATH "../static/build/miyoo/app/Exo-2-Bold-Italic.ttf"

#include <SDL/SDL.h>
#include <SDL/SDL_image.h>
static Uint32 now_ms = 1000;
#define SDL_GetTicks() (now_ms)
#include "../src/common/theme/render/canvas_ui.h"

static uint32_t page[CUI_W * CUI_H];
static CuiCanvas c = {page, CUI_W};

static void level(const char *s)
{
    FILE *f = fopen(BATTERY_PERCBAT_PATH, "w");
    fputs(s, f);
    fclose(f);
}

// How many pixels of the header's right end are of this colour, from x0 to x1
static int count(uint32_t color, int x0, int x1)
{
    int n = 0;
    for (int y = 0; y < 60; y++)
        for (int x = x0; x < x1; x++)
            n += (page[y * CUI_W + x] & 0xFFFFFF) == (color & 0xFFFFFF);
    return n;
}

static void draw(void)
{
    now_ms += 3000;
    memset(page, 0, sizeof(page));
    cui_battery(&c, cui_batteryLevel());
}

TEST(file_there_while_charging) {
    unlink(CHARGING_FLAG_PATH);
    ASSERT_FALSE(chargingFlag_get());
    chargingFlag_set(true);
    ASSERT_TRUE(chargingFlag_get());
    chargingFlag_set(false);
    ASSERT_FALSE(chargingFlag_get());
}

/* The first pass of a new batmon, after one that was killed while charging */
static void newBatmon(void)
{
    fclose(fopen(CHARGING_FLAG_PATH, "w"));
    chargingFlag_set(false);
}

TEST(on_battery_white) {
    unlink(CHARGING_FLAG_PATH);
    level("80");
    draw();
    ASSERT_TRUE(count(CUI_RGB(235, 235, 235), 552, 570) > 50);
    ASSERT_TRUE(count(CUI_RGB(255, 255, 255), 578, 616) > 10); // its level
    ASSERT_EQ(count(CUI_GOOD, 500, 640), 0);
}

TEST(charging_a_bolt_in_the_accent_colour) {
    chargingFlag_set(true);
    level("80");
    ASSERT_EQ((now_ms += 3000, cui_batteryLevel()), 80);
    draw();
    ASSERT_TRUE(count(CUI_ACCENT, 552, 570) > 30); // the bolt, left of
    ASSERT_TRUE(count(CUI_RGB(255, 255, 255), 578, 616) > 10); // "80%"
    ASSERT_EQ(count(CUI_GOOD, 500, 640), 0);       // as in the menu: no green
    chargingFlag_set(false);
    draw();
    ASSERT_EQ(count(CUI_ACCENT, 500, 640), 0);
}

TEST(mini_charging_no_level) {
    level("500");
    ASSERT_EQ((now_ms += 3000, cui_batteryLevel()), 500);
    draw();
    ASSERT_TRUE(count(CUI_ACCENT, 552, 570) > 30); // where it is in the menu
    int text = 0;
    for (int y = 0; y < 60; y++)
        for (int x = 570; x < 640; x++)
            text += page[y * CUI_W + x] != 0;
    ASSERT_EQ(text, 0); // no "100%", no "500%"
}

/* The theme's own pictures at Open MainUI's place, by its levels: 552, 6.
 * battery_pictures.h is to be made again when they change. */
TEST(the_menus_pictures) {
    static const struct {
        int percent;
        bool charging;
        const char *name;
    } menu[] = {{0, false, "power-0%-icon"}, {4, false, "power-0%-icon"}, {5, false, "power-20%-icon"}, {14, false, "power-20%-icon"}, {15, false, "power-50%-icon"}, {44, false, "power-50%-icon"}, {45, false, "power-80%-icon"}, {69, false, "power-80%-icon"}, {70, false, "power-full-icon"}, {100, false, "power-full-icon"}, {30, true, "ic-power-charge-100%"}, {500, false, "ic-power-charge-100%"}};
    for (unsigned i = 0; i < sizeof(menu) / sizeof(*menu); i++) {
        char path[200];
        snprintf(path, sizeof(path), "../static/build/Themes/Silky RedOnion/skin/%s.png", menu[i].name);
        SDL_Surface *s = IMG_Load(path);
        ASSERT_TRUE(s != NULL);
        for (int p = 0; p < CUI_W * CUI_H; p++)
            page[p] = CUI_HEAD;
        cui_charging = menu[i].charging;
        cui_battery(&c, menu[i].percent);
        int most = 0;
        for (int y = 0; y < s->h; y++)
            for (int x = 0; x < 20; x++) {
                Uint8 r, g, b, a;
                SDL_GetRGBA(*(Uint32 *)((Uint8 *)s->pixels + y * s->pitch + x * 4), s->format, &r, &g, &b, &a);
                const uint32_t has = page[(6 + y) * CUI_W + 552 + x], want = cui_mix(CUI_HEAD, CUI_RGB(r, g, b), a / 255.0f);
                for (int k = 0; k < 24; k += 8) {
                    const int d = abs((int)(has >> k & 255) - (int)(want >> k & 255));
                    most = d > most ? d : most;
                }
            }
        SDL_FreeSurface(s);
        ASSERT_TRUE(most <= 6);
    }
    cui_charging = false;
}

/* A page at rest: the battery alone is drawn again (found by robcodedev) */
TEST(page_at_rest_follows) {
    static uint32_t fresh[CUI_W * CUI_H];
    const char *const then[] = {"79", "8", "8", "500"};
    level("80");
    draw();
    ASSERT_FALSE(cui_battery_again(&c)); // nothing new
    for (int i = 0; i < 4; i++) {
        level(then[i]);
        chargingFlag_set(i == 2); // the cable alone, then out
        now_ms += 1000;
        ASSERT_TRUE(cui_battery_again(&c));
        ASSERT_FALSE(cui_battery_again(&c)); // once
        memcpy(fresh, page, sizeof(page));
        draw();
        ASSERT_EQ(memcmp(fresh, page, sizeof(page)), 0); // as if drawn whole
    }
    chargingFlag_set(false);
}

/* Not over a page without it, nor over a question that darkened it */
TEST(only_where_it_still_is) {
    level("80");
    draw();
    level("60");
    now_ms += 1000;
    cui_shade(&c, 0, CUI_BG, 0.72f);
    ASSERT_FALSE(cui_battery_again(&c));
    memset(page, 0, sizeof(page));
    ASSERT_FALSE(cui_battery_again(&c));
    ASSERT_EQ(count(0, 0, CUI_W), CUI_W * 60);
}

TEST(level_not_known_nothing) {
    level("1735289191");
    ASSERT_EQ((now_ms += 3000, cui_batteryLevel()), -1);
    unlink(BATTERY_PERCBAT_PATH);
    ASSERT_EQ((now_ms += 3000, cui_batteryLevel()), -1);
}

TEST(killed_batmon_leaves_no_bolt) {
    ASSERT_FALSE(chargingFlag_get());
}

static bool source_has(const char *path, const char *text)
{
    static char buf[262144];
    FILE *f = fopen(path, "r");
    if (f == NULL)
        return false;
    size_t n = fread(buf, 1, sizeof(buf) - 1, f);
    fclose(f);
    buf[n] = 0;
    return strstr(buf, text) != NULL;
}

/* batmon tells it, and no app with this header reads the level by itself */
TEST(who_uses_it) {
    ASSERT_TRUE(source_has("../src/batmon/batmon.c", "chargingFlag_set(is_charging);"));
    ASSERT_TRUE(source_has("../src/batmon/batmon.c", "remove(CHARGING_FLAG_PATH);"));
    const char *const apps[] = {"clock/main.c", "progressUI/progressUI.c", "sdcarddoctor/sdcarddoctor.c"};
    for (int i = 0; i < 3; i++) {
        char path[128];
        snprintf(path, sizeof(path), "../src/%s", apps[i]);
        ASSERT_TRUE(source_has(path, "cui_batteryLevel()"));
        ASSERT_FALSE(source_has(path, "percBat"));
        ASSERT_FALSE(source_has(path, "battery_getPercentage"));
    }
}

int main(void)
{
    printf("\n=== charging_flag.h Unit Tests ===\n\n");
    newBatmon(); // first: what it does at its first pass
    if (!cui_font(18))
        return 1;
    RUN_TEST(killed_batmon_leaves_no_bolt);
    RUN_TEST(file_there_while_charging);
    RUN_TEST(on_battery_white);
    RUN_TEST(charging_a_bolt_in_the_accent_colour);
    RUN_TEST(mini_charging_no_level);
    RUN_TEST(the_menus_pictures);
    RUN_TEST(page_at_rest_follows);
    RUN_TEST(only_where_it_still_is);
    RUN_TEST(level_not_known_nothing);
    RUN_TEST(who_uses_it);
    unlink(CHARGING_FLAG_PATH);
    TEST_REPORT();
    return test_failures;
}
