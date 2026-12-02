#ifndef GAME_SWITCHER_MENU_A_H__
#define GAME_SWITCHER_MENU_A_H__

#include <stdbool.h>

// MENU+A held is keymon's screen recorder hotkey. In the GameSwitcher the
// release of A resumed the selected game (Amiga500: the recording started
// and the game came back), and with A down before MENU, MENU let go first
// closed the GameSwitcher too. An A held together with MENU is the
// hotkey's: its release does nothing, nor does that MENU's.

typedef struct {
    bool menu_held, a_held;
    bool a_with_menu; // MENU and A were held together since A went down
} GsMenuA;

// MENU (is_menu) or A went down (pressed) or up
static inline void gsMenuA_key(GsMenuA *s, bool is_menu, bool pressed)
{
    if (is_menu)
        s->menu_held = pressed;
    else
        s->a_held = pressed;
    if (s->menu_held && s->a_held)
        s->a_with_menu = true;
}

// On A's release: true when it is a plain A press (resume, choose)
static inline bool gsMenuA_aActs(GsMenuA *s)
{
    bool acts = !s->a_with_menu;
    s->a_with_menu = false;
    return acts;
}

// On MENU's release: true when A is still held from the hotkey
static inline bool gsMenuA_menuWasCombo(const GsMenuA *s)
{
    return s->a_with_menu;
}

#endif // GAME_SWITCHER_MENU_A_H__
