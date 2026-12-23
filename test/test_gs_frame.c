/**
 * @file test_gs_frame.c
 * @brief Tests for src/gameSwitcher/gs_frame.h (production header)
 *
 * The GameSwitcher redraws the whole screen only when its state changed,
 * the name bar alone while a visible name scrolls, and nothing otherwise.
 *
 * Build and run: make -f Makefile.unit test_gs_frame
 */

#include "../src/gameSwitcher/gs_frame.h"

#include <stdio.h>
#include <string.h>
#include "onion_test.h"

TEST(changed_is_full_frame)
{
    ASSERT_EQ(GS_FRAME_FULL, gs_frameKind(true, false, false));
    ASSERT_EQ(GS_FRAME_FULL, gs_frameKind(true, true, true));
    ASSERT_EQ(GS_FRAME_FULL, gs_frameKind(true, false, true));
}

TEST(visible_scrolling_name_is_name_only)
{
    ASSERT_EQ(GS_FRAME_NAME_ONLY, gs_frameKind(false, true, true));
}

/* Full-screen view or pop menu open: the name is not drawn, so a long
 * name must not cost a frame. */
TEST(hidden_scrolling_name_is_skipped)
{
    ASSERT_EQ(GS_FRAME_SKIP, gs_frameKind(false, false, true));
}

TEST(idle_is_skipped)
{
    ASSERT_EQ(GS_FRAME_SKIP, gs_frameKind(false, true, false));
    ASSERT_EQ(GS_FRAME_SKIP, gs_frameKind(false, false, false));
}

/* A long name drawn only when the part shown changes: at every frame the
 * screen shows what it showed when the name was redrawn at every frame,
 * with no redraw in the rests at each end (20 frames each). */
TEST(resting_name_is_not_redrawn)
{
    const int speed = 10, start = 20, end = 20, name_w = 700, shown_w = 500;
    int x_always = -start * speed, x_lazy = x_always;
    int shown_always = -1, shown_lazy = -1, redraws = 0, frames = 0;
    for (int f = 0; f < 600; f++) {
        /* the old loop: draw, then advance */
        shown_always = gs_nameOffset(x_always, name_w, shown_w);
        x_always = gs_nameScrollNext(x_always, speed, name_w, shown_w, start, end);
        /* the new loop: skip when the same part would be drawn */
        if (shown_lazy == gs_nameOffset(x_lazy, name_w, shown_w)) {
            x_lazy = gs_nameScrollNext(x_lazy, speed, name_w, shown_w, start, end);
        }
        else {
            shown_lazy = gs_nameOffset(x_lazy, name_w, shown_w);
            redraws++;
            x_lazy = gs_nameScrollNext(x_lazy, speed, name_w, shown_w, start, end);
        }
        ASSERT_EQ(shown_lazy, shown_always);
        ASSERT_EQ(x_lazy, x_always);
        frames++;
    }
    /* each cycle: 20 rest + 20 slide + 20 rest frames, about one in three drawn */
    ASSERT_TRUE(redraws < frames / 2);
}

/* gameSwitcher.c skips a name-only frame that would draw the same part. */
TEST(main_loop_skips_a_resting_name)
{
    FILE *fp = fopen("../src/gameSwitcher/gameSwitcher.c", "r");
    ASSERT_TRUE(fp != NULL);
    static char src[1 << 18];
    size_t n = fread(src, 1, sizeof(src) - 1, fp);
    fclose(fp);
    src[n] = '\0';
    const char *skip = strstr(src, "if (frame == GS_FRAME_NAME_ONLY &&\n                appState.game_name_size.x == gs_nameOffset(");
    const char *draw = strstr(src, "renderGameName(&appState);");
    ASSERT_TRUE(skip != NULL && draw != NULL && skip < draw);
}

int main(void)
{
    printf("\n=== gs_frame.h Unit Tests ===\n\n");
    RUN_TEST(changed_is_full_frame);
    RUN_TEST(visible_scrolling_name_is_name_only);
    RUN_TEST(hidden_scrolling_name_is_skipped);
    RUN_TEST(idle_is_skipped);
    RUN_TEST(resting_name_is_not_redrawn);
    RUN_TEST(main_loop_skips_a_resting_name);
    TEST_REPORT();
    return test_failures;
}
