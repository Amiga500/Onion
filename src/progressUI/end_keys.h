#ifndef PROGRESSUI_END_KEYS_H__
#define PROGRESSUI_END_KEYS_H__

/* progressUI's last screen: what a key does once the task has ended.
 * With a next task (-n, the scraper's next source), A goes on to it and B
 * (or MENU) stops there: exit 3, so the script runs no other. Without one,
 * A and B close the screen (exit 0). SDL-free so it can be unit tested. */

#include <stdbool.h>

enum { PROGRESS_KEY_A, PROGRESS_KEY_BACK, PROGRESS_KEY_OTHER };
enum { PROGRESS_END_NONE = -1, PROGRESS_END_CLOSE = 0, PROGRESS_END_STOP = 3 };

static inline int progress_endCode(int key, bool has_next)
{
    if (key == PROGRESS_KEY_A)
        return PROGRESS_END_CLOSE;
    if (key == PROGRESS_KEY_BACK)
        return has_next ? PROGRESS_END_STOP : PROGRESS_END_CLOSE;
    return PROGRESS_END_NONE;
}

#endif // PROGRESSUI_END_KEYS_H__
