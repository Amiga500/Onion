#ifndef TWEAKS_QUICK_MENU_H__
#define TWEAKS_QUICK_MENU_H__

// Home > Tabs and menus > Quick Menu: whether START opens it in Open MainUI
// (1.2.2 rc4 and later). It reads .tmp_update/config/quick-menu.json when it
// starts, after Tweaks too, and never writes it: "enabled": false, or no
// entry in "items", turns the menu and its hint in the footer off. The other
// keys ("items", "more", "custom") may be written by hand: they are kept, and
// a file that is not a JSON object is left alone.

#include <stdbool.h>

#include "cjson/cJSON.h"

#include "./preview_look.h"

#define QUICKMENU_PATH GAMELISTS_CONFIG_DIR "/quick-menu.json"

static bool quickmenu_noItems(const cJSON *root)
{
    const cJSON *items = cJSON_GetObjectItemCaseSensitive(root, "items");
    return cJSON_IsArray(items) && cJSON_GetArraySize(items) == 0;
}

// As Open MainUI reads it: on without a file or with a damaged one
static bool quickmenu_enabled(void)
{
    cJSON *root = previewlook_load_file(QUICKMENU_PATH);
    bool on = !cJSON_IsFalse(cJSON_GetObjectItemCaseSensitive(root, "enabled")) && !quickmenu_noItems(root);
    cJSON_Delete(root);
    return on;
}

// PREVIEWLOOK_SAVED, _DAMAGED or _WRITE_FAILED
static int quickmenu_setEnabled(bool on)
{
    cJSON *root = previewlook_load_file(QUICKMENU_PATH);
    if (root == NULL)
        return PREVIEWLOOK_DAMAGED;
    bool ok = true;
    if (on) {
        cJSON_DeleteItemFromObjectCaseSensitive(root, "enabled");
        if (quickmenu_noItems(root)) // it would stay off: Open MainUI's own entries
            cJSON_DeleteItemFromObjectCaseSensitive(root, "items");
    }
    else
        ok = previewlook_set(root, "enabled", cJSON_CreateFalse());
    int result = ok ? previewlook_write_file(QUICKMENU_PATH, root) : PREVIEWLOOK_WRITE_FAILED;
    cJSON_Delete(root);
    return result;
}

#endif // TWEAKS_QUICK_MENU_H__
