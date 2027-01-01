#ifndef BATTERY_SIZE_H__
#define BATTERY_SIZE_H__

// The size of the battery's percentage chosen in Tweaks, for the header of
// the apps that do not load the theme (canvas_ui.h): "size" in the
// "batteryPercentage" of the user's overrides. 18, Silky RedOnion's, when
// none is chosen: the theme's own size is not theirs. No cJSON, no SDL.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef BATTERY_SIZE_FILE
#define BATTERY_SIZE_FILE "/mnt/SDCARD/Saves/CurrentProfile/theme/config.json"
#endif
#define BATTERY_SIZE_DEFAULT 18

// json: the file's text. Anything not understood: the default.
static inline int battery_sizeIn(const char *json)
{
    const char *p = strstr(json, "\"batteryPercentage\"");
    if (p == NULL || (p = strchr(p, '{')) == NULL)
        return BATTERY_SIZE_DEFAULT;
    const char *end = strchr(p, '}'), *size = strstr(p, "\"size\"");
    if (end == NULL || size == NULL || size > end)
        return BATTERY_SIZE_DEFAULT;
    size += 6;
    size += strspn(size, " \t\r\n:");
    const long v = strtol(size, NULL, 10);
    return v >= 10 && v <= 40 ? (int)v : BATTERY_SIZE_DEFAULT;
}

static inline int battery_sizeChosen(void)
{
    char json[8192];
    FILE *f = fopen(BATTERY_SIZE_FILE, "r");
    if (f == NULL)
        return BATTERY_SIZE_DEFAULT;
    const size_t n = fread(json, 1, sizeof(json) - 1, f);
    fclose(f);
    json[n] = '\0';
    return battery_sizeIn(json);
}

#endif // BATTERY_SIZE_H__
