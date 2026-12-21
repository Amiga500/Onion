/**
 * @file test_prompt_args.c
 * @brief Tests for src/prompt/prompt_args.h
 *
 * prompt's choices are copied from the command line: a long one (a ROM
 * name of 256 characters or more) was left without its end.
 *
 * Build and run: cc -o /tmp/t test_prompt_args.c && /tmp/t
 * (test_scripts.sh: prompt_command_line_args)
 */

#include "../src/prompt/prompt_args.h"
#include "onion_test.h"

TEST(a_short_choice_is_copied_whole)
{
    char *s = prompt_argCopy("Tobu Tobu Girl", 256);
    ASSERT_NOT_NULL(s);
    ASSERT_STREQ("Tobu Tobu Girl", s);
    free(s);
}

TEST(a_long_choice_is_cut_and_ended)
{
    char arg[301];
    memset(arg, 'x', 300);
    arg[300] = '\0';
    char *s = prompt_argCopy(arg, 256);
    ASSERT_NOT_NULL(s);
    ASSERT_EQ(256, (int)strlen(s));
    free(s);
}

TEST(a_choice_of_exactly_max_characters_is_ended)
{
    char arg[257];
    memset(arg, 'y', 256);
    arg[256] = '\0';
    char *s = prompt_argCopy(arg, 256);
    ASSERT_NOT_NULL(s);
    ASSERT_EQ(256, (int)strlen(s));
    free(s);
}

int main(void)
{
    RUN_TEST(a_short_choice_is_copied_whole);
    RUN_TEST(a_long_choice_is_cut_and_ended);
    RUN_TEST(a_choice_of_exactly_max_characters_is_ended);
    TEST_REPORT();
    return test_failures;
}
