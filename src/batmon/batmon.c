#include "batmon.h"
#include "./warn_reload.h"
#include "./warn_show.h"
#include "./adc_filter.h"
#include "./single.h"
#include "system/charging_flag.h"
#include "system/device_model.h"
#include "utils/process.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int battery_current_state_duration = 0;
int best_session_time = 0;

int main(int argc, char *argv[])
{
    log_setName("batmon");
    // Before atexit(cleanup): a second batmon leaves at once, and must not
    // remove the first one's /tmp/percBat on its way out.
    if (!batmon_takeOnlyLock())
        return 0;
    getDeviceModel();
    getDeviceSerial();
    best_session_time = get_best_session_time();

    FILE *fp;
    int old_percentage = -1, current_percentage = -1, warn_at = 10; // as settings.h, without battery/warnAt
    time_t warn_at_mtime = 0;
    int lowest_percentage_after_charge = 500;
    atexit(cleanup);
    signal(SIGINT, sigHandler);
    signal(SIGTERM, sigHandler);
    signal(SIGSTOP, sigHandler);
    signal(SIGCONT, sigHandler);
    signal(SIGUSR1, sigHandler);

    display_keepPage = true;
    display_init(true);
    int ticks = CHECK_BATTERY_TIMEOUT_S;
    int play_ticks = 0;

    bool is_charging = false;

    while (!quit) {
        if (resumed_from_standby) {
            resumed_from_standby = 0;
            lowest_percentage_after_charge = 500;
            if (DEVICE_ID == MIYOO283)
                adc_value_g = updateADCValue(0); // a fresh average
            ticks = CHECK_BATTERY_TIMEOUT_S;     // and a level at once
        }

        if (battery_isCharging()) {
            if (!is_charging) {
                // Charging just started
                lowest_percentage_after_charge = 500; // Reset lowest percentage before charge
                is_charging = true;
                if (HAS_AXP()) {
                    current_percentage = getBatPercMMP();
                }
                else {
                    current_percentage = 500;
                    saveFakeAxpResult(current_percentage);
                }
                update_current_duration();

                int session_time = get_current_session_time();
                printf_debug("Charging detected - Previous session duration = %d\n", session_time);

                if (session_time > best_session_time) {
                    printf_debug("Best session duration\n");
                    set_best_session_time(session_time);
                    best_session_time = session_time;
                }
                log_new_percentage(current_percentage, is_charging);
            }
        }
        else if (is_charging) {
            // Charging just stopped
            is_charging = false;
            lowest_percentage_after_charge = 500; // Reset lowest percentage after charge

            printf_debug(
                "Charging stopped: suspended = %d, perc = %d, warn = %d\n",
                is_suspended, current_percentage, warn_at);

            bool level_known = true;
            if (DEVICE_ID == MIYOO283) {
                adc_value_g = updateADCValue(0);
                if (adc_value_g >= 0) {
                    current_percentage = batteryPercentage(adc_value_g);
                    saveFakeAxpResult(current_percentage);
                }
                else {
                    // No plausible reading yet: the level is still the charging one (500). Not
                    // logged as a level on battery; the check below reads again now (then at
                    // every pass until a reading), and logs the level when it changes.
                    level_known = false;
                    ticks = CHECK_BATTERY_TIMEOUT_S;
                }
            }
            else if (HAS_AXP()) {
                current_percentage = getBatPercMMP();
            }
            update_current_duration();
            if (level_known)
                log_new_percentage(current_percentage, is_charging);
        }

        chargingFlag_set(is_charging); // for the apps' headers

        if (!is_suspended) {
            // A new threshold from Tweaks applies at once, not at the
            // next 15 s check (one stat() per second).
            if (warnReload_changed(CONFIG_PATH "battery/warnAt", &warn_at_mtime))
                config_get("battery/warnAt", CONFIG_INT, &warn_at);

            if (ticks >= CHECK_BATTERY_TIMEOUT_S) {
                config_get("battery/warnAt", CONFIG_INT, &warn_at);
                if (DEVICE_ID == MIYOO283) {
                    adc_value_g = updateADCValue(adc_value_g);
                    if (adc_value_g >= 0) { // no good sample yet: the level stays
                        current_percentage = batteryPercentage(adc_value_g);
                        // Avvoid battery increasing from tiny voltage changes, assume lowest until it drops below it.
                        // This is better than assuming the max cpu and screen power consumption and trying to calculate the battery drain.
                        if (current_percentage < lowest_percentage_after_charge) {
                            lowest_percentage_after_charge = current_percentage;
                        }
                        else {
                            current_percentage = lowest_percentage_after_charge;
                        }
                    }
                }
                else if (HAS_AXP()) {
                    current_percentage = getBatPercMMP();
                }
                printf_debug(
                    "battery check: suspended = %d, perc = %d, warn = %d\n",
                    is_suspended, current_percentage, warn_at);

                ticks = -1;
                // No plausible reading on the Mini yet (the charger just unplugged, a dead
                // read): again at the next pass, not 15 s later, so the charging level (500)
                // does not stay that long.
                if (DEVICE_ID == MIYOO283 && adc_value_g < 0)
                    ticks = CHECK_BATTERY_TIMEOUT_S - 1;
            }

            if (current_percentage >= 0 && current_percentage != old_percentage) {
                // This statement is not englobed in the previous one
                // in order to be launched once when batmon starts
                printf_debug(
                    "saving percBat: suspended = %d, perc = %d, warn = %d\n",
                    is_suspended, current_percentage, warn_at);
                old_percentage = current_percentage;
                // Save battery percentage to file
                // /tmp is tmpfs: fsync is useless there. Write a sibling and
                // rename it so readers never see a truncated/empty file.
                file_put(fp, "/tmp/percBat.tmp", "%d", current_percentage);
                rename("/tmp/percBat.tmp", "/tmp/percBat");
                // Current battery state duration addition
                update_current_duration();
                // New battery percentage entry
                log_new_percentage(current_percentage, is_charging);
                if (DEVICE_ID == MIYOO283) {
                    saveFakeAxpResult(current_percentage);
                }
            }
        }
        else {
            ticks = -1;
        }

#ifdef PLATFORM_MIYOOMINI
        if (batteryWarning_wanted(is_suspended, is_charging, current_percentage, warn_at) &&
            !warningDisabled())
            batteryWarning_show();
        else
            batteryWarning_hide();
#endif
        if (battery_current_state_duration > MAX_DURATION_BEFORE_UPDATE)
            update_current_duration();

        // cmd_to_run.sh is there while a game runs. In the background: the
        // battery is still read while the card is slow.
        if (is_suspended || access(GAME_RUNNING_FILE, F_OK) != 0)
            play_ticks = 0;
        else if (++play_ticks >= PLAY_CHECKPOINT_S) {
            play_ticks = 0;
            system("/mnt/SDCARD/.tmp_update/bin/playActivity checkpoint > /dev/null 2>&1 &");
        }

        sleep(1);
        battery_current_state_duration++;
        ticks++;
    }

    // Current battery state duration addition
    update_current_duration();
    return EXIT_SUCCESS;
}

static void sigHandler(int sig)
{
    switch (sig) {
    case SIGINT:
    case SIGTERM:
        quit = true;
        msleep_interrupt = 1;
        break;
    case SIGSTOP:
        is_suspended = true;
        break;
    case SIGCONT:
        // The ADC is read in the main loop, not here (the loop may have
        // been stopped inside updateADCValue()).
        resumed_from_standby = 1;
        is_suspended = false;
        break;
    case SIGUSR1:
        display_getRenderResolution();
        break;
    default:
        break;
    }
}

void cleanup(void)
{
    remove("/tmp/percBat");
    remove(CHARGING_FLAG_PATH);
    display_close();
    if (sar_fd >= 0)
        close(sar_fd);
}

void update_current_duration(void)
{
    if (open_battery_log_db() == 1) {
        if (bat_log_db != NULL) {
            const char *sql = "SELECT * FROM bat_activity WHERE device_serial = ? ORDER BY id DESC LIMIT 1;";
            sqlite3_stmt *stmt;
            int rc = sqlite3_prepare_v2(bat_log_db, sql, -1, &stmt, 0);

            if (rc == SQLITE_OK) {
                sqlite3_bind_text(stmt, 1, DEVICE_SN, -1, SQLITE_STATIC);
                rc = sqlite3_step(stmt);
                if (rc == SQLITE_ROW) {
                    int current_duration = sqlite3_column_int(stmt, 3);
                    int new_duration = current_duration + battery_current_state_duration;

                    const char *update_sql = "UPDATE bat_activity SET duration = ? WHERE id = ?";

                    sqlite3_stmt *update_stmt;
                    rc = sqlite3_prepare_v2(bat_log_db, update_sql, -1, &update_stmt, 0);

                    if (rc == SQLITE_OK) {
                        sqlite3_bind_int(update_stmt, 1, new_duration);
                        sqlite3_bind_int(update_stmt, 2, sqlite3_column_int(stmt, 0));

                        // Exécuter la mise à jour
                        rc = sqlite3_step(update_stmt);
                        if (rc != SQLITE_DONE && rc != SQLITE_ROW) {
                            fprintf(stderr, "Failed to update duration: %s\n", sqlite3_errmsg(bat_log_db));
                        }

                        battery_current_state_duration = 0;
                        sqlite3_finalize(update_stmt);
                    }
                }
                sqlite3_finalize(stmt);
            }
            close_battery_log_db();
        }
    }
}

void log_new_percentage(int new_bat_value, int is_charging)
{
    if (open_battery_log_db() == 1) {
        if (bat_log_db != NULL) {
            // start_time: when this entry begins (Unix time), NULL while the clock is unset.
            // Battery Monitor finds sleep and clock times from it (the column is added by
            // open_battery_log_db).
            long long start_time = (long long)time(NULL);
            char *sql = start_time >= BATTERY_LOG_MIN_TIME
                            ? sqlite3_mprintf("INSERT INTO bat_activity(device_serial, bat_level, duration, is_charging, start_time) VALUES(%Q, %d, %d, %d, %lld);", DEVICE_SN, new_bat_value, 0, is_charging, start_time)
                            : sqlite3_mprintf("INSERT INTO bat_activity(device_serial, bat_level, duration, is_charging) VALUES(%Q, %d, %d, %d);", DEVICE_SN, new_bat_value, 0, is_charging);
            sqlite3_exec(bat_log_db, sql, NULL, NULL, NULL);
            sqlite3_free(sql);

            // FILO logic
            sqlite3_stmt *stmt;
            const char *count_sql = "SELECT COUNT(id) FROM bat_activity";

            int count = 0;

            if (sqlite3_prepare_v2(bat_log_db, count_sql, -1, &stmt, NULL) == SQLITE_OK) {
                if (sqlite3_step(stmt) == SQLITE_ROW) {
                    count = sqlite3_column_int(stmt, 0);
                }
                sqlite3_finalize(stmt);
            }

            if (count > FILO_MIN_SIZE) {
                // Deletion of the 1st entry
                const char *delete_sql = "DELETE FROM bat_activity WHERE id = (SELECT MIN(id) FROM bat_activity);";
                if (sqlite3_prepare_v2(bat_log_db, delete_sql, -1, &stmt, 0) == SQLITE_OK) {
                    sqlite3_step(stmt);
                    sqlite3_finalize(stmt);
                }
            }
        }
        close_battery_log_db();
    }
}

int get_current_session_time(void)
{
    int current_session_duration = 0;
    if (open_battery_log_db() == 1) {
        if (bat_log_db != NULL) {
            const char *sql = "SELECT * FROM bat_activity WHERE device_serial = ? AND is_charging = 1 ORDER BY id DESC LIMIT 1;";
            sqlite3_stmt *stmt;
            int rc = sqlite3_prepare_v2(bat_log_db, sql, -1, &stmt, 0);

            if (rc == SQLITE_OK) {

                sqlite3_bind_text(stmt, 1, DEVICE_SN, -1, SQLITE_STATIC);
                rc = sqlite3_step(stmt);
                if (rc == SQLITE_ROW) {

                    sqlite3_stmt *stmt_sum;
                    const char *query_sum = "SELECT SUM(duration) FROM bat_activity WHERE device_serial = ? AND id > ?;";
                    rc = sqlite3_prepare_v2(bat_log_db, query_sum, -1, &stmt_sum, NULL);
                    if (rc == SQLITE_OK) {
                        sqlite3_bind_text(stmt_sum, 1, DEVICE_SN, -1, SQLITE_STATIC);
                        sqlite3_bind_int(stmt_sum, 2, sqlite3_column_int(stmt, 0));
                        while ((rc = sqlite3_step(stmt_sum)) == SQLITE_ROW) {
                            current_session_duration = sqlite3_column_int(stmt_sum, 0);
                        }
                    }
                    sqlite3_finalize(stmt_sum);
                }
            }
            sqlite3_finalize(stmt);
        }
        close_battery_log_db();
    }
    return current_session_duration;
}

int set_best_session_time(int best_session)
{
    int is_success = 0;
    if (open_battery_log_db() == 1) {
        if (bat_log_db != NULL) {
            const char *sql = "SELECT * FROM device_specifics WHERE device_serial = ? ORDER BY id LIMIT 1;";
            sqlite3_stmt *stmt;
            int rc = sqlite3_prepare_v2(bat_log_db, sql, -1, &stmt, 0);

            if (rc == SQLITE_OK) {
                sqlite3_bind_text(stmt, 1, DEVICE_SN, -1, SQLITE_STATIC);
                rc = sqlite3_step(stmt);
                if (rc == SQLITE_ROW) {
                    const char *update_sql = "UPDATE device_specifics SET best_session = ? WHERE id = ?";

                    sqlite3_stmt *update_stmt;
                    rc = sqlite3_prepare_v2(bat_log_db, update_sql, -1, &update_stmt, 0);

                    if (rc == SQLITE_OK) {
                        sqlite3_bind_int(update_stmt, 1, best_session);
                        sqlite3_bind_int(update_stmt, 2, sqlite3_column_int(stmt, 0));

                        // Exécuter la mise à jour
                        rc = sqlite3_step(update_stmt);
                        if (rc != SQLITE_DONE && rc != SQLITE_ROW) {
                            fprintf(stderr, "Failed to update best_session: %s\n", sqlite3_errmsg(bat_log_db));
                        }

                        sqlite3_finalize(update_stmt);
                        is_success = 1;
                    }
                }
                sqlite3_finalize(stmt);
            }
            close_battery_log_db();
        }
    }
    return is_success;
}

void saveFakeAxpResult(int current_percentage)
{
    FILE *fp;
    if ((fp = fopen("/tmp/.axp_result", "w+"))) {
        fprintf(fp, "{\"battery\":%d, \"voltage\":%d, \"charging\":%d}", current_percentage, adc_value_g, current_percentage == 500 ? 3 : 0);
        fflush(fp);
        fsync(fileno(fp));
        fclose(fp);
    }
}

// value 0: start the average again (after a charge or a standby the old
// samples say nothing about the battery: no sample is taken while
// charging, so the five from before the charge stayed and held the level
// near the old one). Otherwise the previous average (unused).
int updateADCValue(int value)
{
    static SAR_ADC_CONFIG_READ adcConfig;
    static AdcWindow window; // the last readings (adc_filter.h)

    if (value == 0)
        adc_window_reset(&window);

    if (battery_isCharging())
        return 100;

    if (sar_fd < 0) {
        sar_fd = open("/dev/sar", O_WRONLY);
        if (sar_fd >= 0)
            ioctl(sar_fd, IOCTL_SAR_INIT, NULL);
    }

    // One reading per check; after a reset, until three plausible ones are
    // kept (at most six tries, 20 ms apart), so the median holds from the
    // first level. An impossible read is left out (a 0 read as 0 %, and the
    // lowest level is kept until the next charge).
    int start = window.count;
    for (int tries = 0; sar_fd >= 0 && adc_window_more(&window, start, tries); tries++) {
        if (tries > 0)
            usleep(20000);
        ioctl(sar_fd, IOCTL_SAR_SET_CHANNEL_READ_VALUE, &adcConfig);
        adc_window_add(&window, adcConfig.adc_value);
    }

    // -1 with no good sample yet: the callers keep the level they have
    return adc_window_level(&window);
}

int getBatPercMMP(void)
{
    static int last_good = -1;
    char buf[100] = "";
    int battery_number = -1;

    // axp_test run directly, without the shell popen() added.
    if (process_readFirstLine("/customer/app/", "./axp_test", buf, sizeof(buf))) {
        if (sscanf(buf, "{\"battery\":%d, \"voltage\":%*d, \"charging\":%*d}", &battery_number) != 1)
            battery_number = -1;
    }

    /* axp_test has returned garbage (e.g. 1735289191) and -1 on popen/parse
     * failure. Unpublished (-1) until the first sane 0-100 sample. */
    if (!battery_acceptAxpPercent(battery_number, &last_good))
        return last_good;

    if (buf[0] != '\0') {
        FILE *fp2;
        if ((fp2 = fopen("/tmp/.axp_result", "w+"))) {
            fputs(buf, fp2);
            fclose(fp2);
        }
    }

    return battery_number;
}

typedef struct {
    float voltage;
    float percentage;
} VoltagePercentMapping;

VoltagePercentMapping VoltageCurveMapping_liion[] = {
    {4.20, 100.0}, // super accurate fresh miyoom mini battery curve mapping data.
    {4.13, 95.0},
    {4.06, 90.0},
    {4.02, 85.0},
    {3.99, 80.0},
    {3.95, 75.0},
    {3.92, 70.0},
    {3.88, 65.0},
    {3.85, 60.0},
    {3.81, 55.0},
    {3.78, 50.0},
    {3.74, 45.0},
    {3.71, 40.0},
    {3.67, 35.0},
    {3.64, 30.0},
    {3.56, 25.0},
    {3.49, 20.0},
    {3.42, 15.0},
    {3.30, 10.0},
    {3.14, 5.0},
    {3.00, 0.0}};

float adcToVoltage(int adcValue)
{
    return (adcValue - 148) * 0.01;
}

float interpolatePercentage(float voltage)
{
    // Lookup table size
    int table_size = sizeof(VoltageCurveMapping_liion) / sizeof(VoltageCurveMapping_liion[0]);

    // Interpolation logic
    for (int i = 0; i < table_size - 1; i++) {
        if (voltage <= VoltageCurveMapping_liion[i].voltage && voltage > VoltageCurveMapping_liion[i + 1].voltage) {
            // Perform linear interpolation
            float voltage_diff = VoltageCurveMapping_liion[i].voltage - VoltageCurveMapping_liion[i + 1].voltage;
            float percentage_diff = VoltageCurveMapping_liion[i].percentage - VoltageCurveMapping_liion[i + 1].percentage;
            float voltage_offset = voltage - VoltageCurveMapping_liion[i + 1].voltage;
            return VoltageCurveMapping_liion[i + 1].percentage + (voltage_offset / voltage_diff) * percentage_diff;
        }
    }
    // If voltage is outside the lookup table, see if it's above or below
    if (voltage >= VoltageCurveMapping_liion[0].voltage)
        return 100;
    if (voltage <= VoltageCurveMapping_liion[table_size - 1].voltage)
        return 0;

    return -1; // Error
}

int batteryPercentage(int adcValue)
{
    if (adcValue == 100) // Charging
        return 500;

    if (config_flag_get("battery/.isLegacyType")) {
        if (adcValue >= 578)
            return 100;
        if (adcValue >= 528)
            return adcValue - 478;
        if (adcValue >= 512)
            return (int)(adcValue * 2.125 - 1068);
        if (adcValue >= 480)
            return (int)(adcValue * 0.51613 - 243.742);
        return 0;
    }

    // Convert ADC value to voltage
    float voltage = adcToVoltage(adcValue);

    // unfinished but un-needed screen brightness vdrop adjustment, keeping incase needed
    // float screen_voltage_drop = 0.06;                        // 0.06 drop when screen is on max brightness
    // float brightness = display_getBrightnessFromRaw() * 10; // 0 - 100
    // voltage -= screen_voltage_drop * (brightness / 100);    // Adjust voltage for screen brightness, linear drop

    // Interpolate battery percentage from voltage
    float percentage = interpolatePercentage(voltage);

    return (int)percentage; //display direct for now
}

static void *batteryWarning_thread(void *param)
{
    while (1) {
        if (temp_flag_get("hasBatteryDisplay"))
            break;
        if (display_getBrightnessRaw() != 0) {
            display_drawBatteryIcon(0x00FF0000, 15, g_display.height - 30, 10,
                                    0x00FF0000); // draw red battery icon
        }
        // Drawn straight into the framebuffer, which the game redraws every
        // frame: the icon is only visible if it is redrawn about once per
        // frame (16 ms, as in Onion). At 500 ms it showed for one frame in 30.
        usleep(0x4000);
    }
    return 0;
}

void batteryWarning_show(void)
{
    if (adcthread_active)
        return;
    pthread_create(&adc_pt, NULL, batteryWarning_thread, NULL);
    adcthread_active = true;
}

void batteryWarning_hide(void)
{
    if (!adcthread_active)
        return;
    pthread_cancel(adc_pt);
    pthread_join(adc_pt, NULL);
    adcthread_active = false;
}

bool warningDisabled(void)
{
    return config_flag_get(".noBatteryWarning") || temp_flag_get("hasBatteryDisplay") || process_isRunning("MainUI");
}
