// The charger in the header of the in-house apps: batmon leaves a file while
// it is connected (charging_flag.h), the header draws the menu's charging
// battery, white with a bolt in the accent colour (canvas_ui.h). The Mini has
// no level then (batmon's 500): the battery only.

#include "onion_test.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define CHARGING_FLAG_PATH "/tmp/onion_test_charging"
#define BATTERY_PERCBAT_PATH "/tmp/onion_test_percbat"
#define CUI_FONT_PATH "../static/build/miyoo/app/Exo-2-Bold-Italic.ttf"

#include <SDL/SDL.h>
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
    cui_battery(&c, 622, cui_batteryLevel());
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
    ASSERT_TRUE(count(CUI_WHITE, 500, 640) > 50);
    ASSERT_EQ(count(CUI_GOOD, 500, 640), 0);
}

TEST(charging_a_bolt_in_the_accent_colour) {
    chargingFlag_set(true);
    level("80");
    ASSERT_EQ((now_ms += 3000, cui_batteryLevel()), 80);
    draw();
    ASSERT_TRUE(count(CUI_ACCENT, 500, 609) > 30); // the bolt, left of
    ASSERT_TRUE(count(CUI_WHITE, 609, 640) > 10);  // the end of "80%"
    ASSERT_EQ(count(CUI_GOOD, 500, 640), 0);       // as in the menu: no green
    chargingFlag_set(false);
    draw();
    ASSERT_EQ(count(CUI_ACCENT, 500, 640), 0);
}

TEST(mini_charging_no_level) {
    level("500");
    ASSERT_EQ((now_ms += 3000, cui_batteryLevel()), 500);
    draw();
    ASSERT_TRUE(count(CUI_ACCENT, 606, 622) > 30);
    ASSERT_EQ(count(CUI_WHITE, 500, 606), 0); // no "100%", no "500%"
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
    RUN_TEST(level_not_known_nothing);
    RUN_TEST(who_uses_it);
    unlink(CHARGING_FLAG_PATH);
    TEST_REPORT();
    return test_failures;
}
