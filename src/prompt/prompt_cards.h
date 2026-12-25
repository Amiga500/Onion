#ifndef PROMPT_CARDS_H__
#define PROMPT_CARDS_H__

#include <stdbool.h>
#include <stdio.h>
#include <string.h>

// --cards: two choices side by side as large cards, each a name, something
// large (a size) and a note, and a third one below, as wide as both. The two
// are "Name<tab>large<tab>note", the third a plain name. The answer is the
// choice's index, as in the list. Any other choices: the list.
#define PROMPT_CARDS 2

typedef struct {
    char name[64];
    char large[32];
    char note[128];
} PromptCard;

enum { CARDS_UP,
       CARDS_DOWN,
       CARDS_LEFT,
       CARDS_RIGHT };

static bool prompt_cardSplit(const char *choice, PromptCard *card)
{
    const char *a = strchr(choice, '\t'), *b = a != NULL ? strchr(a + 1, '\t') : NULL;
    if (b == NULL || a == choice || b == a + 1)
        return false;
    snprintf(card->name, sizeof(card->name), "%.*s", (int)(a - choice), choice);
    snprintf(card->large, sizeof(card->large), "%.*s", (int)(b - a - 1), a + 1);
    snprintf(card->note, sizeof(card->note), "%s", b + 1);
    return true;
}

static bool prompt_useCards(bool asked, int count, char *const *choices, PromptCard *cards)
{
    return asked && count == PROMPT_CARDS + 1 && strchr(choices[PROMPT_CARDS], '\t') == NULL &&
           prompt_cardSplit(choices[0], &cards[0]) && prompt_cardSplit(choices[1], &cards[1]);
}

// Where a direction leads; card: the last of the two it was on, UP goes back
// there
static int prompt_cardsMove(int pos, int dir, int *card)
{
    if (pos < PROMPT_CARDS)
        *card = pos;
    if (dir == CARDS_DOWN)
        return PROMPT_CARDS;
    if (dir == CARDS_UP)
        return *card;
    if (pos == PROMPT_CARDS)
        return pos;
    return dir == CARDS_RIGHT ? 1 : 0;
}

// A note on two lines of at most max_w: the first takes the words that fit,
// the second the others. width(text, ctx): in pixels.
static void prompt_cardWrap(const char *note, char line[2][128], int max_w,
                            int (*width)(const char *, void *), void *ctx)
{
    snprintf(line[0], sizeof(line[0]), "%s", note);
    line[1][0] = '\0';
    if (width(line[0], ctx) <= max_w)
        return;
    for (char *end = strrchr(line[0], ' '); end != NULL; end = strrchr(line[0], ' ')) {
        *end = '\0';
        if (width(line[0], ctx) > max_w && strchr(line[0], ' ') != NULL)
            continue;
        snprintf(line[1], sizeof(line[1]), "%s", note + (end - line[0]) + 1);
        return;
    }
}

#endif // PROMPT_CARDS_H__
