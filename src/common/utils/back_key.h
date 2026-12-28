#ifndef BACK_KEY_H__
#define BACK_KEY_H__

#include <stdbool.h>
#include <stdint.h>

// B goes up a folder, and at the top it leaves the app. Pressed quickly to go
// up through many, one too many left it: at the top it counts only when the
// one before is BACK_KEY_PAUSE ms old.
#define BACK_KEY_PAUSE 500

typedef struct BackKey {
    uint32_t last; // ms, of the B before
    bool pressed;  // there was one
} BackKey;

// For each B. at_top: there is nothing left to go back from. true: leave.
static inline bool back_leaves(BackKey *b, uint32_t now, bool at_top)
{
    const bool quick = b->pressed && now - b->last < BACK_KEY_PAUSE;
    b->pressed = true;
    b->last = now;
    return at_top && !quick;
}

#endif // BACK_KEY_H__
