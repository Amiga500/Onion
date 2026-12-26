#ifndef TWEAKS_FORMATTERS_H__
#define TWEAKS_FORMATTERS_H__

#include <stdio.h>

#include "components/list.h"
#include "utils/apps.h"
#include "utils/mainui_shortcut.h"
#include "utils/str.h"

#include "./formatters_basic.h"
#include "./tools.h"

#define THEME_TOGGLE_LABELS  \
    {                        \
        "Theme", "Off", "On" \
    }

#define BLUELIGHT_LABELS                                                                    \
    {                                                                                       \
        "Subtle 1/5 (default)", "Moderate 2/5", "Balanced 3/5", "Strong 4/5", "Intense 5/5" \
    }

#define PWM_FREQUENCIES                                                                                               \
    {                                                                                                                 \
        "100 Hz", "200 Hz", "300 Hz", "400 Hz", "500 Hz", "600 Hz", "700 Hz", "800 Hz (default)", "900 Hz", "1000 Hz" \
    }

void formatter_appShortcut(void *pt, char *out_label)
{
    ListItem *item = (ListItem *)pt;
    int value = item->value;
    InstalledApp *apps = getInstalledApps(true);
    int max_value = installed_apps_count + NUM_TOOLS + MAINUI_SHORTCUT_EXTRA_COUNT;

    if (value <= 0 || value > max_value) {
        strcpy(out_label, item->action_id == 0 ? "B button" : "A button");
        return;
    }

    // apps
    value -= 1;
    if (value < installed_apps_count) {
        InstalledApp *app = &apps[value];
        strcpy(out_label, app->is_duplicate ? app->dirName : app->label);
        if (strncmp(mainui_shortcut_defaults[item->action_id], "app:", 4) == 0 &&
            strcmp(mainui_shortcut_defaults[item->action_id] + 4, app->dirName) == 0)
            strcat(out_label, " (default)");
        return;
    }

    // tools
    value -= installed_apps_count;
    if (value < NUM_TOOLS) {
        sprintf(out_label, "Tool: %s", tools_names[value]);
        return;
    }

    // GLO, Toggle favorite, Play video, Disabled
    value -= NUM_TOOLS;
    strcpy(out_label, mainui_shortcut_extra_labels[value]);
    if (strcmp(mainui_shortcut_defaults[item->action_id], mainui_shortcut_extra_values[value]) == 0)
        strcat(out_label, " (default)");
}

void formatter_startupTab(void *pt, char *out_label)
{
    ListItem *item = (ListItem *)pt;
    switch (item->value) {
    case 0:
        strcpy(out_label, "Main menu (default)");
        break;
    case 1:
        strncpy(out_label,
                lang_get(LANG_RECENTS_TAB, LANG_FALLBACK_RECENTS_TAB),
                STR_MAX - 1);
        break;
    case 2:
        strncpy(out_label,
                lang_get(LANG_FAVORITES_TAB, LANG_FALLBACK_FAVORITES_TAB),
                STR_MAX - 1);
        break;
    case 3:
        strncpy(out_label, lang_get(LANG_GAMES_TAB, LANG_FALLBACK_GAMES_TAB),
                STR_MAX - 1);
        break;
    case 4:
        strncpy(out_label, lang_get(LANG_EXPERT_TAB, LANG_FALLBACK_EXPERT_TAB),
                STR_MAX - 1);
        break;
    case 5:
        strncpy(out_label, lang_get(LANG_APPS_TAB, LANG_FALLBACK_APPS_TAB),
                STR_MAX - 1);
        break;
    default:
        break;
    }
}

#endif // TWEAKS_FORMATTERS_H__
