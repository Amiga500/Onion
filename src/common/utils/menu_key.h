#ifndef MENU_KEY_H__
#define MENU_KEY_H__

#include <stdbool.h>

// MENU with another key is for keymon: with the volume it sets the
// brightness, with POWER it takes a screenshot. An app sees MENU too, and left
// at once (Guigacmt). It counts for the app when it is let go, and only when
// it was pressed alone.
typedef struct MenuKey {
    bool down, alone;
} MenuKey;

// For each press and each release, the repeats of a held one too.
// true: now it is for the app.
static inline bool menu_let_go(MenuKey *m, bool is_menu, bool pressed)
{
    if (!is_menu) {
        if (pressed)
            m->alone = false;
        return false;
    }
    if (pressed) {
        if (!m->down)
            m->alone = true;
        m->down = true;
        return false;
    }
    const bool now = m->down && m->alone; // not one pressed before the app
    m->down = false;
    return now;
}

#endif // MENU_KEY_H__
