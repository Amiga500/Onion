#ifndef PM_ONLY_H__
#define PM_ONLY_H__

// --auto_update --only FILE: an update with the changed files only
// (tools/delta/make_delta.py) copies again only the packages it changed, one
// "App/Kids Mode" a line in FILE. All of them took 43 s of a 145 s update on
// a Mini Plus, seven of the 62 having changed. A package with a file missing
// on the card is copied too: a migration can have removed it for that.
// Without FILE, or when it cannot be read, all of them, as a full update.

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

// The list's text, to be freed; NULL when it cannot be read whole.
static inline char *pm_onlyRead(const char *path)
{
    FILE *fp = fopen(path, "rb");
    if (!fp)
        return NULL;

    const size_t size_max = 64 * 1024; // a few kB with every package in it
    char *text = (char *)malloc(size_max);
    size_t size = text ? fread(text, 1, size_max, fp) : 0;
    bool whole = text && !ferror(fp) && size < size_max;
    fclose(fp);

    if (!whole) {
        free(text);
        return NULL;
    }
    text[size] = '\0';
    return text;
}

// Whole lines, without case (as the card's file system)
static inline bool pm_onlyListed(const char *list, const char *layer, const char *name)
{
    const size_t layer_len = strlen(layer), name_len = strlen(name);

    while (*list) {
        size_t len = strcspn(list, "\r\n");
        if (len == layer_len + 1 + name_len && list[layer_len] == '/' &&
            strncasecmp(list, layer, layer_len) == 0 &&
            strncasecmp(list + layer_len + 1, name, name_len) == 0)
            return true;
        list += len;
        list += strspn(list, "\r\n");
    }
    return false;
}

#endif // PM_ONLY_H__
