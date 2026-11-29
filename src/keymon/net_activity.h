#ifndef KEYMON_NET_ACTIVITY_H__
#define KEYMON_NET_ACTIVITY_H__

// A transfer over Wi-Fi (FTP, HTTP, Samba, Syncthing) is not inactivity:
// with nobody touching the console, the sleep timer cut long transfers.
// keymon reads /proc/net/dev at each check (every 15 s) and counts the
// sleep timer from now when more than NET_ACTIVITY_MIN_BYTES went in or
// out since the last one. An idle connection moves about 3 KB in 15 s
// (measured on a Mini Plus), a transfer hundreds of KB or more.
// No SDL, no files: unit tested.

#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#define NET_ACTIVITY_IFACE "wlan0"
#define NET_ACTIVITY_MIN_BYTES (256L * 1024)

// Bytes received plus sent by iface in the text of /proc/net/dev, or -1
// when the interface is not there.
static inline long long netActivity_bytes(const char *procnetdev, const char *iface)
{
    if (!procnetdev || !iface || !*iface)
        return -1;
    size_t n = strlen(iface);
    for (const char *line = procnetdev; line && *line;) {
        const char *p = line;
        while (*p == ' ')
            p++;
        if (strncmp(p, iface, n) == 0 && p[n] == ':') {
            // fields: rx bytes, packets, errs, drop, fifo, frame,
            // compressed, multicast, then tx bytes
            const char *q = p + n + 1;
            char *end;
            long long rx = strtoll(q, &end, 10);
            if (end == q)
                return -1;
            q = end;
            for (int i = 0; i < 7; i++) {
                strtoll(q, &end, 10);
                if (end == q)
                    return -1;
                q = end;
            }
            long long tx = strtoll(q, &end, 10);
            if (end == q)
                return -1;
            return rx + tx;
        }
        line = strchr(line, '\n');
        if (line)
            line++;
    }
    return -1;
}

// Did a transfer run between two readings? A reading of -1 (no Wi-Fi) or
// counters gone back (the interface came up again) is not one.
static inline bool netActivity_busy(long long before, long long now)
{
    if (before < 0 || now < 0 || now < before)
        return false;
    return now - before >= NET_ACTIVITY_MIN_BYTES;
}

#endif // KEYMON_NET_ACTIVITY_H__
