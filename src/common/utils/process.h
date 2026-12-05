#ifndef PROCESS_H__
#define PROCESS_H__

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#ifndef DT_DIR
#define DT_DIR 4
#endif

//
//    Search pid of running executable (forward match)
//
pid_t process_searchpid(const char *commname)
{
    DIR *procdp;
    struct dirent *dir;
    char fname[24];
    char comm[128];
    pid_t pid;
    pid_t ret = 0;
    size_t commlen = strlen(commname);

    procdp = opendir("/proc");
    if (procdp == NULL) {
        return 0;
    }
    while ((dir = readdir(procdp))) {
        if (dir->d_type == DT_DIR) {
            pid = (int)strtol(dir->d_name, NULL, 10);
            if (pid > 2) {
                snprintf(fname, sizeof(fname), "/proc/%d/comm", pid);
                FILE *fp = fopen(fname, "r");
                if (fp) {
                    if (fscanf(fp, "%127s", comm) != 1)
                        comm[0] = '\0';
                    fclose(fp);
                    if (!strncmp(comm, commname, commlen)) {
                        ret = pid;
                        break;
                    }
                }
            }
        }
    }
    closedir(procdp);
    return ret;
}

//
//    Search several executables in a single pass over /proc.
//    pids_out[i] receives the first pid whose comm starts with names[i],
//    or 0 when none is found (same forward match as process_searchpid).
//
void process_searchpids(const char *const names[], pid_t pids_out[], int count)
{
    DIR *procdp;
    struct dirent *dir;
    char fname[24];
    char comm[128];
    int remaining = count;

    for (int i = 0; i < count; i++)
        pids_out[i] = 0;

    procdp = opendir("/proc");
    if (procdp == NULL)
        return;

    while (remaining > 0 && (dir = readdir(procdp))) {
        if (dir->d_type != DT_DIR)
            continue;
        pid_t pid = (int)strtol(dir->d_name, NULL, 10);
        if (pid <= 2)
            continue;

        snprintf(fname, sizeof(fname), "/proc/%d/comm", pid);
        FILE *fp = fopen(fname, "r");
        if (fp == NULL)
            continue;
        if (fscanf(fp, "%127s", comm) != 1)
            comm[0] = '\0';
        fclose(fp);

        for (int i = 0; i < count; i++) {
            if (pids_out[i] == 0 && !strncmp(comm, names[i], strlen(names[i]))) {
                pids_out[i] = pid;
                remaining--;
            }
        }
    }
    closedir(procdp);
}

//
//    Start a program without a shell and without waiting for it.
//    Double fork: the worker is reparented to init, so no zombie is left
//    behind and the caller never blocks. argv[0] is looked up in PATH.
//
bool process_spawn_detached(char *const argv[])
{
    pid_t pid = fork();
    if (pid < 0)
        return false;

    if (pid == 0) {
        pid_t worker = fork();
        if (worker == 0) {
            setsid();
            execvp(argv[0], argv);
            _exit(127);
        }
        _exit(worker < 0 ? 1 : 0);
    }

    int status = 0;
    while (waitpid(pid, &status, 0) < 0) {
        // ECHILD (e.g. SIGCHLD ignored): the intermediate child was reaped
        // already, so status was never filled in. It exits at once after
        // forking the worker, so report the spawn as done.
        if (errno != EINTR)
            return errno == ECHILD;
    }
    return WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

//
//    Start a program without a shell and without waiting for it, but keep
//    its pid: the caller reaps it with process_reap() (or it stays a zombie
//    until then). Returns the pid, or -1.
//
pid_t process_spawn(char *const argv[])
{
    pid_t pid = fork();
    if (pid == 0) {
        setsid();
        execvp(argv[0], argv);
        _exit(127);
    }
    return pid;
}

//
//    Reap a child started with process_spawn(). Waits up to timeout_ms
//    (0: only looks). True when it has ended (or is not a child any more).
//
bool process_reap(pid_t pid, int timeout_ms)
{
    if (pid <= 0)
        return true;
    for (int waited = 0;; waited += 10) {
        pid_t r = waitpid(pid, NULL, WNOHANG);
        if (r == pid || (r < 0 && errno != EINTR))
            return true;
        if (waited >= timeout_ms)
            return false;
        usleep(10000);
    }
}

//
//    Run a program without a shell and wait for it.
//    Returns the exit code, or -1 if it could not be started.
//
int process_run_wait(char *const argv[])
{
    pid_t pid = fork();
    if (pid < 0)
        return -1;

    if (pid == 0) {
        execvp(argv[0], argv);
        _exit(127);
    }

    int status;
    while (waitpid(pid, &status, 0) < 0) {
        if (errno != EINTR)
            return -1;
    }
    return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

// How long process_readFirstLine waits for the program in all. keymon reads
// the charging state with axp_test on its main loop and in standby: an
// axp_test that hung (the I2C bus) blocked keymon for good, no POWER, no
// volume, no MENU, a black screen in standby.
#ifndef PROCESS_READ_TIMEOUT_MS
#define PROCESS_READ_TIMEOUT_MS 2000
#endif

// Milliseconds left until `end` (CLOCK_MONOTONIC), 0 when it is past.
static int _process_msLeft(const struct timespec *end)
{
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    long ms = (long)(end->tv_sec - now.tv_sec) * 1000 +
              (end->tv_nsec - now.tv_nsec) / 1000000;
    return ms > 0 ? (int)ms : 0;
}

// Wait for something to read on fd until `end`: false on time out.
static bool _process_waitReadable(int fd, const struct timespec *end)
{
    for (;;) {
        struct pollfd p = {fd, POLLIN, 0};
        int r = poll(&p, 1, _process_msLeft(end));
        if (r > 0)
            return true;
        if (r == 0)
            return false;
        if (errno != EINTR)
            return true; // let read() report it
    }
}

//
//    Run `path` (no shell, no PATH lookup) in directory `dir` and read the
//    first line of its standard output into buf (at most size - 1 bytes,
//    newline kept, NUL-terminated), like fgets() on popen("cd dir; path").
//    Returns false if it could not be started or printed nothing, or if it
//    printed no line within PROCESS_READ_TIMEOUT_MS (then it is killed).
//
bool process_readFirstLine(const char *dir, const char *path, char *buf, size_t size)
{
    if (buf == NULL || size == 0)
        return false;
    buf[0] = '\0';

    int fds[2];
    if (pipe(fds) != 0)
        return false;
    // Close-on-exec, so a program started meanwhile by another thread does
    // not inherit the write end and keep the read below waiting (dup2 to
    // stdout in the child clears the flag there).
    fcntl(fds[0], F_SETFD, FD_CLOEXEC);
    fcntl(fds[1], F_SETFD, FD_CLOEXEC);

    pid_t pid = fork();
    if (pid < 0) {
        close(fds[0]);
        close(fds[1]);
        return false;
    }

    if (pid == 0) {
        close(fds[0]);
        if (dup2(fds[1], STDOUT_FILENO) < 0)
            _exit(127);
        if (fds[1] != STDOUT_FILENO)
            close(fds[1]);
        if (dir != NULL && chdir(dir) != 0)
            _exit(127);
        execl(path, path, (char *)NULL);
        _exit(127);
    }

    close(fds[1]);
    struct timespec end;
    clock_gettime(CLOCK_MONOTONIC, &end);
    end.tv_sec += PROCESS_READ_TIMEOUT_MS / 1000;
    end.tv_nsec += (long)(PROCESS_READ_TIMEOUT_MS % 1000) * 1000000;
    if (end.tv_nsec >= 1000000000) {
        end.tv_sec++;
        end.tv_nsec -= 1000000000;
    }
    bool timed_out = false;

    size_t len = 0;
    while (len < size - 1) {
        if (!_process_waitReadable(fds[0], &end)) {
            timed_out = true;
            break;
        }
        ssize_t n = read(fds[0], buf + len, size - 1 - len);
        if (n < 0 && errno == EINTR)
            continue;
        if (n <= 0)
            break;
        char *newline = memchr(buf + len, '\n', (size_t)n);
        len += (size_t)n;
        if (newline != NULL) {
            len = (size_t)(newline - buf) + 1; // first line only, as fgets
            break;
        }
    }
    buf[len] = '\0';

    // Drain the rest, as pclose() lets the child finish writing.
    char drain[64];
    while (!timed_out) {
        if (!_process_waitReadable(fds[0], &end)) {
            timed_out = true;
            break;
        }
        ssize_t n = read(fds[0], drain, sizeof(drain));
        if (n > 0 || (n < 0 && errno == EINTR))
            continue;
        break;
    }
    close(fds[0]);

    // Out of time: the program is ended, and a line not read whole is not
    // returned (a cut JSON line read as "not charging" is no better).
    if (timed_out) {
        kill(pid, SIGKILL);
        if (len > 0 && buf[len - 1] != '\n') {
            len = 0;
            buf[0] = '\0';
        }
    }

    int status;
    while (waitpid(pid, &status, 0) < 0 && errno == EINTR) {
    }
    return len > 0;
}

bool process_isRunning(const char *commname)
{
    return process_searchpid(commname) != 0;
}

void process_kill(const char *commname)
{
    pid_t pid;
    if ((pid = process_searchpid(commname)))
        kill(pid, SIGKILL);
}

void process_kill_signal(const char *commname, int sig)
{
    pid_t pid;
    if ((pid = process_searchpid(commname)))
        kill(pid, sig);
}

//
//    Send sig once to every process whose comm starts with commname. A signal
//    that does not end the process at once (SIGTERM) must not be repeated
//    while the process is still shutting down.
//
void process_killall_signal(const char *commname, int sig)
{
    DIR *procdp;
    struct dirent *dir;
    char fname[24];
    char comm[128];
    size_t commlen = strlen(commname);

    procdp = opendir("/proc");
    if (procdp == NULL)
        return;
    while ((dir = readdir(procdp))) {
        if (dir->d_type != DT_DIR)
            continue;
        pid_t pid = (int)strtol(dir->d_name, NULL, 10);
        if (pid <= 2)
            continue;
        snprintf(fname, sizeof(fname), "/proc/%d/comm", pid);
        FILE *fp = fopen(fname, "r");
        if (fp == NULL)
            continue;
        if (fscanf(fp, "%127s", comm) != 1)
            comm[0] = '\0';
        fclose(fp);
        if (!strncmp(comm, commname, commlen))
            kill(pid, sig);
    }
    closedir(procdp);
}

void process_killall(const char *commname)
{
    pid_t pid;
    int max = 999;
    while ((pid = process_searchpid(commname)) && max-- > 0)
        kill(pid, SIGKILL);
}

bool process_start(const char *pname, const char *args, const char *home,
                   bool await)
{
    char filename[256];
    snprintf(filename, sizeof(filename), "%s/bin/%s", home != NULL ? home : ".", pname);
    if (!exists(filename))
        snprintf(filename, sizeof(filename), "%s/%s", home != NULL ? home : ".", pname);
    if (!exists(filename))
        snprintf(filename, sizeof(filename), "/mnt/SDCARD/.tmp_update/bin/%s", pname);
    if (!exists(filename))
        snprintf(filename, sizeof(filename), "/mnt/SDCARD/.tmp_update/%s", pname);
    if (!exists(filename))
        snprintf(filename, sizeof(filename), "/mnt/SDCARD/miyoo/app/%s", pname);
    if (!exists(filename))
        return false;

    char cmd[512];
    snprintf(cmd, sizeof(cmd), "cd \"%s\"; %s %s %s", home != NULL ? home : ".", filename,
             args != NULL ? args : "", await ? "" : "&");
    system(cmd);

    return true;
}

int process_start_read_return(const char *cmdline, char *out_str)
{
    char buffer[255] = "";
    char *result = NULL;

    FILE *pipe = popen(cmdline, "r");
    if (pipe == NULL) {
        fprintf(stderr, "Error executing command: %s\n", cmdline);
        return -1;
    }

    while (fgets(buffer, sizeof(buffer), pipe) != NULL) {
        free(result);
        result = strdup(buffer);
    }

    pclose(pipe);
    if (result != NULL) {
        size_t len = strlen(result);
        if (len > 0 && result[len - 1] == '\n')
            result[len - 1] = '\0';
        strncpy(out_str, result, STR_MAX - 1);
        out_str[STR_MAX - 1] = '\0';
        free(result);
    }
    else {
        out_str[0] = '\0';
    }
    return 0;
}

#endif // PROCESS_H__
