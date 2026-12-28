// The apps' shared text with letters that Exo 2 does not have
// (cui_fontFor() in src/common/theme/render/canvas_ui.h).
#include <SDL/SDL.h>
#include <SDL/SDL_ttf.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#define CUI_FONT_PATH "../static/build/miyoo/app/Exo-2-Bold-Italic.ttf"
#define CUI_FONT_WIDE "../static/build/miyoo/app/wqy-microhei.ttc"
#include "../src/common/theme/render/canvas_ui.h"
#include "onion_test.h"


// Points drawn, and where the first and the last line of them are
static int drawn(const char *s, int *top, int *bottom)
{
    CuiCanvas c = {NULL, 640};
    static uint32_t page[640 * 60];
    c.px = page;
    int n = 0;
    memset(page, 0, sizeof(page));
    cui_text(&c, 4, 30, s, 22, CUI_WHITE, CUI_LEFT);
    *top = -1;
    for (int i = 0; i < 640 * 60; i++)
        if (page[i] & 0xFFFFFF) {
            n++;
            *top = *top < 0 ? i / 640 : *top;
            *bottom = i / 640;
        }
    return n;
}

static bool wide(const char *s)
{
    CuiFont *f = cui_font(22);
    return cui_fontFor(f, s) != f->font;
}

TEST(only_when_a_letter_is_missing)
{
    ASSERT_FALSE(wide("Plain"));
    ASSERT_FALSE(wide("Pok\xC3\xA9mon \xC5\x81\xC3\xB3\xC4\x91\xC5\xBA \xC2\xB7 \xE2\x82\xAC"));
    ASSERT_FALSE(wide("\xD0\xA2\xD0\xB5\xD1\x81\xD1\x82")); // Cyrillic: Exo 2 has it
    ASSERT_TRUE(wide("\xE4\xBD\xA0"));                      // Chinese
    ASSERT_TRUE(wide("A \xE3\x81\x93"));                    // Japanese
    ASSERT_TRUE(wide("\xEC\x8A\x88"));                      // Korean
    ASSERT_TRUE(wide("\xF0\x9F\x8E\xAE"));                  // four bytes
}

TEST(they_are_drawn_on_the_same_line)
{
    int top, bottom, h, g;
    ASSERT_TRUE(drawn("H", &h, &g) > 50);
    // two of those that the fallback font leaves blank
    ASSERT_TRUE(drawn("\xE4\xBD\xA0", &top, &bottom) > 100);
    ASSERT_TRUE(drawn("\xE4\xB8\x83", &top, &bottom) > 30);
    ASSERT_TRUE(drawn("\xEC\x8A\x88", &top, &bottom) > 100);
    ASSERT_TRUE(top > h - 8 && bottom < g + 8);
}

TEST(a_cut_letter_is_no_harm)
{
    int t, b;
    ASSERT_TRUE(cui_text_width("A\xE4", 22) >= 0 && cui_text_width("\xE4\xBD", 22) >= 0 && cui_text_width("\xD0", 22) >= 0);
    drawn("\xE4\xBD", &t, &b);
    drawn("\xF0\x9F", &t, &b);
    ASSERT_EQ(0, cui_text_width("", 22));
}

int main(void)
{
    RUN_TEST(only_when_a_letter_is_missing);
    RUN_TEST(they_are_drawn_on_the_same_line);
    RUN_TEST(a_cut_letter_is_no_harm);
    TEST_REPORT();
    return test_failures;
}
