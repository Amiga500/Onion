#ifndef SYSTEM_CHARGING_FLAG_H__
#define SYSTEM_CHARGING_FLAG_H__

// Whether the charger is connected, as batmon last saw it: it asks the
// hardware anyway, and on the Mini Plus and Mini Flip that starts a program
// (axp_test). An app that only draws the battery looks at this file instead.
// In /tmp, so nothing is written to the card.

#include <fcntl.h>
#include <stdbool.h>
#include <unistd.h>

#ifndef CHARGING_FLAG_PATH
#define CHARGING_FLAG_PATH "/tmp/.charging"
#endif

static inline bool chargingFlag_get(void)
{
    return access(CHARGING_FLAG_PATH, F_OK) == 0;
}

// batmon, at every pass: acts at the first one (another batmon may have been
// killed and left the file) and when the state changes
static inline void chargingFlag_set(bool charging)
{
    static int published = -1;
    if (published == (int)charging)
        return;
    if (charging) {
        int fd = open(CHARGING_FLAG_PATH, O_WRONLY | O_CREAT, 0644);
        if (fd < 0)
            return; // again at the next pass
        close(fd);
    }
    else
        unlink(CHARGING_FLAG_PATH);
    published = charging;
}

#endif // SYSTEM_CHARGING_FLAG_H__
