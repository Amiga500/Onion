#ifndef KEYMON_LOW_BATTERY_H__
#define KEYMON_LOW_BATTERY_H__

#include <stdbool.h>

#include "system/state_decide.h"

// Tweaks > System > "Low battery: save and quit" (battery/exitAt, a
// percentage; 0 is Off). keymon checks it every 15 s.

// The level is battery_chargingLevel(): -1 when /tmp/percBat is missing or
// unreadable. battery_getPercentage() shows 0 there, which read as "at the
// level" and closed the game with no reading at all.
static inline bool lowBattery_levelReached(int level, int exit_at)
{
    return exit_at > 0 && level >= 0 && level <= exit_at;
}

// Only a game is saved and closed: RetroArch (auto save state) or DraStic.
// In MainUI or an app nothing is closed, and /tmp/.lowBat used to be set
// anyway, so the next game exited normally shut the console down.
static inline bool lowBattery_inGame(SystemState state)
{
    return state == MODE_GAME || state == MODE_DRASTIC;
}

// RetroArch only with its auto save state on (the game would be lost);
// DraStic saves by itself and has no such setting: it stayed open until the
// console went off.
static inline bool lowBattery_closesGame(SystemState state, bool autosave)
{
    return state == MODE_DRASTIC || (state == MODE_GAME && autosave);
}

// In standby, the same games, and the GameSwitcher, which can have one paused
// behind it: it closes as when the sleep timer runs out.
static inline bool lowBattery_endsStandby(SystemState state, bool autosave)
{
    return state == MODE_SWITCHER || lowBattery_closesGame(state, autosave);
}

#endif // KEYMON_LOW_BATTERY_H__
