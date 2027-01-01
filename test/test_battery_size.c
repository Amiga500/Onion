// The battery's percentage at the size chosen in Tweaks, in the header of
// the in-house apps (battery_size.h, canvas_ui.h): it was 18 always.

#include "onion_test.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define CHARGING_FLAG_PATH "/tmp/onion_test_size_charging"
#define BATTERY_PERCBAT_PATH "/tmp/onion_test_size_percbat"
#define BATTERY_SIZE_FILE "/tmp/onion_test_size_overrides"
#define CUI_FONT_PATH "../static/build/miyoo/app/Exo-2-Bold-Italic.ttf"

#include <SDL/SDL.h>
static Uint32 now_ms = 1000;
#define SDL_GetTicks() (now_ms)
#include "../src/common/theme/render/canvas_ui.h"

static uint32_t page[CUI_W * CUI_H];
static CuiCanvas c = {page, CUI_W};

static void file(const char *path, const char *s)
{
    FILE *f = fopen(path, "w");
    fputs(s, f);
    fclose(f);
}

// Rows with something of the percentage, right of the battery's picture
static int text_height(int *right)
{
    int top = -1, bottom = -1;
    *right = 0;
    for (int y = 0; y < 60; y++)
        for (int x = CUI_BATTERY_TEXT_X - cui_battery_shift(); x < CUI_W; x++)
            if (page[y * CUI_W + x]) {
                top = top < 0 ? y : top;
                bottom = y;
                *right = x > *right ? x : *right;
            }
    return top < 0 ? 0 : bottom - top + 1;
}

TEST(the_size_in_the_users_file)
{
    ASSERT_EQ(battery_sizeIn("{\n\t\"batteryPercentage\":\t{\n\t\t\"visible\":\ttrue,\n\t\t\"size\":\t24\n\t}\n}"), 24);
    ASSERT_EQ(battery_sizeIn("{\"list\":{\"size\":30},\"batteryPercentage\":{\"size\":32}}"), 32);
    // none chosen: another group's size is not the battery's
    ASSERT_EQ(battery_sizeIn("{}"), 18);
    ASSERT_EQ(battery_sizeIn(""), 18);
    ASSERT_EQ(battery_sizeIn("{\"batteryPercentage\":{},\"list\":{\"size\":30}}"), 18);
    // damaged, or a size no header has room for
    ASSERT_EQ(battery_sizeIn("{\"batteryPercentage\":{\"size\":"), 18);
    ASSERT_EQ(battery_sizeIn("{\"batteryPercentage\":{\"size\":\"x\"}}"), 18);
    ASSERT_EQ(battery_sizeIn("{\"batteryPercentage\":{\"size\":400}}"), 18);
    ASSERT_EQ(battery_sizeIn("{\"batteryPercentage\":{\"size\":-3}}"), 18);
    unlink(BATTERY_SIZE_FILE);
    ASSERT_EQ(battery_sizeChosen(), 18);
}

TEST(the_largest_is_drawn_whole)
{
    int right;
    file(BATTERY_SIZE_FILE, "{\"batteryPercentage\":{\"size\":40}}");
    memset(page, 0, sizeof(page));
    cui_battery(&c, 100);
    ASSERT_TRUE(text_height(&right) > 22); // 13 at 18
    ASSERT_TRUE(right < CUI_W - 2);        // not cut by the edge
    ASSERT_TRUE(cui_battery_left() > CUI_W - CUI_BATTERY_W);
}

// A page at rest: as if drawn whole, nothing of the old number left
TEST(the_largest_at_rest)
{
    static uint32_t fresh[CUI_W * CUI_H];
    file(BATTERY_PERCBAT_PATH, "100");
    now_ms += 3000;
    memset(page, 0, sizeof(page));
    cui_battery(&c, cui_batteryLevel());
    file(BATTERY_PERCBAT_PATH, "8");
    now_ms += 3000;
    ASSERT_TRUE(cui_battery_again(&c));
    memcpy(fresh, page, sizeof(page));
    memset(page, 0, sizeof(page));
    cui_battery(&c, cui_batteryLevel());
    ASSERT_EQ(memcmp(fresh, page, sizeof(page)), 0);
}

int main(void)
{
    printf("\n=== battery_size.h Unit Tests ===\n\n");
    unlink(CHARGING_FLAG_PATH);
    RUN_TEST(the_size_in_the_users_file);
    RUN_TEST(the_largest_is_drawn_whole);
    RUN_TEST(the_largest_at_rest);
    unlink(BATTERY_PERCBAT_PATH);
    unlink(BATTERY_SIZE_FILE);
    TEST_REPORT();
    return test_failures;
}
