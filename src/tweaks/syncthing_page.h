#ifndef TWEAKS_SYNCTHING_PAGE_H__
#define TWEAKS_SYNCTHING_PAGE_H__

// The texts of Tweaks' Syncthing page. SDL-free: test_syncthing_page.

#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#define SYNCTHING_STATE_FILE "/tmp/syncthing_state"
#define SYNCTHING_PASSWORD_FILE "/mnt/SDCARD/.tmp_update/config/syncthing/gui-password"

// The first line of a file, "" when there is none.
static inline void syncthing_readLine(const char *path, char *out, size_t size)
{
    out[0] = '\0';
    FILE *fp = fopen(path, "r");
    if (fp == NULL)
        return;
    if (fgets(out, (int)size, fp) == NULL)
        out[0] = '\0';
    fclose(fp);
    out[strcspn(out, "\r\n")] = '\0';
}

// How it is going. state: the word syncthing.sh leaves in
// SYNCTHING_STATE_FILE; running: its process is there (it may have ended
// since the word was written).
static inline const char *syncthing_statusText(const char *state, bool enabled, bool wifi_on, bool running)
{
    static const struct {
        const char *state, *text;
    } texts[] = {
        {"downloading", "downloading, 14 MB..."},
        {"no_space", "the SD card is full"},
        {"no_network", "no network address"},
        {"download_failed", "download failed"},
        {"failed", "could not start"},
    };
    if (!enabled)
        return "off";
    if (!wifi_on)
        return "waiting for the Wi-Fi";
    for (size_t i = 0; i < sizeof(texts) / sizeof(texts[0]); i++)
        if (strcmp(state, texts[i].state) == 0)
            return texts[i].text;
    if (strcmp(state, "running") == 0)
        return running ? "running" : "stopped";
    if (strcmp(state, "new_settings") == 0)
        return running ? "add your folders again" : "stopped";
    return "starting...";
}

// ip_label: the Network page's "IP address: 10.0.0.2 (wlan0)".
static inline void syncthing_addressText(char *out, size_t size, const char *ip_label)
{
    const char *ip = strstr(ip_label, ": ");
    size_t len = ip == NULL ? 0 : strcspn(ip + 2, " ");
    if (len == 0 || strncmp(ip + 2, "0.0.0.0", 7) == 0 || strchr(ip + 2, '.') == NULL)
        snprintf(out, size, "no address yet");
    else
        snprintf(out, size, "http://%.*s:8384", (int)len, ip + 2);
}

// password: the first line of SYNCTHING_PASSWORD_FILE; made: the file is
// there. An empty one means that the user set another in the web page.
static inline void syncthing_passwordText(char *out, size_t size, const char *password, bool made)
{
    if (!made)
        snprintf(out, size, "made at the first start");
    else if (password[0] == '\0')
        snprintf(out, size, "the one you set");
    else
        snprintf(out, size, "%s", password);
}

#endif // TWEAKS_SYNCTHING_PAGE_H__
