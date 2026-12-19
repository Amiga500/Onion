#ifndef KEYMON_WIFI_MENU_WATCH_H__
#define KEYMON_WIFI_MENU_WATCH_H__

#include <stdbool.h>
#include <string.h>

// Open MainUI turns Wi-Fi on and off itself, without leaving the menu.
// runtime.sh only notices a Wi-Fi change when MainUI exits, so after a boot
// with Wi-Fi off, Wi-Fi turned on from the menu worked but SSH, HTTP, FTP
// and the other network services stayed off until a game or app was opened.
// keymon reads the Wi-Fi setting on its 15 s tick and starts the network
// check (update_networking.sh check) when it goes from off to on in the menu.

#define WIFI_WATCH_UNKNOWN -1

typedef struct {
    int wifi; // last value seen: 0, 1, or WIFI_WATCH_UNKNOWN before the first
} WifiWatch;

// The "wifi" value of system.json: 0 or 1, -1 when missing or not 0/1.
static int wifiWatch_parse(const char *json)
{
    const char *p = json ? strstr(json, "\"wifi\"") : NULL;
    if (!p)
        return -1;
    p += 6;
    while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n')
        p++;
    if (*p != ':')
        return -1;
    p++;
    while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n')
        p++;
    if ((*p == '0' || *p == '1') && !(p[1] >= '0' && p[1] <= '9'))
        return *p - '0';
    return -1;
}

// True when the network check must run now: Wi-Fi went from off to on while
// the main menu is shown. It waits for wlan0 (iface_up), so the check finds
// the interface Open MainUI brought up and only starts the services, instead
// of starting a second wpa_supplicant next to the menu's own. A change made
// outside the menu is only recorded: runtime.sh handles those.
static bool wifiWatch_due(WifiWatch *w, int wifi_now, bool in_main_ui, bool iface_up)
{
    if (wifi_now < 0)
        return false; // unreadable (e.g. being saved): keep the last value
    if (w->wifi == WIFI_WATCH_UNKNOWN || wifi_now == 0 || !in_main_ui) {
        w->wifi = wifi_now;
        return false;
    }
    if (w->wifi == 1)
        return false; // already on
    if (!iface_up)
        return false; // off -> on, wlan0 not there yet: try on the next tick
    w->wifi = 1;
    return true;
}

#endif // KEYMON_WIFI_MENU_WATCH_H__
