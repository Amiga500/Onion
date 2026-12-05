#ifndef PROMPT_COLOUR_H__
#define PROMPT_COLOUR_H__

// The prompt's message is in the theme's grid colour (as Onion's: grey on
// Silky RedOnion). Some themes' grid colour is the background's own: #67c867
// on Onion Boy's green, #333333 on Analogue's black, #cccccc on Analogue
// Blanche's white (found checking the 26 themes of the test device). When
// it does not stand out on the list's background, the list colour is used.

#include <stdbool.h>
#include <stdlib.h>

static inline bool prompt_messageUsesGrid(int grid_luma, int background_luma)
{
    return abs(grid_luma - background_luma) >= 60;
}

#endif // PROMPT_COLOUR_H__
