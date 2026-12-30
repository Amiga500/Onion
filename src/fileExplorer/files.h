// File Explorer's work on the card: list, copy, move, delete and put back.
// No screen here: test/test_file_explorer.c runs it on a folder of the PC.
//
// The card is FAT and the power can go at any moment. A copy is made in one
// hidden place first, written out, and only then given its name: what has the
// right name is whole. What was left half done there goes at the next start.
#ifndef FILE_EXPLORER_FILES_H__
#define FILE_EXPLORER_FILES_H__

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <time.h>
#include <unistd.h>

#define FE_PATH 4096

// A file of 2 GB or more is not there for the calls with a small off_t, and
// one with its name would be put in its place: -D_FILE_OFFSET_BITS=64
_Static_assert(sizeof(off_t) == 8, "files of 2 GB and more");
#define FE_DEPTH 40
#define FE_KEEP_DAYS 30

static const char *fe_root = "/mnt/SDCARD";
#define FE_TRASH ".recently-deleted" // N/<the item> and N.txt: where it was, and when
#define FE_PART FE_TRASH "/part"     // a copy not finished

// ---- Work in progress, read by the screen meanwhile ----

typedef struct {
    pthread_mutex_t lock;
    bool stop;
    int64_t bytes, bytes_total;
    int files, files_total;
    char name[128];
    char error[256];
    int group; // the numbered folder of what is deleted together (fe_trash)
    char group_of[FE_PATH];
} FeWork;

static inline void fe_work_init(FeWork *w)
{
    memset(w, 0, sizeof(*w));
    pthread_mutex_init(&w->lock, NULL);
}

static inline bool fe_stopped(FeWork *w)
{
    pthread_mutex_lock(&w->lock);
    bool s = w->stop;
    pthread_mutex_unlock(&w->lock);
    return s;
}

static inline const char *fe_base(const char *path)
{
    const char *s = strrchr(path, '/');
    return s ? s + 1 : path;
}

// The first thing that went wrong is the one told. Always false.
static inline bool fe_fail(FeWork *w, const char *what, const char *path, const char *why)
{
    pthread_mutex_lock(&w->lock);
    if (!w->error[0])
        snprintf(w->error, sizeof(w->error), "%s %.120s: %s", what, fe_base(path), why);
    pthread_mutex_unlock(&w->lock);
    return false;
}

static inline void fe_step(FeWork *w, const char *path, int files, int64_t bytes)
{
    pthread_mutex_lock(&w->lock);
    if (path)
        snprintf(w->name, sizeof(w->name), "%s", fe_base(path));
    w->files += files;
    w->bytes += bytes;
    pthread_mutex_unlock(&w->lock);
}

// ---- Paths ----

static inline bool fe_join(char *out, const char *dir, const char *name)
{
    int n = snprintf(out, FE_PATH, "%s/%s", dir, name);
    if (n > 0 && n < FE_PATH)
        return true;
    out[0] = 0;
    errno = ENAMETOOLONG;
    return false;
}

// Also one that cannot be read: only what is surely not there is not
static inline bool fe_exists(const char *path)
{
    struct stat st;
    return lstat(path, &st) == 0 || (errno != ENOENT && errno != ENOTDIR);
}

// A letter that this system cannot say (an emoji) is read as "?", which no
// name on the card has: with it another file could be taken for this one.
static inline bool fe_unsaid(const char *path)
{
    return strchr(fe_base(path), '?') != NULL;
}

#define FE_UNSAID "its name has letters the console cannot use"

static inline void fe_parent(const char *path, char *out) // out can be path
{
    if (out != path)
        snprintf(out, FE_PATH, "%s", path);
    char *s = strrchr(out, '/');
    if (s)
        *s = 0;
}

// path is dir, or somewhere in it
static inline bool fe_inside(const char *dir, const char *path)
{
    size_t n = strlen(dir);
    return strncmp(dir, path, n) == 0 && (path[n] == 0 || path[n] == '/');
}

// What has this name in dir, whatever its capitals, in out as it is written
// there. The card holds "Dir" and "dir" as one name when a file is made and
// as two when it is looked for: only its list tells. but: not this one, or
// NULL.
static inline bool fe_taken(const char *dir, const char *name, const char *but, char *out)
{
    char in[FE_PATH];
    bool found = false;
    struct dirent *e;
    DIR *d = opendir(dir);
    while (d && (e = readdir(d)))
        if (strcasecmp(e->d_name, name) == 0 && fe_join(in, dir, e->d_name) && !(but && strcmp(in, but) == 0)) {
            strcpy(out, in);
            found = true;
            if (strcmp(e->d_name, name) == 0)
                break;
        }
    if (d)
        closedir(d);
    if (found)
        return true;
    return fe_join(out, dir, name) && !(but && strcasecmp(out, but) == 0) && fe_exists(out);
}

// From the card's root, without the first slash: "" for the root itself
static inline const char *fe_relative(const char *path)
{
    size_t n = strlen(fe_root);
    if (!fe_inside(fe_root, path))
        return path;
    return path[n] ? path + n + 1 : "";
}

// Folders the console does not start or work without: never deleted, moved
// or renamed. What is in them can be.
static inline bool fe_needed(const char *path)
{
    static const char *const names[] = {
        "", ".tmp_update", "miyoo", "miyoo354", "miyoo285", "RetroArch", "App", "Emu", "RApp",
        "Roms", "BIOS", "Saves", "Themes", "Icons", FE_TRASH, NULL};
    const char *rel = fe_relative(path);
    for (int i = 0; names[i]; i++)
        if (strcasecmp(rel, names[i]) == 0)
            return true;
    return false;
}

// The system's own files: a second question before changing something there
static inline bool fe_system(const char *path)
{
    static const char *const names[] = {".tmp_update", "miyoo", "miyoo354", "miyoo285", "RetroArch", NULL};
    const char *rel = fe_relative(path);
    for (int i = 0; names[i]; i++) {
        size_t n = strlen(names[i]);
        if (strncasecmp(rel, names[i], n) == 0 && (rel[n] == 0 || rel[n] == '/'))
            return true;
    }
    return false;
}

// Why a name cannot be used on the card, or NULL
static inline const char *fe_bad_name(const char *name)
{
    size_t n = strlen(name);
    if (n == 0)
        return "The name is empty";
    if (n > 240)
        return "The name is too long";
    for (const char *s = name; *s; s++)
        if ((unsigned char)*s < 32 || strchr("\\/:*?\"<>|", *s))
            return "These cannot be used: \\ / : * ? \" < > |";
    if (name[n - 1] == '.' || name[n - 1] == ' ')
        return "A dot or a space cannot be the last one";
    if (name[0] == ' ')
        return "A space cannot be the first one";
    return NULL;
}

// "Notes.txt" when it is free in dir, or "Notes (2).txt", "Notes (3).txt"...
static inline bool fe_free_name(const char *dir, const char *name, char *out)
{
    char is[FE_PATH];
    if (!fe_join(out, dir, name))
        return false;
    if (!fe_taken(dir, name, NULL, is))
        return true;
    const char *dot = strrchr(name, '.');
    int stem = dot && dot != name ? (int)(dot - name) : (int)strlen(name);
    // A name at the limit gets shorter, at the start of a character
    while (stem > 0 && (stem > 230 || (name[stem] & 0xC0) == 0x80))
        stem--;
    for (int i = 2; i < 1000; i++) {
        int n = snprintf(out, FE_PATH, "%s/%.*s (%d)%s", dir, stem, name, i, dot && dot != name ? dot : "");
        if (n <= 0 || n >= FE_PATH)
            return false;
        if (!fe_taken(dir, fe_base(out), NULL, is))
            return true;
    }
    return false;
}

// ---- List ----

typedef struct {
    char *name;
    bool dir, mark;
    int count;    // things in a folder, -1: not counted yet
    int unseen;   // when that is 0: the hidden ones
    int64_t size; // -1: not read yet
    time_t time;
} FeItem;

typedef struct {
    FeItem *item;
    int n, room;
} FeList;

typedef enum { FE_BY_NAME, FE_BY_DATE, FE_BY_SIZE } FeSort;

static inline void fe_list_free(FeList *l)
{
    for (int i = 0; i < l->n; i++)
        free(l->item[i].name);
    free(l->item);
    *l = (FeList){0};
}

static inline FeItem *fe_list_add(FeList *l, const char *name)
{
    if (l->n == l->room) {
        int room = l->room ? l->room * 2 : 64;
        FeItem *more = realloc(l->item, room * sizeof(FeItem));
        if (!more)
            return NULL;
        l->item = more;
        l->room = room;
    }
    char *copy = strdup(name);
    if (!copy)
        return NULL;
    l->item[l->n] = (FeItem){.name = copy, .count = -1, .size = -1};
    return &l->item[l->n++];
}

// Names as people read them: no capitals, 2 before 10
static inline int fe_compare_names(const char *a, const char *b)
{
    const char *a0 = a, *b0 = b;
    while (*a && *b) {
        if (*a >= '0' && *a <= '9' && *b >= '0' && *b <= '9') {
            while (*a == '0')
                a++;
            while (*b == '0')
                b++;
            int na = strspn(a, "0123456789"), nb = strspn(b, "0123456789");
            if (na != nb)
                return na - nb;
            int d = strncmp(a, b, na);
            if (d)
                return d;
            a += na;
            b += nb;
            continue;
        }
        int ca = (unsigned char)*a, cb = (unsigned char)*b;
        ca += ca >= 'A' && ca <= 'Z' ? 32 : 0;
        cb += cb >= 'A' && cb <= 'Z' ? 32 : 0;
        if (ca != cb)
            return ca - cb;
        a++;
        b++;
    }
    if (*a || *b)
        return *a ? 1 : -1;
    return strcmp(a0, b0);
}

static inline int fe_sort_name(const void *x, const void *y)
{
    const FeItem *a = x, *b = y;
    return a->dir != b->dir ? b->dir - a->dir : fe_compare_names(a->name, b->name);
}

static inline int fe_sort_date(const void *x, const void *y)
{
    const FeItem *a = x, *b = y;
    if (a->dir != b->dir || a->time == b->time)
        return fe_sort_name(x, y);
    return a->time < b->time ? 1 : -1;
}

static inline int fe_sort_size(const void *x, const void *y)
{
    const FeItem *a = x, *b = y;
    if (a->dir != b->dir || a->size == b->size)
        return fe_sort_name(x, y);
    return a->size < b->size ? 1 : -1;
}

static inline void fe_list_sort(FeList *l, FeSort by)
{
    if (l->n)
        qsort(l->item, l->n, sizeof(FeItem), by == FE_BY_DATE ? fe_sort_date : by == FE_BY_SIZE ? fe_sort_size
                                                                                                 : fe_sort_name);
}

static inline bool fe_dots(const char *name)
{
    return strcmp(name, ".") == 0 || strcmp(name, "..") == 0;
}

// Size and date. Not for every file when a folder is opened: FAT looks each
// name up from the start of the folder, and there can be thousands.
static inline void fe_item_read(const char *dir, FeItem *it)
{
    char path[FE_PATH];
    struct stat st;
    it->size = 0;
    if (!fe_join(path, dir, it->name) || lstat(path, &st))
        return;
    it->dir = S_ISDIR(st.st_mode);
    it->size = it->dir ? 0 : st.st_size;
    it->time = st.st_mtime;
}

static inline bool fe_list_read(FeList *l, const char *dir, bool hidden, FeSort by)
{
    fe_list_free(l);
    DIR *d = opendir(dir);
    if (!d)
        return false;
    struct dirent *e;
    bool top = strcmp(dir, fe_root) == 0;
    while ((e = readdir(d))) {
        if (fe_dots(e->d_name) || (!hidden && e->d_name[0] == '.') || (top && strcmp(e->d_name, FE_TRASH) == 0))
            continue;
        FeItem *it = fe_list_add(l, e->d_name);
        if (!it)
            break;
        it->dir = e->d_type == DT_DIR;
        if (by != FE_BY_NAME || e->d_type == DT_UNKNOWN)
            fe_item_read(dir, it);
    }
    closedir(d);
    fe_list_sort(l, by);
    return true;
}

// Read again after a change: the marks of before, on the same names
static inline void fe_marks_from(FeList *l, const FeList *was)
{
    for (int i = 0; i < was->n; i++)
        for (int k = 0; was->item[i].mark && k < l->n; k++)
            if (strcmp(l->item[k].name, was->item[i].name) == 0)
                l->item[k].mark = true;
}

static inline int fe_count(const char *dir, bool hidden)
{
    DIR *d = opendir(dir);
    if (!d)
        return 0;
    int n = 0;
    struct dirent *e;
    while ((e = readdir(d)))
        n += !fe_dots(e->d_name) && (hidden || e->d_name[0] != '.');
    closedir(d);
    return n;
}

// ---- Space ----

static inline int64_t fe_space(int64_t *cluster)
{
    struct statvfs v;
    if (statvfs(fe_root, &v))
        return -1;
    if (cluster)
        *cluster = v.f_frsize;
    return (int64_t)v.f_bavail * v.f_frsize;
}

// Files and bytes of path, added up. taken: as they take room on the card,
// in whole clusters.
static inline bool fe_measure(FeWork *w, const char *path, int64_t cluster, int *files, int64_t *bytes, int64_t *taken, int depth)
{
    struct stat st;
    if (fe_stopped(w))
        return false;
    if (fe_unsaid(path))
        return fe_fail(w, "Could not read", path, FE_UNSAID);
    if (lstat(path, &st))
        return fe_fail(w, "Could not read", path, strerror(errno));
    if (!S_ISDIR(st.st_mode)) {
        ++*files;
        *bytes += st.st_size;
        *taken += cluster > 0 ? (st.st_size + cluster - 1) / cluster * cluster : st.st_size;
        return true;
    }
    if (depth > FE_DEPTH)
        return fe_fail(w, "Could not read", path, "too many folders in folders");
    *taken += cluster;
    DIR *d = opendir(path);
    char *in = malloc(FE_PATH);
    if (!d || !in) {
        int e = errno;
        if (d)
            closedir(d);
        free(in);
        return fe_fail(w, "Could not read", path, strerror(e));
    }
    struct dirent *e;
    bool ok = true;
    while (ok && (e = readdir(d)))
        if (!fe_dots(e->d_name))
            ok = fe_join(in, path, e->d_name) ? fe_measure(w, in, cluster, files, bytes, taken, depth + 1)
                                              : fe_fail(w, "Could not read", e->d_name, strerror(errno));
    closedir(d);
    free(in);
    return ok;
}

// ---- Delete for good, copy ----

// A link is removed, never followed
static inline bool fe_remove(FeWork *w, const char *path, int depth)
{
    struct stat st;
    if (fe_unsaid(path))
        return fe_fail(w, "Could not delete", path, FE_UNSAID);
    if (lstat(path, &st))
        return errno == ENOENT ? true : fe_fail(w, "Could not delete", path, strerror(errno));
    if (S_ISDIR(st.st_mode)) {
        if (depth > FE_DEPTH)
            return fe_fail(w, "Could not delete", path, "too many folders in folders");
        DIR *d = opendir(path);
        char *in = malloc(FE_PATH);
        bool ok = d && in;
        struct dirent *e;
        while (ok && (e = readdir(d)))
            if (!fe_dots(e->d_name))
                ok = !fe_stopped(w) && fe_join(in, path, e->d_name) && fe_remove(w, in, depth + 1);
        if (d)
            closedir(d);
        free(in);
        if (fe_stopped(w))
            return false;
        if (!ok)
            return fe_fail(w, "Could not delete", path, strerror(errno));
        if (rmdir(path))
            return fe_fail(w, "Could not delete", path, strerror(errno));
        return true;
    }
    if (unlink(path))
        return fe_fail(w, "Could not delete", path, strerror(errno));
    fe_step(w, path, 1, st.st_size);
    return true;
}

static inline bool fe_copy_file(FeWork *w, const char *from, const char *to, const struct stat *st)
{
    static const size_t piece = 256 * 1024;
    int in = open(from, O_RDONLY | O_CLOEXEC);
    if (in < 0)
        return fe_fail(w, "Could not read", from, strerror(errno));
    int out = open(to, O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0644);
    char *buf = out < 0 ? NULL : malloc(piece);
    if (!buf) {
        int e = errno;
        close(in);
        if (out >= 0)
            close(out);
        return fe_fail(w, "Could not write", from, strerror(e));
    }
    fe_step(w, from, 0, 0);
    bool ok = true;
    int64_t copied = 0;
    while (ok) {
        if (fe_stopped(w)) {
            ok = false;
            break;
        }
        ssize_t n = read(in, buf, piece);
        if (n == 0)
            break;
        if (n < 0) {
            if (errno == EINTR)
                continue;
            ok = fe_fail(w, "Could not read", from, strerror(errno));
            break;
        }
        for (ssize_t at = 0; ok && at < n;) {
            ssize_t m = write(out, buf + at, n - at);
            if (m > 0)
                at += m;
            else if (m == 0 || errno != EINTR)
                ok = fe_fail(w, "Could not write", from, m == 0 ? "the card is full" : strerror(errno));
        }
        copied += n;
        fe_step(w, NULL, 0, n);
    }
    free(buf);
    close(in);
    struct timespec t[2] = {st->st_mtim, st->st_mtim};
    futimens(out, t);
    if (close(out) && ok)
        ok = fe_fail(w, "Could not write", from, strerror(errno));
    if (ok && copied != st->st_size)
        ok = fe_fail(w, "Could not copy", from, "it changed meanwhile");
    if (ok)
        fe_step(w, NULL, 1, 0);
    return ok;
}

static inline bool fe_copy_tree(FeWork *w, const char *from, const char *to, int depth)
{
    struct stat st;
    if (fe_stopped(w))
        return false;
    if (fe_unsaid(from))
        return fe_fail(w, "Could not copy", from, FE_UNSAID);
    if (lstat(from, &st))
        return fe_fail(w, "Could not read", from, strerror(errno));
    if (S_ISREG(st.st_mode))
        return fe_copy_file(w, from, to, &st);
    if (!S_ISDIR(st.st_mode))
        return fe_fail(w, "Could not copy", from, "not a file or a folder");
    if (depth > FE_DEPTH)
        return fe_fail(w, "Could not copy", from, "too many folders in folders");
    if (mkdir(to, 0755))
        return fe_fail(w, "Could not make", to, strerror(errno));
    DIR *d = opendir(from);
    char *a = malloc(FE_PATH), *b = malloc(FE_PATH);
    bool ok = d && a && b;
    if (!ok)
        fe_fail(w, "Could not read", from, strerror(errno));
    struct dirent *e;
    while (ok && (e = readdir(d)))
        if (!fe_dots(e->d_name))
            ok = fe_join(a, from, e->d_name) && fe_join(b, to, e->d_name) ? fe_copy_tree(w, a, b, depth + 1)
                                                                          : fe_fail(w, "Could not copy", e->d_name, strerror(errno));
    if (d)
        closedir(d);
    free(a);
    free(b);
    return ok;
}

// What was written is on the card, not only in memory
static inline bool fe_flush(void)
{
    int fd = open(fe_root, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    if (fd < 0)
        return false;
    bool ok = syncfs(fd) == 0;
    close(fd);
    return ok;
}

// ---- Recently deleted ----

typedef struct {
    int id, days; // days: since it was deleted
    char name[800], from[FE_PATH]; // from: its folder, from the root
    bool dir, mark;
} FeGone;

static inline bool fe_trash_dir(char *out, const char *in)
{
    char dir[FE_PATH];
    if (!fe_join(dir, fe_root, FE_TRASH) || (mkdir(dir, 0755) && errno != EEXIST))
        return false;
    return in ? fe_join(out, dir, in) : (strcpy(out, dir), true);
}

static inline void fe_day_read(int *day, int *seen)
{
    char path[FE_PATH];
    *day = 0;
    *seen = 0;
    if (!fe_join(path, fe_root, FE_TRASH "/days"))
        return;
    FILE *f = fopen(path, "r");
    if (!f)
        return;
    if (fscanf(f, "%d %d", day, seen) != 2 || *day < 0 || *seen < 0)
        *day = *seen = 0;
    fclose(f);
}

static inline bool fe_write_text(const char *path, const char *text)
{
    char tmp[FE_PATH];
    if (snprintf(tmp, sizeof(tmp), "%s.new", path) >= (int)sizeof(tmp))
        return false;
    FILE *f = fopen(tmp, "w");
    if (!f)
        return false;
    bool ok = fputs(text, f) >= 0 && fflush(f) == 0 && fsync(fileno(f)) == 0;
    ok = fclose(f) == 0 && ok;
    if (ok && rename(tmp, path) == 0)
        return true;
    unlink(tmp);
    return false;
}

// The folder left and the name the cursor was on, a line each, for the next
// time. As they are from the root: the card can be at another place on a PC.
static inline void fe_place_write(const char *file, const char *dir, const char *name)
{
    char now[2 * FE_PATH + 2], was[2 * FE_PATH + 2];
    if (!fe_inside(fe_root, dir) || strchr(dir, '\n') || strchr(name, '\n'))
        return;
    snprintf(now, sizeof(now), "%s\n%s\n", fe_relative(dir), name);
    FILE *f = fopen(file, "r");
    if (f) { // the same as before: nothing to write
        const size_t n = fread(was, 1, sizeof(was) - 1, f);
        fclose(f);
        was[n] = 0;
        if (strcmp(was, now) == 0)
            return;
    }
    fe_write_text(file, now);
}

// dir and name are FE_PATH long. false: there is none to go to
static inline bool fe_place_read(const char *file, char *dir, char *name)
{
    char rel[FE_PATH] = "";
    FILE *f = fopen(file, "r");
    name[0] = 0;
    if (!f)
        return false;
    const bool whole = fgets(rel, sizeof(rel), f) && strchr(rel, '\n') && fgets(name, FE_PATH, f) && strchr(name, '\n');
    fclose(f);
    rel[strcspn(rel, "\n")] = name[strcspn(name, "\n")] = 0;
    // Only what is on the card, whatever was written in the file
    char around[FE_PATH + 2];
    snprintf(around, sizeof(around), "/%s/", rel);
    if (!whole || strstr(around, "/../") || strchr(name, '/'))
        return false;
    return rel[0] ? fe_join(dir, fe_root, rel) : snprintf(dir, FE_PATH, "%s", fe_root) > 0;
}

// Days gone by, counted here: the console's clock can be wrong or jump. It
// counts forward only, and at most a week each time the app is opened, so
// that one wrong date does not throw everything away.
static inline int fe_new_day(time_t now)
{
    char path[FE_PATH], s[48];
    int day, seen, today = now / 86400;
    if (!fe_join(path, fe_root, FE_TRASH) || !fe_exists(path))
        return 0;
    fe_day_read(&day, &seen);
    if (today <= seen)
        return day;
    if (seen > 0)
        day += today - seen > 7 ? 7 : today - seen;
    snprintf(s, sizeof(s), "%d %d\n", day, today);
    if (fe_join(path, fe_root, FE_TRASH "/days"))
        fe_write_text(path, s);
    return day;
}

// The ones deleted together from a folder share a numbered folder and its
// note: one each would take 64 KB of the card for the smallest file
// (Guigacmt).
static inline bool fe_trash(FeWork *w, const char *path)
{
    char dir[FE_PATH], in[FE_PATH], to[FE_PATH], s[FE_PATH + 32], num[32];
    int day, seen, id = 1;
    if (fe_needed(path))
        return fe_fail(w, "Could not delete", path, "RedOnion needs it");
    if (fe_unsaid(path))
        return fe_fail(w, "Could not delete", path, FE_UNSAID);
    if (!fe_trash_dir(dir, NULL))
        return fe_fail(w, "Could not delete", path, strerror(errno));
    fe_parent(path, s);
    if (w->group && strcmp(s, w->group_of) == 0) {
        snprintf(num, sizeof(num), "%d", w->group);
        if (fe_join(in, dir, num) && fe_exists(in) && fe_join(to, in, fe_base(path)) && !fe_exists(to))
            return rename(path, to) == 0 || fe_fail(w, "Could not delete", path, errno == ENOSPC ? "the card is full, choose Delete for good" : strerror(errno));
    }
    fe_parent(path, w->group_of);
    w->group = 0;
    fe_day_read(&day, &seen);
    DIR *d = opendir(dir);
    struct dirent *e;
    while (d && (e = readdir(d)))
        if (atoi(e->d_name) >= id)
            id = atoi(e->d_name) + 1;
    if (d)
        closedir(d);
    snprintf(num, sizeof(num), "%d.txt", id);
    // Where it was, first: without it, it could not go back
    snprintf(s, sizeof(s), "%d\n%s\n", day, fe_relative(path));
    if (!fe_join(to, dir, num) || !fe_write_text(to, s))
        return fe_fail(w, "Could not delete", path, errno == ENOSPC ? "the card is full, choose Delete for good" : strerror(errno));
    snprintf(num, sizeof(num), "%d", id);
    bool ok = fe_join(in, dir, num) && mkdir(in, 0755) == 0 && fe_join(to, in, fe_base(path)) && rename(path, to) == 0;
    if (ok) {
        w->group = id;
        return true;
    }
    int err = errno;
    rmdir(in);
    snprintf(num, sizeof(num), "%d.txt", id);
    if (fe_join(to, dir, num))
        unlink(to);
    return fe_fail(w, "Could not delete", path, err == ENOSPC ? "the card is full, choose Delete for good" : strerror(err));
}

// Where the item is now: false when it is not there
static inline bool fe_gone_path(const FeGone *g, char *out)
{
    char in[FE_PATH], num[64];
    snprintf(num, sizeof(num), FE_TRASH "/%d", g->id);
    return fe_join(in, fe_root, num) && fe_join(out, in, g->name) && fe_exists(out);
}

static inline int fe_sort_gone(const void *a, const void *b)
{
    const FeGone *x = a, *y = b;
    return y->id != x->id ? y->id - x->id : fe_compare_names(x->name, y->name);
}

// The last deleted first. The caller frees the list.
static inline int fe_trash_list(FeGone **list)
{
    char dir[FE_PATH], in[FE_PATH], path[FE_PATH], num[32];
    int n = 0, room = 0, day, seen;
    *list = NULL;
    fe_day_read(&day, &seen);
    if (!fe_join(dir, fe_root, FE_TRASH))
        return 0;
    DIR *d = opendir(dir), *sub;
    struct dirent *e;
    while (d && (e = readdir(d))) {
        int id = atoi(e->d_name);
        snprintf(num, sizeof(num), "%d", id);
        if (id <= 0 || strcmp(num, e->d_name) != 0 || !fe_join(in, dir, num) || !(sub = opendir(in)))
            continue;
        snprintf(num, sizeof(num), "%d.txt", id);
        int then = day;
        FILE *f = fe_join(path, dir, num) ? fopen(path, "r") : NULL;
        char from[FE_PATH] = "";
        if (f) {
            if (fscanf(f, "%d", &then) != 1)
                then = day;
            if (fgetc(f) == EOF || !fgets(from, sizeof(from), f))
                from[0] = 0;
            fclose(f);
        }
        char *cut = strrchr(from, '/');
        *(cut ? cut : from) = 0;
        // What is put back never leaves the card
        bool out = false;
        for (const char *s = from; !out && (s = strstr(s, "..")); s += 2)
            out = (s == from || s[-1] == '/') && (s[2] == 0 || s[2] == '/');
        while ((e = readdir(sub))) {
            if (fe_dots(e->d_name) || !fe_join(path, in, e->d_name))
                continue;
            if (n == room) {
                FeGone *more = realloc(*list, (room + 64) * sizeof(FeGone));
                if (!more)
                    break;
                *list = more;
                room += 64;
            }
            FeGone *g = &(*list)[n++];
            struct stat st;
            g->id = id;
            g->mark = false;
            g->dir = lstat(path, &st) == 0 && S_ISDIR(st.st_mode);
            snprintf(g->name, sizeof(g->name), "%s", e->d_name);
            snprintf(g->from, sizeof(g->from), "%s", out ? "" : from);
            g->days = day > then ? day - then : 0;
        }
        closedir(sub);
    }
    if (d)
        closedir(d);
    if (n)
        qsort(*list, n, sizeof(FeGone), fe_sort_gone);
    return n;
}

// The numbered folder and its note, once nothing is left in it
static inline void fe_gone_forget(int id)
{
    char path[FE_PATH], num[64];
    snprintf(num, sizeof(num), FE_TRASH "/%d", id);
    if (fe_join(path, fe_root, num) && rmdir(path) && errno != ENOENT)
        return;
    snprintf(num, sizeof(num), FE_TRASH "/%d.txt", id);
    if (fe_join(path, fe_root, num))
        unlink(path);
}

static inline bool fe_make_dirs(const char *rel)
{
    char path[FE_PATH];
    if (!fe_join(path, fe_root, rel))
        return false;
    for (char *s = path + strlen(fe_root) + 1;; s++)
        if (*s == '/' || *s == 0) {
            char c = *s;
            *s = 0;
            if (mkdir(path, 0755) && errno != EEXIST)
                return false;
            *s = c;
            if (!c)
                return true;
        }
}

// Back where it was, also when its folder is gone. Something else with its
// name there: both are kept. to: where it is now.
static inline bool fe_restore(FeWork *w, const FeGone *g, char *to)
{
    char path[FE_PATH], dir[FE_PATH];
    if (!fe_gone_path(g, path))
        return fe_fail(w, "Could not put back", g->name, "it is not there");
    if (g->from[0] ? !fe_make_dirs(g->from) || !fe_join(dir, fe_root, g->from) : !strcpy(dir, fe_root))
        return fe_fail(w, "Could not put back", g->name, strerror(errno));
    if (!fe_free_name(dir, fe_base(path), to) || rename(path, to))
        return fe_fail(w, "Could not put back", g->name, strerror(errno));
    fe_gone_forget(g->id);
    return true;
}

static inline bool fe_empty(FeWork *w, const FeGone *g)
{
    char path[FE_PATH];
    if (fe_gone_path(g, path) && !fe_remove(w, path, 0))
        return false;
    fe_gone_forget(g->id);
    return true;
}

// At the start: the copy the power cut left half done. Once a day, as it
// takes a while with many of them: notes of deletions that did not happen,
// and what was deleted 30 days ago or more.
static inline void fe_tidy(FeWork *w, time_t now)
{
    char dir[FE_PATH], path[FE_PATH];
    int day, before, seen;
    fe_day_read(&day, &before);
    fe_new_day(now);
    fe_day_read(&day, &seen);
    if (fe_join(path, fe_root, FE_PART))
        fe_remove(w, path, 0);
    if (seen == before)
        return;
    FeGone *list;
    int n = fe_trash_list(&list);
    for (int i = 0; i < n && !fe_stopped(w); i++)
        if (list[i].days >= FE_KEEP_DAYS)
            fe_empty(w, &list[i]);
    free(list);
    DIR *d = fe_join(dir, fe_root, FE_TRASH) ? opendir(dir) : NULL;
    struct dirent *e;
    while (d && (e = readdir(d))) {
        int id = atoi(e->d_name);
        if (id > 0)
            fe_gone_forget(id); // not the ones with something in them
    }
    if (d)
        closedir(d);
}

// ---- Copy and move into a folder ----

typedef enum { FE_KEEP_BOTH, FE_REPLACE, FE_MERGE } FeClash;

// Why it cannot go there, or NULL
static inline const char *fe_cannot_go(const char *path, const char *dir)
{
    char to[FE_PATH];
    if (fe_inside(path, dir))
        return "A folder cannot go into itself";
    if (!fe_join(to, dir, fe_base(path)))
        return "The path is too long";
    if (fe_taken(dir, fe_base(path), path, to) && fe_inside(to, path))
        return "It is in the folder it would replace";
    return NULL;
}

// Something else there has its name
static inline bool fe_clash(const char *path, const char *dir)
{
    char to[FE_PATH];
    return fe_taken(dir, fe_base(path), path, to);
}

static inline bool fe_is_dir(const char *path)
{
    struct stat st;
    return lstat(path, &st) == 0 && S_ISDIR(st.st_mode);
}

// What can be done with the one there that has its name: a folder with a
// folder can be merged, one RedOnion needs cannot be replaced
static inline void fe_clash_can(const char *path, const char *dir, bool *merge, bool *replace)
{
    char to[FE_PATH];
    if (!fe_taken(dir, fe_base(path), path, to))
        return;
    if (fe_is_dir(path) && fe_is_dir(to))
        *merge = true;
    if (fe_needed(to))
        *replace = false;
}

// What is in from goes into the folder to, on the same card: folders with
// the same name are merged too, a file that was there goes to Recently
// deleted. Renames only: a power cut leaves each file whole, here or there.
static inline bool fe_merge(FeWork *w, const char *from, const char *to, int depth)
{
    FeList l = {0};
    char *a = malloc(3 * FE_PATH), *b = a + FE_PATH, *there = b + FE_PATH;
    bool ok = a && depth <= FE_DEPTH;
    DIR *d = ok ? opendir(from) : NULL;
    struct dirent *e;
    ok = d != NULL;
    while (ok && (e = readdir(d))) // the names first: the folder changes below
        ok = fe_dots(e->d_name) || fe_list_add(&l, e->d_name);
    if (d)
        closedir(d);
    if (!ok)
        fe_fail(w, "Could not merge", from, depth > FE_DEPTH ? "too many folders in it" : strerror(errno));
    // The files, then the folders: the old files of each deleted together
    for (int k = 0; ok && k < 2 * l.n; k++) {
        const int i = k % l.n;
        if (k < l.n)
            l.item[i].dir = fe_join(a, from, l.item[i].name) && fe_is_dir(a);
        if (l.item[i].dir != (k >= l.n))
            continue;
        if (fe_stopped(w) || !fe_join(a, from, l.item[i].name) || !fe_join(b, to, l.item[i].name)) {
            ok = false;
            break;
        }
        fe_step(w, a, 1, 0);
        if (fe_taken(to, l.item[i].name, NULL, there)) {
            if (fe_is_dir(a) && fe_is_dir(there)) {
                ok = fe_merge(w, a, there, depth + 1);
                continue;
            }
            if (!(ok = fe_trash(w, there)))
                break;
        }
        ok = rename(a, b) == 0 || fe_fail(w, "Could not merge", a, strerror(errno));
    }
    fe_list_free(&l);
    free(a);
    if (ok)
        rmdir(from);
    return ok;
}

// Where it goes. The one it replaces goes to Recently deleted.
static inline bool fe_make_room(FeWork *w, const char *path, const char *dir, FeClash how, char *to)
{
    if (how != FE_KEEP_BOTH && fe_taken(dir, fe_base(path), path, to) && !fe_trash(w, to))
        return false;
    return fe_free_name(dir, fe_base(path), to) || fe_fail(w, "Could not copy", path, "no free name");
}

static inline bool fe_copy(FeWork *w, const char *path, const char *dir, FeClash how, char *to)
{
    char part[FE_PATH];
    const char *no = fe_cannot_go(path, dir);
    if (no)
        return fe_fail(w, "Could not copy", path, no);
    if (!fe_trash_dir(part, "part") || !fe_remove(w, part, 0))
        return fe_fail(w, "Could not copy", path, strerror(errno));
    if (fe_copy_tree(w, path, part, 0)) {
        if (!fe_flush())
            fe_fail(w, "Could not write", path, strerror(errno));
        else if (how == FE_MERGE && fe_is_dir(part) && fe_taken(dir, fe_base(path), path, to) && fe_is_dir(to)) {
            if (fe_merge(w, part, to, 0))
                return true;
        }
        else if (fe_make_room(w, path, dir, how, to)) {
            if (rename(part, to) == 0)
                return true;
            fe_fail(w, "Could not write", path, strerror(errno));
        }
    }
    // Stopped or failed: not even a piece of it stays
    FeWork clean;
    fe_work_init(&clean);
    fe_remove(&clean, part, 0);
    return false;
}

static inline bool fe_move(FeWork *w, const char *path, const char *dir, FeClash how, char *to)
{
    char old[FE_PATH];
    fe_parent(path, old);
    if (fe_needed(path))
        return fe_fail(w, "Could not move", path, "RedOnion needs it");
    if (fe_unsaid(path))
        return fe_fail(w, "Could not move", path, FE_UNSAID);
    if (strcmp(old, dir) == 0) { // there already
        snprintf(to, FE_PATH, "%s", path);
        return true;
    }
    const char *no = fe_cannot_go(path, dir);
    if (no)
        return fe_fail(w, "Could not move", path, no);
    if (how == FE_MERGE && fe_is_dir(path) && fe_taken(dir, fe_base(path), path, to) && fe_is_dir(to))
        return fe_merge(w, path, to, 0);
    if (!fe_make_room(w, path, dir, how, to))
        return false;
    fe_step(w, path, 1, 0);
    return rename(path, to) == 0 || fe_fail(w, "Could not move", path, strerror(errno));
}

static inline bool fe_rename(FeWork *w, const char *path, const char *name, char *to)
{
    char dir[FE_PATH];
    const char *no = fe_needed(path) ? "RedOnion needs it" : fe_unsaid(path) ? FE_UNSAID : fe_bad_name(name);
    if (no)
        return fe_fail(w, "Could not rename", path, no);
    fe_parent(path, dir);
    if (fe_taken(dir, name, path, to))
        return fe_fail(w, "Could not rename", path, "the name is taken");
    if (!fe_join(to, dir, name))
        return fe_fail(w, "Could not rename", path, strerror(errno));
    if (rename(path, to) == 0)
        return true;
    if (errno == EEXIST) { // only its capitals changed: by way of another name
        char by[FE_PATH];
        if (fe_free_name(dir, "renaming", by) && rename(path, by) == 0) {
            if (rename(by, to) == 0)
                return true;
            const int e = errno;
            rename(by, path);
            errno = e;
        }
    }
    return fe_fail(w, "Could not rename", path, strerror(errno));
}

static inline bool fe_new_folder(FeWork *w, const char *dir, const char *name, char *to)
{
    const char *no = fe_bad_name(name);
    if (no)
        return fe_fail(w, "Could not make", name, no);
    if (fe_taken(dir, name, NULL, to))
        return fe_fail(w, "Could not make", name, "the name is taken");
    return (fe_join(to, dir, name) && mkdir(to, 0755) == 0) ||
           fe_fail(w, "Could not make", name, errno == EEXIST ? "the name is taken" : strerror(errno));
}

// ---- Find ----

// Small letters without accents: "Pok\303\251mon" as "pokemon", also written as
// e and an accent of its own (names from a Mac)
static inline void fe_plain(const char *s, char *out, size_t size)
{
    static const char latin[] = // U+00C0 to U+017F
        "aaaaaa?ceeeeiiiidnooooo?ouuuuy??aaaaaa?ceeeeiiiidnooooo?ouuuuy?yaaaaaaccccccccddddeeeeeeeeeegggggggghhhh"
        "iiiiiiiiii??jjkkkllllllllllnnnnnnnnnoooooo??rrrrrrssssssssttttttuuuuuuuuuuuuwwyyyzzzzzzs";
    size_t n = 0;
    while (*s && n + 4 < size) {
        const unsigned char *p = (const unsigned char *)s;
        if (p[0] < 0xC3 || p[0] > 0xD0 || (p[1] & 0xC0) != 0x80) {
            out[n++] = *p >= 'A' && *p <= 'Z' ? *p + 32 : *p;
            s++;
            continue;
        }
        unsigned u = (p[0] & 0x1F) << 6 | (p[1] & 0x3F);
        s += 2;
        const char *two = u == 0xC6 || u == 0xE6 ? "ae" : u == 0x152 || u == 0x153 ? "oe" : u == 0xDF ? "ss" : u == 0xDE || u == 0xFE ? "th" : u == 0x132 || u == 0x133 ? "ij" : NULL;
        if (u >= 0x300 && u < 0x370) // an accent of its own
            continue;
        if (two) {
            out[n++] = two[0];
            out[n++] = two[1];
        }
        else if (u < 0x180 && latin[u - 0xC0] != '?')
            out[n++] = latin[u - 0xC0];
        else { // Greek and Cyrillic capitals
            u += (u >= 0x391 && u <= 0x3A9) || (u >= 0x410 && u <= 0x42F) ? 32 : u >= 0x400 && u <= 0x40F ? 80 : 0;
            out[n++] = 0xC0 | u >> 6;
            out[n++] = 0x80 | (u & 0x3F);
        }
    }
    out[n] = 0;
}

static inline bool fe_has(const char *name, const char *what)
{
    char a[1024], b[512];
    fe_plain(name, a, sizeof(a));
    fe_plain(what, b, sizeof(b));
    return strstr(a, b) != NULL;
}

// Names with what in them, as paths from the root. Up to max of them.
static inline void fe_find(FeWork *w, const char *dir, const char *what, bool hidden, FeList *found, int max, int depth)
{
    DIR *d = opendir(dir);
    char *path = malloc(FE_PATH);
    struct dirent *e;
    while (d && path && found->n < max && !fe_stopped(w) && (e = readdir(d))) {
        if (fe_dots(e->d_name) || (!hidden && e->d_name[0] == '.') || strcmp(e->d_name, FE_TRASH) == 0 ||
            !fe_join(path, dir, e->d_name))
            continue;
        struct stat st;
        bool is_dir = e->d_type == DT_DIR;
        if (e->d_type == DT_UNKNOWN)
            is_dir = lstat(path, &st) == 0 && S_ISDIR(st.st_mode);
        if (fe_has(e->d_name, what)) {
            FeItem *it = fe_list_add(found, fe_relative(path));
            if (!it)
                break;
            it->dir = is_dir;
            if (lstat(path, &st) == 0)
                it->size = is_dir ? 0 : st.st_size;
        }
        fe_step(w, dir, 1, 0);
        if (is_dir && depth < FE_DEPTH)
            fe_find(w, path, what, hidden, found, max, depth + 1);
    }
    if (d)
        closedir(d);
    free(path);
}

#endif // FILE_EXPLORER_FILES_H__
