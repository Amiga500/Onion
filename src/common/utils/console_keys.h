#ifndef UTILS_CONSOLE_KEYS_H__
#define UTILS_CONSOLE_KEYS_H__

// The keys of a console's config.json the user sets in Tweaks > Home
// screen > Manage consoles (robcodedev's plan): its name, "hide" and
// "order". A fresh copy of a console's config.json (Search's, after an
// icon is applied) keeps them. Tested on the PC (test_console_keys.c).

#include <stdbool.h>
#include <stddef.h>

#include "cjson/cJSON.h"

static const char *const console_user_keys[] = {"label", "hide", "order"};
#define CONSOLE_USER_KEY_COUNT 3

// Puts `from`'s user keys into `into`, replacing or adding them; a key
// `from` doesn't have stays as `into` has it. False when either is not a
// JSON object or a copy fails.
static inline bool console_keepUserKeys(cJSON *into, const cJSON *from)
{
    if (!cJSON_IsObject(into) || !cJSON_IsObject(from))
        return false;
    for (int i = 0; i < CONSOLE_USER_KEY_COUNT; i++) {
        const cJSON *value = cJSON_GetObjectItemCaseSensitive(from, console_user_keys[i]);
        if (value == NULL)
            continue;
        cJSON *copy = cJSON_Duplicate(value, true);
        if (copy == NULL)
            return false;
        if (cJSON_HasObjectItem(into, console_user_keys[i])) {
            if (!cJSON_ReplaceItemInObjectCaseSensitive(into, console_user_keys[i], copy)) {
                cJSON_Delete(copy);
                return false;
            }
        }
        else if (!cJSON_AddItemToObject(into, console_user_keys[i], copy)) {
            cJSON_Delete(copy);
            return false;
        }
    }
    return true;
}

#endif // UTILS_CONSOLE_KEYS_H__
