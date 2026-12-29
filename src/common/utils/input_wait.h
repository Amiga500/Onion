#ifndef INPUT_WAIT_H__
#define INPUT_WAIT_H__

#include <fcntl.h>
#include <poll.h>
#include <stdbool.h>
#include <time.h>
#include <unistd.h>

#ifndef INPUT_WAIT_DEVICE
#define INPUT_WAIT_DEVICE "/dev/input/event0"
#endif

// A pause of ms in a loop that waits for keys, over as soon as one comes: the
// kernel counts in steps of 10 ms (measured on a Mini Plus: 4 ms last 10,
// 15 last 20), and a key that came just after the look waited all of them.
// The keys are still read from SDL; here they are only a sign, on a
// descriptor of our own. true: something came. Without the device (a
// computer) it is a plain pause.
static bool input_came = false;

// The keys come to SDL by another way (the console's keyboard), and may be
// there a moment later than here: a long pause then held the press back. For
// a second after a key the pauses are short (found by robcodedev).
#define INPUT_WAIT_NEAR_MS 1000
#define INPUT_WAIT_SHORT_MS 15
static struct timespec input_last = {0, 0}; // when one came, 0 never

static inline int input_wait_cut(int ms)
{
    struct timespec now;
    if (input_last.tv_sec == 0 || (ms >= 0 && ms <= INPUT_WAIT_SHORT_MS))
        return ms;
    clock_gettime(CLOCK_MONOTONIC, &now);
    return (now.tv_sec - input_last.tv_sec) * 1000 + (now.tv_nsec - input_last.tv_nsec) / 1000000 < INPUT_WAIT_NEAR_MS
               ? INPUT_WAIT_SHORT_MS
               : ms;
}

// Another descriptor to wait for, -1 none: something to read there ends the
// pause too (input_other), and stays there for who reads it
static int input_wait_also = -1;
static bool input_other = false;

static inline bool input_wait(int ms)
{
    static int fd = -2;
    // A loop may wait in updateKeystate() and again in its own way: the key
    // that ended the first pause ends the second too, it is still to be read
    if (input_came) {
        input_came = false;
        return true;
    }
    if (fd == -2)
        fd = open(INPUT_WAIT_DEVICE, O_RDONLY | O_NONBLOCK | O_CLOEXEC);
    if (fd >= 0) {
        struct pollfd both[2] = {{.fd = fd, .events = POLLIN}, {.fd = input_wait_also, .events = POLLIN}}, p;
        if (poll(both, input_wait_also >= 0 ? 2 : 1, input_wait_cut(ms)) <= 0) // or a signal
            return false;
        p = both[0];
        input_other = input_wait_also >= 0 && both[1].revents != 0;
        if (p.revents & POLLIN) {
            char events[1024];
            while (read(fd, events, sizeof(events)) > 0)
                ;
            clock_gettime(CLOCK_MONOTONIC, &input_last);
            return input_came = true;
        }
        if (p.revents) { // gone: pauses from now on
            close(fd);
            fd = -1;
        }
        else if (input_other)
            return false;
    }
    nanosleep(&(struct timespec){ms / 1000, ms % 1000 * 1000000L}, NULL);
    return false;
}

// Work done in small pieces while no key comes, for ms at most
typedef enum { WORK_DONE,  // there was none: wait for a key
               WORK_MORE,  // some: show it, look for a key and come back
               WORK_INPUT, // something came: a key, or only one let go. Not
                           // to be waited for: the work would wait with it.
} WorkState;

static inline WorkState input_wait_work(bool (*piece)(void), int ms)
{
    struct timespec from, now;
    clock_gettime(CLOCK_MONOTONIC, &from);
    WorkState state = WORK_DONE;
    do {
        if (input_wait(0))
            return state == WORK_MORE ? WORK_MORE : WORK_INPUT;
        if (!piece())
            break;
        state = WORK_MORE;
        clock_gettime(CLOCK_MONOTONIC, &now);
    } while ((now.tv_sec - from.tv_sec) * 1000 + (now.tv_nsec - from.tv_nsec) / 1000000 < ms);
    return state;
}

#endif // INPUT_WAIT_H__
