#ifndef INSTALLUI_WHATS_NEW_H__
#define INSTALLUI_WHATS_NEW_H__

// The "What's new" page of the installer: res/whatsnew.txt, one change per
// line ("Neo Geo | the largest games load sooner"), at most five. Lines with
// "#" are comments. "version=4.6.2-tester6" says which release the list is
// for: with any other one the page is not shown, so a list that was not
// brought up to date never describes the wrong version.
// No SDL here: test/test_whats_new.c.

#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#define WHATSNEW_MAX 5

// The page (640x480): the change on the left, what it does on the right
#define WHATSNEW_KEY_SIZE 19
#define WHATSNEW_TEXT_SIZE 18
#define WHATSNEW_KEY_X 50
#define WHATSNEW_TEXT_RIGHT 594
#define WHATSNEW_GAP 14

typedef struct {
    char key[48];
    char text[96];
} WhatsNewLine;

typedef struct {
    WhatsNewLine line[WHATSNEW_MAX];
    int count;
} WhatsNew;

// "4.6.2-tester6" is the release of 4.6.2-tester6-20270101-1a2b3c4d; "4.6.2"
// is the one of 4.6.2-20270101-1a2b3c4d, not of 4.6.2-tester6-20270101-...:
// after it comes the date
static inline bool whatsnew_isFor(const char *release, const char *version)
{
    size_t n = strlen(release);
    return n > 0 && strncmp(release, version, n) == 0 && (version[n] == '\0' || (version[n] == '-' && version[n + 1] >= '0' && version[n + 1] <= '9'));
}

// s without the spaces (and the line's end) around it
static inline char *whatsnew_trim(char *s)
{
    while (*s == ' ' || *s == '\t')
        s++;
    size_t n = strlen(s);
    while (n > 0 && strchr(" \t\r\n", s[n - 1]))
        s[--n] = '\0';
    return s;
}

// The list for this version; false when there is none to show.
static inline bool whatsnew_load(const char *path, const char *version, WhatsNew *out)
{
    memset(out, 0, sizeof(*out));
    FILE *file = fopen(path, "r");
    if (!file)
        return false;
    bool is_for = false;
    char buffer[256];
    while (fgets(buffer, sizeof(buffer), file)) {
        char *line = whatsnew_trim(buffer);
        if (*line == '\0' || *line == '#')
            continue;
        if (strncmp(line, "version=", 8) == 0) {
            is_for = whatsnew_isFor(line + 8, version);
            continue;
        }
        char *bar = strchr(line, '|');
        if (!bar || out->count >= WHATSNEW_MAX)
            continue;
        *bar = '\0';
        WhatsNewLine *entry = &out->line[out->count];
        snprintf(entry->key, sizeof(entry->key), "%s", whatsnew_trim(line));
        snprintf(entry->text, sizeof(entry->text), "%s", whatsnew_trim(bar + 1));
        if (entry->key[0])
            out->count++;
    }
    fclose(file);
    return is_for && out->count > 0;
}

#endif // INSTALLUI_WHATS_NEW_H__
