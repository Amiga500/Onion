#ifndef KIDS_PARENT_MENU_H__
#define KIDS_PARENT_MENU_H__

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

/* The parent menu's rows and the note on how to get there: no SDL here, so
 * the host tests read them too (test/test_kids_parent_menu.c). */

// Five rows (Veuks); the switches set once and left alone are in Other
// options. Leaving is what the menu is opened for: first. "Switch to Guest
// profile" was, already selected, and A there changed profile instead.
typedef enum {
    MENU_UNLOCK,
    MENU_SWITCHPROFILE,
    MENU_ADDTIME,
    MENU_CAROUSEL_SETTINGS,
    MENU_OTHER_OPTIONS,
    MENU_ROWS
} ParentMenuRow;

// kidui --menu-row: where the menu opens again after an action that leaves
// it open, so one more A does not leave Kids Mode.
static inline ParentMenuRow parentMenu_rowFromName(const char *name)
{
    if (name != NULL && strcmp(name, "time") == 0)
        return MENU_ADDTIME;
    if (name != NULL && strcmp(name, "profile") == 0)
        return MENU_SWITCHPROFILE;
    return MENU_UNLOCK;
}

// The A that confirmed the PIN, pressed twice, must not choose a row of the
// menu that opens after it. shown_at: when it was first drawn, 0 = not yet.
#define PARENT_MENU_GUARD_MS 500

static inline bool parentMenu_tooSoon(uint32_t now, uint32_t shown_at)
{
    return shown_at == 0 || now - shown_at < PARENT_MENU_GUARD_MS;
}

// B in the carousel, where it has nothing to go back to: how to leave, for a
// moment. until: when it goes, 0 = not shown.
#define EXIT_NOTE_MS 4000

static inline uint32_t exitNote_until(uint32_t now)
{
    uint32_t until = now + EXIT_NOTE_MS;
    return until != 0 ? until : 1;
}

static inline bool exitNote_ended(uint32_t now, uint32_t until)
{
    return until != 0 && (int32_t)(now - until) >= 0;
}

#endif // KIDS_PARENT_MENU_H__
