#ifndef PROGRESSUI_LOG_TIDY_H__
#define PROGRESSUI_LOG_TIDY_H__

/* A task's line tidied for the progress screen: scripts write for a
 * terminal ("******** Screenscraper scraping finished ********",
 * "Game Info items     : 0"). Runs of 2 or more *, = or - (with the
 * spaces around them) at the start and the end go, spaces are single, and
 * there is no space before ':'. A single mark is kept ("-5", "a - b").
 * SDL-free so it can be unit tested. */

#include <string.h>

static inline int _tidy_mark(char c) { return c == '*' || c == '=' || c == '-'; }

static inline void log_tidy(char *s)
{
    if (!s)
        return;
    size_t n = strlen(s);
    /* the end: spaces, then a run of 2+ marks, then spaces */
    size_t e = n;
    while (e > 0 && s[e - 1] == ' ')
        e--;
    size_t m = e;
    while (m > 0 && _tidy_mark(s[m - 1]))
        m--;
    if (e - m >= 2) {
        e = m;
        while (e > 0 && s[e - 1] == ' ')
            e--;
    }
    s[e] = '\0';
    /* the start, the same way */
    size_t b = 0;
    while (s[b] == ' ')
        b++;
    size_t k = b;
    while (_tidy_mark(s[k]))
        k++;
    if (k - b >= 2) {
        b = k;
        while (s[b] == ' ')
            b++;
    }
    /* single spaces, none before ':' */
    char *w = s;
    for (const char *r = s + b; *r; r++) {
        if (*r == ' ' && (r[1] == ' ' || r[1] == ':'))
            continue;
        *w++ = *r;
    }
    *w = '\0';
}

#endif
