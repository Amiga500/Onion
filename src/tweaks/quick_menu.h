#ifndef TWEAKS_QUICK_MENU_H__
#define TWEAKS_QUICK_MENU_H__

// Home > Tabs and menus > Quick Menu: whether START opens it in Open MainUI
// (1.2.2 rc4 and later). It reads .tmp_update/config/quick-menu.json when it
// starts, after Tweaks too, and never writes it: "enabled": false, or no
// entry in "items", turns the menu and its hint in the footer off; "hint":
// false (rc5) only the hint. The other keys ("items", "more",
// "custom") may be written by hand: they are kept, and a file that is not a
// JSON object is left alone.

#include <stdbool.h>

#include "cjson/cJSON.h"

#include "./preview_look.h"

#define QUICKMENU_PATH GAMELISTS_CONFIG_DIR "/quick-menu.json"

static bool quickmenu_noItems(const cJSON *root)
{
    const cJSON *items = cJSON_GetObjectItemCaseSensitive(root, "items");
    return cJSON_IsArray(items) && cJSON_GetArraySize(items) == 0;
}

// What the row says, in order
#define QUICKMENU_ON 0
#define QUICKMENU_NO_HINT 1 // START opens it, but the bottom bar does not say so
#define QUICKMENU_OFF 2

// As Open MainUI reads it: on without a file or with a damaged one
static int quickmenu_get(void)
{
    cJSON *root = previewlook_load_file(QUICKMENU_PATH);
    int state = QUICKMENU_ON;
    if (cJSON_IsFalse(cJSON_GetObjectItemCaseSensitive(root, "enabled")) || quickmenu_noItems(root))
        state = QUICKMENU_OFF;
    else if (cJSON_IsFalse(cJSON_GetObjectItemCaseSensitive(root, "hint")))
        state = QUICKMENU_NO_HINT;
    cJSON_Delete(root);
    return state;
}

// PREVIEWLOOK_SAVED, _DAMAGED or _WRITE_FAILED
static int quickmenu_set(int state)
{
    cJSON *root = previewlook_load_file(QUICKMENU_PATH);
    if (root == NULL)
        return PREVIEWLOOK_DAMAGED;
    bool ok = true;
    if (state == QUICKMENU_OFF)
        ok = previewlook_set(root, "enabled", cJSON_CreateFalse());
    else {
        cJSON_DeleteItemFromObjectCaseSensitive(root, "enabled");
        if (quickmenu_noItems(root)) // it would stay off: Open MainUI's own entries
            cJSON_DeleteItemFromObjectCaseSensitive(root, "items");
        if (state == QUICKMENU_NO_HINT)
            ok = previewlook_set(root, "hint", cJSON_CreateFalse());
        else
            cJSON_DeleteItemFromObjectCaseSensitive(root, "hint");
    }
    int result = ok ? previewlook_write_file(QUICKMENU_PATH, root) : PREVIEWLOOK_WRITE_FAILED;
    cJSON_Delete(root);
    return result;
}

#endif // TWEAKS_QUICK_MENU_H__
