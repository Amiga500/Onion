/**
 * @file test_accent_palette.c
 * @brief Tweaks > Look and feel > Custom color...: the palette
 *        (accent_palette.h)
 *
 * Build and run: make -f Makefile.unit test_accent_palette
 */
#include "onion_test.h"

#include "../src/tweaks/accent_palette.h"

TEST(every_cell_is_another_colour)
{
    for (int i = 0; i < ACCENT_PAL_CELLS; i++)
        for (int j = i + 1; j < ACCENT_PAL_CELLS; j++)
            ASSERT_TRUE(accentPal_colour(i) != accentPal_colour(j));
}

TEST(what_is_saved_is_always_readable)
{
    AccentPalette p = {0};
    p.moved = true;
    for (p.cell = 0; p.cell < ACCENT_PAL_CELLS; p.cell++) {
        uint32_t saved = accentPal_saved(&p);
        ASSERT_TRUE(agen_readable(saved));
        // the table is Balance's
        ASSERT_EQ(saved, agen_balance(accentPal_colour(p.cell), NULL));
        // a cell without the dot is saved as it is
        if (agen_readable(accentPal_picked(&p)))
            ASSERT_EQ(saved, accentPal_picked(&p));
    }
}

TEST(a_dot_or_saved_as_it_is)
{
    AccentPalette p = {0};
    p.moved = true;
    int dots = 0;
    for (p.cell = 0; p.cell < ACCENT_PAL_CELLS; p.cell++) {
        uint32_t from = accentPal_picked(&p), to = accentPal_saved(&p);
        if (accentPal_tooLight(from)) {
            dots++;
            ASSERT_TRUE(agen_luminance(to) < agen_luminance(from));
        }
        else
            ASSERT_EQ(to, from);
    }
    printf("    %d with a dot of %d\n", dots, ACCENT_PAL_CELLS);
}

TEST(no_two_cells_look_the_same)
{
    double least = 1;
    for (int i = 0; i < ACCENT_PAL_CELLS; i++)
        for (int j = i + 1; j < ACCENT_PAL_CELLS; j++) {
            double lab[3];
            agen_oklab(accentPal_colour(i), lab);
            double d = sqrt(agen_labDistance(accentPal_colour(j), lab));
            if (d < least)
                least = d;
        }
    printf("    the two closest cells: %.3f\n", least);
    ASSERT_TRUE(least > 0.02); // 0.02 is about the least seen
}

TEST(opens_on_a_cell_colour)
{
    AccentPalette p;
    for (int i = 0; i < ACCENT_PAL_CELLS; i++) {
        accentPal_open(&p, accentPal_colour(i));
        ASSERT_EQ(p.cell, i);
    }
}

TEST(a_colour_between_the_cells_is_kept)
{
    AccentPalette p;
    accentPal_open(&p, 0x9E2C45);
    ASSERT_EQ(accentPal_picked(&p), 0x9E2C45u);
    ASSERT_EQ(accentPal_saved(&p), 0x9E2C45u);
    // against the top edge nothing moves: still the same colour
    p.cell = 3;
    ASSERT_FALSE(accentPal_move(&p, ACCENT_PAL_UP));
    ASSERT_EQ(accentPal_picked(&p), 0x9E2C45u);
    ASSERT_TRUE(accentPal_move(&p, ACCENT_PAL_DOWN));
    ASSERT_EQ(accentPal_picked(&p), accentPal_colour(3 + ACCENT_PAL_COLS));
    // the page opened again on another colour: not the answer kept before
    accentPal_open(&p, 0xB66005);
    ASSERT_EQ(accentPal_saved(&p), 0xB66005u);
}

TEST(the_edges)
{
    AccentPalette p;
    accentPal_open(&p, accentPal_colour(0));
    ASSERT_TRUE(accentPal_move(&p, ACCENT_PAL_LEFT));
    ASSERT_EQ(p.cell, ACCENT_PAL_COLS - 1); // round, in the same row
    ASSERT_TRUE(accentPal_move(&p, ACCENT_PAL_RIGHT));
    ASSERT_EQ(p.cell, 0);
    p.cell = ACCENT_PAL_CELLS - 1;
    ASSERT_FALSE(accentPal_move(&p, ACCENT_PAL_DOWN));
    ASSERT_EQ(p.cell, ACCENT_PAL_CELLS - 1);
}

int main(void)
{
    RUN_TEST(every_cell_is_another_colour);
    RUN_TEST(what_is_saved_is_always_readable);
    RUN_TEST(a_dot_or_saved_as_it_is);
    RUN_TEST(no_two_cells_look_the_same);
    RUN_TEST(opens_on_a_cell_colour);
    RUN_TEST(a_colour_between_the_cells_is_kept);
    RUN_TEST(the_edges);
    TEST_REPORT();
    return test_failures;
}
