/**
 * @file test_formatters.c
 * @brief Unit tests for tweaks/formatters.h formatting functions
 *
 * Tests the pure formatting functions used by the Tweaks UI:
 * timezone display, time display, time→ID conversion, battery
 * warning/exit thresholds, font family/size labels, fast forward,
 * position offset, meter width, and time skip formatting.
 *
 * Build and run: make -f Makefile.unit test_formatters
 */

#include "onion_test.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Production code: tweaks/formatters_basic.h, on real ListItems (list.h
 * with the same lang.h prelude as test_list: the formatters do not use
 * language strings). */
#define SYSTEM_LANG_H__
typedef int lang_hash;
static char **lang_list = NULL;
#ifndef LANG_MAX
#define LANG_MAX 400
#endif

#include "../src/tweaks/formatters_basic.h"

void SDL_FreeSurface(SDL_Surface *surface) { (void)surface; }

typedef ListItem TestListItem;

/* ---- Helpers ---- */

static TestListItem make_item(int value)
{
    TestListItem item;
    memset(&item, 0, sizeof(item));
    item.value = value;
    return item;
}

/* ==== Tests: formatter_timezone ==== */

TEST(tz_utc_zero) {
    /* value=24 → (24/2)-12 = 0.0 → "UTC" */
    TestListItem item = make_item(24);
    char out[STR_MAX] = {0};
    formatter_timezone(&item, out);
    ASSERT_STREQ(out, "UTC");
}

TEST(tz_positive_whole) {
    /* value=30 → (30/2)-12 = 3.0 → "UTC+03:00" */
    TestListItem item = make_item(30);
    char out[STR_MAX] = {0};
    formatter_timezone(&item, out);
    ASSERT_STREQ(out, "UTC+03:00");
}

TEST(tz_negative_whole) {
    /* value=14 → (14/2)-12 = -5.0 → "UTC-05:00" */
    TestListItem item = make_item(14);
    char out[STR_MAX] = {0};
    formatter_timezone(&item, out);
    ASSERT_STREQ(out, "UTC-05:00");
}

TEST(tz_positive_half) {
    /* value=35 → (35/2)-12 = 5.5 → "UTC+05:30" (India) */
    TestListItem item = make_item(35);
    char out[STR_MAX] = {0};
    formatter_timezone(&item, out);
    ASSERT_STREQ(out, "UTC+05:30");
}

TEST(tz_negative_half) {
    /* value=17 → (17/2)-12 = -3.5 → "UTC-03:30" (Newfoundland) */
    TestListItem item = make_item(17);
    char out[STR_MAX] = {0};
    formatter_timezone(&item, out);
    ASSERT_STREQ(out, "UTC-03:30");
}

TEST(tz_utc_minus_12) {
    /* value=0 → (0/2)-12 = -12.0 → "UTC-12:00" */
    TestListItem item = make_item(0);
    char out[STR_MAX] = {0};
    formatter_timezone(&item, out);
    ASSERT_STREQ(out, "UTC-12:00");
}

TEST(tz_utc_plus_12) {
    /* value=48 → (48/2)-12 = 12.0 → "UTC+12:00" */
    TestListItem item = make_item(48);
    char out[STR_MAX] = {0};
    formatter_timezone(&item, out);
    ASSERT_STREQ(out, "UTC+12:00");
}

/* ==== Tests: formatter_Time ==== */

TEST(time_midnight) {
    TestListItem item = make_item(0);
    char out[STR_MAX] = {0};
    formatter_Time(&item, out);
    ASSERT_STREQ(out, "00:00");
}

TEST(time_one_am) {
    /* value=4 → 4/4=1h, 4%4=0 → "01:00" */
    TestListItem item = make_item(4);
    char out[STR_MAX] = {0};
    formatter_Time(&item, out);
    ASSERT_STREQ(out, "01:00");
}

TEST(time_quarter_past) {
    /* value=5 → 5/4=1h, 5%4=1 → "01:15" */
    TestListItem item = make_item(5);
    char out[STR_MAX] = {0};
    formatter_Time(&item, out);
    ASSERT_STREQ(out, "01:15");
}

TEST(time_half_past) {
    /* value=6 → 6/4=1h, 6%4=2 → "01:30" */
    TestListItem item = make_item(6);
    char out[STR_MAX] = {0};
    formatter_Time(&item, out);
    ASSERT_STREQ(out, "01:30");
}

TEST(time_quarter_to) {
    /* value=7 → 7/4=1h, 7%4=3 → "01:45" */
    TestListItem item = make_item(7);
    char out[STR_MAX] = {0};
    formatter_Time(&item, out);
    ASSERT_STREQ(out, "01:45");
}

TEST(time_2345) {
    /* value=95 → 95/4=23h, 95%4=3 → "23:45" */
    TestListItem item = make_item(95);
    char out[STR_MAX] = {0};
    formatter_Time(&item, out);
    ASSERT_STREQ(out, "23:45");
}

/* ==== Tests: formatter_timeStringToID ==== */

TEST(time_str_midnight) {
    ASSERT_EQ(formatter_timeStringToID("00:00"), 0);
}

TEST(time_str_one_am) {
    ASSERT_EQ(formatter_timeStringToID("01:00"), 4);
}

TEST(time_str_0115) {
    ASSERT_EQ(formatter_timeStringToID("01:15"), 5);
}

TEST(time_str_0130) {
    ASSERT_EQ(formatter_timeStringToID("01:30"), 6);
}

TEST(time_str_0145) {
    ASSERT_EQ(formatter_timeStringToID("01:45"), 7);
}

TEST(time_str_2345) {
    ASSERT_EQ(formatter_timeStringToID("23:45"), 95);
}

/* Malformed times read uninitialised variables before the fix. */
TEST(time_str_invalid) {
    ASSERT_EQ(formatter_timeStringToID("invalid"), 0);
    ASSERT_EQ(formatter_timeStringToID(""), 0);
    ASSERT_EQ(formatter_timeStringToID("12"), 0);
    ASSERT_EQ(formatter_timeStringToID(NULL), 0);
}

/* A time out of range (edited config) gave an index past the end of the
 * Tweaks list (v5-alpha ba86c834, not ported). */
TEST(time_str_out_of_range) {
    ASSERT_EQ(formatter_timeStringToID("25:00"), 0);
    ASSERT_EQ(formatter_timeStringToID("24:00"), 0);
    ASSERT_EQ(formatter_timeStringToID("12:60"), 0);
    ASSERT_EQ(formatter_timeStringToID("-1:00"), 0);
}

TEST(time_str_roundtrip) {
    /* Format then parse should give back the same ID */
    for (int id = 0; id < 96; id++) {
        TestListItem item = make_item(id);
        char out[STR_MAX];
        formatter_Time(&item, out);
        int result = formatter_timeStringToID(out);
        ASSERT_EQ(result, id);
    }
}

/* ==== Tests: formatter_battWarn ==== */

TEST(batt_warn_off) {
    TestListItem item = make_item(0);
    char out[STR_MAX] = {0};
    formatter_battWarn(&item, out);
    ASSERT_STREQ(out, "Off");
}

TEST(batt_warn_5_percent) {
    TestListItem item = make_item(1);
    char out[STR_MAX] = {0};
    formatter_battWarn(&item, out);
    ASSERT_STREQ(out, "< 5%");
}

TEST(batt_warn_20_percent) {
    TestListItem item = make_item(4);
    char out[STR_MAX] = {0};
    formatter_battWarn(&item, out);
    ASSERT_STREQ(out, "< 20%");
}

/* ==== Tests: formatter_battExit ==== */

TEST(batt_exit_off) {
    TestListItem item = make_item(0);
    char out[STR_MAX] = {0};
    formatter_battExit(&item, out);
    ASSERT_STREQ(out, "Off");
}

TEST(batt_exit_1_percent) {
    TestListItem item = make_item(1);
    char out[STR_MAX] = {0};
    formatter_battExit(&item, out);
    ASSERT_STREQ(out, "< 1%");
}

TEST(batt_exit_10_percent) {
    // Index 6: after 1-5 %, the levels go on with 10, 15 and 20 %
    TestListItem item = make_item(6);
    char out[STR_MAX] = {0};
    formatter_battExit(&item, out);
    ASSERT_STREQ(out, "< 10%");
}

TEST(batt_exit_levels_up_to_20_percent) {
    char out[STR_MAX] = {0};
    TestListItem item = make_item(BATTERY_EXIT_LEVEL_COUNT - 1);
    formatter_battExit(&item, out);
    ASSERT_STREQ(out, "< 20%");
    // the stored value is the percentage: 1-5 keep their index
    for (int pct = 0; pct <= 5; pct++)
        ASSERT_EQ(battery_exitLevelIndex(pct), pct);
    ASSERT_EQ(battery_exitLevelIndex(10), 6);
    ASSERT_EQ(battery_exitLevelIndex(15), 7);
    ASSERT_EQ(battery_exitLevelIndex(20), 8);
    ASSERT_EQ(battery_exitLevelIndex(7), 5);   // hand-edited: the level under it
    ASSERT_EQ(battery_exitLevelIndex(99), 8);
    for (int i = 0; i < BATTERY_EXIT_LEVEL_COUNT; i++)
        ASSERT_EQ(battery_exitLevelIndex(battery_exitLevelPercent(i)), i);
    ASSERT_EQ(battery_exitLevelPercent(99), 20);
}

/* "Battery saver at": Off, 10 to 30 %, never at or under "Save and quit at". */
TEST(battery_saver_levels)
{
    const int percents[] = {0, 10, 15, 20, 25, 30};
    ASSERT_EQ(BATTERY_SAVER_LEVEL_COUNT, 6);
    for (int i = 0; i < BATTERY_SAVER_LEVEL_COUNT; i++) {
        ASSERT_EQ(battery_saverLevelPercent(i), percents[i]);
        ASSERT_EQ(battery_saverLevelIndex(percents[i]), i);
    }
    ASSERT_EQ(battery_saverLevelPercent(-1), 0);
    ASSERT_EQ(battery_saverLevelPercent(6), 0);
    ASSERT_EQ(battery_saverLevelIndex(5), 1); // hand-edited: not Off
    ASSERT_EQ(battery_saverLevelIndex(99), 5);

    ASSERT_EQ(battery_saverLevelStep(0, 1, 4), 1);  // Off > 10 %
    ASSERT_EQ(battery_saverLevelStep(0, 1, 10), 2); // Off > 15 %
    ASSERT_EQ(battery_saverLevelStep(0, 1, 20), 4); // Off > 25 %
    ASSERT_EQ(battery_saverLevelStep(4, 3, 20), 0); // 25 % > Off
    ASSERT_EQ(battery_saverLevelStep(3, 2, 10), 2); // 20 % > 15 %
    ASSERT_EQ(battery_saverLevelStep(0, 5, 20), 5); // Off < 30 %
    ASSERT_EQ(battery_saverLevelStep(5, 0, 20), 0); // 30 % > Off

    char label[STR_MAX];
    ListItem item = {.value = 0};
    formatter_battSaverAt(&item, label);
    ASSERT_TRUE(strstr(label, "Off") != NULL);
    item.value = 3;
    formatter_battSaverAt(&item, label);
    ASSERT_STREQ(label, "< 20%");
}

/* ==== Tests: formatter_fontFamily ==== */

TEST(font_family_default) {
    TestListItem item = make_item(0);
    char out[STR_MAX] = {0};
    formatter_fontFamily(&item, out);
    ASSERT_STREQ(out, "Theme");
}

TEST(font_family_first) {
    TestListItem item = make_item(1);
    char out[STR_MAX] = {0};
    formatter_fontFamily(&item, out);
    ASSERT_STREQ(out, "BPreplayBold.otf");
}

TEST(font_family_last) {
    TestListItem item = make_item(5);
    char out[STR_MAX] = {0};
    formatter_fontFamily(&item, out);
    ASSERT_STREQ(out, "wqy-microhei.ttc");
}

/* ==== Tests: formatter_fontSize ==== */

TEST(font_size_default) {
    TestListItem item = make_item(0);
    char out[STR_MAX] = {0};
    formatter_fontSize(&item, out);
    ASSERT_STREQ(out, "Theme");
}

TEST(font_size_13px) {
    TestListItem item = make_item(1);
    char out[STR_MAX] = {0};
    formatter_fontSize(&item, out);
    ASSERT_STREQ(out, "13 px");
}

TEST(font_size_40px) {
    TestListItem item = make_item(5);
    char out[STR_MAX] = {0};
    formatter_fontSize(&item, out);
    ASSERT_STREQ(out, "40 px");
}

/* ==== Tests: formatter_fastForward ==== */

TEST(fast_forward_unlimited) {
    TestListItem item = make_item(0);
    char out[STR_MAX] = {0};
    formatter_fastForward(&item, out);
    ASSERT_STREQ(out, "Unlimited (default)");
}

TEST(fast_forward_2x) {
    TestListItem item = make_item(2);
    char out[STR_MAX] = {0};
    formatter_fastForward(&item, out);
    ASSERT_STREQ(out, "2.0x");
}

TEST(fast_forward_8x) {
    TestListItem item = make_item(8);
    char out[STR_MAX] = {0};
    formatter_fastForward(&item, out);
    ASSERT_STREQ(out, "8.0x");
}

/* ==== Tests: formatter_positionOffset ==== */

TEST(position_offset_default) {
    TestListItem item = make_item(0);
    char out[STR_MAX] = {0};
    formatter_positionOffset(&item, out);
    ASSERT_STREQ(out, "Theme");
}

TEST(position_offset_zero) {
    /* value=49 → 49-1-48 = 0 → "0 px" */
    TestListItem item = make_item(49);
    char out[STR_MAX] = {0};
    formatter_positionOffset(&item, out);
    ASSERT_STREQ(out, "0 px");
}

TEST(position_offset_positive) {
    /* value=59 → 59-1-48 = 10 → "10 px" */
    TestListItem item = make_item(59);
    char out[STR_MAX] = {0};
    formatter_positionOffset(&item, out);
    ASSERT_STREQ(out, "10 px");
}

TEST(position_offset_negative) {
    /* value=1 → 1-1-48 = -48 → "-48 px" */
    TestListItem item = make_item(1);
    char out[STR_MAX] = {0};
    formatter_positionOffset(&item, out);
    ASSERT_STREQ(out, "-48 px");
}

/* ==== Tests: formatter_meterWidth ==== */

TEST(meter_width_zero) {
    TestListItem item = make_item(0);
    char out[STR_MAX] = {0};
    formatter_meterWidth(&item, out);
    ASSERT_STREQ(out, "0 px");
}

TEST(meter_width_10) {
    TestListItem item = make_item(10);
    char out[STR_MAX] = {0};
    formatter_meterWidth(&item, out);
    ASSERT_STREQ(out, "10 px");
}

/* ==== Tests: formatter_timeSkip ==== */

TEST(time_skip_off) {
    TestListItem item = make_item(0);
    char out[STR_MAX] = {0};
    formatter_timeSkip(&item, out);
    ASSERT_STREQ(out, "Off");
}

TEST(time_skip_1h) {
    TestListItem item = make_item(1);
    char out[STR_MAX] = {0};
    formatter_timeSkip(&item, out);
    ASSERT_STREQ(out, "+ 1h");
}

TEST(time_skip_12h) {
    TestListItem item = make_item(12);
    char out[STR_MAX] = {0};
    formatter_timeSkip(&item, out);
    ASSERT_STREQ(out, "+ 12h");
}

/* ---- main ---- */

/* ==== Tests: "(default)" on the value a new install starts with ==== */

static void label_of(void (*formatter)(void *, char *), int value, char *out)
{
    TestListItem item = make_item(value);
    out[0] = '\0';
    formatter(&item, out);
}

TEST(default_values_are_marked) {
    char out[STR_MAX];
    label_of(formatter_timeSkip, 4, out);
    ASSERT_STREQ(out, "+ 4h (default)");
    label_of(formatter_timeSkip, 5, out);
    ASSERT_STREQ(out, "+ 5h");
    label_of(formatter_battWarn, 2, out);
    ASSERT_STREQ(out, "< 10% (default)");
    label_of(formatter_battWarn, 3, out);
    ASSERT_STREQ(out, "< 15%");
    label_of(formatter_battExit, 4, out);
    ASSERT_STREQ(out, "< 4% (default)");
    label_of(formatter_battExit, 0, out);
    ASSERT_STREQ(out, "Off");
    label_of(formatter_meterWidth, 4, out);
    ASSERT_STREQ(out, "4 px (default)");
    label_of(formatter_meterWidth, 6, out);
    ASSERT_STREQ(out, "6 px");
    label_of(formatter_fastForward, 3, out);
    ASSERT_STREQ(out, "3.0x");
    label_of(formatter_TimeOn, 80, out);
    ASSERT_STREQ(out, "20:00 (default)");
    label_of(formatter_TimeOn, 32, out);
    ASSERT_STREQ(out, "08:00");
    label_of(formatter_TimeOff, 32, out);
    ASSERT_STREQ(out, "08:00 (default)");
    label_of(formatter_TimeOff, 80, out);
    ASSERT_STREQ(out, "20:00");
    /* formatter_Time stays plain: actions.h stores what it writes. */
    label_of(formatter_Time, 80, out);
    ASSERT_STREQ(out, "20:00");
    label_of(formatter_recCountdown, 0, out);
    ASSERT_STREQ(out, "Off (default)");
    label_of(formatter_recCountdown, 3, out);
    ASSERT_STREQ(out, "3");
    label_of(formatter_vncFps, 20, out);
    ASSERT_STREQ(out, "20 fps (default)");
    label_of(formatter_vncFps, 10, out);
    ASSERT_STREQ(out, "10 fps");
}

static bool text_has(const char *path, const char *text)
{
    FILE *fp = fopen(path, "r");
    if (fp == NULL)
        return false;
    static char buf[1 << 20];
    size_t n = fread(buf, 1, sizeof(buf) - 1, fp);
    fclose(fp);
    buf[n] = '\0';
    return strstr(buf, text) != NULL;
}

/* The marked values are the ones the device really starts with. */
TEST(defaults_match_settings_and_configs) {
    const char *settings = "../src/common/system/settings.h";
    const char *cfg = "../static/configs/.tmp_update/config";
    char path[256];
    char line[64];

    ASSERT_TRUE(text_has(settings, ".time_skip = 4,"));
    ASSERT_EQ(DEFAULT_TIME_SKIP, 4);
    ASSERT_TRUE(text_has(settings, ".low_battery_warn_at = 10,"));
    ASSERT_EQ(DEFAULT_LOW_BATTERY_WARN, 10);
    ASSERT_TRUE(text_has(settings, ".low_battery_autosave_at = 4,"));
    ASSERT_EQ(DEFAULT_LOW_BATTERY_EXIT, 4);
    ASSERT_TRUE(text_has(settings, ".vibration = 2,"));
    ASSERT_TRUE(text_has("../src/tweaks/menus.h", "{\"Off\", \"Low\", \"Normal (default)\", \"High\"}"));
    ASSERT_TRUE(text_has(settings, ".blue_light_level = 0,"));
    ASSERT_TRUE(text_has("../src/tweaks/formatters.h", "\"Subtle 1/5 (default)\", \"Moderate 2/5\""));
    ASSERT_TRUE(text_has(settings, ".blue_light_time = \"" DEFAULT_BLUE_LIGHT_ON "\","));
    ASSERT_TRUE(text_has(settings, ".blue_light_time_off = \"" DEFAULT_BLUE_LIGHT_OFF "\","));
    ASSERT_TRUE(text_has(settings, ".rec_countdown = false,"));
    ASSERT_TRUE(text_has("../src/tweaks/network.h", ".vncfps = 20,"));
    ASSERT_EQ(DEFAULT_VNC_FPS, 20);

    /* Shipped files win over settings.h where they exist. */
    snprintf(path, sizeof(path), "%s/battery/warnAt", cfg);
    FILE *fp = fopen(path, "r");
    ASSERT_TRUE(fp != NULL && fgets(line, sizeof(line), fp) != NULL);
    fclose(fp);
    ASSERT_EQ(atoi(line), DEFAULT_LOW_BATTERY_WARN);
    /* batmon's own fallback, without the file */
    ASSERT_TRUE(text_has("../src/batmon/batmon.c", "warn_at = 10;"));
    snprintf(path, sizeof(path), "%s/startup/addHours", cfg);
    fp = fopen(path, "r");
    ASSERT_TRUE(fp != NULL && fgets(line, sizeof(line), fp) != NULL);
    fclose(fp);
    ASSERT_EQ(atoi(line), DEFAULT_TIME_SKIP);
    ASSERT_TRUE(text_has("../static/build/.tmp_update/runtime.sh", "hours=4\n"));
    snprintf(path, sizeof(path), "%s/display/meterWidth", cfg);
    fp = fopen(path, "r");
    ASSERT_TRUE(fp != NULL && fgets(line, sizeof(line), fp) != NULL);
    fclose(fp);
    ASSERT_EQ(atoi(line), DEFAULT_METER_WIDTH);
    ASSERT_TRUE(text_has("../src/tweaks/values.h", "int meterWidth = 4;"));
    ASSERT_TRUE(text_has("../src/common/system/osd.h", "static int meterWidth = 4;"));
    snprintf(path, sizeof(path), "%s/battery/exitAt", cfg);
    ASSERT_TRUE(fopen(path, "r") == NULL); /* none shipped: settings.h */

    /* PWM: the shipped .pwmfrequency, Tweaks without it and runtime.sh. */
    snprintf(path, sizeof(path), "%s/.pwmfrequency", cfg);
    fp = fopen(path, "r");
    ASSERT_TRUE(fp != NULL && fgets(line, sizeof(line), fp) != NULL);
    fclose(fp);
    ASSERT_EQ(atoi(line), 7);
    ASSERT_TRUE(text_has("../src/tweaks/values.h", "int pwmfrequency = 7;"));
    ASSERT_TRUE(text_has("../static/build/.tmp_update/runtime.sh", "frequency=800"));
    ASSERT_TRUE(text_has("../src/tweaks/formatters.h", "\"700 Hz\", \"800 Hz (default)\", \"900 Hz\""));

    /* Fast forward: RetroArch's shipped ratio (0: unlimited). */
    ASSERT_TRUE(text_has("../static/configs/RetroArch/.retroarch/retroarch.cfg", "fastforward_ratio = \"0.000000\""));
    ASSERT_EQ(DEFAULT_FAST_FORWARD, 0);

    /* LCD undervolt: Off without its config file. */
    ASSERT_TRUE(text_has("../src/tweaks/values.h", "if (!is_file(LCD_VOLT_CONFIG))\n        return 0;"));
    ASSERT_TRUE(text_has("../src/tweaks/menus.h", "{\"Off (default)\", \"-0.1V\""));
}

/* MENU: short, long and double press, in the menus and in game. The marked
 * ones are the shipped keymap.json's. */
TEST(menu_button_defaults_are_the_shipped_keymap)
{
    static const char *const keys[] = {"mainui_single_press", "mainui_long_press", "mainui_double_press",
                                       "ingame_single_press", "ingame_long_press", "ingame_double_press"};
    static const char *const marked[] = {"GameSwitcher (default)", "SELECT menu (default)", "Resume game (default)",
                                         "GameSwitcher (default)", "Exit to menu (default)", "Quick switch (default)"};
    for (int press = 0; press < 6; press++) {
        for (int value = 0; value < (press < 3 ? 3 : 5); value++) {
            TestListItem item = make_item(value);
            item.action_id = press;
            char out[STR_MAX], line[64];
            formatter_menuButton(&item, out);
            snprintf(line, sizeof(line), "\"%s\": %d,", keys[press], value);
            bool shipped = text_has("../static/configs/.tmp_update/config/keymap.json", line);
            ASSERT_EQ(strstr(out, " (default)") != NULL, shipped);
            if (shipped)
                ASSERT_STREQ(out, marked[press]);
        }
    }
    TestListItem item = make_item(3); /* a value menus do not have */
    char out[STR_MAX] = "x";
    formatter_menuButton(&item, out);
    ASSERT_STREQ(out, "");
}

/* The rows whose labels are written in menus.h: the marked label is the one
 * a new install starts with (settings.h, or no file in config). */
TEST(menus_mark_what_a_new_install_starts_with)
{
    const char *menus = "../src/tweaks/menus.h";
    const char *settings = "../src/common/system/settings.h";
    ASSERT_TRUE(text_has(settings, ".startup_application = 0,"));
    ASSERT_TRUE(text_has(menus, "{\"MainUI (default)\", \"GameSwitcher\","));
    ASSERT_TRUE(text_has(settings, ".startup_tab = 0,"));
    ASSERT_TRUE(text_has("../src/tweaks/formatters.h", "\"Main menu (default)\""));
    ASSERT_TRUE(text_has(settings, ".disable_standby = false,"));
    ASSERT_TRUE(text_has(menus, "{\"Standby (default)\", \"Shutdown\"}"));
    ASSERT_TRUE(text_has(settings, ".lid_close_action = 0,"));
    ASSERT_TRUE(text_has(menus, "{\"Suspend (default)\", \"Shutdown\", \"Nothing\"}"));
    ASSERT_TRUE(text_has(settings, ".mainui_footer_alt = false,"));
    ASSERT_TRUE(text_has(menus, "{\"Classic (default)\", \"B A, page left\"}"));
    /* .osdEdgeBar is made by migration 00033 */
    ASSERT_TRUE(text_has(menus, "{\"Bottom\", \"Top\", \"Edge bar (default)\"}"));
    ASSERT_TRUE(text_has("../static/build/.tmp_update/script/migration/00033_edge_bar_default.sh", "config/.osdEdgeBar}"));
    /* flags and files that are not shipped */
    ASSERT_TRUE(text_has(menus, "{\"Onion\", \"Accent (default)\"}"));
    ASSERT_TRUE(text_has(menus, "{\"SELECT+R2/L2 (default)\","));
    ASSERT_TRUE(text_has(menus, "{\"Tiles (default)\", \"List\"}"));
    ASSERT_TRUE(text_has(menus, "{\"High quality\", \"Native fast (default)\","));
    ASSERT_TRUE(text_has(menus, "{\"Auto (default)\", \"10 fps\","));
    static const char *const none[] = {".osdVolumeOnion", ".altBrightness", ".tweaksFirstPageList", ".mainuiFooterAltLayout",
                                       "recProfile", "recFps", "display/themeStyle", "display/accentColor", ".romscreenCover"};
    for (int i = 0; i < (int)(sizeof(none) / sizeof(none[0])); i++) {
        char path[256];
        snprintf(path, sizeof(path), "../static/configs/.tmp_update/config/%s", none[i]);
        FILE *fp = fopen(path, "r");
        ASSERT_TRUE(fp == NULL);
    }
    /* Too wide beside the name with Silky RedOnion: in the note. */
    ASSERT_TRUE(text_has(settings, ".launch_screen = 0,"));
    ASSERT_TRUE(text_has(menus, "\"Default: Picture + text.\""));
    ASSERT_TRUE(text_has(settings, ".mainui_menu_no_ellipsis = false,"));
    ASSERT_TRUE(text_has(menus, "\"Default: Shorten with ...\""));
}

int main(void)
{
    printf("\n=== tweaks/formatters.h Unit Tests ===\n\n");

    /* Timezone */
    RUN_TEST(tz_utc_zero);
    RUN_TEST(tz_positive_whole);
    RUN_TEST(tz_negative_whole);
    RUN_TEST(tz_positive_half);
    RUN_TEST(tz_negative_half);
    RUN_TEST(tz_utc_minus_12);
    RUN_TEST(tz_utc_plus_12);

    /* Time */
    RUN_TEST(time_midnight);
    RUN_TEST(time_one_am);
    RUN_TEST(time_quarter_past);
    RUN_TEST(time_half_past);
    RUN_TEST(time_quarter_to);
    RUN_TEST(time_2345);

    /* Time string → ID */
    RUN_TEST(time_str_midnight);
    RUN_TEST(time_str_one_am);
    RUN_TEST(time_str_0115);
    RUN_TEST(time_str_0130);
    RUN_TEST(time_str_0145);
    RUN_TEST(time_str_2345);
    RUN_TEST(time_str_invalid);
    RUN_TEST(time_str_out_of_range);
    RUN_TEST(time_str_roundtrip);

    /* Battery warn/exit */
    RUN_TEST(batt_warn_off);
    RUN_TEST(batt_warn_5_percent);
    RUN_TEST(batt_warn_20_percent);
    RUN_TEST(batt_exit_off);
    RUN_TEST(batt_exit_1_percent);
    RUN_TEST(batt_exit_10_percent);
    RUN_TEST(batt_exit_levels_up_to_20_percent);
    RUN_TEST(battery_saver_levels);

    /* Font family/size */
    RUN_TEST(font_family_default);
    RUN_TEST(font_family_first);
    RUN_TEST(font_family_last);
    RUN_TEST(font_size_default);
    RUN_TEST(font_size_13px);
    RUN_TEST(font_size_40px);

    /* Fast forward */
    RUN_TEST(fast_forward_unlimited);
    RUN_TEST(fast_forward_2x);
    RUN_TEST(fast_forward_8x);

    /* Position offset */
    RUN_TEST(position_offset_default);
    RUN_TEST(position_offset_zero);
    RUN_TEST(position_offset_positive);
    RUN_TEST(position_offset_negative);

    /* Meter width */
    RUN_TEST(meter_width_zero);
    RUN_TEST(meter_width_10);

    /* Time skip */
    RUN_TEST(time_skip_off);
    RUN_TEST(time_skip_1h);
    RUN_TEST(time_skip_12h);
    RUN_TEST(default_values_are_marked);
    RUN_TEST(defaults_match_settings_and_configs);
    RUN_TEST(menu_button_defaults_are_the_shipped_keymap);
    RUN_TEST(menus_mark_what_a_new_install_starts_with);

    TEST_REPORT();
    return test_failures;
}
