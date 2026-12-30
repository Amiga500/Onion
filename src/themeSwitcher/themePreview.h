#ifndef THEME_SWITCHER_THEME_PREVIEW_H__
#define THEME_SWITCHER_THEME_PREVIEW_H__

#include <dirent.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

#include "utils/file.h"
#include "utils/str.h"

/**
 * A compact theme is left on the card as an archive (.zip/.7z/.rar); the Themes
 * app extracts only a lightweight preview into Themes/.previews/<name>/ and
 * writes a `source` file naming the archive it came from. The preview is a
 * stand-in for the archive: the theme can only be loaded while that archive
 * still exists.
 *
 * If the archive is deleted (e.g. from the web file manager, which does not
 * touch the hidden .previews cache), the preview is left orphaned. Listing it
 * would show a theme that fails to load, so callers use this to skip it.
 *
 * Returns true only when preview_dir is a directory holding a `source` file
 * whose archive path still exists on disk. The read is bounded.
 */
static inline bool themePreview_hasArchive(const char *preview_dir)
{
    if (preview_dir == NULL || !is_dir(preview_dir))
        return false;

    char source_path[STR_MAX * 2];
    snprintf(source_path, sizeof(source_path), "%s/source", preview_dir);
    if (!is_file(source_path))
        return false;

    FILE *fp = fopen(source_path, "r");
    if (fp == NULL)
        return false;

    char archive_path[STR_MAX * 2];
    if (fgets(archive_path, sizeof(archive_path), fp) == NULL) {
        fclose(fp);
        return false;
    }
    fclose(fp);

    archive_path[strcspn(archive_path, "\r\n")] = '\0';
    if (archive_path[0] == '\0')
        return false;

    return is_file(archive_path);
}

// The first line of a file, without its line end. False when there is none.
static inline bool themePreview_line(const char *path, char *out, size_t size)
{
    FILE *fp = fopen(path, "r");
    if (fp == NULL)
        return false;
    bool read = fgets(out, size, fp) != NULL;
    fclose(fp);
    if (read)
        out[strcspn(out, "\r\n")] = '\0';
    return read && out[0] != '\0';
}

/**
 * True when themes_extract_previews.sh would find nothing to do for this
 * archive: its size and time are those in .archives/<archive>.stat, and each
 * theme of <archive>.themes has its preview (from this archive) or is
 * installed. The same checks as the script's archive_cache_valid.
 */
static inline bool themePreview_archiveCurrent(const char *themes_dir, const char *archive)
{
    char path[STR_MAX * 4], archive_path[STR_MAX * 3], now[64], line[STR_MAX * 3];
    struct stat st;

    snprintf(archive_path, sizeof(archive_path), "%s/%s", themes_dir, archive);
    if (stat(archive_path, &st) != 0)
        return false;
    snprintf(now, sizeof(now), "%lld:%lld", (long long)st.st_size, (long long)st.st_mtime);
    snprintf(path, sizeof(path), "%s/.previews/.archives/%s.stat", themes_dir, archive);
    if (!themePreview_line(path, line, sizeof(line)) || strcmp(line, now) != 0)
        return false;

    snprintf(path, sizeof(path), "%s/.previews/.archives/%s.themes", themes_dir, archive);
    FILE *fp = fopen(path, "r");
    if (fp == NULL)
        return false;
    bool current = true;
    char name[STR_MAX * 2];
    while (current && fgets(name, sizeof(name), fp) != NULL) {
        name[strcspn(name, "\r\n")] = '\0';
        if (name[0] == '\0')
            continue;
        snprintf(path, sizeof(path), "%s/.previews/%s/config.json", themes_dir, name);
        if (is_file(path)) {
            snprintf(path, sizeof(path), "%s/.previews/%s/source", themes_dir, name);
            if (themePreview_line(path, line, sizeof(line)) && strcmp(line, archive_path) == 0)
                continue;
        }
        snprintf(path, sizeof(path), "%s/%s/config.json", themes_dir, name);
        current = is_file(path);
    }
    fclose(fp);
    return current;
}

/**
 * True when no archive in Themes/ is new or changed. The script starts five
 * programs or more for each archive, only to find that: on the console most of
 * the time to open Themes. False sends it to work, as when in doubt.
 */
static inline bool themePreview_allCurrent(const char *themes_dir)
{
    DIR *dp = opendir(themes_dir);
    if (dp == NULL)
        return false;
    bool current = true;
    struct dirent *ep;
    while (current && (ep = readdir(dp)) != NULL) {
        const char *ext = strrchr(ep->d_name, '.');
        if (ep->d_name[0] == '.' || ext == NULL ||
            (strcmp(ext, ".zip") != 0 && strcmp(ext, ".7z") != 0 && strcmp(ext, ".rar") != 0))
            continue;
        char path[STR_MAX * 3];
        snprintf(path, sizeof(path), "%s/%s", themes_dir, ep->d_name);
        if (is_file(path))
            current = themePreview_archiveCurrent(themes_dir, ep->d_name);
    }
    closedir(dp);
    return current;
}

#endif // THEME_SWITCHER_THEME_PREVIEW_H__
