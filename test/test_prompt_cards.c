// prompt's --cards: two large choices and one below (src/prompt/prompt_cards.h)
#include "../src/prompt/prompt_cards.h"
#include "onion_test.h"

static char *CHOICES[] = {"Small update\t22 MB\tOnly the changed files. Quicker.",
                          "Full package\t477 MB\tAll the files. Repairs missing ones too.", "Not now", "Another"};

TEST(a_choice_is_a_name_something_large_and_a_note)
{
    PromptCard c[PROMPT_CARDS];
    ASSERT_TRUE(prompt_useCards(true, 3, CHOICES, c));
    ASSERT_STREQ(c[0].name, "Small update");
    ASSERT_STREQ(c[0].large, "22 MB");
    ASSERT_STREQ(c[0].note, "Only the changed files. Quicker.");
    ASSERT_STREQ(c[1].name, "Full package");
    ASSERT_STREQ(c[1].large, "477 MB");
}

TEST(any_other_choices_are_a_list)
{
    PromptCard c[PROMPT_CARDS];
    ASSERT_FALSE(prompt_useCards(false, 3, CHOICES, c));
    ASSERT_FALSE(prompt_useCards(true, 2, CHOICES, c));
    ASSERT_FALSE(prompt_useCards(true, 4, CHOICES, c));
    ASSERT_FALSE(prompt_useCards(true, 3, CHOICES + 1, c)); // the second is a plain name
    char *odd[] = {"One\tdetail", "Two\t2\tnote", "No"}, *empty[] = {"\t1\tnote", "Two\t2\tnote", "No"};
    ASSERT_FALSE(prompt_useCards(true, 3, odd, c));
    ASSERT_FALSE(prompt_useCards(true, 3, empty, c));
}

TEST(longer_than_a_card_holds_is_cut)
{
    char longer[600];
    memset(longer, 'a', sizeof(longer));
    longer[200] = longer[400] = '\t';
    longer[599] = '\0';
    PromptCard c;
    ASSERT_TRUE(prompt_cardSplit(longer, &c));
    ASSERT_EQ(strlen(c.name), sizeof(c.name) - 1);
    ASSERT_EQ(strlen(c.large), sizeof(c.large) - 1);
    ASSERT_EQ(strlen(c.note), sizeof(c.note) - 1);
}

TEST(the_keys_go_round_the_three)
{
    int card = 0;
    ASSERT_EQ(prompt_cardsMove(0, CARDS_RIGHT, &card), 1);
    ASSERT_EQ(prompt_cardsMove(1, CARDS_RIGHT, &card), 1);
    ASSERT_EQ(prompt_cardsMove(1, CARDS_UP, &card), 1);
    ASSERT_EQ(prompt_cardsMove(1, CARDS_DOWN, &card), 2);
    ASSERT_EQ(prompt_cardsMove(2, CARDS_DOWN, &card), 2);
    ASSERT_EQ(prompt_cardsMove(2, CARDS_LEFT, &card), 2);
    ASSERT_EQ(prompt_cardsMove(2, CARDS_UP, &card), 1); // back where it was
    ASSERT_EQ(prompt_cardsMove(1, CARDS_LEFT, &card), 0);
    ASSERT_EQ(prompt_cardsMove(0, CARDS_LEFT, &card), 0);
}

static int ten_each(const char *text, void *ctx)
{
    (void)ctx;
    return 10 * (int)strlen(text);
}

TEST(a_note_goes_on_two_lines)
{
    char line[2][128];
    prompt_cardWrap("Quick", line, 200, ten_each, NULL);
    ASSERT_STREQ(line[0], "Quick");
    ASSERT_STREQ(line[1], "");
    prompt_cardWrap("Only the changed files. Quicker.", line, 200, ten_each, NULL);
    ASSERT_STREQ(line[0], "Only the changed");
    ASSERT_STREQ(line[1], "files. Quicker.");
    prompt_cardWrap("Unbreakable_and_very_long", line, 50, ten_each, NULL); // shortened when drawn
    ASSERT_STREQ(line[0], "Unbreakable_and_very_long");
    ASSERT_STREQ(line[1], "");
    prompt_cardWrap("Unbreakable_and_very_long end", line, 50, ten_each, NULL);
    ASSERT_STREQ(line[0], "Unbreakable_and_very_long");
    ASSERT_STREQ(line[1], "end");
}

int main(void)
{
    printf("\n=== prompt_cards.h Unit Tests ===\n\n");
    RUN_TEST(a_choice_is_a_name_something_large_and_a_note);
    RUN_TEST(any_other_choices_are_a_list);
    RUN_TEST(longer_than_a_card_holds_is_cut);
    RUN_TEST(the_keys_go_round_the_three);
    RUN_TEST(a_note_goes_on_two_lines);
    TEST_REPORT();
    return test_failures;
}
