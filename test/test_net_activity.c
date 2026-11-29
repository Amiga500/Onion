/**
 * @file test_net_activity.c
 * @brief A Wi-Fi transfer keeps the sleep timer from cutting it
 *
 * Runs netActivity_bytes and netActivity_busy from keymon/net_activity.h:
 * keymon counts the sleep timer from now while more than 256 KB go over
 * Wi-Fi between its checks (FTP, HTTP, Samba, Syncthing transfers were
 * cut with nobody touching the console).
 *
 * Build and run: make -f Makefile.unit test_net_activity
 */
#include "onion_test.h"

#include "../src/keymon/net_activity.h"

/* As read on a Mini Plus */
static const char *DEV =
    "Inter-|   Receive                                                |  Transmit\n"
    " face |bytes    packets errs drop fifo frame compressed multicast|bytes    packets errs drop fifo colls carrier compressed\n"
    "    lo:       0       0    0    0    0     0          0         0        0       0    0    0    0     0       0          0\n"
    " wlan1:       0       0    0    0    0     0          0         0        0       0    0    0    0     0       0          0\n"
    " wlan0: 5553652   21212    0 1094    0     0          0         0 49502977   33339    0    0    0     0       0          0\n";

TEST(received_plus_sent)
{
    ASSERT_TRUE(netActivity_bytes(DEV, "wlan0") == 5553652LL + 49502977LL);
    ASSERT_TRUE(netActivity_bytes(DEV, "wlan1") == 0);
    ASSERT_TRUE(netActivity_bytes(DEV, "lo") == 0);
}

TEST(no_interface_or_text)
{
    ASSERT_TRUE(netActivity_bytes(DEV, "eth0") == -1);
    ASSERT_TRUE(netActivity_bytes(DEV, "wlan") == -1); /* not a prefix match */
    ASSERT_TRUE(netActivity_bytes(NULL, "wlan0") == -1);
    ASSERT_TRUE(netActivity_bytes("", "wlan0") == -1);
    ASSERT_TRUE(netActivity_bytes(" wlan0: broken\n", "wlan0") == -1);
}

TEST(idle_wifi_is_not_a_transfer)
{
    /* measured: about 3 KB in 15 s with an SSH session open */
    ASSERT_TRUE(!netActivity_busy(55056629LL, 55059540LL));
    ASSERT_TRUE(!netActivity_busy(1000, 1000 + 256 * 1024 - 1));
}

TEST(a_transfer_is)
{
    ASSERT_TRUE(netActivity_busy(1000, 1000 + 256 * 1024));
    ASSERT_TRUE(netActivity_busy(0, 20LL * 1024 * 1024)); /* 20 MB in 15 s */
}

TEST(no_reading_or_counters_back)
{
    ASSERT_TRUE(!netActivity_busy(-1, 5000000));
    ASSERT_TRUE(!netActivity_busy(5000000, -1));
    ASSERT_TRUE(!netActivity_busy(5000000, 100)); /* Wi-Fi came up again */
}

int main(void)
{
    RUN_TEST(received_plus_sent);
    RUN_TEST(no_interface_or_text);
    RUN_TEST(idle_wifi_is_not_a_transfer);
    RUN_TEST(a_transfer_is);
    RUN_TEST(no_reading_or_counters_back);
    TEST_REPORT();
    return test_failures;
}
