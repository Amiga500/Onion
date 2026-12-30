#ifndef FILE_EXPLORER_ARCHIVE_H__
#define FILE_EXPLORER_ARCHIVE_H__

// An archive (zip, 7z, rar...) into a new folder beside it, with 7z. Nothing
// that was on the card is written over. Include after files.h.

#include <limits.h>
#include <signal.h>
#include <sys/select.h>
#include <sys/wait.h>

static const char *ar_program = "/mnt/SDCARD/.tmp_update/bin/7z";

typedef enum {
    AR_DONE,
    AR_PART,     // some of it could not be written, the rest is there
    AR_PASSWORD, // from here on nothing is left
    AR_FULL,
    AR_NAMES, // a zip with names in the letters of old DOS: a FAT card refuses them
    AR_DAMAGED,
    AR_STOPPED
} ArEnd;

typedef struct {
    bool password, full, names;
    int64_t size; // of all that is in it, 0: not told
    int64_t count;
} ArSaid;

// A line of 7z: how far it is, what went wrong, or the sums of the list
static void ar_line(FeWork *w, ArSaid *is, const char *s)
{
    while (*s == ' ')
        s++;
    char *after;
    const long part = strtol(s, &after, 10);
    if (after != s && *after == '%') { // " 45% 12 - GBA/one.gba"
        const char *name = strstr(after, " - ");
        pthread_mutex_lock(&w->lock);
        w->bytes = w->bytes_total * (part > 100 ? 100 : part) / 100;
        if (name)
            snprintf(w->name, sizeof(w->name), "%s", fe_base(name + 3));
        pthread_mutex_unlock(&w->lock);
        return;
    }
    // Only what 7z says itself: a file can be called password.txt
    if (strncmp(s, "ERROR", 5) == 0 && (strstr(s, "Wrong password") || strstr(s, "encrypted")))
        is->password = true;
    if (strstr(s, "No space left"))
        is->full = true;
    // 22 for a file with old letters in its name, 2 for one in such a folder,
    // which could not be made
    if (strncmp(s, "ERROR", 5) == 0 && strstr(s, "open output file") &&
        (strstr(s, "errno=22 ") || strstr(s, "errno=2 ")))
        is->names = true;
    // "2026-12-29 12:00:00  size  packed  3 files, 1 folders"
    char copy[256], *word[16], *save;
    int n = 0, files = -1;
    snprintf(copy, sizeof(copy), "%s", s);
    for (char *t = strtok_r(copy, " ", &save); t && n < 16; t = strtok_r(NULL, " ", &save)) {
        if (files < 0 && (strcmp(t, "files") == 0 || strcmp(t, "files,") == 0))
            files = n;
        word[n++] = t;
    }
    if (files >= 2 && strspn(word[files - 1], "0123456789") == strlen(word[files - 1])) {
        const char *size = files >= 3 && !strpbrk(word[files - 3], ":-") ? word[files - 3] : word[files - 2];
        is->size = strtoll(size, NULL, 10);
        is->count = strtoll(word[files - 1], NULL, 10);
    }
}

// Its exit code, -1 when it was stopped or not started
static int ar_run(FeWork *w, ArSaid *is, char *const args[])
{
    int out[2], st = 0;
    if (pipe(out))
        return -1;
    const pid_t p = fork();
    if (p == 0) {
        const int none = open("/dev/null", O_RDONLY); // no password to type
        dup2(none, 0);
        dup2(out[1], 1);
        dup2(out[1], 2);
        close(out[0]);
        close(out[1]);
        execv(ar_program, args);
        _exit(127);
    }
    close(out[1]);
    char line[512], got[512];
    int n = 0;
    bool stopped = false;
    while (p > 0) {
        struct timeval wait = {0, 200000};
        fd_set in;
        FD_ZERO(&in);
        FD_SET(out[0], &in);
        if (!stopped && fe_stopped(w)) {
            kill(p, SIGTERM);
            stopped = true;
        }
        if (select(out[0] + 1, &in, NULL, NULL, &wait) <= 0)
            continue;
        const ssize_t k = read(out[0], got, sizeof(got));
        if (k <= 0)
            break;
        for (ssize_t i = 0; i < k; i++) // it redraws its line with \r and \b
            if (got[i] == '\n' || got[i] == '\r' || got[i] == '\b') {
                line[n] = 0;
                if (n)
                    ar_line(w, is, line);
                n = 0;
            }
            else if (n < (int)sizeof(line) - 1)
                line[n++] = got[i];
    }
    close(out[0]);
    while (p > 0 && waitpid(p, &st, 0) < 0 && errno == EINTR)
        ;
    return p > 0 && !stopped && WIFEXITED(st) ? WEXITSTATUS(st) : -1;
}

// What is in it, before anything is written. false: it cannot be read
static bool ar_look(FeWork *w, const char *path, ArSaid *is)
{
    memset(is, 0, sizeof(*is));
    char *const args[] = {"7z", "l", "-px", "--", (char *)path, NULL};
    return ar_run(w, is, args) == 0;
}

// "Game.tar.gz": Game
static void ar_name(const char *path, char *out, size_t room)
{
    snprintf(out, room, "%s", fe_base(path));
    char *dot = strrchr(out, '.');
    if (dot && dot != out)
        *dot = 0;
    dot = strrchr(out, '.');
    if (dot && dot != out && strcasecmp(dot, ".tar") == 0)
        *dot = 0;
    for (size_t n = strlen(out); n > 1 && (out[n - 1] == ' ' || out[n - 1] == '.'); n--)
        out[n - 1] = 0;
}

// All of it is in one folder: that one, not a folder in a folder
static void ar_lift(const char *dir, char *made)
{
    char in[FE_PATH], to[FE_PATH], name[NAME_MAX + 1] = "";
    DIR *d = opendir(made);
    struct dirent *e;
    int n = 0;
    while (d && (e = readdir(d)))
        if (!fe_dots(e->d_name) && ++n == 1)
            snprintf(name, sizeof(name), "%s", e->d_name);
    if (d)
        closedir(d);
    struct stat st;
    if (n != 1 || !fe_join(in, made, name) || lstat(in, &st) || !S_ISDIR(st.st_mode))
        return;
    if (!fe_free_name(dir, "extracting", to) || rename(in, to))
        return;
    rmdir(made);
    if (fe_free_name(dir, name, in) && rename(to, in) == 0)
        strcpy(made, in);
    else
        strcpy(made, to);
}

// made: the folder it is in now
static ArEnd ar_extract(FeWork *w, const char *path, char *made)
{
    char dir[FE_PATH], name[NAME_MAX + 1], into[FE_PATH + 2];
    ArSaid is = {.size = 0};
    fe_parent(path, dir);
    ar_name(path, name, sizeof(name));
    if (!fe_free_name(dir, name, made) || mkdir(made, 0755))
        return errno == ENOSPC ? AR_FULL : AR_DAMAGED;
    snprintf(into, sizeof(into), "-o%s", made);
    char *const args[] = {"7z", "x", "-y", "-aou", "-bsp1", "-px", into, "--", (char *)path, NULL};
    const int rc = ar_run(w, &is, args);
    const bool stopped = fe_stopped(w), some = fe_count(made, true) > 0;
    if (rc == 0 || (rc > 0 && some && !stopped && !is.password && !is.full)) {
        ar_lift(dir, made);
        fe_flush();
        return rc == 0 ? AR_DONE : AR_PART;
    }
    FeWork gone; // the one that was stopped would not remove
    fe_work_init(&gone);
    fe_remove(&gone, made, 0);
    fe_flush();
    return stopped ? AR_STOPPED : is.password ? AR_PASSWORD : is.full ? AR_FULL : is.names ? AR_NAMES : AR_DAMAGED;
}

#endif // FILE_EXPLORER_ARCHIVE_H__
