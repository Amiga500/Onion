#ifndef KEYMON_WIFI_MENU_WATCH_H__
#define KEYMON_WIFI_MENU_WATCH_H__

#include <dirent.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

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

// system.json's Wi-Fi value, read again only when the file changes. FAT
// keeps the time of a change to 2 s, so a save in the same 2 s as the last
// reading may leave it as it was: the size is compared too. A reading that
// fails (file being saved, value missing) is not remembered, so the next
// tick reads the file again.
typedef struct {
    struct timespec mtime;
    off_t size;
    bool seen; // the last reading gave 0 or 1
    int wifi;  // that value, -1 before the first good reading
} WifiFile;

static int wifiWatch_read(WifiFile *f, const char *path)
{
    struct stat st;
    if (stat(path, &st) != 0)
        return f->wifi;
    if (f->seen && st.st_mtim.tv_sec == f->mtime.tv_sec &&
        st.st_mtim.tv_nsec == f->mtime.tv_nsec && st.st_size == f->size)
        return f->wifi;
    char buf[8192];
    FILE *fp = fopen(path, "r");
    if (!fp)
        return f->wifi;
    size_t len = fread(buf, 1, sizeof(buf) - 1, fp);
    fclose(fp);
    buf[len] = '\0';
    int wifi = wifiWatch_parse(buf);
    if (wifi < 0) {
        f->seen = false; // read it again next time
        return -1;
    }
    f->mtime = st.st_mtim;
    f->size = st.st_size;
    f->seen = true;
    f->wifi = wifi;
    return wifi;
}

// True when a process under proc_root ("/proc") has name in one of its
// arguments, as runtime.sh's `pgrep -f update_networking.sh`: keymon starts
// the script as "sh <path>", runtime.sh and Tweaks by its own name, so the
// process name alone does not find every copy.
static bool wifiWatch_scriptRunning(const char *proc_root, const char *name)
{
    DIR *dp = opendir(proc_root);
    if (!dp)
        return false;
    bool found = false;
    struct dirent *d;
    while (!found && (d = readdir(dp))) {
        char *end;
        long pid = strtol(d->d_name, &end, 10);
        if (pid <= 0 || *end)
            continue;
        char path[300], args[1024];
        snprintf(path, sizeof(path), "%s/%s/cmdline", proc_root, d->d_name);
        FILE *fp = fopen(path, "r");
        if (!fp)
            continue;
        size_t len = fread(args, 1, sizeof(args) - 1, fp);
        fclose(fp);
        args[len] = '\0';
        for (size_t i = 0; i < len; i += strlen(args + i) + 1)
            if (strstr(args + i, name)) {
                found = true;
                break;
            }
    }
    closedir(dp);
    return found;
}

#endif // KEYMON_WIFI_MENU_WATCH_H__
