/*
 * themeSettingsIcons: the Settings icons a theme lacks, made to match its own
 * (theme/settings_icons.h), for Open MainUI's Settings page.
 *
 * Usage: themeSettingsIcons [THEME_DIR [STOCK_SKIN [OVERRIDE_SKIN]]]
 *   THEME_DIR      the theme being applied (its pictures in THEME_DIR/skin)
 *   STOCK_SKIN     the built-in pictures (default /mnt/SDCARD/miyoo/app/skin)
 *   OVERRIDE_SKIN  the profile's theme overrides, read by Open MainUI before
 *                  the theme's own files (default
 *                  /mnt/SDCARD/Saves/CurrentProfile/theme/skin)
 *   Without THEME_DIR it only removes the icons it made before.
 *
 * The theme itself is never changed: the icons go into the overrides, listed
 * in OVERRIDE_SKIN/.settings_icons_files, and only the files listed there are
 * ever removed (at the next run, before the new theme's are made). An
 * override already there (the user's own, or an accent colour copy) is never
 * replaced, and counts as one of the theme's own icons.
 *
 * An icon is borrowed when the theme has none (Open MainUI shows the built-in
 * white one) or has the built-in one copied in. With at least one borrowed and
 * one of the theme's own, every borrowed icon is tinted to the colour the
 * theme's own share and fitted to their size and place. Written through a
 * temporary file and a rename: a power cut leaves the old file or the new
 * one, never half a picture.
 */

#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define STBI_ONLY_PNG
#define STB_IMAGE_IMPLEMENTATION
#include "../pngresize/stb_image.h"

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "../pngresize/stb_image_write.h"

#include "theme/settings_icons.h"

#define DEFAULT_STOCK_SKIN "/mnt/SDCARD/miyoo/app/skin"
#define DEFAULT_OVERRIDE_SKIN "/mnt/SDCARD/Saves/CurrentProfile/theme/skin"
#define LIST_NAME ".settings_icons_files"

// Open MainUI's Settings icons (src/menus/stock_settings.c), each once
static const char *const ICONS[] = {
    "icon-Shutdown.png", "icon-brightness-48.png", "icon-setting-wifi.png",
    "color.png",         "icon-theme.png",         "fixit.png",
    "icon-language-48.png", "sound-icon.png",      "icon-device-info-48.png"};
#define ICON_COUNT ((int)(sizeof(ICONS) / sizeof(ICONS[0])))

static bool exists(const char *path)
{
    struct stat st;
    return stat(path, &st) == 0 && S_ISREG(st.st_mode);
}

static bool join(char *out, size_t size, const char *dir, const char *name)
{
    size_t len = strlen(dir);
    const char *sep = len && dir[len - 1] == '/' ? "" : "/";
    int n = snprintf(out, size, "%s%s%s", dir, sep, name);
    return n > 0 && (size_t)n < size;
}

static bool is_icon(const char *name)
{
    for (int i = 0; i < ICON_COUNT; i++)
        if (strcmp(name, ICONS[i]) == 0)
            return true;
    return false;
}

static SiImage load(const char *path)
{
    SiImage im = {0, 0, NULL};
    int w, h, n;
    uint8_t *px = stbi_load(path, &w, &h, &n, 4);
    if (px == NULL)
        return im;
    if (w <= 0 || h <= 0 || w > 4096 || h > 4096) {
        stbi_image_free(px);
        return im;
    }
    im.w = w;
    im.h = h;
    im.px = px; // malloc'd by stb (STBI_MALLOC): si_free frees it
    return im;
}

// Same bytes (settings icons are a few KiB; over 1 MiB is not compared).
static bool same_file(const char *a, const char *b)
{
    FILE *fa = fopen(a, "rb"), *fb = fopen(b, "rb");
    bool same = fa && fb;
    char ba[4096], bb[4096];
    size_t total = 0;
    while (same) {
        size_t na = fread(ba, 1, sizeof ba, fa), nb = fread(bb, 1, sizeof bb, fb);
        total += na;
        if (na != nb || memcmp(ba, bb, na) != 0 || total > 1024u * 1024u)
            same = false;
        else if (na < sizeof ba)
            break;
    }
    if (fa)
        fclose(fa);
    if (fb)
        fclose(fb);
    return same;
}

static bool sync_file(const char *path)
{
    FILE *fp = fopen(path, "rb");
    if (fp == NULL)
        return false;
    bool ok = fsync(fileno(fp)) == 0 || errno == EINVAL;
    fclose(fp);
    return ok;
}

// A file written whole or not at all: a temporary file, flushed, renamed.
static bool write_png(const char *path, const SiImage *im)
{
    char tmp[PATH_MAX];
    if (snprintf(tmp, sizeof tmp, "%s.tmp", path) >= (int)sizeof tmp)
        return false;
    if (!stbi_write_png(tmp, im->w, im->h, 4, im->px, im->w * 4) || !sync_file(tmp) ||
        rename(tmp, path) != 0) {
        remove(tmp);
        return false;
    }
    return true;
}

static bool write_list(const char *path, const bool *make)
{
    char tmp[PATH_MAX];
    if (snprintf(tmp, sizeof tmp, "%s.tmp", path) >= (int)sizeof tmp)
        return false;
    FILE *fp = fopen(tmp, "w");
    if (fp == NULL)
        return false;
    for (int i = 0; i < ICON_COUNT; i++)
        if (make[i])
            fprintf(fp, "%s\n", ICONS[i]);
    bool ok = fflush(fp) == 0 && fsync(fileno(fp)) == 0;
    ok = fclose(fp) == 0 && ok;
    if (!ok || rename(tmp, path) != 0) {
        remove(tmp);
        return false;
    }
    return true;
}

// The icons made before go, and their list: only names of ours, only in the
// overrides folder.
static void remove_previous(const char *override_skin, const char *list)
{
    FILE *fp = fopen(list, "r");
    if (fp != NULL) {
        char line[256], path[PATH_MAX];
        while (fgets(line, sizeof line, fp) != NULL) {
            line[strcspn(line, "\r\n")] = '\0';
            if (is_icon(line) && join(path, sizeof path, override_skin, line))
                remove(path);
        }
        fclose(fp);
    }
    remove(list);
}

static bool make_dirs(const char *dir)
{
    char path[PATH_MAX];
    if (snprintf(path, sizeof path, "%s", dir) >= (int)sizeof path)
        return false;
    for (char *p = path + 1; *p; p++) {
        if (*p == '/') {
            *p = '\0';
            mkdir(path, 0777);
            *p = '/';
        }
    }
    return mkdir(path, 0777) == 0 || errno == EEXIST;
}

int main(int argc, char *argv[])
{
    const char *theme_dir = argc > 1 ? argv[1] : NULL;
    const char *stock_skin = argc > 2 ? argv[2] : DEFAULT_STOCK_SKIN;
    const char *override_skin = argc > 3 ? argv[3] : DEFAULT_OVERRIDE_SKIN;
    char list[PATH_MAX], theme_skin[PATH_MAX];

    if (!join(list, sizeof list, override_skin, LIST_NAME))
        return 1;
    remove_previous(override_skin, list);
    if (theme_dir == NULL || !join(theme_skin, sizeof theme_skin, theme_dir, "skin"))
        return 0;

    // The built-in theme: its icons are the stock ones
    char real_theme[PATH_MAX], real_stock[PATH_MAX];
    if (realpath(theme_skin, real_theme) && realpath(stock_skin, real_stock) &&
        strcmp(real_theme, real_stock) == 0)
        return 0;

    SiImage shown[ICON_COUNT];
    bool borrowed[ICON_COUNT], make[ICON_COUNT];
    const SiImage *own[ICON_COUNT];
    int n_own = 0, n_borrowed = 0;

    for (int i = 0; i < ICON_COUNT; i++) {
        char ov[PATH_MAX], th[PATH_MAX], st[PATH_MAX];
        shown[i] = (SiImage){0, 0, NULL};
        borrowed[i] = make[i] = false;
        if (!join(ov, sizeof ov, override_skin, ICONS[i]) ||
            !join(th, sizeof th, theme_skin, ICONS[i]) ||
            !join(st, sizeof st, stock_skin, ICONS[i]))
            continue;
        if (exists(ov)) {
            shown[i] = load(ov); // the user's own (or an accent copy)
        }
        else if (exists(th) && !same_file(th, st)) {
            shown[i] = load(th);
            SiImage stock = load(st);
            borrowed[i] = si_samePixels(&shown[i], &stock);
            si_free(&stock);
            if (borrowed[i]) {
                si_free(&shown[i]);
                shown[i] = load(st);
            }
        }
        else {
            shown[i] = load(st); // missing, or the stock file copied in
            borrowed[i] = true;
        }
        if (!si_valid(&shown[i])) {
            borrowed[i] = false;
            continue;
        }
        if (borrowed[i])
            n_borrowed++;
        else
            own[n_own++] = &shown[i];
    }

    int made = 0;
    if (n_own > 0 && n_borrowed > 0) {
        char bg_path[PATH_MAX];
        SiImage background = {0, 0, NULL};
        if (join(bg_path, sizeof bg_path, override_skin, "background.png") && exists(bg_path))
            background = load(bg_path);
        else if (join(bg_path, sizeof bg_path, theme_skin, "background.png"))
            background = load(bg_path);

        uint8_t colour[3];
        bool tinted = si_colourFor(own, n_own, &background, colour);
        si_free(&background);
        SiLayout layout = {0, 0, 0, 0, 0};
        bool fitted = si_layout(own, n_own, &layout);

        SiImage result[ICON_COUNT];
        for (int i = 0; i < ICON_COUNT; i++) {
            result[i] = (SiImage){0, 0, NULL};
            if (!borrowed[i])
                continue;
            if (tinted)
                si_tint(&shown[i], colour);
            if (fitted)
                result[i] = si_fit(&shown[i], &layout);
            make[i] = si_valid(&result[i]) || tinted;
        }

        // The list first: a power cut while writing leaves names of files
        // that may not be there (removed at the next run anyway), never a
        // file of ours taken for the user's.
        if (make_dirs(override_skin) && write_list(list, make)) {
            for (int i = 0; i < ICON_COUNT; i++) {
                char ov[PATH_MAX];
                if (!make[i] || !join(ov, sizeof ov, override_skin, ICONS[i]))
                    continue;
                const SiImage *out = si_valid(&result[i]) ? &result[i] : &shown[i];
                if (write_png(ov, out))
                    made++;
            }
        }
        for (int i = 0; i < ICON_COUNT; i++)
            si_free(&result[i]);
        printf("themeSettingsIcons: %d made (%d own, %d borrowed, colour %s)\n", made, n_own,
               n_borrowed, tinted ? "theme's" : "white");
    }

    for (int i = 0; i < ICON_COUNT; i++)
        si_free(&shown[i]);
    return 0;
}
