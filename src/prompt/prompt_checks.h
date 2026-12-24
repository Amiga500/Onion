#ifndef PROMPT_CHECKS_H__
#define PROMPT_CHECKS_H__

#include <stdbool.h>
#include <stdio.h>
#include <string.h>

// --checks 1101: the first choices of the list are switches, one for each
// digit (1 on, 0 off); the choices after them are buttons, as always. When
// one of these is chosen the switches go to --checks-file, in the same form.

// Is the choice at index a switch?
static bool prompt_isCheck(const char *checks, int index)
{
    return index >= 0 && index < (int)strlen(checks);
}

// Its value in the option (anything but 0 is on).
static bool prompt_checkOn(const char *checks, int index)
{
    return prompt_isCheck(checks, index) && checks[index] != '0';
}

// The switches as they are now, written to path. False when the file could
// not be written whole: the script then finds no answer in it.
static bool prompt_writeChecks(const char *path, const char *values)
{
    FILE *fp = fopen(path, "w");
    if (fp == NULL)
        return false;
    bool ok = fprintf(fp, "%s\n", values) > 0;
    if (fclose(fp) != 0)
        ok = false;
    if (!ok)
        remove(path);
    return ok;
}

#endif // PROMPT_CHECKS_H__
