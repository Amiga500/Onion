#ifndef TWEAKS_FORMATTERS_BASIC_H__
#define TWEAKS_FORMATTERS_BASIC_H__

// Tweaks value formatters that only need a ListItem (no apps, tools or
// language), split from formatters.h so host tests can include them.

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#include "components/list.h"
#include "utils/str.h"

#define BATTPERC_MAX_OFFSET 48

// "(default)" marks the value a new install starts with, so it can be found
// again after trying others. From __default_settings (system/settings.h),
// the shipped static/configs files and the readers in values.h; the tests
// check them against those.
#define DEFAULT_TIME_SKIP 4         // hours (startup/addHours)
#define DEFAULT_LOW_BATTERY_WARN 10 // % (battery/warnAt)
#define DEFAULT_LOW_BATTERY_EXIT 4  // % (battery/exitAt)
#define DEFAULT_METER_WIDTH 4       // px (display/meterWidth)
#define DEFAULT_FAST_FORWARD 0      // Unlimited (RetroArch fastforward_ratio)
#define DEFAULT_BLUE_LIGHT_ON "20:00"
#define DEFAULT_BLUE_LIGHT_OFF "08:00"
#define DEFAULT_VNC_FPS 20

static void formatter_markDefault(char *out_label, bool is_default)
{
    if (is_default)
        strcat(out_label, " (default)");
}

#define BUTTON_MAINUI_LABELS                         \
    {                                                \
        "SELECT menu", "GameSwitcher", "Resume game" \
    }
#define BUTTON_INGAME_LABELS                                                \
    {                                                                       \
        "Off", "GameSwitcher", "Exit to menu", "Quick switch", "Quick menu" \
    }

// What MENU does, by action_id (action_setMenuButtonKeymap): short, long and
// double press in the menus, then in game. The defaults are the shipped
// config/keymap.json's.
void formatter_menuButton(void *pt, char *out_label)
{
    static const char *const in_menus[] = BUTTON_MAINUI_LABELS;
    static const char *const in_game[] = BUTTON_INGAME_LABELS;
    static const int defaults[] = {1, 0, 2, 1, 2, 3};
    ListItem *item = (ListItem *)pt;
    int press = item->action_id;
    int value = item->value;

    out_label[0] = '\0';
    if (press < 0 || press > 5 || value < 0 || value > (press < 3 ? 2 : 4))
        return;
    strcpy(out_label, press < 3 ? in_menus[value] : in_game[value]);
    formatter_markDefault(out_label, value == defaults[press]);
}

// Advanced > Volume (volume_item.h): the volume buttons' step, 0-20
void formatter_volume(void *pt, char *out_label)
{
    sprintf(out_label, "%d", ((ListItem *)pt)->value);
}

void formatter_timezone(void *pt, char *out_label)
{
    ListItem *item = (ListItem *)pt;
    int value = item->value;
    double utc_value = ((double)value / 2.0) - 12.0;
    bool half_past = round(utc_value) != utc_value;
    if (utc_value == 0.0) {
        strcpy(out_label, "UTC");
    }
    else {
        sprintf(out_label, utc_value > 0.0 ? "UTC+%02d:%02d" : "UTC-%02d:%02d", (int)floor(fabs(utc_value)), half_past ? 30 : 0);
    }
}

void formatter_Time(void *pt, char *out_label)
{
    ListItem *item = (ListItem *)pt;
    int value = item->value;
    int hours = value / 4;
    int minutes = (value % 4) * 15;
    sprintf(out_label, "%02d:%02d", hours, minutes);
}

// The blue light filter's times as shown (formatter_Time alone is also used
// to store them).
void formatter_TimeOn(void *pt, char *out_label)
{
    formatter_Time(pt, out_label);
    formatter_markDefault(out_label, strcmp(out_label, DEFAULT_BLUE_LIGHT_ON) == 0);
}

void formatter_TimeOff(void *pt, char *out_label)
{
    formatter_Time(pt, out_label);
    formatter_markDefault(out_label, strcmp(out_label, DEFAULT_BLUE_LIGHT_OFF) == 0);
}

int formatter_timeStringToID(const char *time_str)
{
    // A malformed time (edited or corrupt config) left hours and minutes
    // uninitialised: the list index was garbage. Treat it as 00:00.
    int hours = 0, minutes = 0;
    if (time_str == NULL || sscanf(time_str, "%02d:%02d", &hours, &minutes) != 2)
        return 0;
    // Out of range (edited config): an index past the end of the list.
    if (hours < 0 || hours > 23 || minutes < 0 || minutes > 59)
        return 0;
    int intervalsFromHours = hours * 4;
    int intervalsFromMinutes = minutes / 15;
    return intervalsFromHours + intervalsFromMinutes;
}

void formatter_battWarn(void *pt, char *out_label)
{
    ListItem *item = (ListItem *)pt;
    if (item->value == 0)
        strcpy(out_label, "Off");
    else
        sprintf(out_label, "< %d%%", item->value * 5);
    formatter_markDefault(out_label, item->value * 5 == DEFAULT_LOW_BATTERY_WARN);
}

// "Low battery: save and quit" (battery/exitAt, a percentage). The list
// index is not the percentage any more: 1-5 % as in Onion, then 10, 15 and
// 20 % for stopping earlier with a clean save (a tester raised the PMIC's
// Voff instead, which cuts power with no save). The stored value stays the
// percentage, so existing settings and keymon read it as before.
static const int battery_exit_levels[] = {0, 1, 2, 3, 4, 5, 10, 15, 20};
#define BATTERY_EXIT_LEVEL_COUNT ((int)(sizeof(battery_exit_levels) / sizeof(battery_exit_levels[0])))

static int battery_exitLevelPercent(int index)
{
    if (index < 0)
        index = 0;
    if (index >= BATTERY_EXIT_LEVEL_COUNT)
        index = BATTERY_EXIT_LEVEL_COUNT - 1;
    return battery_exit_levels[index];
}

// The list index of a stored percentage: its own, else the highest level
// under it (a hand-edited 7 shows as 5 %).
static int battery_exitLevelIndex(int percent)
{
    int index = 0;
    for (int i = 0; i < BATTERY_EXIT_LEVEL_COUNT; i++)
        if (battery_exit_levels[i] <= percent)
            index = i;
    return index;
}

void formatter_battExit(void *pt, char *out_label)
{
    ListItem *item = (ListItem *)pt;
    int percent = battery_exitLevelPercent(item->value);
    if (percent == 0)
        strcpy(out_label, "Off");
    else
        sprintf(out_label, "< %d%%", percent);
    formatter_markDefault(out_label, percent == DEFAULT_LOW_BATTERY_EXIT);
}

// "Battery saver at" (battery/saverAt, a percentage; 0 is Off)
static const int battery_saver_levels[] = {0, 10, 15, 20, 25, 30};
#define BATTERY_SAVER_LEVEL_COUNT ((int)(sizeof(battery_saver_levels) / sizeof(battery_saver_levels[0])))

static int battery_saverLevelPercent(int index)
{
    return index > 0 && index < BATTERY_SAVER_LEVEL_COUNT ? battery_saver_levels[index] : 0;
}

// The list index of a stored percentage: its own, else the highest level
// under it, but never Off for a level that is set (a hand-edited 5).
static int battery_saverLevelIndex(int percent)
{
    int index = percent > 0 ? 1 : 0;
    for (int i = 1; i < BATTERY_SAVER_LEVEL_COUNT; i++)
        if (battery_saver_levels[i] <= percent)
            index = i;
    return index;
}

// Where a step from one index to another lands: a level at or under "Save
// and quit at" is no use, so going up from Off starts at the first one above
// it, and going down from there is Off.
static int battery_saverLevelStep(int from, int to, int exit_at)
{
    if (to <= 0 || battery_saverLevelPercent(to) > exit_at)
        return to;
    if (from > to)
        return 0;
    while (to < BATTERY_SAVER_LEVEL_COUNT - 1 && battery_saverLevelPercent(to) <= exit_at)
        to++;
    return to;
}

void formatter_battSaverAt(void *pt, char *out_label)
{
    ListItem *item = (ListItem *)pt;
    int percent = battery_saverLevelPercent(item->value);
    if (percent == 0)
        strcpy(out_label, "Off");
    else
        sprintf(out_label, "< %d%%", percent);
    formatter_markDefault(out_label, percent == 0);
}

static const int num_font_families = 5;
static const char font_families[][STR_MAX] = {
    "BPreplayBold.otf", "Exo-2-Bold-Italic_Universal.ttf",
    "Helvetica-Neue-2.ttf", "HENB.TTF", "wqy-microhei.ttc"};
void formatter_fontFamily(void *pt, char *out_label)
{
    ListItem *item = (ListItem *)pt;
    if (item->value == 0)
        strcpy(out_label, "Theme");
    else
        strcpy(out_label, font_families[item->value - 1]);
}

static const int num_font_sizes = 5;
static const int font_sizes[] = {13, 18, 24, 32, 40};
void formatter_fontSize(void *pt, char *out_label)
{
    ListItem *item = (ListItem *)pt;
    if (item->value == 0)
        strcpy(out_label, "Theme");
    else
        sprintf(out_label, "%d px", font_sizes[item->value - 1]);
}

void formatter_fastForward(void *pt, char *out_label)
{
    ListItem *item = (ListItem *)pt;
    if (item->value == 0)
        strcpy(out_label, "Unlimited");
    else
        sprintf(out_label, "%d.0x", item->value);
    formatter_markDefault(out_label, item->value == DEFAULT_FAST_FORWARD);
}

void formatter_positionOffset(void *pt, char *out_label)
{
    ListItem *item = (ListItem *)pt;
    if (item->value == 0)
        strcpy(out_label, "Theme");
    else
        sprintf(out_label, "%d px", item->value - 1 - BATTPERC_MAX_OFFSET);
}

void formatter_meterWidth(void *pt, char *out_label)
{
    ListItem *item = (ListItem *)pt;
    sprintf(out_label, "%d px", item->value);
    formatter_markDefault(out_label, item->value == DEFAULT_METER_WIDTH);
}

void formatter_timeSkip(void *pt, char *out_label)
{
    ListItem *item = (ListItem *)pt;
    if (item->value == 0)
        strcpy(out_label, "Off");
    else
        sprintf(out_label, "+ %dh", item->value);
    formatter_markDefault(out_label, item->value == DEFAULT_TIME_SKIP);
}

// Screen recorder countdown, in seconds (0: none, the default).
void formatter_recCountdown(void *pt, char *out_label)
{
    ListItem *item = (ListItem *)pt;
    if (item->value == 0)
        strcpy(out_label, "Off (default)");
    else
        sprintf(out_label, "%d", item->value);
}

void formatter_vncFps(void *pt, char *out_label)
{
    ListItem *item = (ListItem *)pt;
    sprintf(out_label, "%d fps", item->value);
    formatter_markDefault(out_label, item->value == DEFAULT_VNC_FPS);
}

#endif // TWEAKS_FORMATTERS_BASIC_H__
