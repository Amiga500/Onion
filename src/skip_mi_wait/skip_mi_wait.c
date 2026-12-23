/*
 * skip_mi_wait - make the next open of /dev/mi_sys return at once.
 *
 * Replaces warmup. Nothing has to be warmed: mi_sys.ko sets itself up when it
 * is loaded. The 2 s are a wait in its open handler (mi_sys_process_init):
 *
 *     open:   if (!disconnected) wait up to 200 ticks (2 s) for a disconnect;
 *             disconnected = 0;
 *     close:  disconnected = 1; wake the waiters;
 *
 * audioserver opens the device and keeps it open, so the next program to call
 * MI_SYS_Init (inside SDL_Init) waits the full 2 s. The old warmup waited them
 * out, and its exit left disconnected = 1 for MainUI.
 *
 * The wait is interruptible and the driver ignores that it was interrupted:
 * a signal ends it and open() still succeeds. So open with a 10 ms timer
 * running, then close, which leaves disconnected = 1.
 *
 * Our close also wakes any other program waiting in open, and that program
 * then takes the flag. So after a wait, check again until an open is instant.
 *
 * Prints one line for timing.log. Exit status: 0 ready, 1 not.
 */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>

#ifndef MI_SYS_DEVICE
#define MI_SYS_DEVICE "/dev/mi_sys"
#endif
#define TICK_US 10000 /* one kernel tick (HZ=100) */
#define MAX_ROUNDS 8

static volatile sig_atomic_t interrupted;

static void on_alarm(int sig)
{
    (void)sig;
    interrupted = 1;
}

/* Repeating: a single shot could fire before open() has started to wait. */
static void set_timer(long us)
{
    struct itimerval t = {{0, us}, {0, us}};
    setitimer(ITIMER_REAL, &t, NULL);
}

static long now_ms(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (long)t.tv_sec * 1000L + t.tv_nsec / 1000000L;
}

int main(void)
{
    struct sigaction sa;
    long start = now_ms();
    int round;

    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = on_alarm; /* must be caught: an ignored signal wakes nobody */
    sigaction(SIGALRM, &sa, NULL);

    for (round = 1; round <= MAX_ROUNDS; round++) {
        int fd, err, waited;

        interrupted = 0;
        set_timer(TICK_US);
        fd = open(MI_SYS_DEVICE, O_RDWR | O_CLOEXEC);
        err = errno;
        set_timer(0);
        waited = interrupted;

        if (fd < 0) {
            printf("skip_mi_wait: open failed: %s\n", strerror(err));
            return 1;
        }
        close(fd);

        if (!waited) {
            printf("ready after %ld ms, %d open(s)\n", now_ms() - start, round);
            return 0;
        }
        /* Let a program our close has just woken take the flag first. */
        usleep(2 * TICK_US);
    }
    printf("not ready after %ld ms\n", now_ms() - start);
    return 1;
}
