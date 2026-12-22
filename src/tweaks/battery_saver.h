#ifndef TWEAKS_BATTERY_SAVER_H__
#define TWEAKS_BATTERY_SAVER_H__

// Tweaks > System > Battery saver.
//
// Turned on, it lowers the brightness to 4 (it never raises it) and, on the
// models that have Wi-Fi, turns Wi-Fi off. Turned off, it gives both back as
// they were, but only what is still as it left it: a brightness or a Wi-Fi
// state set by hand in the meantime stays.
//
// With the Wi-Fi hotspot running, Wi-Fi is still written off: the network
// check leaves the radio to the hotspot (check_wifi in update_networking.sh
// returns early while hostapd runs), and Wi-Fi goes off once the hotspot is
// turned off, or at the next start, which never starts the hotspot.
//
// On or off, and what to give back, are kept per device, as the boot keeps
// system.json: the card moved to another device finds it off there, and as
// it was once back. The copy of system.json the boot puts back is updated at
// the switch too, or a power cut brought back the settings from before it.
//
// SDL-free, so test_tweaks_battery_saver runs it on a folder of its own.

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "system/settings.h"
#include "utils/config.h"
#include "utils/file.h"
#include "utils/msleep.h"

#define BATTERY_SAVER_BRIGHTNESS 4
#define BATTERY_SAVER_NOT_KEPT -1

// This device's serial (runtime.sh writes it at boot)
#ifndef BATTERY_SAVER_SERIAL_PATH /* tests point it at a file of their own */
#define BATTERY_SAVER_SERIAL_PATH "/tmp/deviceSN"
#endif

// In .tmp_update/config, each followed by "-<serial>": on or off, and what
// to give back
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

// keymon writes a brightness or volume key's change to system.json a moment
// later (SETTINGS_SAVE_DELAY_MS, 500 ms after the last key of a burst), and
// that save writes its own brightness, never taken from the file. Before
// deciding, wait for it: until system.json holds the brightness and volume
// keymon shows (its shared memory), a second at most. False when it gave up.
#define BATTERY_SAVER_KEYMON_WAIT_MS 1000
#define BATTERY_SAVER_KEYMON_POLL_MS 50

static bool _batterySaver_savedAre(int brightness, int volume)
{
    cJSON *json = json_load(MAIN_UI_SETTINGS);
    if (json == NULL)
        return false;
    int saved_brightness = -1;
    int saved_volume = -1;
    json_getInt(json, "brightness", &saved_brightness);
    json_getInt(json, "vol", &saved_volume);
    cJSON_Delete(json);
    return saved_brightness == brightness && saved_volume == volume;
}

static bool _batterySaver_serial(char *serial, size_t size)
{
    return file_read_line(BATTERY_SAVER_SERIAL_PATH, serial, size) && serial[0] != '\0';
}

// A name above for this device (the name alone when there is no serial)
static const char *_batterySaver_key(char *key, size_t size, const char *name)
{
    char serial[32];
    if (_batterySaver_serial(serial, sizeof(serial)))
        snprintf(key, size, "%s-%s", name, serial);
    else
        snprintf(key, size, "%s", name);
    return key;
}

static void _batterySaver_forget(const char *name)
{
    char key[64];
    char path[STR_MAX];
    snprintf(path, sizeof(path), "%s%s", CONFIG_PATH, _batterySaver_key(key, sizeof(key), name));
    remove(path);
}

// system.json is copied over this device's copy, which the boot puts back
// (load_settings in runtime.sh) and only a game launch or a clean shutdown
// updates. True when the boot finds the same settings: also without a copy,
// as it then leaves system.json alone.
static bool _batterySaver_saveDeviceCopy(void)
{
    char serial[32];
    char path[STR_MAX];
    if (!_batterySaver_serial(serial, sizeof(serial)))
        return true;
    snprintf(path, sizeof(path), "%ssystem/%s.json", CONFIG_PATH, serial);
    if (!is_file(path))
        return true;
    char *json = file_read(MAIN_UI_SETTINGS);
    bool saved = json != NULL && file_atomic_write(path, json, strlen(json));
    free(json);
    return saved;
}

// system.json holds this brightness and Wi-Fi (false when it cannot be read)
static bool _batterySaver_savedState(int brightness, int wifi_on)
{
    cJSON *json = json_load(MAIN_UI_SETTINGS);
    if (json == NULL)
        return false;
    int saved_brightness = -1;
    int saved_wifi = 0; // no "wifi": off, as the settings read it
    json_getInt(json, "brightness", &saved_brightness);
    json_getInt(json, "wifi", &saved_wifi);
    cJSON_Delete(json);
    return saved_brightness == brightness && saved_wifi == wifi_on;
}

bool batterySaver_waitForKeymon(int brightness, int volume)
{
    // Numbers keymon cannot have: its shared memory is not readable
    if (brightness < 0 || brightness > MAX_BRIGHTNESS || volume < 0 || volume > MAX_VOLUME)
        return true;
    for (int waited = 0; !_batterySaver_savedAre(brightness, volume); waited += BATTERY_SAVER_KEYMON_POLL_MS) {
        if (waited >= BATTERY_SAVER_KEYMON_WAIT_MS)
            return false;
        msleep(BATTERY_SAVER_KEYMON_POLL_MS);
    }
    return true;
}

// What changed in system.json, for the caller to apply (screen, network)
typedef struct {
    bool brightness;
    bool wifi;
} BatterySaverChange;

bool batterySaver_isOn(void)
{
    char key[64];
    return config_flag_get(_batterySaver_key(key, sizeof(key), BATTERY_SAVER_FLAG));
}

// Turns the battery saver on or off: settings.brightness and settings.wifi_on
// changed and saved at once. It does not touch the screen or the network.
BatterySaverChange batterySaver_set(bool on, bool has_wifi)
{
    BatterySaverChange changed = {false, false};
    if (on == batterySaver_isOn())
        return changed;

    // Tweaks loaded the settings when it opened. Save what it changed itself,
    // then load again what the keys (keymon) or MainUI saved since: the
    // brightness, but also a mute, which a save does not take from the file.
    settings_save();
    settings_load();

    char key[64];
    BatterySaverNow before = {settings.brightness, settings.wifi_on};
    BatterySaverNow now = before;
    if (on) {
        BatterySaverKept kept = batterySaver_lower(&now, has_wifi);
        config_setNumber(_batterySaver_key(key, sizeof(key), BATTERY_SAVER_KEPT_BRIGHTNESS), kept.brightness);
        config_setNumber(_batterySaver_key(key, sizeof(key), BATTERY_SAVER_KEPT_WIFI), kept.wifi ? 1 : 0);
    }
    else {
        BatterySaverKept kept = {BATTERY_SAVER_NOT_KEPT, false};
        int kept_wifi = 0;
        config_get(_batterySaver_key(key, sizeof(key), BATTERY_SAVER_KEPT_BRIGHTNESS), CONFIG_INT, &kept.brightness);
        config_get(_batterySaver_key(key, sizeof(key), BATTERY_SAVER_KEPT_WIFI), CONFIG_INT, &kept_wifi);
        // On a model without Wi-Fi, Wi-Fi stays
        kept.wifi = has_wifi && kept_wifi == 1;
        batterySaver_restore(&now, kept);
    }
    // Turned on, what to give back is written before system.json: lost
    // power in between leaves it on with nothing lowered yet. On the card for
    // good before that: the flag is an empty file, which nothing else flushes.
    if (on) {
        config_flag_set(_batterySaver_key(key, sizeof(key), BATTERY_SAVER_FLAG), true);
        file_sync_dir(CONFIG_PATH);
    }

    // Saved now, not when Tweaks is closed: the save locks and merges, and
    // tells keymon, whose brightness keys then go on from the new value.
    // Tweaks is left with no change of its own to save: a brightness set
    // with the keys afterwards is not written over when Tweaks is closed.
    settings.brightness = now.brightness;
    settings.wifi_on = now.wifi_on;
    settings_save();

    // Only what system.json really holds goes to this device's copy
    bool saved = _batterySaver_savedState(now.brightness, now.wifi_on);
    bool copied = saved && _batterySaver_saveDeviceCopy();

    // Turned off, what to give back goes only once both hold it
    if (!on) {
        if (!saved)
            return changed;
        if (copied) {
            config_flag_set(_batterySaver_key(key, sizeof(key), BATTERY_SAVER_FLAG), false);
            _batterySaver_forget(BATTERY_SAVER_KEPT_BRIGHTNESS);
            _batterySaver_forget(BATTERY_SAVER_KEPT_WIFI);
            file_sync_dir(CONFIG_PATH);
        }
    }

    changed.brightness = now.brightness != before.brightness;
    changed.wifi = now.wifi_on != before.wifi_on;
    return changed;
}

// "Reset system tweaks" empties the config folder, where the saver keeps
// what to give back: turned off first, so the brightness and Wi-Fi come
// back instead of staying low and off with the row saying Off.
BatterySaverChange batterySaver_beforeTweaksReset(bool has_wifi)
{
    return batterySaver_set(false, has_wifi);
}

// "Reset MainUI settings" writes the default system.json: what the saver
// kept is not to be given back over it (Wi-Fi turned on again later). For
// this device only: another one's settings are not reset.
void batterySaver_forget(void)
{
    _batterySaver_forget(BATTERY_SAVER_FLAG);
    _batterySaver_forget(BATTERY_SAVER_KEPT_BRIGHTNESS);
    _batterySaver_forget(BATTERY_SAVER_KEPT_WIFI);
}

#endif // TWEAKS_BATTERY_SAVER_H__
