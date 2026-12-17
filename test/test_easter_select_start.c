/**
 * @file test_easter_select_start.c
 * @brief Tests for src/easter/select_start.h (production header)
 *
 * SELECT+START leaves the easter egg in either order (robcodedev); SELECT
 * alone switches the music when let go, and not when it was part of
 * SELECT+START.
 *
 * Build and run: make -f Makefile.unit test_easter_select_start
 */

#include "../src/easter/select_start.h"
#include "onion_test.h"

#define SEL true
#define STA false
#define DOWN true
#define UP false

TEST(select_then_start_quits)
{
    SelectStart s = {0};
    ASSERT_EQ(selectStart_key(&s, SEL, DOWN), SS_NONE);
    ASSERT_EQ(selectStart_key(&s, STA, DOWN), SS_QUIT);
}

TEST(start_then_select_quits)
{
    SelectStart s = {0};
    ASSERT_EQ(selectStart_key(&s, STA, DOWN), SS_NONE);
    ASSERT_EQ(selectStart_key(&s, SEL, DOWN), SS_QUIT);
}

TEST(select_alone_switches_the_music_when_let_go)
{
    SelectStart s = {0};
    ASSERT_EQ(selectStart_key(&s, SEL, DOWN), SS_NONE);
    ASSERT_EQ(selectStart_key(&s, SEL, UP), SS_MUSIC);
    ASSERT_EQ(selectStart_key(&s, SEL, DOWN), SS_NONE);
    ASSERT_EQ(selectStart_key(&s, SEL, UP), SS_MUSIC);
}

TEST(no_music_change_after_select_start)
{
    SelectStart s = {0};
    selectStart_key(&s, SEL, DOWN);
    selectStart_key(&s, STA, DOWN);
    ASSERT_EQ(selectStart_key(&s, SEL, UP), SS_NONE);
    ASSERT_EQ(selectStart_key(&s, STA, UP), SS_NONE);
    /* both up: SELECT works again */
    selectStart_key(&s, SEL, DOWN);
    ASSERT_EQ(selectStart_key(&s, SEL, UP), SS_MUSIC);
}

TEST(start_alone_keeps_its_use)
{
    SelectStart s = {0};
    ASSERT_EQ(selectStart_key(&s, STA, DOWN), SS_NONE);
    ASSERT_FALSE(s.combo);
    ASSERT_EQ(selectStart_key(&s, STA, UP), SS_NONE);
}

TEST(only_once_while_held)
{
    SelectStart s = {0};
    selectStart_key(&s, SEL, DOWN);
    ASSERT_EQ(selectStart_key(&s, STA, DOWN), SS_QUIT);
    selectStart_key(&s, STA, UP);
    ASSERT_EQ(selectStart_key(&s, STA, DOWN), SS_NONE);
}

TEST(a_release_without_a_press)
{
    SelectStart s = {0};
    /* SELECT held when the game started: its release changes nothing */
    ASSERT_EQ(selectStart_key(&s, SEL, UP), SS_NONE);
    ASSERT_EQ(selectStart_key(NULL, SEL, DOWN), SS_NONE);
}

TEST(the_game_uses_it)
{
    FILE *f = fopen("../src/easter/easter.c", "r");
    ASSERT_NOT_NULL(f);
    static char buf[1 << 20];
    size_t n = fread(buf, 1, sizeof buf - 1, f);
    fclose(f);
    buf[n] = 0;
    ASSERT_NOT_NULL(strstr(buf, "selectStart_key(&select_start"));
    ASSERT_NOT_NULL(strstr(buf, "if (act == SS_QUIT)"));
    /* SELECT no longer switches the music on its press */
    ASSERT_NULL(strstr(buf, "case SDLK_RCTRL:   /* SELECT */"));
}

int main(void)
{
    printf("\n=== Easter egg: SELECT+START ===\n\n");
    RUN_TEST(select_then_start_quits);
    RUN_TEST(start_then_select_quits);
    RUN_TEST(select_alone_switches_the_music_when_let_go);
    RUN_TEST(no_music_change_after_select_start);
    RUN_TEST(start_alone_keeps_its_use);
    RUN_TEST(only_once_while_held);
    RUN_TEST(a_release_without_a_press);
    RUN_TEST(the_game_uses_it);
    TEST_REPORT();
    return test_failures;
}
