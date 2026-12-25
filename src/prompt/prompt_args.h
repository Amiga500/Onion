#ifndef PROMPT_ARGS_H__
#define PROMPT_ARGS_H__

#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

// A choice of the list, from the command line: a new string with at most
// max characters of arg, always ended. strncpy into the malloc'd buffer
// left a choice of max characters or more (a long ROM name) without its
// end, so the list read on past it. NULL when out of memory.
static char *prompt_argCopy(const char *arg, size_t max)
{
    char *copy = malloc(max + 1);
    if (copy == NULL)
        return NULL;
    strncpy(copy, arg, max);
    copy[max] = '\0';
    return copy;
}

// A choice "Name<tab>detail": the detail goes at the right of the row, small
// and grey. label keeps the name; true when there is a detail (at most size - 1
// bytes of it in detail). The answer is still the choice's index.
static bool prompt_splitDetail(char *label, char *detail, size_t size)
{
    char *tab = strchr(label, '\t');
    if (tab == NULL)
        return false;
    strncpy(detail, tab + 1, size - 1);
    detail[size - 1] = '\0';
    *tab = '\0';
    return detail[0] != '\0';
}

// The value of the option at argv[*i] (-t, -m, -p, -s, --index-file):
// the next argument, *i moved onto it; NULL when the option is the last
// one. Read as argv[++i], an option at the end passed NULL to strncpy and
// atoi, and prompt crashed.
static const char *prompt_optionValue(int argc, char *argv[], int *i)
{
    if (*i + 1 >= argc)
        return NULL;
    return argv[++*i];
}

#endif // PROMPT_ARGS_H__
