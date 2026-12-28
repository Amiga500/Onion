#ifndef TERMINAL_COMMANDS_H__
#define TERMINAL_COMMANDS_H__

// The commands to choose from: the ready ones, the ones kept and the last
// ones used. The file has a line each, "keep COMMAND" or "used COMMAND", the
// newest first.

#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#define CMD_SIZE 256
#define CMD_USED 20 // of the used ones, how many
#define CMD_MAX 60

typedef struct {
    char text[CMD_SIZE];
    bool keep;
} Command;

typedef struct {
    Command list[CMD_MAX];
    int n;
} Commands;

static void cmd_read(Commands *c, const char *path)
{
    char line[CMD_SIZE + 16];
    c->n = 0;
    FILE *f = fopen(path, "r");
    if (!f)
        return;
    while (c->n < CMD_MAX && fgets(line, sizeof(line), f)) {
        size_t len = strcspn(line, "\r\n");
        if (!line[len]) { // too long, or the end of a file cut short
            int ch;
            while ((ch = fgetc(f)) != EOF && ch != '\n')
                ;
            if (len >= sizeof(line) - 1)
                continue;
        }
        line[len] = 0;
        bool keep = !strncmp(line, "keep ", 5);
        if ((!keep && strncmp(line, "used ", 5)) || !line[5] || len - 5 >= CMD_SIZE)
            continue;
        c->list[c->n].keep = keep;
        strcpy(c->list[c->n++].text, line + 5);
    }
    fclose(f);
}

static bool cmd_write(const Commands *c, const char *path)
{
    char tmp[512];
    if (snprintf(tmp, sizeof(tmp), "%s.tmp", path) >= (int)sizeof(tmp))
        return false;
    FILE *f = fopen(tmp, "w");
    if (!f)
        return false;
    for (int i = 0; i < c->n; i++)
        fprintf(f, "%s %s\n", c->list[i].keep ? "keep" : "used", c->list[i].text);
    bool ok = !ferror(f) && fflush(f) == 0 && fsync(fileno(f)) == 0;
    ok = fclose(f) == 0 && ok;
    if (ok && rename(tmp, path) == 0)
        return true;
    unlink(tmp);
    return false;
}

static int cmd_find(const Commands *c, const char *text)
{
    for (int i = 0; i < c->n; i++)
        if (!strcmp(c->list[i].text, text))
            return i;
    return -1;
}

static void cmd_remove(Commands *c, int i)
{
    if (i < 0 || i >= c->n)
        return;
    memmove(&c->list[i], &c->list[i + 1], sizeof(Command) * (c->n - i - 1));
    c->n--;
}

// text comes first, as kept or used; one kept stays kept
static void cmd_add(Commands *c, const char *text, bool keep)
{
    size_t len = strlen(text);
    if (len == 0 || len >= CMD_SIZE || strpbrk(text, "\r\n"))
        return;
    char copy[CMD_SIZE];
    memcpy(copy, text, len + 1); // text may be one of the list
    int i = cmd_find(c, copy);
    if (i >= 0) {
        keep = keep || c->list[i].keep;
        cmd_remove(c, i);
    }
    int used = 0, last = -1;
    for (i = 0; i < c->n; i++)
        if (!c->list[i].keep) {
            used++;
            last = i;
        }
    if (last >= 0 && (c->n == CMD_MAX || (!keep && used >= CMD_USED)))
        cmd_remove(c, last); // the oldest used one makes room
    if (c->n == CMD_MAX)
        return;
    memmove(&c->list[1], &c->list[0], sizeof(Command) * c->n);
    memcpy(c->list[0].text, copy, len + 1);
    c->list[0].keep = keep;
    c->n++;
}

#endif // TERMINAL_COMMANDS_H__
