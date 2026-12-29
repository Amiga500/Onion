#ifndef THEME_STORE_FETCH_H__
#define THEME_STORE_FETCH_H__

// Downloads: curl in the background, one at a time, looked at between two
// keys. What comes goes to "<file>.part", which takes its name when whole.

#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#ifndef STORE_URL
#define STORE_URL "https://raw.githubusercontent.com/Amiga500/RedOnion-themes/main/"
#endif
#ifndef STORE_CURL
#define STORE_CURL "/mnt/SDCARD/.tmp_update/bin/curl"
#endif
#ifndef STORE_CA // the authorities that sign the sites' certificates
#define STORE_CA "/mnt/SDCARD/.tmp_update/res/cacert.pem"
#endif

#define FETCH_MAX 6

// A path of the list, as an address: spaces, accents and the like as %XX
static bool fetch_url(const char *path, char *out, size_t size)
{
    size_t n = snprintf(out, size, "%s", STORE_URL);
    for (const unsigned char *p = (const unsigned char *)path; *p; p++) {
        if (n + 4 > size)
            return false;
        if ((*p >= '0' && *p <= '9') || (*p >= 'A' && *p <= 'Z') || (*p >= 'a' && *p <= 'z') || strchr("-_.~/", *p))
            out[n++] = *p;
        else
            n += snprintf(out + n, size - n, "%%%02X", *p);
    }
    if (n >= size)
        return false;
    out[n] = 0;
    return true;
}

typedef struct {
    pid_t pid;
    int from; // what curl says of each file: "200 <file>"
    int count;
    char to[FETCH_MAX][400];
    bool came[FETCH_MAX];
    char said[1024];
    size_t kept;
} Fetch;

static void fetch_clean(Fetch *f)
{
    char part[420];
    for (int i = 0; i < f->count; i++)
        if (!f->came[i]) {
            snprintf(part, sizeof(part), "%s.part", f->to[i]);
            unlink(part);
        }
}

// paths of the list, and where each goes. most: seconds for all of it, 0 as
// long as something comes.
static bool fetch_start(Fetch *f, const char *const *paths, const char *const *to, int count, int most)
{
    char url[FETCH_MAX][1024], part[FETCH_MAX][420], limit[16];
    const char *argv[24 + FETCH_MAX * 3];
    int n = 0, p[2];
    if (f->pid > 0 || count < 1 || count > FETCH_MAX)
        return false;
    memset(f, 0, sizeof(*f));
    snprintf(limit, sizeof(limit), "%d", most);
    const char *const all[] = {STORE_CURL, "-q", "-s", "-f", "-L", "--proto-redir", "=https", "--connect-timeout", "15", "--speed-limit", "200", "--speed-time", "30", "--max-time", limit, "-w", "%{stderr}%{http_code} %{filename_effective}\n"};
    for (unsigned i = 0; i < sizeof(all) / sizeof(*all); i++)
        argv[n++] = all[i];
    if (STORE_CA[0]) {
        argv[n++] = "--cacert";
        argv[n++] = STORE_CA;
    }
    for (int i = 0; i < count; i++) {
        if (!fetch_url(paths[i], url[i], sizeof(url[i])) ||
            snprintf(f->to[i], sizeof(f->to[i]), "%s", to[i]) >= (int)sizeof(f->to[i]))
            return false;
        snprintf(part[i], sizeof(part[i]), "%s.part", to[i]);
        argv[n++] = "-o";
        argv[n++] = part[i];
        argv[n++] = url[i];
    }
    argv[n] = NULL;
    f->count = count;
    if (pipe2(p, O_CLOEXEC) != 0)
        return false;
    fcntl(p[0], F_SETFL, O_NONBLOCK);
    f->pid = fork();
    if (f->pid == 0) {
        const int none = open("/dev/null", O_RDWR);
        dup2(none, 0);
        dup2(none, 1);
        dup2(p[1], 2);
        unsetenv("LD_PRELOAD");
        execvp(argv[0], (char *const *)argv);
        _exit(127);
    }
    close(p[1]);
    if (f->pid < 0) {
        close(p[0]);
        f->pid = 0;
        return false;
    }
    f->from = p[0];
    return true;
}

// The files that came since the last look take their names
static int fetch_look(Fetch *f)
{
    int new = 0;
    ssize_t got;
    while ((got = read(f->from, f->said + f->kept, sizeof(f->said) - 1 - f->kept)) > 0) {
        f->said[f->kept += got] = 0;
        char *line = f->said, *end;
        while ((end = strchr(line, '\n'))) {
            *end = 0;
            char part[420];
            for (int i = 0; i < f->count; i++) {
                snprintf(part, sizeof(part), "%s.part", f->to[i]);
                if (!f->came[i] && !strncmp(line, "200 ", 4) && !strcmp(line + 4, part) && rename(part, f->to[i]) == 0) {
                    f->came[i] = true;
                    new ++;
                }
            }
            line = end + 1;
        }
        f->kept = strlen(line);
        memmove(f->said, line, f->kept + 1);
        if (f->kept >= sizeof(f->said) - 1)
            f->kept = 0;
    }
    return new;
}

// -1 while it runs, then curl's exit code once (0: all of it came)
static int fetch_done(Fetch *f, int *new_files)
{
    int status = 0;
    if (f->pid <= 0)
        return -1;
    const pid_t r = waitpid(f->pid, &status, WNOHANG);
    int new = fetch_look(f); // after waitpid: the last line is not missed
    if (new_files)
        *new_files = new;
    if (r == 0 || (r < 0 && errno == EINTR))
        return -1;
    close(f->from);
    f->pid = 0;
    fetch_clean(f);
    return r > 0 && WIFEXITED(status) ? WEXITSTATUS(status) : 1;
}

static void fetch_stop(Fetch *f)
{
    if (f->pid <= 0)
        return;
    kill(f->pid, SIGKILL);
    while (waitpid(f->pid, NULL, 0) < 0 && errno == EINTR)
        ;
    close(f->from);
    f->pid = 0;
    fetch_clean(f);
}

// How much of its only file came
static long fetch_size(const Fetch *f)
{
    char part[420];
    struct stat st;
    snprintf(part, sizeof(part), "%s%s", f->to[0], f->came[0] ? "" : ".part");
    return stat(part, &st) == 0 ? (long)st.st_size : 0;
}

// Why curl gave up, for who reads it
static const char *fetch_why(int code)
{
    switch (code) {
    case 5:
    case 6:
    case 7:
        return "No connection. Check the Wi-Fi.";
    case 18:
    case 28:
    case 52:
    case 56:
        return "The connection stopped. Try again.";
    case 22:
        return "This file is not there any more. Try again later.";
    case 23:
        return "The card cannot be written. It may be full.";
    case 60:
        return "The site could not be checked. Is the date of the console right? Clock sets it.";
    case 77:
    case 127:
        return "A file of RedOnion is missing. Update it again.";
    default:
        return "The download did not work. Try again.";
    }
}

#endif // THEME_STORE_FETCH_H__
