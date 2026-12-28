// The pages of Backup, whose launch.sh does the work: one page each time,
// the answer in the exit code (255: B).
//   home FOLDER ROW NOTE...           the first page
//   choose TITLE TEXT CHOICE...       a list, or a question when there is a
//                                     text and two choices. CHOICE: a label,
//                                     or a label, a tab and what is at its right
//   checks TITLE ON FILE LABEL... BUTTON NOTE...  switches, and what they are
//   info TITLE TEXT
//   busy TITLE TEXT FILE              until there is FILE
// "\n" in a text is a new line.
#define _GNU_SOURCE
#include <SDL/SDL.h>
#include <stdlib.h>
#include <sys/statvfs.h>
#include <unistd.h>

#include "theme/render/canvas_app.h"

#include "backups.h"

#define LEFT 255
#define LINES 12

static const char *title = "Backup";

static void draw_head(void)
{
    cui_rect(c, 0, 0, W, H, CUI_BG);
    cui_header(c, "archive", title, NULL, cui_batteryLevel());
}

// The text's own lines, each cut to max pixels. A word wider than that (the
// name of a file) is left whole, for draw_lines().
static int lines_of(const char *text, int size, int max, char out[LINES][128])
{
    int n = 0;
    while (n < LINES) {
        char one[600];
        const char *end = strstr(text, "\\n");
        snprintf(one, sizeof(one), "%.*s", end ? (int)(end - text) : (int)strlen(text), text);
        const int got = cui_wrap(one, size, max, out + n, LINES - n);
        if (got == 1 && !strchr(one, ' '))
            snprintf(out[n], 128, "%.127s", one);
        if (!got && n)
            out[n][0] = 0;
        n += got ? got : n ? 1 : 0;
        if (!end)
            break;
        text = end + 2;
    }
    return n < LINES ? n : LINES;
}

static void draw_lines(char lines[LINES][128], int n)
{
    char s[128];
    cui_rrect(c, 20, 72, 600, 40 + n * 28, 14, CUI_PANEL);
    for (int i = 0; i < n; i++) {
        const int size = cui_text_width(lines[i], 20) > 548 ? 17 : 20;
        cui_text(c, 46, 106 + i * 28, fit(lines[i], size, 548, s, sizeof(s)), size, CUI_WHITE, CUI_LEFT);
    }
}

static void row(int y, int h, const char *label, const char *right, bool sel, bool more)
{
    char s[300];
    if (sel)
        cui_rrect(c, 26, y + 2, 588, h - 4, 10, CUI_ACCENT);
    const int edge = more ? 578 : 596, cy = y + h / 2;
    const int w = right && right[0] ? cui_text(c, edge, cy, right, 17, sel ? CUI_WHITE : CUI_GREY, CUI_RIGHT) + 16 : 0;
    cui_text(c, 44, cy, fit(label, 22, edge - 44 - w, s, sizeof(s)), 22, CUI_WHITE, CUI_LEFT);
    if (more)
        cui_chevron(c, 592, cy, 1, sel ? CUI_WHITE : CUI_GREY);
}

static int home(int n, char **a)
{
    static const char *const label[] = {"Back up everything", "Choose what to back up", "Restore a backup", "Delete a backup"};
    if (n < 6)
        return LEFT;
    const Backups b = bk_read(a[0]);
    int at = atoi(a[1]);
    char s[80], restore[40] = "None yet", del[40] = "None yet";
    struct statvfs v;
    int64_t room = -1;
    if (statvfs(a[0], &v) == 0 || statvfs("/mnt/SDCARD", &v) == 0)
        room = (int64_t)v.f_bavail * v.f_frsize;
    if (b.n) {
        snprintf(restore, sizeof(restore), b.n == 1 ? "One backup" : "%d to choose from", b.n);
        snprintf(del, sizeof(del), b.n == 1 ? "It takes %s" : "They take %s", bk_size(b.all, s, sizeof(s)));
    }
    const char *const right[] = {"In one zip", "Some of it", restore, del};
    at = at >= 0 && at < 4 ? at : 0;
    for (;;) {
        draw_head();
        cui_rrect(c, 20, 72, 600, 104, 14, CUI_PANEL);
        cui_text(c, 40, 97, "Last backup", 17, CUI_GREY, CUI_LEFT);
        if (b.last[0]) {
            char t[120];
            cui_text(c, 40, 125, bk_when(b.last, s, sizeof(s)), 24, CUI_WHITE, CUI_LEFT);
            snprintf(t, sizeof(t), "%s, %s", bk_what(b.last), bk_size(b.size, s, sizeof(s)));
            cui_text(c, 40, 153, t, 17, CUI_GREY, CUI_LEFT);
        }
        else {
            cui_text(c, 40, 125, "None yet", 24, CUI_WHITE, CUI_LEFT);
            cui_text(c, 40, 153, "Saves and settings are only on this card", 17, CUI_GREY, CUI_LEFT);
        }
        if (room >= 0) {
            cui_text(c, 600, 97, "Room on the card", 17, CUI_GREY, CUI_RIGHT);
            cui_text(c, 600, 125, bk_size(room, s, sizeof(s)), 24, room < 1024LL * 1048576 ? CUI_WARN : CUI_GOOD, CUI_RIGHT);
        }
        if (b.n) {
            snprintf(s, sizeof(s), b.n == 1 ? "1 backup kept" : "%d backups kept", b.n);
            cui_text(c, 600, 153, s, 17, CUI_GREY, CUI_RIGHT);
        }
        cui_rrect(c, 20, 188, 600, 230, 14, CUI_PANEL);
        for (int i = 0; i < 4; i++)
            row(194 + i * 54, 54, label[i], right[i], i == at, i > 0);
        FOOT("A", "Select", "SELECT", "Help", "B", "Exit");
        show();
        const SDLKey k = wait_key(-1);
        if (quit || k == SW_BTN_B || k == SW_BTN_MENU)
            return LEFT;
        if (k == SW_BTN_A)
            return at;
        if (k == SW_BTN_SELECT)
            tell(label[at], a[2 + at]);
        else
            move(k, &at, 4, 4);
    }
}

static int choose(int n, char **a)
{
    if (n < 3)
        return LEFT;
    title = a[0];
    const char *text = a[1];
    char **l = a + 2, lines[LINES][128];
    int at = 0, first = 0;
    n -= 2;
    // "Cancel" first: B does it
    const int from = strcmp(l[0], "Cancel") == 0;
    if (text[0] && n == 2) {
        const int no = from ? 0 : 1, yes = 1 - no;
        const int count = lines_of(text, 20, 548, lines);
        for (;;) {
            draw_head();
            draw_lines(lines, count);
            FOOT("A", l[yes], "B", l[no]);
            show();
            const SDLKey k = wait_key(-1);
            if (k == SW_BTN_A)
                return yes;
            if (quit || k == SW_BTN_B || k == SW_BTN_MENU)
                return no;
        }
    }
    const int count = text[0] ? lines_of(text, 20, 548, lines) : 0;
    const int top = 72 + (count ? 40 + count * 28 + 12 : 0), fits = (FOOT_Y - 24 - top) / 48;
    const int shown = n - from < fits ? n - from : fits;
    for (;;) {
        scroll_to(at, &first, shown, n - from);
        draw_head();
        if (count)
            draw_lines(lines, count);
        cui_rrect(c, 20, top, 600, 12 + shown * 48, 14, CUI_PANEL);
        for (int i = 0; i < shown; i++) {
            char s[300];
            snprintf(s, sizeof(s), "%s", l[from + first + i]);
            char *right = strchr(s, '\t');
            if (right)
                *right++ = 0;
            row(top + 6 + i * 48, 48, s, right, first + i == at, true);
        }
        draw_scroll(first, shown, n - from, top, 12 + shown * 48);
        FOOT("A", "Select", "B", "Back");
        show();
        const SDLKey k = wait_key(-1);
        if (quit || k == SW_BTN_B || k == SW_BTN_MENU)
            return LEFT;
        if (k == SW_BTN_A)
            return from + at;
        move(k, &at, n - from, shown);
    }
}

static int checks(int n, char **a)
{
    if (n < 6)
        return LEFT;
    title = a[0];
    char on[16], lines[3][128];
    snprintf(on, sizeof(on), "%s", a[1]);
    const char *file = a[2];
    const int count = strlen(on);
    char **label = a + 3, **note = label + count + 1;
    if (n - 3 < 2 * (count + 1))
        return LEFT;
    int at = 0;
    for (;;) {
        draw_head();
        cui_rrect(c, 20, 72, 600, 12 + count * 44, 14, CUI_PANEL);
        for (int i = 0; i < count; i++) {
            const int y = 78 + i * 44;
            if (i == at)
                cui_rrect(c, 26, y + 2, 588, 40, 10, CUI_ACCENT);
            draw_mark(44, y + 22, on[i] == '1', i == at);
            cui_text(c, 78, y + 22, label[i], 22, CUI_WHITE, CUI_LEFT);
        }
        const int y = 72 + 12 + count * 44 + 8;
        cui_rrect(c, 20, y, 600, 46, 14, CUI_PANEL);
        row(y, 46, label[count], NULL, at == count, true);
        const int k3 = cui_wrap(note[at], 17, 580, lines, 3);
        for (int i = 0; i < k3; i++)
            cui_text(c, 30, y + 64 + i * 21, lines[i], 17, CUI_GREY, CUI_LEFT);
        if (at < count)
            FOOT("A", on[at] == '1' ? "Leave out" : "Take", "START", label[count], "B", "Back");
        else
            FOOT("A", label[count], "B", "Back");
        show();
        const SDLKey k = wait_key(-1);
        if (quit || k == SW_BTN_B || k == SW_BTN_MENU)
            return LEFT;
        if (k == SW_BTN_START || (k == SW_BTN_A && at == count)) {
            FILE *f = fopen(file, "w");
            if (!f)
                return LEFT;
            fprintf(f, "%s\n", on);
            return fclose(f) == 0 ? 0 : LEFT;
        }
        if (k == SW_BTN_A)
            on[at] = on[at] == '1' ? '0' : '1';
        else
            move(k, &at, count + 1, count + 1);
    }
}

static int info(int n, char **a, bool busy)
{
    if (n < 2 + busy)
        return LEFT;
    title = a[0];
    char lines[LINES][128];
    const int count = lines_of(a[1], 20, 548, lines);
    draw_head();
    draw_lines(lines, count);
    if (busy)
        cui_rect(c, 0, FOOT_Y, W, H - FOOT_Y, CUI_HEAD);
    else
        FOOT("A", "OK");
    show();
    while (!quit) {
        const SDLKey k = wait_key(busy ? 50 : -1);
        if (busy ? access(a[2], F_OK) == 0 : k == SW_BTN_A || k == SW_BTN_B || k == SW_BTN_MENU)
            break;
    }
    return 0;
}

int main(int argc, char **argv)
{
    int rc = LEFT;
    if (argc < 2 || !app_open())
        return LEFT;
    const char *what = argv[1];
    if (strcmp(what, "home") == 0)
        rc = home(argc - 2, argv + 2);
    else if (strcmp(what, "choose") == 0)
        rc = choose(argc - 2, argv + 2);
    else if (strcmp(what, "checks") == 0)
        rc = checks(argc - 2, argv + 2);
    else if (strcmp(what, "info") == 0 || strcmp(what, "busy") == 0)
        rc = info(argc - 2, argv + 2, what[0] == 'b');
    SDL_Quit();
    return rc;
}
