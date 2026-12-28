#ifndef TWEAKS_EFFECTS_H__
#define TWEAKS_EFFECTS_H__

// Look > Effects and sounds, and its Screen saver page: the user's choices
// for every theme, in .tmp_update/config/effects.json. Open MainUI (2.0.0)
// reads it when it starts, after Tweaks too, and never writes it; without
// the file, or for a key left out, its defaults are used. So a choice that
// is the default takes its key out, the other keys are kept, also ones not
// known here, and a file that is not a JSON object is left alone.

#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "cjson/cJSON.h"

#include "./preview_look.h"

#define EFFECTS_PATH GAMELISTS_CONFIG_DIR "/effects.json"
#define EFFECTS_SAVER "screen_saver"

enum {
    EFFECTS_BACKGROUND = 0,
    EFFECTS_SOUNDS,
    EFFECTS_MUSIC,
    EFFECTS_SAVER_ON, // from here on in "screen_saver"
    EFFECTS_CLOCK,
    EFFECTS_SHOW,
    EFFECTS_SECONDS, // from here on a number with its steps
    EFFECTS_INTERVAL,
    EFFECTS_FADE,
    EFFECTS_SPEED,
    EFFECTS_COUNT
};

enum { EFFECTS_SHOW_BACKGROUND = 0,
       EFFECTS_SHOW_PICTURES,
       EFFECTS_SHOW_BOUNCE,
       EFFECTS_SHOW_COUNT };
static const char *const effects_shows[EFFECTS_SHOW_COUNT] = {"background", "pictures", "bounce"};
static const char *const effects_show_names[EFFECTS_SHOW_COUNT] = {"Background", "Pictures", "Moving cover"};

#define EFFECTS_STEPS_MAX 7
#define EFFECTS_CHOICES_MAX (EFFECTS_STEPS_MAX + 1) // and a value written by hand

typedef struct {
    const char *key;
    int usual; // Open MainUI's default
    int low, high;
    int steps[EFFECTS_STEPS_MAX];
    int count;
} EffectsOption;

static const EffectsOption effects_options[EFFECTS_COUNT] = {
    [EFFECTS_BACKGROUND] = {"moving_background", 1, 0, 1, {0, 1}, 2},
    [EFFECTS_SOUNDS] = {"sound_effects", 1, 0, 1, {0, 1}, 2},
    [EFFECTS_MUSIC] = {"section_music", 1, 0, 1, {0, 1}, 2},
    [EFFECTS_SAVER_ON] = {"enabled", 0, 0, 1, {0, 1}, 2},
    [EFFECTS_CLOCK] = {"clock", 0, 0, 1, {0, 1}, 2},
    [EFFECTS_SHOW] = {"show", EFFECTS_SHOW_BACKGROUND, 0, EFFECTS_SHOW_COUNT - 1, {0, 1, 2}, 3},
    [EFFECTS_SECONDS] = {"seconds", 60, 5, 3600, {15, 30, 60, 120, 180, 300, 600}, 7},
    [EFFECTS_INTERVAL] = {"interval", 10, 3, 600, {5, 10, 20, 30, 60}, 5},
    [EFFECTS_FADE] = {"fade", 1, 0, 5, {0, 1, 2, 3, 5}, 5},
    [EFFECTS_SPEED] = {"speed", 60, 10, 300, {30, 60, 120}, 3},
};

// Where the pictures come from; the first is Open MainUI's default
#define EFFECTS_FOLDERS 3
static const char *const effects_folders[EFFECTS_FOLDERS] = {
    "/mnt/SDCARD/Screenshots",
    "/mnt/SDCARD/Media/Pictures",
    "/mnt/SDCARD/Backgrounds",
};
static const char *const effects_folder_names[EFFECTS_FOLDERS] = {"Screenshots", "My pictures", "Backgrounds"};

static const cJSON *effects_item(const cJSON *root, int option)
{
    if (option >= EFFECTS_SAVER_ON)
        root = cJSON_GetObjectItemCaseSensitive(root, EFFECTS_SAVER);
    return cJSON_GetObjectItemCaseSensitive(root, effects_options[option].key);
}

static int effects_value(const cJSON *root, int option)
{
    const EffectsOption *o = &effects_options[option];
    const cJSON *item = effects_item(root, option);
    if (option == EFFECTS_SHOW) {
        for (int i = 0; cJSON_IsString(item) && i < EFFECTS_SHOW_COUNT; i++)
            if (strcmp(item->valuestring, effects_shows[i]) == 0)
                return i;
    }
    else if (option >= EFFECTS_SECONDS) {
        if (cJSON_IsNumber(item))
            return item->valuedouble < o->low    ? o->low
                   : item->valuedouble > o->high ? o->high
                                                 : (int)item->valuedouble;
    }
    else if (cJSON_IsBool(item)) {
        return cJSON_IsTrue(item) ? 1 : 0;
    }
    return o->usual;
}

// Every option, and the folder of the pictures without a "/" at its end
static void effects_load(int values[EFFECTS_COUNT], char *folder, size_t size)
{
    cJSON *root = previewlook_load_file(EFFECTS_PATH); // NULL: the defaults
    for (int i = 0; i < EFFECTS_COUNT; i++)
        values[i] = effects_value(root, i);
    const cJSON *item = cJSON_GetObjectItemCaseSensitive(
        cJSON_GetObjectItemCaseSensitive(root, EFFECTS_SAVER), "folder");
    snprintf(folder, size, "%s", cJSON_IsString(item) && item->valuestring[0] ? item->valuestring : effects_folders[0]);
    for (size_t n = strlen(folder); n > 1 && folder[n - 1] == '/'; n--)
        folder[n - 1] = '\0';
    cJSON_Delete(root);
}

// One key to value (NULL: out of the file, the default). PREVIEWLOOK_SAVED,
// _DAMAGED or _WRITE_FAILED.
static int effects_write(bool in_saver, const char *key, cJSON *value)
{
    cJSON *root = previewlook_load_file(EFFECTS_PATH);
    if (root == NULL) {
        cJSON_Delete(value);
        return PREVIEWLOOK_DAMAGED;
    }
    cJSON *parent = root;
    bool ok = true;
    if (in_saver) {
        parent = cJSON_GetObjectItemCaseSensitive(root, EFFECTS_SAVER);
        if (!cJSON_IsObject(parent)) {
            parent = cJSON_CreateObject();
            ok = previewlook_set(root, EFFECTS_SAVER, parent);
        }
    }
    if (!ok)
        cJSON_Delete(value);
    else if (value != NULL)
        ok = previewlook_set(parent, key, value);
    else
        cJSON_DeleteItemFromObjectCaseSensitive(parent, key);
    if (ok && in_saver && parent->child == NULL)
        cJSON_DeleteItemFromObjectCaseSensitive(root, EFFECTS_SAVER);
    int result = ok ? previewlook_write_file(EFFECTS_PATH, root) : PREVIEWLOOK_WRITE_FAILED;
    cJSON_Delete(root);
    return result;
}

static int effects_set(int option, int value)
{
    const EffectsOption *o = &effects_options[option];
    cJSON *item = NULL;
    if (value != o->usual) {
        item = option == EFFECTS_SHOW         ? cJSON_CreateString(effects_shows[value])
               : option >= EFFECTS_SECONDS ? cJSON_CreateNumber(value)
                                           : cJSON_CreateBool(value);
        if (item == NULL)
            return PREVIEWLOOK_WRITE_FAILED;
    }
    return effects_write(option >= EFFECTS_SAVER_ON, o->key, item);
}

static int effects_setFolder(const char *folder)
{
    cJSON *item = NULL;
    if (strcmp(folder, effects_folders[0]) != 0 && (item = cJSON_CreateString(folder)) == NULL)
        return PREVIEWLOOK_WRITE_FAILED;
    return effects_write(true, "folder", item);
}

// The choices of an option in order, a value between the steps among them.
// Returns how many.
static int effects_choices(int option, int value, int out[EFFECTS_CHOICES_MAX])
{
    const EffectsOption *o = &effects_options[option];
    int count = 0;
    bool placed = false;
    for (int i = 0; i < o->count; i++) {
        if (!placed && value < o->steps[i])
            out[count++] = value;
        placed = placed || value <= o->steps[i];
        out[count++] = o->steps[i];
    }
    if (!placed)
        out[count++] = value;
    return count;
}

static void effects_time(int seconds, char *out, size_t size)
{
    if (seconds >= 60 && seconds % 60 == 0)
        snprintf(out, size, "%d minute%s", seconds / 60, seconds == 60 ? "" : "s");
    else
        snprintf(out, size, "%d second%s", seconds, seconds == 1 ? "" : "s");
}

static void effects_label(int option, int value, char *out, size_t size)
{
    if (option == EFFECTS_SHOW)
        snprintf(out, size, "%s", effects_show_names[value]);
    else if (option == EFFECTS_FADE && value == 0)
        snprintf(out, size, "Off");
    else if (option == EFFECTS_SPEED) {
        const int *steps = effects_options[EFFECTS_SPEED].steps;
        if (value == steps[0] || value == steps[1] || value == steps[2])
            snprintf(out, size, "%s", value == steps[0] ? "Slow" : value == steps[1] ? "Normal"
                                                                                     : "Fast");
        else
            snprintf(out, size, "%d pixels/s", value);
    }
    else
        effects_time(value, out, size);
    if (value == effects_options[option].usual)
        snprintf(out + strlen(out), size - strlen(out), " (default)");
}

// Whether a row of the Screen saver page changes something: the pictures'
// own with Pictures only, the speed with Moving cover only
static bool effects_inUse(int option, int show)
{
    if (option == EFFECTS_INTERVAL || option == EFFECTS_FADE)
        return show == EFFECTS_SHOW_PICTURES;
    return option != EFFECTS_SPEED || show == EFFECTS_SHOW_BOUNCE;
}

// The console sleeps before it starts (the sleep timer, in minutes, 0: off)
static bool effects_neverSeen(int seconds, int sleep_minutes)
{
    return sleep_minutes > 0 && seconds >= sleep_minutes * 60;
}

#endif // TWEAKS_EFFECTS_H__
