#ifndef KEYSTATE_H__
#define KEYSTATE_H__

#include <SDL/SDL.h>
#include <string.h>

#include "./input_wait.h"
#include "./msleep.h"
#include "./swap_ab.h"

typedef enum { RELEASED,
               PRESSED,
               REPEATING } KeyState;

static SDL_Event keystate_event;

// A call this long after the previous one comes after a wait (a script, a
// tool, a dialog drawn without reading keys): the keys pressed meanwhile are
// read all at once and a tap comes to nothing, as before one event a call
// was read. Read one at a time, a second B during "Resizing icons..." left
// one more menu, and a second A during "Applying tool..." ran it again.
#define KEYSTATE_STALE_MS 500
static Uint32 keystate_last_call = 0;
static bool keystate_came = false; // the last call read a key: more may be left

bool updateKeystate(KeyState keystate[320], bool *quit_flag, bool enabled,
                    SDLKey *changed_key)
{
    bool retval = false;

    Uint32 keystate_now = SDL_GetTicks();
    bool keystate_stale = keystate_last_call != 0 && keystate_now - keystate_last_call > KEYSTATE_STALE_MS;
    keystate_last_call = keystate_now;

    while (SDL_PollEvent(&keystate_event)) {
        // A and B exchanged here, press and release alike, when the
        // menus' swap is on (swap_ab.h)
        SDLKey key = swapab_key(keystate_event.key.keysym.sym);

        if (!enabled)
            continue;

        switch (keystate_event.type) {
        case SDL_QUIT:
            *quit_flag = true;
            if (changed_key != NULL)
                *changed_key = SDLK_UNKNOWN;
            break;
        case SDL_KEYDOWN:
            if (keystate[key] != RELEASED)
                keystate[key] = REPEATING;
            else
                keystate[key] = PRESSED;
            if (changed_key != NULL)
                *changed_key = key;
            retval = true;
            break;
        case SDL_KEYUP:
            keystate[key] = RELEASED;
            if (changed_key != NULL)
                *changed_key = key;
            retval = true;
            break;
        default:
            if (changed_key != NULL)
                *changed_key = SDLK_UNKNOWN;
            break;
        }

        // One key event a call, the rest left for the next: a press and its
        // release read together in a slow frame left only the release, and
        // the press was lost (Tweaks, while it drew its whole screen as
        // keymon's brightness bar went: #363).
        if (retval && !keystate_stale)
            break;
    }

    // For the loops with no pause of their own. Not when a key came: 4 ms are
    // 10 on the console (its kernel's step), and what the key does waited.
    keystate_came = retval;
    if (!retval)
        input_wait(4);

    return retval;
}

// The pause of a loop with nothing to do until the next key: four looks a
// second, and a key ends it. SDL makes the repeats of a held key when it is
// asked: while one is down, the short pause the loop had. (Less than
// KEYSTATE_STALE_MS, or the first key after it would be taken for an old one.)
// None after a key: the next one may be there already, read one a call.
#define KEYSTATE_REST_MS 250
static inline void keystate_rest(int held_ms)
{
    if (keystate_came)
        return;
    int count = 0;
    const Uint8 *keys = SDL_GetKeyState(&count);
    const bool held = keys == NULL || memchr(keys, 1, (size_t)count) != NULL;
    input_wait(held ? held_ms : KEYSTATE_REST_MS);
}

// State of `key` for a keystate array after code that may have read the
// input events itself (an action, a dialog): PRESSED while SDL still sees
// the key down, so its key repeats arrive as REPEATING and are not taken
// for a new press; RELEASED once the key is up.
static inline KeyState keystate_resync(SDLKey key)
{
    Uint8 *keys = SDL_GetKeyState(NULL);
    // SDL's array is the physical keys: the menu's A is B with the swap
    return keys != NULL && keys[swapab_key(key)] ? PRESSED : RELEASED;
}

// Swap A/B in menus turned on or off in this program: the flag is read again
// once A and B are both up and their releases were read, never under a held
// one (its release would be the other key's, and that one stay pressed).
static bool keystate_swapab_pending = false;

// True when A and B were exchanged now: the hints are to be drawn again.
static inline bool keystate_applySwapAB(const KeyState keystate[320])
{
    if (!keystate_swapab_pending || keystate[SW_BTN_A] != RELEASED || keystate[SW_BTN_B] != RELEASED)
        return false;
    const Uint8 *keys = SDL_GetKeyState(NULL);
    if (keys != NULL && (keys[SW_BTN_A] || keys[SW_BTN_B]))
        return false;
    keystate_swapab_pending = false;
    const bool before = swapab_on();
    swapab_reload();
    return swapab_on() != before;
}

#endif
