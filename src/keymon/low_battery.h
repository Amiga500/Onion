#ifndef KEYMON_LOW_BATTERY_H__
#define KEYMON_LOW_BATTERY_H__

#include <stdbool.h>

#include "system/state_decide.h"

#include "./lowbat.h"

// Tweaks > System > "Low battery: save and quit" (battery/exitAt, a
// percentage; 0 is Off). keymon checks it every 15 s.

// The level is battery_chargingLevel(): -1 when /tmp/percBat is missing or
// unreadable. battery_getPercentage() shows 0 there, which read as "at the
// level" and closed the game with no reading at all.
static inline bool lowBattery_levelReached(int level, int exit_at)
{
    return exit_at > 0 && level >= 0 && level <= exit_at;
}

// What is in front, for lowbat_action(): a game is saved and closed
// (RetroArch with its auto save state, DraStic), the menus switch off at
// once, an app gets .lowBat. That flag once shut the console down after
// the next game even when charged since; runtime.sh checks the level
// again now (low_battery_shutdown_due), and keymon removes it once the
// level is fine (lowBattery_flagStale).
static inline LowBatWhere lowBattery_where(SystemState state)
{
    if (state == MODE_GAME || state == MODE_DRASTIC)
        return LOWBAT_IN_GAME;
    if (state == MODE_MAIN_UI || state == MODE_SWITCHER || state == MODE_ADVMENU)
        return LOWBAT_IN_MENU;
    return LOWBAT_IN_OTHER;
}

// keymon removes a /tmp/.lowBat left behind (the level fine again, the
// charger in, the option off): it shut the device down after a later
// game. Only above the level + 2 %, the margin runtime.sh's
// low_battery_shutdown_due allows: the reading rises a little once the
// closed game's load is gone, and the flag must still be there when
// runtime.sh looks at it.
static inline bool lowBattery_flagStale(int level, int exit_at, bool charging)
{
    if (charging || exit_at <= 0)
        return true;
    return level >= 0 && level > exit_at + 2;
}

#endif // KEYMON_LOW_BATTERY_H__
