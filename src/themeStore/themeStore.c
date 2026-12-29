// Get more themes: the themes of the RedOnion-themes repository, looked at
// and downloaded on the console. The Themes app opens it (X) and installs
// what it brings. Screens by robcodedev.
#define _GNU_SOURCE
#include <SDL/SDL.h>
#include <SDL/SDL_ttf.h>
#include <dirent.h>
#include <sys/statvfs.h>

#include "theme/render/canvas_app.h"

#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_STATIC
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STBI_NO_LINEAR
#define STBI_NO_STDIO
#define STBI_MAX_DIMENSIONS 4096
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wsign-compare"
#include "../pngresize/stb_image.h"
#pragma GCC diagnostic pop

#include "system/settings.h"
#include "utils/file.h"

#include "catalog.h"
#include "fetch.h"
#include "sha256.h"
#include "signed.h"
#include "view.h"

#ifndef THEMES_DIR
#define THEMES_DIR "/mnt/SDCARD/Themes"
#endif
// Hidden: neither the Themes app nor the menu looks in it
#define STORE_DIR THEMES_DIR "/.store"
#define LIST_FILE STORE_DIR "/themes.list"
#define PICTURES_DIR STORE_DIR "/pictures"
#define NEW_FILE STORE_DIR "/download"
#ifndef SHOW_FILE // the theme the Themes app opens on, when this one ends
#define SHOW_FILE "/tmp/theme_store_show"
#endif

typedef enum { BROWSE,
               DETAIL,
               FULL,
               SEARCH } Screen;

static struct {
    Screen screen;
    Category category;
    SortBy sort;
    char query[40], before[40];
    int count, selected, top_row, key_x, key_y;
} s;
static int shown[THEMES_MAX];
static Catalog list;
static Fetch pictures, list_fetch;
static const char *no_list; // why there is none, NULL: it is being read
static char in_use[STR_MAX];

// ---- Pictures ----

// Kept: what two screens show, the oldest goes first
enum { SIZE_THUMB,
       SIZE_SMALL,
       SIZE_BIG,
       SIZE_FULL,
       SIZES };
static const int size_w[SIZES] = {THUMB_W, SMALL_W, BIG_W, W}, size_h[SIZES] = {THUMB_H, SMALL_H, BIG_H, H};
#define KEPT 20
#define PICTURE_MAX (3 * 1024 * 1024) // make_index.py takes no larger one
static struct {
    Picture p;
    int theme, size;
    unsigned used;
} kept[KEPT];
static unsigned turn;
static uint8_t missing[THEMES_MAX]; // 1: the small one did not come, 2: the full one, 4: 1 is no picture

// By its sum: a picture that changes is another file
static void picture_file(const StoreTheme *t, bool full, char *out, size_t size)
{
    snprintf(out, size, PICTURES_DIR "/%s", full ? t->preview_sha : t->small_sha);
}

// Averages the pixels each new one covers
static uint32_t *scaled(const uint8_t *from, int fw, int fh, int w, int h)
{
    uint32_t *to = malloc((size_t)w * h * 4);
    for (int y = 0; to && y < h; y++)
        for (int x = 0; x < w; x++) {
            const int x0 = x * fw / w, y0 = y * fh / h;
            int x1 = (x + 1) * fw / w, y1 = (y + 1) * fh / h;
            unsigned r = 0, g = 0, b = 0;
            x1 += x1 == x0, y1 += y1 == y0;
            const unsigned n = (x1 - x0) * (y1 - y0);
            for (int yy = y0; yy < y1; yy++)
                for (const uint8_t *p = from + ((size_t)yy * fw + x0) * 3, *end = p + (x1 - x0) * 3; p < end; p += 3)
                    r += p[0], g += p[1], b += p[2];
            to[y * w + x] = r / n << 16 | g / n << 8 | b / n;
        }
    return to;
}

static const Picture *picture(int theme, int size, bool *none)
{
    const StoreTheme *t = &list.all[theme];
    const bool full = size == SIZE_FULL;
    int old = 0;
    *none = !*t->preview || (missing[theme] & (full ? 2 : 1));
    for (int i = 0; i < KEPT; i++) {
        if (kept[i].p.px && kept[i].theme == theme && kept[i].size == size) {
            kept[i].used = ++turn;
            return &kept[i].p;
        }
        if (kept[i].used < kept[old].used)
            old = i;
    }
    if (!*t->preview || missing[theme] & 4)
        return NULL;
    char path[512];
    int w, h, n;
    picture_file(t, full, path, sizeof(path));
    if (!there(path))
        return NULL;
    uint8_t *px = NULL;
    char hex[65] = "";
    FILE *fp = fopen(path, "rb");
    static uint8_t file[PICTURE_MAX];
    if (fp) {
        const size_t got = fread(file, 1, sizeof(file), fp);
        fclose(fp);
        sha256_of(file, got, hex);
        if (!strcmp(hex, full ? t->preview_sha : t->small_sha))
            px = stbi_load_from_memory(file, got, &w, &h, &n, 3);
    }
    if (!px) { // not the one of the list: not read again at every key
        unlink(path);
        missing[theme] |= full ? 2 : 5;
        *none = true;
        return NULL;
    }
    free(kept[old].p.px);
    kept[old].p = (Picture){size_w[size], size_h[size], scaled(px, w, h, size_w[size], size_h[size])};
    stbi_image_free(px);
    kept[old].theme = theme;
    kept[old].size = size;
    kept[old].used = ++turn;
    return kept[old].p.px ? &kept[old].p : NULL;
}

static const Picture *thumb(int theme, bool *none) { return picture(theme, SIZE_THUMB, none); }
static const Picture *small(int theme, bool *none) { return picture(theme, SIZE_SMALL, none); }

static void forget_pictures(void)
{
    for (int i = 0; i < KEPT; i++) {
        free(kept[i].p.px);
        kept[i].p.px = NULL;
        kept[i].used = 0;
    }
    memset(missing, 0, sizeof(missing));
}

static int asked[FETCH_MAX], asked_count;
static bool asked_full;

// The pictures of this screen that are not on the card yet, then the next
// page's: they are there when it is turned to.
static void ask_pictures(void)
{
    char to[FETCH_MAX][400];
    const char *from[FETCH_MAX], *where[FETCH_MAX];
    int n = 0;
    if (pictures.pid > 0 || offline || !s.count)
        return;
    asked_full = s.screen == FULL;
    int first = s.top_row * GRID_COLUMNS, last = first + 2 * GRID_PAGE;
    if (s.screen == SEARCH)
        first = 0, last = 4;
    if (s.screen == DETAIL || s.screen == FULL)
        first = s.selected, last = s.selected + 1;
    for (int i = first; i < last && i < s.count && n < FETCH_MAX; i++) {
        const StoreTheme *t = &list.all[shown[i]];
        if (!*t->preview || missing[shown[i]] & (asked_full ? 2 : 1))
            continue;
        picture_file(t, asked_full, to[n], sizeof(to[n]));
        if (there(to[n]))
            continue;
        from[n] = asked_full ? t->preview : t->small;
        where[n] = to[n];
        asked[n++] = shown[i];
    }
    asked_count = n;
    if (n && !fetch_start(&pictures, from, where, n, 120))
        for (int i = 0; i < n; i++)
            missing[asked[i]] |= asked_full ? 2 : 1;
}

// true: something new to show
static bool look_pictures(void)
{
    int new = 0;
    if (pictures.pid <= 0)
        return false;
    const int code = fetch_done(&pictures, &new);
    if (code >= 0) {
        for (int i = 0; i < asked_count; i++)
            if (!pictures.came[i])
                missing[asked[i]] |= asked_full ? 2 : 1;
        if (code == 5 || code == 6 || code == 7)
            offline = true;
    }
    return new || code > 0;
}

// Those of themes that changed or left the list
static void clean_pictures(void)
{
    DIR *d = opendir(PICTURES_DIR);
    struct dirent *e;
    while (d && (e = readdir(d))) {
        bool wanted = e->d_name[0] == '.';
        for (int i = 0; i < list.count && !wanted; i++)
            wanted = !strcmp(e->d_name, list.all[i].preview_sha) || !strcmp(e->d_name, list.all[i].small_sha);
        if (!wanted) {
            char path[512];
            snprintf(path, sizeof(path), PICTURES_DIR "/%s", e->d_name);
            unlink(path);
        }
    }
    if (d)
        closedir(d);
}

// ---- The list ----

static void refill(void)
{
    s.count = choose(&list, s.category, s.query, s.sort, shown);
    s.selected = s.top_row = 0;
}

static StoreTheme *current(void) { return s.count ? &list.all[shown[s.selected]] : NULL; }

static void follow(void)
{
    const int row = s.selected / GRID_COLUMNS;
    if (row < s.top_row)
        s.top_row = row;
    if (row >= s.top_row + GRID_ROWS)
        s.top_row = row - GRID_ROWS + 1;
}

static void select_file(const char *file)
{
    for (int i = 0; i < s.count; i++)
        if (!strcmp(list.all[shown[i]].file, file))
            s.selected = i;
    follow();
}

// new: just come, its signature is looked at. The one kept on the card was.
static bool read_list(const char *path, bool new)
{
    char *text = file_read(path), was[256] = "";
    if (current())
        snprintf(was, sizeof(was), "%s", current()->file);
    const bool good = (!new || signed_good(text)) && catalog_read(&list, signed_text(text));
    free(text);
    if (good) {
        fetch_stop(&pictures);
        forget_pictures();
        catalog_look(&list, THEMES_DIR, in_use);
        refill();
        select_file(was);
        clean_pictures();
    }
    return good;
}

static bool ask_list(void)
{
    const char *from = "themes.list", *to = LIST_FILE ".new";
    no_list = NULL;
    offline = false;
    if (fetch_start(&list_fetch, &from, &to, 1, 60))
        return true;
    no_list = "The download could not start.";
    return false;
}

// The list that was on the card is shown at once; the new one takes its place
// when it comes and is another one, but not under a theme that is open.
static bool look_list(void)
{
    static bool ready = false;
    int code;
    if (list_fetch.pid > 0 && (code = fetch_done(&list_fetch, NULL)) >= 0) {
        ready = code == 0;
        if (code) {
            no_list = fetch_why(code);
            offline = true;
            return true;
        }
    }
    if (!ready || s.screen != BROWSE)
        return false;
    ready = false;
    char *old = file_read(LIST_FILE), *new = file_read(LIST_FILE ".new");
    const bool same = old && new && !strcmp(old, new) && list.root;
    free(old);
    free(new);
    if (!same && !read_list(LIST_FILE ".new", true)) {
        no_list = "The list that came cannot be read. Try again later.";
        unlink(LIST_FILE ".new");
        return true;
    }
    if (same)
        unlink(LIST_FILE ".new");
    else
        rename(LIST_FILE ".new", LIST_FILE);
    return !same;
}

// ---- Drawing ----

static void draw_head(void) {}

static int free_mb(void)
{
    struct statvfs v;
    return statvfs(THEMES_DIR, &v) == 0 ? (int)((uint64_t)v.f_bavail * v.f_frsize / 1000000) : 0;
}

static void draw(void)
{
    bool none = false;
    battery = cui_batteryLevel();
    switch (s.screen) {
    case BROWSE:
        if (!list.root)
            no_list ? view_empty("No list of themes yet", no_list, true) : view_empty("Reading the list...", "One moment", false);
        else
            view_browse(&list, shown, s.count, s.selected, s.top_row, s.category, s.query, thumb);
        break;
    case SEARCH:
        view_search(&list, s.query, s.key_x, s.key_y, shown, s.count, small);
        break;
    case DETAIL: {
        const Picture *p = picture(shown[s.selected], SIZE_BIG, &none);
        view_detail(current(), p, none, s.selected, s.count, free_mb());
        break;
    }
    case FULL: {
        const Picture *p = picture(shown[s.selected], SIZE_FULL, &none);
        if (p)
            memcpy(page, p->px, sizeof(page));
        else {
            cui_rect(c, 0, 0, W, H, CUI_BG);
            cui_text(c, 320, 240, none ? "No picture" : "Loading...", 20, CUI_GREY, CUI_CENTER);
        }
        break;
    }
    }
    show();
}

// ---- Downloading and removing ----

static void failed(const char *why)
{
    draw();
    tell("Not downloaded", why);
}

// Read again from the card and summed: true when it is what the list says
static int check_file(const StoreTheme *t)
{
    Sha256 sum;
    char hex[65];
    static uint8_t block[256 * 1024];
    long done = 0;
    size_t n;
    FILE *fp = fopen(NEW_FILE, "rb");
    if (!fp)
        return 0;
    sha256_start(&sum);
    while ((n = fread(block, 1, sizeof(block), fp)) > 0) {
        sha256_add(&sum, block, n);
        done += n;
        view_download(t->name, "CHECKING", done, t->size, true);
        show();
        if (wait_key(0) == SW_BTN_B || quit) {
            fclose(fp);
            return -1;
        }
    }
    const bool whole = !ferror(fp);
    fclose(fp);
    sha256_end(&sum, hex);
    return whole && !strcmp(hex, t->sha);
}

// true: it is on the card
static bool download(StoreTheme *t)
{
    static Fetch f;
    char path[512], why[200];
    const char *from = t->file, *to = NEW_FILE;
    int code;
    // The archive, and then the theme taken out of it
    const int need = (int)(t->size / 1000000 * 2 + 10);
    if (free_mb() < need) {
        snprintf(why, sizeof(why), "The card is almost full: this theme needs %d MB free.", need);
        failed(why);
        return false;
    }
    fetch_stop(&pictures);
    unlink(NEW_FILE);
    if (!fetch_start(&f, &from, &to, 1, 0)) {
        failed(fetch_why(1));
        return false;
    }
    draw();
    dim();
    long was = -1;
    while ((code = fetch_done(&f, NULL)) < 0) {
        const long now = fetch_size(&f);
        if (now != was) {
            view_download(t->name, "DOWNLOADING", was = now, t->size, true);
            show();
        }
        const SDLKey k = wait_key(200);
        if (quit || k == SW_BTN_B || now > t->size) {
            fetch_stop(&f);
            if (now > t->size)
                failed("What came is not the theme of the list. Try again later.");
            return false;
        }
    }
    offline = code == 5 || code == 6 || code == 7;
    const int good = code ? 0 : check_file(t);
    if (code || good != 1) {
        unlink(NEW_FILE);
        if (good >= 0)
            failed(code ? fetch_why(code) : "What came is not the theme of the list. Try again later.");
        return false;
    }
    int fd = open(NEW_FILE, O_RDONLY);
    if (fd >= 0) {
        fsync(fd);
        close(fd);
    }
    theme_archive(t, THEMES_DIR, path, sizeof(path));
    if (rename(NEW_FILE, path) != 0) {
        unlink(NEW_FILE);
        failed(fetch_why(23));
        return false;
    }
    // After the theme itself: power gone in between leaves it without the
    // sum, only never "Update" for a theme that is not there
    theme_record(t, THEMES_DIR, path, sizeof(path));
    file_atomic_write(path, t->sha, strlen(t->sha));
    file_sync_dir(THEMES_DIR);
    theme_look(t, THEMES_DIR, in_use);
    return true;
}

// Only what came from here: the archive, its preview and what was taken out
static void remove_theme(StoreTheme *t)
{
    char path[512];
    const cJSON *f;
    theme_archive(t, THEMES_DIR, path, sizeof(path));
    unlink(path);
    cJSON_ArrayForEach(f, t->folders)
    {
        snprintf(path, sizeof(path), THEMES_DIR "/%s", f->valuestring);
        file_remove_recursive(path);
        snprintf(path, sizeof(path), THEMES_DIR "/.previews/%s", f->valuestring);
        file_remove_recursive(path);
    }
    theme_record(t, THEMES_DIR, path, sizeof(path));
    unlink(path);
    file_sync_dir(THEMES_DIR);
    theme_look(t, THEMES_DIR, in_use);
}

// ---- Keys ----

static void sort_menu(void)
{
    Choice l[SORT_COUNT] = {0};
    for (int i = 0; i < SORT_COUNT; i++) {
        l[i].label = sort_names[i];
        l[i].right = i == (int)s.sort ? "now" : NULL;
    }
    const int i = menu("Sort by", NULL, l, SORT_COUNT, s.sort);
    if (i >= 0) {
        s.sort = i;
        refill();
    }
}

static void turn_category(int by)
{
    do
        s.category = (s.category + by + CAT_COUNT) % CAT_COUNT;
    while (!category_shown(&list, s.category));
    refill();
}

// The Themes app opens on it, where A installs it
static bool use_theme(const StoreTheme *t)
{
    const char *folder = cJSON_GetStringValue(cJSON_GetArrayItem(t->folders, 0));
    return folder && file_atomic_write(SHOW_FILE, folder, strlen(folder));
}

// false: leaves
static bool press(SDLKey k)
{
    StoreTheme *t = current();
    if (k == SW_BTN_MENU)
        return false;
    switch (s.screen) {
    case BROWSE: {
        int to = s.selected;
        if (!list.root) {
            if (k == SW_BTN_A && no_list)
                ask_list();
            return k != SW_BTN_B;
        }
        if (k == SW_BTN_B) {
            if (!*s.query)
                return false;
            s.query[0] = 0; // first back to all of them
            refill();
        }
        else if (k == SW_BTN_L1 || k == SW_BTN_R1)
            turn_category(k == SW_BTN_R1 ? 1 : -1);
        else if (k == SW_BTN_X) {
            strcpy(s.before, s.query);
            s.screen = SEARCH;
            s.category = CAT_ALL;
            refill();
        }
        else if (k == SW_BTN_Y)
            sort_menu();
        else if (k == SW_BTN_A && t)
            s.screen = DETAIL;
        else {
            to += k == SW_BTN_RIGHT ? 1 : k == SW_BTN_LEFT ? -1
                                      : k == SW_BTN_DOWN   ? GRID_COLUMNS
                                      : k == SW_BTN_UP     ? -GRID_COLUMNS
                                      : k == SW_BTN_R2     ? GRID_PAGE
                                      : k == SW_BTN_L2     ? -GRID_PAGE
                                                           : 0;
            if (to >= s.count) // a shorter last row is still reached
                to = s.selected / GRID_COLUMNS < (s.count - 1) / GRID_COLUMNS ? s.count - 1 : s.selected;
            s.selected = to < 0 ? s.selected : to;
            follow();
        }
        break;
    }
    case DETAIL:
        if (k == SW_BTN_B)
            s.screen = BROWSE;
        else if (k == SW_BTN_X)
            s.screen = FULL;
        else if (k == SW_BTN_LEFT || k == SW_BTN_RIGHT) {
            s.selected += k == SW_BTN_RIGHT ? s.selected < s.count - 1 : -(s.selected > 0);
            follow();
        }
        else if (k == SW_BTN_Y && t->ours && t->state != IN_USE) {
            if (ask("Remove this theme?", "It can be downloaded again at any time.", "Remove"))
                remove_theme(t);
        }
        else if (k == SW_BTN_A && t->state == INSTALLED)
            return !use_theme(t);
        else if (k == SW_BTN_A && (t->state != IN_USE || t->newer) && download(t)) {
            draw();
            if (ask_or("Theme downloaded", "Open it in Themes, where A installs it?", "Later", "Open"))
                return !use_theme(t);
        }
        break;
    case FULL:
        s.screen = DETAIL;
        break;
    case SEARCH: {
        const size_t n = strlen(s.query);
        if (k == SW_BTN_B)
            strcpy(s.query, s.before);
        if (k == SW_BTN_B || k == SW_BTN_START)
            s.screen = BROWSE;
        else if (k == SW_BTN_LEFT || k == SW_BTN_RIGHT)
            s.key_x = (s.key_x + (k == SW_BTN_RIGHT ? 1 : 9)) % 10;
        else if (k == SW_BTN_UP || k == SW_BTN_DOWN)
            s.key_y = (s.key_y + (k == SW_BTN_DOWN ? 1 : 3)) % 4;
        else if ((k == SW_BTN_A || k == SW_BTN_X) && n + 1 < sizeof(s.query)) {
            s.query[n] = k == SW_BTN_X ? ' ' : key_rows[s.key_y][s.key_x];
            s.query[n + 1] = 0;
        }
        else if (k == SW_BTN_Y && n)
            s.query[n - 1] = 0;
        refill();
        break;
    }
    }
    return true;
}

int main(void)
{
    settings_load();
    snprintf(in_use, sizeof(in_use), "%s", file_basename(settings.theme));
    unlink(SHOW_FILE);
    mkdirs(PICTURES_DIR);
    unlink(NEW_FILE);
    unlink(NEW_FILE ".part");
    if (!app_open())
        return 1;
    if (TTF_Init() < 0) {
        SDL_Quit();
        return 1;
    }
    read_list(LIST_FILE, false);
    ask_list();
    for (bool on = true, changed = true; on && !quit;) {
        if (changed) {
            draw();
            ask_pictures();
        }
        // Ten looks a second only while something is on its way
        const SDLKey k = wait_key(list_fetch.pid > 0 || pictures.pid > 0 ? 100 : -1);
        changed = k != SDLK_UNKNOWN;
        if (changed)
            on = press(k);
        changed |= look_list();
        const bool busy = pictures.pid > 0;
        changed |= look_pictures() || (busy && pictures.pid <= 0);
    }
    fetch_stop(&list_fetch);
    fetch_stop(&pictures);
    SDL_Quit();
    return 0;
}
