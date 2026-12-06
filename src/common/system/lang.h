#ifndef SYSTEM_LANG_H__
#define SYSTEM_LANG_H__

#include <stdbool.h>

#include "./settings.h"
#include "utils/file.h"
#include "utils/json.h"
#include "utils/log.h"
#include "utils/str.h"

#define LANG_MAX 400
#define LANG_DEFAULT "en.lang"
#define LANG_DIR "/mnt/SDCARD/miyoo/app/lang"
#define LANG_DIR_FALLBACK "/customer/app/lang"

#define LANG_FALLBACK_SELECT "SELECT"
#define LANG_FALLBACK_BACK "BACK"
#define LANG_FALLBACK_OK "OK"
#define LANG_FALLBACK_CANCEL "CANCEL"
#define LANG_FALLBACK_NEXT "NEXT"
#define LANG_FALLBACK_EXIT "EXIT"
#define LANG_FALLBACK_RESUME_UC "RESUME"

#define LANG_FALLBACK_RECENTS_TAB "Recents"
#define LANG_FALLBACK_FAVORITES_TAB "Favorites"
#define LANG_FALLBACK_GAMES_TAB "Games"
#define LANG_FALLBACK_EXPERT_TAB "Expert"
#define LANG_FALLBACK_APPS_TAB "Apps"

#define LANG_FALLBACK_RESUME "Resume"
#define LANG_FALLBACK_SAVE "Save"
#define LANG_FALLBACK_LOAD "Load"
#define LANG_FALLBACK_EXIT_TO_MENU "Exit to menu"
#define LANG_FALLBACK_ADVANCED "Advanced"
#define LANG_FALLBACK_REMOVE_FAVORITE "Remove favorite"
#define LANG_FALLBACK_ADD_FAVORITE "Add favorite"
#define LANG_FALLBACK_DELETE_UC "DELETE"

static char **lang_list = NULL;

typedef enum {
    LANG_EXPERT_TAB = 0,
    LANG_FAVORITES_TAB = 1,
    LANG_GAMES_TAB = 2,
    LANG_SETTINGS_TAB = 15,
    LANG_RECENTS_TAB = 18,
    LANG_CHARGING = 40,
    LANG_CANCEL = 45,
    LANG_OK = 46,
    LANG_LOADING_SCREEN = 75,
    LANG_LOADING_TITLE = 76,
    LANG_SELECT = 88,
    LANG_BACK = 89,
    LANG_MENU = 91,
    LANG_RESUME = 92,
    LANG_SAVE = 93,
    LANG_LOAD = 94,
    LANG_EXIT_TO_MENU = 96,
    LANG_ADVANCED = 106,
    LANG_APPS_TAB = 107,
    LANG_EXIT = 111,
    LANG_SAVE_EXIT = 112,
    LANG_NEXT = 300,
    LANG_RESUME_UC = 301,
    LANG_REMOVE_FAVORITE = 302,
    LANG_ADD_FAVORITE = 303,
    // Onion addition: footer hint (stock 128 "Delete" is not upper case)
    LANG_DELETE_UC = 304
} lang_hash;

// Hidden labels (a theme's or Tweaks' "hideLabels") are no longer made by
// blanking the strings of every .lang file: the same strings are the page
// titles in Open MainUI, which hid them too (NanoSwitch, robcodedev's
// themefix_red.md). Open MainUI and RedOnion's apps read "hideLabels" from
// the theme and its overrides. Files blanked before are repaired once by
// migration 00035.

// lang_backup is not read: it held the strings before they were blanked,
// and is no longer kept up to date (an update brings new lang files only).
bool lang_getFilePath(const char *lang_name, char *lang_path)
{
    sprintf(lang_path, LANG_DIR "/%s", lang_name);
    if (exists(lang_path))
        return true;
    sprintf(lang_path, LANG_DIR_FALLBACK "/%s", lang_name);
    return exists(lang_path);
}

bool lang_load(void)
{
    if (!settings_loaded)
        settings_load();

    char lang_path[STR_MAX];

    if (!lang_getFilePath(settings.language, lang_path) &&
        !lang_getFilePath(LANG_DEFAULT, lang_path))
        return false;

    lang_list = (char **)malloc(LANG_MAX * sizeof(char *));
    memset(lang_list, 0, LANG_MAX * sizeof(char *));

    cJSON *lang_file = json_load(lang_path);

    char key[32];
    char value[STR_MAX];
    for (int i = 0; i < LANG_MAX; i++) {
        sprintf(key, "%d", i);
        if (json_getString(lang_file, key, value)) {
            lang_list[i] = (char *)malloc(STR_MAX * sizeof(char));
            strcpy(lang_list[i], value);
        }
    }

    cJSON_Delete(lang_file);

    return true;
}

void lang_free(void)
{
    // Tweaks, prompt and infoPanel call this at exit even when lang_load()
    // failed (no language file) and left lang_list NULL: that crashed.
    if (lang_list == NULL)
        return;
    for (int i = 0; i < LANG_MAX; i++) {
        if (lang_list[i] == NULL)
            continue;
        free(lang_list[i]);
    }
    free(lang_list);
    lang_list = NULL; // lang_get() falls back, a second call is a no-op
}

const char *lang_get(lang_hash key, const char *fallback)
{
    if (lang_list && lang_list[key])
        return lang_list[key];
    return fallback;
}

#endif // SYSTEM_LANG_H__
