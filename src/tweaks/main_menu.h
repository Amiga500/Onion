#ifndef TWEAKS_MAIN_MENU_H__
#define TWEAKS_MAIN_MENU_H__

// SPDX-License-Identifier: GPL-3.0-only
//
// Tweaks controls for the menu and SELECT-menu visibility handled by the
// optional patched MainUI main-menu.json reader. Existing custom actions,
// unknown/unsupported root fields and recognized item order are kept. The
// root hotkey setting is editable separately from the context-menu entries.
//
// From robcodedev/onionos-mainui-patcher (tools/src/tweaks/main_menu.h), for
// Open MainUI. OnionPlus changes: the default main menu shows Apps (the
// patcher's default turned on Expert in its place, so the first change
// written to main-menu.json hid Apps), and Recents and Expert default to
// Onion's .showRecents and .showExpert, as Open MainUI reads them when
// main-menu.json doesn't name them.

#include <ctype.h>
#include <errno.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

#include "components/list.h"
#include "utils/json.h"

#ifndef MAINMENU_CONFIG_DIR
#define MAINMENU_CONFIG_DIR "/mnt/SDCARD/.tmp_update/config"
#endif
#define MAINMENU_CONFIG_PATH MAINMENU_CONFIG_DIR "/main-menu.json"
#ifndef MAINMENU_SD_DIR
#define MAINMENU_SD_DIR "/mnt/SDCARD"
#endif
#define MAINMENU_CONFIG_MAX_SIZE (128 * 1024)

#define MAINMENU_MENU_COUNT 6
#define MAINMENU_CONTEXT_COUNT 14
#define MAINMENU_CONTEXT_LIST_COUNT (MAINMENU_CONTEXT_COUNT + 1)

static const char *mainmenu_menu_keys[MAINMENU_MENU_COUNT] = {
    "recents", "favorites", "games", "expert", "apps", "settings"};

static const char *mainmenu_menu_labels[MAINMENU_MENU_COUNT] = {
    "Recents", "Favorites", "Games", "Expert", "Apps", "Settings"};

static const char *mainmenu_context_keys[MAINMENU_CONTEXT_COUNT] = {
    "shutdown", "refresh", "search", "recents", "favorites", "games",
    "apps", "settings", "expert", "themes", "tweaks", "custom1",
    "custom2", "custom3"};

static const char *mainmenu_context_labels[MAINMENU_CONTEXT_COUNT] = {
    "Shutdown", "Refresh all roms", "Search", "Recents", "Favorites", "Games",
    "Apps", "Settings", "Expert", "Themes", "Tweaks", "Custom 1",
    "Custom 2", "Custom 3"};

// Onion's legacy visibility markers for Recents and Expert.
static bool mainmenu_legacy_marker(int index)
{
    if (index == 0)
        return access(MAINMENU_CONFIG_DIR "/.showRecents", F_OK) == 0;
    if (index == 3)
        return access(MAINMENU_CONFIG_DIR "/.showExpert", F_OK) == 0;
    return false;
}

static cJSON *mainmenu_load_root(bool *exists_out, bool *valid_out);

// A custom action Open MainUI can show: main-menu.json "custom" gives it a
// label (under 128 bytes) and a launch command (under 512), as Open MainUI
// requires (src/menus/context.c); without them it drops the entry.
static bool mainmenu_custom_defined(int index)
{
    bool exists = false, valid = false;
    cJSON *root = mainmenu_load_root(&exists, &valid);
    cJSON *custom = valid ? cJSON_GetObjectItemCaseSensitive(root, "custom") : NULL;
    cJSON *spec = cJSON_GetObjectItemCaseSensitive(custom, mainmenu_context_keys[index]);
    cJSON *label = cJSON_GetObjectItemCaseSensitive(spec, "label");
    cJSON *launch = cJSON_GetObjectItemCaseSensitive(spec, "launch");
    bool defined = cJSON_IsString(label) && label->valuestring[0] &&
                   strlen(label->valuestring) < 128 && cJSON_IsString(launch) &&
                   launch->valuestring[0] && strlen(launch->valuestring) < 512;
    cJSON_Delete(root);
    return defined;
}

// "Look editor" in the SELECT menu: one of the three custom entries, given to
// it by migration 00050 or by its switch here, never one the user defined.
#define MAINMENU_CUSTOM_FIRST 11
#define MAINMENU_LOOK_LABEL "Look editor"
#define MAINMENU_LOOK_LAUNCH "/mnt/SDCARD/.tmp_update/script/look_editor.sh"

// Its entry, else the first one free (*set: false), else -1
static int mainmenu_look_slot(cJSON *root, bool *set)
{
    cJSON *custom = cJSON_GetObjectItemCaseSensitive(root, "custom");
    int empty = -1;
    *set = false;
    for (int i = MAINMENU_CUSTOM_FIRST; i < MAINMENU_CONTEXT_COUNT; i++) {
        cJSON *spec = cJSON_GetObjectItemCaseSensitive(custom, mainmenu_context_keys[i]);
        cJSON *launch = cJSON_GetObjectItemCaseSensitive(spec, "launch");
        if (cJSON_IsString(launch) && strcmp(launch->valuestring, MAINMENU_LOOK_LAUNCH) == 0) {
            *set = true;
            return i;
        }
        if (spec == NULL && empty < 0)
            empty = i;
    }
    return custom == NULL || cJSON_IsObject(custom) ? empty : -1;
}

// The label of a custom entry, false without one
static bool mainmenu_custom_label(cJSON *root, int index, char *out, size_t size)
{
    cJSON *custom = cJSON_GetObjectItemCaseSensitive(root, "custom");
    cJSON *spec = cJSON_GetObjectItemCaseSensitive(custom, mainmenu_context_keys[index]);
    cJSON *label = cJSON_GetObjectItemCaseSensitive(spec, "label");
    if (!cJSON_IsString(label) || !label->valuestring[0])
        return false;
    snprintf(out, size, "%s", label->valuestring);
    return true;
}

// Open MainUI leaves Search and Tweaks out of the context menu when their
// app is missing (App/<name>/launch.sh), and a custom action without its
// definition, whatever main-menu.json enables, so Tweaks shows them off
// then. main-menu.json keeps what it says: once the app is installed or the
// action defined, the entry shows as the file has it.
static bool mainmenu_context_available(int index)
{
    if (index == 2)
        return access(MAINMENU_SD_DIR "/App/Search/launch.sh", F_OK) == 0;
    if (index == 10)
        return access(MAINMENU_SD_DIR "/App/Tweaks/launch.sh", F_OK) == 0;
    if (index >= 11 && index <= 13)
        return mainmenu_custom_defined(index);
    return true;
}

static void mainmenu_set_default_menu(bool states[MAINMENU_MENU_COUNT])
{
    memset(states, 0, sizeof(bool) * MAINMENU_MENU_COUNT);
    states[0] = mainmenu_legacy_marker(0); // Recents
    states[1] = true;                      // Favorites
    states[2] = true;                      // Games
    states[3] = mainmenu_legacy_marker(3); // Expert
    states[4] = true;                      // Apps
    states[5] = true;                      // Settings
}

static void mainmenu_set_default_context(bool states[MAINMENU_CONTEXT_COUNT])
{
    memset(states, 0, sizeof(bool) * MAINMENU_CONTEXT_COUNT);
    states[1] = true;  // Refresh all roms
    states[2] = true;  // Search
    states[10] = true; // Tweaks
}

static int mainmenu_menu_key_index(const char *key)
{
    if (key == NULL)
        return -1;
    if (strcmp(key, "recents") == 0 || strcmp(key, "recent") == 0)
        return 0;
    if (strcmp(key, "favorites") == 0 || strcmp(key, "favorite") == 0 ||
        strcmp(key, "favourite") == 0 || strcmp(key, "favourites") == 0 ||
        strcmp(key, "favs") == 0)
        return 1;
    for (int i = 2; i < MAINMENU_MENU_COUNT; i++) {
        if (strcmp(key, mainmenu_menu_keys[i]) == 0)
            return i;
    }
    return -1;
}

static int mainmenu_context_key_index(const char *key)
{
    if (key == NULL)
        return -1;
    if (strcmp(key, "recents") == 0 || strcmp(key, "recent") == 0)
        return 3;
    if (strcmp(key, "favorites") == 0 || strcmp(key, "favorite") == 0 ||
        strcmp(key, "favourite") == 0 || strcmp(key, "favourites") == 0 ||
        strcmp(key, "favs") == 0)
        return 4;
    for (int i = 0; i < MAINMENU_CONTEXT_COUNT; i++) {
        if (i == 3 || i == 4)
            continue;
        if (strcmp(key, mainmenu_context_keys[i]) == 0)
            return i;
    }
    return -1;
}

static bool mainmenu_ensure_config_dir(void)
{
    if (mkdir(MAINMENU_CONFIG_DIR, 0755) == 0)
        return true;
    if (errno != EEXIST)
        return false;

    struct stat st;
    return stat(MAINMENU_CONFIG_DIR, &st) == 0 && S_ISDIR(st.st_mode);
}

static char *mainmenu_read_config_file(const char *path, bool *exists_out)
{
    *exists_out = false;

    struct stat st;
    if (stat(path, &st) != 0)
        return NULL;
    *exists_out = true;
    if (!S_ISREG(st.st_mode) || st.st_size < 0 ||
        st.st_size > MAINMENU_CONFIG_MAX_SIZE)
        return NULL;

    FILE *fp = fopen(path, "rb");
    if (fp == NULL)
        return NULL;

    size_t size = (size_t)st.st_size;
    char *text = malloc(size + 1);
    if (text == NULL) {
        fclose(fp);
        return NULL;
    }

    bool ok = fread(text, 1, size, fp) == size;
    if (fclose(fp) != 0)
        ok = false;
    if (!ok) {
        free(text);
        return NULL;
    }
    text[size] = '\0';
    return text;
}

static void mainmenu_relax_json(char *text)
{
    bool in_string = false;
    bool escaped = false;
    bool line_comment = false;
    bool block_comment = false;

    for (size_t i = 0; text[i] != '\0'; i++) {
        char ch = text[i];
        char next = text[i + 1];

        if (line_comment) {
            if (ch == '\n' || ch == '\r')
                line_comment = false;
            else
                text[i] = ' ';
            continue;
        }
        if (block_comment) {
            if (ch == '*' && next == '/') {
                text[i] = ' ';
                text[i + 1] = ' ';
                i++;
                block_comment = false;
            }
            else if (ch != '\n' && ch != '\r') {
                text[i] = ' ';
            }
            continue;
        }
        if (in_string) {
            if (escaped)
                escaped = false;
            else if (ch == '\\')
                escaped = true;
            else if (ch == '"')
                in_string = false;
            continue;
        }
        if (ch == '"') {
            in_string = true;
            continue;
        }
        if (ch == '#') {
            text[i] = ' ';
            line_comment = true;
            continue;
        }
        if (ch == '/' && next == '/') {
            text[i] = ' ';
            text[i + 1] = ' ';
            i++;
            line_comment = true;
            continue;
        }
        if (ch == '/' && next == '*') {
            text[i] = ' ';
            text[i + 1] = ' ';
            i++;
            block_comment = true;
        }
    }

    in_string = false;
    escaped = false;
    for (size_t i = 0; text[i] != '\0'; i++) {
        char ch = text[i];
        if (in_string) {
            if (escaped)
                escaped = false;
            else if (ch == '\\')
                escaped = true;
            else if (ch == '"')
                in_string = false;
            continue;
        }
        if (ch == '"') {
            in_string = true;
            continue;
        }
        if (ch != ',')
            continue;

        size_t next = i + 1;
        while (text[next] != '\0' && isspace((unsigned char)text[next]))
            next++;
        if (text[next] == '}' || text[next] == ']')
            text[i] = ' ';
    }
}

static cJSON *mainmenu_load_root_file(const char *path, bool *exists_out, bool *valid_out)
{
    char *text = mainmenu_read_config_file(path, exists_out);
    if (!*exists_out) {
        *valid_out = true;
        return cJSON_CreateObject();
    }
    if (text == NULL) {
        *valid_out = false;
        return NULL;
    }

    mainmenu_relax_json(text);
    cJSON *root = cJSON_Parse(text);
    free(text);
    if (!cJSON_IsObject(root)) {
        cJSON_Delete(root);
        *valid_out = false;
        return NULL;
    }

    *valid_out = true;
    return root;
}

static cJSON *mainmenu_load_root(bool *exists_out, bool *valid_out)
{
    return mainmenu_load_root_file(MAINMENU_CONFIG_PATH, exists_out, valid_out);
}

static void mainmenu_read_menu_states(cJSON *root,
                                      bool states[MAINMENU_MENU_COUNT])
{
    bool seen[MAINMENU_MENU_COUNT] = {false};
    memset(states, 0, sizeof(bool) * MAINMENU_MENU_COUNT);
    cJSON *menu = cJSON_GetObjectItemCaseSensitive(root, "menu");
    if (cJSON_IsObject(menu)) {
        for (cJSON *item = menu->child; item != NULL; item = item->next) {
            int index = mainmenu_menu_key_index(item->string);
            if (index >= 0) {
                states[index] = cJSON_IsTrue(item);
                seen[index] = true;
            }
        }
    }

    bool any = false;
    for (int i = 0; i < MAINMENU_MENU_COUNT; i++)
        any = any || states[i];
    if (!any) {
        mainmenu_set_default_menu(states);
        // Open MainUI: an explicit false still wins after the fallback.
        for (int i = 0; i < MAINMENU_MENU_COUNT; i++)
            if (seen[i] && (i == 0 || i == 3))
                states[i] = false;
        return;
    }
    // As Open MainUI: a section the file doesn't name follows its marker.
    for (int i = 0; i < MAINMENU_MENU_COUNT; i++)
        if (!seen[i] && mainmenu_legacy_marker(i))
            states[i] = true;
}

static bool mainmenu_menu_object_has_enabled(cJSON *menu)
{
    if (!cJSON_IsObject(menu))
        return false;
    for (cJSON *item = menu->child; item != NULL; item = item->next) {
        if (mainmenu_menu_key_index(item->string) >= 0 && cJSON_IsTrue(item))
            return true;
    }
    return false;
}

static void mainmenu_read_context_states(cJSON *root,
                                         bool states[MAINMENU_CONTEXT_COUNT])
{
    memset(states, 0, sizeof(bool) * MAINMENU_CONTEXT_COUNT);
    cJSON *context = cJSON_GetObjectItemCaseSensitive(root, "context");
    if (context == NULL) {
        mainmenu_set_default_context(states);
        return;
    }

    if (cJSON_IsObject(context)) {
        for (cJSON *item = context->child; item != NULL; item = item->next) {
            int index = mainmenu_context_key_index(item->string);
            if (index >= 0)
                states[index] = cJSON_IsTrue(item);
        }
    }
    else if (cJSON_IsArray(context)) {
        int count = cJSON_GetArraySize(context);
        for (int i = 0; i < count; i++) {
            cJSON *item = cJSON_GetArrayItem(context, i);
            if (!cJSON_IsString(item))
                continue;
            int index = mainmenu_context_key_index(item->valuestring);
            if (index >= 0)
                states[index] = true;
        }
    }
}

static bool mainmenu_read_hotkey_state(cJSON *root)
{
    cJSON *hotkey = cJSON_GetObjectItemCaseSensitive(root, "hotkey");
    return hotkey == NULL || cJSON_IsTrue(hotkey);
}

static bool mainmenu_load_hotkey_state(void)
{
    bool exists = false;
    bool valid = false;
    cJSON *root = mainmenu_load_root(&exists, &valid);
    if (!valid || root == NULL) {
        cJSON_Delete(root);
        return true;
    }

    bool enabled = mainmenu_read_hotkey_state(root);
    cJSON_Delete(root);
    return enabled;
}

static void mainmenu_load_states(bool menu_states[MAINMENU_MENU_COUNT],
                                 bool context_states[MAINMENU_CONTEXT_COUNT])
{
    bool exists = false;
    bool valid = false;
    cJSON *root = mainmenu_load_root(&exists, &valid);
    if (!valid || root == NULL) {
        mainmenu_set_default_menu(menu_states);
        mainmenu_set_default_context(context_states);
        cJSON_Delete(root);
        return;
    }

    mainmenu_read_menu_states(root, menu_states);
    mainmenu_read_context_states(root, context_states);
    cJSON_Delete(root);
}

// The tabs of the home screen (Home > Tabs) in their order, as indexes
// (Recents, Favorites, Games, Expert, Apps, Settings), never none: how many
static int mainmenu_tabsShown(int tabs[MAINMENU_MENU_COUNT])
{
    bool shown[MAINMENU_MENU_COUNT], context[MAINMENU_CONTEXT_COUNT];
    mainmenu_load_states(shown, context);
    int n = 0;
    for (int i = 0; i < MAINMENU_MENU_COUNT; i++)
        if (shown[i])
            tabs[n++] = i;
    if (n == 0)
        tabs[n++] = 2;
    return n;
}

// What Open MainUI shows: the stored states, without an app that is missing.
static void mainmenu_load_shown_states(bool menu_states[MAINMENU_MENU_COUNT],
                                       bool context_states[MAINMENU_CONTEXT_COUNT])
{
    mainmenu_load_states(menu_states, context_states);
    for (int i = 0; i < MAINMENU_CONTEXT_COUNT; i++)
        context_states[i] = context_states[i] && mainmenu_context_available(i);
}

static bool mainmenu_write_root_file(const char *path, cJSON *root)
{
    if (root == NULL || !mainmenu_ensure_config_dir())
        return false;

    char *output = cJSON_Print(root);
    if (output == NULL)
        return false;

    size_t length = strlen(output);
    if (length > MAINMENU_CONFIG_MAX_SIZE) {
        cJSON_free(output);
        return false;
    }

    char temporary[256];
    if (snprintf(temporary, sizeof(temporary), "%s.tmp", path) >=
        (int)sizeof(temporary)) {
        cJSON_free(output);
        return false;
    }

    FILE *fp = fopen(temporary, "wb");
    if (fp == NULL) {
        cJSON_free(output);
        return false;
    }

    bool ok = fwrite(output, 1, length, fp) == length;
    if (ok)
        ok = fwrite("\n", 1, 1, fp) == 1;
    if (ok)
        ok = fflush(fp) == 0;
    if (ok)
        ok = fsync(fileno(fp)) == 0;
    if (fclose(fp) != 0)
        ok = false;
    cJSON_free(output);

    if (!ok) {
        remove(temporary);
        return false;
    }
    if (rename(temporary, path) != 0) {
        remove(temporary);
        return false;
    }
    return true;
}

static bool mainmenu_write_root(cJSON *root)
{
    return mainmenu_write_root_file(MAINMENU_CONFIG_PATH, root);
}

static bool mainmenu_replace_root_section(cJSON *root, const char *name,
                                          cJSON *replacement)
{
    cJSON *old = cJSON_GetObjectItemCaseSensitive(root, name);
    if (old != NULL)
        return cJSON_ReplaceItemInObjectCaseSensitive(root, name, replacement);
    return cJSON_AddItemToObject(root, name, replacement);
}

static bool mainmenu_set_object_alias(cJSON *object, int target_index,
                                      bool enabled, bool context)
{
    bool matched = false;
    for (cJSON *item = object->child; item != NULL;) {
        cJSON *next = item->next;
        int index = context ? mainmenu_context_key_index(item->string)
                            : mainmenu_menu_key_index(item->string);
        if (index == target_index) {
            cJSON *value = cJSON_CreateBool(enabled);
            if (value == NULL)
                return false;

            char *key = item->string;
            item->string = NULL;
            value->string = key;
            if (!cJSON_ReplaceItemViaPointer(object, item, value)) {
                value->string = NULL;
                item->string = key;
                cJSON_Delete(value);
                return false;
            }
            matched = true;
        }
        item = next;
    }

    if (matched)
        return true;
    const char *key = context ? mainmenu_context_keys[target_index]
                              : mainmenu_menu_keys[target_index];
    return cJSON_AddBoolToObject(object, key, enabled) != NULL;
}

static bool mainmenu_set_array_context(cJSON *array, int target_index,
                                       bool enabled)
{
    bool found = false;
    for (int i = cJSON_GetArraySize(array) - 1; i >= 0; i--) {
        cJSON *item = cJSON_GetArrayItem(array, i);
        if (!cJSON_IsString(item) ||
            mainmenu_context_key_index(item->valuestring) != target_index)
            continue;
        found = true;
        if (!enabled)
            cJSON_DeleteItemFromArray(array, i);
    }
    if (enabled && !found) {
        cJSON *value = cJSON_CreateString(mainmenu_context_keys[target_index]);
        if (value == NULL)
            return false;
        if (!cJSON_AddItemToArray(array, value)) {
            cJSON_Delete(value);
            return false;
        }
    }
    return true;
}

static bool mainmenu_add_default_sections(cJSON *root)
{
    bool menu_states[MAINMENU_MENU_COUNT];
    bool context_states[MAINMENU_CONTEXT_COUNT];
    mainmenu_set_default_menu(menu_states);
    mainmenu_set_default_context(context_states);

    cJSON *menu = cJSON_CreateObject();
    cJSON *context = cJSON_CreateObject();
    if (menu == NULL || context == NULL) {
        cJSON_Delete(menu);
        cJSON_Delete(context);
        return false;
    }

    for (int i = 0; i < MAINMENU_MENU_COUNT; i++) {
        if (cJSON_AddBoolToObject(menu, mainmenu_menu_keys[i], menu_states[i]) == NULL) {
            cJSON_Delete(menu);
            cJSON_Delete(context);
            return false;
        }
    }
    for (int i = 0; i < MAINMENU_CONTEXT_COUNT; i++) {
        if (!context_states[i])
            continue;
        if (cJSON_AddBoolToObject(context, mainmenu_context_keys[i], true) == NULL) {
            cJSON_Delete(menu);
            cJSON_Delete(context);
            return false;
        }
    }

    if (cJSON_AddBoolToObject(root, "hotkey", true) == NULL) {
        cJSON_Delete(menu);
        cJSON_Delete(context);
        return false;
    }
    if (!cJSON_AddItemToObject(root, "menu", menu)) {
        cJSON_Delete(menu);
        cJSON_Delete(context);
        return false;
    }
    if (!cJSON_AddItemToObject(root, "context", context)) {
        cJSON_Delete(context);
        return false;
    }
    return true;
}

static bool mainmenu_store_menu_item(int target_index, bool enabled)
{
    bool exists = false;
    bool valid = false;
    cJSON *root = mainmenu_load_root(&exists, &valid);
    if (!valid || root == NULL)
        return false;

    if (!exists && !mainmenu_add_default_sections(root)) {
        cJSON_Delete(root);
        return false;
    }

    cJSON *menu = cJSON_GetObjectItemCaseSensitive(root, "menu");
    bool states[MAINMENU_MENU_COUNT];
    mainmenu_read_menu_states(root, states);
    if (!cJSON_IsObject(menu)) {
        cJSON *replacement = cJSON_CreateObject();
        if (replacement == NULL) {
            cJSON_Delete(root);
            return false;
        }
        for (int i = 0; i < MAINMENU_MENU_COUNT; i++) {
            if (cJSON_AddBoolToObject(replacement, mainmenu_menu_keys[i], states[i]) == NULL) {
                cJSON_Delete(replacement);
                cJSON_Delete(root);
                return false;
            }
        }
        if (!mainmenu_replace_root_section(root, "menu", replacement)) {
            cJSON_Delete(replacement);
            cJSON_Delete(root);
            return false;
        }
        menu = cJSON_GetObjectItemCaseSensitive(root, "menu");
    }
    else if (!mainmenu_menu_object_has_enabled(menu)) {
        for (int i = 0; i < MAINMENU_MENU_COUNT; i++) {
            if (!mainmenu_set_object_alias(menu, i, states[i], false)) {
                cJSON_Delete(root);
                return false;
            }
        }
    }

    bool ok = mainmenu_set_object_alias(menu, target_index, enabled, false) &&
              mainmenu_write_root(root);
    cJSON_Delete(root);
    return ok;
}

static bool mainmenu_store_context_item(int target_index, bool enabled)
{
    bool exists = false;
    bool valid = false;
    cJSON *root = mainmenu_load_root(&exists, &valid);
    if (!valid || root == NULL)
        return false;

    if (!exists && !mainmenu_add_default_sections(root)) {
        cJSON_Delete(root);
        return false;
    }

    // Look editor's switch, on an entry still free: defined with it
    bool look_set = false;
    if (enabled && target_index >= MAINMENU_CUSTOM_FIRST &&
        mainmenu_look_slot(root, &look_set) == target_index && !look_set) {
        cJSON *custom = cJSON_GetObjectItemCaseSensitive(root, "custom");
        if (custom == NULL)
            custom = cJSON_AddObjectToObject(root, "custom");
        cJSON *spec = cJSON_AddObjectToObject(custom, mainmenu_context_keys[target_index]);
        if (cJSON_AddStringToObject(spec, "label", MAINMENU_LOOK_LABEL) == NULL ||
            cJSON_AddStringToObject(spec, "launch", MAINMENU_LOOK_LAUNCH) == NULL) {
            cJSON_Delete(root);
            return false;
        }
    }

    cJSON *context = cJSON_GetObjectItemCaseSensitive(root, "context");
    bool ok = false;
    if (cJSON_IsObject(context)) {
        ok = mainmenu_set_object_alias(context, target_index, enabled, true);
    }
    else if (cJSON_IsArray(context)) {
        ok = mainmenu_set_array_context(context, target_index, enabled);
    }
    else {
        bool states[MAINMENU_CONTEXT_COUNT];
        mainmenu_read_context_states(root, states);
        states[target_index] = enabled;

        cJSON *replacement = cJSON_CreateObject();
        if (replacement != NULL) {
            ok = true;
            for (int i = 0; i < MAINMENU_CONTEXT_COUNT; i++) {
                if (!states[i])
                    continue;
                if (cJSON_AddBoolToObject(replacement,
                                          mainmenu_context_keys[i], true) == NULL) {
                    ok = false;
                    break;
                }
            }
            if (ok)
                ok = mainmenu_replace_root_section(root, "context", replacement);
        }
        if (!ok)
            cJSON_Delete(replacement);
    }

    if (ok)
        ok = mainmenu_write_root(root);
    cJSON_Delete(root);
    return ok;
}

static bool mainmenu_store_hotkey(bool enabled)
{
    bool exists = false;
    bool valid = false;
    cJSON *root = mainmenu_load_root(&exists, &valid);
    if (!valid || root == NULL)
        return false;

    if (!exists && !mainmenu_add_default_sections(root)) {
        cJSON_Delete(root);
        return false;
    }

    cJSON *value = cJSON_CreateBool(enabled);
    if (value == NULL) {
        cJSON_Delete(root);
        return false;
    }

    cJSON *hotkey = cJSON_GetObjectItemCaseSensitive(root, "hotkey");
    bool ok = hotkey != NULL
                  ? cJSON_ReplaceItemInObjectCaseSensitive(root, "hotkey", value)
                  : cJSON_AddItemToObject(root, "hotkey", value);
    if (!ok)
        cJSON_Delete(value);
    else
        ok = mainmenu_write_root(root);

    cJSON_Delete(root);
    return ok;
}

// Tweaks is opened from the Apps tab, from the SELECT menu's Tweaks entry or
// with L1+R1+L2+R2. With all three off it could only be brought back by
// editing main-menu.json on a PC: the last one stays on.
static bool mainmenu_would_lock_out(int menu_off, int context_off, bool hotkey_off)
{
    bool menu_states[MAINMENU_MENU_COUNT];
    bool context_states[MAINMENU_CONTEXT_COUNT];
    mainmenu_load_shown_states(menu_states, context_states);
    bool hotkey = mainmenu_load_hotkey_state();
    // All three off already (a file edited by hand or left by an older
    // version): this switch is not what locks out, and refusing it made
    // every other entry impossible to turn off.
    if (!menu_states[4] && !context_states[10] && !hotkey)
        return false;
    hotkey = hotkey && !hotkey_off;
    if (menu_off >= 0 && menu_off < MAINMENU_MENU_COUNT)
        menu_states[menu_off] = false;
    if (context_off >= 0 && context_off < MAINMENU_CONTEXT_COUNT)
        context_states[context_off] = false;
    return !menu_states[4] && !context_states[10] && !hotkey;
}

static void mainmenu_action_hotkey(void *pt)
{
    ListItem *item = (ListItem *)pt;
    if (item->value == 0 && mainmenu_would_lock_out(-1, -1, true)) {
        item->value = 1;
        return;
    }
    if (!mainmenu_store_hotkey(item->value != 0))
        item->value = mainmenu_load_hotkey_state();
}

static void mainmenu_action_menu_item(void *pt)
{
    ListItem *item = (ListItem *)pt;
    int index = item->action_id;
    if (index < 0 || index >= MAINMENU_MENU_COUNT)
        return;
    if (item->value == 0 && mainmenu_would_lock_out(index, -1, false)) {
        item->value = 1;
        return;
    }
    if (!mainmenu_store_menu_item(index, item->value != 0)) {
        bool menu_states[MAINMENU_MENU_COUNT];
        bool context_states[MAINMENU_CONTEXT_COUNT];
        mainmenu_load_states(menu_states, context_states);
        item->value = menu_states[index];
    }
}

static void mainmenu_action_context_item(void *pt)
{
    ListItem *item = (ListItem *)pt;
    int index = item->action_id;
    if (index < 0 || index >= MAINMENU_CONTEXT_COUNT)
        return;
    if (item->value == 0 && mainmenu_would_lock_out(-1, index, false)) {
        item->value = 1;
        return;
    }
    if (!mainmenu_store_context_item(index, item->value != 0) ||
        !mainmenu_context_available(index)) {
        bool menu_states[MAINMENU_MENU_COUNT];
        bool context_states[MAINMENU_CONTEXT_COUNT];
        mainmenu_load_shown_states(menu_states, context_states);
        item->value = context_states[index];
    }
}

void menu_mainMenuItems(void *_)
{
    (void)_;
    if (!_menu_main_menu_items._created) {
        bool menu_states[MAINMENU_MENU_COUNT];
        bool context_states[MAINMENU_CONTEXT_COUNT];
        mainmenu_load_states(menu_states, context_states);
        _menu_main_menu_items = list_createWithTitle(
            MAINMENU_MENU_COUNT, LIST_SMALL, "Tabs");
        for (int i = 0; i < MAINMENU_MENU_COUNT; i++) {
            char note[STR_MAX];
            snprintf(note, sizeof(note), "Show the %s tab on the home\nscreen.",
                     mainmenu_menu_labels[i]);
            list_addItemWithInfoNote(&_menu_main_menu_items,
                                     (ListItem){
                                         .label = "",
                                         .item_type = TOGGLE,
                                         .value = menu_states[i],
                                         .action_id = i,
                                         .action = mainmenu_action_menu_item},
                                     note);
            strcpy(_menu_main_menu_items.items[i].label, mainmenu_menu_labels[i]);
        }
    }
    menu_stack[++menu_level] = &_menu_main_menu_items;
    header_changed = true;
}

void menu_mainContextItems(void *_)
{
    (void)_;
    if (!_menu_main_context_items._created) {
        bool menu_states[MAINMENU_MENU_COUNT];
        bool context_states[MAINMENU_CONTEXT_COUNT];
        mainmenu_load_shown_states(menu_states, context_states);
        bool exists = false, valid = false, look_set = false;
        cJSON *root = mainmenu_load_root(&exists, &valid);
        const int look = valid ? mainmenu_look_slot(root, &look_set) : -1;
        _menu_main_context_items = list_createWithTitle(
            MAINMENU_CONTEXT_LIST_COUNT, LIST_SMALL, "SELECT menu");
        for (int i = 0; i < MAINMENU_CONTEXT_COUNT; i++) {
            ListItem item = {.label = "",
                             .item_type = TOGGLE,
                             .value = context_states[i],
                             .action_id = i,
                             .action = mainmenu_action_context_item};
            if (i == 2 && !mainmenu_context_available(i))
                list_addItemWithInfoNote(&_menu_main_context_items, item,
                                         "Search is not installed. Install it\n"
                                         "from the Package Manager (Apps) to\n"
                                         "show it in the SELECT menu.");
            else if (i == look)
                list_addItemWithInfoNote(&_menu_main_context_items, item,
                                         "Show Look editor (Tweaks > Look) in the\n"
                                         "SELECT menu of the home screen: colors\n"
                                         "and style in one step. Default: on.");
            else if (i >= 11 && !mainmenu_context_available(i))
                list_addItemWithInfoNote(&_menu_main_context_items, item,
                                         "Not defined: give it a label and a\n"
                                         "launch command under \"custom\" in\n"
                                         "config/main-menu.json to show it.");
            else {
                // Every entry says what it is (4.5.1, Amiga500).
                char note[STR_MAX];
                if (i >= 11)
                    snprintf(note, sizeof(note), "Show your own entry (\"custom\" in\n"
                                                 "config/main-menu.json) in the SELECT\n"
                                                 "menu of the home screen.");
                else if (i == 1)
                    snprintf(note, sizeof(note), "Show Refresh all roms (scan every\n"
                                                 "game list again) in the SELECT menu\n"
                                                 "of the home screen.");
                else
                    snprintf(note, sizeof(note), "Show %s in the SELECT menu of the\n"
                                                 "home screen.",
                             mainmenu_context_labels[i]);
                list_addItemWithInfoNote(&_menu_main_context_items, item, note);
            }
            // a custom entry by the name it has in the menu
            char *label = _menu_main_context_items.items[i].label;
            if (i == look)
                strcpy(label, MAINMENU_LOOK_LABEL);
            else if (i < MAINMENU_CUSTOM_FIRST || !mainmenu_custom_label(root, i, label, STR_MAX))
                strcpy(label, mainmenu_context_labels[i]);
        }
        cJSON_Delete(root);
        list_addItemWithInfoNote(
            &_menu_main_context_items,
            (ListItem){
                .label = "L+R+L2+R2 shows all entries",
                .item_type = TOGGLE,
                .value = mainmenu_load_hotkey_state(),
                .action = mainmenu_action_hotkey},
            "Holding L, R, L2 and R2 on the home\n"
            "screen opens this menu with every entry,\n"
            "also the hidden ones: a way back if you\n"
            "hid too much. Default: on.");
    }
    menu_stack[++menu_level] = &_menu_main_context_items;
    header_changed = true;
}

/* ---- Console view: console-view.json (Open MainUI 1.1.0 rc7) ----
 *
 * "games" and "expert" pick how those screens show the consoles: "grid"
 * (the stock grid, also when the file or the key is missing), "carousel"
 * or "list". "thumbs" names the folder of the console pictures used by the
 * carousel and the list; without it they show the theme's pictures. Every
 * other key (count, menu, carousel, list...) is kept as written. A file
 * that can't be read is left alone.
 */
#define CONSOLEVIEW_CONFIG_PATH MAINMENU_CONFIG_DIR "/console-view.json"
#define CONSOLEVIEW_GAMES 0
#define CONSOLEVIEW_EXPERT 1
#define CONSOLEVIEW_GRID 0
#define CONSOLEVIEW_CAROUSEL 1
#define CONSOLEVIEW_LIST 2
#define CONSOLEVIEW_LAYOUT_COUNT 3
#ifndef CONSOLEVIEW_THUMBS_PARENT
#define CONSOLEVIEW_THUMBS_PARENT "/mnt/SDCARD/miyoo/app"
#endif
#define CONSOLEVIEW_THUMBS_DIR CONSOLEVIEW_THUMBS_PARENT "/consoles"
#ifndef CONSOLEVIEW_SET_CMD
#define CONSOLEVIEW_SET_CMD "sh /mnt/SDCARD/.tmp_update/script/console_pictures.sh set "
#endif
// Console pictures: the theme's, KyleBing's, RedOnion's, its realistic ones,
// another folder written in the file by hand
#define CONSOLEVIEW_THUMBS_THEME 0
#define CONSOLEVIEW_THUMBS_KYLEBING 1
#define CONSOLEVIEW_THUMBS_REDONION 2
#define CONSOLEVIEW_THUMBS_REALISTIC 3
#define CONSOLEVIEW_THUMBS_OTHER 4

static const char *consoleview_screen_keys[2] = {"games", "expert"};
static const char *consoleview_layout_keys[CONSOLEVIEW_LAYOUT_COUNT] = {
    "grid", "carousel", "list"};

static int consoleview_layout_of(cJSON *root, int screen)
{
    cJSON *value = cJSON_GetObjectItemCaseSensitive(root, consoleview_screen_keys[screen]);
    if (!cJSON_IsString(value))
        return CONSOLEVIEW_GRID;
    for (int i = 0; i < CONSOLEVIEW_LAYOUT_COUNT; i++)
        if (strcmp(value->valuestring, consoleview_layout_keys[i]) == 0)
            return i;
    return CONSOLEVIEW_GRID;
}

static int consoleview_layout(int screen)
{
    if (screen != CONSOLEVIEW_GAMES && screen != CONSOLEVIEW_EXPERT)
        return CONSOLEVIEW_GRID;
    bool exists = false;
    bool valid = false;
    cJSON *root = mainmenu_load_root_file(CONSOLEVIEW_CONFIG_PATH, &exists, &valid);
    int layout = valid && root != NULL ? consoleview_layout_of(root, screen) : CONSOLEVIEW_GRID;
    cJSON_Delete(root);
    return layout;
}

// The folders of the sets; the last two are made by console_pictures.sh the
// first time they are chosen
static const char *const consoleview_thumbs_dirs[CONSOLEVIEW_THUMBS_OTHER] = {
    "", CONSOLEVIEW_THUMBS_DIR, CONSOLEVIEW_THUMBS_DIR "-redonion", CONSOLEVIEW_THUMBS_DIR "-realistic"};

// The folder written by hand, to go back to it from the other choices
static char consoleview_other_thumbs[STR_MAX];

static int consoleview_thumbs_in(cJSON *root)
{
    cJSON *thumbs = cJSON_GetObjectItemCaseSensitive(root, "thumbs");
    if (!cJSON_IsString(thumbs) || thumbs->valuestring[0] == '\0')
        return CONSOLEVIEW_THUMBS_THEME;
    for (int i = CONSOLEVIEW_THUMBS_KYLEBING; i < CONSOLEVIEW_THUMBS_OTHER; i++)
        if (strcmp(thumbs->valuestring, consoleview_thumbs_dirs[i]) == 0)
            return i;
    snprintf(consoleview_other_thumbs, sizeof(consoleview_other_thumbs), "%s", thumbs->valuestring);
    return CONSOLEVIEW_THUMBS_OTHER;
}

static int consoleview_thumbs(void)
{
    bool exists = false;
    bool valid = false;
    cJSON *root = mainmenu_load_root_file(CONSOLEVIEW_CONFIG_PATH, &exists, &valid);
    int thumbs = valid && root != NULL ? consoleview_thumbs_in(root) : CONSOLEVIEW_THUMBS_THEME;
    cJSON_Delete(root);
    return thumbs;
}

// True when the file holds nothing but the grid for both screens.
static bool consoleview_is_stock(cJSON *root)
{
    for (cJSON *item = root->child; item != NULL; item = item->next) {
        if (item->string == NULL)
            return false;
        int screen = strcmp(item->string, "games") == 0    ? CONSOLEVIEW_GAMES
                     : strcmp(item->string, "expert") == 0 ? CONSOLEVIEW_EXPERT
                                                           : -1;
        if (screen < 0 || !cJSON_IsString(item) ||
            strcmp(item->valuestring, "grid") != 0)
            return false;
    }
    return true;
}

// Writes the root back, or removes the file when it is only the stock grid.
static bool consoleview_save(cJSON *root)
{
    if (consoleview_is_stock(root))
        return remove(CONSOLEVIEW_CONFIG_PATH) == 0 || errno == ENOENT;
    return mainmenu_write_root_file(CONSOLEVIEW_CONFIG_PATH, root);
}

// Names the folder of the choice in "thumbs", which goes for the theme's.
static bool consoleview_store_thumbs(int choice)
{
    bool exists = false;
    bool valid = false;
    cJSON *root = mainmenu_load_root_file(CONSOLEVIEW_CONFIG_PATH, &exists, &valid);
    if (!valid || root == NULL) {
        cJSON_Delete(root);
        return false;
    }

    bool ok = true;
    if (choice == CONSOLEVIEW_THUMBS_THEME) {
        cJSON_DeleteItemFromObjectCaseSensitive(root, "thumbs");
    }
    else if (choice != consoleview_thumbs_in(root)) {
        const char *folder = choice < CONSOLEVIEW_THUMBS_OTHER ? consoleview_thumbs_dirs[choice] : consoleview_other_thumbs;
        if (choice == CONSOLEVIEW_THUMBS_KYLEBING) {
            mkdir(CONSOLEVIEW_THUMBS_PARENT, 0755);
            mkdir(CONSOLEVIEW_THUMBS_DIR, 0755);
        }
        cJSON *value = folder[0] != '\0' ? cJSON_CreateString(folder) : NULL;
        ok = value != NULL;
        if (ok) {
            ok = cJSON_GetObjectItemCaseSensitive(root, "thumbs") != NULL
                     ? cJSON_ReplaceItemInObjectCaseSensitive(root, "thumbs", value)
                     : cJSON_AddItemToObject(root, "thumbs", value);
            if (!ok)
                cJSON_Delete(value);
        }
    }
    if (ok)
        ok = consoleview_save(root);
    cJSON_Delete(root);
    return ok;
}

static bool consoleview_store_layout(int screen, int layout)
{
    if ((screen != CONSOLEVIEW_GAMES && screen != CONSOLEVIEW_EXPERT) ||
        layout < 0 || layout >= CONSOLEVIEW_LAYOUT_COUNT)
        return false;
    bool exists = false;
    bool valid = false;
    cJSON *root = mainmenu_load_root_file(CONSOLEVIEW_CONFIG_PATH, &exists, &valid);
    if (!valid || root == NULL) {
        cJSON_Delete(root);
        return false;
    }

    const char *key = consoleview_screen_keys[screen];
    cJSON *value = cJSON_CreateString(consoleview_layout_keys[layout]);
    bool ok = value != NULL;
    if (ok) {
        ok = cJSON_GetObjectItemCaseSensitive(root, key) != NULL
                 ? cJSON_ReplaceItemInObjectCaseSensitive(root, key, value)
                 : cJSON_AddItemToObject(root, key, value);
        if (!ok)
            cJSON_Delete(value);
    }
    if (ok)
        ok = consoleview_save(root);
    cJSON_Delete(root);
    return ok;
}

/* Apps as a list or a grid (Open MainUI 1.2.1): "apps": "grid" in
 * console-view.json, only that exact string; anything else is the list.
 * RedOnion's default is the grid (migration 00044, which writes the key
 * when it is missing), so the list is written too: "apps": "list".
 * The grid's Wrap around and Grid navigation ("grid" section) apply to it. */
#define CONSOLEVIEW_APPS_LIST 0
#define CONSOLEVIEW_APPS_GRID 1

static int consoleview_apps_view_of(cJSON *root)
{
    cJSON *value = cJSON_GetObjectItemCaseSensitive(root, "apps");
    return cJSON_IsString(value) && strcmp(value->valuestring, "grid") == 0
               ? CONSOLEVIEW_APPS_GRID
               : CONSOLEVIEW_APPS_LIST;
}

static int consoleview_apps_view(void)
{
    bool exists = false;
    bool valid = false;
    cJSON *root = mainmenu_load_root_file(CONSOLEVIEW_CONFIG_PATH, &exists, &valid);
    int view = valid && root != NULL ? consoleview_apps_view_of(root) : CONSOLEVIEW_APPS_LIST;
    cJSON_Delete(root);
    return view;
}

static bool consoleview_store_apps_view(int view)
{
    if (view != CONSOLEVIEW_APPS_LIST && view != CONSOLEVIEW_APPS_GRID)
        return false;
    bool exists = false;
    bool valid = false;
    cJSON *root = mainmenu_load_root_file(CONSOLEVIEW_CONFIG_PATH, &exists, &valid);
    if (!valid || root == NULL) {
        cJSON_Delete(root);
        return false;
    }
    cJSON *value = cJSON_CreateString(view == CONSOLEVIEW_APPS_GRID ? "grid" : "list");
    bool ok = value != NULL;
    if (ok) {
        ok = cJSON_GetObjectItemCaseSensitive(root, "apps") != NULL
                 ? cJSON_ReplaceItemInObjectCaseSensitive(root, "apps", value)
                 : cJSON_AddItemToObject(root, "apps", value);
        if (!ok)
            cJSON_Delete(value);
    }
    if (ok)
        ok = consoleview_save(root);
    cJSON_Delete(root);
    return ok;
}

/* Look options of console-view.json (Open MainUI 1.1.0 rc8). Each one is a
 * key at the root or in "carousel" (and "grid" for wrap), with the values
 * Tweaks offers: the first has no text, which removes the key so Open MainUI
 * uses its own default (its defaults change between versions). A value is
 * written as a boolean ("true", "false"), a number, or else a string. A key
 * whose value Tweaks doesn't offer shows as the first one and is kept until
 * the option is changed; a section left empty is removed. */
// The section of game menus (gamemenu_sections) kept in console-view.json.
#define GAMEMENU_CONSOLES 5

#define CONSOLEVIEW_OPTION_COUNT 19
#define CONSOLEVIEW_COUNT 0
#define CONSOLEVIEW_LABELS 1
#define CONSOLEVIEW_SELECTION 2
#define CONSOLEVIEW_OPACITY 3
#define CONSOLEVIEW_ANIMATION 4
#define CONSOLEVIEW_WRAP 5
#define CONSOLEVIEW_EASING 6
#define CONSOLEVIEW_DURATION 7
#define CONSOLEVIEW_REPEAT 8
#define CONSOLEVIEW_SCALE 9
#define CONSOLEVIEW_GAP 10
#define CONSOLEVIEW_OFFSET 11
#define CONSOLEVIEW_PADDING 12
#define CONSOLEVIEW_VSYNC 13
#define CONSOLEVIEW_GRID_NAV 14
#define CONSOLEVIEW_FOLDER_ICON 15
#define CONSOLEVIEW_SIZE 16
#define CONSOLEVIEW_ROW_ICON 17
#define CONSOLEVIEW_LONG_LABELS 18 // Open MainUI 2.0.0

typedef struct {
    const char *sections[2]; // NULL: the root
    int section_count;
    const char *key;
    int count;
    const char *values[8];
} ConsoleViewOption;

static const ConsoleViewOption consoleview_options[CONSOLEVIEW_OPTION_COUNT] = {
    {{NULL}, 1, "count", 2, {NULL, "false"}},
    {{"carousel"}, 1, "labels", 2, {NULL, "false"}},
    {{"carousel"}, 1, "selection", 4, {NULL, "false", "#FFFFFF1F", "#FFFFFF38"}},
    {{"carousel"}, 1, "opacity_unselected", 3, {"1", NULL, "0.3"}},
    {{"carousel"}, 1, "animation", 2, {NULL, "none"}},
    {{"carousel", "grid"}, 2, "wrap", 2, {NULL, "false"}},
    {{"carousel"}, 1, "easing", 2, {NULL, "smooth"}},
    {{"carousel"}, 1, "duration_ms", 6, {"100", "150", NULL, "240", "300", "400"}},
    {{"carousel"}, 1, "repeat_ms", 4, {NULL, "100", "200", "300"}},
    {{"carousel"}, 1, "scale_unselected", 4, {"1", "0.85", NULL, "0.6"}},
    {{"carousel"}, 1, "gap", 6, {"0", "16", "32", NULL, "48", "64"}},
    {{"carousel"}, 1, "offset_y", 5, {"-40", "-20", NULL, "20", "40"}},
    {{"carousel"}, 1, "selection_padding", 5, {"0", "8", NULL, "16", "24"}},
    {{"carousel"}, 1, "vsync", 2, {NULL, "false"}},
    {{"grid"}, 1, "navigation", 2, {NULL, "stock"}},
    {{"list"}, 1, "folder_icon", 2, {NULL, "false"}},
    {{"carousel"}, 1, "scale", 4, {NULL, "0.85", "0.7", "0.5"}},
    {{"list"}, 1, "row_icon", 3, {"folder", "console", "none"}},
    {{"grid"}, 1, "long_labels", 2, {NULL, "start"}},
};

static cJSON *consoleview_value_json(const char *text)
{
    if (text[0] == '[')
        return cJSON_Parse(text);
    if (strcmp(text, "true") == 0)
        return cJSON_CreateTrue();
    if (strcmp(text, "false") == 0)
        return cJSON_CreateFalse();
    if (isdigit((unsigned char)text[0]) || text[0] == '-')
        return cJSON_CreateNumber(atof(text));
    return cJSON_CreateString(text);
}

static bool consoleview_value_matches(const cJSON *item, const char *text)
{
    if (text[0] == '[') {
        cJSON *want = cJSON_Parse(text);
        bool same = want != NULL && cJSON_Compare(item, want, true);
        cJSON_Delete(want);
        return same;
    }
    if (strcmp(text, "true") == 0)
        return cJSON_IsTrue(item);
    if (strcmp(text, "false") == 0)
        return cJSON_IsFalse(item);
    if (isdigit((unsigned char)text[0]) || text[0] == '-') {
        double want = atof(text);
        return cJSON_IsNumber(item) && item->valuedouble > want - 0.001 &&
               item->valuedouble < want + 0.001;
    }
    return cJSON_IsString(item) && strcmp(item->valuestring, text) == 0;
}

// The choice that writes nothing (NULL): Open MainUI's own default. It is
// listed among the others in order (Slide time: 100, 150, 180 ms...), named
// by what it does instead of "Default", and a value already written that
// equals it (0.7, 180 from migration 00026) is shown as it.
static int consoleview_default_index(int option)
{
    const ConsoleViewOption *o = &consoleview_options[option];
    for (int i = 0; i < o->count; i++)
        if (o->values[i] == NULL)
            return i;
    return 0;
}

static int consoleview_option_of(cJSON *root, int option)
{
    const ConsoleViewOption *o = &consoleview_options[option];
    cJSON *where = o->sections[0] ? cJSON_GetObjectItemCaseSensitive(root, o->sections[0]) : root;
    cJSON *item = cJSON_IsObject(where) ? cJSON_GetObjectItemCaseSensitive(where, o->key) : NULL;
    if (item != NULL)
        for (int i = 0; i < o->count; i++)
            if (o->values[i] != NULL && consoleview_value_matches(item, o->values[i]))
                return i;
    // List row icons (Open MainUI's list.row_icon): without a valid one, the
    // older "folder_icon": false still means no icon, as Open MainUI reads it.
    if (option == CONSOLEVIEW_ROW_ICON && cJSON_IsObject(where) &&
        cJSON_IsFalse(cJSON_GetObjectItemCaseSensitive(where, "folder_icon")))
        return 2; // None
    return consoleview_default_index(option);
}

static int consoleview_option(int option)
{
    if (option < 0 || option >= CONSOLEVIEW_OPTION_COUNT)
        return 0;
    bool exists = false;
    bool valid = false;
    cJSON *root = mainmenu_load_root_file(CONSOLEVIEW_CONFIG_PATH, &exists, &valid);
    int value = valid && root != NULL ? consoleview_option_of(root, option)
                                      : consoleview_default_index(option);
    cJSON_Delete(root);
    return value;
}

static bool consoleview_set_in(cJSON *object, const char *key, const char *text)
{
    if (text == NULL) {
        cJSON_DeleteItemFromObjectCaseSensitive(object, key);
        return true;
    }
    cJSON *value = consoleview_value_json(text);
    if (value == NULL)
        return false;
    bool ok = cJSON_GetObjectItemCaseSensitive(object, key) != NULL
                  ? cJSON_ReplaceItemInObjectCaseSensitive(object, key, value)
                  : cJSON_AddItemToObject(object, key, value);
    if (!ok)
        cJSON_Delete(value);
    return ok;
}

static bool consoleview_store_option(int option, int value)
{
    if (option < 0 || option >= CONSOLEVIEW_OPTION_COUNT)
        return false;
    const ConsoleViewOption *o = &consoleview_options[option];
    if (value < 0 || value >= o->count)
        return false;
    bool exists = false;
    bool valid = false;
    cJSON *root = mainmenu_load_root_file(CONSOLEVIEW_CONFIG_PATH, &exists, &valid);
    if (!valid || root == NULL) {
        cJSON_Delete(root);
        return false;
    }
    const char *text = o->values[value];
    bool ok = true;
    for (int i = 0; ok && i < o->section_count; i++) {
        const char *name = o->sections[i];
        if (name == NULL) {
            ok = consoleview_set_in(root, o->key, text);
            continue;
        }
        cJSON *section = cJSON_GetObjectItemCaseSensitive(root, name);
        if (section != NULL && !cJSON_IsObject(section)) {
            ok = false; // not ours to replace
            break;
        }
        if (section == NULL) {
            if (text == NULL)
                continue;
            section = cJSON_AddObjectToObject(root, name);
            if (section == NULL) {
                ok = false;
                break;
            }
        }
        ok = consoleview_set_in(section, o->key, text);
        // List row icons: folder_icon follows the choice, false with None and
        // gone otherwise. An Open MainUI without row_icon (1.2.0 rc7) reads
        // only folder_icon, so None hides the icons there too; with row_icon,
        // a valid one wins over it.
        if (ok && option == CONSOLEVIEW_ROW_ICON)
            ok = consoleview_set_in(section, "folder_icon", value == 2 ? "false" : NULL);
        if (ok && section->child == NULL)
            cJSON_DeleteItemFromObjectCaseSensitive(root, name);
    }
    if (ok)
        ok = consoleview_save(root);
    cJSON_Delete(root);
    return ok;
}

static void consoleview_update_enabled(void);
static void menu_listSection(void *pt);

static void consoleview_action_option(void *pt)
{
    ListItem *item = (ListItem *)pt;
    if (!consoleview_store_option(item->action_id, item->value))
        item->value = consoleview_option(item->action_id);
    consoleview_update_enabled();
}

// runtime.sh keeps /tmp/console-position.json (the console last selected in
// Games and Expert, Open MainUI rc10) on the SD card across a shutdown while
// this flag exists.
#define CONSOLEVIEW_REMEMBER_FLAG MAINMENU_CONFIG_DIR "/.rememberConsole"

static bool consoleview_remembers(void)
{
    return access(CONSOLEVIEW_REMEMBER_FLAG, F_OK) == 0;
}

static bool consoleview_store_remember(bool on)
{
    if (!on)
        return remove(CONSOLEVIEW_REMEMBER_FLAG) == 0 || errno == ENOENT;
    FILE *fp = fopen(CONSOLEVIEW_REMEMBER_FLAG, "w");
    if (fp == NULL)
        return false;
    return fclose(fp) == 0;
}

static void consoleview_action_remember(void *pt)
{
    ListItem *item = (ListItem *)pt;
    if (!consoleview_store_remember(item->value != 0))
        item->value = consoleview_remembers();
}

void _runCommandPopup(const char *tool_name, const char *_cmd); // tools.h

static void consoleview_action_thumbs(void *pt)
{
    ListItem *item = (ListItem *)pt;
    bool there = true;
    if (item->value == CONSOLEVIEW_THUMBS_REDONION || item->value == CONSOLEVIEW_THUMBS_REALISTIC) {
        // They come out of their archive the first time, which takes a few
        // seconds; not there afterwards (SD card full): the choice stays
        char ready[STR_MAX];
        snprintf(ready, sizeof(ready), "%s/.ready", consoleview_thumbs_dirs[item->value]);
        there = is_file(ready);
        if (!there) {
            _runCommandPopup("Console pictures", item->value == CONSOLEVIEW_THUMBS_REDONION ? CONSOLEVIEW_SET_CMD "redonion" : CONSOLEVIEW_SET_CMD "realistic");
            there = is_file(ready);
        }
    }
    if (!there || !consoleview_store_thumbs(item->value))
        item->value = consoleview_thumbs();
}

// The console views an option of the Console view menu acts on. While
// neither Games nor Expert uses one of them, the option is greyed out and
// skipped; it keeps its value for when that view is chosen again.
#define CONSOLEVIEW_FOR_GRID (1 << CONSOLEVIEW_GRID)
#define CONSOLEVIEW_FOR_CAROUSEL (1 << CONSOLEVIEW_CAROUSEL)
#define CONSOLEVIEW_FOR_LIST (1 << CONSOLEVIEW_LIST)
#define CONSOLEVIEW_FOR_ALL (CONSOLEVIEW_FOR_GRID | CONSOLEVIEW_FOR_CAROUSEL | CONSOLEVIEW_FOR_LIST)
// Console pictures: the carousel and the list (the grid always uses the
// theme's pictures).
#define CONSOLEVIEW_THUMBS_VIEWS (CONSOLEVIEW_FOR_CAROUSEL | CONSOLEVIEW_FOR_LIST)

// From the section the option is stored in: "carousel", "grid" or "list"
// (Wrap around is in both "carousel" and "grid"); one at the root of
// console-view.json (Game count, Console menu) applies to every view.
static int consoleview_option_views(int option)
{
    if (option < 0 || option >= CONSOLEVIEW_OPTION_COUNT)
        return CONSOLEVIEW_FOR_ALL;
    const ConsoleViewOption *opt = &consoleview_options[option];
    int views = 0;
    for (int s = 0; s < opt->section_count; s++) {
        if (opt->sections[s] == NULL)
            return CONSOLEVIEW_FOR_ALL;
        for (int v = 0; v < CONSOLEVIEW_LAYOUT_COUNT; v++) {
            if (strcmp(opt->sections[s], consoleview_layout_keys[v]) == 0)
                views |= 1 << v;
        }
    }
    return views != 0 ? views : CONSOLEVIEW_FOR_ALL;
}

// The Apps grid uses the grid's options too (Wrap around, Grid navigation),
// but not Grid: long names: only Games and Expert
static int consoleview_used_views(void)
{
    return (1 << consoleview_layout(CONSOLEVIEW_GAMES)) |
           (1 << consoleview_layout(CONSOLEVIEW_EXPERT)) |
           (consoleview_apps_view() == CONSOLEVIEW_APPS_GRID ? 1 << CONSOLEVIEW_GRID : 0);
}

// An On/Off option shown as a switch: the option's first value, the
// default, is On.
static void consoleview_action_switch(void *pt)
{
    ListItem *item = (ListItem *)pt;
    if (!consoleview_store_option(item->action_id, item->value ? 0 : 1))
        item->value = !consoleview_option(item->action_id);
}

// Greys out what neither Games nor Expert uses: in Console view the options
// of a view they don't show, in Home screen the two carousel menus.
void menu_carouselLook(void *_);
void menu_carouselMovement(void *_);

// Also: Slide motion and Slide time only with a slide (Animation not None),
// Selection box padding only with a box (Selection box not Off).
static void consoleview_update_list(List *list, int used)
{
    bool slide = consoleview_option(CONSOLEVIEW_ANIMATION) != 1; // Slide, None
    bool box = consoleview_option(CONSOLEVIEW_SELECTION) != 1;   // Theme, Off, Light, Bright
    for (int i = 0; i < list->item_count; i++) {
        ListItem *item = &list->items[i];
        if (item->action == consoleview_action_option || item->action == consoleview_action_switch) {
            bool off = (consoleview_option_views(item->action_id) & used) == 0;
            if (item->action_id == CONSOLEVIEW_EASING || item->action_id == CONSOLEVIEW_DURATION)
                off = off || !slide;
            else if (item->action_id == CONSOLEVIEW_PADDING)
                off = off || !box;
            else if (item->action_id == CONSOLEVIEW_LONG_LABELS)
                off = consoleview_layout(CONSOLEVIEW_GAMES) != CONSOLEVIEW_GRID &&
                      consoleview_layout(CONSOLEVIEW_EXPERT) != CONSOLEVIEW_GRID;
            item->disabled = off;
        }
        else if (item->action == consoleview_action_thumbs)
            item->disabled = (CONSOLEVIEW_THUMBS_VIEWS & used) == 0;
        else if (item->action == menu_carouselLook || item->action == menu_carouselMovement)
            item->disabled = (CONSOLEVIEW_FOR_CAROUSEL & used) == 0;
    }
}

static void consoleview_update_enabled(void)
{
    int used = consoleview_used_views();
    if (_menu_console_view._created)
        consoleview_update_list(&_menu_console_view, used);
    if (_menu_home_screen._created)
        consoleview_update_list(&_menu_home_screen, used);
    if (_menu_carousel_look._created)
        consoleview_update_list(&_menu_carousel_look, used);
    if (_menu_carousel_movement._created)
        consoleview_update_list(&_menu_carousel_movement, used);
}

static void consoleview_action_layout(void *pt)
{
    ListItem *item = (ListItem *)pt;
    int screen = item->action_id;
    if (!consoleview_store_layout(screen, item->value))
        item->value = consoleview_layout(screen);
    consoleview_update_enabled();
}

static void consoleview_action_apps_view(void *pt)
{
    ListItem *item = (ListItem *)pt;
    if (!consoleview_store_apps_view(item->value))
        item->value = consoleview_apps_view();
    consoleview_update_enabled();
}

static ListItem *item_gamesTabView(List *l)
{
    return list_addItemWithInfoNote(
        l,
        (ListItem){
            .label = "Games tab view",
            .item_type = MULTIVALUE,
            .value_max = CONSOLEVIEW_LAYOUT_COUNT - 1,
            .value_labels = {"Grid (default)", "Carousel", "List"},
            .value = consoleview_layout(CONSOLEVIEW_GAMES),
            .action_id = CONSOLEVIEW_GAMES,
            .action = consoleview_action_layout},
        "How Games shows the consoles: the grid,\n"
        "a carousel or a list. Options of a view\n"
        "that neither Games nor Expert uses are\n"
        "greyed out.");
}

void menu_consolePage(void *_)
{
    (void)_;
    if (!_menu_console_view._created) {
        _menu_console_view = list_createWithTitle(12, LIST_SMALL, "Console view");
        list_addItemWithInfoNote(
            &_menu_console_view,
            (ListItem){
                .label = "Expert tab view",
                .item_type = MULTIVALUE,
                .value_max = CONSOLEVIEW_LAYOUT_COUNT - 1,
                .value_labels = {"Grid (default)", "Carousel", "List"},
                .value = consoleview_layout(CONSOLEVIEW_EXPERT),
                .action_id = CONSOLEVIEW_EXPERT,
                .action = consoleview_action_layout},
            "How Expert shows the consoles: the grid,\n"
            "a carousel or a list. Options of a view\n"
            "that neither Games nor Expert uses are\n"
            "greyed out.");
        list_addItemWithInfoNote(
            &_menu_console_view,
            (ListItem){
                .label = "Remember last console",
                .item_type = TOGGLE,
                .value = consoleview_remembers(),
                .action = consoleview_action_remember},
            "Games and Expert start on the console\n"
            "you used last, also after turning the\n"
            "device off.");
        list_addItemWithInfoNote(
            &_menu_console_view,
            (ListItem){
                .label = "Game count",
                .item_type = TOGGLE,
                .value = !consoleview_option(CONSOLEVIEW_COUNT),
                .action_id = CONSOLEVIEW_COUNT,
                .action = consoleview_action_switch},
            "Show the number of games\n"
            "under each console.");
        list_addItemWithInfoNote(
            &_menu_console_view,
            (ListItem){
                .label = "SELECT menu on consoles...",
                .action_id = GAMEMENU_CONSOLES,
                .action = menu_listSection},
            "Which actions the SELECT menu on the\n"
            "consoles of Games and Expert shows.");
        list_addItemWithInfoNote(
            &_menu_console_view,
            (ListItem){
                .label = "Wrap around",
                .item_type = TOGGLE,
                .value = !consoleview_option(CONSOLEVIEW_WRAP),
                .action_id = CONSOLEVIEW_WRAP,
                .action = consoleview_action_switch},
            "From the last console go on to the\n"
            "first, in the carousel and the grid.\n"
            "Off: stops at the first and last console,\n"
            "and UP/DOWN stop at the grid's top and\n"
            "bottom rows.");
        list_addItemWithInfoNote(
            &_menu_console_view,
            (ListItem){
                .label = "Grid navigation",
                .item_type = MULTIVALUE,
                .value_max = 1,
                .value_labels = {"Linear (default)", "Stock"},
                .value = consoleview_option(CONSOLEVIEW_GRID_NAV),
                .action_id = CONSOLEVIEW_GRID_NAV,
                .action = consoleview_action_option},
            "Linear: LEFT/RIGHT go through the consoles\n"
            "in order; UP/DOWN stop at the top and\n"
            "bottom row. Stock: like the original\n"
            "MainUI, a page at a time at the row's\n"
            "end, UP/DOWN go round within the page\n"
            "(not with Wrap around Off).");
        list_addItemWithInfoNote(
            &_menu_console_view,
            (ListItem){
                .label = "Grid: long names",
                .item_type = MULTIVALUE,
                .value_max = 1,
                .value_labels = {"Centered (default)", "From the start"},
                .value = consoleview_option(CONSOLEVIEW_LONG_LABELS),
                .action_id = CONSOLEVIEW_LONG_LABELS,
                .action = consoleview_action_option},
            "The long console names in the grid of\n"
            "Games and Expert. From the start: the\n"
            "selected one scrolls if long names do\n"
            "in the game lists (Games > Text and\n"
            "scrolling).");
        list_addItemWithInfoNote(
            &_menu_console_view,
            (ListItem){
                .label = "Console pictures",
                .item_type = MULTIVALUE,
                .value_max = consoleview_thumbs() == CONSOLEVIEW_THUMBS_OTHER ? 4 : 3,
                .value_labels = {"Theme's", "KyleBing's (default)", "RedOnion", "Realistic", "Your folder"},
                .value = consoleview_thumbs(),
                .action = consoleview_action_thumbs},
            "The pictures of Carousel and List.\n"
            "KyleBing's: those in miyoo/app/consoles,\n"
            "where yours can go too, named after the\n"
            "Emu folder (gba.png, psx.png...). With\n"
            "the theme's the list has none. The Games\n"
            "grid: Look > Icons > Apply icon pack.");
        list_addItemWithInfoNote(
            &_menu_console_view,
            (ListItem){
                .label = "List: row icons",
                .item_type = MULTIVALUE,
                .value_max = 2,
                .value_labels = {"Folder", "Console (default)", "None"},
                .value = consoleview_option(CONSOLEVIEW_ROW_ICON),
                .action_id = CONSOLEVIEW_ROW_ICON,
                .action = consoleview_action_option},
            "The icon beside each console in the List\n"
            "view: a folder, the console's picture\n"
            "(the carousel's), or none.");
        list_addItemWithInfoNote(
            &_menu_console_view,
            (ListItem){
                .label = "Vertical position",
                .item_type = MULTIVALUE,
                .value_max = 4,
                .value_labels = {"Up 40 px", "Up 20 px", "Centered (default)", "Down 20 px", "Down 40 px"},
                .value = consoleview_option(CONSOLEVIEW_OFFSET),
                .action_id = CONSOLEVIEW_OFFSET,
                .action = consoleview_action_option},
            "Moves the carousel's pictures and their\n"
            "names up or down, to fit consoles with\n"
            "taller or wider pictures. Greyed out\n"
            "while no tab uses the carousel.");
        list_addItemWithInfoNote(
            &_menu_console_view,
            (ListItem){.label = "Carousel look...", .action = menu_carouselLook},
            "Names, selection box, size and spacing\n"
            "of the consoles in the carousel. Greyed\n"
            "out while no tab uses the carousel.");
        list_addItemWithInfoNote(
            &_menu_console_view,
            (ListItem){.label = "Carousel movement...", .action = menu_carouselMovement},
            "How the carousel slides: animation,\n"
            "time, moves while holding, VSync. Greyed\n"
            "out while no tab uses the carousel.");
        consoleview_update_enabled();
    }
    menu_stack[++menu_level] = &_menu_console_view;
    header_changed = true;
}

void menu_carouselLook(void *_)
{
    (void)_;
    if (!_menu_carousel_look._created) {
        _menu_carousel_look = list_createWithTitle(7, LIST_SMALL, "Carousel look");
        list_addItemWithInfoNote(
            &_menu_carousel_look,
            (ListItem){
                .label = "Console names",
                .item_type = TOGGLE,
                .value = !consoleview_option(CONSOLEVIEW_LABELS),
                .action_id = CONSOLEVIEW_LABELS,
                .action = consoleview_action_switch},
            "Show the console's name under its\n"
            "picture in the carousel.");
        list_addItemWithInfoNote(
            &_menu_carousel_look,
            (ListItem){
                .label = "Selection box",
                .item_type = MULTIVALUE,
                .value_max = 3,
                .value_labels = {"Theme", "Off (default)", "Light", "Bright"},
                .value = consoleview_option(CONSOLEVIEW_SELECTION),
                .action_id = CONSOLEVIEW_SELECTION,
                .action = consoleview_action_option},
            "The box behind the selected console:\n"
            "the theme's color, none, or white at\n"
            "12% (Light) or 22% (Bright).");
        list_addItemWithInfoNote(
            &_menu_carousel_look,
            (ListItem){
                .label = "Selection box padding",
                .item_type = MULTIVALUE,
                .value_max = 4,
                .value_labels = {"0 px", "8 px", "12 px (default)", "16 px", "24 px"},
                .value = consoleview_option(CONSOLEVIEW_PADDING),
                .action_id = CONSOLEVIEW_PADDING,
                .action = consoleview_action_option},
            "Space between the selected picture and\n"
            "its box. 12 px is the default.");
        list_addItemWithInfoNote(
            &_menu_carousel_look,
            (ListItem){
                .label = "Nearby consoles",
                .item_type = MULTIVALUE,
                .value_max = 2,
                .value_labels = {"Clear", "Dimmed (default)", "Faint"},
                .value = consoleview_option(CONSOLEVIEW_OPACITY),
                .action_id = CONSOLEVIEW_OPACITY,
                .action = consoleview_action_option},
            "How the consoles beside the selected one\n"
            "look: Clear, Dimmed (50%, the default)\n"
            "or Faint (30%).");
        list_addItemWithInfoNote(
            &_menu_carousel_look,
            (ListItem){
                .label = "Console size",
                .item_type = MULTIVALUE,
                .value_max = 3,
                .value_labels = {"Full", "85%", "70% (default)", "50%"},
                .value = consoleview_option(CONSOLEVIEW_SIZE),
                .action_id = CONSOLEVIEW_SIZE,
                .action = consoleview_action_option},
            "Size of the selected console's picture.\n"
            "The consoles beside it follow (Nearby\n"
            "consoles size).");
        list_addItemWithInfoNote(
            &_menu_carousel_look,
            (ListItem){
                .label = "Nearby consoles size",
                .item_type = MULTIVALUE,
                .value_max = 3,
                .value_labels = {"Same", "85%", "70% (default)", "60%"},
                .value = consoleview_option(CONSOLEVIEW_SCALE),
                .action_id = CONSOLEVIEW_SCALE,
                .action = consoleview_action_option},
            "Size of the consoles beside the selected\n"
            "one. 70% is the default.");
        list_addItemWithInfoNote(
            &_menu_carousel_look,
            (ListItem){
                .label = "Space between consoles",
                .item_type = MULTIVALUE,
                .value_max = 5,
                .value_labels = {"0 px", "16 px", "32 px", "40 px (default)", "48 px", "64 px"},
                .value = consoleview_option(CONSOLEVIEW_GAP),
                .action_id = CONSOLEVIEW_GAP,
                .action = consoleview_action_option},
            "Space between the console pictures.\n"
            "40 px is the default.");
    }
    consoleview_update_enabled();
    menu_stack[++menu_level] = &_menu_carousel_look;
    header_changed = true;
}

void menu_carouselMovement(void *_)
{
    (void)_;
    if (!_menu_carousel_movement._created) {
        _menu_carousel_movement = list_createWithTitle(5, LIST_SMALL, "Carousel movement");
        list_addItemWithInfoNote(
            &_menu_carousel_movement,
            (ListItem){
                .label = "Animation",
                .item_type = MULTIVALUE,
                .value_max = 1,
                .value_labels = {"Slide (default)", "None"},
                .value = consoleview_option(CONSOLEVIEW_ANIMATION),
                .action_id = CONSOLEVIEW_ANIMATION,
                .action = consoleview_action_option},
            "Slide moves the consoles into place.\n"
            "None: the new one shows at once.");
        list_addItemWithInfoNote(
            &_menu_carousel_movement,
            (ListItem){
                .label = "Slide motion",
                .item_type = MULTIVALUE,
                .value_max = 1,
                .value_labels = {"Ease-out", "Smooth (default)"},
                .value = consoleview_option(CONSOLEVIEW_EASING),
                .action_id = CONSOLEVIEW_EASING,
                .action = consoleview_action_option},
            "How a slide moves. Ease-out: fast, then\n"
            "slowing down. Smooth: speeds up and\n"
            "slows down gently. Only with Slide.");
        list_addItemWithInfoNote(
            &_menu_carousel_movement,
            (ListItem){
                .label = "Slide time",
                .item_type = MULTIVALUE,
                .value_max = 5,
                .value_labels = {"100 ms", "150 ms", "180 ms (default)", "240 ms", "300 ms", "400 ms"},
                .value = consoleview_option(CONSOLEVIEW_DURATION),
                .action_id = CONSOLEVIEW_DURATION,
                .action = consoleview_action_option},
            "How long a slide takes: shorter is\n"
            "snappier. 180 ms is the default.\n"
            "Only with Slide.");
        list_addItemWithInfoNote(
            &_menu_carousel_movement,
            (ListItem){
                .label = "Holding: time per move",
                .item_type = MULTIVALUE,
                .value_max = 3,
                .value_labels = {"Auto (default)", "100 ms", "200 ms", "300 ms"},
                .value = consoleview_option(CONSOLEVIEW_REPEAT),
                .action_id = CONSOLEVIEW_REPEAT,
                .action = consoleview_action_option},
            "Time between moves while LEFT/RIGHT is\n"
            "held. With Slide it is never shorter\n"
            "than the slide time. Auto: one move per\n"
            "slide; with None, as fast as the key\n"
            "repeats.");
        list_addItemWithInfoNote(
            &_menu_carousel_movement,
            (ListItem){
                .label = "VSync",
                .item_type = TOGGLE,
                .value = !consoleview_option(CONSOLEVIEW_VSYNC),
                .action_id = CONSOLEVIEW_VSYNC,
                .action = consoleview_action_switch},
            "Draws the carousel in step with the\n"
            "screen: less tearing. Turns itself off\n"
            "if the screen is too slow for it.");
    }
    consoleview_update_enabled();
    menu_stack[++menu_level] = &_menu_carousel_movement;
    header_changed = true;
}

/* Game-list context menus: .tmp_update/config/game-menu.json (Open MainUI
 * 1.1.0). Each section is an array of action ids, in menu order; a missing
 * section keeps the built-in menu, an empty one hides it. Tweaks shows one
 * toggle per action. Turning one off removes it from its section; turning
 * it on puts it back after the actions that come before it by default, so
 * an order set by hand is kept. A section back to the default is removed,
 * and the file with the last one. Unknown ids are kept. */
#define GAMEMENU_CONFIG_PATH MAINMENU_CONFIG_DIR "/game-menu.json"
#define GAMEMENU_SECTION_COUNT 6
#define GAMEMENU_ITEM_COUNT 27
#define GAMEMENU_DETAILS 4

typedef struct {
    int section;
    const char *id;
    const char *label;
    bool fixed; // always in the menu (Game Info): kept, no toggle
} GameMenuItem;

static const char *const gamemenu_sections[GAMEMENU_SECTION_COUNT] = {"roms", "favorites", "recents", "search_results", "details", "menu"};
static const char *const gamemenu_section_labels[GAMEMENU_SECTION_COUNT] = {"Games", "Favorites", "Recents", "Search", "Game Info", "Consoles"};

static const GameMenuItem gamemenu_items[GAMEMENU_ITEM_COUNT] = {
    {0, "launch", "Launch", false},
    {0, "favorite", "Favorite", false},
    // Open MainUI 1.2.2: another name in the list, or out of the list; the
    // file stays as it is (.romoverrides.json in the ROM folder).
    {0, "rename", "Rename", false},
    {0, "hide", "Hide", false},
    {0, "delete", "Delete", false},
    {0, "search", "Search", false},
    {0, "refresh", "Refresh", false},
    {1, "move", "Move", false},
    {1, "create_folder", "Create folder", false},
    {1, "sort", "Sort", false},
    {1, "remove_favorite", "Remove favorite", false},
    {1, "rename_folder", "Rename folder", false},
    {1, "delete_folder", "Delete folder", false},
    {2, "launch", "Launch", false},
    {2, "remove_recent", "Remove recent", false},
    {2, "clear_recents", "Clear recents", false},
    {3, "launch", "Launch", false},
    {3, "favorite", "Favorite", false},
    // rc12: the Game Info menu (SELECT in Game Info and the media viewers)
    {GAMEMENU_DETAILS, "game_info", "Game Info", true},
    {GAMEMENU_DETAILS, "gallery", "Gallery", false},
    {GAMEMENU_DETAILS, "saved_games", "Saved Games", false},
    {GAMEMENU_DETAILS, "maps", "Game Maps", false},
    {GAMEMENU_DETAILS, "walkthrough", "Walkthrough", false},
    {GAMEMENU_DETAILS, "manual", "Manual", false},
    // The console page's menu: "menu" of console-view.json (1.2.2: Restore)
    {GAMEMENU_CONSOLES, "refresh_all", "Refresh all roms", false},
    {GAMEMENU_CONSOLES, "refresh", "Refresh roms", false},
    {GAMEMENU_CONSOLES, "restore_hidden", "Restore hidden items", false},
};

// The file a section is in.
static const char *gamemenu_path(int section)
{
    return section == GAMEMENU_CONSOLES ? CONSOLEVIEW_CONFIG_PATH : GAMEMENU_CONFIG_PATH;
}

// Position of an action among its section's defaults, or -1.
static int gamemenu_default_index(int section, const char *id)
{
    int n = 0;
    for (int i = 0; i < GAMEMENU_ITEM_COUNT; i++) {
        if (gamemenu_items[i].section != section)
            continue;
        if (strcmp(gamemenu_items[i].id, id) == 0)
            return n;
        n++;
    }
    return -1;
}

static bool gamemenu_array_has(const cJSON *array, const char *id)
{
    const cJSON *entry;
    cJSON_ArrayForEach(entry, array)
    {
        if (cJSON_IsString(entry) && strcmp(entry->valuestring, id) == 0)
            return true;
    }
    return false;
}

static bool gamemenu_is_default(int section, const cJSON *array)
{
    const cJSON *entry = array->child;
    for (int i = 0; i < GAMEMENU_ITEM_COUNT; i++) {
        if (gamemenu_items[i].section != section)
            continue;
        if (!cJSON_IsString(entry) || strcmp(entry->valuestring, gamemenu_items[i].id) != 0)
            return false;
        entry = entry->next;
    }
    return entry == NULL;
}

static bool gamemenu_shown(int item)
{
    if (item < 0 || item >= GAMEMENU_ITEM_COUNT)
        return false;
    bool exists = false;
    bool valid = false;
    cJSON *root = mainmenu_load_root_file(gamemenu_path(gamemenu_items[item].section), &exists, &valid);
    bool shown = true;
    if (valid && root != NULL) {
        const cJSON *array = cJSON_GetObjectItemCaseSensitive(root, gamemenu_sections[gamemenu_items[item].section]);
        if (cJSON_IsArray(array))
            shown = gamemenu_array_has(array, gamemenu_items[item].id);
    }
    cJSON_Delete(root);
    return shown;
}

static bool gamemenu_store(int item, bool shown)
{
    if (item < 0 || item >= GAMEMENU_ITEM_COUNT)
        return false;
    bool exists = false;
    bool valid = false;
    cJSON *root = mainmenu_load_root_file(gamemenu_path(gamemenu_items[item].section), &exists, &valid);
    if (!valid || root == NULL) {
        cJSON_Delete(root);
        return false;
    }
    int section = gamemenu_items[item].section;
    const char *key = gamemenu_sections[section];
    const char *id = gamemenu_items[item].id;
    cJSON *array = cJSON_GetObjectItemCaseSensitive(root, key);
    bool ok = true;
    if (array != NULL && !cJSON_IsArray(array)) {
        ok = false; // not ours to replace
    }
    else {
        if (array == NULL) {
            array = cJSON_AddArrayToObject(root, key);
            for (int i = 0; array != NULL && i < GAMEMENU_ITEM_COUNT; i++)
                if (gamemenu_items[i].section == section)
                    cJSON_AddItemToArray(array, cJSON_CreateString(gamemenu_items[i].id));
            ok = array != NULL;
        }
        if (ok && !shown) {
            for (int k = cJSON_GetArraySize(array) - 1; k >= 0; k--) {
                const cJSON *entry = cJSON_GetArrayItem(array, k);
                if (cJSON_IsString(entry) && strcmp(entry->valuestring, id) == 0)
                    cJSON_DeleteItemFromArray(array, k);
            }
        }
        else if (ok && !gamemenu_array_has(array, id)) {
            int want = gamemenu_default_index(section, id);
            int at = 0, k = 0;
            const cJSON *entry;
            cJSON_ArrayForEach(entry, array)
            {
                k++;
                if (cJSON_IsString(entry)) {
                    int index = gamemenu_default_index(section, entry->valuestring);
                    if (index >= 0 && index < want)
                        at = k;
                }
            }
            cJSON *value = cJSON_CreateString(id);
            ok = value != NULL && (at < cJSON_GetArraySize(array) ? cJSON_InsertItemInArray(array, at, value)
                                                                    : cJSON_AddItemToArray(array, value));
        }
        if (ok && gamemenu_is_default(section, array))
            cJSON_DeleteItemFromObjectCaseSensitive(root, key);
    }
    if (ok)
        ok = root->child == NULL ? (remove(gamemenu_path(section)) == 0 || errno == ENOENT)
                                 : mainmenu_write_root_file(gamemenu_path(section), root);
    cJSON_Delete(root);
    return ok;
}

/* Saved Games resume mode (rc12): game-menu.json "saved_games":
 * {"resume_mode": "backup" | "overwrite" | "swap"}. Open MainUI uses backup
 * while the key is missing (it only matches "overwrite" and "swap");
 * RedOnion's default is overwrite, written by migration 00028, so every
 * choice is written, backup included, and a missing key reads as backup. */
#define GAMEMENU_RESUME_COUNT 3
static const char *const gamemenu_resume_modes[GAMEMENU_RESUME_COUNT] = {"backup", "overwrite", "swap"};

static int gamemenu_resume_mode(void)
{
    bool exists = false;
    bool valid = false;
    cJSON *root = mainmenu_load_root_file(GAMEMENU_CONFIG_PATH, &exists, &valid);
    int mode = 0;
    if (valid && root != NULL) {
        const cJSON *sg = cJSON_GetObjectItemCaseSensitive(root, "saved_games");
        const cJSON *m = cJSON_IsObject(sg) ? cJSON_GetObjectItemCaseSensitive(sg, "resume_mode") : NULL;
        for (int i = 1; cJSON_IsString(m) && i < GAMEMENU_RESUME_COUNT; i++)
            if (strcmp(m->valuestring, gamemenu_resume_modes[i]) == 0)
                mode = i;
    }
    cJSON_Delete(root);
    return mode;
}

static bool gamemenu_store_resume_mode(int mode)
{
    if (mode < 0 || mode >= GAMEMENU_RESUME_COUNT)
        return false;
    bool exists = false;
    bool valid = false;
    cJSON *root = mainmenu_load_root_file(GAMEMENU_CONFIG_PATH, &exists, &valid);
    if (!valid || root == NULL) {
        cJSON_Delete(root);
        return false;
    }
    cJSON *sg = cJSON_GetObjectItemCaseSensitive(root, "saved_games");
    bool ok = sg == NULL || cJSON_IsObject(sg);
    if (ok && sg == NULL)
        sg = cJSON_AddObjectToObject(root, "saved_games");
    ok = ok && sg != NULL;
    if (ok) {
        cJSON *value = cJSON_CreateString(gamemenu_resume_modes[mode]);
        ok = value != NULL &&
             (cJSON_GetObjectItemCaseSensitive(sg, "resume_mode") != NULL
                  ? cJSON_ReplaceItemInObjectCaseSensitive(sg, "resume_mode", value)
                  : cJSON_AddItemToObject(sg, "resume_mode", value));
        if (!ok)
            cJSON_Delete(value);
    }
    if (ok)
        ok = mainmenu_write_root_file(GAMEMENU_CONFIG_PATH, root);
    cJSON_Delete(root);
    return ok;
}

static void gamemenu_action_resume(void *pt)
{
    ListItem *item = (ListItem *)pt;
    if (!gamemenu_store_resume_mode(item->value))
        item->value = gamemenu_resume_mode();
}

/* Saved Games layout: game-menu.json "saved_games": {"layout": "framed" |
 * "overlay"}. Since rc19 a missing key (or any value but "overlay") is
 * Framed; rc17 and rc18 showed Overlay then, so both choices are written
 * rather than removing the key at the default. */
#define GAMEMENU_LAYOUT_COUNT 2
static const char *const gamemenu_layouts[GAMEMENU_LAYOUT_COUNT] = {"framed", "overlay"};

static int gamemenu_layout(void)
{
    bool exists = false;
    bool valid = false;
    cJSON *root = mainmenu_load_root_file(GAMEMENU_CONFIG_PATH, &exists, &valid);
    int layout = 0;
    if (valid && root != NULL) {
        const cJSON *sg = cJSON_GetObjectItemCaseSensitive(root, "saved_games");
        const cJSON *v = cJSON_IsObject(sg) ? cJSON_GetObjectItemCaseSensitive(sg, "layout") : NULL;
        if (cJSON_IsString(v) && strcmp(v->valuestring, gamemenu_layouts[1]) == 0)
            layout = 1;
    }
    cJSON_Delete(root);
    return layout;
}

static bool gamemenu_store_layout(int layout)
{
    if (layout < 0 || layout >= GAMEMENU_LAYOUT_COUNT)
        return false;
    bool exists = false;
    bool valid = false;
    cJSON *root = mainmenu_load_root_file(GAMEMENU_CONFIG_PATH, &exists, &valid);
    if (!valid || root == NULL) {
        cJSON_Delete(root);
        return false;
    }
    cJSON *sg = cJSON_GetObjectItemCaseSensitive(root, "saved_games");
    bool ok = sg == NULL || cJSON_IsObject(sg);
    if (ok && sg == NULL)
        sg = cJSON_AddObjectToObject(root, "saved_games");
    ok = ok && sg != NULL;
    if (ok) {
        cJSON *value = cJSON_CreateString(gamemenu_layouts[layout]);
        ok = value != NULL &&
             (cJSON_GetObjectItemCaseSensitive(sg, "layout") != NULL
                  ? cJSON_ReplaceItemInObjectCaseSensitive(sg, "layout", value)
                  : cJSON_AddItemToObject(sg, "layout", value));
        if (!ok)
            cJSON_Delete(value);
    }
    if (ok)
        ok = mainmenu_write_root_file(GAMEMENU_CONFIG_PATH, root);
    cJSON_Delete(root);
    return ok;
}

static void gamemenu_action_layout(void *pt)
{
    ListItem *item = (ListItem *)pt;
    if (!gamemenu_store_layout(item->value))
        item->value = gamemenu_layout();
}

/* Game Info layout (Open MainUI 1.2.2): game-menu.json "game_info":
 * {"layout": "info" | "info_activity" | "cover_title" |
 * "cover_activity"} (the last after 1.2.2 rc3). Without the key, or
 * with any other value, it is Cover and info: choosing that removes the key,
 * and the object with its last one. */
#define GAMEMENU_INFO_LAYOUT_COUNT 5
static const char *const gamemenu_info_layouts[GAMEMENU_INFO_LAYOUT_COUNT] = {"cover_info", "info", "info_activity", "cover_title", "cover_activity"};

static int gamemenu_info_layout(void)
{
    bool exists = false;
    bool valid = false;
    cJSON *root = mainmenu_load_root_file(GAMEMENU_CONFIG_PATH, &exists, &valid);
    int layout = 0;
    if (valid && root != NULL) {
        const cJSON *info = cJSON_GetObjectItemCaseSensitive(root, "game_info");
        const cJSON *v = cJSON_IsObject(info) ? cJSON_GetObjectItemCaseSensitive(info, "layout") : NULL;
        for (int i = 1; cJSON_IsString(v) && i < GAMEMENU_INFO_LAYOUT_COUNT; i++)
            if (strcmp(v->valuestring, gamemenu_info_layouts[i]) == 0)
                layout = i;
    }
    cJSON_Delete(root);
    return layout;
}

static bool gamemenu_store_info_layout(int layout)
{
    if (layout < 0 || layout >= GAMEMENU_INFO_LAYOUT_COUNT)
        return false;
    bool exists = false;
    bool valid = false;
    cJSON *root = mainmenu_load_root_file(GAMEMENU_CONFIG_PATH, &exists, &valid);
    if (!valid || root == NULL) {
        cJSON_Delete(root);
        return false;
    }
    cJSON *info = cJSON_GetObjectItemCaseSensitive(root, "game_info");
    bool ok = info == NULL || cJSON_IsObject(info); // else not ours to replace
    if (ok && info != NULL)
        cJSON_DeleteItemFromObjectCaseSensitive(info, "layout");
    if (ok && layout > 0) {
        if (info == NULL)
            info = cJSON_AddObjectToObject(root, "game_info");
        ok = info != NULL && cJSON_AddStringToObject(info, "layout", gamemenu_info_layouts[layout]) != NULL;
    }
    else if (ok && info != NULL && info->child == NULL)
        cJSON_DeleteItemFromObjectCaseSensitive(root, "game_info");
    if (ok)
        ok = root->child == NULL ? (remove(GAMEMENU_CONFIG_PATH) == 0 || errno == ENOENT)
                                 : mainmenu_write_root_file(GAMEMENU_CONFIG_PATH, root);
    cJSON_Delete(root);
    return ok;
}

static void gamemenu_action_info_layout(void *pt)
{
    ListItem *item = (ListItem *)pt;
    if (!gamemenu_store_info_layout(item->value))
        item->value = gamemenu_info_layout();
}

/* Viewer switches (rc14): booleans in game-menu.json sections "saved_games"
 * and "gallery". A value equal to Open MainUI's default removes the key (and
 * its object once empty), like the resume mode. */
#define GAMEMENU_SWITCH_COUNT 7
typedef struct {
    const char *section;
    const char *key;
    bool fallback; // Open MainUI's default
    const char *label;
    const char *note;
} GameMenuSwitch;

static const GameMenuSwitch gamemenu_switches[GAMEMENU_SWITCH_COUNT] = {
    {"saved_games", "left_shortcut", false, "LEFT opens Saved Games",
     "Left on a game in the list opens its\n"
     "Saved Games. Off: Saved Games only from\n"
     "the Game Info menu (SELECT)."},
    {"saved_games", "show_auto", false, "Show the Auto Save",
     "List the auto save in Saved Games too.\n"
     "Off only hides it: auto save still\n"
     "works."},
    {"saved_games", "upscale_preview", true, "Enlarge small pictures",
     "Small save pictures are enlarged to fill\n"
     "the screen. Off: shown at their size."},
    {"saved_games", "correct_aspect_ratio", true, "Console screen shape",
     "Show save pictures with the console's\n"
     "screen shape (4:3, GB 10:9, GBA 3:2).\n"
     "Off: as the picture is."},
    {"gallery", "right_shortcut", true, "RIGHT opens the gallery",
     "Right in Game Info opens the gallery.\n"
     "Off: the gallery only from the Game\n"
     "Info menu (SELECT)."},
    /* rc8 (issue #349). Open MainUI reads it only with right_shortcut on:
     * greyed out meanwhile (gallery_update_enabled). */
    {"gallery", "direct_from_list", false, "RIGHT in a list: gallery",
     "Right on a game in a list opens its\n"
     "gallery straight away, not Game Info.\n"
     "Needs RIGHT opens the gallery."},
    {"gallery", "upscale_images", true, "Enlarge small images",
     "Gallery images smaller than the screen\n"
     "are enlarged to fill it. Off: shown at\n"
     "their size. Videos and maps unchanged."},
};

static bool gamemenu_switch(int index)
{
    if (index < 0 || index >= GAMEMENU_SWITCH_COUNT)
        return false;
    const GameMenuSwitch *sw = &gamemenu_switches[index];
    bool exists = false;
    bool valid = false;
    cJSON *root = mainmenu_load_root_file(GAMEMENU_CONFIG_PATH, &exists, &valid);
    bool value = sw->fallback;
    if (valid && root != NULL) {
        const cJSON *section = cJSON_GetObjectItemCaseSensitive(root, sw->section);
        const cJSON *v = cJSON_IsObject(section) ? cJSON_GetObjectItemCaseSensitive(section, sw->key) : NULL;
        if (cJSON_IsBool(v))
            value = cJSON_IsTrue(v);
    }
    cJSON_Delete(root);
    return value;
}

static bool gamemenu_store_switch(int index, bool value)
{
    if (index < 0 || index >= GAMEMENU_SWITCH_COUNT)
        return false;
    const GameMenuSwitch *sw = &gamemenu_switches[index];
    bool exists = false;
    bool valid = false;
    cJSON *root = mainmenu_load_root_file(GAMEMENU_CONFIG_PATH, &exists, &valid);
    if (!valid || root == NULL) {
        cJSON_Delete(root);
        return false;
    }
    cJSON *section = cJSON_GetObjectItemCaseSensitive(root, sw->section);
    bool ok = section == NULL || cJSON_IsObject(section);
    if (ok && value == sw->fallback) {
        if (section != NULL) {
            cJSON_DeleteItemFromObjectCaseSensitive(section, sw->key);
            if (section->child == NULL)
                cJSON_DeleteItemFromObjectCaseSensitive(root, sw->section);
        }
    }
    else if (ok) {
        if (section == NULL)
            section = cJSON_AddObjectToObject(root, sw->section);
        cJSON *item = cJSON_CreateBool(value);
        ok = section != NULL && item != NULL &&
             (cJSON_GetObjectItemCaseSensitive(section, sw->key) != NULL
                  ? cJSON_ReplaceItemInObjectCaseSensitive(section, sw->key, item)
                  : cJSON_AddItemToObject(section, sw->key, item));
    }
    if (ok)
        ok = root->child == NULL ? (remove(GAMEMENU_CONFIG_PATH) == 0 || errno == ENOENT)
                                 : mainmenu_write_root_file(GAMEMENU_CONFIG_PATH, root);
    cJSON_Delete(root);
    return ok;
}

/* Saved Games for arcade games: game-menu.json "saved_games":
 * {"disabled_rom_dirs": [...]}, the ROM folders whose games have no Saved
 * Games. Without the key Open MainUI's list is ["ARCADE"] (an arcade core
 * cannot load a state while a game starts); a list given replaces it. The
 * switch only takes ARCADE (any case) out or puts it back, and keeps the
 * other folders a list names; the default list again removes the key. */
#define GAMEMENU_ARCADE_DIR "ARCADE"

static bool gamemenu_dirs_have_arcade(const cJSON *dirs)
{
    const cJSON *d = NULL;
    cJSON_ArrayForEach(d, dirs)
    {
        if (cJSON_IsString(d) && d->valuestring != NULL &&
            strcasecmp(d->valuestring, GAMEMENU_ARCADE_DIR) == 0)
            return true;
    }
    return false;
}

static bool gamemenu_arcade_saved_games(void)
{
    bool exists = false;
    bool valid = false;
    cJSON *root = mainmenu_load_root_file(GAMEMENU_CONFIG_PATH, &exists, &valid);
    bool on = false; // no list: ["ARCADE"], no Saved Games there
    if (valid && root != NULL) {
        const cJSON *section = cJSON_GetObjectItemCaseSensitive(root, "saved_games");
        const cJSON *dirs = cJSON_IsObject(section) ? cJSON_GetObjectItemCaseSensitive(section, "disabled_rom_dirs") : NULL;
        if (cJSON_IsArray(dirs))
            on = !gamemenu_dirs_have_arcade(dirs);
    }
    cJSON_Delete(root);
    return on;
}

static bool gamemenu_store_arcade_saved_games(bool on)
{
    bool exists = false;
    bool valid = false;
    cJSON *root = mainmenu_load_root_file(GAMEMENU_CONFIG_PATH, &exists, &valid);
    if (!valid || root == NULL) {
        cJSON_Delete(root);
        return false;
    }
    cJSON *section = cJSON_GetObjectItemCaseSensitive(root, "saved_games");
    if (section != NULL && !cJSON_IsObject(section)) {
        cJSON_Delete(root);
        return false;
    }
    const cJSON *dirs = section != NULL ? cJSON_GetObjectItemCaseSensitive(section, "disabled_rom_dirs") : NULL;
    // The list Open MainUI uses now: the file's, or its default
    cJSON *list = cJSON_IsArray(dirs) ? cJSON_Duplicate(dirs, true) : cJSON_CreateArray();
    bool ok = list != NULL;
    if (ok && !cJSON_IsArray(dirs))
        ok = cJSON_AddItemToArray(list, cJSON_CreateString(GAMEMENU_ARCADE_DIR));
    if (ok && on) {
        for (int i = cJSON_GetArraySize(list) - 1; i >= 0; i--) {
            const cJSON *d = cJSON_GetArrayItem(list, i);
            if (cJSON_IsString(d) && d->valuestring != NULL &&
                strcasecmp(d->valuestring, GAMEMENU_ARCADE_DIR) == 0)
                cJSON_DeleteItemFromArray(list, i);
        }
    }
    else if (ok && !gamemenu_dirs_have_arcade(list)) {
        ok = cJSON_AddItemToArray(list, cJSON_CreateString(GAMEMENU_ARCADE_DIR));
    }
    const cJSON *first = ok ? cJSON_GetArrayItem(list, 0) : NULL;
    bool is_default = ok && cJSON_GetArraySize(list) == 1 && cJSON_IsString(first) &&
                      first->valuestring != NULL &&
                      strcasecmp(first->valuestring, GAMEMENU_ARCADE_DIR) == 0;
    if (ok && is_default) {
        cJSON_Delete(list);
        list = NULL;
        if (section != NULL) {
            cJSON_DeleteItemFromObjectCaseSensitive(section, "disabled_rom_dirs");
            if (section->child == NULL)
                cJSON_DeleteItemFromObjectCaseSensitive(root, "saved_games");
        }
    }
    else if (ok) {
        if (section == NULL)
            section = cJSON_AddObjectToObject(root, "saved_games");
        ok = section != NULL &&
             (cJSON_GetObjectItemCaseSensitive(section, "disabled_rom_dirs") != NULL
                  ? cJSON_ReplaceItemInObjectCaseSensitive(section, "disabled_rom_dirs", list)
                  : cJSON_AddItemToObject(section, "disabled_rom_dirs", list));
        if (ok)
            list = NULL; // owned by the section now
    }
    cJSON_Delete(list);
    if (ok)
        ok = root->child == NULL ? (remove(GAMEMENU_CONFIG_PATH) == 0 || errno == ENOENT)
                                 : mainmenu_write_root_file(GAMEMENU_CONFIG_PATH, root);
    cJSON_Delete(root);
    return ok;
}

static void gamemenu_action_arcade(void *pt)
{
    ListItem *item = (ListItem *)pt;
    if (!gamemenu_store_arcade_saved_games(item->value != 0))
        item->value = gamemenu_arcade_saved_games();
}

// "RIGHT in a list: gallery" does nothing while "RIGHT opens the gallery" is
// off (Open MainUI then ignores direct_from_list): greyed out meanwhile.
static void gamemenu_action_switch(void *pt);

static void gallery_update_enabled(List *list)
{
    if (list == NULL || !list->_created)
        return;
    bool right = true;
    for (int i = 0; i < GAMEMENU_SWITCH_COUNT; i++) {
        if (strcmp(gamemenu_switches[i].key, "right_shortcut") == 0)
            right = gamemenu_switch(i);
    }
    for (int i = 0; i < list->item_count; i++) {
        ListItem *it = &list->items[i];
        if (it->action == gamemenu_action_switch &&
            strcmp(gamemenu_switches[it->action_id].key, "direct_from_list") == 0)
            it->disabled = !right;
    }
}

static void gamemenu_action_switch(void *pt)
{
    ListItem *item = (ListItem *)pt;
    if (!gamemenu_store_switch(item->action_id, item->value != 0))
        item->value = gamemenu_switch(item->action_id);
    if (strcmp(gamemenu_switches[item->action_id].key, "right_shortcut") == 0)
        gallery_update_enabled(&_menu_game_info_menu);
}

// Saved Games can't be opened while it is off in the Game Info menu (Open
// MainUI then ignores LEFT too): Games > Saved Games... is greyed out
// meanwhile, and LEFT opens Saved Games inside it.
void menu_savedGames(void *_);

static void savedgames_update_enabled(void)
{
    bool shown = true;
    for (int i = 0; i < GAMEMENU_ITEM_COUNT; i++) {
        if (gamemenu_items[i].section == GAMEMENU_DETAILS && strcmp(gamemenu_items[i].id, "saved_games") == 0)
            shown = gamemenu_shown(i);
    }
    if (_menu_game_lists._created) {
        for (int i = 0; i < _menu_game_lists.item_count; i++) {
            if (_menu_game_lists.items[i].action == menu_savedGames)
                _menu_game_lists.items[i].disabled = !shown;
        }
    }
    if (!_menu_saved_games._created)
        return;
    for (int i = 0; i < _menu_saved_games.item_count; i++) {
        ListItem *item = &_menu_saved_games.items[i];
        if ((item->action == gamemenu_action_switch &&
             strcmp(gamemenu_switches[item->action_id].key, "left_shortcut") == 0) ||
            item->action == gamemenu_action_arcade)
            item->disabled = !shown;
    }
    if (_menu_saved_games.items[_menu_saved_games.active_pos].disabled)
        list_ensureVisible(&_menu_saved_games, 1);
}

static void gamemenu_action_item(void *pt)
{
    ListItem *item = (ListItem *)pt;
    if (!gamemenu_store(item->action_id, item->value != 0))
        item->value = gamemenu_shown(item->action_id);
    savedgames_update_enabled();
}

// GLO, the game's options (X or Y on a game, set in Tweaks > Buttons):
// game_list_options.sh leaves out an entry while its flag exists in config/.
#ifndef GLO_HAS_NETWORK
#define GLO_HAS_NETWORK IS_MIYOO_PLUS_OR_FLIP()
#endif

typedef struct {
    const char *label;
    const char *flag; // config/.hideGlo<flag>
    bool network;     // only on devices with Wi-Fi
    const char *note;
} GloEntry;

#define GLO_ENTRY_COUNT 7

static const GloEntry glo_entries[GLO_ENTRY_COUNT] = {
    {"Reset game", "Reset", false,
     "Show \"Reset game\" in GLO (the game's\n"
     "options): it starts the game without\n"
     "loading the auto save."},
    {"Game manual", "Manual", false,
     "Show \"Game manual\" in GLO (the game's\n"
     "options), for games with a PDF manual."},
    {"Game core", "Core", false,
     "Show \"Game core\" in GLO (the game's\n"
     "options), to choose the core of one\n"
     "game, and \"Restore default core\"."},
    {"Hide game", "Hide", false,
     "Show \"Hide game\" in GLO (the game's\n"
     "options). \"Hidden games\" stays while\n"
     "a folder has hidden games."},
    {"Filter list", "Filter", false,
     "Show \"Filter list\" in GLO (the game's\n"
     "options). A filter already set can\n"
     "still be cleared there."},
    {"Netplay", "Netplay", true,
     "Show \"Netplay\" in GLO (the game's\n"
     "options): play the game with another\n"
     "device."},
    {"Scraper", "Scraper", true,
     "Show \"Scraper\" in GLO (the game's\n"
     "options): it downloads pictures and\n"
     "videos for the console's games."},
};

static void glo_flag_path(int entry, char *out, size_t size)
{
    snprintf(out, size, "%s/.hideGlo%s", MAINMENU_CONFIG_DIR, glo_entries[entry].flag);
}

static bool glo_shown(int entry)
{
    char path[256];
    glo_flag_path(entry, path, sizeof(path));
    return access(path, F_OK) != 0;
}

static bool glo_store(int entry, bool shown)
{
    char path[256];
    glo_flag_path(entry, path, sizeof(path));
    if (shown)
        return remove(path) == 0 || errno == ENOENT;
    FILE *fp = fopen(path, "w");
    if (fp == NULL)
        return false;
    return fclose(fp) == 0;
}

static void glo_action_entry(void *pt)
{
    ListItem *item = (ListItem *)pt;
    if (!glo_store(item->action_id, item->value != 0))
        item->value = glo_shown(item->action_id);
}

// Menus > Games, Favorites, Recents, Search: one toggle per action of
// that list's SELECT menu, and the same for the consoles (Home > Console
// view). They share one list, rebuilt for the one
// opened (action_id: its section), so menu_resetAll() can open it again.
static void menu_listSection(void *pt)
{
    int section = ((ListItem *)pt)->action_id;
    if (section < 0 || section >= GAMEMENU_SECTION_COUNT || section == GAMEMENU_DETAILS)
        return;
    bool consoles = section == GAMEMENU_CONSOLES;
    char title[STR_MAX];
    snprintf(title, sizeof(title), "%s menu", gamemenu_section_labels[section]);
    list_free(&_menu_list_section);
    _menu_list_section = list_createWithTitle(GAMEMENU_ITEM_COUNT, LIST_SMALL, title);
    for (int i = 0; i < GAMEMENU_ITEM_COUNT; i++) {
        if (gamemenu_items[i].fixed || gamemenu_items[i].section != section)
            continue;
        ListItem item = {.item_type = TOGGLE,
                         .value = gamemenu_shown(i),
                         .action_id = i,
                         .action = gamemenu_action_item};
        snprintf(item.label, sizeof(item.label), "%s", gamemenu_items[i].label);
        list_addItemWithInfoNote(&_menu_list_section, item,
                                 consoles ? "Show this action in the SELECT menu on\n"
                                            "a console. Restore hidden items is\n"
                                            "there only when it has hidden games."
                                          : "Show this action in the SELECT menu.\n"
                                            "Actions that don't apply to a game stay\n"
                                            "hidden anyway.");
    }
    menu_stack[++menu_level] = &_menu_list_section;
    header_changed = true;
}

// Menus > GLO: its entries that can be hidden.
void menu_gloEntries(void *_)
{
    (void)_;
    if (!_menu_glo._created) {
        _menu_glo = list_createWithTitle(GLO_ENTRY_COUNT, LIST_SMALL, "GLO (game options)");
        for (int i = 0; i < GLO_ENTRY_COUNT; i++) {
            if (glo_entries[i].network && !GLO_HAS_NETWORK)
                continue;
            ListItem item = {.item_type = TOGGLE,
                             .value = glo_shown(i),
                             .action_id = i,
                             .action = glo_action_entry};
            snprintf(item.label, sizeof(item.label), "%s", glo_entries[i].label);
            list_addItemWithInfoNote(&_menu_glo, item, glo_entries[i].note);
        }
    }
    menu_stack[++menu_level] = &_menu_glo;
    header_changed = true;
}

static const char *const list_section_notes[GAMEMENU_DETAILS] = {
    "Which actions the SELECT menu of the\n"
    "Games lists shows.",
    "Which actions the SELECT menu of\n"
    "Favorites shows.",
    "Which actions the SELECT menu of\n"
    "Recents shows.",
    "Which actions the SELECT menu of\n"
    "Search results shows.",
};

void menu_gameInfoMenu(void *_);

// Games > Menus: a page for each list's SELECT menu, GLO, the Game Info menu.
void menu_listMenus(void *_)
{
    (void)_;
    if (!_menu_game_menus._created) {
        _menu_game_menus = list_createWithTitle(GAMEMENU_DETAILS + 2, LIST_SMALL, "Menus");
        for (int section = 0; section < GAMEMENU_DETAILS; section++) {
            ListItem item = {.action_id = section, .action = menu_listSection};
            snprintf(item.label, sizeof(item.label), "%s...", gamemenu_section_labels[section]);
            list_addItemWithInfoNote(&_menu_game_menus, item, list_section_notes[section]);
        }
        list_addItemWithInfoNote(&_menu_game_menus,
                                 (ListItem){.label = "GLO (game options)...", .action = menu_gloEntries},
                                 "What GLO shows: the game's options,\n"
                                 "opened with Y on a game (by default,\n"
                                 "see Buttons).");
        list_addItemWithInfoNote(&_menu_game_menus,
                                 (ListItem){.label = "Game Info menu...",
                                            .description = "Gallery, maps, manual",
                                            .action = menu_gameInfoMenu},
                                 "What the Game Info menu (SELECT in Game\n"
                                 "Info) shows: gallery, Saved Games, maps,\n"
                                 "walkthrough, manual.");
    }
    menu_stack[++menu_level] = &_menu_game_menus;
    header_changed = true;
}

// The PDF Reader opens a light copy of a heavy (scanned) manual (light.h),
// unless config/.noPdfLight exists. Kept as a pair like the other Tweaks
// options (.noPdfLight / .noPdfLight_), so that the Backup app puts it back
// as it was: with only one file, a backup made while it was on had nothing
// to remove a .noPdfLight made later.
#define PDFLIGHT_OFF_PATH MAINMENU_CONFIG_DIR "/.noPdfLight"
#define PDFLIGHT_ON_PATH PDFLIGHT_OFF_PATH "_"

static bool pdflight_on(void)
{
    return access(PDFLIGHT_OFF_PATH, F_OK) != 0;
}

static void action_pdfLight(void *pt)
{
    bool on = ((ListItem *)pt)->value;
    FILE *fp = fopen(on ? PDFLIGHT_ON_PATH : PDFLIGHT_OFF_PATH, "w");
    if (fp)
        fclose(fp);
    remove(on ? PDFLIGHT_OFF_PATH : PDFLIGHT_ON_PATH);
}

static void gamemenu_add_switch(List *list, int index)
{
    ListItem item = {.item_type = TOGGLE,
                     .value = gamemenu_switch(index),
                     .action_id = index,
                     .action = gamemenu_action_switch};
    snprintf(item.label, sizeof(item.label), "%s", gamemenu_switches[index].label);
    list_addItemWithInfoNote(list, item, gamemenu_switches[index].note);
}

// The Game Info menu (SELECT in Game Info and the media viewers).
void menu_gameInfoMenu(void *_)
{
    (void)_;
    if (!_menu_game_info_menu._created) {
        _menu_game_info_menu = list_createWithTitle(GAMEMENU_ITEM_COUNT + 3, LIST_SMALL, "Game Info menu");
        for (int i = 0; i < GAMEMENU_ITEM_COUNT; i++) {
            if (gamemenu_items[i].fixed || gamemenu_items[i].section != GAMEMENU_DETAILS)
                continue;
            ListItem item = {.item_type = TOGGLE,
                             .value = gamemenu_shown(i),
                             .action_id = i,
                             .action = gamemenu_action_item};
            snprintf(item.label, sizeof(item.label), "%s", gamemenu_items[i].label);
            list_addItemWithInfoNote(&_menu_game_info_menu, item,
                                     "Show this in the Game Info menu (SELECT\n"
                                     "in Game Info). With Saved Games off,\n"
                                     "LEFT no longer opens it either.");
        }
        list_addItemWithInfoNote(&_menu_game_info_menu,
                                 (ListItem){.label = "Game Info layout",
                                            .item_type = MULTIVALUE,
                                            .value_max = GAMEMENU_INFO_LAYOUT_COUNT - 1,
                                            .value_labels = {"Cover and info (default)", "Info only", "Info and activity", "Cover and title", "Cover and activity"},
                                            .value = gamemenu_info_layout(),
                                            .action = gamemenu_action_info_layout},
                                 "What Game Info shows. Info only: text on\n"
                                 "the whole screen. Activity: also time\n"
                                 "played, sessions, first and last day.");
        for (int i = 0; i < GAMEMENU_SWITCH_COUNT; i++) {
            if (strcmp(gamemenu_switches[i].section, "gallery") == 0)
                gamemenu_add_switch(&_menu_game_info_menu, i);
        }
        gallery_update_enabled(&_menu_game_info_menu);
        list_addItemWithInfoNote(&_menu_game_info_menu,
                                 (ListItem){.label = "Lighter manuals (PDF)",
                                            .item_type = TOGGLE,
                                            .value = pdflight_on(),
                                            .action = action_pdfLight},
                                 "The first time a scanned manual opens,\n"
                                 "make a light copy (once, page by page):\n"
                                 "its pages then turn much faster. The\n"
                                 "original PDF is kept as it is.");
    }
    menu_stack[++menu_level] = &_menu_game_info_menu;
    header_changed = true;
}

void menu_savedGames(void *_)
{
    (void)_;
    if (!_menu_saved_games._created) {
        _menu_saved_games = list_createWithTitle(GAMEMENU_SWITCH_COUNT + 2, LIST_SMALL, "Saved Games");
        for (int i = 0; i < GAMEMENU_SWITCH_COUNT; i++) {
            if (strcmp(gamemenu_switches[i].section, "saved_games") == 0)
                gamemenu_add_switch(&_menu_saved_games, i);
        }
        list_addItemWithInfoNote(&_menu_saved_games,
                                 (ListItem){.label = "Arcade games",
                                            .item_type = TOGGLE,
                                            .value = gamemenu_arcade_saved_games(),
                                            .action = gamemenu_action_arcade},
                                 "Saved Games for the games in\n"
                                 "Roms/ARCADE. Off by default: an arcade\n"
                                 "core can't load a save while a game\n"
                                 "starts, so they may not work.");
        list_addItemWithInfoNote(
            &_menu_saved_games,
            (ListItem){
                .label = "Loading an older save",
                .item_type = MULTIVALUE,
                .value_max = GAMEMENU_RESUME_COUNT - 1,
                .value_labels = {"Backup", "Overwrite (default)", "Swap"},
                .value = gamemenu_resume_mode(),
                .action = gamemenu_action_resume},
            "Loading an older save from Saved Games:\n"
            "Backup keeps the last auto save as\n"
            "Previous Session, Overwrite replaces it,\n"
            "Swap trades it with that save's slot.");
        list_addItemWithInfoNote(
            &_menu_saved_games,
            (ListItem){
                .label = "Layout",
                .item_type = MULTIVALUE,
                .value_max = GAMEMENU_LAYOUT_COUNT - 1,
                .value_labels = {"Framed (default)", "Overlay"},
                .value = gamemenu_layout(),
                .action = gamemenu_action_layout},
            "Framed: the save picture in a frame,\n"
            "apart from the title bar. Overlay:\n"
            "the title bar over the picture.");
    }
    savedgames_update_enabled();
    menu_stack[++menu_level] = &_menu_saved_games;
    header_changed = true;
}

/* ---- Settings order: main-menu.json "settings" (Amiga500, 4.6.0-b3) ----
 *
 * Open MainUI shows the Settings rows in the order of the keys of the
 * "settings" object; a key set to false hides its row, and a row the object
 * doesn't name comes after the others. An array is a closed list: a row it
 * doesn't name is hidden. Tweaks only changes the order: it writes every row
 * as an object, each keeping whether it was shown (so nothing it hid comes
 * back, and nothing is hidden here: hiding Tweaks or Themes could lock the
 * user out). Keys it doesn't know stay, after the rows. "Default order"
 * removes "settings", and MainUI's own order comes back. A file that can't
 * be read is left alone.
 */
#define SETORDER_COUNT 11
#define SETORDER_SOUND 3
#define SETORDER_MUSIC 4 // Open MainUI 2.0.0
// Open MainUI rc5's own order (no main-menu.json, seen on a Mini Plus).
static const char *setorder_keys[SETORDER_COUNT] = {
    "shutdown", "brightness", "wifi", "sound", "music", "sleep",
    "display", "tweaks", "themes", "language", "about"};
static const char *setorder_labels[SETORDER_COUNT] = {
    "Shutdown", "Brightness", "Wi-Fi", "Menu sound", "Menu music", "Sleep timer",
    "Display", "Tweaks", "Themes", "Change language", "About device"};
static int setorder_current[SETORDER_COUNT];

// The row a key names: Open MainUI's names and the aliases it reads.
static int setorder_kind(const char *key)
{
    if (key == NULL)
        return -1;
    for (int i = 0; i < SETORDER_COUNT; i++)
        if (strcmp(key, setorder_keys[i]) == 0)
            return i;
    static const struct {
        const char *alias;
        const char *key;
    } aliases[] = {{"wi-fi", "wifi"}, {"theme", "themes"}, {"fixes", "tweaks"},
                   {"menuSound", "sound"}, {"menu_sound", "sound"},
                   {"sleepTimer", "sleep"}, {"sleep_timer", "sleep"},
                   {"aboutDevice", "about"}, {"about_device", "about"}};
    for (size_t i = 0; i < sizeof(aliases) / sizeof(aliases[0]); i++)
        if (strcmp(key, aliases[i].alias) == 0)
            return setorder_kind(aliases[i].key);
    return -1;
}

// The order and the shown rows as Open MainUI reads them from root.
static void setorder_read(cJSON *root, int order[SETORDER_COUNT],
                          bool shown[SETORDER_COUNT])
{
    bool seen[SETORDER_COUNT] = {false};
    int count = 0;
    for (int i = 0; i < SETORDER_COUNT; i++)
        shown[i] = true;
    cJSON *object = root ? cJSON_GetObjectItemCaseSensitive(root, "settings") : NULL;
    cJSON *item;
    if (cJSON_IsObject(object)) {
        cJSON_ArrayForEach(item, object)
        {
            int kind = setorder_kind(item->string);
            if (kind < 0)
                continue;
            if (!seen[kind])
                order[count++] = kind;
            seen[kind] = true;
            shown[kind] = cJSON_IsTrue(item);
        }
    }
    else if (cJSON_IsArray(object)) {
        cJSON_ArrayForEach(item, object)
        {
            int kind = cJSON_IsString(item) ? setorder_kind(item->valuestring) : -1;
            if (kind >= 0 && !seen[kind]) {
                order[count++] = kind;
                seen[kind] = true;
            }
        }
        for (int i = 0; i < SETORDER_COUNT; i++)
            shown[i] = seen[i];
    }
    // An order made before Menu music was there: under Menu sound, where
    // it is with MainUI's own order, not at the bottom (robcodedev)
    if (!seen[SETORDER_MUSIC] && seen[SETORDER_SOUND]) {
        int at = count++;
        for (; order[at - 1] != SETORDER_SOUND; at--)
            order[at] = order[at - 1];
        order[at] = SETORDER_MUSIC;
        seen[SETORDER_MUSIC] = true;
    }
    for (int i = 0; i < SETORDER_COUNT; i++)
        if (!seen[i])
            order[count++] = i;
}

static void setorder_load(int order[SETORDER_COUNT])
{
    bool exists = false, valid = false, shown[SETORDER_COUNT];
    cJSON *root = mainmenu_load_root(&exists, &valid);
    setorder_read(valid ? root : NULL, order, shown);
    cJSON_Delete(root);
}

// Writes order (NULL: removes "settings", MainUI's own order).
static bool setorder_store(const int *order)
{
    bool exists = false, valid = false;
    cJSON *root = mainmenu_load_root(&exists, &valid);
    if (!valid || root == NULL)
        return false;
    cJSON *old = cJSON_DetachItemFromObjectCaseSensitive(root, "settings");
    if (order == NULL) {
        bool ok = old == NULL || mainmenu_write_root(root);
        cJSON_Delete(old);
        cJSON_Delete(root);
        return ok;
    }
    if (!exists && !mainmenu_add_default_sections(root)) {
        cJSON_Delete(old);
        cJSON_Delete(root);
        return false;
    }
    cJSON *wrap = cJSON_CreateObject();
    int old_order[SETORDER_COUNT];
    bool shown[SETORDER_COUNT];
    if (wrap != NULL && old != NULL)
        cJSON_AddItemReferenceToObject(wrap, "settings", old);
    setorder_read(wrap, old_order, shown);
    cJSON_Delete(wrap);

    cJSON *settings = cJSON_CreateObject();
    bool ok = settings != NULL;
    for (int i = 0; ok && i < SETORDER_COUNT; i++)
        ok = cJSON_AddBoolToObject(settings, setorder_keys[order[i]], shown[order[i]]) != NULL;
    if (ok && cJSON_IsObject(old)) {
        cJSON *item;
        cJSON_ArrayForEach(item, old)
        {
            if (item->string == NULL || setorder_kind(item->string) >= 0)
                continue;
            cJSON *copy = cJSON_Duplicate(item, true);
            if (copy == NULL || !cJSON_AddItemToObject(settings, item->string, copy)) {
                cJSON_Delete(copy);
                ok = false;
                break;
            }
        }
    }
    cJSON_Delete(old);
    if (ok)
        ok = cJSON_AddItemToObject(root, "settings", settings);
    else
        cJSON_Delete(settings);
    ok = ok && mainmenu_write_root(root);
    cJSON_Delete(root);
    return ok;
}

// The setting at position from goes to position to, the others between
// moving up or down one place.
static void setorder_move(int order[SETORDER_COUNT], int from, int to)
{
    if (from < 0 || from >= SETORDER_COUNT || to < 0 || to >= SETORDER_COUNT)
        return;
    int kind = order[from];
    for (; from < to; from++)
        order[from] = order[from + 1];
    for (; from > to; from--)
        order[from] = order[from - 1];
    order[to] = kind;
}

// Default order is the first row, the settings after it (Andy, 6/12):
// the setting at place i is row SETORDER_TOP + i.
#define SETORDER_TOP 1

// Pick up, as Games order (robcodedev, 6/12): A picks a setting up, Up and
// Down carry it, A puts it down and saves, B puts it back.
static int setorder_pick = -1;    // the place it was picked up from, -1 none
static int setorder_pick_at = -1; // where it is now

static void setorder_showOrder(List *list, const int order[SETORDER_COUNT], int active)
{
    for (int i = 0; i < SETORDER_COUNT && SETORDER_TOP + i < list->item_count; i++) {
        snprintf(list->items[SETORDER_TOP + i].label, STR_MAX, "%s", setorder_labels[order[i]]);
        list->items[SETORDER_TOP + i].value = i;
    }
    if (active >= 0 && active < SETORDER_COUNT) {
        list->active_pos = SETORDER_TOP + active;
        list_scroll(list);
    }
}

static void setorder_show(List *list, int active)
{
    setorder_showOrder(list, setorder_current, active);
}

// The place, "[n]" on the setting carried
static void setorder_value(void *pt, char *out_label)
{
    ListItem *row = (ListItem *)pt;
    if (setorder_pick >= 0 && row - _menu_settings_order.items == SETORDER_TOP + setorder_pick_at)
        snprintf(out_label, STR_MAX, "[%d]", row->value + 1);
    else
        snprintf(out_label, STR_MAX, "%d", row->value + 1);
}

// Left/right on a row: the setting one place up or down, the cursor with it
// (from the first row left goes to the bottom, from the last right to the
// top). Not saved: the rows as they were.
static void setorder_action_move(void *pt)
{
    ListItem *item = (ListItem *)pt;
    int from = item->action_id, to = item->value;
    int order[SETORDER_COUNT];
    memcpy(order, setorder_current, sizeof(order));
    setorder_move(order, from, to);
    if (setorder_store(order)) {
        memcpy(setorder_current, order, sizeof(order));
        setorder_show(&_menu_settings_order, to);
    }
    else
        setorder_show(&_menu_settings_order, from);
}

// The rows as they will be once it is put down; nothing written
static void setorder_pickShow(void)
{
    int order[SETORDER_COUNT];
    memcpy(order, setorder_current, sizeof(order));
    setorder_move(order, setorder_pick, setorder_pick_at);
    setorder_showOrder(&_menu_settings_order, order, setorder_pick_at);
}

// The keys of the order pages, as tweaks.c reads them (order_key)
enum { ORDER_KEY_OTHER, ORDER_KEY_A, ORDER_KEY_B, ORDER_KEY_UP, ORDER_KEY_DOWN, ORDER_KEY_MENU, ORDER_KEY_LEFT, ORDER_KEY_RIGHT };

// Keys on Settings order, before Tweaks' own: true when used
static bool setorder_pickKey(int key, bool *changed)
{
    if (menu_level < 0 || menu_stack[menu_level] != &_menu_settings_order)
        return false;
    List *list = &_menu_settings_order;
    if (setorder_pick < 0) {
        int at = list->active_pos - SETORDER_TOP; // a setting, not Default order
        if (at < 0 || at >= SETORDER_COUNT)
            return false;
        // Left on the first setting or Right on the last went round to the
        // other end (the list's wrap for a value): it stays, as in Games order
        if ((key == ORDER_KEY_LEFT && at == 0) ||
            (key == ORDER_KEY_RIGHT && at == SETORDER_COUNT - 1))
            return true;
        // Left and Right move it one place here too: through the list
        // (list_keyLeft/Right) the row under the cursor showed the same
        // number again after the move, Tweaks saw no change and the screen
        // kept the old order until the next key
        if (key == ORDER_KEY_LEFT || key == ORDER_KEY_RIGHT) {
            ListItem *row = &list->items[SETORDER_TOP + at];
            row->value = at + (key == ORDER_KEY_LEFT ? -1 : 1);
            setorder_action_move(row);
            *changed = true;
            return true;
        }
        if (key != ORDER_KEY_A)
            return false;
        setorder_pick = setorder_pick_at = at;
        setorder_pickShow();
        *changed = true;
        return true;
    }
    switch (key) {
    case ORDER_KEY_UP:
        if (setorder_pick_at > 0) {
            setorder_pick_at--;
            setorder_pickShow();
            *changed = true;
        }
        break;
    case ORDER_KEY_DOWN:
        if (setorder_pick_at < SETORDER_COUNT - 1) {
            setorder_pick_at++;
            setorder_pickShow();
            *changed = true;
        }
        break;
    case ORDER_KEY_A: {
        int from = setorder_pick, to = setorder_pick_at;
        setorder_pick = setorder_pick_at = -1;
        if (from != to) {
            ListItem *row = &list->items[SETORDER_TOP + from];
            row->value = to;
            setorder_action_move(row); // written as with Left and Right
        }
        else
            setorder_show(list, from);
        *changed = true;
        break;
    }
    case ORDER_KEY_B: {
        int from = setorder_pick;
        setorder_pick = setorder_pick_at = -1;
        setorder_show(list, from);
        *changed = true;
        break;
    }
    case ORDER_KEY_MENU:
        return false; // Tweaks closes: nothing was written
    default:
        break; // other keys wait until it is put down
    }
    return true;
}

bool _confirmReset(const char *title_str, const char *message_str); // reset.h
void _notifyResetDone(const char *title_str);

// Asks first, as Games order's (Andy, 6/12): the first row, easy to press.
// _confirmReset leaves the keys off until _notifyResetDone.
static void setorder_action_default(void *pt)
{
    (void)pt;
    if (!_confirmReset("Settings order", "Settings back in\nMainUI's own order?"))
        return;
    bool stored = setorder_store(NULL);
    _notifyResetDone("Settings order");
    if (!stored)
        return;
    setorder_load(setorder_current);
    setorder_show(&_menu_settings_order, 0);
}

void menu_settingsOrder(void *_)
{
    (void)_;
    if (!_menu_settings_order._created) {
        _menu_settings_order = list_createWithTitle(SETORDER_TOP + SETORDER_COUNT, LIST_SMALL, "Settings order");
        list_addItemWithInfoNote(&_menu_settings_order,
                                 (ListItem){.label = "Default order",
                                            .action = setorder_action_default},
                                 "MainUI's own order of the Settings\n"
                                 "page.");
        for (int i = 0; i < SETORDER_COUNT; i++) {
            ListItem item = {.label = "",
                             .item_type = MULTIVALUE,
                             .value_max = SETORDER_COUNT - 1,
                             .value_formatter = setorder_value,
                             .action_id = i,
                             .action = setorder_action_move};
            list_addItemWithInfoNote(&_menu_settings_order, item,
                                     "A picks it up, up and down carry it,\n"
                                     "A puts it down and saves, B puts it\n"
                                     "back. Left and right move it one place.\n"
                                     "Restart MainUI to see it.");
        }
    }
    setorder_pick = setorder_pick_at = -1;
    setorder_load(setorder_current);
    setorder_show(&_menu_settings_order, -1);
    // the cursor on a setting, the first when the page is new
    if (_menu_settings_order.active_pos < SETORDER_TOP)
        setorder_show(&_menu_settings_order, 0);
    menu_stack[++menu_level] = &_menu_settings_order;
    header_changed = true;
}

void menu_manageConsoles(void *_); // manage_consoles_menu.h
void menu_manageApps(void *_);     // manage_consoles_menu.h

// Tweaks > Home screen: what MainUI shows before a game list.
// Home > Tabs and menus
void item_tweaksFirstPage(List *list); // menus.h
void item_quickMenu(List *list);       // menus.h

void menu_tabsAndMenus(void *_)
{
    (void)_;
    if (!_menu_tabs_menus._created) {
        _menu_tabs_menus = list_createWithTitle(5, LIST_SMALL, "Tabs and menus");
        list_addItemWithInfoNote(&_menu_tabs_menus,
                                 (ListItem){
                                     .label = "Tabs...",
                                     .description = "Show, hide",
                                     .action = menu_mainMenuItems},
                                 "Which tabs MainUI shows: Recents,\n"
                                 "Favorites, Games, Expert, Apps,\n"
                                 "Settings. Restart MainUI after changes.");
        list_addItemWithInfoNote(&_menu_tabs_menus,
                                 (ListItem){
                                     .label = "SELECT menu...",
                                     .description = "Show, hide",
                                     .action = menu_mainContextItems},
                                 "Which entries the SELECT menu of the\n"
                                 "home screen shows (Shutdown, Refresh\n"
                                 "all roms, Search...). Custom entries\n"
                                 "defined by hand are kept.");
        item_quickMenu(&_menu_tabs_menus);
        list_addItemWithInfoNote(&_menu_tabs_menus,
                                 (ListItem){
                                     .label = "Settings order...",
                                     .description = "Move the rows",
                                     .action = menu_settingsOrder},
                                 "The order of the rows in the Settings\n"
                                 "page. Restart MainUI after changes.");
        item_tweaksFirstPage(&_menu_tabs_menus);
    }
    menu_stack[++menu_level] = &_menu_tabs_menus;
    header_changed = true;
}

void menu_systemStartup(void *_); // menus.h

void menu_homeScreen(void *_)
{
    (void)_;
    if (!_menu_home_screen._created) {
        _menu_home_screen = list_createWithTitle(6, LIST_SMALL, "Home");
        item_gamesTabView(&_menu_home_screen);
        list_addItemWithInfoNote(&_menu_home_screen,
                                 (ListItem){
                                     .label = "Console view...",
                                     .description = "Pictures, count, carousel",
                                     .action = menu_consolePage},
                                 "The Expert tab's view, console pictures,\n"
                                 "game count, and the carousel's look and\n"
                                 "movement.");
        list_addItemWithInfoNote(&_menu_home_screen,
                                 (ListItem){
                                     .label = "Manage consoles...",
                                     .description = "Show, hide, order",
                                     .action = menu_manageConsoles},
                                 "Show or hide the consoles of Games\n"
                                 "and Expert, All games and Collections\n"
                                 "included. "
                                 "Nothing is removed.");
        list_addItemWithInfoNote(&_menu_home_screen,
                                 (ListItem){
                                     .label = "Manage apps...",
                                     .description = "Show, hide, order",
                                     .action = menu_manageApps},
                                 "Show or hide the apps of Apps, their\n"
                                 "order, and Apps as a list or a grid.\n"
                                 "Nothing is removed.");
        list_addItemWithInfoNote(&_menu_home_screen,
                                 (ListItem){
                                     .label = "Tabs and menus...",
                                     .description = "Tabs, SELECT, Settings",
                                     .action = menu_tabsAndMenus},
                                 "The tabs, the SELECT menu and the order\n"
                                 "of the Settings page.");
        list_addItemWithInfoNote(&_menu_home_screen,
                                 (ListItem){
                                     .label = "Startup...",
                                     .description = "First screen, first tab",
                                     .action = menu_systemStartup},
                                 "What opens when the device starts, and\n"
                                 "the home screen tab.");
        consoleview_update_enabled();
    }
    menu_stack[++menu_level] = &_menu_home_screen;
    header_changed = true;
}

#endif // TWEAKS_MAIN_MENU_H__
