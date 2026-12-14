#ifndef UTILS_SWAP_AB_H__
#define UTILS_SWAP_AB_H__

// Tweaks > Buttons > Swap A/B in menus: with .tmp_update/config/.swapab, B
// confirms and A goes back in RedOnion's menus, as in Open MainUI 1.2.1,
// which reads the same flag (issue #328). Only where the menus read the
// buttons (updateKeystate, the GameSwitcher's direct input) and draw their
// hints: keymon, RetroArch and the games keep A and B as they are.
// Read once, the first time it is needed: a change applies from the next
// start of each program.

#include <stdbool.h>
#include <unistd.h>

#include "system/keymap_sw.h"

#ifndef SWAPAB_FLAG_PATH
#define SWAPAB_FLAG_PATH "/mnt/SDCARD/.tmp_update/config/.swapab"
#endif

static int swapab_state = -1; // -1: not read yet

static inline bool swapab_on(void)
{
    if (swapab_state < 0)
        swapab_state = access(SWAPAB_FLAG_PATH, F_OK) == 0;
    return swapab_state == 1;
}

// For the tests: read the flag again.
static inline void swapab_reload(void)
{
    swapab_state = -1;
}

// The menu's key for a physical key: A and B exchanged while the swap is
// on, every other key as it is. Its own inverse.
static inline SDLKey swapab_key(SDLKey key)
{
    if (!swapab_on())
        return key;
    if (key == SW_BTN_A)
        return SW_BTN_B;
    if (key == SW_BTN_B)
        return SW_BTN_A;
    return key;
}

#endif // UTILS_SWAP_AB_H__
