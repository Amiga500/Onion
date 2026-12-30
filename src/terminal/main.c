// Terminal: the shell on the screen, with a large keyboard that can be hidden
// and the commands used before. Written from scratch in place of st, whose
// name and options stay, for the scripts that open their menus in it:
//
//   st                    the shell
//   st -q -e COMMAND ...  the whole screen for a command; the buttons send
//                         it the keys its menus know (see script_key)
//
// It ends with the command's exit code. SIGTERM closes it, with 143.

#include <errno.h>
#include <fcntl.h>
#include <pty.h>
#include <pwd.h>
#include <signal.h>
#include <stdlib.h>
#include <sys/ioctl.h>
#include <sys/wait.h>
#include <termios.h>
#include <unistd.h>

#include "busy.h"
#include "commands.h"
#include "vt.h"

#include "theme/render/canvas_app.h"

#ifndef SYSDIR
#define SYSDIR "/mnt/SDCARD/.tmp_update"
#endif
#ifndef MONO_FONT
#define MONO_FONT SYSDIR "/res/fonts/DejaVuSansMono.ttf"
#endif
#define COMMANDS_FILE SYSDIR "/config/.terminalCommands"
#define SIZE_FILE SYSDIR "/config/.terminalSize"

static Vt *vt;
static Commands commands;
static bool script;   // -e: no head, no foot, the whole screen
static bool keys_on;  // the keyboard is open
static int back;      // lines up in the history
static int tty = -1;  // the program's side of the terminal
static pid_t child;

// ---- Letters ----

static const int sizes[] = {13, 17, 22, 28};
static int size_at = 1;
static int cell_w, cell_h, font_top;
static TTF_Font *mono, *other;

#define GLYPHS 512 // a letter seen before is not drawn from the font again
typedef struct {
    uint32_t letter;
    int w;
    uint8_t *alpha;
} Glyph;
static Glyph glyphs[GLYPHS];

static void font_close(void)
{
    for (int i = 0; i < GLYPHS; i++)
        free(glyphs[i].alpha);
    memset(glyphs, 0, sizeof(glyphs));
    if (mono)
        TTF_CloseFont(mono);
    if (other)
        TTF_CloseFont(other);
    mono = other = NULL;
}

static bool font_open(int px)
{
    int advance = 0;
    font_close();
    if (!TTF_WasInit() && TTF_Init() < 0)
        return false;
    mono = TTF_OpenFont(MONO_FONT, px);
    if (!mono)
        mono = TTF_OpenFont(CUI_FONT_FALLBACK, px); // letters of any width, but letters
    if (!mono)
        return false;
    TTF_GlyphMetrics(mono, 'M', NULL, NULL, NULL, NULL, &advance);
    int h = TTF_FontHeight(mono);
    cell_w = script ? 10 : advance > 4 ? advance : px * 3 / 5;
    cell_h = script ? 19 : h + 2;
    font_top = (cell_h - h) / 2;
    return true;
}

static const Glyph *glyph(uint32_t u, int cells)
{
    Glyph *g = &glyphs[u * 2654435761u >> 23];
    if (g->alpha && g->letter == u && g->w == cells * cell_w)
        return g;
    TTF_Font *f = mono;
    const uint32_t asked = u;
    if (u > 0xFFFF)
        u = 0xFFFD;
    if (!TTF_GlyphIsProvided(f, u)) { // a name in Japanese: the menus' font has it
        if (!other)
            other = TTF_OpenFont(CUI_FONT_FALLBACK, sizes[size_at] - 1);
        if (other && TTF_GlyphIsProvided(other, u))
            f = other;
        else
            u = 0xFFFD;
    }
    g->w = cells * cell_w;
    free(g->alpha);
    g->alpha = calloc(g->w, cell_h);
    if (!g->alpha)
        return NULL;
    g->letter = asked;
    const int ascent = TTF_FontAscent(mono) - TTF_FontAscent(f);
    SDL_Surface *s = TTF_RenderUNICODE_Blended(f, (const Uint16[]){u, 0}, (SDL_Color){255, 255, 255, 0});
    if (!s)
        return g;
    int shift = f == mono ? 0 : (g->w - s->w) / 2;
    SDL_PixelFormat *fmt = s->format;
    for (int y = 0; y < s->h; y++)
        for (int x = 0; x < s->w; x++) {
            int to_x = x + shift, to_y = y + font_top + ascent;
            if (to_x >= 0 && to_x < g->w && to_y >= 0 && to_y < cell_h) {
                uint32_t p = *(uint32_t *)((uint8_t *)s->pixels + y * s->pitch + x * 4);
                g->alpha[to_y * g->w + to_x] = (p & fmt->Amask) >> fmt->Ashift;
            }
        }
    SDL_FreeSurface(s);
    return g;
}

static uint32_t color_of(int n)
{
    // Blue is the console's own colour: folders, the prompt
    static const uint32_t basic[16] = {
        CUI_RGB(40, 40, 43), CUI_RGB(224, 92, 102), CUI_RGB(126, 201, 152), CUI_RGB(226, 178, 92),
        0, CUI_RGB(192, 132, 220), CUI_RGB(96, 190, 200), CUI_RGB(205, 205, 210),
        CUI_RGB(120, 120, 126), CUI_RGB(255, 124, 132), CUI_RGB(150, 226, 176), CUI_RGB(250, 206, 120),
        0, CUI_RGB(216, 160, 240), CUI_RGB(130, 216, 226), CUI_RGB(244, 244, 245)};
    if (n == VT_FG)
        return CUI_RGB(222, 222, 226);
    if (n == VT_BG)
        return CUI_BG;
    if (n == 4 || n == 12)
        return CUI_ACCENT_LIGHT;
    if (n < 16)
        return basic[n];
    if (n >= 232)
        return CUI_RGB(8 + (n - 232) * 10, 8 + (n - 232) * 10, 8 + (n - 232) * 10);
#define PART(p) ((p) ? 55 + (p)*40 : 0)
    n -= 16;
    return CUI_RGB(PART(n / 36), PART(n / 6 % 6), PART(n % 6));
#undef PART
}

// Lines and blocks that touch their neighbours: the font's would leave gaps
static bool draw_box(uint32_t u, int x, int y, uint32_t color)
{
    // 1: left, 2: right, 4: up, 8: down
    static const struct {
        uint16_t u;
        uint8_t to;
    } lines[] = {{0x2500, 3}, {0x2502, 12}, {0x250C, 10}, {0x2510, 9}, {0x2514, 6}, {0x2518, 5}, {0x251C, 14}, {0x2524, 13}, {0x252C, 11}, {0x2534, 7}, {0x253C, 15}};
    int mx = x + cell_w / 2, my = y + cell_h / 2;
    if (u == 0x2588) {
        cui_rect(c, x, y, cell_w, cell_h, color);
        return true;
    }
    if (u < 0x2500 || u > 0x253C)
        return false;
    for (size_t i = 0; i < sizeof(lines) / sizeof(*lines); i++)
        if (lines[i].u == u) {
            int to = lines[i].to;
            if (to & 3)
                cui_rect(c, to & 1 ? x : mx, my, (to & 3) == 3 ? cell_w : to & 1 ? mx - x + 1 : x + cell_w - mx, 1, color);
            if (to & 12)
                cui_rect(c, mx, to & 4 ? y : my, 1, (to & 12) == 12 ? cell_h : to & 4 ? my - y + 1 : y + cell_h - my, color);
            return true;
        }
    return false;
}

// ---- The page ----

#define TEXT_X (script ? 5 : 20)
#define TEXT_Y (script ? 2 : 66)
#define KEYS_Y 258
#define TEXT_BOTTOM (keys_on ? KEYS_Y - 4 : script ? H : FOOT_Y)

static void draw_head(void)
{
    cui_rect(c, 0, 0, W, H, CUI_BG);
    cui_header(c, "doc", "Terminal", NULL, cui_batteryLevel());
    cui_rrect(c, 16, 14, 32, 32, 8, CUI_ACCENT);
    cui_line(c, 24, 24, 30, 30, 2.6f, CUI_WHITE);
    cui_line(c, 30, 30, 24, 36, 2.6f, CUI_WHITE);
    cui_line(c, 33, 37, 41, 37, 2.6f, CUI_WHITE);
}

static void draw_text(void)
{
    for (int y = 0; y < vt->rows; y++) {
        const VtLine *l = vt_view(vt, back, y);
        const int py = TEXT_Y + y * cell_h;
        for (int x = 0; l && x < vt->cols; x++) {
            VtCell k = l->cell[x];
            if (k.text & VT_AFTER)
                continue;
            const bool wide = (k.text & VT_WIDE) && x + 1 < vt->cols;
            const int px = TEXT_X + x * cell_w, w = wide ? cell_w * 2 : cell_w;
            const uint32_t u = k.text & VT_LETTER;
            if ((k.text & VT_BOLD) && k.fg < 8)
                k.fg += 8;
            uint32_t fg = color_of(k.fg), bg = color_of(k.bg);
            if ((k.text & VT_BOLD) && k.fg == VT_FG)
                fg = CUI_WHITE;
            if (k.text & VT_DIM)
                fg = cui_mix(fg, bg, 0.45f);
            bool lit = k.bg != VT_BG;
            if (k.text & VT_REVERSE) {
                uint32_t was = fg;
                fg = bg;
                bg = was;
                lit = true;
            }
            if (!back && !vt->hidden && x == vt->cur.x && y == vt->cur.y) {
                bg = CUI_ACCENT;
                fg = CUI_WHITE;
                lit = true;
            }
            if (lit)
                cui_rect(c, px, py, w, cell_h, bg);
            if (k.text & VT_UNDERLINE)
                cui_rect(c, px, py + cell_h - 2, w, 1, fg);
            if (u <= ' ' || draw_box(u, px, py, fg))
                continue;
            const Glyph *g = glyph(u, wide ? 2 : 1);
            if (!g || px + g->w > W || py + cell_h > H)
                continue;
            for (int gy = 0; gy < cell_h; gy++) {
                const uint8_t *a = g->alpha + gy * g->w;
                uint32_t *to = page + (py + gy) * W + px;
                for (int gx = 0; gx < g->w; gx++)
                    if (a[gx] == 255)
                        to[gx] = fg;
                    else if (a[gx])
                        to[gx] = cui_mix(to[gx], fg, a[gx] / 255.0f);
            }
        }
    }
    if (vt->history_n && back)
        draw_scroll(vt->history_n - back, vt->rows, vt->history_n + vt->rows, TEXT_Y, vt->rows * cell_h);
}

// ---- The keyboard ----

#define ROWS 4
#define COLS 10
#define E "\033"

// What a key sends is what it says, but for the last page
static const char *const letters[4][ROWS][COLS] = {
    {{"1", "2", "3", "4", "5", "6", "7", "8", "9", "0"},
     {"q", "w", "e", "r", "t", "y", "u", "i", "o", "p"},
     {"a", "s", "d", "f", "g", "h", "j", "k", "l", "/"},
     {"z", "x", "c", "v", "b", "n", "m", ".", "-", "|"}},
    {{"1", "2", "3", "4", "5", "6", "7", "8", "9", "0"},
     {"Q", "W", "E", "R", "T", "Y", "U", "I", "O", "P"},
     {"A", "S", "D", "F", "G", "H", "J", "K", "L", "/"},
     {"Z", "X", "C", "V", "B", "N", "M", ".", "_", "|"}},
    {{"!", "@", "#", "$", "%", "^", "&", "*", "(", ")"},
     {"[", "]", "{", "}", "<", ">", "=", "+", "-", "_"},
     {"'", "\"", "`", ";", ":", ",", ".", "?", "~", "\\"},
     {"&&", "||", ">>", "2>&1", "$(", "../", "*.", "/mnt/", "| grep ", "| less"}},
    {{"Up", "Down", "Left", "Right", "Home", "End", "Pg Up", "Pg Dn", "Ins", "Del"},
     {"F1", "F2", "F3", "F4", "F5", "F6", "F7", "F8", "F9", "F10"},
     {"^C", "^D", "^Z", "^L", "^R", "^U", "^W", "^A", "^E", "^K"},
     {"fg", "bg", "jobs", "exit", "clear", "cd ", "ls ", "cat ", "vi ", "F12"}}};
static const char *const sends[2][COLS] = {
    {E "[A", E "[B", E "[D", E "[C", E "[1~", E "[4~", E "[5~", E "[6~", E "[2~", E "[3~"},
    {E "OP", E "OQ", E "OR", E "OS", E "[15~", E "[17~", E "[18~", E "[19~", E "[20~", E "[21~"}};

enum { KEY_ESC, KEY_TAB, KEY_CTRL, KEY_CAPS, KEY_SIGNS, KEY_SPACE, WIDE_KEYS };
static const struct {
    const char *label;
    int x, w;
} wide_keys[WIDE_KEYS] = {{"Esc", 20, 70}, {"Tab", 94, 70}, {"Ctrl", 168, 70}, {"abc / ABC", 242, 130}, {"#+=", 376, 70}, {"Space", 450, 170}};

static int set, key_row = 1, key_col;
static bool ctrl;

static int wide_at(void) // the wide key under the column
{
    int x = 20 + key_col * 604 / 10 + 27, i = 0;
    while (i < WIDE_KEYS - 1 && x > wide_keys[i].x + wide_keys[i].w + 2)
        i++;
    return i;
}

static void draw_key(int r, int k, bool sel)
{
    if (r < ROWS) {
        const char *s = letters[set][r][k];
        const int x = 20 + k * 604 / 10;
        char out[32];
        // "cd " without its space, "| grep " whole
        snprintf(out, sizeof(out), "%.*s", s[0] == '|' ? 32 : (int)strcspn(s, " "), s);
        cui_rrect(c, x, KEYS_Y + r * 35, 56, 31, 7, sel ? CUI_ACCENT : CUI_PANEL);
        cui_text(c, x + 28, KEYS_Y + 15 + r * 35, out, strlen(s) < 3 ? 21 : 16, CUI_WHITE, CUI_CENTER);
        return;
    }
    const bool on = (k == KEY_CTRL && ctrl) || (k == KEY_CAPS && set == 1) || (k == KEY_SIGNS && set > 1);
    cui_rrect(c, wide_keys[k].x, KEYS_Y + 141, wide_keys[k].w, 31, 7, sel ? CUI_ACCENT : on ? cui_mix(CUI_TRACK, CUI_ACCENT, 0.45f) : CUI_TRACK);
    cui_text(c, wide_keys[k].x + wide_keys[k].w / 2, KEYS_Y + 156, wide_keys[k].label, 17, CUI_WHITE, CUI_CENTER);
}

static void draw_keys(void)
{
    cui_rect(c, 0, KEYS_Y - 4, W, H - KEYS_Y + 4, CUI_HEAD);
    for (int r = 0; r < ROWS; r++)
        for (int k = 0; k < COLS; k++)
            draw_key(r, k, false);
    for (int i = 0; i < WIDE_KEYS; i++)
        draw_key(ROWS, i, false);
}

// The shell waits for a command: no program of its has the terminal
static bool at_prompt(void)
{
    return !script && tcgetpgrp(tty) == child;
}

// All but the text: drawn again only when it changes, a letter typed costs
// the text alone
static void draw_around(void)
{
    static uint32_t around[W * H];
    static int drawn_for[6] = {-1};
    const int now[6] = {keys_on, set, ctrl, at_prompt(), script ? 0 : cui_batteryLevel(), cui_charging};
    if (!memcmp(now, drawn_for, sizeof(now))) {
        memcpy(page, around, sizeof(page));
        return;
    }
    memcpy(drawn_for, now, sizeof(now));
    if (script)
        cui_rect(c, 0, 0, W, H, CUI_BG);
    else
        draw_head();
    if (keys_on) {
        draw_keys();
        FOOT("B", "Erase", "Y", "Complete", "START", "Enter", script ? "X" : "L2/R2", script ? "Hide" : "Scroll"); // never under size 16
    }
    else if (script)
        ;
    else if (at_prompt())
        FOOT("X", "Keyboard", "Y", "Commands", "L/R", "Scroll", "MENU", "Exit");
    else
        FOOT("X", "Keyboard", "B", "Stop", "L/R", "Scroll", "MENU", "Exit");
    memcpy(around, page, sizeof(page));
}

static void draw(void)
{
    draw_around();
    if (keys_on)
        draw_key(key_row, key_row < ROWS ? key_col : wide_at(), true);
    draw_text();
}

// ---- The program ----

static void set_window(void)
{
    int cols = (W - 2 * TEXT_X) / cell_w, rows = (TEXT_BOTTOM - TEXT_Y) / cell_h;
    back = 0;
    vt_resize(vt, cols, rows);
    struct winsize w = {vt->rows, vt->cols, 0, 0};
    if (tty >= 0)
        ioctl(tty, TIOCSWINSZ, &w);
}

static void run_child(char **args)
{
    const struct passwd *user = getpwuid(getuid());
    unsetenv("COLUMNS");
    unsetenv("LINES");
    unsetenv("TERMCAP");
    unsetenv("LD_PRELOAD"); // the sound helper is for the menus' programs
    if (user) {
        setenv("LOGNAME", user->pw_name, 1);
        setenv("USER", user->pw_name, 1);
        setenv("SHELL", user->pw_shell, 0);
        setenv("HOME", user->pw_dir, 0);
    }
    const char *home = getenv("HOME");
    if (home && chdir(home) != 0)
        fprintf(stderr, "%s: %s\n", home, strerror(errno));
    setenv("TERM", "xterm", 1);
    // The folder in the console's colour; the mark after it says where the
    // command starts (vt.h)
    setenv("PS1", "\\[\033[34m\\]\\w #\\[\033[0m\\] \\[\033]777;p\007\\]", 1);
    setenv("PS2", "> \\[\033]777;q\007\\]", 1);
    for (int s = 1; s < 32; s++)
        signal(s, SIG_DFL);
    const char *shell = getenv("SHELL");
    if (!shell || !*shell)
        shell = "/bin/sh";
    char *plain[] = {(char *)shell, (char *)"-i", NULL};
    if (!args)
        args = plain;
    execvp(args[0], args);
    fprintf(stderr, "%s: %s\n", args[0], strerror(errno));
    _exit(127);
}

static bool start_child(char **args)
{
    struct winsize w = {vt->rows, vt->cols, 0, 0};
    child = forkpty(&tty, NULL, NULL, &w);
    if (child == 0)
        run_child(args);
    if (child < 0) {
        fprintf(stderr, "forkpty: %s\n", strerror(errno));
        return false;
    }
    fcntl(tty, F_SETFD, FD_CLOEXEC);
    fcntl(tty, F_SETFL, fcntl(tty, F_GETFL) | O_NONBLOCK);
    return true;
}

static void send_bytes(const char *s, size_t n)
{
    // A program that does not read does not stop the terminal for long
    for (int tries = 0; n && tries < 50;) {
        ssize_t did = write(tty, s, n);
        if (did > 0) {
            s += did;
            n -= did;
        }
        else if (errno == EAGAIN) {
            tries++;
            SDL_Delay(5);
        }
        else if (errno != EINTR)
            return;
    }
}

static void send(const char *s)
{
    send_bytes(s, strlen(s));
}

static void send_arrow(char which)
{
    char s[4] = {27, vt->app_keys ? 'O' : '[', which, 0};
    send(s);
}

// What the program wrote. false: it has ended and all of it was read
static bool read_child(void)
{
    static char buf[16384];
    for (int i = 0; i < 16; i++) { // then the keys and the screen
        ssize_t n = read(tty, buf, sizeof(buf));
        if (n > 0) {
            vt_write(vt, buf, n);
            if (vt->answer_n) {
                send_bytes(vt->answer, vt->answer_n);
                vt->answer_n = 0;
            }
        }
        else if (n < 0 && errno == EINTR)
            continue;
        else
            return n < 0 && errno == EAGAIN;
    }
    return true;
}

static void send_enter(void)
{
    static char whole[CMD_SIZE];
    static bool partial;
    char s[CMD_SIZE];
    if (!script && vt->marked && !vt->alt) {
        if (!vt_command(vt, s, sizeof(s)))
            s[0] = 0;
        cmd_enter(&commands, whole, &partial, s, vt->more);
        cmd_write(&commands, COMMANDS_FILE);
    }
    vt->marked = false; // until the next prompt
    send("\r");
}

// ---- Commands ----

static const struct {
    const char *label, *text;
} ready[] = {{"Free space", "df -h /mnt/SDCARD"}, {"Memory", "free"}, {"What is running", "top"}, {"Network", "ifconfig"}, {"System messages", "dmesg | tail -n 40"}};
#define READY ((int)(sizeof(ready) / sizeof(*ready)))

static void choose_command(void)
{
    static char names[CMD_MAX][64];
    int at = 0;
    draw();
    while (!quit) {
        Choice l[READY + CMD_MAX] = {{0}};
        int of[READY + CMD_MAX], n = 0;
        // The kept ones, the ready ones, the used ones
        for (int part = 0; part < 3; part++) {
            for (int i = 0; part == 1 && i < READY; i++) {
                of[n] = -1 - i;
                l[n++] = (Choice){.label = ready[i].label, .right = ready[i].text};
            }
            for (int i = 0; part != 1 && i < commands.n; i++)
                if (commands.list[i].keep == (part == 0)) {
                    fit(commands.list[i].text, 21, 290, names[i], sizeof(names[i]));
                    of[n] = i;
                    l[n++] = (Choice){.label = names[i], .right = part ? "used" : "kept"};
                }
        }
        at = at < n ? at : n - 1;
        SDLKey k = menu_key("Commands", NULL, l, n, &at, (const char *const[]){"A", "Put it in the line", "SELECT", "Keep", "X", "Remove", "B", "Close", NULL});
        const int i = of[at];
        if (k == SW_BTN_A) {
            // Over what is written there already, after the cursor too
            send("\005\025");
            send(i < 0 ? ready[-1 - i].text : commands.list[i].text);
            return;
        }
        else if (k == SW_BTN_SELECT && i >= 0) {
            commands.list[i].keep = !commands.list[i].keep;
            cmd_write(&commands, COMMANDS_FILE);
        }
        else if (k == SW_BTN_X && i >= 0) {
            cmd_remove(&commands, i);
            cmd_write(&commands, COMMANDS_FILE);
        }
        else if (k != SW_BTN_X && k != SW_BTN_SELECT)
            return;
        draw();
    }
}

// ---- Keys ----

static void set_size(int to)
{
    const int most = sizeof(sizes) / sizeof(*sizes);
    if (to < 0 || to >= most || to == size_at || script)
        return;
    int was = size_at;
    size_at = to;
    if (!font_open(sizes[size_at])) {
        size_at = was;
        font_open(sizes[size_at]);
    }
    set_window();
    FILE *f = fopen(SIZE_FILE, "w");
    if (f) {
        fprintf(f, "%d\n", size_at);
        fclose(f);
    }
}

static void type(const char *s)
{
    char one = s[0];
    if (ctrl && strlen(s) == 1) {
        ctrl = false;
        one = one >= 'a' && one <= 'z' ? one - 'a' + 1 : one >= '@' && one <= '_' ? one - '@' : one == ' ' ? 0 : one;
        send_bytes(&one, 1);
        return;
    }
    ctrl = false;
    send(s);
}

static void press(void)
{
    if (key_row < ROWS) {
        const char *s = letters[set][key_row][key_col];
        char one;
        if (set == 3 && key_row == 0 && key_col < 4)
            send_arrow("ABDC"[key_col]);
        else if (set == 3 && key_row < 2)
            send(sends[key_row][key_col]);
        else if (set == 3 && key_row == 2) {
            one = s[1] - '@';
            send_bytes(&one, 1);
        }
        else if (set == 3 && key_col == 9)
            send(E "[24~");
        else
            type(s);
        return;
    }
    switch (wide_at()) {
    case KEY_ESC: send(E); break;
    case KEY_TAB: send("\t"); break;
    case KEY_CTRL: ctrl = !ctrl; break;
    case KEY_CAPS: set = set == 0; break;
    case KEY_SIGNS: set = set == 2 ? 3 : set == 3 ? 0 : 2; break;
    case KEY_SPACE: type(" "); break;
    }
}

static void keyboard_key(SDLKey k)
{
    switch ((int)k) {
    case SW_BTN_UP: key_row = key_row ? key_row - 1 : ROWS; break;
    case SW_BTN_DOWN: key_row = key_row < ROWS ? key_row + 1 : 0; break;
    case SW_BTN_LEFT:
    case SW_BTN_RIGHT: {
        const int d = k == SW_BTN_LEFT ? COLS - 1 : 1, was = wide_at();
        do
            key_col = (key_col + d) % COLS;
        while (key_row == ROWS && wide_at() == was);
        break;
    }
    case SW_BTN_A: press(); break;
    case SW_BTN_B: send("\177"); break;
    case SW_BTN_Y: send("\t"); break;
    case SW_BTN_L1: send_arrow('D'); break;
    case SW_BTN_R1: send_arrow('C'); break;
    case SW_BTN_START: send_enter(); break;
    }
}

// The keys the menus of the scripts know (shellect.sh, the scraper's, the
// update's): A is a space, START Enter, MENU a lone Esc.
static void script_key(SDLKey k)
{
    switch ((int)k) {
    case SW_BTN_UP: send_arrow('A'); break;
    case SW_BTN_DOWN: send_arrow('B'); break;
    case SW_BTN_RIGHT: send_arrow('C'); break;
    case SW_BTN_LEFT: send_arrow('D'); break;
    case SW_BTN_A: send(" "); break;
    case SW_BTN_START: send("\r"); break;
    case SW_BTN_MENU: send(E); break;
    case SW_BTN_L1: send("e"); break;
    case SW_BTN_R1: send("t"); break;
    case SW_BTN_L2: send("\t"); break;
    case SW_BTN_R2: send("\177"); break;
    }
}

static void scroll_lines(int n)
{
    back = vt_between(back + n, 0, vt->alt ? 0 : vt->history_n);
}

// A key. false: leave
static bool on_key(SDLKey k)
{
    if (k == SW_BTN_X) {
        keys_on = !keys_on;
        ctrl = false;
        set_window();
        return true;
    }
    if (k == SW_BTN_MENU && keys_on) { // closes the keyboard, as in File Explorer
        ctrl = false;
        keys_on = false;
        set_window();
        return true;
    }
    if (keys_on && k != SW_BTN_MENU && k != SW_BTN_SELECT && k != SW_BTN_L2 && k != SW_BTN_R2) {
        if (k == SW_BTN_A || k == SW_BTN_B || k == SW_BTN_Y || k == SW_BTN_START)
            back = 0;
        keyboard_key(k);
        return true;
    }
    if (script) {
        script_key(k);
        return true;
    }
    if (keys_on && (k == SW_BTN_L2 || k == SW_BTN_R2)) { // L and R move the cursor in the line
        scroll_lines(k == SW_BTN_L2 ? vt->rows - 1 : 1 - vt->rows);
        return true;
    }
    switch ((int)k) {
    case SW_BTN_MENU:
        if (at_prompt())
            return false;
        draw();
        return !ask("CLOSE THE TERMINAL?", "A program is still running: it is closed too.", "Close");
    case SW_BTN_Y:
    case SW_BTN_SELECT:
        if (at_prompt()) {
            back = 0;
            choose_command();
        }
        else if (k == SW_BTN_Y)
            send("y");
        break;
    case SW_BTN_L1: scroll_lines(vt->rows - 1); break;
    case SW_BTN_R1: scroll_lines(1 - vt->rows); break;
    case SW_BTN_L2: set_size(size_at - 1); break;
    case SW_BTN_R2: set_size(size_at + 1); break;
    case SW_BTN_UP: send_arrow('A'); break;
    case SW_BTN_DOWN: send_arrow('B'); break;
    case SW_BTN_RIGHT: send_arrow('C'); break;
    case SW_BTN_LEFT: send_arrow('D'); break;
    case SW_BTN_B:
        if (!at_prompt())
            send("\003"); // Ctrl+C
        break;
    case SW_BTN_A:
    case SW_BTN_START:
        back = 0;
        send_enter();
        break;
    }
    return true;
}

static int loop(void)
{
    bool alive = true, redraw = true, left = false;
    int status = 0;
    long gone = vt->gone;
    Uint32 drawn = 0;
    Busy busy = {.stat = "/sys/block/mmcblk0/stat", .flag = "/tmp/video_playing"};
    while (!quit) {
        busy_look(&busy, SDL_GetTicks(), !at_prompt());
        erase_repeats = keys_on;
        // Ended: also when something it started still holds the terminal
        bool ended = waitpid(child, &status, WNOHANG) == child;
        alive = read_child() && !ended;
        if (vt->gone != gone && back) // what is being read stays where it is
            scroll_lines(vt->gone - gone);
        gone = vt->gone;
        redraw = redraw || vt->changed;
        vt->changed = false;
        while (!alive && !ended && !left) { // its terminal closed first: the end follows
            ended = waitpid(child, &status, WNOHANG) != 0;
            if (!ended) // or it goes on without: MENU leaves it
                left = quit || wait_key(20) == SW_BTN_MENU;
        }
        if (redraw && (!alive || SDL_GetTicks() - drawn >= 30)) {
            draw();
            show();
            drawn = SDL_GetTicks();
            redraw = false;
        }
        else if (!script && cui_battery_again(c))
            show();
        if (!alive)
            break;
        SDLKey k = wait_key(0);
        if (script) // its menus have always had the keys as they are
            k = swapab_key(k);
        if (k != SDLK_UNKNOWN) {
            const bool wrote = keys_on && !back && ((k == SW_BTN_A && key_row < ROWS && !ctrl) || k == SW_BTN_B || k == SW_BTN_Y || k == SW_BTN_L1 || k == SW_BTN_R1 || k == SW_BTN_START);
            if (!on_key(k))
                break;
            if (wrote)
                continue; // drawn when the program shows the letter
            // A script's own page may be on the screen: nothing over it
            redraw = redraw || !script || keys_on || k == SW_BTN_X || k == SW_BTN_MENU;
            continue;
        }
        fd_set set_of;
        struct timeval wait = {0, redraw ? 5000 : 20000};
        FD_ZERO(&set_of);
        FD_SET(tty, &set_of);
        select(tty + 1, &set_of, NULL, NULL, &wait);
    }
    busy_end(&busy);
    close(tty); // a program still there gets SIGHUP
    if (alive || left) {
        kill(child, SIGHUP);
        return quit ? 143 : 0;
    }
    return !script ? 0 : WIFEXITED(status) ? WEXITSTATUS(status) : EXIT_FAILURE;
}

int main(int argc, char *argv[])
{
    char **command = NULL;
    for (int i = 1; i < argc; i++)
        if (!strcmp(argv[i], "-e") && i + 1 < argc) {
            command = &argv[i + 1];
            script = true;
            break;
        }

    FILE *f = script ? NULL : fopen(SIZE_FILE, "r");
    if (f) {
        if (fscanf(f, "%d", &size_at) != 1 || size_at < 0 || size_at >= (int)(sizeof(sizes) / sizeof(*sizes)))
            size_at = 1;
        fclose(f);
    }
    signal(SIGPIPE, SIG_IGN);
    vt = vt_new(80, 24);
    if (!vt || !app_open())
        return EXIT_FAILURE;
    if (!font_open(script ? 16 : sizes[size_at])) {
        fprintf(stderr, "No font: %s\n", MONO_FONT);
        SDL_Quit();
        return EXIT_FAILURE;
    }
    if (!script)
        cmd_read(&commands, COMMANDS_FILE);
    set_window();
    int code = start_child(command) ? loop() : EXIT_FAILURE;
    font_close();
    SDL_Quit();
    vt_free(vt);
    return code;
}
