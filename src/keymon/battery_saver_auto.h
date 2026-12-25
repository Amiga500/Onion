#ifndef KEYMON_BATTERY_SAVER_AUTO_H__
#define KEYMON_BATTERY_SAVER_AUTO_H__

// Tweaks > System > Battery and power > "Battery saver at": keymon turns the
// battery saver on at that level, in its 15 s check, and off again on the
// charger. Here is only when; system/battery_saver.h does it.
//
// The brightness is lowered at once. Wi-Fi goes off only when nobody is using
// it: see batterySaverAuto_wifi().
//
// No SDL and no fixed paths: unit tested.

#include <ctype.h>
#include <dirent.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "system/state_decide.h"

typedef enum {
    SAVER_AUTO_NOTHING,
    SAVER_AUTO_TURN_ON,
    SAVER_AUTO_SPEND,    // on by hand already: only remember this discharge
    SAVER_AUTO_TURN_OFF, // it had turned itself on: give everything back
    SAVER_AUTO_REARM     // charged, unplugged: the next discharge counts again
} SaverAuto;

// A new discharge needs the level this much above the one chosen, read once
// unplugged: on the charger the Mini has none. A short time on it is not one.
#define SAVER_AUTO_CHARGED_ABOVE 5

// Charged while the console was off, keymon never saw the charger. Only a
// charge brings the level back up by this much (the Mini reads its level
// from the voltage, which goes up a little when a game is closed).
#define SAVER_AUTO_CHARGED_BY 20

// The charger was there since it acted (spent_at, below): kept from one check
// to the next, until a new discharge.
static inline bool batterySaverAuto_chargerSeen(bool seen, bool charging, int spent_at)
{
    return spent_at >= 0 && (seen || charging);
}

// at: the level chosen (0: off). level: -1 when it isn't known. spent_at: the
// level it acted at in this discharge, negative when it did not.
static inline SaverAuto batterySaverAuto_decide(int at, int level, bool charging,
                                                bool on, bool on_by_itself, int spent_at,
                                                bool charger_seen)
{
    bool charged = !charging && spent_at >= 0 &&
                   (charger_seen || level >= spent_at + SAVER_AUTO_CHARGED_BY) &&
                   level >= at + SAVER_AUTO_CHARGED_ABOVE;

    // Its own doing: given back at once. Unplugged still at the level it
    // turns on again, as nobody turned it off.
    if (on && on_by_itself && (charging || charged))
        return SAVER_AUTO_TURN_OFF;
    if (charged)
        return SAVER_AUTO_REARM;
    // Once per discharge: turned off by hand, it stays off until charged
    if (charging || at <= 0 || level < 0 || level > at || spent_at >= 0)
        return SAVER_AUTO_NOTHING;
    return on ? SAVER_AUTO_SPEND : SAVER_AUTO_TURN_ON;
}

typedef enum {
    SAVER_WIFI_WAIT,    // look again at the next check
    SAVER_WIFI_NOW,     // off now
    SAVER_WIFI_ON_CLOSE // off when this game is closed
} SaverWifi;

// services_paused: a game runs with the network services stopped
// (/tmp/services_paused_in_game, "Keep services alive" off), so that only the
// game itself can be using Wi-Fi. in_use: it is, or it could not be told.
// Everywhere else (an app, a game with the services kept alive, the menu)
// somebody may be connected: it waits for the menu, and there for a check
// without a transfer.
static inline SaverWifi batterySaverAuto_wifi(SystemState state, bool services_paused,
                                              bool in_use, bool transfer)
{
    if (state == MODE_MAIN_UI)
        return transfer ? SAVER_WIFI_WAIT : SAVER_WIFI_NOW;
    if (state == MODE_SWITCHER || !services_paused)
        return SAVER_WIFI_WAIT;
    if (state == MODE_GAME && !in_use && !transfer)
        return SAVER_WIFI_NOW;
    return SAVER_WIFI_ON_CLOSE;
}

// ---- is this RetroArch using Wi-Fi? Anything unreadable counts as yes. ----

// Netplay: every script passes netplay_override.cfg or
// easynetplay_override.cfg. A client that is still connecting has no TCP
// socket yet, this one is there from the start.
static bool batterySaverAuto_netplayStarted(const char *proc_root, int pid)
{
    char path[300], args[4096];
    snprintf(path, sizeof(path), "%s/%d/cmdline", proc_root, pid);
    FILE *fp = fopen(path, "r");
    if (!fp)
        return true;
    size_t len = fread(args, 1, sizeof(args) - 1, fp);
    fclose(fp);
    if (len == 0)
        return true;
    args[len] = '\0';
    for (size_t i = 0; i < len; i += strlen(args + i) + 1)
        if (strstr(args + i, "netplay_override.cfg"))
            return true;
    return false;
}

// Any TCP socket of the process, listening or connected (netplay started
// from RetroArch's own menu). UDP does not count: network_cmd_enable opens
// one in every game.
static bool batterySaverAuto_hasTcp(const char *proc_root, int pid)
{
    enum { TCP_MAX = 128 };
    unsigned long inodes[TCP_MAX];
    int count = 0;
    char path[300], line[512];

    snprintf(path, sizeof(path), "%s/net/tcp", proc_root);
    FILE *fp = fopen(path, "r");
    if (!fp)
        return true;
    bool full = false;
    while (fgets(line, sizeof(line), fp)) {
        // sl local rem st tx:rx tr:when retrnsmt uid timeout inode
        unsigned long inode;
        if (sscanf(line, " %*d: %*s %*s %*s %*s %*s %*s %*s %*s %lu", &inode) != 1 || inode == 0)
            continue; // the header, or a socket no process holds any more
        if (count == TCP_MAX) {
            full = true;
            break;
        }
        inodes[count++] = inode;
    }
    fclose(fp);
    if (full)
        return true;

    snprintf(path, sizeof(path), "%s/%d/fd", proc_root, pid);
    DIR *dp = opendir(path);
    if (!dp)
        return true;
    bool found = false;
    struct dirent *d;
    while (!found && (d = readdir(dp))) {
        char link[600], target[64];
        snprintf(link, sizeof(link), "%s/%s", path, d->d_name);
        ssize_t len = readlink(link, target, sizeof(target) - 1);
        if (len <= 0)
            continue;
        target[len] = '\0';
        unsigned long inode;
        if (sscanf(target, "socket:[%lu]", &inode) != 1)
            continue;
        for (int i = 0; i < count && !found; i++)
            found = inodes[i] == inode;
    }
    closedir(dp);
    return found;
}

// cheevos_enable = "true" in a RetroArch settings file
static bool batterySaverAuto_cfgHasCheevos(const char *path)
{
    FILE *fp = fopen(path, "r");
    if (!fp)
        return true;
    static const char key[] = "cheevos_enable";
    char line[1024];
    bool on = false;
    while (!on && fgets(line, sizeof(line), fp)) {
        const char *p = line;
        while (isspace((unsigned char)*p))
            p++;
        if (strncmp(p, key, sizeof(key) - 1) != 0)
            continue;
        p += sizeof(key) - 1;
        while (*p == ' ' || *p == '\t' || *p == '=' || *p == '"')
            p++;
        on = strncmp(p, "true", 4) == 0;
    }
    fclose(fp);
    return on;
}

// RetroAchievements, in retroarch.cfg or in any override of the profile
// (config_dir/<core>/*.cfg: per core, folder or game). One that is for
// another game counts too: Wi-Fi then only goes off when the game is closed.
static bool batterySaverAuto_cheevosOn(const char *retroarch_cfg, const char *config_dir)
{
    if (batterySaverAuto_cfgHasCheevos(retroarch_cfg))
        return true;
    DIR *dp = opendir(config_dir);
    if (!dp)
        return access(config_dir, F_OK) == 0; // no folder: no overrides
    bool on = false;
    struct dirent *core;
    while (!on && (core = readdir(dp))) {
        if (core->d_name[0] == '.')
            continue;
        char dir[600];
        snprintf(dir, sizeof(dir), "%s/%s", config_dir, core->d_name);
        DIR *cp = opendir(dir);
        if (!cp)
            continue; // a file
        struct dirent *f;
        while (!on && (f = readdir(cp))) {
            size_t len = strlen(f->d_name);
            if (len < 5 || strcmp(f->d_name + len - 4, ".cfg") != 0)
                continue;
            char path[900];
            snprintf(path, sizeof(path), "%s/%s", dir, f->d_name);
            on = batterySaverAuto_cfgHasCheevos(path);
        }
        closedir(cp);
    }
    closedir(dp);
    return on;
}

#endif // KEYMON_BATTERY_SAVER_AUTO_H__
