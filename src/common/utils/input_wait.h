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
        if (poll(both, input_wait_also >= 0 ? 2 : 1, ms) == 0)
            return false;
        p = both[0];
        input_other = input_wait_also >= 0 && both[1].revents != 0;
        if (p.revents & POLLIN) {
            char events[1024];
            while (read(fd, events, sizeof(events)) > 0)
                ;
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

#endif // INPUT_WAIT_H__
