/**
 * @file test_gs_overlay_orphan.c
 * @brief Tests for src/gameSwitcher/gs_overlay_orphan.h (production header)
 *
 * The GameSwitcher opened over a game ends by itself when the RetroArch
 * under it ends (a crash): runtime.sh then opens its own, and the old one
 * stayed open behind it for ever.
 *
 * Build and run: make -f Makefile.unit test_gs_overlay_orphan
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../src/gameSwitcher/gs_overlay_orphan.h"
#include "onion_test.h"

TEST(retroarch_gone_under_the_overlay)
{
    ASSERT_TRUE(gs_overlayOrphaned(true, 1234, false));
}

TEST(retroarch_still_running)
{
    ASSERT_FALSE(gs_overlayOrphaned(true, 1234, true));
}

/* Opened from MainUI (no --overlay): no RetroArch to follow. */
TEST(not_an_overlay)
{
    ASSERT_FALSE(gs_overlayOrphaned(false, 1234, false));
    ASSERT_FALSE(gs_overlayOrphaned(false, 0, false));
}

/* The PID was never captured: nothing to tell, stay as before. */
TEST(pid_never_captured)
{
    ASSERT_FALSE(gs_overlayOrphaned(true, 0, false));
    ASSERT_FALSE(gs_overlayOrphaned(true, -1, false));
}

static char *read_source(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (f == NULL)
        return NULL;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    char *s = calloc(1, (size_t)n + 1);
    if (s != NULL && fread(s, 1, (size_t)n, f) != (size_t)n) {
        free(s);
        s = NULL;
    }
    fclose(f);
    return s;
}

/* The main loop asks, and the exit path then touches nothing: the check
 * comes before "exit to menu", which removes .runGameSwitcher and
 * cmd_to_run.sh (runtime.sh's GameSwitcher needs both). */
TEST(main_loop_uses_it)
{
    char *src = read_source("../src/gameSwitcher/gameSwitcher.c");
    ASSERT_TRUE(src != NULL);
    if (src == NULL)
        return;
    const char *loop = strstr(src, "while (!appState.quit)");
    const char *ask = strstr(src, "overlay_retroarchGone()");
    const char *gone = strstr(src, "if (appState.retroarch_gone)");
    const char *menu = strstr(src, "if (appState.exit_to_menu)");
    ASSERT_TRUE(loop != NULL && ask != NULL && ask > loop);
    ASSERT_TRUE(gone != NULL && menu != NULL && gone < menu);
    free(src);
}

int main(void)
{
    printf("\n=== gs_overlay_orphan.h Unit Tests ===\n\n");
    RUN_TEST(retroarch_gone_under_the_overlay);
    RUN_TEST(retroarch_still_running);
    RUN_TEST(not_an_overlay);
    RUN_TEST(pid_never_captured);
    RUN_TEST(main_loop_uses_it);
    TEST_REPORT();
    return test_failures;
}
