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

// Read the flag again (keystate_applySwapAB, the tests).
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

// The letter on the button that does the menu's A (confirm) or B (back):
// the hints show the button to press.
static inline const char *swapab_letter(SDLKey key)
{
    return swapab_key(key) == SW_BTN_B ? "B" : "A";
}

// A hint's button as written in the code, "A" or "B": the one to press.
// Any other name (X, SELECT, L2, SELECT+START) as it is.
static inline const char *swapab_hint(const char *button)
{
    if (button != NULL && button[0] != '\0' && button[1] == '\0') {
        if (button[0] == 'A')
            return swapab_letter(SW_BTN_A);
        if (button[0] == 'B')
            return swapab_letter(SW_BTN_B);
    }
    return button;
}

// The theme picture of that button: icon-A-54 or icon-B-54.
static inline const char *swapab_icon(SDLKey key)
{
    return swapab_key(key) == SW_BTN_B ? "icon-B-54" : "icon-A-54";
}

#endif // UTILS_SWAP_AB_H__
