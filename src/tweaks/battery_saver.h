#ifndef TWEAKS_BATTERY_SAVER_H__
#define TWEAKS_BATTERY_SAVER_H__

// Tweaks > System > Battery saver.
//
// Turned on, it lowers the brightness to 4 (it never raises it) and, on the
// models that have Wi-Fi, turns Wi-Fi off. Turned off, it gives both back as
// they were, but only what is still as it left it: a brightness or a Wi-Fi
// state set by hand in the meantime stays.
//
// SDL-free, so test_tweaks_battery_saver runs it on a folder of its own.

#include <stdbool.h>

#include "system/settings.h"

#define BATTERY_SAVER_BRIGHTNESS 4
#define BATTERY_SAVER_NOT_KEPT -1

// Brightness and Wi-Fi as system.json holds them
typedef struct {
    int brightness;
    int wifi_on;
} BatterySaverNow;

// What it changed when it was turned on, to give back later
typedef struct {
    int brightness; // the one it lowered, or BATTERY_SAVER_NOT_KEPT
    bool wifi;      // it turned Wi-Fi off
} BatterySaverKept;

// Changes *now to what the battery saver wants, and returns what it changed
BatterySaverKept batterySaver_lower(BatterySaverNow *now, bool has_wifi)
{
    BatterySaverKept kept = {BATTERY_SAVER_NOT_KEPT, false};
    if (now->brightness > BATTERY_SAVER_BRIGHTNESS) {
        kept.brightness = now->brightness;
        now->brightness = BATTERY_SAVER_BRIGHTNESS;
    }
    if (has_wifi && now->wifi_on) {
        kept.wifi = true;
        now->wifi_on = 0;
    }
    return kept;
}

// Gives back to *now what was kept and is still as the battery saver left it
void batterySaver_restore(BatterySaverNow *now, BatterySaverKept kept)
{
    // A brightness it kept is one it lowered: any other number is a damaged file
    bool lowered = kept.brightness > BATTERY_SAVER_BRIGHTNESS && kept.brightness <= MAX_BRIGHTNESS;
    if (lowered && now->brightness == BATTERY_SAVER_BRIGHTNESS)
        now->brightness = kept.brightness;
    if (kept.wifi && !now->wifi_on)
        now->wifi_on = 1;
}

#endif // TWEAKS_BATTERY_SAVER_H__
