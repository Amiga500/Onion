#ifndef TWEAKS_MAINUI_CLOCK_H__
#define TWEAKS_MAINUI_CLOCK_H__

// System > Date and time: the clock at the top of Open MainUI (2.0.0). Two
// empty files in .tmp_update/config, there or not; Open MainUI reads them
// when it starts, after Tweaks too, and never writes them. Each choice is its
// own file: the format is kept with the clock off, and choosing it does not
// turn the clock on. flag_set, not config_flag_set: that one leaves a second
// file, "<name>_", when off.

#include <stdbool.h>

#include "utils/config.h"
#include "utils/flags.h"

#define MAINUI_CLOCK_FLAG ".mainuiTimeEnabled" // default: no clock
#define MAINUI_CLOCK_12H_FLAG ".mainuiTime12h" // default: 24 hours

static bool mainuiClock_get(const char *flag)
{
    return flag_get(CONFIG_PATH, flag);
}

static void mainuiClock_set(const char *flag, bool on)
{
    flag_set(CONFIG_PATH, flag, on);
}

#endif // TWEAKS_MAINUI_CLOCK_H__
