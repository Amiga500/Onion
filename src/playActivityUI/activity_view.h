#ifndef ACTIVITY_VIEW_H__
#define ACTIVITY_VIEW_H__

#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>

// Which games the list shows, and in which order.
#define ACTIVITY_SHOWN_S 60 // played less than this: not in the list

typedef enum { ACTIVITY_MOST_PLAYED,
               ACTIVITY_LAST_PLAYED } ActivityOrder;

typedef struct ActivityKey {
    const char *file_path; // from Roms: "GBA/Game.gba"
    long long last_row;    // its newest row in the database
    int seconds;           // played, in the time looked at
} ActivityKey;

#define ACTIVITY_CONSOLE_LEN 64

// The console's folder in Roms; "" when there is none.
static void activityView_console(const char *file_path, char out[ACTIVITY_CONSOLE_LEN])
{
    out[0] = '\0';
    if (file_path == NULL)
        return;
    if (strncmp(file_path, "/mnt/SDCARD/", 12) == 0)
        file_path += 12;
    if (strncmp(file_path, "Roms/", 5) == 0)
        file_path += 5;
    const char *slash = strchr(file_path, '/');
    if (slash == NULL)
        return;
    snprintf(out, ACTIVITY_CONSOLE_LEN, "%.*s", (int)(slash - file_path), file_path);
}

// The consoles of the games, each once, in alphabetical order. FAT does not
// tell upper from lower case: neither does this.
static int activityView_consoles(const ActivityKey *keys, int count,
                                 char out[][ACTIVITY_CONSOLE_LEN], int max)
{
    int found = 0;
    for (int i = 0; i < count; i++) {
        char name[ACTIVITY_CONSOLE_LEN];
        activityView_console(keys[i].file_path, name);
        if (name[0] == '\0')
            continue;
        int at = 0;
        while (at < found && strcasecmp(out[at], name) < 0)
            at++;
        if ((at < found && strcasecmp(out[at], name) == 0) || found == max)
            continue;
        memmove(out[at + 1], out[at], (size_t)(found - at) * ACTIVITY_CONSOLE_LEN);
        strcpy(out[at], name);
        found++;
    }
    return found;
}

// The games to show, as indexes into keys, in out (room for count). console
// NULL: all of them. The last played by the order of the rows and not by
// their date: without a clock of its own the console often starts in 1970.
static int activityView_build(const ActivityKey *keys, int count, ActivityOrder order,
                              const char *console, int *out)
{
    int shown = 0;
    for (int i = 0; i < count; i++) {
        if (keys[i].seconds < ACTIVITY_SHOWN_S)
            continue;
        if (console != NULL) {
            char name[ACTIVITY_CONSOLE_LEN];
            activityView_console(keys[i].file_path, name);
            if (strcasecmp(name, console) != 0)
                continue;
        }
        int at = shown++;
        for (; at > 0; at--) {
            const ActivityKey *before = &keys[out[at - 1]];
            if (order == ACTIVITY_LAST_PLAYED ? before->last_row >= keys[i].last_row : before->seconds >= keys[i].seconds)
                break;
            out[at] = out[at - 1];
        }
        out[at] = i;
    }
    return shown;
}

// The line under a game's name. plays: those of a minute or more; a game
// tried for less each time has none, and its time is in the total only.
static void activityView_details(char *out, size_t size, const char *console, int plays)
{
    if (plays <= 0)
        snprintf(out, size, "%s, no play over a minute", console);
    else
        snprintf(out, size, "%s, %d %s", console, plays, plays == 1 ? "play" : "plays");
}

#endif // ACTIVITY_VIEW_H__
