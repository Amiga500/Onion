#ifndef KEYMON_SERVICE_USE_H__
#define KEYMON_SERVICE_USE_H__

// Is somebody connected to a network service (FTP, SSH, Telnet, HTTP, Samba)?
// Wi-Fi power save makes transfers stutter, so it was off all the time one of
// them was on, also with nobody connected: 457 mA instead of 404 in the menu
// of a Mini Plus. It is now off only while the flag SERVICE_USE_FLAG is there
// (wifi_power_save.sh auto), which keymon keeps in its 15 s check.
//
// No SDL and no files: unit tested.

#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#define SERVICE_USE_FLAG "net_service_in_use" // in /tmp

// Checks without a connection before the Wi-Fi rests again (2 minutes): a
// browser or an FTP program opens a new one for each thing it does
#define SERVICE_USE_IDLE_CHECKS 8

// The ports the services listen on (update_networking.sh, start_smbd.sh)
static inline bool serviceUse_isPort(unsigned port)
{
    return port == 21 || port == 22 || port == 23 || port == 80 || port == 139 || port == 445;
}

// The text of /proc/net/tcp has a connection to one of them. One just closed
// (TIME_WAIT, a minute) counts too, or a short one between two checks was
// missed; a port that only waits (LISTEN), or the console itself, does not.
static inline bool serviceUse_connected(const char *procnettcp)
{
    enum { TCP_LISTEN_STATE = 0x0A };
    for (const char *line = procnettcp; line && *line;) {
        // sl local rem st ..., addresses in hex as the memory holds them
        unsigned local_ip, local_port, remote_ip, remote_port, state;
        if (sscanf(line, " %*d: %8x:%4x %8x:%4x %2x", &local_ip, &local_port,
                   &remote_ip, &remote_port, &state) == 5 &&
            state != TCP_LISTEN_STATE && serviceUse_isPort(local_port) &&
            (remote_ip & 0xFF) != 127)
            return true;
        line = strchr(line, '\n');
        if (line)
            line++;
    }
    return false;
}

typedef enum {
    SERVICE_USE_NOTHING,
    SERVICE_USE_BEGIN, // somebody connected: power save off
    SERVICE_USE_END    // nobody for a while: on again
} ServiceUse;

// flagged: SERVICE_USE_FLAG is there. idle_checks: the checks in a row
// without a connection, kept by the caller. in_menu: MainUI in front. The end
// waits for it: netplay turns power save off by itself, without the flag, and
// "auto" would turn it on in the middle of a game.
static inline ServiceUse serviceUse_decide(bool connected, bool flagged, bool in_menu,
                                           int *idle_checks)
{
    if (connected) {
        *idle_checks = 0;
        return flagged ? SERVICE_USE_NOTHING : SERVICE_USE_BEGIN;
    }
    if (!flagged) {
        *idle_checks = 0;
        return SERVICE_USE_NOTHING;
    }
    if (*idle_checks < SERVICE_USE_IDLE_CHECKS)
        (*idle_checks)++;
    if (*idle_checks < SERVICE_USE_IDLE_CHECKS || !in_menu)
        return SERVICE_USE_NOTHING;
    *idle_checks = 0;
    return SERVICE_USE_END;
}

#endif // KEYMON_SERVICE_USE_H__
