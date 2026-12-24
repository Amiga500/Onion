/**
 * @file test_wifi_menu_watch.c
 * @brief Tests for src/keymon/wifi_menu_watch.h (production header)
 *
 * After a boot with Wi-Fi off, Wi-Fi turned on from Open MainUI's menu left
 * SSH, HTTP and FTP off until MainUI exited. keymon must start the network
 * check when Wi-Fi goes from off to on in the menu, once wlan0 has an
 * address, and soon: on its 15 s tick alone it looked as if it did not.
 *
 * Build and run: make -f Makefile.unit test_wifi_menu_watch
 */

#include "../src/keymon/wifi_menu_watch.h"
#include "onion_test.h"

TEST(parse_values)
{
    ASSERT_EQ(wifiWatch_parse("{\n\t\"wifi\":\t1,\n\t\"vol\": 5\n}"), 1);
    ASSERT_EQ(wifiWatch_parse("{\"vol\":5,\"wifi\" : 0}"), 0);
    ASSERT_EQ(wifiWatch_parse("{\"vol\":5}"), -1);
    ASSERT_EQ(wifiWatch_parse("{\"wifi\":"), -1);
    ASSERT_EQ(wifiWatch_parse("{\"wifi\":10}"), -1);
    ASSERT_EQ(wifiWatch_parse(NULL), -1);
}

// The failure seen on the Mini Plus: boot with Wi-Fi off, Wi-Fi on from the menu.
TEST(on_in_menu_after_boot_with_wifi_off)
{
    WifiWatch w = {WIFI_WATCH_UNKNOWN};
    ASSERT_FALSE(wifiWatch_due(&w, 0, true, false)); // first reading: off
    ASSERT_FALSE(wifiWatch_due(&w, 0, true, false));
    ASSERT_TRUE(wifiWatch_due(&w, 1, true, true)); // turned on in the menu
    ASSERT_FALSE(wifiWatch_due(&w, 1, true, true)); // only once
}

TEST(waits_for_wlan0)
{
    WifiWatch w = {0};
    ASSERT_FALSE(wifiWatch_due(&w, 1, true, false));
    ASSERT_FALSE(wifiWatch_due(&w, 1, true, false));
    ASSERT_TRUE(wifiWatch_due(&w, 1, true, true));
}

TEST(already_on_at_start_does_nothing)
{
    WifiWatch w = {WIFI_WATCH_UNKNOWN};
    ASSERT_FALSE(wifiWatch_due(&w, 1, true, true));
    ASSERT_FALSE(wifiWatch_due(&w, 1, true, true));
}

TEST(off_then_on_again)
{
    WifiWatch w = {1};
    ASSERT_FALSE(wifiWatch_due(&w, 0, true, false));
    ASSERT_TRUE(wifiWatch_due(&w, 1, true, true));
}

TEST(change_outside_menu_is_left_to_runtime)
{
    WifiWatch w = {0};
    ASSERT_FALSE(wifiWatch_due(&w, 1, false, true)); // e.g. Tweaks
    ASSERT_FALSE(wifiWatch_due(&w, 1, true, true)); // back in the menu: already on
}

TEST(unreadable_keeps_last_value)
{
    WifiWatch w = {0};
    ASSERT_FALSE(wifiWatch_due(&w, -1, true, true));
    ASSERT_TRUE(wifiWatch_due(&w, 1, true, true));
}

#include <fcntl.h>
#include <sys/time.h>
#include <unistd.h>

static char tmpdir[] = "/tmp/test_wifi_watch_XXXXXX";

static void put(const char *path, const char *text)
{
    FILE *f = fopen(path, "w");
    fputs(text, f);
    fclose(f);
}

// Same mtime as before: FAT keeps it to 2 s, so a save in the same 2 s
// as the last reading leaves it unchanged.
static void same_time(const char *path, const struct timespec *t)
{
    struct timespec ts[2] = {*t, *t};
    utimensat(AT_FDCWD, path, ts, 0);
}

TEST(read_sees_a_save_with_the_same_mtime)
{
    char path[64];
    snprintf(path, sizeof(path), "%s/system.json", tmpdir);
    put(path, "{\"wifi\": 0, \"vol\": 5}");
    WifiFile f = {.wifi = -1};
    ASSERT_EQ(wifiWatch_read(&f, path), 0);
    struct stat st;
    stat(path, &st);
    put(path, "{\"wifi\": 1, \"vol\": 15}"); // one byte longer
    same_time(path, &st.st_mtim);
    ASSERT_EQ(wifiWatch_read(&f, path), 1);
}

TEST(read_failure_is_not_remembered)
{
    char path[64];
    snprintf(path, sizeof(path), "%s/system2.json", tmpdir);
    put(path, "{\"vol\":5,\"wifi\":x}"); // caught in the middle of a save
    WifiFile f = {.wifi = -1};
    ASSERT_EQ(wifiWatch_read(&f, path), -1);
    struct stat st;
    stat(path, &st);
    put(path, "{\"vol\":5,\"wifi\":1}"); // same size, same time
    same_time(path, &st.st_mtim);
    ASSERT_EQ(wifiWatch_read(&f, path), 1);
}

TEST(script_running_matches_any_argument)
{
    char d[96], path[128];
    snprintf(d, sizeof(d), "%s/proc", tmpdir);
    mkdir(d, 0755);
    snprintf(path, sizeof(path), "%s/42", d);
    mkdir(path, 0755);
    snprintf(path, sizeof(path), "%s/42/cmdline", d);
    FILE *f = fopen(path, "w");
    fwrite("sh\0/mnt/SDCARD/.tmp_update/script/network/update_networking.sh\0check\0", 1, 70, f);
    fclose(f);
    snprintf(path, sizeof(path), "%s/self", d);
    mkdir(path, 0755);
    ASSERT_TRUE(wifiWatch_scriptRunning(d, "update_networking.sh"));
    ASSERT_FALSE(wifiWatch_scriptRunning(d, "wifi_power_save.sh"));
    snprintf(path, sizeof(path), "%s/42/cmdline", d);
    put(path, "keymon");
    ASSERT_FALSE(wifiWatch_scriptRunning(d, "update_networking.sh"));
}

// Runs keymon's loop with a fake clock: Wi-Fi turned on by a key at 10 s,
// the address at 14.2 s. Returns when the network check starts.
static uint32_t started_at(uint32_t t0, uint32_t address_after, uint32_t until)
{
    WifiWatch w = {0};
    WifiSoon s = {0};
    wifiSoon_key(&s, t0);
    for (uint32_t t = t0; t - t0 < until; t += 10) {
        if (wifiSoon_waitMs(&s, t) != 0)
            continue;
        bool due = wifiWatch_due(&w, 1, true, t - t0 >= address_after);
        wifiSoon_looked(&s, wifiWatch_pending(&w, 1), t);
        if (due)
            return t - t0;
    }
    return 0;
}

// evalalave, 4.6.1: the HTTP server came up only after opening Tweaks. The
// 15 s tick found Wi-Fi on too late to look automatic.
TEST(services_start_within_a_second_of_the_address)
{
    uint32_t at = started_at(10000, 4200, 60000);
    ASSERT_TRUE(at >= 4200 && at <= 5200);
    // the clock's 32 bits running out in the middle
    at = started_at(0xFFFFFFFFu - 2000, 4200, 60000);
    ASSERT_TRUE(at >= 4200 && at <= 5200);
}

TEST(one_look_a_second_after_the_last_key)
{
    WifiSoon s = {0};
    ASSERT_EQ(wifiSoon_waitMs(&s, 500), -1);
    wifiSoon_key(&s, 1000);
    ASSERT_EQ(wifiSoon_waitMs(&s, 1100), 900);
    wifiSoon_key(&s, 1900); // released: the second starts again
    ASSERT_EQ(wifiSoon_waitMs(&s, 2000), 900);
    ASSERT_EQ(wifiSoon_waitMs(&s, 2900), 0);
    wifiSoon_looked(&s, false, 2900); // nothing changed: no more looks
    ASSERT_EQ(wifiSoon_waitMs(&s, 3000), -1);
    // the 15 s tick just after a key does not take its look away
    wifiSoon_key(&s, 5000);
    wifiSoon_looked(&s, false, 5100);
    ASSERT_EQ(wifiSoon_waitMs(&s, 5100), 900);
}

TEST(no_network_stops_after_a_minute)
{
    WifiWatch w = {0};
    WifiSoon s = {0};
    int looks = 0;
    wifiSoon_key(&s, 0);
    for (uint32_t t = 0; t < 300000; t += 10)
        if (wifiSoon_waitMs(&s, t) == 0) {
            looks++;
            wifiWatch_due(&w, 1, true, false);
            wifiSoon_looked(&s, wifiWatch_pending(&w, 1), t);
        }
    ASSERT_TRUE(looks >= 59 && looks <= 62);
    ASSERT_TRUE(wifiWatch_due(&w, 1, true, true)); // the tick still finds it
}

TEST(address_of_an_interface)
{
    ASSERT_TRUE(wifiWatch_hasAddress("lo"));
    ASSERT_FALSE(wifiWatch_hasAddress("nosuchif0"));
}

int main(void)
{
    if (!mkdtemp(tmpdir))
        return 1;
    printf("\n=== wifi_menu_watch.h Unit Tests ===\n\n");
    RUN_TEST(parse_values);
    RUN_TEST(on_in_menu_after_boot_with_wifi_off);
    RUN_TEST(waits_for_wlan0);
    RUN_TEST(already_on_at_start_does_nothing);
    RUN_TEST(off_then_on_again);
    RUN_TEST(change_outside_menu_is_left_to_runtime);
    RUN_TEST(unreadable_keeps_last_value);
    RUN_TEST(read_sees_a_save_with_the_same_mtime);
    RUN_TEST(read_failure_is_not_remembered);
    RUN_TEST(script_running_matches_any_argument);
    RUN_TEST(services_start_within_a_second_of_the_address);
    RUN_TEST(one_look_a_second_after_the_last_key);
    RUN_TEST(no_network_stops_after_a_minute);
    RUN_TEST(address_of_an_interface);
    char cmd[128];
    snprintf(cmd, sizeof(cmd), "rm -rf %s", tmpdir);
    if (system(cmd) != 0)
        return 1;
    TEST_REPORT();
    return test_failures;
}
