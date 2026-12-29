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

static bool cmd_ends_with(const char *s, size_t n, const char *word)
{
    const size_t w = strlen(word);
    return n >= w && !memcmp(s + n - w, word, w) && (n == w || strchr(" ;&|(", s[n - w - 1]));
}

// A command written on more lines, as one: next is added to all. false: it
// cannot be, it has something open (a quote, a case, a text for a command)
static bool cmd_join(char *all, size_t size, const char *next)
{
    static const char *const open[] = {"do", "then", "else", "elif", "if", "while", "until", "{", NULL};
    size_t n = strlen(all);
    char quote = 0;
    if (strstr(all, "<<") || strstr(next, "<<") || !strncmp(all, "case ", 5) || strstr(all, " case ") || !strncmp(next, "case ", 5))
        return false;
    const char *end = "";
    for (const char *s = all; *s; s++) {
        if (*s == '\\' && quote != '\'') {
            if (!s[1])
                end = "\\";
            else
                s++;
        }
        else if (quote ? *s == quote : *s == '\'' || *s == '"' || *s == '`')
            quote = quote ? 0 : *s;
        else if (*s == '#' && !quote && (s == all || s[-1] == ' '))
            return false; // the rest of the one line would be a comment
    }
    if (quote)
        return false;
    const char *between = "; ";
    if (*end) { // the line goes on after the backslash
        all[--n] = 0;
        between = "";
    }
    else if (n && strchr("&|(;", all[n - 1]))
        between = " ";
    for (int i = 0; open[i]; i++)
        if (cmd_ends_with(all, n, open[i]))
            between = " ";
    if (!*next)
        return true;
    if (n + strlen(between) + strlen(next) >= size)
        return false;
    strcat(strcat(all, between), next);
    return true;
}

// Enter was pressed on line. more: it goes on from the one before, which is
// in the list already: the whole one takes its place.
static void cmd_enter(Commands *c, char *whole, bool *partial, const char *line, bool more)
{
    if (more && *whole) {
        if (*partial)
            cmd_remove(c, cmd_find(c, whole));
        if (!cmd_join(whole, CMD_SIZE, line)) {
            *whole = 0;
            return;
        }
    }
    else if (more) // of one that could not be kept
        return;
    else
        snprintf(whole, CMD_SIZE, "%s", strlen(line) < CMD_SIZE ? line : "");
    *partial = *whole && cmd_find(c, whole) < 0; // one there before stays
    cmd_add(c, whole, false);
}

#endif // TERMINAL_COMMANDS_H__
