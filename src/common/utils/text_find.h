#ifndef TEXT_FIND_H__
#define TEXT_FIND_H__

// Looking for words in a text, whatever their capitals (Ebook Reader, PDF
// Reader).

#include <ctype.h>
#include <string.h>

// Small letters, those with accents of western Europe, Greek and Russian too
static inline void fold(char *s)
{
    for (unsigned char *p = (unsigned char *)s; *p; p++) {
        if (*p < 0x80)
            *p = tolower(*p);
        else if (*p == 0xC3 && p[1] >= 0x80 && p[1] <= 0x9E && p[1] != 0x97)
            p[1] += 0x20;
        else if (*p == 0xCE && p[1] >= 0x91 && p[1] <= 0x9F)
            p[1] += 0x20;
        else if (*p == 0xD0 && p[1] >= 0x90 && p[1] <= 0x9F)
            p[1] += 0x20;
        else if (*p == 0xCE && p[1] >= 0xA0 && p[1] <= 0xA9) {
            *p = 0xCF;
            p[1] -= 0x20;
        }
        else if (*p == 0xD0 && p[1] >= 0xA0 && p[1] <= 0xAF) {
            *p = 0xD1;
            p[1] -= 0x20;
        }
        else if (*p == 0xE2 && p[1] == 0x80 && (p[2] == 0x99 || p[2] == 0x98)) // the printed apostrophe
            p[0] = '\'', p[1] = p[2] = 1;                                      // two letters nothing has: left out below
    }
}

// The next place of what is looked for, "'" also as the printed one
static inline int find_from(const char *s, int at, const char *what, int *end)
{
    for (const char *p = s + at; (p = strchr(p, what[0])); p++) {
        const char *a = p, *b = what;
        while (*b) {
            if (*a == 1)
                a++;
            else if (*a == *b || (*b == ' ' && *a == '\n'))
                a++, b++;
            else
                break;
        }
        if (!*b) {
            if (end)
                *end = a - s;
            return p - s;
        }
    }
    return -1;
}

#endif // TEXT_FIND_H__
