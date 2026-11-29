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

// What keymon does once the low level is confirmed, by what is in front
// (ksielick, f72d09db).
//
// runtime.sh switches the device off only after a game exits while .lowBat
// exists, and keymon closed only RetroArch and DraStic. Anywhere else
// nothing happened: a Mini+ confirmed 2 % in MainUI, stayed on, and ran
// for about an hour until the cell cut out, which left the SD card's file
// system dirty.
//
//  - MainUI, Game Switcher, advmenu: nothing to save, switch off now;
//  - RetroArch / DraStic with auto save: save and close the game, as
//    before (runtime.sh switches off after the exit);
//  - an app or a port: keymon cannot save it, so .lowBat waits for a game
//    exit (runtime.sh checks the level again then), but only for
//    LOWBAT_GRACE_CHECKS checks;
//  - still low after those, wherever (a game without auto save, a game
//    that did not close): switch off. RetroArch still writes the in-game
//    save on the way out; a cell that runs flat writes nothing.
#define LOWBAT_GRACE_CHECKS 40 // 10 min at keymon's 15 s a check

typedef enum {
    LOWBAT_IN_MENU,  // MainUI, Game Switcher, advmenu
    LOWBAT_IN_GAME,  // RetroArch or DraStic
    LOWBAT_IN_OTHER  // an app, a port, or not known
} LowBatWhere;

typedef enum {
    LOWBAT_ACT_NONE,       // a game without auto save: wait
    LOWBAT_ACT_CLOSE_GAME, // save and close the game, set .lowBat
    LOWBAT_ACT_FLAG,       // set .lowBat
    LOWBAT_ACT_POWER_OFF   // switch off now
} LowBatAction;

// confirmed: LOWBAT_CONFIRMED results in a row, the first one is 1.
static inline LowBatAction lowbat_action(int confirmed, LowBatWhere where, bool autosave)
{
    if (where == LOWBAT_IN_MENU || confirmed > LOWBAT_GRACE_CHECKS)
        return LOWBAT_ACT_POWER_OFF;
    if (where == LOWBAT_IN_GAME)
        return autosave ? LOWBAT_ACT_CLOSE_GAME : LOWBAT_ACT_NONE;
    return LOWBAT_ACT_FLAG;
}

#endif // KEYMON_LOWBAT_H__
