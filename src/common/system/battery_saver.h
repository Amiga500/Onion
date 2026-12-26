#ifndef SYSTEM_BATTERY_SAVER_H__
#define SYSTEM_BATTERY_SAVER_H__

// Tweaks > System > Battery and power > Battery saver.
//
// Turned on, it halves the brightness (4 at most, 1 at least; it never
// raises it) and, on the models that have Wi-Fi, turns Wi-Fi off. Turned
// off, it gives both back as they were, but only what is still as it left
// it: a brightness or a Wi-Fi state set by hand in the meantime stays.
//
// It is turned on in Tweaks, or by keymon at a battery level chosen there
// (keymon/battery_saver_auto.h says when).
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

#define BATTERY_SAVER_BRIGHTNESS_MAX 4
#define BATTERY_SAVER_BRIGHTNESS_MIN 1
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
// Turned on by keymon, not by hand; and the level it did it at, until the
// battery is charged (once per discharge)
#define BATTERY_SAVER_BY_ITSELF "batterySaver/auto"
#define BATTERY_SAVER_SPENT_AT "batterySaver/spentAt"

// What batterySaver/wifi holds
#define BATTERY_SAVER_WIFI_LEFT 0
#define BATTERY_SAVER_WIFI_TURNED_OFF 1 // to give back
#define BATTERY_SAVER_WIFI_WAITING 2    // on by itself: still to turn off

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

// The brightness it puts instead of this one: half, between 1 and 4. The
// same one when it is that low already.
int batterySaver_lowered(int brightness)
{
    int half = brightness / 2;
    if (half > BATTERY_SAVER_BRIGHTNESS_MAX)
        half = BATTERY_SAVER_BRIGHTNESS_MAX;
    if (half < BATTERY_SAVER_BRIGHTNESS_MIN)
        half = BATTERY_SAVER_BRIGHTNESS_MIN;
    return half < brightness ? half : brightness;
}

// Changes *now to what the battery saver wants, and returns what it changed
BatterySaverKept batterySaver_lower(BatterySaverNow *now, bool has_wifi)
{
    BatterySaverKept kept = {BATTERY_SAVER_NOT_KEPT, false};
    int lowered = batterySaver_lowered(now->brightness);
    if (lowered != now->brightness) {
        kept.brightness = now->brightness;
        now->brightness = lowered;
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
    bool lowered = kept.brightness > BATTERY_SAVER_BRIGHTNESS_MIN && kept.brightness <= MAX_BRIGHTNESS;
    if (lowered && now->brightness == batterySaver_lowered(kept.brightness))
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

// A number kept for this device, or `missing`
static int _batterySaver_number(const char *name, int missing)
{
    char key[64];
    int value = missing;
    config_get(_batterySaver_key(key, sizeof(key), name), CONFIG_INT, &value);
    return value;
}

static void _batterySaver_setNumber(const char *name, int value)
{
    char key[64];
    config_setNumber(_batterySaver_key(key, sizeof(key), name), value);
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

// On, and turned on by keymon
bool batterySaver_isOnByItself(void)
{
    return batterySaver_isOn() && _batterySaver_number(BATTERY_SAVER_BY_ITSELF, 0) == 1;
}

// The level it was turned on at by keymon in this discharge, or
// BATTERY_SAVER_NOT_KEPT
int batterySaver_spentAt(void)
{
    return _batterySaver_number(BATTERY_SAVER_SPENT_AT, BATTERY_SAVER_NOT_KEPT);
}

void batterySaver_setSpentAt(int level)
{
    if (level < 0)
        _batterySaver_forget(BATTERY_SAVER_SPENT_AT);
    else
        _batterySaver_setNumber(BATTERY_SAVER_SPENT_AT, level);
}

// The level keymon turns it on at (0: never). Always above the one the game
// is saved and closed at, or there would be nothing left to save.
#define BATTERY_SAVER_LEVEL_STEP 5
int batterySaver_level(int saver_at, int exit_at)
{
    if (saver_at <= 0)
        return 0;
    if (saver_at > exit_at)
        return saver_at;
    return (exit_at / BATTERY_SAVER_LEVEL_STEP + 1) * BATTERY_SAVER_LEVEL_STEP;
}

// Turns the battery saver on or off: settings.brightness and settings.wifi_on
// changed and saved at once. It does not touch the screen or the network.
// by_itself (keymon): Wi-Fi may be in use, so it is left for
// batterySaver_turnWifiOff(), called when it can go.
static BatterySaverChange _batterySaver_set(bool on, bool has_wifi, bool by_itself)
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
        int kept_wifi = kept.wifi ? BATTERY_SAVER_WIFI_TURNED_OFF : BATTERY_SAVER_WIFI_LEFT;
        if (kept.wifi && by_itself) {
            now.wifi_on = before.wifi_on;
            kept_wifi = BATTERY_SAVER_WIFI_WAITING;
        }
        _batterySaver_setNumber(BATTERY_SAVER_KEPT_BRIGHTNESS, kept.brightness);
        _batterySaver_setNumber(BATTERY_SAVER_KEPT_WIFI, kept_wifi);
        _batterySaver_setNumber(BATTERY_SAVER_BY_ITSELF, by_itself ? 1 : 0);
    }
    else {
        BatterySaverKept kept = {BATTERY_SAVER_NOT_KEPT, false};
        kept.brightness = _batterySaver_number(BATTERY_SAVER_KEPT_BRIGHTNESS, BATTERY_SAVER_NOT_KEPT);
        // On a model without Wi-Fi, Wi-Fi stays
        kept.wifi = has_wifi && _batterySaver_number(BATTERY_SAVER_KEPT_WIFI, BATTERY_SAVER_WIFI_LEFT) == BATTERY_SAVER_WIFI_TURNED_OFF;
        batterySaver_restore(&now, kept);
        // Turned on by 4.6.2-tester1, which put 4 whatever the brightness
        // was, and did not write who turned it on
        if (_batterySaver_number(BATTERY_SAVER_BY_ITSELF, BATTERY_SAVER_NOT_KEPT) == BATTERY_SAVER_NOT_KEPT &&
            before.brightness == BATTERY_SAVER_BRIGHTNESS_MAX && kept.brightness > before.brightness &&
            kept.brightness <= MAX_BRIGHTNESS)
            now.brightness = kept.brightness;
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
            _batterySaver_forget(BATTERY_SAVER_BY_ITSELF);
            file_sync_dir(CONFIG_PATH);
        }
    }

    changed.brightness = now.brightness != before.brightness;
    changed.wifi = now.wifi_on != before.wifi_on;
    return changed;
}

BatterySaverChange batterySaver_set(bool on, bool has_wifi)
{
    return _batterySaver_set(on, has_wifi, false);
}

BatterySaverChange batterySaver_turnOnByItself(bool has_wifi)
{
    return _batterySaver_set(true, has_wifi, true);
}

// Turned on by itself, with Wi-Fi still to turn off
bool batterySaver_wifiWaiting(void)
{
    return batterySaver_isOnByItself() &&
           _batterySaver_number(BATTERY_SAVER_KEPT_WIFI, BATTERY_SAVER_WIFI_LEFT) == BATTERY_SAVER_WIFI_WAITING;
}

// Turns that Wi-Fi off in the settings. False when there was nothing to turn
// off (turned off by hand meanwhile) or it could not be saved.
bool batterySaver_turnWifiOff(void)
{
    if (!batterySaver_wifiWaiting())
        return false;
    settings_save();
    settings_load();
    if (!settings.wifi_on) {
        // Really off, and not a system.json that could not be read
        if (_batterySaver_savedState(settings.brightness, 0))
            _batterySaver_setNumber(BATTERY_SAVER_KEPT_WIFI, BATTERY_SAVER_WIFI_LEFT);
        return false;
    }
    // To give back, written first: lost power in between leaves Wi-Fi on,
    // which is what turning the saver off gives anyway
    _batterySaver_setNumber(BATTERY_SAVER_KEPT_WIFI, BATTERY_SAVER_WIFI_TURNED_OFF);
    settings.wifi_on = 0;
    settings_save();
    if (!_batterySaver_savedState(settings.brightness, 0)) {
        _batterySaver_setNumber(BATTERY_SAVER_KEPT_WIFI, BATTERY_SAVER_WIFI_WAITING);
        settings_load();
        return false;
    }
    _batterySaver_saveDeviceCopy();
    return true;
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
    _batterySaver_forget(BATTERY_SAVER_BY_ITSELF);
    _batterySaver_forget(BATTERY_SAVER_SPENT_AT);
}

#endif // SYSTEM_BATTERY_SAVER_H__
