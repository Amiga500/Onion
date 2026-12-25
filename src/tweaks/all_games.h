#ifndef TWEAKS_ALL_GAMES_H__
#define TWEAKS_ALL_GAMES_H__

#include <stdbool.h>
#include <stdio.h>
#include <string.h>

// All games (Tweaks > Home > Manage consoles): a Games entry, Emu/AllGames, with the
// games of every console in one list. script/all_games.sh makes the list
// and shows or hides the entry ("hide" in its config.json, which Open MainUI
// reads); these helpers read what it leaves, without SDL, so that they can
// be tested on the PC.

#define ALL_GAMES_CONFIG "/mnt/SDCARD/Emu/AllGames/config.json"
#define ALL_GAMES_SCRIPT "/mnt/SDCARD/.tmp_update/script/all_games.sh"
#define ALL_GAMES_RESULT "/tmp/all_games_result"
// Collections: the same for Emu/Collections, the games in a folder for each
// genre. script/collections.sh is built on all_games.sh and leaves the same.
#define COLLECTIONS_CONFIG "/mnt/SDCARD/Emu/Collections/config.json"
#define COLLECTIONS_SCRIPT "/mnt/SDCARD/.tmp_update/script/collections.sh"
#define COLLECTIONS_RESULT "/tmp/collections_result"
// The text over the dots while the list is made, which go under it in the
// dialog (theme_renderDialogBusy): no empty lines for them.
#define ALL_GAMES_BUSY "Making the list..."

// "hide": 1 (any number but 0) or true in a config.json's text
bool allGames_hiddenIn(const char *json)
{
    const char *p = json ? strstr(json, "\"hide\"") : NULL;
    if (!p)
        return false;
    p += 6;
    while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n')
        p++;
    if (*p++ != ':')
        return false;
    while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n')
        p++;
    if (strncmp(p, "true", 4) == 0)
        return true;
    return *p >= '1' && *p <= '9';
}

// Shown: the entry exists and is not hidden. Not made yet: off.
bool allGames_isShown(const char *config_path)
{
    char text[4096];
    FILE *fp = fopen(config_path, "r");
    if (!fp)
        return false;
    size_t n = fread(text, 1, sizeof(text) - 1, fp);
    fclose(fp);
    text[n] = '\0';
    return !allGames_hiddenIn(text);
}

// The message after the script, from its exit status and its result file:
// the number of games, then the consoles left out because they were never
// opened (Open MainUI makes a console's list the first time it is opened).
static void _allGames_text(int status, const char *result, char *out, size_t size)
{
    if (!out || size == 0)
        return;
    out[0] = '\0';
    if (status == 2) {
        snprintf(out, size, "No game lists yet: open your\n"
                            "consoles once, then try again.");
        return;
    }
    long count = -1;
    const char *rest = NULL;
    if (status == 0 && result && sscanf(result, "%ld", &count) == 1) {
        rest = strchr(result, '\n');
    }
    if (count < 0) {
        snprintf(out, size, "The list could not be made.");
        return;
    }
    int len = snprintf(out, size, "%ld game%s in the list.", count, count == 1 ? "" : "s");
    if (len < 0 || (size_t)len >= size)
        return;

    // The consoles left out, on short lines; the ones that do not fit
    // become "...".
    const size_t line_max = 34;
    const int lines_max = 3;
    int lines = 0, names = 0;
    size_t line_len = 0;
    bool more = false;
    while (rest && *rest) {
        while (*rest == '\n' || *rest == '\r')
            rest++;
        if (!*rest)
            break;
        size_t n = strcspn(rest, "\r\n");
        char name[64];
        if (n >= sizeof(name))
            n = sizeof(name) - 1;
        memcpy(name, rest, n);
        name[n] = '\0';
        rest += strcspn(rest, "\r\n");

        // after an empty line: the note joins lines that follow each other
        // into one paragraph, and "Not in it" went on the count's line (Rob)
        const char *head = names == 0 ? "\n \nNot in it, never opened:\n" : "";
        const char *sep = names == 0 ? "" : ", ";
        bool new_line = names > 0 && line_len + strlen(sep) + n > line_max;
        if (new_line && lines + 1 >= lines_max) {
            more = true;
            break;
        }
        size_t used = strlen(out);
        int w;
        if (new_line) {
            w = snprintf(out + used, size - used, ",\n%s", name);
            lines++;
            line_len = n;
        }
        else {
            w = snprintf(out + used, size - used, "%s%s%s", head, sep, name);
            line_len += strlen(sep) + n;
        }
        if (w < 0 || (size_t)w >= size - used) {
            out[used] = '\0';
            more = true;
            break;
        }
        names++;
    }
    if (more && names > 0) {
        size_t used = strlen(out);
        if (used + 6 < size)
            snprintf(out + used, size - used, ", ...");
    }
}

// The message alone: the button that closes it is drawn under it
// (__showInfoDialogButton). "Press A to close" in the text was not like
// the other dialogs' buttons (Rob).
void allGames_message(int status, const char *result, char *out, size_t size)
{
    _allGames_text(status, result, out, size);
}

#endif // TWEAKS_ALL_GAMES_H__
