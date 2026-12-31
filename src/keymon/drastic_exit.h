#ifndef KEYMON_DRASTIC_EXIT_H__
#define KEYMON_DRASTIC_EXIT_H__

#include <stdbool.h>

// DraStic is closed with its own exit keys (MENU+L1), so that it saves its
// state. They were pressed once: when DraStic did not see them, MENU did
// nothing for 30 s and a power off then closed the game without its state.
// Seen on a Mini Plus in 2 of 62 closes with high-resolution 3D.

#define DRASTIC_EXIT_POLLS 150    // 30 s, looking every 0.2 s
#define DRASTIC_EXIT_ASK_EVERY 15 // 3 s: a state is written in less than 1

// Presses the exit keys, and again as long as DraStic is still there.
// `running`, `ask` and `pause` (0.2 s) get `arg`. Returns true once it has
// ended, false when it is still running after 30 s.
static inline bool drasticExit_wait(bool (*running)(void *), void (*ask)(void *),
                                    void (*pause)(void *), void *arg)
{
    for (int poll = 0; poll < DRASTIC_EXIT_POLLS; poll++) {
        if (!running(arg))
            return true;
        if (poll % DRASTIC_EXIT_ASK_EVERY == 0)
            ask(arg);
        pause(arg);
    }
    return !running(arg);
}

#endif // KEYMON_DRASTIC_EXIT_H__
