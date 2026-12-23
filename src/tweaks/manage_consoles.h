#ifndef TWEAKS_MANAGE_CONSOLES_H__
#define TWEAKS_MANAGE_CONSOLES_H__

// Tweaks > Home screen > Manage consoles (robcodedev's plan, first part):
// the consoles of Games (Emu) or Expert (RApp), hidden ones too, shown or
// hidden with "hide" in their own config.json, which Open MainUI reads. No
// other key is touched and nothing is removed. These helpers have no SDL,
// so they are tested on the PC (test_manage_consoles.c).

#include <dirent.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "cjson/cJSON.h"
#include "utils/file.h"
#include "utils/str.h"

#define MC_MAX 128

// The page: Games (Emu), Expert (RApp) or Apps (App, Manage apps). false
// and true still name Games and Expert.
#define MC_GAMES 0
#define MC_EXPERT 1
#define MC_APPS 2

typedef struct {
    char dir[STR_MAX];    // the console's folder (Emu/GBA), never its label
    char config[STR_MAX]; // its config.json
    char label[STR_MAX];  // as Open MainUI sorts it (" Search " with its spaces)
    char shown[STR_MAX];  // the label without the spaces around it
    char icon[STR_MAX];   // full path, or empty
    char icon_rel[STR_MAX]; // as written in config.json
    bool hidden;
    bool external; // a list made elsewhere: "externalcache" (All games), or Search's results
    bool has_order; // "order": a number; those with one come first
    int order;
    bool missing; // no config.json yet (All games before it is made)
    bool has_rompath; // a ROM list (Expert also lists launchers without one)
    bool flat;        // "flatlist": its games in one list, folders left out
} ManagedConsole;

static char *_mc_readText(const char *path)
{
    FILE *fp = fopen(path, "rb");
    if (fp == NULL)
        return NULL;
    char *text = NULL;
    size_t size = 0, used = 0;
    for (;;) {
        if (used + 4096 + 1 > size) {
            size_t want = size ? size * 2 : 8192;
            if (want > 1 << 20) // a config.json, not a megabyte
                break;
            char *grown = (char *)realloc(text, want);
            if (grown == NULL)
                break;
            text = grown;
            size = want;
        }
        size_t n = fread(text + used, 1, size - used - 1, fp);
        used += n;
        if (n == 0)
            break;
    }
    fclose(fp);
    if (text != NULL)
        text[used] = '\0';
    return text;
}

// "hide": true or any number but 0
static bool _mc_isHidden(const cJSON *json)
{
    const cJSON *hide = cJSON_GetObjectItemCaseSensitive(json, "hide");
    return cJSON_IsTrue(hide) || (cJSON_IsNumber(hide) && hide->valueint != 0);
}

static const char *_mc_string(const cJSON *json, const char *key)
{
    const cJSON *item = cJSON_GetObjectItemCaseSensitive(json, key);
    return cJSON_IsString(item) && item->valuestring != NULL ? item->valuestring : "";
}

// dir joined with a path relative to it, "../" and "./" taken out by
// hand: the folder may not exist yet (All games before it is made), where
// the system could not walk through it.
void mc_join(char *out, size_t size, const char *dir, const char *rel)
{
    if (rel[0] == '/') {
        snprintf(out, size, "%s", rel);
        return;
    }
    char base[STR_MAX];
    snprintf(base, sizeof(base), "%s", dir);
    size_t len = strlen(base);
    while (len > 1 && base[len - 1] == '/')
        base[--len] = '\0';
    for (;;) {
        if (strncmp(rel, "./", 2) == 0)
            rel += 2;
        else if (strncmp(rel, "../", 3) == 0) {
            char *slash = strrchr(base, '/');
            if (slash != NULL && slash != base)
                *slash = '\0';
            rel += 3;
        }
        else
            break;
    }
    snprintf(out, size, "%s/%s", base, rel);
}

// One console from its config.json. False when Open MainUI would not list it
// even shown: not a JSON object, no rompath (Games), no rompath and no launch
// (Expert: standalone launchers too), no launch (Apps).
bool mc_load(ManagedConsole *mc, const char *dir, int kind)
{
    memset(mc, 0, sizeof(*mc));
    snprintf(mc->dir, sizeof(mc->dir), "%s", dir);
    snprintf(mc->config, sizeof(mc->config), "%s/config.json", dir);
    char *text = _mc_readText(mc->config);
    cJSON *json = text ? cJSON_Parse(text) : NULL;
    free(text);
    if (!cJSON_IsObject(json)) {
        cJSON_Delete(json);
        return false;
    }
    const char *rompath = _mc_string(json, "rompath");
    const char *launch = _mc_string(json, "launch");
    if (kind == MC_APPS ? !*launch : !*rompath && !(kind == MC_EXPERT && *launch)) {
        cJSON_Delete(json);
        return false;
    }
    const char *label = _mc_string(json, "label");
    if (!*label) { // as Open MainUI: the folder's name
        label = strrchr(dir, '/') ? strrchr(dir, '/') + 1 : dir;
    }
    snprintf(mc->label, sizeof(mc->label), "%s", label);
    const char *start = mc->label;
    while (*start == ' ')
        start++;
    snprintf(mc->shown, sizeof(mc->shown), "%s", start);
    size_t len = strlen(mc->shown);
    while (len > 0 && mc->shown[len - 1] == ' ')
        mc->shown[--len] = '\0';
    snprintf(mc->icon_rel, sizeof(mc->icon_rel), "%s", _mc_string(json, "icon"));
    if (mc->icon_rel[0])
        mc_join(mc->icon, sizeof(mc->icon), dir, mc->icon_rel);
    mc->hidden = _mc_isHidden(json);
    const cJSON *external = cJSON_GetObjectItemCaseSensitive(json, "externalcache");
    mc->external = cJSON_IsTrue(external) || (cJSON_IsNumber(external) && external->valueint != 0);
    // Search's results: its config.json has no "externalcache" (as
    // all_games.sh, which leaves them out by the same rompath)
    static const char search_data[] = "App/Search/data";
    size_t rp_len = strlen(rompath);
    if (rp_len >= sizeof(search_data) - 1 &&
        strcmp(rompath + rp_len - (sizeof(search_data) - 1), search_data) == 0)
        mc->external = true;
    const cJSON *order = cJSON_GetObjectItemCaseSensitive(json, "order");
    mc->has_order = cJSON_IsNumber(order);
    mc->order = mc->has_order ? order->valueint : 0;
    mc->has_rompath = *rompath != '\0';
    const cJSON *flat = cJSON_GetObjectItemCaseSensitive(json, "flatlist");
    mc->flat = cJSON_IsTrue(flat) || (cJSON_IsNumber(flat) && flat->valueint != 0);
    cJSON_Delete(json);
    return true;
}

// Open MainUI's order (rc6, robcodedev): the consoles with "order" first,
// the lower number first; for the same number, and for those without one,
// the label without regard to case, then the folder.
static int _mc_compare(const void *a, const void *b)
{
    const ManagedConsole *x = (const ManagedConsole *)a, *y = (const ManagedConsole *)b;
    if (x->has_order != y->has_order)
        return x->has_order ? -1 : 1;
    if (x->has_order && x->order != y->order)
        return x->order < y->order ? -1 : 1;
    int n = strcasecmp(x->label, y->label);
    return n ? n : strcmp(x->dir, y->dir);
}

void mc_sort(ManagedConsole *list, int count)
{
    if (list != NULL && count > 1)
        qsort(list, (size_t)count, sizeof(*list), _mc_compare);
}

// Every console under root (Emu, RApp or App), sorted. Returns how many.
int mc_scan(const char *root, int kind, ManagedConsole *out, int max)
{
    DIR *d = opendir(root);
    if (d == NULL)
        return 0;
    int count = 0;
    struct dirent *e;
    while (count < max && (e = readdir(d)) != NULL) {
        if (e->d_name[0] == '.')
            continue;
        char dir[STR_MAX];
        if (snprintf(dir, sizeof(dir), "%s/%s", root, e->d_name) >= (int)sizeof(dir))
            continue;
        if (mc_load(&out[count], dir, kind))
            count++;
    }
    closedir(d);
    mc_sort(out, count);
    return count;
}

// Apps: Tweaks is never hidden. The Apps tab is one of the ways back to it
// that Tweaks keeps (main_menu.h, mainmenu_would_lock_out), and hidden there
// it was not one any more.
static inline bool mc_mayHide(const ManagedConsole *mc, int kind)
{
    const char *name = strrchr(mc->dir, '/');
    return kind != MC_APPS || strcmp(name ? name + 1 : mc->dir, "Tweaks") != 0;
}

// "hide" set in the console's config.json, the other keys as they were. A
// boolean stays a boolean; otherwise 1 or 0. Written whole to a temporary
// file and renamed over the old one. False when the file is unreadable, not
// a JSON object (left as it is), or cannot be written.
bool mc_setHidden(const char *config_path, bool hidden)
{
    char *text = _mc_readText(config_path);
    cJSON *json = text ? cJSON_Parse(text) : NULL;
    free(text);
    if (!cJSON_IsObject(json)) {
        cJSON_Delete(json);
        return false;
    }
    if (_mc_isHidden(json) == hidden) {
        cJSON_Delete(json);
        return true; // nothing to write
    }
    const cJSON *old = cJSON_GetObjectItemCaseSensitive(json, "hide");
    cJSON *value = cJSON_IsBool(old) ? cJSON_CreateBool(hidden) : cJSON_CreateNumber(hidden ? 1 : 0);
    bool ok = value != NULL &&
              (old ? cJSON_ReplaceItemInObjectCaseSensitive(json, "hide", value)
                   : cJSON_AddItemToObject(json, "hide", value));
    if (!ok)
        cJSON_Delete(value);
    char *out = ok ? cJSON_Print(json) : NULL;
    cJSON_Delete(json);
    ok = out != NULL && file_atomic_write(config_path, out, strlen(out));
    free(out);
    return ok;
}

// "order" set in the console's config.json (none: order < 0), the other
// keys as they were, written as mc_setHidden() does. Nothing written when
// it is already so.
bool mc_setOrder(const char *config_path, int order)
{
    char *text = _mc_readText(config_path);
    cJSON *json = text ? cJSON_Parse(text) : NULL;
    free(text);
    if (!cJSON_IsObject(json)) {
        cJSON_Delete(json);
        return false;
    }
    const cJSON *old = cJSON_GetObjectItemCaseSensitive(json, "order");
    bool same = order < 0 ? old == NULL : (cJSON_IsNumber(old) && old->valueint == order && old->valuedouble == order);
    if (same) {
        cJSON_Delete(json);
        return true;
    }
    bool ok = true;
    if (order < 0)
        cJSON_DeleteItemFromObjectCaseSensitive(json, "order");
    else {
        cJSON *value = cJSON_CreateNumber(order);
        ok = value != NULL && (old ? cJSON_ReplaceItemInObjectCaseSensitive(json, "order", value)
                                   : cJSON_AddItemToObject(json, "order", value));
        if (!ok)
            cJSON_Delete(value);
    }
    char *out = ok ? cJSON_Print(json) : NULL;
    cJSON_Delete(json);
    ok = out != NULL && file_atomic_write(config_path, out, strlen(out));
    free(out);
    return ok;
}

// Flat ROM list (robcodedev, Open MainUI 1.2.1): offered for a console
// with a ROM list of its own, hidden or not; not for Search or All games
// (externalcache) nor for an Expert launcher without a rompath.
static inline bool mc_mayFlatten(const ManagedConsole *mc)
{
    return mc->has_rompath && !mc->external && !mc->missing;
}

// "flatlist": 1 in the console's config.json for one list of all its
// games, removed for its folders (the default), the other keys as they
// were, written as mc_setHidden() does. Nothing written when it is already
// so. Open MainUI reads it when Tweaks closes; ROMs, lists and caches are
// not touched.
bool mc_setFlat(const char *config_path, bool flat)
{
    char *text = _mc_readText(config_path);
    cJSON *json = text ? cJSON_Parse(text) : NULL;
    free(text);
    if (!cJSON_IsObject(json)) {
        cJSON_Delete(json);
        return false;
    }
    const cJSON *old = cJSON_GetObjectItemCaseSensitive(json, "flatlist");
    if (flat ? cJSON_IsNumber(old) && old->valueint == 1 : old == NULL) {
        cJSON_Delete(json);
        return true;
    }
    bool ok = true;
    if (!flat)
        cJSON_DeleteItemFromObjectCaseSensitive(json, "flatlist");
    else {
        cJSON *value = cJSON_CreateNumber(1);
        ok = value != NULL && (old ? cJSON_ReplaceItemInObjectCaseSensitive(json, "flatlist", value)
                                   : cJSON_AddItemToObject(json, "flatlist", value));
        if (!ok)
            cJSON_Delete(value);
    }
    char *out = ok ? cJSON_Print(json) : NULL;
    cJSON_Delete(json);
    ok = out != NULL && file_atomic_write(config_path, out, strlen(out));
    free(out);
    return ok;
}

// The "order" of the console at position i once the list is numbered.
static inline int mc_orderAt(int i) { return (i + 1) * 10; }

// The console at from moved to to, the others between one place up or
// down. Returns the last position to number (mc_orderAt): the farther of
// the two, or the last console that had an order. Those after it have
// none and stay in their order by name. -1 when nothing moves.
int mc_move(ManagedConsole *list, int count, int from, int to)
{
    if (list == NULL || from < 0 || from >= count || to < 0 || to >= count || from == to)
        return -1;
    int last = from > to ? from : to;
    for (int i = 0; i < count; i++)
        if (list[i].has_order && i > last)
            last = i;
    ManagedConsole moved = list[from];
    if (from < to)
        memmove(&list[from], &list[from + 1], (size_t)(to - from) * sizeof(*list));
    else
        memmove(&list[to + 1], &list[to], (size_t)(from - to) * sizeof(*list));
    list[to] = moved;
    for (int i = 0; i <= last; i++) {
        list[i].has_order = true;
        list[i].order = mc_orderAt(i);
    }
    return last;
}

// Sort A to Z or Z to A (robcodedev, Open MainUI 1.2.1): every console,
// hidden ones too, by name (as mc_sort compares them), then numbered in
// tens, so each one keeps its place when others come later.
static int _mc_compareNames(const void *a, const void *b)
{
    const ManagedConsole *x = (const ManagedConsole *)a, *y = (const ManagedConsole *)b;
    int n = strcasecmp(x->label, y->label);
    return n ? n : strcmp(x->dir, y->dir);
}

static int _mc_compareNamesDown(const void *a, const void *b) { return _mc_compareNames(b, a); }

void mc_numberByName(ManagedConsole *list, int count, bool descending)
{
    if (list == NULL || count <= 0)
        return;
    qsort(list, (size_t)count, sizeof(*list), descending ? _mc_compareNamesDown : _mc_compareNames);
    for (int i = 0; i < count; i++) {
        list[i].has_order = true;
        list[i].order = mc_orderAt(i);
    }
}

// While a console is carried (Games order, A then Up and Down), the row
// i shows the console that was at this place before: the one carried at
// "to", those it passed one place closer to "from", the rest where they
// were. Nothing is written until it is put down (mc_move).
static inline int mc_pickSource(int from, int to, int i)
{
    if (i == to)
        return from;
    if (from < to && i >= from && i < to)
        return i + 1;
    if (from > to && i > to && i <= from)
        return i - 1;
    return i;
}

#endif // TWEAKS_MANAGE_CONSOLES_H__
