// File Explorer, made for RedOnion: one large list, in the look and the
// accent colour of the other apps. The work on the card is in files.h.
#define _GNU_SOURCE
#include <SDL/SDL.h>
#include <SDL/SDL_ttf.h>
#include <signal.h>
#include <sys/wait.h>

#include "system/keymap_sw.h"
#include "theme/render/canvas_ui.h"
#include "utils/swap_ab.h"

#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_STATIC
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STBI_ONLY_BMP
#define STBI_ONLY_GIF
#define STBI_NO_LINEAR
#define STBI_MAX_DIMENSIONS 16384
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wsign-compare"
#include "../pngresize/stb_image.h"
#pragma GCC diagnostic pop

#include "files.h"
#include "text.h"

#define W CUI_W
#define H CUI_H
#define LIST_Y 112
#define ROW_H 38
#define FOOT_Y 432
#define PICTURE_MAX (12 * 1024 * 1024) // pixels: three bytes each while it is read
#define FOUND_MAX 500

static uint32_t page[W * H], under[W * H];
static CuiCanvas canvas = {page, W}, *const c = &canvas;
static SDL_Surface *screen;
static volatile sig_atomic_t quit;

static char cwd[FE_PATH];
static FeList list;
static int cur, top;
static FeSort sort_by;
static bool hidden;

static char **clip; // what Copy or Move was asked for
static int nclip;
static bool clip_move;

static const char *settings_path = "/mnt/SDCARD/.tmp_update/config/fileExplorer";
static const char *awake_path = "/tmp/stay_awake", *log_path = "/tmp/file_explorer.log";

static void on_signal(int s)
{
    (void)s;
    quit = 1;
}

// ---- Screen and keys ----

// The panel is mounted upside down: the last pixel comes first
static void show(void)
{
    if (!screen || (SDL_MUSTLOCK(screen) && SDL_LockSurface(screen)))
        return;
    for (int y = 0; y < H; y++) {
        const uint32_t *from = page + (H - 1 - y) * W;
        uint32_t *to = (uint32_t *)((uint8_t *)screen->pixels + y * screen->pitch);
        for (int x = 0; x < W; x++)
            to[x] = from[W - 1 - x];
    }
    if (SDL_MUSTLOCK(screen))
        SDL_UnlockSurface(screen);
    SDL_Flip(screen);
}

// The key pressed, SDLK_UNKNOWN when none came in ms (-1: waits). Held down,
// only the arrows, L, R and B repeat; A, X, Y, START and SELECT do not.
static SDLKey wait_key(int ms)
{
    static SDLKey down;
    Uint32 start = SDL_GetTicks();
    SDL_Event e;
    while (!quit) {
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT)
                quit = 1;
            if (e.type == SDL_KEYUP && e.key.keysym.sym == down)
                down = SDLK_UNKNOWN;
            if (e.type != SDL_KEYDOWN)
                continue;
            SDLKey k = e.key.keysym.sym;
            bool again = k == down;
            down = k;
            k = swapab_key(k);
            if (again && (k == SW_BTN_A || k == SW_BTN_X || k == SW_BTN_Y || k == SW_BTN_START || k == SW_BTN_SELECT || k == SW_BTN_MENU))
                continue;
            return k;
        }
        if (ms >= 0 && SDL_GetTicks() - start >= (Uint32)ms)
            break;
        SDL_Delay(ms == 0 ? 0 : 10);
    }
    return SDLK_UNKNOWN;
}

// ---- Text on the screen ----

// s from its nth character, only what the font can take, at most size bytes
static char *clean(const char *s, int from, char *out, size_t size)
{
    size_t n = 0;
    const unsigned char *p = (const unsigned char *)s;
    while (*p && n + 5 < size) {
        int len = *p < 0x80 ? 1 : *p >= 0xC2 && *p < 0xE0 ? 2 : *p >= 0xE0 && *p < 0xF0 ? 3 : *p >= 0xF0 && *p < 0xF5 ? 4 : 0;
        for (int i = 1; i < len; i++)
            if ((p[i] & 0xC0) != 0x80)
                len = 0;
        if (from > 0)
            from--;
        else if (*p == '\t') {
            memcpy(out + n, "    ", 4);
            n += 4;
        }
        else if (len == 0 || *p < 32)
            out[n++] = '?';
        else {
            memcpy(out + n, p, len);
            n += len;
        }
        p += len ? len : 1;
    }
    out[n] = 0;
    return out;
}

// Cut with "..." to max pixels. By halves: a long name is not measured once
// for each of its letters.
static char *fit(const char *s, int size, int max, char *out, size_t room)
{
    clean(s, 0, out, room);
    int len = strlen(out);
    if (cui_text_width(out, size) <= max)
        return out;
    char full[512];
    snprintf(full, sizeof(full), "%s", out);
    if (len > (int)sizeof(full) - 1)
        len = sizeof(full) - 1;
    if (len > (int)room - 4)
        len = room - 4;
    int low = 0, high = len;
    while (low < high) {
        int mid = dialog_cutAt(full, (low + high + 1) / 2);
        if (mid <= low) // inside a letter: the next one
            for (mid = low + 1; mid < high && (full[mid] & 0xC0) == 0x80;)
                mid++;
        snprintf(out, room, "%.*s...", mid, full);
        if (cui_text_width(out, size) <= max)
            low = mid;
        else
            high = dialog_cutAt(full, mid - 1);
    }
    snprintf(out, room, "%.*s...", low, full);
    return out;
}

static char *size_text(int64_t n, char *s, size_t room)
{
    static const char *const unit[] = {"bytes", "KB", "MB", "GB"};
    double v = n;
    int u = 0;
    while (v >= 1000 && u < 3) {
        v /= 1024;
        u++;
    }
    snprintf(s, room, u && v < 10 ? "%.1f %s" : "%.0f %s", v, n == 1 ? "byte" : unit[u]);
    return s;
}

static char *items_text(int n, char *s, size_t room)
{
    snprintf(s, room, "%d item%s", n, n == 1 ? "" : "s");
    return s;
}

// ---- Icons ----

typedef enum { FOLDER, TEXT, PICTURE, ARCHIVE, OTHER } Kind;

static const char *extension(const char *name)
{
    const char *dot = strrchr(name, '.');
    return dot && dot != name ? dot + 1 : "";
}

static bool one_of(const char *ext, const char *const *l)
{
    for (; *l; l++)
        if (strcasecmp(ext, *l) == 0)
            return true;
    return false;
}

static Kind kind_of(const char *name, bool dir)
{
    static const char *const text[] = {"txt", "md", "log", "cfg", "conf", "ini", "json", "xml", "sh", "opt", "cht", "m3u", "cue", "lpl", "csv", "srt", "html", NULL};
    static const char *const picture[] = {"png", "jpg", "jpeg", "bmp", "gif", NULL};
    static const char *const archive[] = {"zip", "7z", "rar", "gz", "tar", "pak", NULL};
    const char *e = extension(name);
    return dir ? FOLDER : one_of(e, text) ? TEXT : one_of(e, picture) ? PICTURE : one_of(e, archive) ? ARCHIVE : OTHER;
}

static void draw_icon(int x, int cy, Kind k, bool locked, bool sel)
{
    uint32_t col = sel ? CUI_WHITE : k == FOLDER ? CUI_ACCENT_LIGHT : CUI_GREY, in = sel ? CUI_ACCENT : CUI_PANEL;
    if (k == FOLDER) {
        cui_rrect(c, x, cy - 9, 11, 7, 2.5f, cui_mix(col, in, 0.25f));
        cui_rrect(c, x, cy - 6, 24, 16, 3, col);
        if (locked) { // a keyhole
            cui_disc(c, x + 12, cy, 3, in);
            cui_rect(c, x + 11, cy + 1, 2, 5, in);
        }
        return;
    }
    cui_rrect(c, x + 3, cy - 11, 18, 22, 3, col);
    if (k == TEXT)
        for (int i = 0; i < 3; i++)
            cui_rect(c, x + 6, cy - 5 + i * 5, i == 2 ? 7 : 12, 2, in);
    else if (k == PICTURE) {
        cui_disc(c, x + 9, cy - 4, 2, in);
        cui_line(c, x + 6, cy + 6, x + 11, cy + 1, 2, in);
        cui_line(c, x + 11, cy + 1, x + 18, cy + 7, 2, in);
    }
    else if (k == ARCHIVE)
        for (int i = 0; i < 4; i++)
            cui_rect(c, x + 10 + i % 2 * 3, cy - 8 + i * 4, 3, 3, in);
}

static void draw_mark(int x, int cy, bool on, bool sel)
{
    cui_rrect(c, x, cy - 10, 20, 20, 6, on || sel ? CUI_WHITE : CUI_GREY);
    if (on) {
        cui_line(c, x + 5, cy, x + 9, cy + 4, 2.6f, CUI_ACCENT);
        cui_line(c, x + 9, cy + 4, x + 15, cy - 4, 2.6f, CUI_ACCENT);
    }
    else
        cui_rrect(c, x + 2, cy - 8, 16, 16, 4, sel ? CUI_ACCENT : CUI_PANEL);
}

// ---- Parts of the screens ----

static void draw_head(void)
{
    cui_rect(c, 0, 0, W, H, CUI_BG);
    cui_header(c, "archive", "File Explorer", NULL, cui_batteryLevel());
    cui_rrect(c, 16, 14, 32, 32, 8, CUI_ACCENT);
    cui_rrect(c, 22, 21, 10, 7, 2.5f, cui_mix(CUI_WHITE, CUI_ACCENT, 0.25f));
    cui_rrect(c, 22, 24, 20, 14, 3, CUI_WHITE);
}

static void draw_foot(const char *const *h)
{
    int x = 20;
    cui_rect(c, 0, FOOT_Y, W, H - FOOT_Y, CUI_HEAD);
    for (; *h; h += 2)
        x += cui_hint(c, x, 456, h[0], h[1], 18);
}

#define FOOT(...) draw_foot((const char *const[]){__VA_ARGS__, NULL})

// Where we are: the folders before in grey, the last in white
static void draw_path(const char *path, const char *right)
{
    char before[FE_PATH + 16] = "", last[300], s[300];
    const char *rel = fe_relative(path);
    if (*rel) {
        const char *base = fe_base(rel);
        size_t n = snprintf(before, sizeof(before), "SD card / ");
        for (const char *p = rel; p < base && n + 4 < sizeof(before); p++) {
            if (*p == '/')
                n += snprintf(before + n, sizeof(before) - n, " / ");
            else
                before[n++] = *p;
            before[n] = 0;
        }
    }
    int room = 600 - (right ? cui_text_width(right, 17) + 20 : 0);
    fit(*rel ? fe_base(rel) : "SD card", 20, room, last, sizeof(last));
    room -= cui_text_width(last, 20) + 6;
    // Too long: the first folders go
    const char *from = before;
    char *shown = clean(from, 0, s, sizeof(s));
    while (*from && cui_text_width(shown, 18) > room) {
        const char *next = strstr(from, " / ");
        from = next && next[3] ? next + 3 : "";
        if (*from) {
            snprintf(s, sizeof(s), "... / ");
            clean(from, 0, s + 6, sizeof(s) - 6);
        }
        else
            s[0] = 0;
    }
    int x = 20;
    if (*shown)
        x += cui_text(c, x, 88, shown, 18, CUI_GREY, CUI_LEFT) + 6;
    cui_text(c, x, 88, last, 20, CUI_WHITE, CUI_LEFT);
    if (right)
        cui_text(c, 620, 88, right, 17, CUI_GREY, CUI_RIGHT);
}

static void draw_row(int row, const char *name, Kind k, const char *right, bool sel, bool marks, bool marked, bool locked)
{
    int y = LIST_Y + 4 + row * ROW_H, cy = y + ROW_H / 2, x = 36;
    char s[512];
    if (sel || marked)
        cui_rrect(c, 24, y + 1, 592, 36, 10, sel ? CUI_ACCENT : cui_mix(CUI_PANEL, CUI_ACCENT, 0.30f));
    if (marks) {
        draw_mark(x, cy, marked, sel);
        x += 32;
    }
    draw_icon(x, cy, k, locked, sel);
    int w = right ? cui_text(c, 604, cy, right, 17, sel ? CUI_WHITE : CUI_GREY, CUI_RIGHT) : 0;
    cui_text(c, x + 38, cy, fit(name, 21, 604 - w - 16 - (x + 38), s, sizeof(s)), 21, CUI_WHITE, CUI_LEFT);
}

static void draw_scroll(int first, int shown, int n, int y, int h)
{
    if (n <= shown)
        return;
    int len = h * shown / n;
    len = len < 24 ? 24 : len;
    cui_rrect(c, 623, y + (h - len) * first / (n - shown), 5, len, 2.5f, CUI_TRACK);
}

static void scroll_to(int at, int *first, int shown, int n)
{
    if (*first > n - shown)
        *first = n - shown;
    if (at < *first)
        *first = at;
    if (at >= *first + shown)
        *first = at - shown + 1;
    if (*first < 0)
        *first = 0;
}

// Up, down, a page, the first and the last after each other. true: moved
static bool move(SDLKey k, int *at, int n, int shown)
{
    int was = *at;
    if (n < 1)
        return false;
    if (k == SW_BTN_UP)
        *at = *at ? *at - 1 : n - 1;
    else if (k == SW_BTN_DOWN)
        *at = *at < n - 1 ? *at + 1 : 0;
    else if (k == SW_BTN_LEFT || k == SW_BTN_L1)
        *at = *at > shown ? *at - shown : 0;
    else if (k == SW_BTN_RIGHT || k == SW_BTN_R1)
        *at = *at + shown < n ? *at + shown : n - 1;
    else
        return false;
    return *at != was;
}

// ---- Boxes over the screen ----

static void dim(void)
{
    for (int i = 60 * W; i < W * H; i++)
        page[i] = cui_mix(page[i], CUI_BG, 0.72f);
    memcpy(under, page, sizeof(page));
}

typedef struct {
    const char *label, *right;
    bool off, bad;
} Choice;

// The one chosen, or -1
static int menu(const char *title, const char *right, const Choice *l, int n, int at)
{
    const int shown = n < 8 ? n : 8, step = 38, h = 54 + shown * step + 10;
    const int y = 60 + (FOOT_Y - 60 - h) / 2;
    int first = 0;
    char s[200];
    dim();
    for (;;) {
        scroll_to(at, &first, shown, n);
        memcpy(page, under, sizeof(page));
        cui_rrect(c, 120, y, 400, h, 16, CUI_PANEL);
        int w = right ? cui_text(c, 496, y + 28, right, 17, CUI_GREY, CUI_RIGHT) + 16 : 0;
        cui_text(c, 144, y + 28, fit(title, 22, 352 - w, s, sizeof(s)), 22, CUI_WHITE, CUI_LEFT);
        for (int i = 0; i < shown; i++) {
            const Choice *o = &l[first + i];
            int cy = y + 54 + i * step + step / 2;
            bool sel = first + i == at;
            if (sel)
                cui_rrect(c, 132, cy - 18, 376, 36, 10, o->off ? CUI_TRACK : CUI_ACCENT);
            cui_text(c, 148, cy, o->label, 21, o->off ? CUI_DIM : o->bad && !sel ? CUI_BAD : CUI_WHITE, CUI_LEFT);
            if (o->right)
                cui_text(c, 496, cy, o->right, 17, o->off ? CUI_DIM : sel ? CUI_WHITE : CUI_GREY, CUI_RIGHT);
        }
        if (n > shown)
            cui_rrect(c, 511, y + 54 + (shown * step - 60) * first / (n - shown), 4, 60, 2, CUI_TRACK);
        FOOT("A", "Choose", "B", "Close");
        show();
        SDLKey k = wait_key(-1);
        if (quit || k == SW_BTN_B || k == SW_BTN_X || k == SW_BTN_START || k == SW_BTN_MENU)
            return -1;
        if (k == SW_BTN_A && !l[at].off)
            return at;
        move(k, &at, n, shown);
    }
}

static bool ask(const char *title, const char *text, const char *yes)
{
    cui_confirmBox(c, title, text, "Cancel", yes);
    show();
    for (;;) {
        SDLKey k = wait_key(-1);
        if (k == SW_BTN_A)
            return true;
        if (quit || k == SW_BTN_B || k == SW_BTN_MENU)
            return false;
    }
}

static void tell(const char *title, const char *text)
{
    char clean_text[1024], lines[8][128];
    clean(text, 0, clean_text, sizeof(clean_text));
    dim();
    int n = cui_wrap(clean_text, 20, 452, lines, 8), h = 60 + n * 27 + 16, y = 60 + (FOOT_Y - 60 - h) / 2;
    cui_rrect(c, 70, y, 500, h, 16, CUI_PANEL);
    cui_text(c, 94, y + 32, title, 24, CUI_WHITE, CUI_LEFT);
    for (int i = 0; i < n; i++)
        cui_text(c, 94, y + 70 + i * 27, lines[i], 20, CUI_RGB(200, 200, 206), CUI_LEFT);
    FOOT("A", "OK");
    show();
    for (;;) {
        SDLKey k = wait_key(-1);
        if (quit || k == SW_BTN_A || k == SW_BTN_B || k == SW_BTN_MENU)
            return;
    }
}

// ---- Long work, on its own while the screen shows how far it is ----

typedef struct {
    FeWork w;
    void (*run)(FeWork *, void *);
    void *arg;
    volatile bool done;
} Job;

static void *job_thread(void *p)
{
    Job *j = p;
    j->run(&j->w, j->arg);
    __sync_synchronize();
    j->done = true;
    return NULL;
}

static void draw_job(Job *j, const char *title)
{
    char s[600], t[2][32];
    pthread_mutex_lock(&j->w.lock);
    FeWork w = j->w;
    pthread_mutex_unlock(&j->w.lock);
    memcpy(page, under, sizeof(page));
    cui_rrect(c, 70, 164, 500, 164, 16, CUI_PANEL);
    cui_text(c, 96, 198, w.stop ? "Stopping..." : title, 24, CUI_WHITE, CUI_LEFT);
    if (w.bytes_total > 0) {
        double part = (double)w.bytes / w.bytes_total;
        snprintf(s, sizeof(s), "%d%%", (int)(part * 100));
        cui_text(c, 544, 198, s, 24, CUI_WHITE, CUI_RIGHT);
        cui_progress(c, 96, 226, 448, 12, part);
        snprintf(s, sizeof(s), "%s of %s", size_text(w.bytes, t[0], 32), size_text(w.bytes_total, t[1], 32));
        cui_text(c, 96, 296, s, 18, CUI_GREY, CUI_LEFT);
    }
    else if (w.files > 0)
        cui_text(c, 96, 296, items_text(w.files, s, sizeof(s)), 18, CUI_GREY, CUI_LEFT);
    cui_text(c, 96, 262, fit(w.name, 18, 448, s, sizeof(s)), 18, CUI_GREY, CUI_LEFT);
    FOOT("B", "Stop");
    show();
}

// true: all done. What went wrong has been told already.
static bool work(Job *j, const char *title)
{
    pthread_t t;
    bool awake = access(awake_path, F_OK) == 0, drawn = false;
    Uint32 start = SDL_GetTicks();
    if (!awake) { // no standby in the middle of a long copy
        int fd = open(awake_path, O_WRONLY | O_CREAT | O_CLOEXEC, 0644);
        if (fd >= 0)
            close(fd);
    }
    if (pthread_create(&t, NULL, job_thread, j)) {
        fe_fail(&j->w, "Could not start", "", strerror(errno));
        j->done = true;
    }
    else {
        while (!j->done) {
            SDLKey k = quit ? SW_BTN_B : wait_key(drawn ? 100 : 20);
            if (k == SW_BTN_B || quit) {
                pthread_mutex_lock(&j->w.lock);
                j->w.stop = true;
                pthread_mutex_unlock(&j->w.lock);
            }
            if (quit)
                SDL_Delay(20);
            // Nothing flashes by when it is quick
            if (!drawn && SDL_GetTicks() - start > 250) {
                dim();
                drawn = true;
            }
            if (drawn && !quit)
                draw_job(j, title);
        }
        pthread_join(t, NULL);
    }
    if (!awake)
        unlink(awake_path);
    if (j->w.error[0] && !quit)
        tell("Not done", j->w.error);
    return !j->w.error[0] && !j->w.stop;
}

#define JOB(name, fn, data) \
    Job name = {.run = fn, .arg = data}; \
    fe_work_init(&name.w)

// ---- Keyboard ----

#define KEY_ROWS 4
#define KEY_COLS 10

static const char *const key_sets[4][KEY_ROWS][KEY_COLS] = {
    {{"1", "2", "3", "4", "5", "6", "7", "8", "9", "0"},
     {"q", "w", "e", "r", "t", "y", "u", "i", "o", "p"},
     {"a", "s", "d", "f", "g", "h", "j", "k", "l", "'"},
     {"z", "x", "c", "v", "b", "n", "m", ",", ".", "-"}},
    {{"1", "2", "3", "4", "5", "6", "7", "8", "9", "0"},
     {"Q", "W", "E", "R", "T", "Y", "U", "I", "O", "P"},
     {"A", "S", "D", "F", "G", "H", "J", "K", "L", "'"},
     {"Z", "X", "C", "V", "B", "N", "M", ",", ".", "_"}},
    {{"!", "@", "#", "$", "%", "^", "&", "*", "(", ")"},
     {"-", "_", "=", "+", "[", "]", "{", "}", "~", "`"},
     {"/", "\\", "|", ":", ";", "\"", "'", "<", ">", "?"},
     {",", ".", "\u20AC", "\u00A3", "\u00B0", "\u00A7", "\u00AB", "\u00BB", "\u00BF", "\u00A1"}},
    {{"\u00E0", "\u00E8", "\u00E9", "\u00EC", "\u00F2", "\u00F9", "\u00E7", "\u00F1", "\u00DF", "\u00E6"},
     {"\u00E1", "\u00ED", "\u00F3", "\u00FA", "\u00E2", "\u00EA", "\u00EE", "\u00F4", "\u00FB", "\u00F8"},
     {"\u00E4", "\u00EB", "\u00EF", "\u00F6", "\u00FC", "\u00E3", "\u00F5", "\u00E5", "\u00FD", "\u0153"},
     {"\u00C0", "\u00C8", "\u00C9", "\u00D9", "\u00C7", "\u00D1", "\u00C4", "\u00D6", "\u00DC", "\u00C5"}}};

static int next_letter(const char *s, int at)
{
    if (s[at])
        at++;
    while ((s[at] & 0xC0) == 0x80)
        at++;
    return at;
}

static int previous_letter(const char *s, int at)
{
    if (at > 0)
        at--;
    while (at > 0 && (s[at] & 0xC0) == 0x80)
        at--;
    return at;
}

// text: what is there first, and what was written. at: where the next letter
// goes. good: why the text cannot be used, or NULL. false: cancelled.
static bool keyboard(const char *title, char *text, size_t size, int at, const char *(*good)(const char *))
{
    static const char *const wide[] = {"Cancel", "abc / ABC", "#+=  \u00E0\u00E8", "Space", "Done"};
    int set = 0, row = 1, col = 0;
    const char *why = NULL;
    while (!quit) {
        char s[600], left[600];
        draw_head();
        cui_text(c, 20, 82, title, 20, CUI_WHITE, CUI_LEFT);
        cui_text(c, 620, 82, "L / R: move in the text", 17, CUI_GREY, CUI_RIGHT);
        cui_rrect(c, 20, 100, 600, 44, 10, CUI_WHITE);
        cui_rrect(c, 22, 102, 596, 40, 8, CUI_PANEL);
        // A long text: as much of it before the cursor as fits
        int from = 0;
        for (;;) {
            snprintf(s, sizeof(s), "%.*s", at - from, text + from);
            clean(s, 0, left, sizeof(left));
            if (from >= at || (at - from < 500 && cui_text_width(left, 22) <= 540))
                break;
            from = at - from > 500 ? at - 480 : next_letter(text, from);
            while (from < at && (text[from] & 0xC0) == 0x80)
                from++;
        }
        int x = 34 + cui_text(c, 34, 122, left, 22, CUI_WHITE, CUI_LEFT);
        cui_rect(c, x + 1, 109, 2, 27, CUI_ACCENT_LIGHT);
        cui_text(c, x + 5, 122, fit(text + at, 22, 604 - x, s, sizeof(s)), 22, CUI_WHITE, CUI_LEFT);

        for (int r = 0; r < KEY_ROWS; r++)
            for (int k = 0; k < KEY_COLS; k++) {
                bool sel = r == row && k == col;
                cui_rrect(c, 20 + k * 60.5f, 158 + r * 48, 55, 42, 9, sel ? CUI_ACCENT : CUI_PANEL);
                cui_text(c, 20 + k * 60.5f + 27, 179 + r * 48, key_sets[set][r][k], 22, CUI_WHITE, CUI_CENTER);
            }
        for (int k = 0; k < 5; k++) {
            bool sel = row == KEY_ROWS && k == col / 2;
            cui_rrect(c, 20 + k * 121, 350, 116, 42, 9, sel ? CUI_ACCENT : CUI_TRACK);
            cui_text(c, 78 + k * 121, 371, wide[k], 19, CUI_WHITE, CUI_CENTER);
        }
        if (why)
            cui_text(c, 320, 412, why, 18, CUI_WARN, CUI_CENTER);
        FOOT("A", "Type", "B", "Erase", "X", "Space", "Y", "Capitals", "START", "Done");
        show();

        SDLKey k = wait_key(-1);
        const char *type = NULL;
        int press = -1;
        if (k == SW_BTN_UP)
            row = row ? row - 1 : KEY_ROWS;
        else if (k == SW_BTN_DOWN)
            row = row < KEY_ROWS ? row + 1 : 0;
        else if (k == SW_BTN_LEFT || k == SW_BTN_RIGHT) {
            int d = row == KEY_ROWS ? 2 : 1;
            col = (col + (k == SW_BTN_LEFT ? KEY_COLS - d : d)) % KEY_COLS;
        }
        else if (k == SW_BTN_L1)
            at = previous_letter(text, at);
        else if (k == SW_BTN_R1)
            at = next_letter(text, at);
        else if (k == SW_BTN_B) {
            int to = previous_letter(text, at);
            memmove(text + to, text + at, strlen(text + at) + 1);
            at = to;
            why = NULL;
        }
        else if (k == SW_BTN_X)
            type = " ";
        else if (k == SW_BTN_Y)
            press = 1;
        else if (k == SW_BTN_START)
            press = 4;
        else if (k == SW_BTN_MENU)
            press = 0;
        else if (k == SW_BTN_A) {
            if (row == KEY_ROWS)
                press = col / 2;
            else
                type = key_sets[set][row][col];
        }
        if (press == 0)
            return false;
        if (press == 1)
            set = set == 0;
        if (press == 2)
            set = set == 2 ? 3 : 2;
        if (press == 3)
            type = " ";
        if (press == 4) {
            why = good ? good(text) : NULL;
            if (!why)
                return true;
        }
        if (type) {
            size_t n = strlen(type);
            if (strlen(text) + n < size) {
                memmove(text + at + n, text + at, strlen(text + at) + 1);
                memcpy(text + at, type, n);
                at += n;
                why = NULL;
            }
            else
                why = "There is no room for more";
        }
    }
    return false;
}

// ---- The folder shown ----

static int rows_shown(void) { return nclip ? 6 : 8; }

static int marked(void)
{
    int n = 0;
    for (int i = 0; i < list.n; i++)
        n += list.item[i].mark;
    return n;
}

static void select_name(const char *name)
{
    for (int i = 0; name && i < list.n; i++)
        if (strcmp(list.item[i].name, name) == 0)
            cur = i;
}

// The folder read again. name: the one to be on, NULL for where it was.
static void refresh(const char *name)
{
    char keep[512] = "";
    if (!name && cur < list.n) {
        snprintf(keep, sizeof(keep), "%s", list.item[cur].name);
        name = keep;
    }
    // Gone meanwhile: the nearest one still there
    while (!fe_list_read(&list, cwd, hidden, sort_by) && strcmp(cwd, fe_root) != 0)
        fe_parent(cwd, cwd);
    if (cur >= list.n)
        cur = list.n ? list.n - 1 : 0;
    select_name(name);
}

static void go(const char *path, const char *name)
{
    snprintf(cwd, sizeof(cwd), "%s", path);
    cur = top = 0;
    refresh(name ? name : "");
}

// Sizes and counts of the rows on the screen, one at a time between a key
// and the next. true: there was one to read.
static bool space_read = false;

static bool read_one(void)
{
    char path[FE_PATH];
    for (int i = top; i < list.n && i < top + rows_shown(); i++) {
        FeItem *it = &list.item[i];
        if (it->size >= 0 && (!it->dir || it->count >= 0))
            continue;
        if (it->size < 0)
            fe_item_read(cwd, it);
        else if (fe_join(path, cwd, it->name))
            it->count = fe_count(path, hidden);
        else
            it->count = 0;
        return true;
    }
    // The first time after a start the system counts the whole card, about a
    // second on a large one: with the list already there.
    if (!space_read) {
        fe_space(NULL);
        space_read = true;
        return true;
    }
    return false;
}

static void draw_browse(void)
{
    char s[96], t[32], path[FE_PATH];
    int n = marked(), shown = rows_shown();
    scroll_to(cur, &top, shown, list.n);
    draw_head();
    if (n) {
        int64_t bytes = 0;
        for (int i = 0; i < list.n; i++)
            if (list.item[i].mark) {
                if (list.item[i].size < 0)
                    fe_item_read(cwd, &list.item[i]);
                bytes = bytes < 0 || list.item[i].dir ? -1 : bytes + list.item[i].size;
            }
        if (bytes >= 0)
            snprintf(s, sizeof(s), "%d marked, %s", n, size_text(bytes, t, sizeof(t)));
        else
            snprintf(s, sizeof(s), "%d marked", n);
    }
    else if (!space_read)
        s[0] = 0;
    else {
        int64_t space = fe_space(NULL);
        snprintf(s, sizeof(s), "%s free", size_text(space < 0 ? 0 : space, t, sizeof(t)));
    }
    draw_path(cwd, s);
    cui_rrect(c, 20, LIST_Y, 600, shown * ROW_H + 8, 14, CUI_PANEL);
    if (!list.n)
        cui_text(c, 320, LIST_Y + shown * ROW_H / 2, "This folder is empty", 20, CUI_GREY, CUI_CENTER);
    for (int i = 0; i < shown && top + i < list.n; i++) {
        FeItem *it = &list.item[top + i];
        bool locked = fe_join(path, cwd, it->name) && strcmp(cwd, fe_root) == 0 && fe_system(path);
        const char *right = "";
        if (it->dir)
            right = it->count >= 0 ? items_text(it->count, s, sizeof(s)) : "";
        else if (it->size >= 0)
            right = size_text(it->size, s, sizeof(s));
        draw_row(i, it->name, kind_of(it->name, it->dir), right, top + i == cur, n > 0, it->mark, locked);
    }
    draw_scroll(top, shown, list.n, LIST_Y + 8, shown * ROW_H - 8);
    if (nclip) {
        cui_rrect(c, 20, 356, 600, 62, 14, cui_mix(CUI_BG, CUI_ACCENT, 0.45f));
        snprintf(s, sizeof(s), "%d item%s to %s", nclip, nclip == 1 ? "" : "s", clip_move ? "move" : "copy");
        cui_text(c, 40, 387, s, 20, CUI_WHITE, CUI_LEFT);
        int w = cui_text_width(s, 20);
        cui_text(c, 600, 387, fit(fe_base(clip[0]), 17, 520 - w, path, sizeof(path)), 17, CUI_WHITE, CUI_RIGHT);
        FOOT("Y", clip_move ? "Move here" : "Paste here", "START", "Go to", "SELECT", "Cancel", "B", "Back");
    }
    else if (n)
        FOOT("SELECT", "Mark", "X", "Actions", "B", "Unmark all");
    else
        FOOT("A", "Open", "B", strcmp(cwd, fe_root) ? "Back" : "Exit", "X", "Actions", "SELECT", "Mark", "START", "Go to");
}

// ---- What is done to files ----

// The marked ones, or the one the cursor is on
static char **chosen(int *n)
{
    int m = marked();
    char **l = calloc(m ? m : 1, sizeof(char *)), path[FE_PATH];
    *n = 0;
    for (int i = 0; l && i < list.n; i++)
        if ((m ? list.item[i].mark : i == cur) && fe_join(path, cwd, list.item[i].name) && (l[*n] = strdup(path)))
            ++*n;
    return l;
}

static void free_paths(char **l, int n)
{
    for (int i = 0; i < n; i++)
        free(l[i]);
    free(l);
}

static void clip_clear(void)
{
    free_paths(clip, nclip);
    clip = NULL;
    nclip = 0;
}

// RedOnion's own files: asked once more
static bool sure(const char *path)
{
    if (!fe_system(path))
        return true;
    draw_browse();
    return ask("Part of RedOnion", "The console may not start any more if this goes wrong. Go on?", "Go on");
}

// All of them can go away from here
static bool can_leave(char **l, int n, const char *title)
{
    char s[400];
    for (int i = 0; i < n; i++)
        if (fe_needed(l[i])) {
            snprintf(s, sizeof(s), "RedOnion needs the folder \"%.200s\". What is in it can be changed.", fe_base(l[i]));
            tell(title, s);
            return false;
        }
    return n > 0 && sure(l[0]);
}

typedef struct {
    char **path;
    int n, done;
    char dir[FE_PATH], last[FE_PATH];
    bool move;
    FeClash how;
    int files;
    int64_t bytes, taken;
} Many;

static void run_measure(FeWork *w, void *p)
{
    Many *m = p;
    int64_t cluster = 0;
    fe_space(&cluster);
    for (int i = 0; i < m->n; i++)
        if (!fe_measure(w, m->path[i], cluster, &m->files, &m->bytes, &m->taken, 0))
            return;
}

static void run_paste(FeWork *w, void *p)
{
    Many *m = p;
    for (; m->done < m->n; m->done++)
        if (!(m->move ? fe_move : fe_copy)(w, m->path[m->done], m->dir, m->how, m->last))
            break;
    if (m->done)
        fe_flush();
}

static void run_trash(FeWork *w, void *p)
{
    Many *m = p;
    for (; m->done < m->n && !fe_stopped(w); m->done++) {
        fe_step(w, m->path[m->done], 1, 0);
        if (!fe_trash(w, m->path[m->done]))
            break;
    }
    fe_flush();
}

static void run_remove(FeWork *w, void *p)
{
    Many *m = p;
    for (; m->done < m->n; m->done++)
        if (!fe_remove(w, m->path[m->done], 0))
            break;
    fe_flush();
}

static void paste(void)
{
    char s[400], t[2][32];
    Many m = {.path = clip, .n = nclip, .move = clip_move, .how = FE_KEEP_BOTH};
    int clashes = 0;
    snprintf(m.dir, sizeof(m.dir), "%s", cwd);
    for (int i = 0; i < nclip; i++) {
        const char *no = fe_exists(clip[i]) ? fe_cannot_go(clip[i], cwd) : "It is not there any more";
        if (no) {
            snprintf(s, sizeof(s), "%.200s: %s", fe_base(clip[i]), no);
            tell("Not here", s);
            return;
        }
        clashes += fe_clash(clip[i], cwd);
    }
    if (!sure(cwd))
        return;
    if (clashes) {
        const Choice l[] = {{.label = "Keep both"}, {.label = "Replace", .right = "Old: Recently deleted"}};
        if (clashes == 1)
            snprintf(s, sizeof(s), "The same name is here");
        else
            snprintf(s, sizeof(s), "%d names are here already", clashes);
        draw_browse();
        int a = menu(s, NULL, l, 2, 0);
        if (a < 0)
            return;
        m.how = a ? FE_REPLACE : FE_KEEP_BOTH;
    }
    draw_browse();
    if (!m.move) {
        JOB(size, run_measure, &m);
        if (!work(&size, "Looking at the files"))
            return;
        int64_t space = fe_space(NULL), need = m.taken + 4 * 1024 * 1024;
        if (space >= 0 && need > space) {
            snprintf(s, sizeof(s), "This needs %s and the card has %s free. \"Recently deleted\", in Go to, may hold some more.",
                     size_text(m.taken, t[0], 32), size_text(space, t[1], 32));
            draw_browse();
            tell("Not enough room", s);
            return;
        }
        draw_browse();
    }
    JOB(j, run_paste, &m);
    j.w.bytes_total = m.bytes;
    if (nclip == 1)
        snprintf(s, sizeof(s), m.move ? "Moving" : "Copying");
    else
        snprintf(s, sizeof(s), "%s %d items", m.move ? "Moving" : "Copying", nclip);
    work(&j, s);
    if (j.w.stop && !j.w.error[0] && !quit) {
        snprintf(s, sizeof(s), "%d of %d done. The rest is where it was, and no half file is left.", m.done, m.n);
        refresh(NULL);
        draw_browse();
        tell("Stopped", s);
    }
    clip_clear();
    refresh(m.done ? fe_base(m.last) : NULL);
}

static void delete_chosen(void)
{
    char s[200];
    int n;
    char **l = chosen(&n);
    if (can_leave(l, n, "Not deleted")) {
        const Choice o[] = {{.label = "Delete", .right = "Kept for 30 days"}, {.label = "Delete for good", .bad = true}};
        if (n == 1)
            snprintf(s, sizeof(s), "%.180s", fe_base(l[0]));
        else
            snprintf(s, sizeof(s), "%d items", n);
        draw_browse();
        int a = menu(s, NULL, o, 2, 0);
        draw_browse();
        if (a == 0 || (a == 1 && ask("Delete for good?", "This cannot be undone.", "Delete"))) {
            Many m = {.path = l, .n = n};
            draw_browse();
            JOB(j, a ? run_remove : run_trash, &m);
            work(&j, "Deleting");
            refresh(NULL);
        }
    }
    free_paths(l, n);
}

static const char *good_name(const char *s) { return fe_bad_name(s); }

static void rename_one(void)
{
    char path[FE_PATH], to[FE_PATH], name[512];
    int i = cur;
    for (int k = 0; k < list.n; k++)
        if (list.item[k].mark)
            i = k;
    if (i >= list.n || !fe_join(path, cwd, list.item[i].name))
        return;
    char *one = path;
    if (!can_leave(&one, 1, "Not renamed"))
        return;
    snprintf(name, sizeof(name), "%s", list.item[i].name);
    const char *ext = extension(name);
    int at = !list.item[i].dir && *ext ? (int)(ext - name) - 1 : (int)strlen(name);
    if (!keyboard("New name", name, 241, at, good_name) || strcmp(name, list.item[i].name) == 0)
        return;
    FeWork w;
    fe_work_init(&w);
    bool ok = fe_rename(&w, path, name, to);
    refresh(ok ? name : NULL);
    if (!ok) {
        draw_browse();
        tell("Not renamed", w.error);
    }
}

static void new_folder(void)
{
    char name[256] = "", to[FE_PATH];
    if (!sure(cwd) || !keyboard("Name of the new folder", name, 241, 0, good_name))
        return;
    FeWork w;
    fe_work_init(&w);
    bool ok = fe_new_folder(&w, cwd, name, to);
    refresh(ok ? name : NULL);
    if (!ok) {
        draw_browse();
        tell("Not made", w.error);
    }
}

static void information(void)
{
    char s[900], t[3][48], date[48] = "";
    int n;
    char **l = chosen(&n);
    Many m = {.path = l, .n = n};
    JOB(j, run_measure, &m);
    if (n && work(&j, "Looking at the files")) {
        struct stat st;
        if (n == 1 && lstat(l[0], &st) == 0) {
            struct tm *tm = localtime(&st.st_mtime);
            if (tm)
                strftime(date, sizeof(date), "Changed on %Y-%m-%d at %H:%M.", tm);
        }
        items_text(n, t[2], 48);
        int k = snprintf(s, sizeof(s), "%.300s\n%s, %s. ", n == 1 ? fe_base(l[0]) : t[2], size_text(m.bytes, t[0], 48),
                         m.files == 1 ? "1 file" : (snprintf(t[1], 48, "%d files", m.files), t[1]));
        snprintf(s + k, sizeof(s) - k, "%s", date);
        // cui_wrap knows spaces only: the name is the title instead
        char *text = strchr(s, '\n');
        *text++ = 0;
        draw_browse();
        char title[300];
        char all[1100];
        fit(s, 24, 452, title, sizeof(title));
        if (strcmp(title, s) != 0) // cut: the whole name in the text too
            snprintf(all, sizeof(all), "%s  %s", s, text);
        else
            snprintf(all, sizeof(all), "%s", text);
        tell(title, all);
    }
    free_paths(l, n);
}

static void save_settings(void)
{
    char s[32];
    snprintf(s, sizeof(s), "%d %d\n", sort_by, hidden);
    fe_write_text(settings_path, s);
}

static void actions(void)
{
    static const char *const sorts[] = {"Name", "Date", "Size"};
    static const Choice by[] = {{.label = "Name"}, {.label = "Date", .right = "newest first"}, {.label = "Size", .right = "largest first"}};
    char s[64];
    int m = marked();
    bool none = !list.n, all = m == list.n;
    const Choice l[] = {
        {.label = "Copy", .off = none},
        {.label = "Move", .off = none},
        {.label = "Rename", .off = none || m > 1, .right = m > 1 ? "One item only" : NULL},
        {.label = "Delete", .off = none, .bad = true},
        {.label = "New folder"},
        {.label = all && m ? "Unmark all" : "Mark all", .off = none},
        {.label = "Information", .off = none},
        {.label = "Sort by", .right = sorts[sort_by]},
        {.label = "Hidden files", .right = hidden ? "Shown" : "Not shown"}};
    if (m)
        snprintf(s, sizeof(s), "%d marked", m);
    int a = menu(m ? s : none ? "Actions" : list.item[cur].name, NULL, l, 9, none ? 4 : 0);
    draw_browse();
    if (a == 0 || a == 1) {
        int n;
        char **p = chosen(&n);
        if (a == 1 && !can_leave(p, n, "Not moved")) {
            free_paths(p, n);
            return;
        }
        clip_clear();
        clip = p;
        nclip = n;
        clip_move = a == 1;
        for (int i = 0; i < list.n; i++)
            list.item[i].mark = false;
    }
    else if (a == 2)
        rename_one();
    else if (a == 3)
        delete_chosen();
    else if (a == 4)
        new_folder();
    else if (a == 5)
        for (int i = 0; i < list.n; i++)
            list.item[i].mark = !(all && m);
    else if (a == 6)
        information();
    else if (a == 7) {
        int b = menu("Sort by", NULL, by, 3, sort_by);
        if (b >= 0) {
            sort_by = b;
            save_settings();
            refresh(NULL);
        }
    }
    else if (a == 8) {
        hidden = !hidden;
        save_settings();
        refresh(NULL);
    }
}

// ---- Texts ----

static void text_screen(const char *path)
{
    FeText t = {0};
    char s[640], num[32];
    const char *why = fe_text_read(&t, path);
    int at = 0, first = 0, aside = 0;
    const int shown = 9;
    bool asked = false;
    if (why) {
        snprintf(s, sizeof(s), "%.200s: %s.", fe_base(path), why);
        tell("Cannot be shown", s);
        return;
    }
    while (!quit) {
        scroll_to(at, &first, shown, t.n);
        draw_head();
        snprintf(num, sizeof(num), "Line %d of %d", at + 1, t.n);
        draw_path(path, num);
        cui_rrect(c, 20, LIST_Y, 600, 312, 14, CUI_PANEL);
        snprintf(num, sizeof(num), "%d", first + shown);
        int x = 40 + cui_text_width(num, 16);
        for (int i = 0; i < shown && first + i < t.n; i++) {
            int cy = LIST_Y + 20 + i * 34;
            bool sel = first + i == at;
            if (sel)
                cui_rrect(c, 24, cy - 16, 592, 32, 8, CUI_ACCENT);
            snprintf(num, sizeof(num), "%d", first + i + 1);
            cui_text(c, x, cy, num, 16, sel ? CUI_WHITE : CUI_DIM, CUI_RIGHT);
            char part[200];
            clean(t.line[first + i], sel ? aside : 0, part, sizeof(part));
            cui_text(c, x + 14, cy, fit(part, 20, 596 - x, s, sizeof(s)), 20, CUI_WHITE, CUI_LEFT);
        }
        draw_scroll(first, shown, t.n, LIST_Y + 8, 296);
        FOOT("A", "Edit line", "X", "Line actions", "B", "Close");
        show();
        SDLKey k = wait_key(-1);
        if (k == SW_BTN_B || k == SW_BTN_MENU)
            break;
        if (k == SW_BTN_LEFT || k == SW_BTN_RIGHT) { // a long line, sideways
            aside += k == SW_BTN_RIGHT ? 10 : -10;
            aside = aside < 0 ? 0 : aside > 4000 ? 4000 : aside;
            continue;
        }
        if (move(k, &at, t.n, shown)) {
            aside = 0;
            continue;
        }
        if (k != SW_BTN_A && k != SW_BTN_X)
            continue;
        int a = 0;
        if (k == SW_BTN_X) {
            const Choice l[] = {{.label = "Edit"}, {.label = "Duplicate"}, {.label = "New line before"}, {.label = "New line after"}, {.label = "Remove", .bad = true}, {.label = "Undo the last change", .off = t.last == FE_NONE}};
            snprintf(num, sizeof(num), "Line %d", at + 1);
            a = menu(num, NULL, l, 6, 0);
            if (a < 0)
                continue;
        }
        if (!asked && fe_system(path) && !ask("Part of RedOnion", "The console may not start any more if this goes wrong. Go on?", "Go on"))
            continue;
        asked = true;
        char line[2048] = "";
        if (a == 0) {
            if (strlen(t.line[at]) >= sizeof(line)) {
                tell("Not here", "This line is too long to be changed here.");
                continue;
            }
            strcpy(line, t.line[at]);
        }
        bool changed = true;
        if (a == 0 || a == 2 || a == 3) {
            changed = keyboard(a ? "New line" : "Edit the line", line, sizeof(line), strlen(line), NULL);
            if (changed && a == 0 && strcmp(line, t.line[at]) == 0)
                changed = false;
        }
        if (!changed)
            continue;
        if (a == 0)
            changed = fe_text_set(&t, at, line);
        else if (a == 1)
            changed = fe_text_insert(&t, at + 1, t.line[at]);
        else if (a == 2 || a == 3)
            changed = fe_text_insert(&t, at += a == 3, line);
        else if (a == 4)
            fe_text_remove(&t, at);
        else if (a == 5)
            changed = fe_text_undo(&t);
        if (at >= t.n)
            at = t.n - 1;
        if (changed && !fe_text_write(&t, path)) {
            snprintf(s, sizeof(s), "The file could not be written: %s. It is as it was before.", strerror(errno));
            tell("Not saved", s);
            fe_text_undo(&t);
            if (at >= t.n)
                at = t.n - 1;
        }
    }
    fe_text_free(&t);
}

// ---- Pictures ----

// As large as fits, in the middle, each point the average of what it covers
static void draw_picture(const stbi_uc *px, int w, int h)
{
    int tw = W, th = (int)((int64_t)h * W / w);
    if (th > H) {
        th = H;
        tw = (int)((int64_t)w * H / h);
    }
    if (tw < 1)
        tw = 1;
    if (th < 1)
        th = 1;
    if (w * 4 <= W && h * 4 <= H) { // a small one: whole steps, sharp
        int k = W / w < H / h ? W / w : H / h;
        tw = w * k;
        th = h * k;
    }
    int x0 = (W - tw) / 2, y0 = (H - th) / 2;
    memset(page, 0, sizeof(page));
    for (int y = 0; y < th; y++) {
        int sy = (int64_t)y * h / th, ey = (int64_t)(y + 1) * h / th;
        ey = ey > sy ? ey : sy + 1;
        for (int x = 0; x < tw; x++) {
            int sx = (int64_t)x * w / tw, ex = (int64_t)(x + 1) * w / tw;
            ex = ex > sx ? ex : sx + 1;
            unsigned r = 0, g = 0, b = 0, n = (ex - sx) * (ey - sy);
            for (int v = sy; v < ey; v++) {
                const stbi_uc *p = px + ((size_t)v * w + sx) * 3;
                for (int u = sx; u < ex; u++, p += 3) {
                    r += p[0];
                    g += p[1];
                    b += p[2];
                }
            }
            page[(y0 + y) * W + x0 + x] = CUI_RGB(r / n, g / n, b / n);
        }
    }
}

// Why it cannot be shown, or NULL when it is drawn
static const char *load_picture(const char *path)
{
    int w, h, n;
    if (!stbi_info(path, &w, &h, &n) || w < 1 || h < 1)
        return "This picture cannot be read";
    if ((int64_t)w * h > PICTURE_MAX)
        return "This picture is too large";
    stbi_uc *px = stbi_load(path, &w, &h, &n, 3);
    if (!px)
        return "This picture cannot be read";
    draw_picture(px, w, h);
    stbi_image_free(px);
    return NULL;
}

static void picture_screen(void)
{
    bool bar = true, load = true;
    char path[FE_PATH], s[400], name[300];
    int d = 0, at = 0, n = 0;
    const char *why = NULL;
    while (!quit) {
        if (load) {
            n = at = 0;
            for (int i = 0; i < list.n; i++)
                if (kind_of(list.item[i].name, list.item[i].dir) == PICTURE) {
                    n++;
                    if (i <= cur)
                        at = n;
                }
            why = fe_join(path, cwd, list.item[cur].name) ? load_picture(path) : "This picture cannot be read";
            if (why) {
                cui_rect(c, 0, 0, W, H, CUI_BG);
                cui_text(c, 320, 230, why, 22, CUI_WHITE, CUI_CENTER);
            }
            memcpy(under, page, sizeof(page));
            load = false;
        }
        memcpy(page, under, sizeof(page));
        if (bar) {
            for (int i = FOOT_Y * W; i < W * H; i++)
                page[i] = cui_mix(page[i], CUI_HEAD, 0.8f);
            int x = 20;
            if (n > 1)
                x += cui_hint(c, x, 456, "L/R", "Others", 18);
            x += cui_hint(c, x, 456, "A", "Hide the bar", 18);
            x += cui_hint(c, x, 456, "B", "Close", 18);
            snprintf(s, sizeof(s), "  %d of %d", at, n);
            int w = cui_text(c, 620, 456, s, 17, CUI_GREY, CUI_RIGHT);
            cui_text(c, 620 - w, 456, fit(list.item[cur].name, 17, 620 - w - x, name, sizeof(name)), 17, CUI_WHITE, CUI_RIGHT);
        }
        show();
        SDLKey k = wait_key(-1);
        if (k == SW_BTN_B || k == SW_BTN_MENU)
            return;
        if (k == SW_BTN_A)
            bar = !bar;
        d = k == SW_BTN_RIGHT || k == SW_BTN_DOWN || k == SW_BTN_R1 ? 1 : k == SW_BTN_LEFT || k == SW_BTN_UP || k == SW_BTN_L1 ? -1 : 0;
        if (d && n > 1) {
            do
                cur = (cur + d + list.n) % list.n;
            while (kind_of(list.item[cur].name, list.item[cur].dir) != PICTURE);
            load = true;
        }
    }
}

// ---- Scripts ----

static void run_script(const char *path)
{
    char dir[FE_PATH], s[1024];
    int st = 0;
    if (!ask("Run it?", "A script can change anything on the card. Run only one you know.", "Run"))
        return;
    fe_parent(path, dir);
    pid_t p = fork();
    if (p == 0) {
        int fd = open(log_path, O_WRONLY | O_CREAT | O_TRUNC, 0644);
        if (fd >= 0) {
            dup2(fd, 1);
            dup2(fd, 2);
        }
        snprintf(s, sizeof(s), "./%s", fe_base(path));
        if (chdir(dir) == 0)
            execlp("sh", "sh", s, (char *)NULL);
        _exit(127);
    }
    while (p > 0 && waitpid(p, &st, WNOHANG) == 0 && !quit)
        wait_key(50); // keys pressed meanwhile are the script's
    refresh(NULL);
    draw_browse();
    struct stat log;
    if (p > 0 && stat(log_path, &log) == 0 && log.st_size > 0 && log.st_size <= FE_TEXT_MAX)
        text_screen(log_path);
    else if (p > 0 && WIFEXITED(st) && WEXITSTATUS(st) == 0)
        tell("Done", "The script ended well.");
    else {
        snprintf(s, sizeof(s), "The script ended with error %d.", p > 0 && WIFEXITED(st) ? WEXITSTATUS(st) : -1);
        tell("Not done", s);
    }
}

static void open_one(void)
{
    char path[FE_PATH], s[300];
    if (cur >= list.n || !fe_join(path, cwd, list.item[cur].name))
        return;
    const char *name = list.item[cur].name;
    Kind k = kind_of(name, list.item[cur].dir);
    if (k == FOLDER)
        go(path, NULL);
    else if (k == PICTURE)
        picture_screen();
    else if (strcasecmp(extension(name), "sh") == 0) {
        const Choice l[] = {{.label = "Read"}, {.label = "Run"}};
        int a = menu(name, NULL, l, 2, 0);
        draw_browse();
        if (a == 0)
            text_screen(path);
        else if (a == 1) {
            run_script(path);
            snprintf(s, sizeof(s), "%s", fe_base(path));
            refresh(s); // it can have changed anything
        }
    }
    else if (k == TEXT)
        text_screen(path);
    else {
        // Of a kind not known: shown if it is a text
        FeText t = {0};
        const char *why = fe_text_read(&t, path);
        fe_text_free(&t);
        if (!why)
            text_screen(path);
        else {
            snprintf(s, sizeof(s), "Files of this kind (%.20s) are not opened here. X has what can be done with it.", *extension(name) ? extension(name) : "no extension");
            tell("Not opened here", s);
        }
    }
    if (cur < list.n && !list.item[cur].dir)
        list.item[cur].size = -1; // read again: the text can have changed
}

// ---- Recently deleted ----

typedef struct {
    FeGone *l;
    int n, done;
    bool back;
    char last[FE_PATH];
} Gone;

static void run_gone(FeWork *w, void *p)
{
    Gone *g = p;
    for (int i = 0; i < g->n && !fe_stopped(w); i++)
        if (g->l[i].mark) {
            if (!(g->back ? fe_restore(w, &g->l[i], g->last) : fe_empty(w, g->l[i].id)))
                break;
            g->done++;
        }
    fe_flush();
}

static void deleted_screen(void)
{
    char s[96];
    int at = 0, first = 0;
    const int shown = 7;
    FeGone *l = NULL;
    int n = fe_trash_list(&l);
    while (!quit) {
        int m = 0;
        for (int i = 0; i < n; i++)
            m += l[i].mark;
        if (at >= n)
            at = n ? n - 1 : 0;
        scroll_to(at, &first, shown, n);
        draw_head();
        cui_text(c, 20, 88, "Recently deleted", 20, CUI_WHITE, CUI_LEFT);
        if (m)
            snprintf(s, sizeof(s), "%d marked", m);
        cui_text(c, 620, 88, m ? s : items_text(n, s, sizeof(s)), 17, CUI_GREY, CUI_RIGHT);
        cui_rrect(c, 20, LIST_Y, 600, 312, 14, CUI_PANEL);
        for (int i = 0; i < shown && first + i < n; i++) {
            FeGone *g = &l[first + i];
            if (g->days == 0)
                snprintf(s, sizeof(s), "Today");
            else
                snprintf(s, sizeof(s), "%d day%s ago", g->days, g->days == 1 ? "" : "s");
            draw_row(i, g->name, kind_of(g->name, g->dir), s, first + i == at, m > 0, g->mark, false);
        }
        draw_scroll(first, shown, n, LIST_Y + 8, shown * ROW_H - 8);
        cui_text(c, 320, 402, n ? "Kept for 30 days, then the room is freed" : "Nothing here", 18, CUI_GREY, CUI_CENTER);
        if (n)
            FOOT("A", "Put back", "X", "Delete for good", "SELECT", "Mark", "B", "Back");
        else
            FOOT("B", "Back");
        show();
        SDLKey k = wait_key(-1);
        if (k == SW_BTN_B || k == SW_BTN_MENU)
            break;
        if (move(k, &at, n, shown) || !n)
            continue;
        if (k == SW_BTN_SELECT) {
            l[at].mark = !l[at].mark;
            at = at < n - 1 ? at + 1 : at;
        }
        if (k != SW_BTN_A && k != SW_BTN_X)
            continue;
        Gone g = {.l = l, .n = n, .back = k == SW_BTN_A};
        if (!g.back) {
            snprintf(s, sizeof(s), "All %d", n);
            const Choice o[] = {{.label = m ? "The marked ones" : "This one", .bad = true}, {.label = "All of them", .right = s, .bad = true}};
            int a = menu("Delete for good", NULL, o, 2, 0);
            if (a < 0)
                continue;
            for (int i = 0; a == 1 && i < n; i++)
                l[i].mark = true;
            m += a;
            if (!ask("Delete for good?", "This cannot be undone.", "Delete")) {
                for (int i = 0; a == 1 && i < n; i++)
                    l[i].mark = false;
                continue;
            }
        }
        if (!m)
            l[at].mark = true;
        JOB(j, run_gone, &g);
        bool ok = work(&j, g.back ? "Putting back" : "Deleting");
        free(l);
        n = fe_trash_list(&l);
        if (ok && g.back && g.done == 1) { // to where it is now
            char dir[FE_PATH];
            fe_parent(g.last, dir);
            go(dir, fe_base(g.last));
            break;
        }
    }
    free(l);
    refresh(NULL);
}

// ---- Find ----

typedef struct {
    char what[128];
    FeList l;
} Find;

static void run_find(FeWork *w, void *p)
{
    Find *f = p;
    fe_find(w, fe_root, f->what, hidden, &f->l, FOUND_MAX, 0);
}

static const char *good_find(const char *s) { return *s ? NULL : "Write a part of the name"; }

static void find_screen(void)
{
    static char what[128];
    Find f = {.what = ""};
    char s[256], t[300];
    int at = 0, first = 0;
    const int shown = 8;
    if (!keyboard("Part of the name", what, sizeof(what), strlen(what), good_find))
        return;
    snprintf(f.what, sizeof(f.what), "%s", what);
    draw_browse();
    JOB(j, run_find, &f);
    work(&j, "Looking for it");
    fe_list_sort(&f.l, FE_BY_NAME);
    while (!quit) {
        scroll_to(at, &first, shown, f.l.n);
        draw_head();
        snprintf(s, sizeof(s), "\"%s\"", what);
        cui_text(c, 20, 88, fit(s, 20, 400, t, sizeof(t)), 20, CUI_WHITE, CUI_LEFT);
        snprintf(s, sizeof(s), f.l.n >= FOUND_MAX ? "The first %d" : j.w.stop ? "%d found so far" : "%d found", f.l.n);
        cui_text(c, 620, 88, s, 17, CUI_GREY, CUI_RIGHT);
        cui_rrect(c, 20, LIST_Y, 600, 312, 14, CUI_PANEL);
        for (int i = 0; i < shown && first + i < f.l.n; i++) {
            FeItem *it = &f.l.item[first + i];
            char dir[FE_PATH];
            snprintf(dir, sizeof(dir), "%s", it->name);
            char *cut = strrchr(dir, '/');
            *(cut ? cut : dir) = 0;
            draw_row(i, fe_base(it->name), kind_of(it->name, it->dir), fit(*dir ? dir : "SD card", 17, 220, t, sizeof(t)), first + i == at, false, false, false);
        }
        draw_scroll(first, shown, f.l.n, LIST_Y + 8, shown * ROW_H - 8);
        if (f.l.n)
            FOOT("A", "Go to it", "Y", "Find again", "B", "Back");
        else {
            cui_text(c, 320, 264, "No file or folder has this in its name", 20, CUI_GREY, CUI_CENTER);
            FOOT("Y", "Find again", "B", "Back");
        }
        show();
        SDLKey k = wait_key(-1);
        if (k == SW_BTN_B || k == SW_BTN_MENU)
            break;
        if (k == SW_BTN_Y) {
            fe_list_free(&f.l);
            find_screen();
            return;
        }
        if (k == SW_BTN_A && f.l.n) {
            char path[FE_PATH], dir[FE_PATH];
            if (fe_join(path, fe_root, f.l.item[at].name)) {
                fe_parent(path, dir);
                go(dir, fe_base(path));
            }
            break;
        }
        move(k, &at, f.l.n, shown);
    }
    fe_list_free(&f.l);
}

static void go_to(void)
{
    static const char *const place[][2] = {{"SD card", ""}, {"Games", "Roms"}, {"Saves", "Saves"}, {"Screenshots", "Screenshots"}, {"Music and videos", "Media"}, {"Recently deleted", NULL}, {"Find a file", NULL}};
    char path[FE_PATH], s[32];
    Choice l[7];
    FeGone *g;
    int n = fe_trash_list(&g);
    free(g);
    for (int i = 0; i < 7; i++) {
        l[i] = (Choice){.label = place[i][0]};
        if (place[i][1] && place[i][1][0])
            l[i].off = !fe_join(path, fe_root, place[i][1]) || access(path, F_OK) != 0;
    }
    l[5].right = n ? items_text(n, s, sizeof(s)) : "Empty";
    int a = menu("Go to", NULL, l, 7, 0);
    if (a < 0)
        return;
    if (a == 5)
        deleted_screen();
    else if (a == 6)
        find_screen();
    else if (a == 0)
        go(fe_root, NULL);
    else if (fe_join(path, fe_root, place[a][1]))
        go(path, NULL);
}

static void up(void)
{
    char dir[FE_PATH], name[FE_PATH];
    snprintf(name, sizeof(name), "%s", fe_base(cwd));
    fe_parent(cwd, dir);
    go(dir, name);
}

static void run_tidy(FeWork *w, void *p)
{
    (void)p;
    fe_tidy(w, time(NULL));
}

static void browse(void)
{
    bool draw = true;
    JOB(j, run_tidy, NULL);
    go(fe_root, NULL);
    draw_browse();
    show();
    work(&j, "Freeing some room");
    while (!quit) {
        if (draw) {
            draw_browse();
            show();
            draw = false;
        }
        SDLKey k = wait_key(0);
        if (k == SDLK_UNKNOWN) {
            Uint32 start = SDL_GetTicks();
            bool more = false;
            while (SDL_GetTicks() - start < 60 && read_one())
                more = true;
            if (more) {
                draw = true;
                continue;
            }
            k = wait_key(-1);
        }
        if (quit)
            break;
        draw = true;
        if (move(k, &cur, list.n, rows_shown()))
            continue;
        if (k == SW_BTN_A)
            open_one();
        else if (k == SW_BTN_X && !nclip)
            actions();
        else if (k == SW_BTN_Y && nclip)
            paste();
        else if (k == SW_BTN_START)
            go_to();
        else if (k == SW_BTN_SELECT) {
            if (nclip)
                clip_clear();
            else if (list.n) {
                list.item[cur].mark = !list.item[cur].mark;
                cur = cur < list.n - 1 ? cur + 1 : cur;
            }
        }
        else if (k == SW_BTN_MENU)
            break;
        else if (k == SW_BTN_B) {
            if (marked())
                for (int i = 0; i < list.n; i++)
                    list.item[i].mark = false;
            else if (strcmp(cwd, fe_root) != 0)
                up();
            else
                break;
        }
    }
}

int main(int argc, char **argv)
{
    int by = 0, h = 0;
    if (argc > 1) // the tests, on a folder of the PC
        fe_root = argv[1];
    signal(SIGTERM, on_signal);
    signal(SIGINT, on_signal);
    if (SDL_Init(SDL_INIT_VIDEO) < 0) {
        fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
        return 1;
    }
    SDL_ShowCursor(SDL_DISABLE);
    SDL_EnableKeyRepeat(300, 50);
    screen = SDL_SetVideoMode(W, H, 32, SDL_SWSURFACE);
    if (!screen) {
        fprintf(stderr, "SDL_SetVideoMode: %s\n", SDL_GetError());
        SDL_Quit();
        return 1;
    }
    FILE *f = fopen(settings_path, "r");
    if (f) {
        if (fscanf(f, "%d %d", &by, &h) == 2 && by >= 0 && by <= 2) {
            sort_by = by;
            hidden = h != 0;
        }
        fclose(f);
    }
    browse();
    SDL_Quit();
    return 0;
}
