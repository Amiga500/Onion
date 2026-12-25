/**
 * @file test_battery_saver_auto.c
 * @brief Tweaks > System > "Battery saver at": when keymon turns the battery
 *        saver on and off, and when Wi-Fi goes (src/keymon/battery_saver_auto.h).
 *
 * The checks of RetroArch run on a /proc and settings made here.
 *
 * Build and run: make -f Makefile.unit test_battery_saver_auto
 */

#include "onion_test.h"
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "../src/keymon/battery_saver_auto.h"

#define DIR_ "/tmp/onion_test_battery_saver_auto"
#define PROC DIR_ "/proc"
#define CFG DIR_ "/retroarch.cfg"
#define OVERRIDES DIR_ "/config"
#define NONE -1

/* ---- on and off ---- */

TEST(turns_on_at_the_level)
{
    ASSERT_EQ(batterySaverAuto_decide(15, 16, false, false, false, NONE, false), SAVER_AUTO_NOTHING);
    ASSERT_EQ(batterySaverAuto_decide(15, 15, false, false, false, NONE, false), SAVER_AUTO_TURN_ON);
    ASSERT_EQ(batterySaverAuto_decide(15, 3, false, false, false, NONE, false), SAVER_AUTO_TURN_ON);
    ASSERT_EQ(batterySaverAuto_decide(15, 0, false, false, false, NONE, false), SAVER_AUTO_TURN_ON);
}

TEST(off_by_default_and_without_a_level)
{
    ASSERT_EQ(batterySaverAuto_decide(0, 1, false, false, false, NONE, false), SAVER_AUTO_NOTHING);
    ASSERT_EQ(batterySaverAuto_decide(15, -1, false, false, false, NONE, false), SAVER_AUTO_NOTHING);
}

TEST(never_on_the_charger)
{
    ASSERT_EQ(batterySaverAuto_decide(15, 5, true, false, false, NONE, false), SAVER_AUTO_NOTHING);
    ASSERT_EQ(batterySaverAuto_decide(15, -1, true, false, false, NONE, false), SAVER_AUTO_NOTHING);
}

/* Turned off by hand, it stays off until the battery is charged. */
TEST(once_per_discharge)
{
    ASSERT_EQ(batterySaverAuto_decide(15, 14, false, true, true, 15, false), SAVER_AUTO_NOTHING);
    ASSERT_EQ(batterySaverAuto_decide(15, 12, false, false, false, 15, false), SAVER_AUTO_NOTHING);
    ASSERT_EQ(batterySaverAuto_decide(30, 12, false, false, false, 15, false), SAVER_AUTO_NOTHING);
    ASSERT_EQ(batterySaverAuto_decide(15, 12, false, false, false, NONE, false), SAVER_AUTO_TURN_ON);
}

/* On by hand when the level is reached: left as it is, and it stays on. */
TEST(on_by_hand_is_left_alone)
{
    ASSERT_EQ(batterySaverAuto_decide(15, 15, false, true, false, NONE, false), SAVER_AUTO_SPEND);
    ASSERT_EQ(batterySaverAuto_decide(15, 14, false, true, false, 15, false), SAVER_AUTO_NOTHING);
    ASSERT_EQ(batterySaverAuto_decide(15, 14, true, true, false, 15, true), SAVER_AUTO_NOTHING);
    ASSERT_EQ(batterySaverAuto_decide(15, 14, true, true, false, NONE, false), SAVER_AUTO_NOTHING);
}

TEST(the_charger_gives_everything_back)
{
    ASSERT_EQ(batterySaverAuto_decide(15, 14, true, true, true, 15, false), SAVER_AUTO_TURN_OFF);
    /* the Mini has no level while it charges */
    ASSERT_EQ(batterySaverAuto_decide(15, -1, true, true, true, 15, false), SAVER_AUTO_TURN_OFF);
    /* the option turned off meanwhile */
    ASSERT_EQ(batterySaverAuto_decide(0, 14, true, true, true, 15, false), SAVER_AUTO_TURN_OFF);
    /* what was spent was lost: it is still given back */
    ASSERT_EQ(batterySaverAuto_decide(15, 14, true, true, true, NONE, false), SAVER_AUTO_TURN_OFF);
}

/* A new discharge: the charger was seen, and the level read once unplugged is
 * a few points above the one chosen. */
TEST(a_short_charge_is_not_a_new_discharge)
{
    /* on the charger nothing is decided, whatever the level (none on the Mini) */
    ASSERT_EQ(batterySaverAuto_decide(15, 12, true, false, false, 15, true), SAVER_AUTO_NOTHING);
    ASSERT_EQ(batterySaverAuto_decide(15, 90, true, false, false, 15, true), SAVER_AUTO_NOTHING);
    ASSERT_EQ(batterySaverAuto_decide(15, -1, true, false, false, 15, true), SAVER_AUTO_NOTHING);
    /* unplugged, the level not read yet */
    ASSERT_EQ(batterySaverAuto_decide(15, -1, false, false, false, 15, true), SAVER_AUTO_NOTHING);
    ASSERT_EQ(batterySaverAuto_decide(15, 13, false, false, false, 15, true), SAVER_AUTO_NOTHING);
    ASSERT_EQ(batterySaverAuto_decide(15, 19, false, false, false, 15, true), SAVER_AUTO_NOTHING);
    ASSERT_EQ(batterySaverAuto_decide(15, 20, false, false, false, 15, true), SAVER_AUTO_REARM);
    ASSERT_EQ(batterySaverAuto_decide(15, 20, false, true, false, 15, true), SAVER_AUTO_REARM);
    /* the same level without a charger: the Mini's voltage only */
    ASSERT_EQ(batterySaverAuto_decide(15, 20, false, false, false, 15, false), SAVER_AUTO_NOTHING);
    /* the level chosen now counts, not the one it acted at */
    ASSERT_EQ(batterySaverAuto_decide(30, 34, false, false, false, 5, true), SAVER_AUTO_NOTHING);
    ASSERT_EQ(batterySaverAuto_decide(30, 34, false, false, false, 5, false), SAVER_AUTO_NOTHING);
    ASSERT_EQ(batterySaverAuto_decide(30, 35, false, false, false, 5, true), SAVER_AUTO_REARM);
    /* unplugged before it could be turned off: still given back */
    ASSERT_EQ(batterySaverAuto_decide(15, 20, false, true, true, 15, true), SAVER_AUTO_TURN_OFF);
    ASSERT_EQ(batterySaverAuto_decide(15, 14, false, true, true, 15, true), SAVER_AUTO_NOTHING);
}

/* keymon's checks one after the other, as battery_saver_check() does them */
typedef struct {
    bool on, by_itself, charger_seen;
    int spent_at;
} Saver;

static bool check_at(Saver *s, int level, bool charging)
{
    s->charger_seen = batterySaverAuto_chargerSeen(s->charger_seen, charging, s->spent_at);
    switch (batterySaverAuto_decide(15, level, charging, s->on, s->by_itself, s->spent_at, s->charger_seen)) {
    case SAVER_AUTO_TURN_ON:
        s->on = s->by_itself = true;
        s->spent_at = level;
        break;
    case SAVER_AUTO_SPEND:
        s->spent_at = level;
        break;
    case SAVER_AUTO_TURN_OFF:
        s->on = s->by_itself = false;
        s->spent_at = NONE;
        break;
    case SAVER_AUTO_REARM:
        s->spent_at = NONE;
        break;
    default:
        break;
    }
    return s->on;
}

TEST(off_by_hand_then_a_short_charge)
{
    Saver s = {false, false, false, NONE};
    ASSERT_TRUE(check_at(&s, 15, false));
    s.on = s.by_itself = false; /* by hand */
    ASSERT_FALSE(check_at(&s, 14, false));
    ASSERT_FALSE(check_at(&s, -1, true));
    ASSERT_FALSE(check_at(&s, -1, false));
    ASSERT_FALSE(check_at(&s, 16, false));
    ASSERT_FALSE(check_at(&s, 15, false));
    ASSERT_FALSE(check_at(&s, 10, false));
    /* charged for real, the level read a little after it was unplugged */
    ASSERT_FALSE(check_at(&s, -1, true));
    ASSERT_FALSE(check_at(&s, -1, false));
    ASSERT_FALSE(check_at(&s, 25, false));
    ASSERT_FALSE(check_at(&s, 16, false));
    ASSERT_TRUE(check_at(&s, 15, false));
    /* that charge is not remembered in the new discharge */
    s.on = s.by_itself = false;
    ASSERT_FALSE(check_at(&s, 14, false));
    ASSERT_FALSE(s.charger_seen);
}

/* Nobody turned it off by hand: unplugged still at the level, on again. */
TEST(off_by_the_charger_then_unplugged)
{
    Saver s = {false, false, false, NONE};
    ASSERT_TRUE(check_at(&s, 14, false));
    ASSERT_FALSE(check_at(&s, 14, true));
    ASSERT_FALSE(check_at(&s, 15, true));
    ASSERT_TRUE(check_at(&s, 15, false));
}

/* Charged with the console off: the level says so, a small step does not. */
TEST(charged_while_it_was_off)
{
    ASSERT_EQ(batterySaverAuto_decide(15, 34, false, true, true, 15, false), SAVER_AUTO_NOTHING);
    ASSERT_EQ(batterySaverAuto_decide(15, 35, false, true, true, 15, false), SAVER_AUTO_TURN_OFF);
    ASSERT_EQ(batterySaverAuto_decide(15, 90, false, false, false, 15, false), SAVER_AUTO_REARM);
    ASSERT_EQ(batterySaverAuto_decide(15, -1, false, true, true, 15, false), SAVER_AUTO_NOTHING);
    /* charged, but not above the level: it stays on, not off and on again */
    ASSERT_EQ(batterySaverAuto_decide(30, 25, false, true, true, 5, false), SAVER_AUTO_NOTHING);
}

/* ---- Wi-Fi ---- */

TEST(wifi_in_the_menu_waits_for_transfers)
{
    ASSERT_EQ(batterySaverAuto_wifi(MODE_MAIN_UI, false, false, false), SAVER_WIFI_NOW);
    ASSERT_EQ(batterySaverAuto_wifi(MODE_MAIN_UI, false, false, true), SAVER_WIFI_WAIT);
}

/* The network services are stopped: only the game can be using it. */
TEST(wifi_in_a_game)
{
    ASSERT_EQ(batterySaverAuto_wifi(MODE_GAME, true, false, false), SAVER_WIFI_NOW);
    ASSERT_EQ(batterySaverAuto_wifi(MODE_GAME, true, true, false), SAVER_WIFI_ON_CLOSE);
    ASSERT_EQ(batterySaverAuto_wifi(MODE_GAME, true, false, true), SAVER_WIFI_ON_CLOSE);
    /* not RetroArch: nothing is known about it */
    ASSERT_EQ(batterySaverAuto_wifi(MODE_DRASTIC, true, false, false), SAVER_WIFI_ON_CLOSE);
    ASSERT_EQ(batterySaverAuto_wifi(MODE_APPS, true, false, false), SAVER_WIFI_ON_CLOSE);
}

/* "Keep services alive", or an app: somebody may be connected. */
TEST(wifi_with_the_services_running)
{
    ASSERT_EQ(batterySaverAuto_wifi(MODE_GAME, false, false, false), SAVER_WIFI_WAIT);
    ASSERT_EQ(batterySaverAuto_wifi(MODE_APPS, false, false, false), SAVER_WIFI_WAIT);
    ASSERT_EQ(batterySaverAuto_wifi(MODE_DRASTIC, false, false, false), SAVER_WIFI_WAIT);
    ASSERT_EQ(batterySaverAuto_wifi(MODE_SWITCHER, true, false, false), SAVER_WIFI_WAIT);
}

/* ---- is RetroArch using it? ---- */

static void put(const char *path, const char *text, size_t len)
{
    FILE *fp = fopen(path, "w");
    fwrite(text, 1, len, fp);
    fclose(fp);
}
#define PUT(path, text) put(path, text, sizeof(text) - 1)

static void fresh(void)
{
    if (system("rm -rf " DIR_) != 0)
        exit(1);
    mkdir(DIR_, 0700);
    mkdir(PROC, 0700);
    mkdir(PROC "/net", 0700);
    mkdir(PROC "/42", 0700);
    mkdir(PROC "/42/fd", 0700);
    mkdir(OVERRIDES, 0700);
}

TEST(netplay_is_seen_from_the_command_line)
{
    fresh();
    PUT(PROC "/42/cmdline", "./retroarch\0-v\0-L\0core.so\0game.gb\0");
    ASSERT_FALSE(batterySaverAuto_netplayStarted(PROC, 42));
    PUT(PROC "/42/cmdline", "./retroarch\0--appendconfig=./.retroarch/netplay_override.cfg\0-H\0");
    ASSERT_TRUE(batterySaverAuto_netplayStarted(PROC, 42));
    PUT(PROC "/42/cmdline", "./retroarch\0--appendconfig=./.retroarch/easynetplay_override.cfg\0-C\0""10.0.0.1\0");
    ASSERT_TRUE(batterySaverAuto_netplayStarted(PROC, 42));
    ASSERT_TRUE(batterySaverAuto_netplayStarted(PROC, 43)); /* gone */
    PUT(PROC "/42/cmdline", "");
    ASSERT_TRUE(batterySaverAuto_netplayStarted(PROC, 42));
}

#define TCP_HEADER "  sl  local_address rem_address   st tx_queue rx_queue tr tm->when retrnsmt   uid  timeout inode\n"
#define TCP_LISTEN "   0: 00000000:D88B 00000000:0000 0A 00000000:00000000 00:00000000 00000000     0        0 5151 1 c3a1 100 0 0 10 0\n"
#define TCP_ORPHAN "   1: 0F01A8C0:0016 0201A8C0:C001 06 00000000:00000000 03:00001770 00000000     0        0 0 3 c3a2\n"

TEST(a_tcp_socket_of_the_game)
{
    fresh();
    symlink("/dev/fb0", PROC "/42/fd/3");
    symlink("socket:[6161]", PROC "/42/fd/4"); /* UDP: not in net/tcp */
    PUT(PROC "/net/tcp", TCP_HEADER TCP_LISTEN TCP_ORPHAN);
    ASSERT_FALSE(batterySaverAuto_hasTcp(PROC, 42)); /* another program's */
    symlink("socket:[5151]", PROC "/42/fd/5");
    ASSERT_TRUE(batterySaverAuto_hasTcp(PROC, 42));
    PUT(PROC "/net/tcp", TCP_HEADER);
    ASSERT_FALSE(batterySaverAuto_hasTcp(PROC, 42));
    /* cannot be told: in use */
    ASSERT_TRUE(batterySaverAuto_hasTcp(PROC, 43));
    unlink(PROC "/net/tcp");
    ASSERT_TRUE(batterySaverAuto_hasTcp(PROC, 42));
}

TEST(achievements)
{
    fresh();
    PUT(CFG, "cheevos_badges_enable = \"true\"\ncheevos_enable = \"false\"\ncheevos_username = \"x\"\n");
    ASSERT_FALSE(batterySaverAuto_cheevosOn(CFG, OVERRIDES));
    PUT(CFG, "cheevos_enable = \"true\"\n");
    ASSERT_TRUE(batterySaverAuto_cheevosOn(CFG, OVERRIDES));
    PUT(CFG, "video_driver = \"sdl\"\n");
    ASSERT_FALSE(batterySaverAuto_cheevosOn(CFG, OVERRIDES));

    mkdir(OVERRIDES "/Gambatte", 0700);
    PUT(OVERRIDES "/Gambatte/Gambatte.opt", "cheevos_enable = \"true\"\n"); /* core options */
    PUT(OVERRIDES "/Gambatte/GB.cfg", "cheevos_enable = \"false\"\n");
    ASSERT_FALSE(batterySaverAuto_cheevosOn(CFG, OVERRIDES));
    PUT(OVERRIDES "/Gambatte/Tetris.cfg", "video_smooth = \"false\"\n  cheevos_enable=\"true\"\n");
    ASSERT_TRUE(batterySaverAuto_cheevosOn(CFG, OVERRIDES));
}

TEST(achievements_that_cannot_be_read)
{
    fresh();
    ASSERT_TRUE(batterySaverAuto_cheevosOn(CFG, OVERRIDES)); /* no retroarch.cfg */
    PUT(CFG, "cheevos_enable = \"false\"\n");
    ASSERT_FALSE(batterySaverAuto_cheevosOn(CFG, DIR_ "/none")); /* no overrides at all */
    ASSERT_TRUE(batterySaverAuto_cheevosOn(CFG, CFG));           /* not a folder */
}

int main(void)
{
    printf("\n=== Battery saver by itself Unit Tests ===\n\n");
    RUN_TEST(turns_on_at_the_level);
    RUN_TEST(off_by_default_and_without_a_level);
    RUN_TEST(never_on_the_charger);
    RUN_TEST(once_per_discharge);
    RUN_TEST(on_by_hand_is_left_alone);
    RUN_TEST(the_charger_gives_everything_back);
    RUN_TEST(a_short_charge_is_not_a_new_discharge);
    RUN_TEST(off_by_hand_then_a_short_charge);
    RUN_TEST(off_by_the_charger_then_unplugged);
    RUN_TEST(charged_while_it_was_off);
    RUN_TEST(wifi_in_the_menu_waits_for_transfers);
    RUN_TEST(wifi_in_a_game);
    RUN_TEST(wifi_with_the_services_running);
    RUN_TEST(netplay_is_seen_from_the_command_line);
    RUN_TEST(a_tcp_socket_of_the_game);
    RUN_TEST(achievements);
    RUN_TEST(achievements_that_cannot_be_read);
    if (system("rm -rf " DIR_) != 0)
        return 1;
    TEST_REPORT();
    return test_failures;
}
