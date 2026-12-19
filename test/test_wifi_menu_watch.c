/**
 * @file test_wifi_menu_watch.c
 * @brief Tests for src/keymon/wifi_menu_watch.h (production header)
 *
 * After a boot with Wi-Fi off, Wi-Fi turned on from Open MainUI's menu left
 * SSH, HTTP and FTP off until MainUI exited. keymon must start the network
 * check when Wi-Fi goes from off to on in the menu, once wlan0 exists.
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

int main(void)
{
    printf("\n=== wifi_menu_watch.h Unit Tests ===\n\n");
    RUN_TEST(parse_values);
    RUN_TEST(on_in_menu_after_boot_with_wifi_off);
    RUN_TEST(waits_for_wlan0);
    RUN_TEST(already_on_at_start_does_nothing);
    RUN_TEST(off_then_on_again);
    RUN_TEST(change_outside_menu_is_left_to_runtime);
    RUN_TEST(unreadable_keeps_last_value);
    TEST_REPORT();
    return test_failures;
}
