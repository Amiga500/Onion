/**
 * @file test_service_use.c
 * @brief Wi-Fi power save is off only while somebody uses a network service
 *
 * Runs serviceUse_connected and serviceUse_decide from keymon/service_use.h:
 * with SSH or a file server only switched on, the radio stayed awake and a
 * Mini Plus drew 457 mA in the menu instead of 404.
 *
 * Build and run: make -f Makefile.unit test_service_use
 */
#include "onion_test.h"

#include "../src/keymon/service_use.h"

#define HEAD "  sl  local_address rem_address   st tx_queue rx_queue tr tm->when retrnsmt   uid  timeout inode\n"
#define ROW(local, remote, state) \
    "   0: " local " " remote " " state " 00000000:00000000 00:00000000 00000000     0        0 1234 1\n"

TEST(services_that_only_wait)
{
    ASSERT_FALSE(serviceUse_connected(HEAD));
    ASSERT_FALSE(serviceUse_connected(HEAD ROW("00000000:0016", "00000000:0000", "0A")
                                          ROW("00000000:0015", "00000000:0000", "0A")));
    ASSERT_FALSE(serviceUse_connected(""));
    ASSERT_FALSE(serviceUse_connected(NULL));
}

TEST(somebody_connected_to_each_service)
{
    ASSERT_TRUE(serviceUse_connected(HEAD ROW("00000000:0016", "00000000:0000", "0A")
                                         ROW("D801010A:0016", "E501010A:C350", "01")));
    ASSERT_TRUE(serviceUse_connected(HEAD ROW("D801010A:0015", "E501010A:C350", "01")));
    ASSERT_TRUE(serviceUse_connected(HEAD ROW("D801010A:0017", "E501010A:C350", "01")));
    ASSERT_TRUE(serviceUse_connected(HEAD ROW("D801010A:0050", "E501010A:C350", "01")));
    ASSERT_TRUE(serviceUse_connected(HEAD ROW("D801010A:008B", "E501010A:C350", "01")));
    ASSERT_TRUE(serviceUse_connected(HEAD ROW("D801010A:01BD", "E501010A:C350", "01")));
}

TEST(one_just_closed_counts)
{
    ASSERT_TRUE(serviceUse_connected(HEAD ROW("D801010A:0050", "E501010A:C350", "06")));
}

TEST(other_connections_do_not)
{
    /* the console downloading, Syncthing, the console to itself */
    ASSERT_FALSE(serviceUse_connected(HEAD ROW("D801010A:C350", "08080808:01BB", "01")));
    ASSERT_FALSE(serviceUse_connected(HEAD ROW("D801010A:C350", "08080808:0050", "01")));
    ASSERT_FALSE(serviceUse_connected(HEAD ROW("D801010A:55F0", "E501010A:C350", "01")));
    ASSERT_FALSE(serviceUse_connected(HEAD ROW("0100007F:0050", "0100007F:C350", "01")));
}

TEST(begins_at_once_and_only_once)
{
    int idle = 0;
    ASSERT_EQ(serviceUse_decide(true, false, true, &idle), SERVICE_USE_BEGIN);
    ASSERT_EQ(serviceUse_decide(true, true, true, &idle), SERVICE_USE_NOTHING);
    ASSERT_EQ(serviceUse_decide(true, false, false, &idle), SERVICE_USE_BEGIN);
    ASSERT_EQ(serviceUse_decide(false, false, true, &idle), SERVICE_USE_NOTHING);
}

TEST(ends_after_two_minutes_without_any)
{
    int idle = 0;
    for (int i = 1; i < SERVICE_USE_IDLE_CHECKS; i++)
        ASSERT_EQ(serviceUse_decide(false, true, true, &idle), SERVICE_USE_NOTHING);
    ASSERT_EQ(serviceUse_decide(true, true, true, &idle), SERVICE_USE_NOTHING); /* back in time */
    for (int i = 1; i < SERVICE_USE_IDLE_CHECKS; i++)
        ASSERT_EQ(serviceUse_decide(false, true, true, &idle), SERVICE_USE_NOTHING);
    ASSERT_EQ(serviceUse_decide(false, true, true, &idle), SERVICE_USE_END);
    ASSERT_EQ(idle, 0);
}

TEST(never_ends_in_a_game)
{
    int idle = 0;
    for (int i = 0; i < 100; i++)
        ASSERT_EQ(serviceUse_decide(false, true, false, &idle), SERVICE_USE_NOTHING);
    ASSERT_EQ(serviceUse_decide(false, true, true, &idle), SERVICE_USE_END);
}

int main(void)
{
    RUN_TEST(services_that_only_wait);
    RUN_TEST(somebody_connected_to_each_service);
    RUN_TEST(one_just_closed_counts);
    RUN_TEST(other_connections_do_not);
    RUN_TEST(begins_at_once_and_only_once);
    RUN_TEST(ends_after_two_minutes_without_any);
    RUN_TEST(never_ends_in_a_game);
    TEST_REPORT();
    return test_failures;
}
