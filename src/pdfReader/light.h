#ifndef PDF_LIGHT_H__
#define PDF_LIGHT_H__

// Light copies of scanned PDFs (src/pdflight): .light/<name> is the copy,
// <name>.size the size of the PDF it was made from, <name>.skip says that it
// is not worth it, <name>.fail that it went wrong once (no memory, card full:
// tried once more). Not by dates: the clock of a Miyoo is often wrong.

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <sys/wait.h>
#include <unistd.h>

#define LG_PATH 600

typedef struct {
    char copy[LG_PATH];
    long size;
    pid_t pid;
    int out; // what it says: "pages 12", "page 3/12"
    char line[60];
    int line_n, done, pages;
} Light;

static bool lg_note_is(const char *copy, const char *kind, long size)
{
    char path[LG_PATH + 8], s[24] = "";
    snprintf(path, sizeof(path), "%s%s", copy, kind);
    FILE *f = fopen(path, "r");
    if (!f)
        return false;
    const bool ok = fgets(s, sizeof(s), f) && atol(s) == size;
    fclose(f);
    return ok;
}

static void lg_note(const char *copy, const char *kind, long size) // 0: taken away
{
    char path[LG_PATH + 8];
    snprintf(path, sizeof(path), "%s%s", copy, kind);
    if (!size) {
        unlink(path);
        return;
    }
    FILE *f = fopen(path, "w");
    if (f) {
        fprintf(f, "%ld\n", size);
        fclose(f);
    }
}

typedef enum { LG_NONE, LG_READY, LG_TO_MAKE } LgState;

static LgState lg_state(Light *l, const char *pdf, const char *off_switch, const char *program)
{
    struct stat st;
    char dir[LG_PATH];
    const char *base = strrchr(pdf, '/');
    memset(l, 0, sizeof(*l));
    if (!base || stat(pdf, &st) != 0 || access(off_switch, F_OK) == 0 || access(program, X_OK) != 0 || strlen(pdf) + 20 > LG_PATH)
        return LG_NONE;
    snprintf(dir, sizeof(dir), "%.*s/.light", (int)(base - pdf), pdf);
    if (snprintf(l->copy, sizeof(l->copy), "%.*s/.light%s", (int)(base - pdf), pdf, base) >= LG_PATH)
        return LG_NONE;
    l->size = st.st_size;
    if (access(l->copy, F_OK) == 0 && lg_note_is(l->copy, ".size", l->size))
        return LG_READY;
    if (lg_note_is(l->copy, ".skip", l->size))
        return LG_NONE;
    struct statvfs v;
    if (statvfs(pdf, &v) == 0 && (int64_t)v.f_bavail * (int64_t)v.f_frsize < (int64_t)l->size + (1 << 20))
        return LG_NONE;
    if (mkdir(dir, 0755) != 0 && errno != EEXIST)
        return LG_NONE;
    return LG_TO_MAKE;
}

static bool lg_start(Light *l, const char *pdf, const char *program)
{
    char tmp[LG_PATH + 8];
    int p[2];
    unlink(l->copy);
    lg_note(l->copy, ".size", 0);
    lg_note(l->copy, ".skip", 0);
    snprintf(tmp, sizeof(tmp), "%s.tmp", l->copy);
    unlink(tmp);
    if (pipe(p) != 0)
        return false;
    l->pid = fork();
    if (l->pid == 0) {
        dup2(p[1], 1);
        close(p[0]);
        close(p[1]);
        // Read at 800 points from then on: its pictures at half their size,
        // not a quarter
        setenv("GREEN_JPX_REDUCE", "1", 1);
        execl(program, program, "--auto", pdf, tmp, (char *)NULL);
        _exit(127);
    }
    close(p[1]);
    l->out = p[0];
    fcntl(l->out, F_SETFL, O_NONBLOCK);
    if (l->pid > 0)
        return true;
    close(l->out);
    return false;
}

// false when it has ended. l->done, l->pages: how far it is
static bool lg_goes_on(Light *l)
{
    char s[256];
    ssize_t n;
    while ((n = read(l->out, s, sizeof(s))) > 0)
        for (ssize_t i = 0; i < n; i++) {
            if (s[i] != '\n') {
                if (l->line_n < (int)sizeof(l->line) - 1)
                    l->line[l->line_n++] = s[i];
                continue;
            }
            l->line[l->line_n] = 0;
            l->line_n = 0;
            if (sscanf(l->line, "pages %d", &l->pages) != 1)
                sscanf(l->line, "page %d/%d", &l->done, &l->pages);
        }
    return n < 0 && errno == EAGAIN;
}

// true: the copy is there. stopped: by who reads, asked again the next time
static bool lg_end(Light *l, bool stopped)
{
    char tmp[LG_PATH + 8];
    int st = 0;
    snprintf(tmp, sizeof(tmp), "%s.tmp", l->copy);
    if (stopped)
        kill(l->pid, SIGKILL);
    while (waitpid(l->pid, &st, 0) < 0 && errno == EINTR)
        ;
    close(l->out);
    if (stopped) {
        unlink(tmp);
        return false;
    }
    const int code = WIFEXITED(st) ? WEXITSTATUS(st) : 1;
    if (code == 0) {
        const int fd = open(tmp, O_RDONLY); // on the card before its note
        if (fd >= 0) {
            fsync(fd);
            close(fd);
        }
        if (rename(tmp, l->copy) == 0) {
            lg_note(l->copy, ".size", l->size);
            lg_note(l->copy, ".fail", 0);
            return true;
        }
    }
    unlink(tmp);
    if (code == 3 || code == 4 || lg_note_is(l->copy, ".fail", l->size)) {
        lg_note(l->copy, ".skip", l->size);
        lg_note(l->copy, ".fail", 0);
    }
    else
        lg_note(l->copy, ".fail", l->size); // no memory, card full: once more
    return false;
}

static bool lg_copy_of(const char *pdf, char *out) // .light/<name> beside it
{
    const char *base = strrchr(pdf, '/');
    return base && snprintf(out, LG_PATH, "%.*s/.light%s", (int)(base - pdf), pdf, base) < LG_PATH - 8;
}

// The PDF was moved or has another name: its copy too, it takes minutes
static void lg_follow(const char *was, const char *is)
{
    static const char *const kinds[] = {"", ".size", ".skip", ".fail"};
    char from[LG_PATH], to[LG_PATH], a[LG_PATH + 8], b[LG_PATH + 8];
    if (!lg_copy_of(was, from) || !lg_copy_of(is, to) || access(to, F_OK) == 0)
        return;
    snprintf(a, sizeof(a), "%s", to);
    *strrchr(a, '/') = 0;
    for (int i = 0; i < 4; i++) {
        snprintf(b, sizeof(b), "%s%s", from, kinds[i]);
        if (access(b, F_OK) != 0)
            continue;
        mkdir(a, 0755);
        char put[LG_PATH + 8];
        snprintf(put, sizeof(put), "%s%s", to, kinds[i]);
        rename(b, put);
    }
}

// The copies in this PDF's folder of others that are there no more: nobody
// sees them, and they were kept for good (Guigacmt)
static void lg_clean(const char *pdf)
{
    static const char *const kinds[] = {".size", ".skip", ".fail", ".tmp"};
    char dir[LG_PATH], path[2 * LG_PATH];
    if (!lg_copy_of(pdf, dir))
        return;
    *strrchr(dir, '/') = 0;
    DIR *d = opendir(dir);
    struct dirent *e;
    while (d && (e = readdir(d))) {
        char name[256];
        snprintf(name, sizeof(name), "%s", e->d_name);
        if (name[0] == '.')
            continue;
        for (int i = 0; i < 4; i++) {
            const size_t n = strlen(name), k = strlen(kinds[i]);
            if (n > k && !strcmp(name + n - k, kinds[i])) {
                name[n - k] = 0;
                break;
            }
        }
        const size_t n = strlen(name);
        if (n < 5 || strcasecmp(name + n - 4, ".pdf")) // not one of these
            continue;
        snprintf(path, sizeof(path), "%.*s%s", (int)(strlen(dir) - 6), dir, name);
        if (access(path, F_OK) == 0 || errno != ENOENT)
            continue;
        snprintf(path, sizeof(path), "%s/%s", dir, e->d_name);
        unlink(path);
    }
    if (d)
        closedir(d);
}

#endif // PDF_LIGHT_H__
