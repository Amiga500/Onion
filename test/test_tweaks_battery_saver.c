/**
 * @file test_tweaks_battery_saver.c
 * @brief Tweaks > System > Battery saver: what it changes, keeps and gives back
 *        (src/tweaks/battery_saver.h).
 *
 * Turned on, it lowers the brightness to 4 and turns Wi-Fi off. Turned off,
 * it gives back what it changed, but only what is still as it left it: a
 * brightness or a Wi-Fi state set by hand meanwhile stays.
 *
 * The first tests are the decision alone. The others turn it on and off with
 * the real settings code on a folder of their own, where "another program"
 * (keymon after the brightness keys, MainUI) is the test writing system.json.
 *
 * Build and run: make -f Makefile.unit test_tweaks_battery_saver
 */

#define TEST_DIR "/tmp/onion_test_tweaks_battery_saver"
#define MAIN_UI_SETTINGS TEST_DIR "/system.json"
#define CONFIG_PATH TEST_DIR "/config/"
#define SETTINGS_DEVICE_MODEL_PATH TEST_DIR "/deviceModel"
#define BATTERY_SAVER_SERIAL_PATH TEST_DIR "/deviceSN"

#include "onion_test.h"
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#include "../src/tweaks/battery_saver.h"

#define THEME "/mnt/SDCARD/Themes/Silky RedOnion/"
#define SERIAL "0a1b2c3d4e5f"
#define OTHER_SERIAL "f5e4d3c2b1a0"
#define KEPT_BRIGHTNESS CONFIG_PATH "batterySaver/brightness-" SERIAL
#define KEPT_WIFI CONFIG_PATH "batterySaver/wifi-" SERIAL
#define DEVICE_COPY CONFIG_PATH "system/" SERIAL ".json"
#define OTHER_COPY CONFIG_PATH "system/" OTHER_SERIAL ".json"

/* ---- the decision ---- */

TEST(lower_from_brightness_7_with_wifi)
{
    BatterySaverNow now = {7, 1};
    BatterySaverKept kept = batterySaver_lower(&now, true);
    ASSERT_EQ(now.brightness, 4);
    ASSERT_EQ(now.wifi_on, 0);
    ASSERT_EQ(kept.brightness, 7);
    ASSERT_TRUE(kept.wifi);
}

TEST(lower_never_raises_the_brightness)
{
    BatterySaverNow dim = {3, 1};
    BatterySaverKept kept = batterySaver_lower(&dim, true);
    ASSERT_EQ(dim.brightness, 3);
    ASSERT_EQ(kept.brightness, BATTERY_SAVER_NOT_KEPT);

    BatterySaverNow same = {BATTERY_SAVER_BRIGHTNESS, 1};
    kept = batterySaver_lower(&same, true);
    ASSERT_EQ(same.brightness, 4);
    ASSERT_EQ(kept.brightness, BATTERY_SAVER_NOT_KEPT);
}

TEST(lower_leaves_wifi_alone_when_already_off)
{
    BatterySaverNow now = {7, 0};
    BatterySaverKept kept = batterySaver_lower(&now, true);
    ASSERT_EQ(now.wifi_on, 0);
    ASSERT_FALSE(kept.wifi);
}

/* A Mini has no Wi-Fi: whatever its system.json says stays. */
TEST(lower_leaves_wifi_alone_without_wifi)
{
    BatterySaverNow now = {7, 1};
    BatterySaverKept kept = batterySaver_lower(&now, false);
    ASSERT_EQ(now.brightness, 4);
    ASSERT_EQ(now.wifi_on, 1);
    ASSERT_FALSE(kept.wifi);
}

TEST(restore_gives_both_back)
{
    BatterySaverNow now = {4, 0};
    batterySaver_restore(&now, (BatterySaverKept){7, true});
    ASSERT_EQ(now.brightness, 7);
    ASSERT_EQ(now.wifi_on, 1);
}

TEST(restore_keeps_a_brightness_set_by_hand)
{
    BatterySaverNow raised = {6, 0};
    batterySaver_restore(&raised, (BatterySaverKept){7, true});
    ASSERT_EQ(raised.brightness, 6);
    ASSERT_EQ(raised.wifi_on, 1);

    BatterySaverNow lowered = {2, 0};
    batterySaver_restore(&lowered, (BatterySaverKept){7, true});
    ASSERT_EQ(lowered.brightness, 2);
    ASSERT_EQ(lowered.wifi_on, 1);
}

TEST(restore_keeps_wifi_turned_on_by_hand)
{
    BatterySaverNow now = {4, 1};
    batterySaver_restore(&now, (BatterySaverKept){7, true});
    ASSERT_EQ(now.brightness, 7);
    ASSERT_EQ(now.wifi_on, 1);
}

TEST(restore_touches_nothing_it_did_not_change)
{
    BatterySaverNow now = {3, 0};
    batterySaver_restore(&now, (BatterySaverKept){BATTERY_SAVER_NOT_KEPT, false});
    ASSERT_EQ(now.brightness, 3);
    ASSERT_EQ(now.wifi_on, 0);
}

/* A brightness it kept is one it lowered: above 4, and 10 at most. */
TEST(restore_ignores_a_damaged_kept_brightness)
{
    const int damaged[] = {99, -5, 4, 0, 11};
    for (int i = 0; i < 5; i++) {
        BatterySaverNow now = {4, 0};
        batterySaver_restore(&now, (BatterySaverKept){damaged[i], false});
        ASSERT_EQ(now.brightness, 4);
        ASSERT_EQ(now.wifi_on, 0);
    }
}

/* ---- turned on and off through the settings code ---- */

/* system.json as another program (keymon, MainUI) saves it: written aside,
 * then put in place at once, as file_atomic_write does. */
static void write_system_json_with(const char *language, int brightness, int wifi, int mute,
                                   int volume)
{
    FILE *fp = fopen(MAIN_UI_SETTINGS ".tmp", "w");
    fprintf(fp,
            "{\n\t\"vol\":\t%d,\n\t\"keymap\":\t\"L2,L,R2,R,X,A,B,Y\",\n\t\"mute\":\t%d,\n"
            "\t\"bgmvol\":\t8,\n\t\"brightness\":\t%d,\n\t\"language\":\t\"%s\",\n"
            "\t\"hibernate\":\t5,\n\t\"lumination\":\t7,\n\t\"hue\":\t10,\n"
            "\t\"saturation\":\t10,\n\t\"contrast\":\t10,\n\t\"theme\":\t\"" THEME "\",\n"
            "\t\"fontsize\":\t24,\n\t\"audiofix\":\t1,\n\t\"wifi\":\t%d\n}",
            volume, mute, brightness, language, wifi);
    fclose(fp);
    rename(MAIN_UI_SETTINGS ".tmp", MAIN_UI_SETTINGS);
}

static void write_system_json(const char *language, int brightness, int wifi)
{
    write_system_json_with(language, brightness, wifi, 0, 20);
}

static void write_text(const char *path, const char *text)
{
    FILE *fp = fopen(path, "w");
    fputs(text, fp);
    fclose(fp);
}

static int saved_int(const char *key)
{
    cJSON *root = json_load(MAIN_UI_SETTINGS);
    int value = root == NULL ? -100 : (int)cJSON_GetNumberValue(cJSON_GetObjectItem(root, key));
    cJSON_Delete(root);
    return value;
}

static void saved_string(const char *key, char *dest, size_t size)
{
    cJSON *root = json_load(MAIN_UI_SETTINGS);
    const char *value = root == NULL ? NULL : cJSON_GetStringValue(cJSON_GetObjectItem(root, key));
    snprintf(dest, size, "%s", value == NULL ? "" : value);
    cJSON_Delete(root);
}

/* Tweaks starts on a card with this brightness and Wi-Fi, a Mini Plus. */
static void tweaks_starts(int brightness, int wifi)
{
    file_remove_recursive(TEST_DIR);
    mkdir(TEST_DIR, 0700);
    mkdir(TEST_DIR "/config", 0700);
    mkdir(TEST_DIR "/config/system", 0700);
    write_text(SETTINGS_DEVICE_MODEL_PATH, "354");
    write_text(BATTERY_SAVER_SERIAL_PATH, SERIAL);
    write_system_json("en.lang", brightness, wifi);
    settings_load();
    remove("/tmp/settings_changed");
}

TEST(turning_on_writes_brightness_and_wifi)
{
    tweaks_starts(7, 1);
    ASSERT_FALSE(batterySaver_isOn());

    BatterySaverChange changed = batterySaver_set(true, true);

    ASSERT_TRUE(changed.brightness);
    ASSERT_TRUE(changed.wifi);
    ASSERT_EQ(saved_int("brightness"), 4);
    ASSERT_EQ(saved_int("wifi"), 0);
    ASSERT_EQ(settings.brightness, 4);
    ASSERT_EQ(settings.wifi_on, 0);
    ASSERT_TRUE(batterySaver_isOn());
    int kept_brightness = 0, kept_wifi = 0;
    ASSERT_TRUE(config_get("batterySaver/brightness-" SERIAL, CONFIG_INT, &kept_brightness));
    ASSERT_TRUE(config_get("batterySaver/wifi-" SERIAL, CONFIG_INT, &kept_wifi));
    ASSERT_EQ(kept_brightness, 7);
    ASSERT_EQ(kept_wifi, 1);
    /* keymon reloads when it sees this: its brightness keys go on from 4 */
    ASSERT_TRUE(exists("/tmp/settings_changed"));
}

/* MainUI saved another language since Tweaks loaded the settings. */
TEST(turning_on_keeps_what_another_program_saved)
{
    tweaks_starts(7, 1);
    write_system_json("ar.lang", 7, 1);

    batterySaver_set(true, true);

    char language[64];
    saved_string("language", language, sizeof(language));
    ASSERT_STREQ(language, "ar.lang");
    ASSERT_EQ(saved_int("brightness"), 4);
    ASSERT_EQ(saved_int("wifi"), 0);
}

/* The brightness keys took it to 3 with Tweaks open: 3 is not raised to 4,
 * and not "given back" as the 7 Tweaks had loaded. */
TEST(turning_on_uses_the_brightness_saved_meanwhile)
{
    tweaks_starts(7, 1);
    write_system_json("en.lang", 3, 1);

    BatterySaverChange changed = batterySaver_set(true, true);
    ASSERT_FALSE(changed.brightness);
    ASSERT_TRUE(changed.wifi);
    ASSERT_EQ(saved_int("brightness"), 3);

    changed = batterySaver_set(false, true);
    ASSERT_FALSE(changed.brightness);
    ASSERT_EQ(saved_int("brightness"), 3);
    ASSERT_EQ(saved_int("wifi"), 1);
}

TEST(turning_off_gives_both_back)
{
    tweaks_starts(7, 1);
    batterySaver_set(true, true);
    remove("/tmp/settings_changed");

    BatterySaverChange changed = batterySaver_set(false, true);

    ASSERT_TRUE(changed.brightness);
    ASSERT_TRUE(changed.wifi);
    ASSERT_EQ(saved_int("brightness"), 7);
    ASSERT_EQ(saved_int("wifi"), 1);
    ASSERT_FALSE(batterySaver_isOn());
    ASSERT_FALSE(exists(KEPT_BRIGHTNESS));
    ASSERT_FALSE(exists(KEPT_WIFI));
    ASSERT_TRUE(exists("/tmp/settings_changed"));
}

TEST(turning_off_keeps_a_brightness_set_by_hand)
{
    tweaks_starts(7, 1);
    batterySaver_set(true, true);
    write_system_json("en.lang", 6, 0);

    BatterySaverChange changed = batterySaver_set(false, true);

    ASSERT_FALSE(changed.brightness);
    ASSERT_EQ(saved_int("brightness"), 6);
    ASSERT_EQ(saved_int("wifi"), 1);
}

TEST(turning_off_keeps_wifi_turned_on_by_hand)
{
    tweaks_starts(7, 1);
    batterySaver_set(true, true);
    write_system_json("en.lang", 4, 1);

    BatterySaverChange changed = batterySaver_set(false, true);

    ASSERT_FALSE(changed.wifi);
    ASSERT_TRUE(changed.brightness);
    ASSERT_EQ(saved_int("brightness"), 7);
    ASSERT_EQ(saved_int("wifi"), 1);
}

/* Tweaks closed and opened again with the battery saver on: the settings
 * loaded again (the device's restart is checked on the device, not here). */
TEST(state_survives_loading_the_settings_again)
{
    tweaks_starts(7, 1);
    batterySaver_set(true, true);

    settings_load();
    ASSERT_TRUE(batterySaver_isOn());
    ASSERT_EQ(settings.brightness, 4);

    batterySaver_set(false, true);
    ASSERT_EQ(saved_int("brightness"), 7);
    ASSERT_EQ(saved_int("wifi"), 1);
}

/* Battery saver on, then the brightness keys (keymon saves 6), then Tweaks
 * is closed and saves a change of its own: the 6 stays. */
TEST(a_key_change_after_the_toggle_survives_the_exit_save)
{
    tweaks_starts(7, 1);
    batterySaver_set(true, true);
    write_system_json("en.lang", 6, 0);

    strcpy(settings.theme, "/mnt/SDCARD/Themes/Silky by DiMo/");
    settings_save();

    char theme[128];
    saved_string("theme", theme, sizeof(theme));
    ASSERT_STREQ(theme, "/mnt/SDCARD/Themes/Silky by DiMo/");
    ASSERT_EQ(saved_int("brightness"), 6);
}

/* A Tweaks option changed before the switch, not saved yet (Tweaks saves
 * on exit): the switch loads the settings again, and the change stays. */
TEST(a_tweaks_change_before_the_toggle_is_kept)
{
    tweaks_starts(7, 1);
    settings.vibration = 3;
    strcpy(settings.theme, "/mnt/SDCARD/Themes/Silky by DiMo/");

    batterySaver_set(true, true);

    ASSERT_EQ(settings.vibration, 3);
    int vibration = 0;
    ASSERT_TRUE(config_get("vibration", CONFIG_INT, &vibration));
    ASSERT_EQ(vibration, 3);
    char theme[128];
    saved_string("theme", theme, sizeof(theme));
    ASSERT_STREQ(theme, "/mnt/SDCARD/Themes/Silky by DiMo/");
}

TEST(turning_on_twice_keeps_the_first_values)
{
    tweaks_starts(7, 1);
    batterySaver_set(true, true);

    BatterySaverChange changed = batterySaver_set(true, true);
    ASSERT_FALSE(changed.brightness);
    ASSERT_FALSE(changed.wifi);

    batterySaver_set(false, true);
    ASSERT_EQ(saved_int("brightness"), 7);
    ASSERT_EQ(saved_int("wifi"), 1);
}

TEST(turning_off_with_a_damaged_kept_file)
{
    const char *const damaged[] = {"abc", "99", ""};
    for (int i = 0; i < 3; i++) {
        tweaks_starts(7, 1);
        batterySaver_set(true, true);
        write_text(KEPT_BRIGHTNESS, damaged[i]);

        BatterySaverChange changed = batterySaver_set(false, true);

        ASSERT_FALSE(changed.brightness);
        ASSERT_EQ(saved_int("brightness"), 4);
        ASSERT_EQ(saved_int("wifi"), 1);
        ASSERT_FALSE(batterySaver_isOn());
    }
}

TEST(missing_system_json_is_written)
{
    tweaks_starts(7, 1);
    unlink(MAIN_UI_SETTINGS);

    batterySaver_set(true, true);

    ASSERT_TRUE(exists(MAIN_UI_SETTINGS));
    ASSERT_EQ(saved_int("brightness"), 4);
    ASSERT_EQ(saved_int("wifi"), 0);
    ASSERT_TRUE(batterySaver_isOn());
}

/* Muted with the volume keys while Tweaks was open (keymon saved the flag
 * and system.json), then the battery saver turned on with nothing to lower:
 * the mute stays. */
TEST(turning_on_keeps_a_mute_set_with_the_keys)
{
    tweaks_starts(3, 0);
    write_text(CONFIG_PATH ".muteVolume", "");
    write_system_json_with("en.lang", 3, 0, 1, 20);

    batterySaver_set(true, true);

    ASSERT_EQ(saved_int("mute"), 1);
    ASSERT_TRUE(batterySaver_isOn());
}

/* A Mini: the "wifi" of its system.json is not the battery saver's. */
TEST(without_wifi_only_the_brightness)
{
    tweaks_starts(7, 1);

    BatterySaverChange changed = batterySaver_set(true, false);
    ASSERT_TRUE(changed.brightness);
    ASSERT_FALSE(changed.wifi);
    ASSERT_EQ(saved_int("brightness"), 4);
    ASSERT_EQ(saved_int("wifi"), 1);

    changed = batterySaver_set(false, false);
    ASSERT_FALSE(changed.wifi);
    ASSERT_EQ(saved_int("brightness"), 7);
    ASSERT_EQ(saved_int("wifi"), 1);
}

/* system.json cannot be written (here a folder in its place): turning off
 * gives nothing up, it stays on and keeps what to give back. */
TEST(turning_off_gives_nothing_up_when_system_json_is_not_written)
{
    tweaks_starts(7, 1);
    batterySaver_set(true, true);
    remove(MAIN_UI_SETTINGS);
    mkdir(MAIN_UI_SETTINGS, 0700);

    BatterySaverChange changed = batterySaver_set(false, true);

    ASSERT_FALSE(changed.brightness);
    ASSERT_FALSE(changed.wifi);
    ASSERT_TRUE(batterySaver_isOn());
    ASSERT_TRUE(exists(KEPT_BRIGHTNESS));
    ASSERT_TRUE(exists(KEPT_WIFI));
}

/* A system.json with no "wifi" (the stock one a first start copies) and a
 * brightness already low: neither turning on nor off changes it, so it is
 * never written. Turning off still turns it off. */
TEST(turning_off_with_no_wifi_in_system_json)
{
    tweaks_starts(3, 0);
    write_text(MAIN_UI_SETTINGS, "{\n\t\"vol\":\t20,\n\t\"brightness\":\t3\n}");
    settings_load();

    batterySaver_set(true, false);
    ASSERT_TRUE(batterySaver_isOn());
    batterySaver_set(false, false);

    ASSERT_FALSE(batterySaver_isOn());
    ASSERT_FALSE(exists(KEPT_BRIGHTNESS));
    ASSERT_FALSE(exists(KEPT_WIFI));
}

/* Reset system tweaks with the saver on: turned off before the config
 * folder is emptied, the brightness and Wi-Fi come back. */
TEST(reset_system_tweaks_gives_both_back)
{
    tweaks_starts(7, 1);
    batterySaver_set(true, true);

    BatterySaverChange changed = batterySaver_beforeTweaksReset(true);
    file_remove_recursive(TEST_DIR "/config"); /* what the reset empties */
    mkdir(TEST_DIR "/config", 0700);
    settings_load();

    ASSERT_TRUE(changed.brightness);
    ASSERT_TRUE(changed.wifi);
    ASSERT_EQ(saved_int("brightness"), 7);
    ASSERT_EQ(saved_int("wifi"), 1);
    ASSERT_FALSE(batterySaver_isOn());
}

/* Reset MainUI settings with the saver on: the default system.json stays as
 * written, and turning off later does not turn Wi-Fi on over it. */
TEST(reset_mainui_settings_forgets_what_was_kept)
{
    tweaks_starts(7, 1);
    batterySaver_set(true, true);
    write_text(CONFIG_PATH ".batterySaver-" OTHER_SERIAL, "");
    write_text(CONFIG_PATH "batterySaver/wifi-" OTHER_SERIAL, "1");

    write_system_json("en.lang", 7, 0); /* the default system.json */
    batterySaver_forget();
    settings_load();

    ASSERT_FALSE(batterySaver_isOn());
    ASSERT_FALSE(exists(KEPT_BRIGHTNESS));
    ASSERT_FALSE(exists(KEPT_WIFI));
    BatterySaverChange changed = batterySaver_set(false, true);
    ASSERT_FALSE(changed.wifi);
    ASSERT_EQ(saved_int("wifi"), 0);
    /* another device's own is not this reset's */
    ASSERT_TRUE(exists(CONFIG_PATH ".batterySaver-" OTHER_SERIAL));
    ASSERT_TRUE(exists(CONFIG_PATH "batterySaver/wifi-" OTHER_SERIAL));
}

/* A Wi-Fi kept on a model that has none (a damaged file): turning off does
 * not write Wi-Fi on. */
TEST(turning_off_on_a_model_without_wifi_leaves_wifi_alone)
{
    tweaks_starts(7, 1);
    batterySaver_set(true, true);

    BatterySaverChange changed = batterySaver_set(false, false);

    ASSERT_FALSE(changed.wifi);
    ASSERT_EQ(saved_int("wifi"), 0);
    ASSERT_EQ(saved_int("brightness"), 7);
    ASSERT_FALSE(batterySaver_isOn());
}

/* With the Wi-Fi hotspot on, Wi-Fi is still written off and kept: the
 * network check leaves the radio to the hotspot while it runs, and Wi-Fi
 * goes off once the hotspot is turned off (or at the next start, which
 * never starts the hotspot). */
TEST(turning_on_with_the_hotspot_on_still_turns_wifi_off)
{
    tweaks_starts(7, 1);
    write_text(CONFIG_PATH ".hotspotState", "");

    BatterySaverChange changed = batterySaver_set(true, true);

    ASSERT_TRUE(changed.wifi);
    ASSERT_EQ(saved_int("wifi"), 0);
    int kept_wifi = -1;
    ASSERT_TRUE(config_get("batterySaver/wifi-" SERIAL, CONFIG_INT, &kept_wifi));
    ASSERT_EQ(kept_wifi, 1);
}

/* Turned off while the hotspot is on: Wi-Fi is given back as usual. */
TEST(turning_off_with_the_hotspot_on_gives_wifi_back)
{
    tweaks_starts(7, 1);
    write_text(CONFIG_PATH ".hotspotState", "");
    batterySaver_set(true, true);

    BatterySaverChange changed = batterySaver_set(false, true);

    ASSERT_TRUE(changed.wifi);
    ASSERT_EQ(saved_int("wifi"), 1);
    ASSERT_EQ(saved_int("brightness"), 7);
}

/* ---- the copy of system.json the boot puts back (runtime.sh) ---- */

static bool same_text(const char *path_a, const char *path_b)
{
    char *a = file_read(path_a);
    char *b = file_read(path_b);
    bool same = a != NULL && b != NULL && strcmp(a, b) == 0;
    free(a);
    free(b);
    return same;
}

/* The console starts again without a shutdown: load_settings in runtime.sh
 * copies the device's copy over system.json, then Tweaks is opened. */
static void power_cut(void)
{
    if (is_file(DEVICE_COPY))
        file_copy(DEVICE_COPY, MAIN_UI_SETTINGS);
    settings_load();
}

TEST(power_cut_after_turning_on)
{
    tweaks_starts(7, 1);
    file_copy(MAIN_UI_SETTINGS, DEVICE_COPY);
    batterySaver_set(true, true);
    ASSERT_TRUE(same_text(DEVICE_COPY, MAIN_UI_SETTINGS));

    power_cut();

    ASSERT_TRUE(batterySaver_isOn());
    ASSERT_EQ(saved_int("brightness"), 4);
    ASSERT_EQ(saved_int("wifi"), 0);
    batterySaver_set(false, true);
    ASSERT_EQ(saved_int("brightness"), 7);
    ASSERT_EQ(saved_int("wifi"), 1);
}

TEST(power_cut_after_turning_off)
{
    tweaks_starts(7, 1);
    batterySaver_set(true, true);
    file_copy(MAIN_UI_SETTINGS, DEVICE_COPY); /* a clean shutdown with it on */
    batterySaver_set(false, true);

    power_cut();

    ASSERT_FALSE(batterySaver_isOn());
    ASSERT_EQ(saved_int("brightness"), 7);
    ASSERT_EQ(saved_int("wifi"), 1);
}

/* No copy yet: the boot leaves system.json alone, there is nothing to update */
TEST(no_copy_is_made_where_there_was_none)
{
    tweaks_starts(7, 1);
    batterySaver_set(true, true);
    ASSERT_FALSE(exists(DEVICE_COPY));

    power_cut();

    ASSERT_TRUE(batterySaver_isOn());
    ASSERT_EQ(saved_int("brightness"), 4);
    batterySaver_set(false, true);
    ASSERT_FALSE(batterySaver_isOn());
    ASSERT_EQ(saved_int("brightness"), 7);
}

/* The copy cannot be written (here a link into /proc): after a power cut it
 * would bring 4 back, so turning off gives nothing up. */
TEST(turning_off_gives_nothing_up_when_the_copy_is_not_written)
{
    tweaks_starts(7, 1);
    batterySaver_set(true, true);
    ASSERT_EQ(symlink("/proc/version", DEVICE_COPY), 0);

    batterySaver_set(false, true);

    ASSERT_TRUE(batterySaver_isOn());
    ASSERT_TRUE(exists(KEPT_BRIGHTNESS));
    ASSERT_TRUE(exists(KEPT_WIFI));
    /* what was given back is applied all the same */
    ASSERT_EQ(saved_int("brightness"), 7);
}

/* system.json could not be written (here a link into /proc): what can be
 * read there is not copied. */
TEST(a_broken_system_json_is_not_copied)
{
    tweaks_starts(7, 1);
    write_text(DEVICE_COPY, "{ the copy }");
    remove(MAIN_UI_SETTINGS);
    ASSERT_EQ(symlink("/proc/version", MAIN_UI_SETTINGS), 0);

    batterySaver_set(true, true);

    char *copy = file_read(DEVICE_COPY);
    ASSERT_STREQ(copy, "{ the copy }");
    free(copy);
}

/* ---- the card moved to another device ---- */

/* The boot there puts that device's own settings on the card. */
static void moved_to(const char *serial, int brightness, int wifi)
{
    write_text(BATTERY_SAVER_SERIAL_PATH, serial);
    write_system_json("en.lang", brightness, wifi);
    settings_load();
}

TEST(on_in_one_device_is_off_in_another)
{
    tweaks_starts(7, 1);
    batterySaver_set(true, true);

    moved_to(OTHER_SERIAL, 9, 1);

    ASSERT_FALSE(batterySaver_isOn());
    ASSERT_EQ(saved_int("brightness"), 9);
}

TEST(each_device_gets_its_own_back)
{
    tweaks_starts(7, 1);
    batterySaver_set(true, true);

    moved_to(OTHER_SERIAL, 9, 0);
    batterySaver_set(true, true);
    batterySaver_set(false, true);
    ASSERT_EQ(saved_int("brightness"), 9);
    ASSERT_EQ(saved_int("wifi"), 0);

    moved_to(SERIAL, 4, 0);
    ASSERT_TRUE(batterySaver_isOn());
    batterySaver_set(false, true);
    ASSERT_FALSE(batterySaver_isOn());
    ASSERT_EQ(saved_int("brightness"), 7);
    ASSERT_EQ(saved_int("wifi"), 1);
}

TEST(only_the_copy_of_this_device_is_updated)
{
    tweaks_starts(7, 1);
    file_copy(MAIN_UI_SETTINGS, DEVICE_COPY);
    write_text(OTHER_COPY, "{ the other }");

    batterySaver_set(true, true);

    ASSERT_TRUE(same_text(DEVICE_COPY, MAIN_UI_SETTINGS));
    char *other = file_read(OTHER_COPY);
    ASSERT_STREQ(other, "{ the other }");
    free(other);
}

/* No serial could be read: it still turns on and off */
TEST(without_a_serial)
{
    tweaks_starts(7, 1);
    remove(BATTERY_SAVER_SERIAL_PATH);
    batterySaver_set(true, true);
    ASSERT_TRUE(batterySaver_isOn());
    ASSERT_EQ(saved_int("brightness"), 4);
    batterySaver_set(false, true);
    ASSERT_FALSE(batterySaver_isOn());
    ASSERT_EQ(saved_int("brightness"), 7);
    ASSERT_EQ(saved_int("wifi"), 1);
}

/* ---- a key change keymon has not saved yet ---- */

static long now_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec * 1000L + ts.tv_nsec / 1000000L;
}

/* keymon, a moment after the keys: it writes system.json in its own process. */
static pid_t keymon_saves_later(int brightness, int wifi, int volume)
{
    pid_t pid = fork();
    if (pid == 0) {
        usleep(300 * 1000);
        write_system_json_with("en.lang", brightness, wifi, 0, volume);
        _exit(0);
    }
    return pid;
}

/* Battery saver on (4), then the brightness keys to 6, and turned off before
 * keymon's save (500 ms after the last key): it waits for the save, and the
 * 6 set by hand stays. */
TEST(turning_off_waits_for_a_brightness_keymon_has_not_saved)
{
    tweaks_starts(7, 1);
    batterySaver_set(true, true);
    pid_t keymon = keymon_saves_later(6, 0, 20);

    ASSERT_TRUE(batterySaver_waitForKeymon(6, 20));
    BatterySaverChange changed = batterySaver_set(false, true);
    waitpid(keymon, NULL, 0);

    ASSERT_FALSE(changed.brightness);
    ASSERT_EQ(saved_int("brightness"), 6);
    ASSERT_EQ(saved_int("wifi"), 1);
}

/* The brightness keys from 7 to 3, then turned on before keymon's save: the
 * 3 is not raised to 4, and turning it off later gives nothing back. */
TEST(turning_on_waits_for_a_brightness_keymon_has_not_saved)
{
    tweaks_starts(7, 1);
    pid_t keymon = keymon_saves_later(3, 1, 20);

    ASSERT_TRUE(batterySaver_waitForKeymon(3, 20));
    BatterySaverChange changed = batterySaver_set(true, true);
    waitpid(keymon, NULL, 0);

    ASSERT_FALSE(changed.brightness);
    ASSERT_EQ(saved_int("brightness"), 3);
    batterySaver_set(false, true);
    ASSERT_EQ(saved_int("brightness"), 3);
}

/* A volume key just before: keymon's save, when it comes, writes its own
 * brightness too (it never takes it from the file). It goes first. */
TEST(waits_for_a_volume_keymon_has_not_saved)
{
    tweaks_starts(7, 1);
    pid_t keymon = keymon_saves_later(7, 1, 12);

    ASSERT_TRUE(batterySaver_waitForKeymon(7, 12));
    ASSERT_EQ(saved_int("vol"), 12);
    waitpid(keymon, NULL, 0);
}

/* keymon not saving (or not running): a second at most. */
TEST(waits_a_second_at_most)
{
    tweaks_starts(7, 1);
    long start = now_ms();

    ASSERT_FALSE(batterySaver_waitForKeymon(9, 20));

    long waited = now_ms() - start;
    ASSERT_GE(waited, 900);
    ASSERT_TRUE(waited < 1500);
}

/* Nothing waiting to be saved, or numbers keymon cannot have (its shared
 * memory not readable): no wait. */
TEST(no_wait_when_nothing_is_waiting)
{
    tweaks_starts(7, 1);
    long start = now_ms();

    ASSERT_TRUE(batterySaver_waitForKeymon(7, 20));
    ASSERT_TRUE(batterySaver_waitForKeymon(-1, 20));
    ASSERT_TRUE(batterySaver_waitForKeymon(11, 20));
    ASSERT_TRUE(batterySaver_waitForKeymon(7, -1));
    ASSERT_TRUE(batterySaver_waitForKeymon(7, 21));

    ASSERT_TRUE(now_ms() - start < 200);
}

int main(void)
{
    printf("\n=== Tweaks battery saver Unit Tests ===\n\n");
    RUN_TEST(lower_from_brightness_7_with_wifi);
    RUN_TEST(lower_never_raises_the_brightness);
    RUN_TEST(lower_leaves_wifi_alone_when_already_off);
    RUN_TEST(lower_leaves_wifi_alone_without_wifi);
    RUN_TEST(restore_gives_both_back);
    RUN_TEST(restore_keeps_a_brightness_set_by_hand);
    RUN_TEST(restore_keeps_wifi_turned_on_by_hand);
    RUN_TEST(restore_touches_nothing_it_did_not_change);
    RUN_TEST(restore_ignores_a_damaged_kept_brightness);
    RUN_TEST(turning_on_writes_brightness_and_wifi);
    RUN_TEST(turning_on_keeps_what_another_program_saved);
    RUN_TEST(turning_on_uses_the_brightness_saved_meanwhile);
    RUN_TEST(turning_off_gives_both_back);
    RUN_TEST(turning_off_keeps_a_brightness_set_by_hand);
    RUN_TEST(turning_off_keeps_wifi_turned_on_by_hand);
    RUN_TEST(state_survives_loading_the_settings_again);
    RUN_TEST(a_key_change_after_the_toggle_survives_the_exit_save);
    RUN_TEST(a_tweaks_change_before_the_toggle_is_kept);
    RUN_TEST(turning_on_twice_keeps_the_first_values);
    RUN_TEST(turning_off_with_a_damaged_kept_file);
    RUN_TEST(missing_system_json_is_written);
    RUN_TEST(turning_on_keeps_a_mute_set_with_the_keys);
    RUN_TEST(without_wifi_only_the_brightness);
    RUN_TEST(turning_off_gives_nothing_up_when_system_json_is_not_written);
    RUN_TEST(turning_off_with_no_wifi_in_system_json);
    RUN_TEST(reset_system_tweaks_gives_both_back);
    RUN_TEST(reset_mainui_settings_forgets_what_was_kept);
    RUN_TEST(turning_off_on_a_model_without_wifi_leaves_wifi_alone);
    RUN_TEST(turning_on_with_the_hotspot_on_still_turns_wifi_off);
    RUN_TEST(turning_off_with_the_hotspot_on_gives_wifi_back);
    RUN_TEST(power_cut_after_turning_on);
    RUN_TEST(power_cut_after_turning_off);
    RUN_TEST(no_copy_is_made_where_there_was_none);
    RUN_TEST(turning_off_gives_nothing_up_when_the_copy_is_not_written);
    RUN_TEST(a_broken_system_json_is_not_copied);
    RUN_TEST(on_in_one_device_is_off_in_another);
    RUN_TEST(each_device_gets_its_own_back);
    RUN_TEST(only_the_copy_of_this_device_is_updated);
    RUN_TEST(without_a_serial);
    RUN_TEST(turning_off_waits_for_a_brightness_keymon_has_not_saved);
    RUN_TEST(turning_on_waits_for_a_brightness_keymon_has_not_saved);
    RUN_TEST(waits_for_a_volume_keymon_has_not_saved);
    RUN_TEST(waits_a_second_at_most);
    RUN_TEST(no_wait_when_nothing_is_waiting);
    file_remove_recursive(TEST_DIR);
    remove("/tmp/settings_changed");
    TEST_REPORT();
    return test_failures;
}
