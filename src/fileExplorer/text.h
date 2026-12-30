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

// ---- A long line on several rows ----

typedef int (*FeWidth)(const char *letter, int bytes); // in pixels

// Where the row after the one from "from" begins, or where the line ends: after
// the last space that fits, inside a word only when it has a row to itself.
static inline int fe_wrap_next(const char *s, int from, int max, FeWidth width)
{
    int at = from, space = -1, w = 0;
    while (s[at]) {
        int n = 1;
        while (n < 4 && ((unsigned char)s[at + n] & 0xC0) == 0x80 && (unsigned char)s[at] >= 0xC0)
            n++;
        w += width(s + at, n);
        if (s[at] == ' ' || s[at] == '\t')
            space = at + 1; // one at the end may go over the edge: it is not seen
        else if (w > max && at > from)
            return space > from ? space : at;
        at += n;
    }
    return at;
}

static inline int fe_wrap_rows(const char *s, int max, FeWidth width)
{
    int n = 1;
    for (int at = fe_wrap_next(s, 0, max, width); s[at]; n++)
        at = fe_wrap_next(s, at, max, width);
    return n;
}

typedef struct {
    int line, skip; // the first line on the screen, and its rows above it
} FeTop;

// The screen moved as little as it takes to have the line "at" on it, whole
// when it fits
static inline void fe_wrap_show(const FeText *t, FeTop *top, int at, int shown, int max, FeWidth width)
{
    const int mine = fe_wrap_rows(t->line[at], max, width);
    if (at == top->line && mine > shown) { // moved through by its own rows
        top->skip = top->skip > mine - shown ? mine - shown : top->skip;
        return;
    }
    if (at <= top->line || at - top->line >= shown) {
        const bool above = at <= top->line;
        *top = (FeTop){at, 0};
        if (above || mine >= shown)
            return;
    }
    else {
        int rows = -top->skip;
        for (int i = top->line; i < at && rows < shown; i++)
            rows += fe_wrap_rows(t->line[i], max, width);
        if (rows + mine <= shown)
            return;
        *top = (FeTop){at, 0};
        if (mine >= shown)
            return;
    }
    // On the last rows of the screen
    int left = shown - mine;
    while (left > 0 && top->line > 0) {
        const int n = fe_wrap_rows(t->line[--top->line], max, width);
        if (n > left)
            top->skip = n - left;
        left -= n;
    }
}

static inline void fe_wrap_reach(const FeText *t, FeTop *top, int at, int by, int shown, int max, FeWidth width)
{
    const int rows = fe_wrap_rows(t->line[at], max, width);
    fe_wrap_show(t, top, at, shown, max, width);
    if (by < 0 && rows > shown) // from below: its end first
        *top = (FeTop){at, rows - shown};
}

// Up (-1) or down (1) by a line, or by the rows of one longer than the screen
static inline void fe_wrap_move(const FeText *t, FeTop *top, int *at, int by, int shown, int max, FeWidth width)
{
    const int over = fe_wrap_rows(t->line[*at], max, width) - shown;
    if (over > 0 && *at == top->line && (by > 0 ? top->skip < over : top->skip > 0)) {
        top->skip += by * (shown - 1);
        top->skip = top->skip < 0 ? 0 : top->skip > over ? over : top->skip;
        return;
    }
    *at = by > 0 ? (*at < t->n - 1 ? *at + 1 : 0) : *at ? *at - 1 : t->n - 1;
    fe_wrap_reach(t, top, *at, by, shown, max, width);
}

// A screen up or down
static inline void fe_wrap_page(const FeText *t, FeTop *top, int *at, int by, int shown, int max, FeWidth width)
{
    const int over = fe_wrap_rows(t->line[*at], max, width) - shown;
    if (over > 0 && *at == top->line && (by > 0 ? top->skip < over : top->skip > 0)) {
        fe_wrap_move(t, top, at, by, shown, max, width);
        return;
    }
    int rows = 0, to = *at;
    while (rows < shown && to + by >= 0 && to + by < t->n)
        rows += fe_wrap_rows(t->line[to += by], max, width);
    if (to - *at != by && rows > shown) // the last one did not fit any more
        to -= by;
    *at = to;
    fe_wrap_reach(t, top, *at, by, shown, max, width);
}

#endif // FILE_EXPLORER_TEXT_H__
