#ifndef TWEAKS_QUICK_MENU_H__
#define TWEAKS_QUICK_MENU_H__

// Home > Tabs and menus > Quick Menu: whether START opens it in Open MainUI
// (1.2.2 rc4 and later). It reads .tmp_update/config/quick-menu.json when it
// starts, after Tweaks too, and never writes it: "enabled": false, or no
// entry in "items", turns the menu and its hint in the footer off; "hint":
// false (rc5) only the hint; "direct" (2.0.0 rc2) opens that page at once
// instead of the menu. The other keys ("items", "more",
// "custom") may be written by hand: they are kept, and a file that is not a
// JSON object is left alone.

#include <stdbool.h>
#include <string.h>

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

// What START opens ("direct"): the names of the menu's entries in Open
// MainUI. The first, no key, is the Quick Menu itself.
#define QUICKMENU_DIRECTS 9
#define QUICKMENU_DIRECT_OTHER QUICKMENU_DIRECTS // one written by hand
static const char *const quickmenu_directs[QUICKMENU_DIRECTS] = {
    "", "search", "favorites", "recents", "apps", "wifi", "gameswitcher", "tweaks", "screensaver"};
static const char *const quickmenu_direct_names[QUICKMENU_DIRECTS + 1] = {
    "Quick Menu (default)", "Search", "Favorites", "Recents", "Apps", "Wi-Fi", "GameSwitcher", "Tweaks",
    "Screen saver", "Set by hand"};

static int quickmenu_getDirect(void)
{
    cJSON *root = previewlook_load_file(QUICKMENU_PATH);
    const cJSON *item = cJSON_GetObjectItemCaseSensitive(root, "direct");
    int direct = 0;
    if (cJSON_IsString(item) && item->valuestring[0] != '\0') {
        direct = QUICKMENU_DIRECT_OTHER;
        for (int i = 1; i < QUICKMENU_DIRECTS; i++)
            if (strcmp(item->valuestring, quickmenu_directs[i]) == 0)
                direct = i;
    }
    cJSON_Delete(root);
    return direct;
}

// Off, START reads a list of games again: Open MainUI does not look at
// "direct" then, and the row is greyed out
static bool quickmenu_directUsed(int state)
{
    return state != QUICKMENU_OFF;
}

// As quickmenu_set
static int quickmenu_setDirect(int direct)
{
    if (direct < 0 || direct >= QUICKMENU_DIRECTS) // written by hand: it stays
        return PREVIEWLOOK_SAVED;
    cJSON *root = previewlook_load_file(QUICKMENU_PATH);
    if (root == NULL)
        return PREVIEWLOOK_DAMAGED;
    bool ok = true;
    if (direct == 0)
        cJSON_DeleteItemFromObjectCaseSensitive(root, "direct");
    else
        ok = previewlook_set(root, "direct", cJSON_CreateString(quickmenu_directs[direct]));
    int result = ok ? previewlook_write_file(QUICKMENU_PATH, root) : PREVIEWLOOK_WRITE_FAILED;
    cJSON_Delete(root);
    return result;
}

#endif // TWEAKS_QUICK_MENU_H__
