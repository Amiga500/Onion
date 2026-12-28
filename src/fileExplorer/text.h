// A text file as lines: read, changed a line at a time, written back as it
// was (Windows' line ends, no line end at the bottom) and never half.
#ifndef FILE_EXPLORER_TEXT_H__
#define FILE_EXPLORER_TEXT_H__

#include "files.h"

#define FE_TEXT_MAX (4 * 1024 * 1024)
#define FE_TEXT_LINES 200000

typedef enum { FE_NONE, FE_SET, FE_ADDED, FE_TAKEN } FeChange;

typedef struct {
    char **line;
    int n, room;
    bool crlf, open_end; // open_end: no line end at the bottom
    FeChange last;       // the last change, to undo it
    int at;
    char *old;
} FeText;

static inline void fe_text_free(FeText *t)
{
    for (int i = 0; i < t->n; i++)
        free(t->line[i]);
    free(t->line);
    free(t->old);
    *t = (FeText){0};
}

static inline bool fe_text_put(FeText *t, int at, char *s)
{
    if (!s)
        return false;
    if (t->n == t->room) {
        int room = t->room ? t->room * 2 : 256;
        char **more = realloc(t->line, room * sizeof(char *));
        if (!more) {
            free(s);
            return false;
        }
        t->line = more;
        t->room = room;
    }
    memmove(t->line + at + 1, t->line + at, (t->n - at) * sizeof(char *));
    t->line[at] = s;
    t->n++;
    return true;
}

static inline char *fe_text_take(FeText *t, int at)
{
    char *s = t->line[at];
    t->n--;
    memmove(t->line + at, t->line + at + 1, (t->n - at) * sizeof(char *));
    return s;
}

// Why it cannot be shown, or NULL
static inline const char *fe_text_read(FeText *t, const char *path)
{
    fe_text_free(t);
    FILE *f = fopen(path, "r");
    struct stat st;
    if (!f || fstat(fileno(f), &st)) {
        if (f)
            fclose(f);
        return strerror(errno);
    }
    if (st.st_size > FE_TEXT_MAX) {
        fclose(f);
        return "It is larger than 4 MB";
    }
    char *all = malloc(st.st_size + 1);
    size_t n = all ? fread(all, 1, st.st_size, f) : 0;
    fclose(f);
    if (!all || n != (size_t)st.st_size) {
        free(all);
        return "It cannot be read";
    }
    if (memchr(all, 0, n)) {
        free(all);
        return "It is not a text";
    }
    all[n] = 0;
    int lines = 0;
    for (const char *p = all; (p = memchr(p, '\n', all + n - p)); p++)
        lines++;
    if (lines > FE_TEXT_LINES) { // each has a cost of its own: 4 MB of empty ones take 100
        free(all);
        return "It has more than 200,000 lines";
    }
    t->open_end = n == 0 || all[n - 1] != '\n';
    bool ok = true;
    int cr = 0;
    for (char *s = all, *end = all + n; ok && s < end;) {
        char *nl = memchr(s, '\n', end - s);
        size_t len = (nl ? nl : end) - s;
        if (nl && len && s[len - 1] == '\r')
            cr++;
        ok = fe_text_put(t, t->n, strndup(s, len));
        s = nl ? nl + 1 : end;
    }
    free(all);
    // Windows' line ends only when all have them: others stay in the line
    t->crlf = cr > 0 && cr == t->n - t->open_end;
    if (t->crlf)
        for (int i = 0; i < t->n - t->open_end; i++)
            t->line[i][strlen(t->line[i]) - 1] = 0;
    if (ok && t->n == 0)
        ok = fe_text_put(t, 0, strdup(""));
    if (!ok) {
        fe_text_free(t);
        return "Not enough memory";
    }
    return NULL;
}

static inline bool fe_text_write(const FeText *t, const char *path)
{
    char tmp[FE_PATH];
    if (!fe_inside(fe_root, path)) { // what a script wrote, in /tmp: beside it
        if (snprintf(tmp, sizeof(tmp), "%s.part", path) >= (int)sizeof(tmp))
            return false;
    }
    else if (!fe_trash_dir(tmp, "part"))
        return false;
    FILE *f = fopen(tmp, "w");
    if (!f)
        return false;
    bool ok = true;
    for (int i = 0; ok && i < t->n; i++) {
        ok = fputs(t->line[i], f) >= 0;
        if (ok && (i < t->n - 1 || !t->open_end))
            ok = fputs(t->crlf ? "\r\n" : "\n", f) >= 0;
    }
    ok = ok && fflush(f) == 0 && fsync(fileno(f)) == 0;
    ok = fclose(f) == 0 && ok && rename(tmp, path) == 0;
    if (!ok)
        unlink(tmp);
    return ok;
}

static inline void fe_text_note(FeText *t, FeChange c, int at, char *old)
{
    free(t->old);
    t->last = c;
    t->at = at;
    t->old = old;
}

static inline bool fe_text_set(FeText *t, int at, const char *s)
{
    char *copy = strdup(s);
    if (!copy)
        return false;
    fe_text_note(t, FE_SET, at, t->line[at]);
    t->line[at] = copy;
    return true;
}

static inline bool fe_text_insert(FeText *t, int at, const char *s)
{
    if (!fe_text_put(t, at, strdup(s)))
        return false;
    fe_text_note(t, FE_ADDED, at, NULL);
    return true;
}

static inline void fe_text_remove(FeText *t, int at)
{
    if (t->n == 1) { // the last line stays, empty
        fe_text_set(t, 0, "");
        return;
    }
    fe_text_note(t, FE_TAKEN, at, fe_text_take(t, at));
}

static inline bool fe_text_undo(FeText *t)
{
    char *old = t->old;
    if (t->last == FE_SET) {
        free(t->line[t->at]);
        t->line[t->at] = old;
    }
    else if (t->last == FE_ADDED)
        free(fe_text_take(t, t->at));
    else if (t->last != FE_TAKEN || !fe_text_put(t, t->at, old))
        return false;
    t->old = NULL;
    t->last = FE_NONE;
    return true;
}

#endif // FILE_EXPLORER_TEXT_H__
