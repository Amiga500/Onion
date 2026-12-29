#ifndef RANDOM_GAME_HIDDEN_CONSOLE_H__
#define RANDOM_GAME_HIDDEN_CONSOLE_H__

#include <stdbool.h>
#include <stdio.h>

#include "cjson/cJSON.h"
#include "utils/json.h"
#include "utils/str.h"

// A console hidden from the menu (Tweaks > Manage consoles): "hide" in its
// config.json is true, or any number but 0, as Open MainUI reads it. False
// without a config.json, or with one that cannot be read.
static bool console_isHidden(const char *emupath)
{
    char config_path[STR_MAX * 2];
    snprintf(config_path, sizeof(config_path), "%s/config.json", emupath);
    cJSON *json = json_load(config_path);
    const cJSON *hide = cJSON_GetObjectItemCaseSensitive(json, "hide");
    bool hidden = cJSON_IsTrue(hide) || (cJSON_IsNumber(hide) && hide->valueint != 0);
    cJSON_Delete(json);
    return hidden;
}

#endif // RANDOM_GAME_HIDDEN_CONSOLE_H__
