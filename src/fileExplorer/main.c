// File Explorer, made for RedOnion: one large list, in the look and the
// accent colour of the other apps. The work on the card is in files.h.
#define _GNU_SOURCE
#include <SDL/SDL.h>
#include <SDL/SDL_ttf.h>
#include <signal.h>
#include <sys/wait.h>

#include "theme/render/canvas_app.h"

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
#include "theme/render/canvas_picture.h"
#include "utils/back_key.h"

#include "files.h"
#include "text.h"
#include "archive.h"

#define LIST_Y 112
#define ROW_H 38
#define FOUND_MAX 500


static char cwd[FE_PATH];
static FeList list;
static int cur, top;
static FeSort sort_by;
static bool hidden, wrap = true; // wrap: long lines of a text on more rows

static char **clip; // what Copy or Move was asked for
static int nclip;
static bool clip_move;

static const char *settings_path = "/mnt/SDCARD/.tmp_update/config/fileExplorer", *place_path = "/mnt/SDCARD/.tmp_update/config/fileExplorer.place";
static const char *reader_path = "/mnt/SDCARD/App/EbookReader/launch.sh", *pdf_path = "/mnt/SDCARD/.tmp_update/bin/green/green";
static const char *awake_path = "/tmp/stay_awake", *log_path = "/tmp/file_explorer.log";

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

typedef enum { FOLDER, TEXT, PICTURE, ARCHIVE, BOOK, PDF, OTHER } Kind;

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
    return dir ? FOLDER : one_of(e, text) ? TEXT : one_of(e, picture) ? PICTURE : one_of(e, archive) ? ARCHIVE : !strcasecmp(e, "epub") ? BOOK : !strcasecmp(e, "pdf") ? PDF : OTHER;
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

// ---- Parts of the screens ----

static void draw_head(void)
{
    cui_rect(c, 0, 0, W, H, CUI_BG);
    cui_header(c, "archive", "File Explorer", NULL, cui_batteryLevel());
    cui_rrect(c, 16, 14, 32, 32, 8, CUI_ACCENT);
    cui_rrect(c, 22, 21, 10, 7, 2.5f, cui_mix(CUI_WHITE, CUI_ACCENT, 0.25f));
    cui_rrect(c, 22, 24, 20, 14, 3, CUI_WHITE);
}

static char script_end[64]; // how it ended, over what it wrote

// Where we are: the folders before in grey, the last in white
static void draw_path(const char *path, const char *right)
{
    char before[FE_PATH + 16] = "", last[300], s[300];
    const char *rel = strcmp(path, log_path) ? fe_relative(path) : script_end;
    if (*rel) {
        const char *base = fe_base(rel);
        size_t n = fe_inside(fe_root, path) ? snprintf(before, sizeof(before), "SD card / ") : 0;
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
    // The card gives "SAVES" back as "saves"
    for (int same = 0; name && same < 2; same++)
        for (int i = 0; i < list.n; i++)
            if ((same ? strcmp : strcasecmp)(list.item[i].name, name) == 0)
                cur = i;
}

static void run_sizes(FeWork *w, void *p)
{
    (void)p;
    for (int i = 0; i < list.n && !fe_stopped(w); i++) {
        if (list.item[i].size < 0)
            fe_item_read(cwd, &list.item[i]);
        fe_step(w, list.item[i].name, 1, 0);
    }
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
    while (!fe_list_read(&list, cwd, hidden, FE_BY_NAME) && strcmp(cwd, fe_root) != 0)
        fe_parent(cwd, cwd);
    if (sort_by != FE_BY_NAME) { // seconds for thousands of them: B stops it
        JOB(j, run_sizes, NULL);
        if (list.n < 100)
            run_sizes(&j.w, NULL);
        else
            work(&j, "Looking at the files");
        fe_list_sort(&list, sort_by);
    }
    if (cur >= list.n)
        cur = list.n ? list.n - 1 : 0;
    select_name(name);
}

// The marked ones of the folders left, to be marked when back there
static char **kept;
static int nkept;

static void marks_keep(void)
{
    char path[FE_PATH];
    for (int i = 0; i < list.n; i++) {
        char **more, *one;
        if (!list.item[i].mark || !fe_join(path, cwd, list.item[i].name) || !(more = realloc(kept, (nkept + 1) * sizeof(*kept))))
            continue;
        kept = more;
        if ((one = strdup(path)))
            kept[nkept++] = one;
    }
}

static void marks_back(void)
{
    int n = 0, i = 0;
    for (int k = 0; k < nkept; k++) {
        char dir[FE_PATH];
        fe_parent(kept[k], dir);
        if (strcmp(dir, cwd) != 0) {
            kept[n++] = kept[k];
            continue;
        }
        // Mostly in the order of the list: looked for from the last one found
        for (int left = list.n; left > 0; left--, i++) {
            i = i < list.n ? i : 0;
            if (strcmp(list.item[i].name, fe_base(kept[k])) == 0) {
                list.item[i].mark = true;
                break;
            }
        }
        free(kept[k]);
    }
    nkept = n;
}

static void go(const char *path, const char *name)
{
    marks_keep();
    snprintf(cwd, sizeof(cwd), "%s", path);
    cur = top = 0;
    refresh(name ? name : "");
    marks_back();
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
            it->count = fe_count(path, hidden), it->unseen = it->count || hidden ? 0 : fe_count(path, true);
        else
            it->count = 0;
        return true;
    }
    for (int i = 0; i < list.n; i++) // the marked ones, for their sum
        if (list.item[i].mark && list.item[i].size < 0) {
            fe_item_read(cwd, &list.item[i]);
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

// Not "empty" when what is in it is only hidden: it could be deleted for that
static const char *unseen(int n, const char *some, const char *none, char *s, size_t room)
{
    if (!n)
        return none;
    snprintf(s, room, some, n);
    return s;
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
            if (list.item[i].mark) // not all read yet: without the sum
                bytes = bytes < 0 || list.item[i].dir || list.item[i].size < 0 ? -1 : bytes + list.item[i].size;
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
        cui_text(c, 320, LIST_Y + shown * ROW_H / 2, unseen(fe_count(cwd, true), "Only hidden files here: %d", "This folder is empty", s, sizeof(s)), 20, CUI_GREY, CUI_CENTER);
    for (int i = 0; i < shown && top + i < list.n; i++) {
        FeItem *it = &list.item[top + i];
        bool locked = fe_join(path, cwd, it->name) && strcmp(cwd, fe_root) == 0 && fe_system(path);
        const char *right = "";
        if (it->dir)
            right = it->count > 0 ? items_text(it->count, s, sizeof(s)) : it->count == 0 ? unseen(it->unseen, "%d hidden", "0 items", s, sizeof(s)) : "";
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
        FOOT("Y", clip_move ? "Move" : "Paste", "X", "New folder", "START", "Go to", "SELECT", "Cancel");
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
    bool merge = false, replace = true;
    snprintf(m.dir, sizeof(m.dir), "%s", cwd);
    for (int i = 0; i < nclip; i++) {
        const char *no = fe_exists(clip[i]) ? fe_cannot_go(clip[i], cwd) : "It is not there any more";
        if (no) {
            snprintf(s, sizeof(s), "%.200s: %s", fe_base(clip[i]), no);
            tell("Not here", s);
            return;
        }
        clashes += fe_clash(clip[i], cwd);
        fe_clash_can(clip[i], cwd, &merge, &replace);
    }
    if (!sure(cwd))
        return;
    if (clashes) {
        // Merge first: what is only in the folder there stays
        static const FeClash what[] = {FE_MERGE, FE_KEEP_BOTH, FE_REPLACE};
        const Choice l[] = {{.label = "Merge", .right = "Old files: Recently deleted"}, {.label = "Keep both"}, {.label = "Replace", .right = "Old: Recently deleted"}};
        if (clashes == 1)
            snprintf(s, sizeof(s), "The same name is here");
        else
            snprintf(s, sizeof(s), "%d names are here already", clashes);
        draw_browse();
        int a = menu(s, NULL, l + !merge, 1 + merge + replace, 0);
        if (a < 0)
            return;
        m.how = what[a + !merge];
        for (int i = 0; m.how == FE_MERGE && i < nclip; i++) {
            char there[FE_PATH];
            draw_browse();
            if (fe_taken(cwd, fe_base(clip[i]), clip[i], there) && strcmp(cwd, there) && fe_system(there) && !sure(there))
                return;
        }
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

// ---- Archives ----

typedef struct {
    const char *path;
    ArSaid is;
    ArEnd end;
    bool ok;
    char made[FE_PATH];
} Archive;

static void run_look(FeWork *w, void *p)
{
    Archive *a = p;
    a->ok = ar_look(w, a->path, &a->is);
}

static void run_extract(FeWork *w, void *p)
{
    Archive *a = p;
    a->end = ar_extract(w, a->path, a->made);
}

static void extract_one(const char *path)
{
    static const char *const why[] = {[AR_PASSWORD] = "It has a password: it cannot be opened here.",
                                      [AR_FULL] = "The card is full. Nothing of it was left.",
                                      [AR_NAMES] = "The names in it have letters of an old kind that the card cannot take. Extract it on a PC.",
                                      [AR_DAMAGED] = "It is damaged, or of a kind that cannot be opened here."};
    char s[400], t[2][32];
    Archive a = {.path = path};
    JOB(look, run_look, &a);
    if (!work(&look, "Looking in the archive"))
        return;
    draw_browse();
    if (!a.ok) {
        tell("Not extracted", why[a.is.password ? AR_PASSWORD : AR_DAMAGED]);
        return;
    }
    const int64_t space = fe_space(NULL), need = a.is.size + 4 * 1024 * 1024;
    if (space >= 0 && need > space) {
        snprintf(s, sizeof(s), "This needs %s and the card has %s free. \"Recently deleted\", in Go to, may hold some more.",
                 size_text(a.is.size, t[0], 32), size_text(space, t[1], 32));
        tell("Not enough room", s);
        return;
    }
    if (a.is.count > 0)
        snprintf(s, sizeof(s), "%s, %s. It goes in a new folder here, and the archive stays.", items_text(a.is.count, t[0], 32), size_text(a.is.size, t[1], 32));
    else
        snprintf(s, sizeof(s), "It goes in a new folder here, and the archive stays.");
    if (!ask("Extract it?", s, "Extract") || !sure(cwd))
        return;
    draw_browse();
    JOB(j, run_extract, &a);
    j.w.bytes_total = a.is.size;
    work(&j, "Extracting");
    if (quit)
        return;
    refresh(a.end <= AR_PART ? fe_base(a.made) : NULL);
    draw_browse();
    if (a.end == AR_PART)
        tell("Not all of it", "Some files are damaged, or have a name that the card cannot take. The others are in the folder.");
    else if (a.end == AR_STOPPED)
        tell("Stopped", "Nothing of it was left on the card.");
    else if (a.end != AR_DONE)
        tell("Not extracted", why[a.end]);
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
    snprintf(s, sizeof(s), "%d %d %d\n", sort_by, hidden, wrap);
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

// Kept for the last letters seen: a line of 4 MB is measured whole
static int letter_width(const char *s, int bytes)
{
    static struct {
        uint32_t letter;
        int w;
    } known[1024];
    uint32_t u = 0;
    memcpy(&u, s, bytes);
    const int i = (u ^ u >> 9 ^ u >> 14) & 1023;
    if (known[i].letter != u) {
        char one[5] = "", out[16];
        memcpy(one, s, bytes);
        clean(one, 0, out, sizeof(out));
        known[i].w = cui_text_width(out, 20);
        known[i].letter = u;
    }
    return known[i].w;
}

static void text_screen(const char *path)
{
    FeText t = {0};
    char s[640], num[32];
    const char *why = fe_text_read(&t, path);
    int at = 0, first = 0, aside = 0;
    const int shown = 9;
    FeTop up_to = {0, 0};
    bool asked = false;
    if (why) {
        snprintf(s, sizeof(s), "%.200s: %s.", fe_base(path), why);
        tell("Cannot be shown", s);
        return;
    }
    while (!quit) {
        draw_head();
        snprintf(num, sizeof(num), "Line %d of %d", at + 1, t.n);
        draw_path(path, num);
        cui_rrect(c, 20, LIST_Y, 600, 312, 14, CUI_PANEL);
        // Wrapped, the room for the numbers is the same all along the text
        scroll_to(at, &first, shown, t.n);
        snprintf(num, sizeof(num), "%d", wrap ? t.n : first + shown);
        int x = 40 + cui_text_width(num, 16);
        const int room = 596 - x;
        if (wrap) {
            fe_wrap_show(&t, &up_to, at, shown, room, letter_width);
            first = up_to.line;
        }
        for (int l = first, row = -up_to.skip; wrap && l < t.n && row < shown; l++) {
            const char *line = t.line[l];
            const int rows = fe_wrap_rows(line, room, letter_width), from = row < 0 ? 0 : row, to = row + rows > shown ? shown : row + rows;
            if (l == at)
                cui_rrect(c, 24, LIST_Y + 4 + from * 34, 592, (to - from) * 34 - 2, 8, CUI_ACCENT);
            for (int b = 0, i = 0; i < rows && row < shown; i++, row++) {
                const int e = fe_wrap_next(line, b, room, letter_width), cy = LIST_Y + 20 + row * 34;
                if (row >= 0) {
                    char part[640];
                    snprintf(part, sizeof(part), "%.*s", e - b, line + b);
                    clean(part, 0, s, sizeof(s));
                    cui_text(c, x + 14, cy, s, 20, CUI_WHITE, CUI_LEFT);
                    snprintf(num, sizeof(num), "%d", l + 1);
                    if (i == 0)
                        cui_text(c, x, cy, num, 16, l == at ? CUI_WHITE : CUI_DIM, CUI_RIGHT);
                }
                b = e;
            }
        }
        for (int i = 0; !wrap && i < shown && first + i < t.n; i++) {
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
        FOOT("A", "Edit line", "X", "Line actions", "Y", wrap ? "No wrap" : "Wrap", "B", "Close");
        show();
        SDLKey k = wait_key(-1);
        if (k == SW_BTN_B || k == SW_BTN_MENU)
            break;
        if (k == SW_BTN_Y) {
            wrap = !wrap;
            aside = 0;
            up_to = (FeTop){first, 0};
            save_settings();
            continue;
        }
        if (wrap && (k == SW_BTN_UP || k == SW_BTN_DOWN)) {
            fe_wrap_move(&t, &up_to, &at, k == SW_BTN_UP ? -1 : 1, shown, room, letter_width);
            continue;
        }
        if (wrap && (k == SW_BTN_LEFT || k == SW_BTN_RIGHT || k == SW_BTN_L1 || k == SW_BTN_R1)) {
            fe_wrap_page(&t, &up_to, &at, k == SW_BTN_LEFT || k == SW_BTN_L1 ? -1 : 1, shown, room, letter_width);
            continue;
        }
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

// Why it cannot be shown, or NULL when it is drawn
static const char *load_picture(const char *path)
{
    int w, h, tw, th;
    const char *why;
    unsigned char *px = picture_read(path, CUI_RGB(0, 0, 0), &w, &h, &why);
    if (!px)
        return why;
    picture_size(w, h, W, H, &tw, &th);
    memset(page, 0, sizeof(page));
    picture_scale(px, w, h, page + (H - th) / 2 * W + (W - tw) / 2, W, tw, th);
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
                x += cui_hint(c, x, 456, "L/R", "Others", 20);
            x += cui_hint(c, x, 456, "A", "Hide the bar", 20);
            x += cui_hint(c, x, 456, "B", "Close", 20);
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
    draw_head();
    cui_text(c, 320, 225, fit(fe_base(path), 24, 560, s, 300), 24, CUI_WHITE, CUI_CENTER);
    cui_text(c, 320, 260, "It is running", 18, CUI_GREY, CUI_CENTER);
    FOOT("MENU", "Stop it");
    show();
    pid_t p = fork();
    if (p == 0) {
        setpgid(0, 0); // with what it starts, to stop them all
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
    if (p > 0)
        setpgid(p, p);
    int stop = 0; // asked first, then made to
    Uint32 since = 0;
    while (p > 0 && waitpid(p, &st, WNOHANG) == 0) {
        const SDLKey k = quit ? SDLK_UNKNOWN : wait_key(50); // the others are the script's
        if (quit)
            SDL_Delay(50);
        if (!stop && (quit || k == SW_BTN_MENU)) {
            kill(-p, SIGTERM);
            stop = 1;
            since = SDL_GetTicks();
        }
        else if (stop == 1 && SDL_GetTicks() - since > 1500) {
            kill(-p, SIGKILL);
            stop = 2;
        }
    }
    if (quit)
        return;
    refresh(NULL);
    draw_browse();
    struct stat log;
    const int error = p > 0 && WIFEXITED(st) ? WEXITSTATUS(st) : -1;
    if (error > 0)
        snprintf(script_end, sizeof(script_end), "Error %d. What the script wrote", error);
    else
        snprintf(script_end, sizeof(script_end), "%sWhat the script wrote", stop ? "Stopped. " : error ? "Not ended well. " : "");
    if (p > 0 && stat(log_path, &log) == 0 && log.st_size > 0 && log.st_size <= FE_TEXT_MAX)
        text_screen(log_path);
    else if (error == 0)
        tell("Done", "The script ended well.");
    else if (stop)
        tell("Stopped", "The script was stopped before its end.");
    else {
        snprintf(s, sizeof(s), "The script ended with error %d.", error);
        tell("Not done", s);
    }
}

// Another app shows it: the screen is left to that one meanwhile. libs: a
// folder of libraries it wants before the others, or NULL.
static void open_in(const char *program, const char *libs, const char *missing, const char *path)
{
    if (access(program, F_OK) != 0) {
        tell("Not installed", missing);
        return;
    }
    SDL_Quit();
    pid_t p = fork();
    if (p == 0) {
        char all[1024];
        const char *were = getenv("LD_LIBRARY_PATH");
        snprintf(all, sizeof(all), "%s:%s", libs ? libs : "", were ? were : "/lib");
        if (libs)
            setenv("LD_LIBRARY_PATH", all, 1);
        execlp("sh", "sh", program, path, (char *)NULL);
        _exit(127);
    }
    int st;
    while (p > 0 && waitpid(p, &st, 0) < 0 && errno == EINTR && !quit)
        ;
    if (!app_open())
        quit = 1;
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
    else if (k == BOOK)
        open_in(reader_path, NULL, "Install Ebook Reader from the Package Manager to read this book.", path);
    else if (k == PDF)
        open_in(pdf_path, "/mnt/SDCARD/.tmp_update/lib/parasyte", "The program that shows PDF files is not on this card.", path);
    else if (k == ARCHIVE)
        extract_one(path);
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
            if (!(g->back ? fe_restore(w, &g->l[i], g->last) : fe_empty(w, &g->l[i])))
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
    w->error[0] = 0; // one that cannot go is not told at each start
}

static void browse(void)
{
    bool draw = true;
    BackKey back = {0};
    char dir[FE_PATH], name[FE_PATH];
    JOB(j, run_tidy, NULL);
    // Where it was left. That folder gone: the nearest one still there
    if (fe_place_read(place_path, dir, name))
        go(dir, name);
    else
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
            const WorkState work_state = input_wait_work(read_one, 60);
            draw = work_state == WORK_MORE;
            if (work_state != WORK_DONE)
                continue;
            k = wait_key(-1);
        }
        if (quit)
            break;
        draw = true;
        if (move(k, &cur, list.n, rows_shown()))
            continue;
        if (k == SW_BTN_A) {
            open_one();
            back_leaves(&back, SDL_GetTicks(), false); // the B that closed it
        }
        else if (k == SW_BTN_X && nclip)
            new_folder(); // where to put them
        else if (k == SW_BTN_X)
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
            const bool top_dir = !marked() && strcmp(cwd, fe_root) == 0;
            if (back_leaves(&back, SDL_GetTicks(), top_dir))
                break;
            if (marked())
                for (int i = 0; i < list.n; i++)
                    list.item[i].mark = false;
            else if (!top_dir)
                up();
        }
    }
}

int main(int argc, char **argv)
{
    int by = 0, h = 0, wrapped = 1;
    if (argc > 1) // the tests, on a folder of the PC
        fe_root = argv[1];
    if (!app_open())
        return 1;
    FILE *f = fopen(settings_path, "r");
    if (f) {
        if (fscanf(f, "%d %d %d", &by, &h, &wrapped) >= 2 && by >= 0 && by <= 2) {
            sort_by = by;
            hidden = h != 0;
            wrap = wrapped != 0;
        }
        fclose(f);
    }
    browse();
    fe_place_write(place_path, cwd, cur < list.n ? list.item[cur].name : "");
    SDL_Quit();
    return 0;
}
