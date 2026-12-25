/**
 * @file test_prompt_args.c
 * @brief Tests for src/prompt/prompt_args.h
 *
 * prompt's choices are copied from the command line: a long one (a ROM
 * name of 256 characters or more) was left without its end, and an
 * option given last (-t with no title) crashed it.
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

TEST(an_option_takes_the_next_argument)
{
    char *argv[] = {"prompt", "-t", "Game core", "OK", NULL};
    int i = 1;
    const char *v = prompt_optionValue(4, argv, &i);
    ASSERT_NOT_NULL(v);
    ASSERT_STREQ("Game core", v);
    ASSERT_EQ(2, i);
}

TEST(an_option_at_the_end_has_no_value)
{
    char *argv[] = {"prompt", "OK", "-t", NULL};
    int i = 2;
    ASSERT_NULL(prompt_optionValue(3, argv, &i));
    ASSERT_EQ(2, i);
}

/* "Name<tab>detail": the detail at the right of the row (the scraper's media
 * types). A choice without a tab stays as it was. */
TEST(a_detail_after_a_tab_is_split_off)
{
    char label[32] = "Box Art\tSS, LB, RA", detail[32] = "";
    ASSERT_TRUE(prompt_splitDetail(label, detail, sizeof(detail)));
    ASSERT_STREQ(label, "Box Art");
    ASSERT_STREQ(detail, "SS, LB, RA");

    char plain[32] = "Back", none[32] = "";
    ASSERT_FALSE(prompt_splitDetail(plain, none, sizeof(none)));
    ASSERT_STREQ(plain, "Back");
    ASSERT_STREQ(none, "");

    char empty[32] = "Back\t";
    ASSERT_FALSE(prompt_splitDetail(empty, none, sizeof(none)));
    ASSERT_STREQ(empty, "Back");

    char longer[32] = "A\t123456789", small[5] = "xxxx";
    ASSERT_TRUE(prompt_splitDetail(longer, small, sizeof(small)));
    ASSERT_STREQ(small, "1234");
}

int main(void)
{
    RUN_TEST(a_short_choice_is_copied_whole);
    RUN_TEST(a_long_choice_is_cut_and_ended);
    RUN_TEST(a_choice_of_exactly_max_characters_is_ended);
    RUN_TEST(an_option_takes_the_next_argument);
    RUN_TEST(an_option_at_the_end_has_no_value);
    RUN_TEST(a_detail_after_a_tab_is_split_off);
    TEST_REPORT();
    return test_failures;
}
