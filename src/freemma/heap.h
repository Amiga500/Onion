#ifndef FREEMMA_HEAP_H__
#define FREEMMA_HEAP_H__

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

// The graphics memory's blocks, as the driver lists them:
//      offset      length      used_flag      task_name
#define HEAP_LIST "/proc/mi_modules/mi_sys_mma/mma_heap_name0"
#define HEAP_MAX 256

typedef struct {
    uint32_t offset, length;
} HeapBlock;

// Not a program's: the driver's own, the screen, the sound's (audioserver)
static bool heap_isKept(const char *name)
{
    static const char *const kept[] = {"CMDMEM", "sys-logConfig", "fb_device", "ao-Dev0-tmp"};
    for (size_t i = 0; i < sizeof(kept) / sizeof(*kept); i++)
        if (strcmp(name, kept[i]) == 0)
            return true;
    return strncmp(name, "daemon", 6) == 0;
}

// The blocks programs left. `screen` gets the screen's own offset. -1: no
// screen in the list, so where the others are is not known: nothing is freed.
static int heap_left(FILE *list, HeapBlock *left, int max, uint32_t *screen)
{
    char line[512], name[256];
    unsigned offset, length, used;
    int count = 0;
    bool found = false;
    while (fgets(line, sizeof(line), list)) {
        if (sscanf(line, "%x %x %x %255s", &offset, &length, &used, name) != 4 || !used)
            continue;
        if (strcmp(name, "fb_device") == 0) {
            *screen = offset;
            found = true;
        }
        if (!heap_isKept(name) && count < max)
            left[count++] = (HeapBlock){offset, length};
    }
    return found ? count : -1;
}

// What is cleared of the screen's memory: all of it, or with `keep` all but
// the page shown, `from` to `to`
static int heap_dark(uint32_t size, uint32_t from, uint32_t to, bool keep, HeapBlock dark[2])
{
    int count = 0;
    if (!keep || from >= to || to > size) {
        dark[0] = (HeapBlock){0, size};
        return 1;
    }
    if (from > 0)
        dark[count++] = (HeapBlock){0, from};
    if (to < size)
        dark[count++] = (HeapBlock){to, size - to};
    return count;
}

#endif // FREEMMA_HEAP_H__
