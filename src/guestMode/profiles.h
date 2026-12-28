#ifndef GUEST_MODE_PROFILES_H__
#define GUEST_MODE_PROFILES_H__

// Who is on the card, for the page. Nothing is changed here but the names:
// the change of profile is script/profile_switch.sh.

#include <dirent.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

#define PR_PATH 512
#define PR_NAME 48 // bytes

static const char *pr_root = "/mnt/SDCARD";

typedef struct {
    bool there, playing;
    int saves, favorites;
    char name[PR_NAME], theme[128];
} Profile;

static inline bool pr_dir(const char *path)
{
    struct stat st;
    return stat(path, &st) == 0 && S_ISDIR(st.st_mode);
}

static inline char *pr_path(char *out, const char *rel)
{
    snprintf(out, PR_PATH, "%s/%s", pr_root, rel);
    return out;
}

// A change or a new Guest cut short by a power cut: what profile_switch.sh's
// repair() looks for. Asked before starting the script, which takes a quarter
// of a second also when there is nothing to do.
static inline bool pr_cut_short(void)
{
    char path[PR_PATH];
    return access(pr_path(path, "Saves/.profileSwitch"), F_OK) == 0 ||
           !pr_dir(pr_path(path, "Saves/CurrentProfile")) ||
           pr_dir(pr_path(path, "Saves/GuestProfile.new"));
}

// Saved games in dir: not the clock's files, nor copies and leftovers
static inline int pr_count_saves(const char *dir, int depth)
{
    char path[PR_PATH];
    int n = 0;
    DIR *d = opendir(dir);
    if (!d)
        return 0;
    struct dirent *e;
    while ((e = readdir(d))) {
        if (e->d_name[0] == '.' || snprintf(path, sizeof(path), "%s/%s", dir, e->d_name) >= (int)sizeof(path))
            continue;
        if (e->d_type == DT_DIR || (e->d_type == DT_UNKNOWN && pr_dir(path))) {
            n += depth < 4 ? pr_count_saves(path, depth + 1) : 0;
            continue;
        }
        const char *dot = strrchr(e->d_name, '.');
        n += dot && strcasecmp(dot, ".rtc") != 0 && strcasecmp(dot, ".txt") != 0 && strcasecmp(dot, ".bak") != 0 && strcasecmp(dot, ".tmp") != 0;
    }
    closedir(d);
    return n;
}

// One game a line
static inline int pr_count_lines(const char *path)
{
    char s[1024];
    int n = 0;
    bool start = true;
    FILE *f = fopen(path, "r");
    if (!f)
        return 0;
    while (fgets(s, sizeof(s), f)) {
        n += start && strchr(s, '{') != NULL;
        start = strchr(s, '\n') != NULL;
    }
    fclose(f);
    return n;
}

// The first line of a file, without its end. false: none
static inline bool pr_line(const char *path, char *out, size_t size)
{
    FILE *f = fopen(path, "r");
    bool ok = f && fgets(out, size, f);
    if (f)
        fclose(f);
    if (!ok)
        out[0] = 0;
    out[strcspn(out, "\r\n")] = 0;
    return out[0] != 0;
}

// "theme" in system.json, a plain path
static inline void pr_system_theme(char *out, size_t size)
{
    char path[PR_PATH], s[4096];
    out[0] = 0;
    FILE *f = fopen(pr_path(path, "system.json"), "r");
    if (!f)
        return;
    size_t n = fread(s, 1, sizeof(s) - 1, f);
    fclose(f);
    s[n] = 0;
    char *p = strstr(s, "\"theme\"");
    p = p ? strchr(p + 7, ':') : NULL;
    p = p ? strchr(p, '"') : NULL;
    if (p)
        snprintf(out, size, "%.*s", (int)strcspn(p + 1, "\""), p + 1);
}

// /mnt/SDCARD/Themes/Name/ -> Name
static inline void pr_theme_name(char *path)
{
    size_t n = strlen(path);
    while (n && path[n - 1] == '/')
        path[--n] = 0;
    char *slash = strrchr(path, '/');
    if (slash)
        memmove(path, slash + 1, strlen(slash));
    if (strcmp(path, ".") == 0)
        path[0] = 0;
}

static inline const char *pr_name_file(int who) { return who ? ".tmp_update/config/.guestName" : ".tmp_update/config/.mainName"; }

static inline void pr_read_name(int who, char *out)
{
    char path[PR_PATH];
    if (!pr_line(pr_path(path, pr_name_file(who)), out, PR_NAME))
        strcpy(out, who ? "Guest" : "Main");
}

// Empty, or the usual one: no file
static inline bool pr_write_name(int who, const char *name)
{
    char path[PR_PATH], tmp[PR_PATH + 8];
    pr_path(path, pr_name_file(who));
    if (!*name || strcmp(name, who ? "Guest" : "Main") == 0)
        return unlink(path) == 0 || access(path, F_OK) != 0;
    snprintf(tmp, sizeof(tmp), "%s.tmp", path);
    FILE *f = fopen(tmp, "w");
    if (!f)
        return false;
    bool ok = fprintf(f, "%s\n", name) > 0;
    ok = fflush(f) == 0 && fsync(fileno(f)) == 0 && ok;
    ok = fclose(f) == 0 && ok;
    if (ok && rename(tmp, path) == 0)
        return true;
    unlink(tmp);
    return false;
}

// who: 0 the main profile, 1 the Guest. Saves/MainProfile is there only
// while the Guest plays, and decides, as in Kids Mode and the Backup.
static inline void pr_read(int who, Profile *p)
{
    char path[PR_PATH], rel[96];
    bool guest_plays = pr_dir(pr_path(path, "Saves/MainProfile"));
    memset(p, 0, sizeof(*p));
    p->playing = guest_plays == (who == 1);
    const char *dir = p->playing ? "CurrentProfile" : who ? "GuestProfile" : "MainProfile";
    snprintf(rel, sizeof(rel), "Saves/%s", dir);
    p->there = pr_dir(pr_path(path, rel));
    pr_read_name(who, p->name);
    if (!p->there)
        return;
    snprintf(rel, sizeof(rel), "Saves/%s/saves", dir);
    p->saves = pr_count_saves(pr_path(path, rel), 0);
    snprintf(rel, sizeof(rel), "Saves/%s/lists/favourite.json", dir);
    p->favorites = pr_count_lines(pr_path(path, p->playing ? "Roms/favourite.json" : rel));
    snprintf(rel, sizeof(rel), "Saves/%s/theme/currentTheme", dir);
    if (p->playing)
        pr_system_theme(p->theme, sizeof(p->theme));
    else
        pr_line(pr_path(path, rel), p->theme, sizeof(p->theme));
    pr_theme_name(p->theme);
}

#endif // GUEST_MODE_PROFILES_H__
