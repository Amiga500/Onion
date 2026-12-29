#ifndef TERMINAL_VT_H__
#define TERMINAL_VT_H__

// The terminal without a screen: takes what programs write (text, the
// escape sequences of an xterm) and keeps the lines, the ones gone off the
// top included. main.c draws them.
//
// A line always has VT_MAX_COLS cells: letters made larger and then smaller
// again find what was at the end of the line.

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define VT_MAX_COLS 100
#define VT_MAX_ROWS 40
#define VT_HISTORY 1000

// Colours: 0-255 as an xterm's, then the ones of the page
#define VT_FG 256
#define VT_BG 257

// In a cell's text, over the letter's 21 bits
#define VT_LETTER 0x1FFFFFu
#define VT_BOLD (1u << 21)
#define VT_DIM (1u << 22)
#define VT_UNDERLINE (1u << 23)
#define VT_REVERSE (1u << 24)
#define VT_WIDE (1u << 25)  // two cells: this one and the next
#define VT_AFTER (1u << 26) // the second half of a wide letter
#define VT_LOOK (VT_BOLD | VT_DIM | VT_UNDERLINE | VT_REVERSE)

typedef struct {
    uint32_t text; // 0: nothing written here
    uint16_t fg, bg;
} VtCell;

typedef struct {
    VtCell cell[VT_MAX_COLS];
    bool wrapped; // goes on in the next line
} VtLine;

typedef struct {
    int x, y;
    VtCell pen;
    bool drawing, origin;
} VtCursor;

typedef struct {
    int cols, rows;
    VtLine *screen[2][VT_MAX_ROWS]; // the usual one, and the one of vi or top
    int alt;
    VtLine *history[VT_HISTORY];
    int history_n, history_at; // at: where the next one goes
    long gone;                 // lines gone off the top since the start
    int lent;                  // of those, the ones a smaller window took

    VtCursor cur, saved[2];
    int main_x, main_y; // the cursor of the usual screen, while alt is on
    int top, bottom;
    bool wrap_next, no_wrap, insert, newline, app_keys, app_pad, hidden;
    bool tab[VT_MAX_COLS];
    uint32_t last;

    int state, params[16], n_params;
    char private_mark, middle;
    uint32_t letter;
    int letter_left;
    uint32_t letter_min;
    char osc[64];
    size_t osc_n;

    char answer[256]; // for the program: what it asked of the terminal
    size_t answer_n;

    bool marked; // the prompt ended here: what follows is the command
    bool more;   // the shell's second prompt: the command before goes on
    long mark_line;
    int mark_x;
    bool changed;
} Vt;

enum { VT_TEXT, VT_ESC, VT_CSI, VT_OSC, VT_OSC_ESC, VT_STRING, VT_STRING_ESC, VT_CHARSET, VT_HASH };

static VtLine *vt_line(Vt *v, int y)
{
    return v->screen[v->alt][y];
}

static void vt_blank(const Vt *v, VtLine *l, int from, int to)
{
    // Erased cells keep the background colour in use
    VtCell empty = {0, VT_FG, v->cur.pen.bg};
    for (int x = from; x < to; x++)
        l->cell[x] = empty;
}

static void vt_clear_line(Vt *v, int y, int from, int to)
{
    VtLine *l = vt_line(v, y);
    if (to >= v->cols) { // what the window does not show goes as well
        to = VT_MAX_COLS;
        l->wrapped = false;
    }
    if (from > 0 && from < VT_MAX_COLS && (l->cell[from].text & VT_AFTER))
        l->cell[from - 1].text = 0;
    if (to < VT_MAX_COLS && (l->cell[to].text & VT_AFTER))
        l->cell[to].text = 0;
    vt_blank(v, l, from, to);
}

static void vt_reset(Vt *v)
{
    VtCell pen = {0, VT_FG, VT_BG};
    memset(&v->cur, 0, sizeof(v->cur));
    v->cur.pen = pen;
    v->saved[0] = v->saved[1] = v->cur;
    v->main_x = v->main_y = 0;
    v->alt = 0;
    v->top = 0;
    v->bottom = v->rows - 1;
    v->wrap_next = v->no_wrap = v->insert = v->newline = v->app_keys = v->app_pad = v->hidden = false;
    v->state = VT_TEXT;
    v->letter_left = 0;
    v->last = 0;
    v->marked = false;
    v->lent = 0;
    for (int x = 0; x < VT_MAX_COLS; x++)
        v->tab[x] = x % 8 == 0;
    for (int s = 0; s < 2; s++)
        for (int y = 0; y < VT_MAX_ROWS; y++) {
            vt_blank(v, v->screen[s][y], 0, VT_MAX_COLS);
            v->screen[s][y]->wrapped = false;
        }
    v->changed = true;
}

static void vt_free(Vt *v)
{
    if (!v)
        return;
    for (int y = 0; y < VT_MAX_ROWS; y++) {
        free(v->screen[0][y]);
        free(v->screen[1][y]);
    }
    for (int i = 0; i < VT_HISTORY; i++)
        free(v->history[i]);
    free(v);
}

static int vt_between(int n, int low, int high)
{
    return n < low ? low : n > high ? high : n;
}

static Vt *vt_new(int cols, int rows)
{
    Vt *v = calloc(1, sizeof(*v));
    if (!v)
        return NULL;
    v->cols = vt_between(cols, 2, VT_MAX_COLS);
    v->rows = vt_between(rows, 2, VT_MAX_ROWS);
    for (int y = 0; y < VT_MAX_ROWS; y++) {
        v->screen[0][y] = calloc(1, sizeof(VtLine));
        v->screen[1][y] = calloc(1, sizeof(VtLine));
        if (!v->screen[0][y] || !v->screen[1][y]) {
            vt_free(v);
            return NULL;
        }
    }
    vt_reset(v);
    return v;
}

// ---- Lines gone off the top ----

// The line kept, and one to write on in its place
static VtLine *vt_keep(Vt *v, VtLine *l)
{
    VtLine *old = v->history[v->history_at];
    if (!old && !(old = malloc(sizeof(*old)))) {
        v->gone++;
        return l; // no memory: this one is lost
    }
    v->history[v->history_at] = l;
    v->history_at = (v->history_at + 1) % VT_HISTORY;
    if (v->history_n < VT_HISTORY)
        v->history_n++;
    v->gone++;
    return old;
}

// Row y of the window, back lines up in the history
static const VtLine *vt_view(const Vt *v, int back, int y)
{
    if (y >= back)
        return v->screen[v->alt][y - back];
    int i = back - y; // 1: the last one gone
    if (i > v->history_n)
        return NULL;
    return v->history[(v->history_at - i + VT_HISTORY) % VT_HISTORY];
}

static void vt_scroll_up(Vt *v, int top, int n)
{
    VtLine **s = v->screen[v->alt];
    n = vt_between(n, 0, v->bottom - top + 1);
    while (n--) {
        VtLine *l = s[top];
        if (!v->alt && top == 0)
            l = vt_keep(v, l);
        memmove(s + top, s + top + 1, sizeof(*s) * (v->bottom - top));
        s[v->bottom] = l;
        vt_blank(v, l, 0, VT_MAX_COLS);
        l->wrapped = false;
    }
}

static void vt_scroll_down(Vt *v, int top, int n)
{
    VtLine **s = v->screen[v->alt];
    n = vt_between(n, 0, v->bottom - top + 1);
    while (n--) {
        VtLine *l = s[v->bottom];
        memmove(s + top + 1, s + top, sizeof(*s) * (v->bottom - top));
        s[top] = l;
        vt_blank(v, l, 0, VT_MAX_COLS);
        l->wrapped = false;
    }
}

// ---- The size of the window ----

static void vt_resize(Vt *v, int cols, int rows)
{
    cols = vt_between(cols, 2, VT_MAX_COLS);
    rows = vt_between(rows, 2, VT_MAX_ROWS);
    if (cols == v->cols && rows == v->rows)
        return;
    int *y = v->alt ? &v->main_y : &v->cur.y;
    VtLine **s = v->screen[0];
    while (*y >= rows) { // the line of the cursor stays in the window
        VtLine *l = vt_keep(v, s[0]);
        memmove(s, s + 1, sizeof(*s) * (VT_MAX_ROWS - 1));
        s[VT_MAX_ROWS - 1] = l;
        VtCell pen = v->cur.pen;
        v->cur.pen.bg = VT_BG;
        vt_blank(v, l, 0, VT_MAX_COLS);
        v->cur.pen = pen;
        l->wrapped = false;
        (*y)--;
        v->saved[0].y -= v->saved[0].y > 0;
        v->lent++;
    }
    while (v->lent > 0 && v->history_n > 0 && *y < rows - 1 && rows > v->rows) {
        // Larger again: the lines it took come back
        v->history_at = (v->history_at - 1 + VT_HISTORY) % VT_HISTORY;
        VtLine *l = v->history[v->history_at];
        v->history[v->history_at] = s[VT_MAX_ROWS - 1];
        memmove(s + 1, s, sizeof(*s) * (VT_MAX_ROWS - 1));
        s[0] = l;
        v->history_n--;
        v->gone--;
        v->lent--;
        (*y)++;
        v->saved[0].y++;
    }
    // Under the window nothing stays, to come back later among newer lines
    VtCell pen = v->cur.pen;
    v->cur.pen.bg = VT_BG;
    for (int n = 0; n < 2; n++)
        for (int i = rows; i < v->rows; i++) {
            vt_blank(v, v->screen[n][i], 0, VT_MAX_COLS);
            v->screen[n][i]->wrapped = false;
        }
    v->cur.pen = pen;
    v->cols = cols;
    v->rows = rows;
    v->top = 0;
    v->bottom = rows - 1;
    v->cur.x = vt_between(v->cur.x, 0, cols - 1);
    v->cur.y = vt_between(v->cur.y, 0, rows - 1);
    v->main_x = vt_between(v->main_x, 0, cols - 1);
    v->main_y = vt_between(v->main_y, 0, rows - 1);
    for (int i = 0; i < 2; i++) {
        v->saved[i].x = vt_between(v->saved[i].x, 0, cols - 1);
        v->saved[i].y = vt_between(v->saved[i].y, 0, rows - 1);
    }
    v->wrap_next = false;
    v->changed = true;
}

// ---- Letters ----

static bool vt_is_wide(uint32_t u)
{
    return (u >= 0x1100 && u <= 0x115F) || (u >= 0x2E80 && u <= 0xA4CF && u != 0x303F) || (u >= 0xAC00 && u <= 0xD7A3) || (u >= 0xF900 && u <= 0xFAFF) || (u >= 0xFE30 && u <= 0xFE6F) || (u >= 0xFF00 && u <= 0xFF60) || (u >= 0xFFE0 && u <= 0xFFE6) || (u >= 0x1F300 && u <= 0x1FAFF) || (u >= 0x20000 && u <= 0x3FFFD);
}

// Written on the letter before: marks this terminal leaves out
static bool vt_is_mark(uint32_t u)
{
    return (u >= 0x300 && u <= 0x36F) || (u >= 0x200B && u <= 0x200F) || (u >= 0x2028 && u <= 0x202E) || (u >= 0x20D0 && u <= 0x20FF) || (u >= 0xFE00 && u <= 0xFE0F) || u == 0xFEFF;
}

static void vt_down(Vt *v)
{
    if (v->cur.y == v->bottom)
        vt_scroll_up(v, v->top, 1);
    else if (v->cur.y < v->rows - 1)
        v->cur.y++;
    v->wrap_next = false;
}

static void vt_put(Vt *v, uint32_t u)
{
    // The lines of the DEC drawing set: q is a line, x another one...
    static const uint16_t drawing[] = {0x25C6, 0x2592, 0x2409, 0x240C, 0x240D, 0x240A, 0xB0, 0xB1, 0x2424, 0x240B, 0x2518, 0x2510, 0x250C, 0x2514, 0x253C, 0x23BA, 0x23BB, 0x2500, 0x23BC, 0x23BD, 0x251C, 0x2524, 0x2534, 0x252C, 0x2502, 0x2264, 0x2265, 0x3C0, 0x2260, 0xA3, 0xB7};
    if (v->cur.drawing && u >= 0x60 && u < 0x60 + sizeof(drawing) / sizeof(*drawing))
        u = drawing[u - 0x60];
    if (vt_is_mark(u))
        return;
    int wide = vt_is_wide(u) ? 2 : 1;
    if (v->wrap_next || v->cur.x + wide > v->cols) {
        if (!v->no_wrap) {
            vt_line(v, v->cur.y)->wrapped = true;
            vt_down(v);
            v->cur.x = 0;
        }
        else
            v->cur.x = v->cols - wide;
        v->wrap_next = false;
    }
    VtLine *l = vt_line(v, v->cur.y);
    int x = v->cur.x;
    if (v->insert)
        memmove(l->cell + x + wide, l->cell + x, sizeof(VtCell) * (v->cols - x - wide));
    // Half of a wide letter written over: the other half goes
    if (x > 0 && (l->cell[x].text & VT_AFTER))
        l->cell[x - 1].text = 0;
    if (x + wide < VT_MAX_COLS && (l->cell[x + wide].text & VT_AFTER))
        l->cell[x + wide].text = 0;
    VtCell cell = v->cur.pen;
    cell.text |= u | (wide == 2 ? VT_WIDE : 0);
    l->cell[x] = cell;
    if (wide == 2) {
        l->cell[x + 1] = v->cur.pen;
        l->cell[x + 1].text |= VT_AFTER;
    }
    v->last = u;
    if (x + wide < v->cols)
        v->cur.x = x + wide;
    else {
        v->cur.x = v->cols - 1;
        v->wrap_next = true;
    }
}

// ---- Escape sequences ----

static void vt_go(Vt *v, int x, int y)
{
    int low = v->cur.origin ? v->top : 0, high = v->cur.origin ? v->bottom : v->rows - 1;
    v->cur.x = vt_between(x, 0, v->cols - 1);
    v->cur.y = vt_between(y, low, high);
    v->wrap_next = false;
}

static void vt_save(Vt *v)
{
    v->saved[v->alt] = v->cur;
}

static void vt_restore(Vt *v)
{
    v->cur = v->saved[v->alt];
    vt_go(v, v->cur.x, v->cur.y);
}

static void vt_answer(Vt *v, const char *s)
{
    size_t n = strlen(s);
    if (v->answer_n + n <= sizeof(v->answer)) {
        memcpy(v->answer + v->answer_n, s, n);
        v->answer_n += n;
    }
}

static void vt_other_screen(Vt *v, bool on, bool clear)
{
    if (on == (v->alt == 1))
        return;
    if (on) {
        v->main_x = v->cur.x;
        v->main_y = v->cur.y;
        v->alt = 1;
        if (clear)
            for (int y = 0; y < v->rows; y++)
                vt_clear_line(v, y, 0, v->cols);
    }
    else {
        v->alt = 0;
        v->cur.x = v->main_x;
        v->cur.y = v->main_y;
    }
    v->top = 0;
    v->bottom = v->rows - 1;
    v->wrap_next = false;
}

static void vt_mode(Vt *v, int mode, bool on)
{
    if (v->private_mark == '?')
        switch (mode) {
        case 1: v->app_keys = on; break;
        case 6:
            v->cur.origin = on;
            vt_go(v, 0, on ? v->top : 0);
            break;
        case 7: v->no_wrap = !on; break;
        case 25: v->hidden = !on; break;
        case 47:
        case 1047: vt_other_screen(v, on, true); break;
        case 1048:
            if (on)
                vt_save(v);
            else
                vt_restore(v);
            break;
        case 1049:
            if (on && !v->alt)
                vt_save(v);
            bool was = v->alt == 1;
            vt_other_screen(v, on, true);
            if (!on && was)
                vt_restore(v);
            break;
        }
    else if (!v->private_mark) {
        if (mode == 4)
            v->insert = on;
        if (mode == 20)
            v->newline = on;
    }
}

// The nearest of the 256 colours
static uint16_t vt_rgb(int r, int g, int b)
{
    r = vt_between(r, 0, 255);
    g = vt_between(g, 0, 255);
    b = vt_between(b, 0, 255);
    if (abs(r - g) < 9 && abs(g - b) < 9) {
        int grey = (r + g + b) / 3;
        return grey < 8 ? 16 : grey > 238 ? 231 : 232 + vt_between((grey - 3) / 10, 0, 23);
    }
#define VT_CUBE(n) ((n) < 48 ? 0 : (n) < 115 ? 1 : ((n)-35) / 40)
    return 16 + 36 * VT_CUBE(r) + 6 * VT_CUBE(g) + VT_CUBE(b);
#undef VT_CUBE
}

static void vt_look(Vt *v)
{
    VtCell *p = &v->cur.pen;
    for (int i = 0; i < v->n_params || i == 0; i++) {
        int n = v->params[i];
        if (n == 0) {
            p->text = 0;
            p->fg = VT_FG;
            p->bg = VT_BG;
        }
        else if (n == 1)
            p->text |= VT_BOLD;
        else if (n == 2)
            p->text |= VT_DIM;
        else if (n == 4)
            p->text |= VT_UNDERLINE;
        else if (n == 7)
            p->text |= VT_REVERSE;
        else if (n == 21 || n == 22)
            p->text &= ~(VT_BOLD | VT_DIM);
        else if (n == 24)
            p->text &= ~VT_UNDERLINE;
        else if (n == 27)
            p->text &= ~VT_REVERSE;
        else if (n >= 30 && n <= 37)
            p->fg = n - 30;
        else if (n >= 40 && n <= 47)
            p->bg = n - 40;
        else if (n >= 90 && n <= 97)
            p->fg = n - 90 + 8;
        else if (n >= 100 && n <= 107)
            p->bg = n - 100 + 8;
        else if (n == 39)
            p->fg = VT_FG;
        else if (n == 49)
            p->bg = VT_BG;
        else if (n == 38 || n == 48) {
            int color = -1;
            if (i + 2 < v->n_params && v->params[i + 1] == 5) {
                color = vt_between(v->params[i + 2], 0, 255);
                i += 2;
            }
            else if (i + 4 < v->n_params && v->params[i + 1] == 2) {
                color = vt_rgb(v->params[i + 2], v->params[i + 3], v->params[i + 4]);
                i += 4;
            }
            else
                return; // not understood: nor is what follows
            if (n == 38)
                p->fg = color;
            else
                p->bg = color;
        }
    }
}

static void vt_csi(Vt *v, char end)
{
    int p0 = v->params[0], n = p0 > 0 ? p0 : 1; // "how many": one when not said
    int x = v->cur.x, y = v->cur.y;
    VtLine *l = vt_line(v, y);
    char s[32];

    if (v->middle) // not for us (cursor shapes, soft reset...)
        return;
    if (v->private_mark && end != 'h' && end != 'l' && end != 'J' && end != 'K' && end != 'c' && end != 'n')
        return;
    switch (end) {
    case '@':
        n = vt_between(n, 1, v->cols - x);
        memmove(l->cell + x + n, l->cell + x, sizeof(VtCell) * (v->cols - x - n));
        vt_blank(v, l, x, x + n);
        break;
    case 'A': vt_go(v, x, y - n < v->top && y >= v->top ? v->top : y - n); break;
    case 'B':
    case 'e': vt_go(v, x, y + n > v->bottom && y <= v->bottom ? v->bottom : y + n); break;
    case 'C':
    case 'a': vt_go(v, x + n, y); break;
    case 'D': vt_go(v, x - n, y); break;
    case 'E': vt_go(v, 0, y + n > v->bottom && y <= v->bottom ? v->bottom : y + n); break;
    case 'F': vt_go(v, 0, y - n < v->top && y >= v->top ? v->top : y - n); break;
    case 'G':
    case '`': vt_go(v, n - 1, y); break;
    case 'H':
    case 'f': vt_go(v, (v->params[1] > 0 ? v->params[1] : 1) - 1, n - 1 + (v->cur.origin ? v->top : 0)); break;
    case 'd': vt_go(v, x, n - 1 + (v->cur.origin ? v->top : 0)); break;
    case 'I':
        while (n-- > 0 && v->cur.x < v->cols - 1)
            do
                v->cur.x++;
            while (v->cur.x < v->cols - 1 && !v->tab[v->cur.x]);
        break;
    case 'Z':
        while (n-- > 0 && v->cur.x > 0)
            do
                v->cur.x--;
            while (v->cur.x > 0 && !v->tab[v->cur.x]);
        v->wrap_next = false;
        break;
    case 'J':
        if (p0 == 0) {
            vt_clear_line(v, y, x, v->cols);
            for (int i = y + 1; i < v->rows; i++)
                vt_clear_line(v, i, 0, v->cols);
        }
        else if (p0 == 1) {
            for (int i = 0; i < y; i++)
                vt_clear_line(v, i, 0, v->cols);
            vt_clear_line(v, y, 0, x + 1);
        }
        else if (p0 == 2)
            for (int i = 0; i < v->rows; i++)
                vt_clear_line(v, i, 0, v->cols);
        else if (p0 == 3)
            v->history_n = 0;
        if (p0 && !v->alt)
            v->lent = 0;
        v->wrap_next = false;
        break;
    case 'K':
        vt_clear_line(v, y, p0 == 0 ? x : 0, p0 == 1 ? x + 1 : v->cols);
        v->wrap_next = false;
        break;
    case 'L':
    case 'M':
        if (y >= v->top && y <= v->bottom) {
            // In the middle of the screen: nothing goes to the history
            if (end == 'L')
                vt_scroll_down(v, y, n);
            else {
                int alt = v->alt;
                VtLine **s = v->screen[alt];
                for (n = vt_between(n, 0, v->bottom - y + 1); n > 0; n--) {
                    VtLine *top = s[y];
                    memmove(s + y, s + y + 1, sizeof(*s) * (v->bottom - y));
                    s[v->bottom] = top;
                    vt_blank(v, top, 0, VT_MAX_COLS);
                    top->wrapped = false;
                }
            }
            v->cur.x = 0;
            v->wrap_next = false;
        }
        break;
    case 'P':
        n = vt_between(n, 1, v->cols - x);
        memmove(l->cell + x, l->cell + x + n, sizeof(VtCell) * (v->cols - x - n));
        vt_blank(v, l, v->cols - n, v->cols);
        v->wrap_next = false;
        break;
    case 'X': vt_clear_line(v, y, x, vt_between(x + n, 1, v->cols)); break;
    case 'S': vt_scroll_up(v, v->top, n); break;
    case 'T': vt_scroll_down(v, v->top, n); break;
    case 'b':
        for (n = vt_between(n, 0, v->cols * v->rows); n > 0 && v->last; n--) {
            bool drawing = v->cur.drawing;
            v->cur.drawing = false;
            vt_put(v, v->last);
            v->cur.drawing = drawing;
        }
        break;
    case 'c':
        if (!v->private_mark && p0 == 0)
            vt_answer(v, "\033[?6c");
        break;
    case 'g':
        if (p0 == 0)
            v->tab[x] = false;
        else if (p0 == 3)
            memset(v->tab, 0, sizeof(v->tab));
        break;
    case 'h':
    case 'l':
        for (int i = 0; i < v->n_params; i++)
            vt_mode(v, v->params[i], end == 'h');
        break;
    case 'm': vt_look(v); break;
    case 'n':
        if (!v->private_mark && p0 == 5)
            vt_answer(v, "\033[0n");
        else if (!v->private_mark && p0 == 6) {
            snprintf(s, sizeof(s), "\033[%d;%dR", y + 1 - (v->cur.origin ? v->top : 0), x + 1);
            vt_answer(v, s);
        }
        break;
    case 'r': {
        int top = n - 1, bottom = (v->params[1] > 0 ? vt_between(v->params[1], 1, v->rows) : v->rows) - 1;
        if (top < bottom) {
            v->top = top;
            v->bottom = bottom;
            vt_go(v, 0, v->cur.origin ? top : 0);
        }
        break;
    }
    case 's': vt_save(v); break;
    case 'u': vt_restore(v); break;
    }
}

static void vt_osc(Vt *v)
{
    // The shell's prompt ends with this one (see main.c)
    if (v->osc_n == 5 && (!memcmp(v->osc, "777;p", 5) || !memcmp(v->osc, "777;q", 5))) {
        v->marked = true;
        v->more = v->osc[4] == 'q';
        v->mark_line = v->gone + v->cur.y;
        v->mark_x = v->cur.x;
    }
}

static void vt_control(Vt *v, unsigned char b)
{
    switch (b) {
    case '\b':
        if (v->cur.x > 0)
            v->cur.x--;
        v->wrap_next = false;
        break;
    case '\t':
        if (v->cur.x < v->cols - 1)
            do
                v->cur.x++;
            while (v->cur.x < v->cols - 1 && !v->tab[v->cur.x]);
        break;
    case '\n':
    case '\v':
    case '\f':
        vt_down(v);
        if (v->newline)
            v->cur.x = 0;
        break;
    case '\r':
        v->cur.x = 0;
        v->wrap_next = false;
        break;
    case 14: v->cur.drawing = true; break;
    case 15: v->cur.drawing = false; break;
    }
}

static void vt_escape(Vt *v, unsigned char b)
{
    v->state = VT_TEXT;
    switch (b) {
    case '[':
        memset(v->params, 0, sizeof(v->params));
        v->n_params = 1;
        v->private_mark = v->middle = 0;
        v->state = VT_CSI;
        break;
    case ']':
        v->osc_n = 0;
        v->state = VT_OSC;
        break;
    case 'P':
    case 'X':
    case '^':
    case '_': v->state = VT_STRING; break;
    case '(': v->state = VT_CHARSET; break;
    case ')':
    case '*':
    case '+':
    case '#':
    case '%':
    case ' ': v->state = VT_HASH; break;
    case '7': vt_save(v); break;
    case '8': vt_restore(v); break;
    case 'D': vt_down(v); break;
    case 'E':
        vt_down(v);
        v->cur.x = 0;
        break;
    case 'H': v->tab[v->cur.x] = true; break;
    case 'M':
        if (v->cur.y == v->top)
            vt_scroll_down(v, v->top, 1);
        else if (v->cur.y > 0)
            v->cur.y--;
        v->wrap_next = false;
        break;
    case 'Z': vt_answer(v, "\033[?6c"); break;
    case 'c': vt_reset(v); break;
    case '=': v->app_pad = true; break;
    case '>': v->app_pad = false; break;
    }
}

static void vt_byte(Vt *v, unsigned char b)
{
    if (v->state == VT_OSC || v->state == VT_STRING) {
        if (b == 7 || b == 0x18 || b == 0x1A) {
            if (b == 7 && v->state == VT_OSC)
                vt_osc(v);
            v->state = VT_TEXT;
        }
        else if (b == 27)
            v->state = v->state == VT_OSC ? VT_OSC_ESC : VT_STRING_ESC;
        else if (v->state == VT_OSC) {
            if (v->osc_n < sizeof(v->osc))
                v->osc[v->osc_n] = b;
            v->osc_n++;
        }
        return;
    }
    if (v->state == VT_OSC_ESC || v->state == VT_STRING_ESC) {
        bool osc = v->state == VT_OSC_ESC;
        v->state = VT_ESC;
        if (b == '\\') {
            if (osc)
                vt_osc(v);
            v->state = VT_TEXT;
            return;
        }
    }
    if (b == 27) {
        v->state = VT_ESC;
        v->letter_left = 0;
        return;
    }
    if (b == 0x18 || b == 0x1A) {
        v->state = VT_TEXT;
        return;
    }
    if (b < 32) { // also in the middle of a sequence
        v->letter_left = 0;
        vt_control(v, b);
        return;
    }
    if (b == 127)
        return;
    if (v->state == VT_ESC) {
        vt_escape(v, b);
        return;
    }
    if (v->state == VT_CHARSET) {
        v->cur.drawing = b == '0';
        v->state = VT_TEXT;
        return;
    }
    if (v->state == VT_HASH) {
        v->state = VT_TEXT;
        return;
    }
    if (v->state == VT_CSI) {
        const int most = sizeof(v->params) / sizeof(*v->params);
        if (b >= '0' && b <= '9') {
            if (v->n_params <= most && v->params[v->n_params - 1] < 10000)
                v->params[v->n_params - 1] = v->params[v->n_params - 1] * 10 + b - '0';
        }
        else if (b == ';' || b == ':') {
            if (v->n_params <= most)
                v->n_params++;
        }
        else if (b >= '<' && b <= '?')
            v->private_mark = b;
        else if (b >= ' ' && b <= '/')
            v->middle = b;
        else {
            if (v->n_params > most)
                v->n_params = most;
            v->state = VT_TEXT;
            if (b >= '@' && b < 127)
                vt_csi(v, b);
        }
        return;
    }

    // Text, in UTF-8
    if (v->letter_left) {
        if ((b & 0xC0) == 0x80) {
            v->letter = v->letter << 6 | (b & 0x3F);
            if (--v->letter_left == 0) {
                bool bad = v->letter < v->letter_min || v->letter > 0x10FFFF || (v->letter >= 0xD800 && v->letter < 0xE000);
                if (bad || v->letter >= 0xA0)
                    vt_put(v, bad ? 0xFFFD : v->letter);
            }
            return;
        }
        v->letter_left = 0;
        vt_put(v, 0xFFFD); // cut short: b is of the next letter
    }
    if (b < 0x80)
        vt_put(v, b);
    else if (b >= 0xC2 && b < 0xF5) {
        v->letter_left = b < 0xE0 ? 1 : b < 0xF0 ? 2 : 3;
        v->letter = b & (0x3F >> v->letter_left);
        v->letter_min = v->letter_left == 1 ? 0x80 : v->letter_left == 2 ? 0x800 : 0x10000;
    }
    else
        vt_put(v, 0xFFFD);
}

static void vt_write(Vt *v, const char *s, size_t n)
{
    if (n)
        v->changed = true;
    while (n--)
        vt_byte(v, (unsigned char)*s++);
}

// ---- Text out of the lines ----

static size_t vt_utf8(uint32_t u, char *s)
{
    if (u < 0x80) {
        s[0] = u;
        return 1;
    }
    if (u < 0x800) {
        s[0] = 0xC0 | u >> 6;
        s[1] = 0x80 | (u & 0x3F);
        return 2;
    }
    if (u < 0x10000) {
        s[0] = 0xE0 | u >> 12;
        s[1] = 0x80 | (u >> 6 & 0x3F);
        s[2] = 0x80 | (u & 0x3F);
        return 3;
    }
    s[0] = 0xF0 | u >> 18;
    s[1] = 0x80 | (u >> 12 & 0x3F);
    s[2] = 0x80 | (u >> 6 & 0x3F);
    s[3] = 0x80 | (u & 0x3F);
    return 4;
}

// What is written after the prompt: the command, as the shell shows it.
// false: not at the prompt, nothing there, or longer than size.
static bool vt_command(const Vt *v, char *out, size_t size)
{
    out[0] = 0;
    if (!v->marked || v->alt)
        return false;
    long y = v->mark_line - v->gone;
    size_t n = 0, end = 0;
    for (int x = v->mark_x; y < v->rows; y++, x = 0) {
        if (y < -v->history_n)
            return false;
        const VtLine *l = y >= 0 ? v->screen[0][y] : vt_view(v, -y, 0);
        for (; x < v->cols; x++) {
            uint32_t u = l->cell[x].text & VT_LETTER;
            if (l->cell[x].text & VT_AFTER)
                continue;
            if (n + 5 > size) {
                out[0] = 0;
                return false;
            }
            n += vt_utf8(u ? u : ' ', out + n);
            if (u && u != ' ')
                end = n;
        }
        // BusyBox's shell ends a full line by itself: only one with room left
        // is the last (Guigacmt)
        if (!l->wrapped && !(l->cell[v->cols - 1].text & (VT_LETTER | VT_AFTER)))
            break;
    }
    out[end] = 0;
    size_t from = strspn(out, " ");
    memmove(out, out + from, end - from + (from <= end));
    return out[0] != 0;
}

#endif // TERMINAL_VT_H__
