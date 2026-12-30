#ifndef EBOOK_SHELF_H__
#define EBOOK_SHELF_H__

// The books on the card, and where each was left. All in one file, a line a
// book, written whole beside the old one and then put in its place: a power
// cut leaves one or the other.

#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>

#include "book.h"

#define SH_PATH 512

typedef struct {
    char path[SH_PATH], title[200], author[120];
    long size;
    int part, at; // where it was left
    float done;   // 0 to 1
    int read;     // the higher, the later; 0: never opened
    bool finished;
    bool off;  // taken off the shelf: the file stays on the card
    bool here; // still on the card
} ShBook;

typedef struct {
    ShBook *book;
    int n, room, last; // last: the highest "read"
    bool changed; // a book known already has another path, size or title: to be written
} Shelf;

typedef struct {
    int part, at;
    float done;
    char text[100];
} ShMark;

static void sh_free(Shelf *s)
{
    free(s->book);
    memset(s, 0, sizeof(*s));
}

static ShBook *sh_new(Shelf *s, const char *path)
{
    if (strlen(path) >= SH_PATH || strpbrk(path, "\t\r\n") || !bk_grow((void **)&s->book, &s->room, s->n + 1, sizeof(ShBook)))
        return NULL;
    ShBook *b = &s->book[s->n++];
    memset(b, 0, sizeof(*b));
    strcpy(b->path, path);
    return b;
}

static int sh_find(const Shelf *s, const char *path)
{
    for (int i = 0; i < s->n; i++)
        if (!strcmp(s->book[i].path, path))
            return i;
    return -1;
}

static void sh_clean(char *s) // one line, no tabs
{
    for (; *s; s++)
        if (*s == '\t' || *s == '\n' || *s == '\r')
            *s = ' ';
}

static bool sh_put_in_place(FILE *f, const char *tmp, const char *path)
{
    bool ok = !ferror(f) && fflush(f) == 0 && fsync(fileno(f)) == 0;
    ok = fclose(f) == 0 && ok;
    if (ok && rename(tmp, path) == 0)
        return true;
    unlink(tmp);
    return false;
}

static void sh_read(Shelf *s, const char *file)
{
    char line[SH_PATH + 500];
    FILE *f = fopen(file, "r");
    memset(s, 0, sizeof(*s));
    if (!f)
        return;
    while (fgets(line, sizeof(line), f)) {
        char *field[9] = {0}, *p = line;
        int n = 0;
        if (!strchr(line, '\n')) // cut short
            continue;
        line[strcspn(line, "\r\n")] = 0;
        while (n < 9) {
            field[n++] = p;
            if (!(p = strchr(p, '\t')))
                break;
            *p++ = 0;
        }
        if (n < 9 || !field[6][0] || sh_find(s, field[6]) >= 0)
            continue;
        ShBook *b = sh_new(s, field[6]);
        if (!b)
            continue;
        b->size = atol(field[0]);
        b->read = atoi(field[1]);
        b->part = atoi(field[2]);
        b->at = atoi(field[3]);
        b->done = atoi(field[4]) / 10000.0f;
        b->finished = atoi(field[5]) & 1;
        b->off = atoi(field[5]) & 2;
        snprintf(b->title, sizeof(b->title), "%s", field[7]);
        snprintf(b->author, sizeof(b->author), "%s", field[8]);
        if (b->part < 0 || b->at < 0)
            b->part = b->at = 0;
        if (b->read > s->last)
            s->last = b->read;
    }
    fclose(f);
}

static bool sh_write(const Shelf *s, const char *file)
{
    char tmp[SH_PATH + 8];
    snprintf(tmp, sizeof(tmp), "%s.tmp", file);
    FILE *f = fopen(tmp, "w");
    if (!f)
        return false;
    for (int i = 0; i < s->n; i++) {
        const ShBook *b = &s->book[i];
        if (b->here || b->read || b->finished || b->off) // one taken away may come back
            fprintf(f, "%ld\t%d\t%d\t%d\t%d\t%d\t%s\t%s\t%s\n", b->size, b->read, b->part, b->at, (int)(b->done * 10000), b->finished + 2 * b->off, b->path, b->title, b->author);
    }
    return sh_put_in_place(f, tmp, file);
}

static int sh_off(const Shelf *s) // on the card and off the shelf
{
    int n = 0;
    for (int i = 0; i < s->n; i++)
        n += s->book[i].off && s->book[i].here;
    return n;
}

static void sh_marks_file(const char *folder, const ShBook *b, char *out, size_t room);

static const char *sh_marks; // the folder of the bookmarks, if they are to follow

// Its size or its title is another now: the bookmarks are named after them
static void sh_marks_follow(const ShBook *was, const ShBook *is)
{
    char from[SH_PATH], to[SH_PATH];
    if (!sh_marks)
        return;
    sh_marks_file(sh_marks, was, from, sizeof(from));
    sh_marks_file(sh_marks, is, to, sizeof(to));
    if (strcmp(from, to) && access(to, F_OK) != 0)
        rename(from, to);
}

// The last one added: is it one already known, moved or with another name?
// The place that one was in is empty and the size is the same, the title too.
// A plain text has its file's name for a title: there the size alone, when it
// is not a tiny one. Returns the one to go on with.
static ShBook *sh_moved(Shelf *s)
{
    ShBook *n = &s->book[s->n - 1];
    for (int pass = 0; pass < 2; pass++)
        for (int k = 0; k < s->n - 1; k++) {
            ShBook *o = &s->book[k];
            if (o->here || o->size != n->size || access(o->path, F_OK) == 0)
                continue;
            if (pass ? n->size < 1000 || book_kind(n->path) == BK_EPUB || book_kind(o->path) != book_kind(n->path) : strcmp(o->title, n->title) != 0)
                continue;
            sh_marks_follow(o, n);
            s->changed = true;
            strcpy(o->path, n->path);
            strcpy(o->title, n->title);
            o->here = n->here;
            s->n--;
            return o;
        }
    return n;
}

// The books under a folder. wait(name) is called for each one that has to be
// opened for its title; false from it stops the search. opened(), if set, sees
// each new book while it is open.
static void (*sh_opened)(ShBook *n, Book *b);

static bool sh_look(Shelf *s, const char *folder, int deep, bool (*wait)(const char *name))
{
    DIR *d = opendir(folder);
    struct dirent *e;
    bool go_on = true;
    if (!d)
        return true;
    while (go_on && (e = readdir(d))) {
        char path[SH_PATH];
        struct stat st;
        if (e->d_name[0] == '.' || snprintf(path, sizeof(path), "%s/%s", folder, e->d_name) >= SH_PATH || stat(path, &st) != 0)
            continue;
        if (S_ISDIR(st.st_mode)) {
            if (deep > 0)
                go_on = sh_look(s, path, deep - 1, wait);
            continue;
        }
        if (book_kind(path) < 0 || s->n > 5000)
            continue;
        int i = sh_find(s, path);
        if (i >= 0 && s->book[i].size == st.st_size) {
            s->book[i].here = true;
            continue;
        }
        if (wait && !wait(e->d_name)) {
            go_on = false;
            break;
        }
        Book b;
        ShBook *n = i >= 0 ? &s->book[i] : sh_new(s, path);
        if (!n)
            continue;
        const ShBook was = *n;
        n->here = true;
        n->size = st.st_size;
        if (book_open(&b, path)) {
            snprintf(n->title, sizeof(n->title), "%s", b.title);
            snprintf(n->author, sizeof(n->author), "%.*s", (int)sizeof(n->author) - 1, b.author);
            if (i < 0 && sh_opened)
                sh_opened(n, &b);
            book_close(&b);
        }
        else {
            snprintf(n->title, sizeof(n->title), "%.*s", (int)sizeof(n->title) - 1, e->d_name);
            n->author[0] = 0;
        }
        sh_clean(n->title);
        sh_clean(n->author);
        if (i >= 0) { // the same file, changed: the place stays, a part that is no more is the first
            sh_marks_follow(&was, n);
            s->changed = true;
        }
        else
            sh_moved(s);
    }
    closedir(d);
    return go_on;
}

static int sh_by_name(const void *a, const void *b)
{
    const ShBook *x = a, *y = b;
    if (x->here != y->here)
        return y->here - x->here;
    if (x->read != y->read && (x->read || y->read)) // the last read first, then the new ones
        return y->read > x->read ? 1 : -1;
    const char *s = x->title, *t = y->title;
    s += !strncasecmp(s, "the ", 4) ? 4 : 0;
    t += !strncasecmp(t, "the ", 4) ? 4 : 0;
    const int by = strcasecmp(s, t);
    return by ? by : strcmp(x->path, y->path);
}

static void sh_sort(Shelf *s)
{
    if (s->n > 1)
        qsort(s->book, s->n, sizeof(ShBook), sh_by_name);
}

static int sh_count(const Shelf *s) // sorted: the ones on the card come first
{
    int n = 0;
    while (n < s->n && s->book[n].here)
        n++;
    return n;
}

// ---- Bookmarks: a file a book, named after its title ----

static void sh_marks_file(const char *folder, const ShBook *b, char *out, size_t room)
{
    uint64_t h = 1469598103934665603u; // of what stays when the file is moved
    char key[240];
    snprintf(key, sizeof(key), "%ld %s", b->size, b->title);
    for (const char *p = key; *p; p++)
        h = (h ^ (unsigned char)*p) * 1099511628211u;
    snprintf(out, room, "%s/%016llx.marks", folder, (unsigned long long)h);
}

static int sh_marks_read(const char *file, ShMark *m, int most)
{
    char line[200];
    int n = 0, done, used;
    FILE *f = fopen(file, "r");
    if (!f)
        return 0;
    while (n < most && fgets(line, sizeof(line), f)) {
        memset(&m[n], 0, sizeof(m[n]));
        if (sscanf(line, "%d %d %d %n", &m[n].part, &m[n].at, &done, &used) < 3 || m[n].part < 0 || m[n].at < 0)
            continue;
        m[n].done = done / 10000.0f;
        line[strcspn(line, "\r\n")] = 0;
        snprintf(m[n].text, sizeof(m[n].text), "%s", line + used);
        n++;
    }
    fclose(f);
    return n;
}

static bool sh_marks_write(const char *file, const ShMark *m, int n)
{
    char tmp[SH_PATH + 8];
    if (!n)
        return unlink(file) == 0 || access(file, F_OK) != 0;
    snprintf(tmp, sizeof(tmp), "%s.tmp", file);
    FILE *f = fopen(tmp, "w");
    if (!f)
        return false;
    for (int i = 0; i < n; i++)
        fprintf(f, "%d %d %d %s\n", m[i].part, m[i].at, (int)(m[i].done * 10000), m[i].text);
    return sh_put_in_place(f, tmp, file);
}

// ---- Where the reader used before this one (PixelReader) left a book ----

static void sh_md5(const uint8_t *s, size_t len, char *hex)
{
    static const uint8_t turn[64] = {7, 12, 17, 22, 7, 12, 17, 22, 7, 12, 17, 22, 7, 12, 17, 22, 5, 9, 14, 20, 5, 9, 14, 20, 5, 9, 14, 20, 5, 9, 14, 20, 4, 11, 16, 23, 4, 11, 16, 23, 4, 11, 16, 23, 4, 11, 16, 23, 6, 10, 15, 21, 6, 10, 15, 21, 6, 10, 15, 21, 6, 10, 15, 21};
    static const uint32_t k[64] = {
        0xd76aa478, 0xe8c7b756, 0x242070db, 0xc1bdceee, 0xf57c0faf, 0x4787c62a, 0xa8304613, 0xfd469501, 0x698098d8, 0x8b44f7af, 0xffff5bb1, 0x895cd7be, 0x6b901122, 0xfd987193, 0xa679438e, 0x49b40821,
        0xf61e2562, 0xc040b340, 0x265e5a51, 0xe9b6c7aa, 0xd62f105d, 0x02441453, 0xd8a1e681, 0xe7d3fbc8, 0x21e1cde6, 0xc33707d6, 0xf4d50d87, 0x455a14ed, 0xa9e3e905, 0xfcefa3f8, 0x676f02d9, 0x8d2a4c8a,
        0xfffa3942, 0x8771f681, 0x6d9d6122, 0xfde5380c, 0xa4beea44, 0x4bdecfa9, 0xf6bb4b60, 0xbebfbc70, 0x289b7ec6, 0xeaa127fa, 0xd4ef3085, 0x04881d05, 0xd9d4d039, 0xe6db99e5, 0x1fa27cf8, 0xc4ac5665,
        0xf4292244, 0x432aff97, 0xab9423a7, 0xfc93a039, 0x655b59c3, 0x8f0ccc92, 0xffeff47d, 0x85845dd1, 0x6fa87e4f, 0xfe2ce6e0, 0xa3014314, 0x4e0811a1, 0xf7537e82, 0xbd3af235, 0x2ad7d2bb, 0xeb86d391};
    uint32_t h[4] = {0x67452301, 0xefcdab89, 0x98badcfe, 0x10325476};
    const size_t blocks = (len + 8) / 64 + 1;
    for (size_t b = 0; b < blocks; b++) {
        uint8_t block[64] = {0};
        uint32_t w[16], v[4];
        for (size_t i = 0; i < 64; i++) {
            const size_t at = b * 64 + i;
            block[i] = at < len ? s[at] : at == len ? 0x80 : 0;
        }
        if (b == blocks - 1)
            for (int i = 0; i < 8; i++)
                block[56 + i] = (uint64_t)len * 8 >> (8 * i);
        for (int i = 0; i < 16; i++)
            w[i] = zip_u32(block + i * 4);
        memcpy(v, h, sizeof(v));
        for (int i = 0; i < 64; i++) {
            const uint32_t f = i < 16 ? (v[1] & v[2]) | (~v[1] & v[3]) : i < 32 ? (v[3] & v[1]) | (~v[3] & v[2]) : i < 48 ? v[1] ^ v[2] ^ v[3] : v[2] ^ (v[1] | ~v[3]);
            const int g = i < 16 ? i : i < 32 ? (5 * i + 1) % 16 : i < 48 ? (3 * i + 5) % 16 : 7 * i % 16;
            const uint32_t sum = v[0] + f + k[i] + w[g];
            v[0] = v[3];
            v[3] = v[2];
            v[2] = v[1];
            v[1] += sum << turn[i] | sum >> (32 - turn[i]);
        }
        for (int i = 0; i < 4; i++)
            h[i] += v[i];
    }
    for (int i = 0; i < 16; i++)
        sprintf(hex + i * 2, "%02x", h[i / 4] >> (i % 4 * 8) & 255);
}

// The name it gave to a book: of an epub, from its .opf file; of a text, from
// all of it, with a line end after the last one too
static bool sh_old_name(Book *b, const char *path, char *hex)
{
    uint8_t *s = NULL;
    size_t len = 0;
    if (b->kind == BK_EPUB)
        s = b->opf ? (uint8_t *)zip_get(&b->zip, zip_find(&b->zip, b->opf), &len) : NULL;
    else if (b->kind == BK_TXT) {
        FILE *f = fopen(path, "rb");
        struct stat st;
        if (f && fstat(fileno(f), &st) == 0 && st.st_size > 0 && st.st_size < (off_t)ZIP_MOST && (s = malloc(st.st_size + 1))) {
            len = fread(s, 1, st.st_size, f);
            if (len && s[len - 1] != '\n')
                s[len++] = '\n';
        }
        if (f)
            fclose(f);
    }
    if (s)
        sh_md5(s, len, hex);
    free(s);
    return s != NULL;
}

// false: it had not opened this one
static bool sh_old_place(Book *b, const char *path, const char *folder, int *part, int *at)
{
    char hex[33], file[SH_PATH], line[80];
    unsigned long long place = 0;
    bool found = false;
    if (access(folder, F_OK) != 0 || !sh_old_name(b, path, hex))
        return false;
    snprintf(file, sizeof(file), "%s/%s.address", folder, hex);
    FILE *f = fopen(file, "r");
    while (f && !found && fgets(line, sizeof(line), f))
        found = sscanf(line, "address=%16llx", &place) == 1;
    if (f)
        fclose(f);
    if (!found)
        return false;
    uint32_t count = place & 0xFFFFFFFF;
    int p = place >> 32 & 0xFFFF;
    if (b->kind != BK_EPUB) // its letters are counted from the start of the text
        for (p = 0; p < b->parts_n - 1; p++) {
            uint32_t here = 0;
            for (long i = 0; i < b->parts[p].len; i++) {
                const char ch = b->plain[b->parts[p].from + i];
                here += !isspace((unsigned char)ch) && (ch & 0xC0) != 0x80;
            }
            if (count < here)
                break;
            count -= here;
        }
    BkText t;
    if (p >= b->parts_n || !book_read(b, p, &t))
        return false;
    *part = p;
    *at = book_place_of_old(&t, count);
    bk_text_free(&t);
    return true;
}

#endif // EBOOK_SHELF_H__
