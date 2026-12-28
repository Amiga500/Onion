#ifndef BACKUP_PAGE_BACKUPS_H__
#define BACKUP_PAGE_BACKUPS_H__

// What the first page says of the backups on the card: their names are
// those launch.sh gives, RedOnion_backup_<date>_<time><what>.zip.

#include <dirent.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

#define BK_PREFIX "RedOnion_backup_"

typedef struct {
    int n;
    int64_t all, size; // bytes: of all, of the last one
    char last[256];    // its name, "" when none has a date
} Backups;

static inline bool bk_date(const char *name, int d[5])
{
    int used = 0;
    return strncmp(name, BK_PREFIX, sizeof(BK_PREFIX) - 1) == 0 && sscanf(name + sizeof(BK_PREFIX) - 1, "%4d-%2d-%2d_%2d-%2d-%*2d%n", d, d + 1, d + 2, d + 3, d + 4, &used) == 5 && used == 19 && d[1] >= 1 && d[1] <= 12;
}

static inline Backups bk_read(const char *dir)
{
    Backups b = {0};
    int d[5];
    struct dirent *e;
    DIR *f = opendir(dir);
    while (f && (e = readdir(f))) {
        const size_t len = strlen(e->d_name);
        char path[1024];
        struct stat st;
        if (strncmp(e->d_name, BK_PREFIX, sizeof(BK_PREFIX) - 1) != 0 || len < 4 || len >= sizeof(b.last) || strcmp(e->d_name + len - 4, ".zip") != 0)
            continue;
        snprintf(path, sizeof(path), "%s/%s", dir, e->d_name);
        if (stat(path, &st) != 0 || !S_ISREG(st.st_mode))
            continue;
        b.n++;
        b.all += st.st_size;
        if (bk_date(e->d_name, d) && strcmp(e->d_name, b.last) > 0) {
            strcpy(b.last, e->d_name);
            b.size = st.st_size;
        }
    }
    if (f)
        closedir(f);
    return b;
}

// "25 Dec 2026, 18:40"
static inline char *bk_when(const char *name, char *s, size_t room)
{
    static const char month[12][4] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
    int d[5];
    s[0] = 0;
    if (bk_date(name, d))
        snprintf(s, room, "%d %s %d, %02d:%02d", d[2], month[d[1] - 1], d[0], d[3], d[4]);
    return s;
}

static inline const char *bk_what(const char *name)
{
    static const char *const kind[][2] = {{"_only-saves", "Game saves"}, {"_only-save-states", "Save states"}, {"_only-settings", "Settings"}, {"_only-favorites", "Favorites and play time"}, {"_only-profiles", "Guest and Kids Mode"}, {"_partial", "Some of it"}};
    for (int i = 0; i < 6; i++) {
        const char *at = strstr(name, kind[i][0]);
        if (at && !strchr("-abcdefghijklmnopqrstuvwxyz", at[strlen(kind[i][0])]))
            return kind[i][1];
    }
    return "Everything";
}

static inline char *bk_size(int64_t bytes, char *s, size_t room)
{
    const double mb = bytes / 1048576.0;
    if (mb >= 1024)
        snprintf(s, room, mb < 10240 ? "%.1f GB" : "%.0f GB", mb / 1024);
    else if (mb >= 1)
        snprintf(s, room, "%.0f MB", mb);
    else
        snprintf(s, room, "%lld KB", (long long)(bytes + 1023) / 1024);
    return s;
}

#endif // BACKUP_PAGE_BACKUPS_H__
