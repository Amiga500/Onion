#ifndef CHARGING_STATE_POWER_KEY_H__
#define CHARGING_STATE_POWER_KEY_H__

#include <stdbool.h>

// POWER on the charging screen (the console started on the cable): a
// short press turns the screen off and on, a press held for about half a
// second starts RedOnion. It started RedOnion while POWER was still down,
// and keymon, started right after, took the key held for a power-off: the
// console switched off as it came in (Amiga500, Mini+). It now starts on
// the release of that press.

#define CHARGING_POWER_HOLD_REPEATS 5 // key repeats, about half a second

typedef enum {
    CHARGING_POWER_NONE,
    CHARGING_POWER_TOGGLE_SCREEN, // a short press
    CHARGING_POWER_START          // a press held, now released
} ChargingPowerAction;

typedef struct {
    bool pressed;  // the press was seen here
    int repeats;   // key repeats of this press
    bool starting; // held long enough: RedOnion starts on the release
} ChargingPower;

// value: the key event's value (0 released, 1 pressed, 2 repeat)
static inline ChargingPowerAction chargingState_powerKey(ChargingPower *p, int value)
{
    if (value == 1) {
        p->pressed = true;
        p->repeats = 0;
        return CHARGING_POWER_NONE;
    }
    if (value == 2) {
        if (p->repeats >= CHARGING_POWER_HOLD_REPEATS)
            p->starting = true;
        else
            p->repeats++;
        return CHARGING_POWER_NONE;
    }
    if (value == 0) {
        if (p->starting)
            return CHARGING_POWER_START;
        if (p->pressed) {
            p->pressed = false;
            return CHARGING_POWER_TOGGLE_SCREEN;
        }
    }
    return CHARGING_POWER_NONE;
}

#endif // CHARGING_STATE_POWER_KEY_H__
