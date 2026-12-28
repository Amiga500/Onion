#ifndef TWEAKS_LOOK_DRAWER_H__
#define TWEAKS_LOOK_DRAWER_H__

// The Look editor's pictures are drawn by a second process, on the Miyoo's
// other core: a screen takes 0.1 to 0.4 s, and a key pressed meanwhile waited
// for it. A process and not a thread: SDL_image, the fonts and what the
// drawing keeps are not made for two at once; it has its own copy of them all,
// from when the editor was opened. A job goes to it through a pipe, the
// picture comes back in shared memory, then a byte through the other pipe.
// Should it not start, or stop, the editor draws by itself as it is asked to.
// The drawing itself is given by who includes this (lookDrawer_draw).

#include <errno.h>
#include <poll.h>
#include <signal.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/prctl.h>
#include <sys/wait.h>
#include <unistd.h>

#include "./look_parts.h"

typedef enum { LOOK_JOB_BIG,  // the preview
               LOOK_JOB_FULL, // the look on the whole screen
               LOOK_JOB_SMALL, // a background of the page with all of them
               LOOK_JOB_SIDE   // a choice beside the one shown: only the part it is of
} LookJobKind;

// What a picture is told by: two jobs with the same one give the same picture
typedef struct {
    LookEdit edit;
    uint32_t rgb; // Custom's, 0 when it is not in it
    int page;     // -2 the list, else the tab selected or -1
    int kind;
    int part; // SIDE's
} LookKey;

typedef struct {
    LookKey key;
    LookEdit edit;
    uint32_t rgb;
    bool ahead; // may be left for another
} LookJob;

#define LOOK_SHEET_PIXELS (640 * 480)
typedef struct {
    volatile int stop;
    int w, h; // 0: not drawn
    int failed;
    uint32_t pixels[LOOK_SHEET_PIXELS];
} LookSheet;

_Static_assert(sizeof(LookJob) <= 512, "written to a pipe in one piece");

static struct {
    pid_t pid; // 0 not started, -1 gone until the editor is left
    int to, from;
    LookSheet *sheet;
    bool busy;
    LookJob job; // the one it is at, or the last
} look_drawer;

static bool lookDrawer_read(int fd, void *to, size_t size)
{
    for (size_t at = 0; at < size;) {
        const ssize_t n = read(fd, (char *)to + at, size - at);
        if (n == 0 || (n < 0 && errno != EINTR))
            return false;
        at += n > 0 ? n : 0;
    }
    return true;
}

// The process ends here; whatever it had started too (accentgen)
static void lookDrawer_end(pid_t gone)
{
    if (look_drawer.pid > 0) {
        close(look_drawer.to);
        close(look_drawer.from);
        // asked nothing more it goes by itself, in the middle of a drawing not
        for (int i = 0; waitpid(look_drawer.pid, NULL, WNOHANG) == 0; i++) {
            if (i == 5 && kill(-look_drawer.pid, SIGKILL) != 0)
                kill(look_drawer.pid, SIGKILL);
            usleep(2000);
        }
    }
    if (look_drawer.sheet != NULL)
        munmap(look_drawer.sheet, sizeof(LookSheet));
    memset(&look_drawer, 0, sizeof(look_drawer));
    look_drawer.pid = gone;
}

// draw: fills the sheet, in the new process
static bool lookDrawer_start(void (*draw)(const LookJob *job, LookSheet *sheet))
{
    if (look_drawer.pid != 0)
        return look_drawer.pid > 0;
    int to[2] = {-1, -1}, from[2] = {-1, -1};
    LookSheet *sheet = mmap(NULL, sizeof(LookSheet), PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    pid_t pid = -1;
    const pid_t parent = getpid();
    if (sheet != MAP_FAILED && pipe(to) == 0 && pipe(from) == 0)
        pid = fork();
    if (pid == 0) {
        prctl(PR_SET_NAME, "lookdraw", 0, 0, 0);
        prctl(PR_SET_PDEATHSIG, SIGKILL, 0, 0, 0);
        setpgid(0, 0);
        signal(SIGINT, SIG_DFL);
        signal(SIGTERM, SIG_DFL);
        // SDL's handlers would close the screen, which is Tweaks' too
        const int faults[] = {SIGSEGV, SIGBUS, SIGFPE, SIGQUIT};
        for (int i = 0; i < 4; i++)
            signal(faults[i], SIG_DFL);
        close(to[1]);
        close(from[0]);
        LookJob job;
        while (getppid() == parent && lookDrawer_read(to[0], &job, sizeof(job))) {
            sheet->w = sheet->h = sheet->failed = 0;
            draw(&job, sheet);
            if (write(from[1], "", 1) != 1)
                break;
        }
        _exit(0);
    }
    if (to[0] >= 0)
        close(to[0]);
    if (from[1] >= 0)
        close(from[1]);
    look_drawer.pid = pid > 0 ? pid : -1;
    if (pid > 0) {
        setpgid(pid, pid); // both do: whoever is first
        look_drawer.to = to[1];
        look_drawer.from = from[0];
        look_drawer.sheet = sheet;
        return true;
    }
    if (to[1] >= 0)
        close(to[1]);
    if (from[0] >= 0)
        close(from[0]);
    if (sheet != MAP_FAILED)
        munmap(sheet, sizeof(LookSheet));
    return false;
}

static void lookDrawer_send(const LookJob *job)
{
    if (look_drawer.pid <= 0 || look_drawer.busy)
        return;
    look_drawer.sheet->stop = 0;
    look_drawer.job = *job;
    // it may have just stopped: not a signal that ends Tweaks
    void (*before)(int) = signal(SIGPIPE, SIG_IGN);
    const ssize_t n = write(look_drawer.to, job, sizeof(*job)); // whole: below PIPE_BUF
    signal(SIGPIPE, before);
    look_drawer.busy = n == sizeof(*job);
    if (!look_drawer.busy)
        lookDrawer_end(-1);
}

// The one it is at is done, waiting ms for it at most: its picture is in the
// sheet until the next is sent
static bool lookDrawer_done(int ms)
{
    if (!look_drawer.busy)
        return false;
    struct pollfd p = {look_drawer.from, POLLIN, 0};
    const int n = poll(&p, 1, ms);
    if (n == 0 || (n < 0 && errno == EINTR))
        return false;
    char c;
    look_drawer.busy = false;
    if (n > 0 && lookDrawer_read(look_drawer.from, &c, 1))
        return true;
    lookDrawer_end(-1);
    return false;
}

// Left, for another one
static void lookDrawer_stop(void)
{
    if (look_drawer.busy && look_drawer.job.ahead)
        look_drawer.sheet->stop = 1;
}

static bool lookDrawer_is(const LookKey *key)
{
    return look_drawer.busy && memcmp(&look_drawer.job.key, key, sizeof(*key)) == 0;
}

#endif // TWEAKS_LOOK_DRAWER_H__
