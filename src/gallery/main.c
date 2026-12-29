// Gallery: the screenshots, nine at a time, one as large as the screen, or
// one after the other. What is deleted goes to File Explorer's Recently
// deleted, and can be put back from there.
#define _GNU_SOURCE
#include <SDL/SDL.h>

#include "theme/render/canvas_app.h"

#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STBI_NO_LINEAR
#define STBI_MAX_DIMENSIONS 16384
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wsign-compare"
#include "../pngresize/stb_image.h"
#pragma GCC diagnostic pop
#include "theme/render/canvas_picture.h"
#include "utils/back_key.h"

#include "../fileExplorer/files.h"
#include "pictures.h"

#ifndef GALLERY_ROOT
#define GALLERY_ROOT "/mnt/SDCARD"
#endif
#define COLS 3
#define SHOWN 9
#define SHOW_MS 4000

static const char *settings_path = GALLERY_ROOT "/.tmp_update/config/gallery", *awake_path = "/tmp/stay_awake";
static char dir[FE_PATH] = GALLERY_ROOT "/Screenshots";
static FeList list;
static int at, first;
static bool by_name;

static void draw_head(void)
{
    char s[60] = "";
    if (list.n)
        snprintf(s, sizeof(s), "%d of %d", at + 1, list.n);
    cui_rect(c, 0, 0, W, H, CUI_BG);
    cui_header(c, "image", "Gallery", s[0] ? s : NULL, cui_batteryLevel());
}

static bool is_picture(const char *name)
{
    const char *dot = strrchr(name, '.');
    return dot && (!strcasecmp(dot, ".png") || !strcasecmp(dot, ".jpg") || !strcasecmp(dot, ".jpeg"));
}

static void path_of(int i, char *out)
{
    if (!fe_join(out, dir, list.item[i].name))
        out[0] = 0;
}

static void read_list(void)
{
    char was[300] = "";
    int n = 0;
    if (at < list.n)
        snprintf(was, sizeof(was), "%s", list.item[at].name);
    FeList before = list;
    list = (FeList){0};
    fe_list_read(&list, dir, false, by_name ? FE_BY_NAME : FE_BY_DATE);
    fe_marks_from(&list, &before);
    fe_list_free(&before);
    for (int i = 0; i < list.n; i++)
        if (!list.item[i].dir && is_picture(list.item[i].name))
            list.item[n++] = list.item[i];
        else
            free(list.item[i].name);
    list.n = n;
    at = at < n ? at : n ? n - 1 : 0;
    for (int i = 0; i < n; i++)
        if (strcmp(list.item[i].name, was) == 0)
            at = i;
}

static int marked(void)
{
    int n = 0;
    for (int i = 0; i < list.n; i++)
        n += list.item[i].mark;
    return n;
}

static void put(const GpPicture *p, int x, int y, int bw, int bh)
{
    x += (bw - p->w) / 2;
    y += (bh - p->h) / 2;
    for (int j = 0; j < p->h; j++)
        memcpy(page + (y + j) * W + x, p->px + j * p->w, p->w * 4);
}

// A key, or SDLK_UNKNOWN when a picture has been read or after ms (-1: no end)
static SDLKey wait_picture(int ms)
{
    static unsigned had;
    const Uint32 from = SDL_GetTicks();
    while (!quit) {
        pthread_mutex_lock(&gp.lock);
        const bool fresh = had != gp.fresh;
        had = gp.fresh;
        pthread_mutex_unlock(&gp.lock);
        if (fresh)
            break;
        const SDLKey k = wait_key(10);
        if (k != SDLK_UNKNOWN || (ms >= 0 && SDL_GetTicks() - from >= (Uint32)ms))
            return k;
    }
    return SDLK_UNKNOWN;
}

// ---- What can be done ----

static void go(FeWork *w, bool done)
{
    char s[600];
    fe_flush();
    if (!done) {
        snprintf(s, sizeof(s), "%s.", w->error);
        tell("Not done", s);
    }
}

// How far a long one is, from a quarter of a second on. false: B, stop here
static bool go_on(int done, int n, Uint32 since)
{
    static Uint32 drawn;
    static bool shown;
    char s[60];
    if (!done)
        shown = false;
    const Uint32 now = SDL_GetTicks();
    if (now - since < 250 || (shown && now - drawn < 100))
        return !shown || wait_key(0) != SW_BTN_B;
    if (!shown) {
        draw_head(); // not the question behind it
        dim();
    }
    shown = true;
    drawn = now;
    memcpy(page, under, sizeof(page));
    cui_rrect(c, 70, 176, 500, 124, 16, CUI_PANEL);
    cui_text(c, 96, 210, "Deleting", 24, CUI_WHITE, CUI_LEFT);
    cui_progress(c, 96, 238, 448, 12, (float)done / n);
    snprintf(s, sizeof(s), "%d of %d", done, n);
    cui_text(c, 96, 272, s, 18, CUI_GREY, CUI_LEFT);
    FOOT("B", "Stop");
    show();
    return wait_key(0) != SW_BTN_B;
}

static void remove_them(bool all_marked)
{
    static FeWork w;
    char s[200], path[FE_PATH];
    const int n = all_marked ? marked() : 1;
    bool done = true;
    if (n == 1)
        strcpy(s, "It can be put back for 30 days from Recently deleted, in File Explorer.");
    else
        snprintf(s, sizeof(s), "%d pictures. They can be put back for 30 days from Recently deleted, in File Explorer.", n);
    if (!ask(n == 1 ? "Delete this picture?" : "Delete the marked ones?", s, "Delete"))
        return;
    fe_work_init(&w);
    const Uint32 since = SDL_GetTicks();
    for (int i = 0, gone = 0; i < list.n && done && !quit; i++) {
        if (all_marked ? !list.item[i].mark : i != at)
            continue;
        if (!go_on(gone++, n, since))
            break;
        path_of(i, path);
        gp_forget(path);
        done = fe_trash(&w, path);
    }
    go(&w, done);
    read_list();
}

static const char *good_name(const char *s)
{
    return fe_bad_name(s);
}

static void rename_it(void)
{
    static FeWork w;
    char name[256], path[FE_PATH], to[FE_PATH];
    const char *dot = strrchr(list.item[at].name, '.');
    snprintf(name, sizeof(name), "%.*s", (int)(dot - list.item[at].name), list.item[at].name);
    if (!keyboard("New name", name, 200, strlen(name), good_name))
        return;
    strcat(name, dot);
    if (strcmp(name, list.item[at].name) == 0)
        return;
    path_of(at, path);
    gp_forget(path);
    fe_work_init(&w);
    const bool done = fe_rename(&w, path, name, to);
    if (done) {
        char *copy = strdup(name);
        if (copy) {
            free(list.item[at].name);
            list.item[at].name = copy;
        }
    }
    go(&w, done);
    read_list();
}

static void actions(bool grid)
{
    const int n = marked();
    char s[40];
    // With some marked, those: SELECT goes on to the next one, and "Delete"
    // was about that (Guigacmt)
    const bool many = grid && n;
    snprintf(s, sizeof(s), "Delete the %d marked", n);
    const Choice l[] = {{.label = "Rename"}, {.label = many ? s : "Delete", .bad = true}, {.label = list.item[at].mark ? "Take the mark away" : "Mark"}, {.label = n == list.n ? "Mark none" : "Mark all"}, {.label = "Order", .right = by_name ? "By name" : "Newest first"}};
    char title[300];
    snprintf(title, sizeof(title), "%s", list.item[at].name);
    const int a = menu(title, NULL, l, grid ? 5 : 3, 0);
    if (a == 0)
        rename_it();
    else if (a == 1)
        remove_them(many);
    else if (a == 2)
        list.item[at].mark = !list.item[at].mark;
    else if (a == 3)
        for (int i = 0; i < list.n; i++)
            list.item[i].mark = n != list.n;
    else if (a == 4) {
        by_name = !by_name;
        FILE *f = fopen(settings_path, "w");
        if (f) {
            fprintf(f, "%d\n", by_name);
            fclose(f);
        }
        read_list();
    }
}

// ---- One picture ----

static void ask_large(char paths[3][FE_PATH])
{
    GpWant w[3];
    int n = 0;
    for (int i = 0; i < 3 && i < list.n; i++) { // this, the next, the one before
        path_of((at + (i == 2 ? list.n - 1 : i)) % list.n, paths[i]);
        w[n++] = (GpWant){paths[i], true};
    }
    gp_ask(w, n);
}

static void one(bool showing)
{
    static char paths[3][FE_PATH];
    char s[300], day[40];
    bool bar = !showing;
    int asked = -1;
    Uint32 since = SDL_GetTicks();
    const bool awake = showing && access(awake_path, F_OK) != 0; // no standby meanwhile
    FILE *f = awake ? fopen(awake_path, "w") : NULL;
    if (f)
        fclose(f);
    while (!quit && list.n) {
        if (asked != at) {
            gp_ask(NULL, 0);
            ask_large(paths);
            asked = at;
        }
        cui_rect(c, 0, 0, W, H, CUI_RGB(0, 0, 0));
        pthread_mutex_lock(&gp.lock);
        const GpPicture *p = gp_find(paths[0], true);
        const bool there = p != NULL;
        if (p && p->px)
            put(p, 0, 0, W, H);
        else if (p)
            cui_text(c, 320, 230, p->why, 22, CUI_WHITE, CUI_CENTER);
        else if ((p = gp_find(paths[0], false)) && p->px) { // the small one meanwhile
            int tw, th;
            picture_size(p->w * 10, p->h * 10, W, H, &tw, &th);
            for (int y = 0; y < th; y++)
                for (int x = 0; x < tw; x++)
                    page[((H - th) / 2 + y) * W + (W - tw) / 2 + x] = p->px[y * p->h / th * p->w + x * p->w / tw];
        }
        pthread_mutex_unlock(&gp.lock);
        if (bar) {
            FeItem *it = &list.item[at];
            cui_rect(c, 0, 0, W, 44, CUI_HEAD);
            cui_rect(c, 0, FOOT_Y, W, H - FOOT_Y, CUI_HEAD);
            if (it->size < 0)
                fe_item_read(dir, it);
            const time_t t = it->time;
            const struct tm *d = localtime(&t);
            if (!d || d->tm_year < 100 || !strftime(day, sizeof(day), "%d %b %Y, %H:%M", d)) // 1980: no clock then
                day[0] = 0;
            const int w = cui_text(c, 620, 22, day, 17, CUI_GREY, CUI_RIGHT);
            cui_text(c, 20, 22, fit(it->name, 20, 580 - w, s, sizeof(s)), 20, CUI_WHITE, CUI_LEFT);
            int x = 20;
            if (list.n > 1)
                x += cui_hint(c, x, 456, "L/R", "Others", 20);
            x += cui_hint(c, x, 456, "X", "Actions", 20);
            x += cui_hint(c, x, 456, "A", "Hide", 20);
            cui_hint(c, x, 456, "B", "Back", 20);
            snprintf(s, sizeof(s), "%d of %d", at + 1, list.n);
            cui_text(c, 620, 456, s, 17, CUI_GREY, CUI_RIGHT);
        }
        show();
        const int left = SHOW_MS - (int)(SDL_GetTicks() - since);
        const SDLKey k = wait_picture(!showing ? -1 : left > 0 ? left : 0);
        if (k == SDLK_UNKNOWN) {
            if (showing && there && SDL_GetTicks() - since >= SHOW_MS) {
                at = (at + 1) % list.n;
                since = SDL_GetTicks();
            }
            continue;
        }
        if (k == SW_BTN_B || k == SW_BTN_MENU || (showing && k == SW_BTN_START))
            break;
        since = SDL_GetTicks();
        if (k == SW_BTN_A)
            bar = !bar;
        else if (k == SW_BTN_X && !showing) {
            actions(false);
            asked = -1;
        }
        else if (k == SW_BTN_RIGHT || k == SW_BTN_DOWN || k == SW_BTN_R1)
            at = (at + 1) % list.n;
        else if (k == SW_BTN_LEFT || k == SW_BTN_UP || k == SW_BTN_L1)
            at = (at + list.n - 1) % list.n;
    }
    if (awake)
        unlink(awake_path);
}

// ---- All of them ----

static void draw_grid(void)
{
    static char paths[27][FE_PATH];
    GpWant w[27];
    int n = 0;
    gp_ask(NULL, 0); // the names below change
    // The ones on the screen, then those of the next rows, then before
    for (int k = 0; k < 3; k++)
        for (int i = 0; i < SHOWN; i++) {
            const int p = first + i + (k == 1 ? SHOWN : k == 2 ? -SHOWN : 0);
            if (p >= 0 && p < list.n) {
                path_of(p, paths[n]);
                w[n] = (GpWant){paths[n], false};
                n++;
            }
        }
    gp_ask(w, n);
    draw_head();
    for (int i = 0; i < SHOWN && first + i < list.n; i++) {
        const FeItem *it = &list.item[first + i];
        const int x = 32 + i % COLS * 200, y = 70 + i / COLS * 121;
        const bool sel = first + i == at;
        if (sel)
            cui_rrect(c, x - 6, y - 5, GP_W + 12, GP_H + 10, 10, CUI_ACCENT);
        pthread_mutex_lock(&gp.lock);
        const GpPicture *p = gp_find(paths[i], false);
        if (p && p->px)
            put(p, x, y, GP_W, GP_H);
        else
            cui_rrect(c, x, y, GP_W, GP_H, 6, CUI_PANEL);
        if (p && !p->px)
            cui_text(c, x + GP_W / 2, y + GP_H / 2, strcmp(p->why, PICTURE_TOO_LARGE) == 0 ? "Too large" : "Damaged", 17, CUI_GREY, CUI_CENTER);
        pthread_mutex_unlock(&gp.lock);
        if (it->mark) {
            cui_rrect(c, x + GP_W - 27, y + 3, 24, 24, 7, CUI_ACCENT);
            draw_mark(x + GP_W - 25, y + 15, true, true);
        }
    }
    draw_scroll(first / COLS, SHOWN / COLS, (list.n + COLS - 1) / COLS, 70, 352);
    FOOT("A", "Open", "X", "Actions", "START", "Slideshow", "B", marked() ? "Unmark" : "Exit");
}

int main(int argc, char **argv)
{
    if (argc > 1 && realpath(argv[1], dir) == NULL)
        return 1;
    fe_root = GALLERY_ROOT;
    if (!app_open())
        return 1;
    FILE *f = fopen(settings_path, "r");
    if (f) {
        by_name = fgetc(f) == '1';
        fclose(f);
    }
    if (!gp_open())
        return 1;
    read_list();
    BackKey back = {0};
    while (!quit) {
        if (!list.n) {
            draw_head();
            cui_text(c, 320, 225, "No screenshots yet", 24, CUI_WHITE, CUI_CENTER);
            cui_text(c, 320, 260, "MENU + POWER takes one, in a game or in the menus", 18, CUI_GREY, CUI_CENTER);
            FOOT("B", "Exit");
            show();
            const SDLKey k = wait_key(-1);
            if (k == SW_BTN_B || k == SW_BTN_MENU)
                break;
            continue;
        }
        if (at / COLS < first / COLS)
            first = at / COLS * COLS;
        if (at / COLS > first / COLS + SHOWN / COLS - 1)
            first = (at / COLS - SHOWN / COLS + 1) * COLS;
        draw_grid();
        show();
        const SDLKey k = wait_picture(-1);
        if (k == SW_BTN_MENU)
            break;
        if (k == SW_BTN_B) {
            if (back_leaves(&back, SDL_GetTicks(), !marked()))
                break;
            for (int i = 0; i < list.n; i++)
                list.item[i].mark = false;
        }
        else if (k == SW_BTN_A || k == SW_BTN_START) {
            one(k == SW_BTN_START);
            back_leaves(&back, SDL_GetTicks(), false); // the B that closed it
        }
        else if (k == SW_BTN_X)
            actions(true);
        else if (k == SW_BTN_SELECT) {
            list.item[at].mark = !list.item[at].mark;
            at = at < list.n - 1 ? at + 1 : at;
        }
        else if (k == SW_BTN_RIGHT)
            at = (at + 1) % list.n;
        else if (k == SW_BTN_LEFT)
            at = (at + list.n - 1) % list.n;
        else if (k == SW_BTN_DOWN)
            at = at + COLS < list.n ? at + COLS : at / COLS < (list.n - 1) / COLS ? list.n - 1 : at % COLS;
        else if (k == SW_BTN_UP)
            at = at >= COLS ? at - COLS : (list.n - 1) / COLS * COLS + at < list.n ? (list.n - 1) / COLS * COLS + at : list.n - 1;
        else if (k == SW_BTN_R1 || k == SW_BTN_R2)
            at = at + SHOWN < list.n ? at + SHOWN : list.n - 1;
        else if (k == SW_BTN_L1 || k == SW_BTN_L2)
            at = at > SHOWN ? at - SHOWN : 0;
    }
    gp_close();
    fe_list_free(&list);
    SDL_Quit();
    return 0;
}
