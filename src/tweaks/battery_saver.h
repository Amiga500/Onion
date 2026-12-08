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
#include <stdio.h>

#include "system/settings.h"
#include "utils/config.h"

#define BATTERY_SAVER_BRIGHTNESS 4
#define BATTERY_SAVER_NOT_KEPT -1

// In .tmp_update/config: on or off, and what to give back
#define BATTERY_SAVER_FLAG ".batterySaver"
#define BATTERY_SAVER_KEPT_BRIGHTNESS "batterySaver/brightness"
#define BATTERY_SAVER_KEPT_WIFI "batterySaver/wifi"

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
    // Turned on by hand meanwhile, it is on already
    if (kept.wifi)
        now->wifi_on = 1;
}

// What changed in system.json, for the caller to apply (screen, network)
typedef struct {
    bool brightness;
    bool wifi;
} BatterySaverChange;

bool batterySaver_isOn(void)
{
    return config_flag_get(BATTERY_SAVER_FLAG);
}

// Turns the battery saver on or off: settings.brightness and settings.wifi_on
// changed and saved at once. It does not touch the screen or the network.
BatterySaverChange batterySaver_set(bool on, bool has_wifi)
{
    BatterySaverChange changed = {false, false};
    if (on == batterySaver_isOn())
        return changed;

    // Tweaks loaded the settings when it opened: take from system.json, under
    // its lock, what the brightness keys (keymon) or MainUI saved since.
    _settings_save_mainui_force();

    BatterySaverNow before = {settings.brightness, settings.wifi_on};
    BatterySaverNow now = before;
    if (on) {
        BatterySaverKept kept = batterySaver_lower(&now, has_wifi);
        config_setNumber(BATTERY_SAVER_KEPT_BRIGHTNESS, kept.brightness);
        config_setNumber(BATTERY_SAVER_KEPT_WIFI, kept.wifi ? 1 : 0);
    }
    else {
        BatterySaverKept kept = {BATTERY_SAVER_NOT_KEPT, false};
        int kept_wifi = 0;
        config_get(BATTERY_SAVER_KEPT_BRIGHTNESS, CONFIG_INT, &kept.brightness);
        config_get(BATTERY_SAVER_KEPT_WIFI, CONFIG_INT, &kept_wifi);
        kept.wifi = kept_wifi == 1;
        batterySaver_restore(&now, kept);
        remove(CONFIG_PATH BATTERY_SAVER_KEPT_BRIGHTNESS);
        remove(CONFIG_PATH BATTERY_SAVER_KEPT_WIFI);
    }
    config_flag_set(BATTERY_SAVER_FLAG, on);

    // Saved now, not when Tweaks is closed: the save locks and merges, and
    // tells keymon, whose brightness keys then go on from the new value.
    // Tweaks is left with no change of its own to save: a brightness set
    // with the keys afterwards is not written over when Tweaks is closed.
    settings.brightness = now.brightness;
    settings.wifi_on = now.wifi_on;
    settings_save();

    changed.brightness = now.brightness != before.brightness;
    changed.wifi = now.wifi_on != before.wifi_on;
    return changed;
}

#endif // TWEAKS_BATTERY_SAVER_H__
