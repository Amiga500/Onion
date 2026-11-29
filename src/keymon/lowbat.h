#ifndef KEYMON_LOWBAT_H__
#define KEYMON_LOWBAT_H__

#include <stdbool.h>

// keymon's low battery exit (checked every 15 s), by ksielick
// (fix/keymon-lowbat-confirm, ported by hand): a low level is confirmed
// before keymon acts. One reading was enough before, and a wrong one
// closed the game.
//
//  - the level must be low on LOWBAT_CONFIRM checks in a row;
//  - on the Mini+ and Flip the battery voltage, from the power chip's own
//    ADC, must also be under LOWBAT_MAX_MV: an empty cell sits near
//    3.4-3.5 V, and a wrong low percentage was seen at 4.0 V;
//  - a level that is fine again, or the charger, resets the count, and
//    keymon then removes a .lowBat left behind (lowBattery_flagStale in
//    low_battery.h).

#define LOWBAT_CONFIRM 3
#define LOWBAT_MAX_MV 3650

typedef enum {
    LOWBAT_OFF,      // switched off, level fine or charging
    LOWBAT_UNKNOWN,  // no level published: the count is kept, nothing is done
    LOWBAT_REJECTED, // low percentage, but the voltage is not that of an empty cell
    LOWBAT_PENDING,  // low, not confirmed yet
    LOWBAT_CONFIRMED // act on it
} LowBatResult;

typedef struct {
    int count; // low readings in a row
} LowBatState;

// enabled: battery/exitAt is not 0. known: batmon published a level.
// low: lowBattery_levelReached(). mv: battery voltage in mV, -1 without a
// power chip or when it cannot be read (the percentage alone decides then).
static inline LowBatResult lowbat_check(LowBatState *s, bool enabled, bool known,
                                        bool low, int mv, bool charging)
{
    if (!enabled || charging) {
        s->count = 0;
        return LOWBAT_OFF;
    }
    if (!known)
        return LOWBAT_UNKNOWN;
    if (!low) {
        s->count = 0;
        return LOWBAT_OFF;
    }
    if (mv >= LOWBAT_MAX_MV) {
        s->count = 0;
        return LOWBAT_REJECTED;
    }
    if (s->count < LOWBAT_CONFIRM)
        s->count++;
    return s->count >= LOWBAT_CONFIRM ? LOWBAT_CONFIRMED : LOWBAT_PENDING;
}

// Battery voltage in mV from the two ADC registers of the power chip
// (78H: upper 8 bits, 79H: lower 4 bits, 1.1 mV a step); -1 when a read
// failed (axp_read() answers -1) or the ADC says 0.
static inline int lowbat_millivolts(int reg78, int reg79)
{
    if (reg78 < 0 || reg79 < 0)
        return -1;
    const int raw = (reg78 << 4) | (reg79 & 0x0F);
    return raw > 0 ? raw * 11 / 10 : -1;
}

#endif // KEYMON_LOWBAT_H__
