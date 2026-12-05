/**
 * @file test_icon_box.c
 * @brief Tests for src/common/theme/render/icon_box.h (production header)
 *
 * Themes hide their key icons (NanoSwitch: 32x32 transparent; Analogue, M:
 * 640x54 transparent) or draw them low in a bigger square (Onionboy HD:
 * 56x56, drawing 4,12-52,56). The dialog's buttons use the visible part, or
 * draw their own key.
 *
 * Build and run: cc -o /tmp/t test_icon_box.c && /tmp/t
 * (test_scripts.sh: dialog_keys_with_any_theme_icon)
 */

#include <string.h>

#include "../src/common/theme/render/icon_box.h"
#include "onion_test.h"

#define A 0xFF000000u
static uint32_t px[64 * 640];

static void clear(void) { memset(px, 0, sizeof(px)); }

static void fill(int pitch, int x0, int y0, int x1, int y1)
{
    for (int y = y0; y < y1; y++)
        for (int x = x0; x < x1; x++)
            px[y * pitch + x] = A | 0x00FFFFFF;
}

TEST(a_transparent_icon_has_nothing_visible)
{
    clear();
    IconBox b = icon_visibleBox(px, 32, 32, 32, A);
    ASSERT_EQ(b.w, 0);
    b = icon_visibleBox(px, 640, 54, 640, A); /* Analogue, M */
    ASSERT_EQ(b.w, 0);
    ASSERT_FALSE(icon_fitsButton(b, 73, 38));
}

TEST(a_drawing_low_in_a_square)
{
    clear();
    fill(56, 4, 12, 52, 56); /* Onionboy HD */
    IconBox b = icon_visibleBox(px, 56, 56, 56, A);
    ASSERT_EQ(b.x, 4);
    ASSERT_EQ(b.y, 12);
    ASSERT_EQ(b.w, 48);
    ASSERT_EQ(b.h, 44);
    ASSERT_FALSE(icon_fitsButton(b, 73, 38)); /* 44 px in a 46 px button: drawn key */
}

TEST(a_small_drawing_in_a_big_square_is_cropped)
{
    clear();
    fill(54, 11, 11, 43, 43); /* CyberOnion, ONION PS: 32 px in 54x54 */
    IconBox b = icon_visibleBox(px, 54, 54, 54, A);
    ASSERT_EQ(b.x, 11);
    ASSERT_EQ(b.w, 32);
    ASSERT_TRUE(icon_fitsButton(b, 73, 38));
}

TEST(a_full_icon_is_kept_whole)
{
    clear();
    fill(32, 0, 0, 32, 32); /* Silky RedOnion */
    IconBox b = icon_visibleBox(px, 32, 32, 32, A);
    ASSERT_EQ(b.x, 0);
    ASSERT_EQ(b.y, 0);
    ASSERT_EQ(b.w, 32);
    ASSERT_EQ(b.h, 32);
    ASSERT_TRUE(icon_fitsButton(b, 73, 38));
}

int main(void)
{
    RUN_TEST(a_transparent_icon_has_nothing_visible);
    RUN_TEST(a_drawing_low_in_a_square);
    RUN_TEST(a_small_drawing_in_a_big_square_is_cropped);
    RUN_TEST(a_full_icon_is_kept_whole);
    TEST_REPORT();
    return test_failures;
}
