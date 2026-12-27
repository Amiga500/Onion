#ifndef TWEAKS_PREVIEW_LOOK_H__
#define TWEAKS_PREVIEW_LOOK_H__

// SPDX-License-Identifier: GPL-3.0-only
//
// Tweaks > Games > Previews > Cover look: .tmp_update/config/preview.json,
// how Open MainUI (1.2.0) draws covers and inline videos in lists. Open MainUI
// reads it once at start and never writes it. Its rules, followed here:
//  - "style": "rounded" is the rounded style, anything else is classic;
//  - "radius" 0 to 24 (8), "padding" 0 to 16 (6), "opacity" 0 to 100 (25):
//    whole numbers in range, else the default in brackets;
//  - "color": "#RRGGBB", else black;
//  - "width" (Open MainUI 1.2.1): the width kept for the preview, 160 to 480
//    px; without a valid one (Default) the theme's own layout. Default
//    removes the key: it is not the same as any width.
//  - "selectedontop" (Open MainUI 1.2.1): true draws the selected row over
//    the cover or video, across the whole screen; anything else is Off.
//    On writes true, Off removes the key.
//  - "clipselection" (Open MainUI 1.2.1 rc5): true stops the selection's
//    background at the preview; anything else is the theme's own (Default).
//    Clipped writes true, Default removes the key.
//  - "valign" (Open MainUI 1.2.1 rc5): "top" or "bottom" places the cover or
//    video at the top or bottom of its pane; anything else is the centre.
//    Center removes the key.
//  - "enabled" (Open MainUI 1.2.1 rc6): false turns the preview pane off
//    (no covers or videos in the lists, the names get the width); anything
//    else is On. Off writes false, On removes the key. The other keys stay
//    as they are, for when the pane is on again.
//  - "position": "left" puts covers and inline videos left of the names;
//    anything else is the right, the default. Right removes the key.
// A value not on Tweaks' steps (a radius of 5 written by hand) is shown as it
// is and kept until it is changed. Changes are kept here and written once,
// when the page is left, with only the keys changed: every other key stays.
// A file that is not a JSON object is never overwritten.

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cjson/cJSON.h"

#include "./game_lists_core.h"

#define PREVIEWLOOK_PATH GAMELISTS_CONFIG_DIR "/preview.json"
#define PREVIEWLOOK_MAX_SIZE (64 * 1024)

#define PREVIEWLOOK_STYLE 0
#define PREVIEWLOOK_WIDTH 1
#define PREVIEWLOOK_RADIUS 2
#define PREVIEWLOOK_PADDING 3
#define PREVIEWLOOK_COLOUR 4
#define PREVIEWLOOK_OPACITY 5
#define PREVIEWLOOK_ONTOP 6 // 0 or 1: a toggle, not a list of choices
#define PREVIEWLOOK_CLIP 7  // 0 Default, 1 Clipped
#define PREVIEWLOOK_VALIGN 8
#define PREVIEWLOOK_ENABLED 9 // 0 or 1: a toggle, On without "enabled"
#define PREVIEWLOOK_POSITION 10 // 0 Right, 1 Left
#define PREVIEWLOOK_COUNT 11

#define PREVIEWLOOK_VALIGN_TOP 0
#define PREVIEWLOOK_VALIGN_CENTER 1 // no "valign"
#define PREVIEWLOOK_VALIGN_BOTTOM 2

#define PREVIEWLOOK_CLASSIC 0
#define PREVIEWLOOK_ROUNDED 1

#define PREVIEWLOOK_WIDTH_DEFAULT 0 // no "width": the theme's layout

// The most choices one option can have: its steps and a value off them.
#define PREVIEWLOOK_CHOICES_MAX 40

// What save() and restore() did.
#define PREVIEWLOOK_SAVED 0
#define PREVIEWLOOK_DAMAGED 1      // the file is not a JSON object: left alone
#define PREVIEWLOOK_WRITE_FAILED 2 // the card could not be written

typedef struct {
    const char *key;
    int low, high, step, fallback;
} PreviewLookNumber;

// Width, radius, padding and opacity: Open MainUI's range and default,
// Tweaks' step.
static const PreviewLookNumber previewlook_numbers[PREVIEWLOOK_COUNT] = {
    [PREVIEWLOOK_WIDTH] = {"width", 160, 480, 10, PREVIEWLOOK_WIDTH_DEFAULT},
    [PREVIEWLOOK_RADIUS] = {"radius", 0, 24, 2, 8},
    [PREVIEWLOOK_PADDING] = {"padding", 0, 16, 2, 6},
    [PREVIEWLOOK_OPACITY] = {"opacity", 0, 100, 5, 25},
};

static const int previewlook_colours[] = {0x000000, 0x808080, 0xFFFFFF};
static const char *previewlook_colour_names[] = {"Black", "Grey", "White"};
#define PREVIEWLOOK_COLOUR_COUNT 3

static int previewlook_number(const cJSON *root, const char *key, int low, int high, int fallback)
{
    const cJSON *item = cJSON_GetObjectItemCaseSensitive(root, key);
    if (!cJSON_IsNumber(item) || !(item->valuedouble >= low && item->valuedouble <= high) ||
        item->valuedouble != (double)(int)item->valuedouble)
        return fallback;
    return (int)item->valuedouble;
}

static int previewlook_hex(char c)
{
    return c >= '0' && c <= '9'   ? c - '0'
           : c >= 'a' && c <= 'f' ? c - 'a' + 10
           : c >= 'A' && c <= 'F' ? c - 'A' + 10
                                  : -1;
}

static int previewlook_colour_of(const cJSON *root)
{
    const cJSON *item = cJSON_GetObjectItemCaseSensitive(root, "color");
    if (!cJSON_IsString(item) || strlen(item->valuestring) != 7 || item->valuestring[0] != '#')
        return 0x000000;
    int colour = 0;
    for (int i = 1; i < 7; i++) {
        int digit = previewlook_hex(item->valuestring[i]);
        if (digit < 0)
            return 0x000000;
        colour = colour * 16 + digit;
    }
    return colour;
}

// The values as Open MainUI reads them.
static void previewlook_read(const cJSON *root, int values[PREVIEWLOOK_COUNT])
{
    const cJSON *style = cJSON_GetObjectItemCaseSensitive(root, "style");
    values[PREVIEWLOOK_STYLE] = cJSON_IsString(style) && strcmp(style->valuestring, "rounded") == 0
                                    ? PREVIEWLOOK_ROUNDED
                                    : PREVIEWLOOK_CLASSIC;
    for (int i = 0; i < PREVIEWLOOK_COUNT; i++) {
        const PreviewLookNumber *n = &previewlook_numbers[i];
        if (n->key != NULL)
            values[i] = previewlook_number(root, n->key, n->low, n->high, n->fallback);
    }
    values[PREVIEWLOOK_COLOUR] = previewlook_colour_of(root);
    values[PREVIEWLOOK_ONTOP] = cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(root, "selectedontop")) ? 1 : 0;
    values[PREVIEWLOOK_CLIP] = cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(root, "clipselection")) ? 1 : 0;
    values[PREVIEWLOOK_ENABLED] = cJSON_IsFalse(cJSON_GetObjectItemCaseSensitive(root, "enabled")) ? 0 : 1;
    const cJSON *position = cJSON_GetObjectItemCaseSensitive(root, "position");
    values[PREVIEWLOOK_POSITION] = cJSON_IsString(position) && strcmp(position->valuestring, "left") == 0 ? 1 : 0;
    const cJSON *valign = cJSON_GetObjectItemCaseSensitive(root, "valign");
    values[PREVIEWLOOK_VALIGN] = !cJSON_IsString(valign)                    ? PREVIEWLOOK_VALIGN_CENTER
                                 : strcmp(valign->valuestring, "top") == 0    ? PREVIEWLOOK_VALIGN_TOP
                                 : strcmp(valign->valuestring, "bottom") == 0 ? PREVIEWLOOK_VALIGN_BOTTOM
                                                                              : PREVIEWLOOK_VALIGN_CENTER;
}

// The file as an object: an empty one when there is no file, NULL when it
// can't be read or is not a JSON object. (quick_menu.h uses it too.)
static cJSON *previewlook_load_file(const char *path)
{
    FILE *fp = fopen(path, "rb");
    if (fp == NULL)
        return errno == ENOENT ? cJSON_CreateObject() : NULL;
    char *text = malloc(PREVIEWLOOK_MAX_SIZE + 1);
    size_t length = text != NULL ? fread(text, 1, PREVIEWLOOK_MAX_SIZE + 1, fp) : 0;
    bool ok = text != NULL && !ferror(fp) && length <= PREVIEWLOOK_MAX_SIZE;
    fclose(fp);
    cJSON *root = NULL;
    if (ok) {
        text[length] = '\0';
        root = cJSON_Parse(text);
    }
    free(text);
    if (!cJSON_IsObject(root)) {
        cJSON_Delete(root);
        return NULL;
    }
    return root;
}

static cJSON *previewlook_load_root(void)
{
    return previewlook_load_file(PREVIEWLOOK_PATH);
}

// The values in the file now; Open MainUI's defaults when it can't be read.
static void previewlook_load(int values[PREVIEWLOOK_COUNT])
{
    cJSON *root = previewlook_load_root();
    cJSON *none = root == NULL ? cJSON_CreateObject() : NULL;
    previewlook_read(root != NULL ? root : none, values);
    cJSON_Delete(root);
    cJSON_Delete(none);
}

// The choices of an option, in order, with the value now among them (a
// value off the steps between its neighbours). Returns how many.
static int previewlook_choices(int option, int value, int *out)
{
    int count = 0;
    if (option == PREVIEWLOOK_VALIGN) {
        out[count++] = PREVIEWLOOK_VALIGN_TOP;
        out[count++] = PREVIEWLOOK_VALIGN_CENTER;
        out[count++] = PREVIEWLOOK_VALIGN_BOTTOM;
        return count;
    }
    if (option == PREVIEWLOOK_CLIP || option == PREVIEWLOOK_POSITION) {
        out[count++] = 0;
        out[count++] = 1;
        return count;
    }
    if (option == PREVIEWLOOK_STYLE) {
        out[count++] = PREVIEWLOOK_CLASSIC;
        out[count++] = PREVIEWLOOK_ROUNDED;
        return count;
    }
    if (option == PREVIEWLOOK_COLOUR) {
        bool named = false;
        for (int i = 0; i < PREVIEWLOOK_COLOUR_COUNT; i++)
            named = named || previewlook_colours[i] == value;
        if (!named)
            out[count++] = value; // its own colour, first
        for (int i = 0; i < PREVIEWLOOK_COLOUR_COUNT; i++)
            out[count++] = previewlook_colours[i];
        return count;
    }
    const PreviewLookNumber *n = &previewlook_numbers[option];
    if (option == PREVIEWLOOK_WIDTH)
        out[count++] = PREVIEWLOOK_WIDTH_DEFAULT; // first: Left from it is 480
    for (int v = n->low; v <= n->high && count < PREVIEWLOOK_CHOICES_MAX - 1; v += n->step) {
        if (value > v - n->step && value < v)
            out[count++] = value;
        out[count++] = v;
    }
    return count;
}

static int previewlook_index_of(const int *choices, int count, int value)
{
    for (int i = 0; i < count; i++)
        if (choices[i] == value)
            return i;
    return 0;
}

static void previewlook_label(int option, int value, char *out, size_t size)
{
    switch (option) {
    case PREVIEWLOOK_STYLE:
        snprintf(out, size, "%s", value == PREVIEWLOOK_ROUNDED ? "Rounded" : "Classic");
        return;
    case PREVIEWLOOK_CLIP:
        snprintf(out, size, "%s", value ? "Clipped" : "Default");
        return;
    case PREVIEWLOOK_POSITION:
        snprintf(out, size, "%s", value ? "Left" : "Right");
        return;
    case PREVIEWLOOK_VALIGN:
        snprintf(out, size, "%s", value == PREVIEWLOOK_VALIGN_TOP      ? "Top"
                                  : value == PREVIEWLOOK_VALIGN_BOTTOM ? "Bottom"
                                                                       : "Center");
        return;
    case PREVIEWLOOK_COLOUR:
        for (int i = 0; i < PREVIEWLOOK_COLOUR_COUNT; i++)
            if (previewlook_colours[i] == value) {
                snprintf(out, size, "%s", previewlook_colour_names[i]);
                return;
            }
        snprintf(out, size, "#%06X", value & 0xFFFFFF);
        return;
    case PREVIEWLOOK_OPACITY:
        snprintf(out, size, "%d%%", value);
        return;
    case PREVIEWLOOK_WIDTH:
        if (value == PREVIEWLOOK_WIDTH_DEFAULT) {
            snprintf(out, size, "Default");
            return;
        }
        snprintf(out, size, "%d px", value);
        return;
    default:
        snprintf(out, size, "%d px", value);
        return;
    }
}

static bool previewlook_set(cJSON *root, const char *key, cJSON *value)
{
    if (value == NULL)
        return false;
    bool ok = cJSON_GetObjectItemCaseSensitive(root, key) != NULL
                  ? cJSON_ReplaceItemInObjectCaseSensitive(root, key, value)
                  : cJSON_AddItemToObject(root, key, value);
    if (!ok)
        cJSON_Delete(value);
    return ok;
}

// Writes the object, or removes the file when nothing is left in it.
static int previewlook_write_file(const char *path, cJSON *root)
{
    if (root->child == NULL)
        return gamelists_remove_file(path) ? PREVIEWLOOK_SAVED
                                           : PREVIEWLOOK_WRITE_FAILED;
    char *text = cJSON_Print(root);
    if (text == NULL)
        return PREVIEWLOOK_WRITE_FAILED;
    size_t length = strlen(text);
    char *line = malloc(length + 2);
    bool ok = line != NULL;
    if (ok) {
        memcpy(line, text, length);
        memcpy(line + length, "\n", 2);
        ok = gamelists_write_text(path, line);
    }
    free(line);
    cJSON_free(text);
    return ok ? PREVIEWLOOK_SAVED : PREVIEWLOOK_WRITE_FAILED;
}

static int previewlook_write_root(cJSON *root)
{
    return previewlook_write_file(PREVIEWLOOK_PATH, root);
}

// Writes the options that differ from saved (what the page was opened with
// or last wrote), each to its own key; nothing when none does.
static int previewlook_save(const int values[PREVIEWLOOK_COUNT], const int saved[PREVIEWLOOK_COUNT])
{
    bool changed = false;
    for (int i = 0; i < PREVIEWLOOK_COUNT; i++)
        changed = changed || values[i] != saved[i];
    if (!changed)
        return PREVIEWLOOK_SAVED;

    cJSON *root = previewlook_load_root();
    if (root == NULL)
        return PREVIEWLOOK_DAMAGED;
    bool ok = true;
    for (int i = 0; ok && i < PREVIEWLOOK_COUNT; i++) {
        if (values[i] == saved[i])
            continue;
        if (i == PREVIEWLOOK_STYLE) {
            ok = previewlook_set(root, "style", cJSON_CreateString(values[i] == PREVIEWLOOK_ROUNDED ? "rounded" : "classic"));
        }
        else if (i == PREVIEWLOOK_COLOUR) {
            char colour[8];
            snprintf(colour, sizeof(colour), "#%06X", values[i] & 0xFFFFFF);
            ok = previewlook_set(root, "color", cJSON_CreateString(colour));
        }
        else if (i == PREVIEWLOOK_WIDTH && values[i] == PREVIEWLOOK_WIDTH_DEFAULT) {
            cJSON_DeleteItemFromObjectCaseSensitive(root, "width");
        }
        else if (i == PREVIEWLOOK_ONTOP) {
            if (values[i])
                ok = previewlook_set(root, "selectedontop", cJSON_CreateTrue());
            else
                cJSON_DeleteItemFromObjectCaseSensitive(root, "selectedontop");
        }
        else if (i == PREVIEWLOOK_CLIP) {
            if (values[i])
                ok = previewlook_set(root, "clipselection", cJSON_CreateTrue());
            else
                cJSON_DeleteItemFromObjectCaseSensitive(root, "clipselection");
        }
        else if (i == PREVIEWLOOK_ENABLED) {
            if (values[i])
                cJSON_DeleteItemFromObjectCaseSensitive(root, "enabled");
            else
                ok = previewlook_set(root, "enabled", cJSON_CreateFalse());
        }
        else if (i == PREVIEWLOOK_POSITION) {
            if (values[i])
                ok = previewlook_set(root, "position", cJSON_CreateString("left"));
            else
                cJSON_DeleteItemFromObjectCaseSensitive(root, "position");
        }
        else if (i == PREVIEWLOOK_VALIGN) {
            if (values[i] == PREVIEWLOOK_VALIGN_TOP || values[i] == PREVIEWLOOK_VALIGN_BOTTOM)
                ok = previewlook_set(root, "valign", cJSON_CreateString(values[i] == PREVIEWLOOK_VALIGN_TOP ? "top" : "bottom"));
            else
                cJSON_DeleteItemFromObjectCaseSensitive(root, "valign");
        }
        else {
            ok = previewlook_set(root, previewlook_numbers[i].key, cJSON_CreateNumber(values[i]));
        }
    }
    int result = ok ? previewlook_write_root(root) : PREVIEWLOOK_WRITE_FAILED;
    cJSON_Delete(root);
    return result;
}

// Restore defaults: the keys of this page are removed, so Open MainUI uses
// its own defaults (the pane on, classic, the theme's width, 8, 6, black, 25%, selected
// row beside the cover, the theme's selection, centred, on the right); every
// other key stays.
static int previewlook_restore(void)
{
    static const char *keys[] = {"style", "width", "radius", "padding", "color", "opacity", "selectedontop", "clipselection", "valign", "enabled", "position"};
    cJSON *root = previewlook_load_root();
    if (root == NULL)
        return PREVIEWLOOK_DAMAGED;
    bool had = false;
    for (size_t i = 0; i < sizeof(keys) / sizeof(keys[0]); i++) {
        had = had || cJSON_GetObjectItemCaseSensitive(root, keys[i]) != NULL;
        cJSON_DeleteItemFromObjectCaseSensitive(root, keys[i]);
    }
    int result = had ? previewlook_write_root(root) : PREVIEWLOOK_SAVED;
    cJSON_Delete(root);
    return result;
}

#endif // TWEAKS_PREVIEW_LOOK_H__
