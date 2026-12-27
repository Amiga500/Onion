// jsonval <key>: print one top-level value from system.json, as the stock
// /customer/app/jsonval does (no newline; exit 1 when it is not a string or a
// number), linked to libc only. The stock one loads SDL, SDL_mixer and more.
#include "cjson/cJSON.h"
#include <stdio.h>

#define FILE_PATH "/appconfigs/system.json"
#define MAX_SIZE (64 * 1024)

static char text[MAX_SIZE + 1];

int main(int argc, char **argv)
{
    FILE *fp = argc > 1 ? fopen(FILE_PATH, "r") : NULL;
    if (fp == NULL)
        return 1;
    size_t size = fread(text, 1, MAX_SIZE, fp);
    fclose(fp);
    text[size] = '\0';

    cJSON *item = cJSON_GetObjectItem(cJSON_Parse(text), argv[1]);
    if (cJSON_IsString(item))
        fputs(item->valuestring, stdout);
    else if (cJSON_IsNumber(item))
        printf("%d", item->valueint);
    else
        return 1;
    return 0; // the process ends here: nothing to free
}
