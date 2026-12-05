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

    if (had)
        write_model(saved);
    else
        unlink("/tmp/deviceModel");
    remove(BATTERY_PERCBAT_PATH);
    TEST_REPORT();
    return test_failures;
}
