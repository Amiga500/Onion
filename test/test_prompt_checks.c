// prompt's --checks: switches in a list of choices (src/prompt/prompt_checks.h)
#include "../src/prompt/prompt_checks.h"
#include "onion_test.h"

#include <stdio.h>
#include <string.h>
#include <unistd.h>

TEST(the_first_choices_are_switches_the_others_are_not)
{
    ASSERT_TRUE(prompt_isCheck("101", 0));
    ASSERT_TRUE(prompt_isCheck("101", 2));
    ASSERT_FALSE(prompt_isCheck("101", 3));
    ASSERT_FALSE(prompt_isCheck("101", -1));
}

TEST(without_the_option_no_choice_is_a_switch)
{
    ASSERT_FALSE(prompt_isCheck("", 0));
    ASSERT_FALSE(prompt_checkOn("", 0));
}

TEST(a_switch_starts_as_the_option_says)
{
    ASSERT_TRUE(prompt_checkOn("10", 0));
    ASSERT_FALSE(prompt_checkOn("10", 1));
    ASSERT_FALSE(prompt_checkOn("10", 2));
}

TEST(the_answer_is_written_in_the_same_form)
{
    char path[64], line[16] = "";
    snprintf(path, sizeof(path), "/tmp/test_prompt_checks.%d", (int)getpid());
    ASSERT_TRUE(prompt_writeChecks(path, "0110"));
    FILE *fp = fopen(path, "r");
    ASSERT_NOT_NULL(fp);
    ASSERT_NOT_NULL(fgets(line, sizeof(line), fp));
    fclose(fp);
    unlink(path);
    ASSERT_STREQ("0110\n", line);
}

TEST(a_file_that_cannot_be_written_is_said)
{
    ASSERT_FALSE(prompt_writeChecks("/nonexistent/dir/x", "1"));
}

int main(void)
{
    RUN_TEST(the_first_choices_are_switches_the_others_are_not);
    RUN_TEST(without_the_option_no_choice_is_a_switch);
    RUN_TEST(a_switch_starts_as_the_option_says);
    RUN_TEST(the_answer_is_written_in_the_same_form);
    RUN_TEST(a_file_that_cannot_be_written_is_said);
    TEST_REPORT();
    return test_failures;
}
