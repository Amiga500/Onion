#ifndef THEME_STORE_CATALOG_H__
#define THEME_STORE_CATALOG_H__

// The list of themes (themes.json of the RedOnion-themes repository, made by
// its tools/make_index.py), what the card has of it, search and sorting.
// Categories, search and sorting by robcodedev.

#include <ctype.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

#include <cjson/cJSON.h>

#define THEMES_MAX 1000
#define THEME_MAX_MB 200 // a theme larger than this is a mistake in the list

enum { TAG_FEATURED = 1,
       TAG_ANIMATED = 2,
       TAG_MUSIC = 4,
       TAG_ICONS = 8,
       TAG_REMIXED = 16 };
typedef enum { NOT_INSTALLED,
               INSTALLED,
               UPDATE,
               IN_USE } ThemeState;

typedef struct {
    // in the list's own memory
    const char *file, *author, *updated, *about, *preview, *small, *sha, *preview_sha, *small_sha;
    const cJSON *folders;
    char name[128]; // without " by author"
    int size, tags, needs; // needs: the Open MainUI it is made for, 200 for 2.0
    ThemeState state;
    bool newer; // than the one on the card, in use or not
    bool ours;  // it came from here: it may be removed
} StoreTheme;

typedef struct {
    cJSON *root;
    StoreTheme *all;
    int count;
} Catalog;

typedef enum { CAT_ALL,
               CAT_FEATURED,
               CAT_ANIMATED,
               CAT_MUSIC,
               CAT_ICONS,
               CAT_REMIXED,
               CAT_INSTALLED,
               CAT_COUNT } Category;
static const char *const category_names[CAT_COUNT] = {"All", "Featured", "Animated", "Music", "Icons", "Remixed", "Downloaded"};
static const int category_tags[CAT_COUNT] = {0, TAG_FEATURED, TAG_ANIMATED, TAG_MUSIC, TAG_ICONS, TAG_REMIXED, 0};

typedef enum { SORT_NEWEST,
               SORT_NAME,
               SORT_AUTHOR,
               SORT_SIZE,
               SORT_COUNT } SortBy;
static const char *const sort_names[SORT_COUNT] = {"Newest first", "Name", "Author", "Smallest first"};

// ---- Reading ----

// A name that goes in a path as it is: the same rule as make_index.py's. The
// list decides what is written and removed on the card, so nothing in it is
// taken on trust.
static bool name_good(const char *s)
{
    size_t n = s ? strlen(s) : 0;
    if (n == 0 || n > 124 || s[0] == '.' || s[0] == ' ' || s[n - 1] == ' ' || s[n - 1] == '.')
        return false;
    for (const unsigned char *p = (const unsigned char *)s; *p; p++)
        if (*p < 32 || *p == 127 || strchr("/\\:*?\"<>|`$", *p))
            return false;
    return true;
}

// "<folder>/<name><ending>", as the list writes its files
static bool path_good(const char *s, const char *folder, const char *const *endings)
{
    size_t n = strlen(folder);
    if (!s || strncmp(s, folder, n) != 0 || !name_good(s + n))
        return false;
    for (; *endings; endings++) {
        size_t e = strlen(*endings), l = strlen(s + n);
        if (l > e && !strcmp(s + n + l - e, *endings))
            return true;
    }
    return false;
}

static const char *text_of(const cJSON *o, const char *key)
{
    const char *s = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(o, key));
    return s ? s : "";
}

static bool sum_good(const char *s) { return strlen(s) == 64 && strspn(s, "0123456789abcdef") == 64; }

static bool theme_read(const cJSON *o, StoreTheme *t)
{
    static const char *const zip[] = {".zip", NULL}, *const picture[] = {".png", ".jpg", NULL};
    memset(t, 0, sizeof(*t));
    t->file = text_of(o, "file");
    t->sha = text_of(o, "sha256");
    const cJSON *size = cJSON_GetObjectItemCaseSensitive(o, "size");
    t->folders = cJSON_GetObjectItemCaseSensitive(o, "folders");
    if (!path_good(t->file, "themes/", zip) || !sum_good(t->sha) ||
        !cJSON_IsNumber(size) || size->valuedouble < 1 || size->valuedouble > THEME_MAX_MB * 1048576.0 ||
        !cJSON_IsArray(t->folders) || cJSON_GetArraySize(t->folders) < 1)
        return false;
    const cJSON *f;
    cJSON_ArrayForEach(f, t->folders) if (!name_good(cJSON_GetStringValue(f))) return false;
    t->size = (int)size->valuedouble;
    t->author = text_of(o, "author");
    t->updated = text_of(o, "updated");
    t->about = text_of(o, "description");
    t->preview = text_of(o, "preview");
    t->preview_sha = text_of(o, "preview_sha256");
    if (!path_good(t->preview, "previews/", picture) || !sum_good(t->preview_sha))
        t->preview = "";
    t->small = text_of(o, "small");
    t->small_sha = text_of(o, "small_sha256");
    if (!path_good(t->small, "small/", picture) || !sum_good(t->small_sha)) {
        t->small = t->preview;
        t->small_sha = t->preview_sha;
    }
    const cJSON *needs = cJSON_GetObjectItemCaseSensitive(o, "needs");
    t->needs = cJSON_IsNumber(needs) ? needs->valueint : 0;
    static const struct {
        const char *word;
        int tag;
    } tags[] = {{"featured", TAG_FEATURED}, {"animated", TAG_ANIMATED}, {"music", TAG_MUSIC}, {"icons", TAG_ICONS}, {"remixed", TAG_REMIXED}};
    cJSON_ArrayForEach(f, cJSON_GetObjectItemCaseSensitive(o, "tags")) for (int i = 0; i < 5; i++) if (cJSON_IsString(f) && !strcmp(f->valuestring, tags[i].word))
        t->tags |= tags[i].tag;
    snprintf(t->name, sizeof(t->name), "%s", t->file + strlen("themes/"));
    t->name[strlen(t->name) - 4] = 0;
    size_t n = strlen(t->name), a = strlen(t->author);
    if (a && n > a + 4 && !strcmp(t->name + n - a, t->author) && !strncmp(t->name + n - a - 4, " by ", 4))
        t->name[n - a - 4] = 0;
    return true;
}

static void catalog_free(Catalog *l)
{
    cJSON_Delete(l->root);
    free(l->all);
    *l = (Catalog){0};
}

// false: not a list, and *l is as it was. An entry that is not as it should
// be is left out, the others stay.
static bool catalog_read(Catalog *l, const char *text)
{
    cJSON *root = text ? cJSON_Parse(text) : NULL;
    const cJSON *themes = cJSON_GetObjectItemCaseSensitive(root, "themes"), *o;
    int n = cJSON_IsArray(themes) ? cJSON_GetArraySize(themes) : -1;
    StoreTheme *all = n >= 0 ? calloc((n < THEMES_MAX ? n : THEMES_MAX) + 1, sizeof(*all)) : NULL;
    if (!all) {
        cJSON_Delete(root);
        return false;
    }
    int count = 0;
    cJSON_ArrayForEach(o, themes)
    {
        if (count < THEMES_MAX && theme_read(o, &all[count]))
            count++;
    }
    catalog_free(l);
    *l = (Catalog){root, all, count};
    return true;
}

// ---- What the card has ----

// "<themes>/<archive>.zip"
static void theme_archive(const StoreTheme *t, const char *themes, char *out, size_t size)
{
    snprintf(out, size, "%s/%s", themes, t->file + strlen("themes/"));
}

// Beside it, the sum of what was downloaded: "<themes>/.store/<archive>.zip.sum"
static void theme_record(const StoreTheme *t, const char *themes, char *out, size_t size)
{
    snprintf(out, size, "%s/.store/%s.sum", themes, t->file + strlen("themes/"));
}

static bool there(const char *path)
{
    struct stat st;
    return stat(path, &st) == 0;
}

// The folder's name of the theme in the settings, whose path ends with "/"
static void theme_nameOf(const char *path, char *out, size_t size)
{
    size_t end = strlen(path);
    while (end > 0 && path[end - 1] == '/')
        end--;
    size_t start = end;
    while (start > 0 && path[start - 1] != '/')
        start--;
    snprintf(out, size, "%.*s", (int)(end - start), path + start);
}

static void theme_look(StoreTheme *t, const char *themes, const char *in_use)
{
    char path[512], sum[65] = "";
    theme_archive(t, themes, path, sizeof(path));
    bool archive = there(path), all = true, used = false;
    const cJSON *f;
    cJSON_ArrayForEach(f, t->folders)
    {
        snprintf(path, sizeof(path), "%s/%s/config.json", themes, f->valuestring);
        const bool here = there(path);
        all &= here;
        used |= here && in_use && !strcasecmp(f->valuestring, in_use);
    }
    theme_record(t, themes, path, sizeof(path));
    FILE *fp = fopen(path, "r");
    if (fp) {
        if (!fgets(sum, sizeof(sum), fp))
            sum[0] = 0;
        fclose(fp);
    }
    const bool have = archive || all || used;
    t->ours = have && sum[0];
    t->newer = t->ours && strcmp(sum, t->sha) != 0;
    t->state = !have ? NOT_INSTALLED : used ? IN_USE : t->newer ? UPDATE : INSTALLED;
}

static void catalog_look(Catalog *l, const char *themes, const char *in_use)
{
    for (int i = 0; i < l->count; i++)
        theme_look(&l->all[i], themes, in_use);
}

// ---- Choosing ----

static bool in_category(const StoreTheme *t, Category c)
{
    return c == CAT_ALL || (c == CAT_INSTALLED ? t->state != NOT_INSTALLED : (t->tags & category_tags[c]) != 0);
}

// A category with nothing in it is not shown; All and Installed always are
static bool category_shown(const Catalog *l, Category c)
{
    if (c == CAT_ALL || c == CAT_INSTALLED)
        return true;
    for (int i = 0; i < l->count; i++)
        if (in_category(&l->all[i], c))
            return true;
    return false;
}

// Every word of the search is somewhere in the name or the author, or starts
// one of the tags, whatever the case and the order.
static bool matches(const StoreTheme *t, const char *query)
{
    char q[64], *rest = NULL;
    snprintf(q, sizeof(q), "%s", query);
    for (char *w = strtok_r(q, " ", &rest); w; w = strtok_r(NULL, " ", &rest)) {
        bool found = strcasestr(t->name, w) || strcasestr(t->author, w);
        for (int i = CAT_FEATURED; i <= CAT_REMIXED; i++)
            found |= (t->tags & category_tags[i]) && !strncasecmp(category_names[i], w, strlen(w));
        if (!found)
            return false;
    }
    return true;
}

static const StoreTheme *sort_list;
static SortBy sort_by;
static int by_choice(const void *a, const void *b)
{
    const StoreTheme *x = &sort_list[*(const int *)a], *y = &sort_list[*(const int *)b];
    int r = sort_by == SORT_NEWEST ? strcmp(y->updated, x->updated) : sort_by == SORT_AUTHOR ? strcasecmp(x->author, y->author)
                                                                  : sort_by == SORT_SIZE     ? (x->size > y->size) - (x->size < y->size)
                                                                                             : 0;
    return r ? r : strcasecmp(x->name, y->name);
}

static int choose(const Catalog *l, Category c, const char *query, SortBy by, int *out)
{
    int n = 0;
    for (int i = 0; i < l->count; i++)
        if (in_category(&l->all[i], c) && matches(&l->all[i], query))
            out[n++] = i;
    sort_list = l->all;
    sort_by = by;
    qsort(out, n, sizeof(*out), by_choice);
    return n;
}

#endif // THEME_STORE_CATALOG_H__
