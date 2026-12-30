/**
 * @file test_battery_model.c
 * @brief battery_isCharging() in a program that never called getDeviceModel()
 * (GameSwitcher, infoPanel, prompt): DEVICE_ID was 0, neither the Mini nor
 * the AXP branch ran, and on the Mini Plus and Flip the charging bolt never
 * showed. Built for PLATFORM_MIYOOMINI, where the check is compiled in.
 *
 * Build and run: make -f Makefile.unit test_battery_model
 */

#include "onion_test.h"
#include <stdio.h>
#include <unistd.h>

#define BATTERY_PERCBAT_PATH "/tmp/onion_test_percBat"
#define CHARGING_FLAG_PATH "/tmp/onion_test_charging_first"
#include "system/battery.h"

static void write_model(const char *text)
{
    FILE *fp = fopen("/tmp/deviceModel", "w");
    if (fp != NULL) {
        fputs(text, fp);
        fclose(fp);
    }
}

/* The model is read the first time the charging state is asked for. */
TEST(model_read_when_unknown)
{
    write_model("354");
    DEVICE_ID = 0;
    _battery_isCharging_impl();
    ASSERT_EQ(DEVICE_ID, MIYOO354);
}

/* A model already read (keymon, batmon, Tweaks) is not read again. */
TEST(model_kept_when_known)
{
    write_model("354");
    DEVICE_ID = MIYOO283;
    _battery_isCharging_impl();
    ASSERT_EQ(DEVICE_ID, MIYOO283);
}

/* No /tmp/deviceModel: nothing changes, no crash. */
TEST(model_missing_file)
{
    unlink("/tmp/deviceModel");
    DEVICE_ID = 0;
    ASSERT_FALSE(_battery_isCharging_impl());
    ASSERT_EQ(DEVICE_ID, 0);
}

/* The charging state as battery_isCharging() has it cached (no axp_test) */
static void set_charging(bool charging)
{
    _charging_cache_val = charging;
    _charging_cache_valid = true;
    clock_gettime(CLOCK_MONOTONIC_RAW, &_charging_cache_ts);
}

static void write_percbat(const char *text)
{
    FILE *fp = fopen("/tmp/percBat", "w");
    if (fp != NULL) {
        fputs(text, fp);
        fclose(fp);
    }
}

/* Mini Plus and Flip: batmon writes the real level, also while charging,
 * and nothing new when the cable comes out. The bolt (500) stayed until
 * the level changed: the GameSwitcher left open showed it for minutes. */
TEST(bolt_goes_when_the_cable_comes_out)
{
    write_percbat("96");
    battery_is_charging = false;
    int percentage = 96;
    set_charging(true);
    ASSERT_TRUE(battery_hasChanged(0, &percentage));
    ASSERT_EQ(percentage, 500);
    /* On the device BATTERY_PERCBAT_PATH is /tmp/percBat: the charging
     * branch has taken its time (this test points the macro elsewhere) */
    file_isModified("/tmp/percBat", &battery_last_modified);
    ASSERT_FALSE(battery_hasChanged(0, &percentage)); /* nothing new */
    set_charging(false);
    ASSERT_TRUE(battery_hasChanged(0, &percentage));
    ASSERT_EQ(percentage, 96);
    ASSERT_FALSE(battery_hasChanged(0, &percentage));
    ASSERT_EQ(percentage, 96);
}

/* The Mini: batmon writes 500 while charging. Out of the cable before it
 * has written the level: 500 for now, and its next write is still seen. */
TEST(mini_level_after_its_500)
{
    write_percbat("500");
    battery_is_charging = false;
    int percentage = 80;
    set_charging(true);
    battery_hasChanged(0, &percentage);
    file_isModified("/tmp/percBat", &battery_last_modified);
    set_charging(false);
    ASSERT_TRUE(battery_hasChanged(0, &percentage));
    ASSERT_EQ(percentage, 500);
    sleep(1); /* a new second: batmon writes the level */
    write_percbat("81");
    ASSERT_TRUE(battery_hasChanged(0, &percentage));
    ASSERT_EQ(percentage, 81);
}

/* A program's first page has the bolt already: it came a moment later, and
 * Random Game, a new page at every X, lost it each time */
TEST(bolt_on_the_first_page)
{
    write_percbat("95");
    battery_is_charging = false;
    unlink(CHARGING_FLAG_PATH);
    ASSERT_EQ(battery_getFirst(), 95);
    fclose(fopen(CHARGING_FLAG_PATH, "w"));
    int percentage = battery_getFirst();
    ASSERT_EQ(percentage, 500);
    set_charging(true);
    file_isModified("/tmp/percBat", &battery_last_modified);
    ASSERT_FALSE(battery_hasChanged(0, &percentage)); /* not drawn twice */
    set_charging(false); /* batmon's file left behind: put right */
    ASSERT_TRUE(battery_hasChanged(0, &percentage));
    ASSERT_EQ(percentage, 95);
    unlink(CHARGING_FLAG_PATH);
}

int main(void)
{
    /* Keep the host's /tmp/deviceModel, if any */
    char saved[32] = "";
    bool had = false;
    FILE *fp = fopen("/tmp/deviceModel", "r");
    if (fp != NULL) {
        had = fgets(saved, sizeof(saved), fp) != NULL;
        fclose(fp);
    }

    RUN_TEST(model_read_when_unknown);
    RUN_TEST(model_kept_when_known);
    RUN_TEST(model_missing_file);

    /* Keep the host's /tmp/percBat, if any */
    char saved_perc[32] = "";
    bool had_perc = false;
    fp = fopen("/tmp/percBat", "r");
    if (fp != NULL) {
        had_perc = fgets(saved_perc, sizeof(saved_perc), fp) != NULL;
        fclose(fp);
    }
    RUN_TEST(bolt_goes_when_the_cable_comes_out);
    RUN_TEST(mini_level_after_its_500);
    RUN_TEST(bolt_on_the_first_page);
    if (had_perc)
        write_percbat(saved_perc);
    else
        unlink("/tmp/percBat");

    if (had)
        write_model(saved);
    else
        unlink("/tmp/deviceModel");
    remove(BATTERY_PERCBAT_PATH);
    TEST_REPORT();
    return test_failures;
}
