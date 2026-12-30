// Screen Lab: test pictures for the panel, made for RedOnion.
// Each picture is drawn at the panel's own size (640x480, 752x560 on the
// Mini v4) and shown on the next refresh, one page of the memory after the other.
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <linux/fb.h>
#include <linux/input.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>

#include "theme/render/canvas_ui.h"
#include "utils/menu_key.h"

#include "patterns.h"

#ifndef EVIOCSCLOCKID
#define EVIOCSCLOCKID _IOW('E', 0xa0, int)
#endif

#define NOTE_MS 2500 // what to look for, then only the picture

static struct fb_var_screeninfo v;
static struct fb_fix_screeninfo fix;
static int fb = -1, first_offset;
static uint8_t *mem;
static size_t bytes;
static int pages;

static uint32_t menu_px[CUI_W * CUI_H];
static Frame frame;
static uint32_t *strip;

static int test = -1, cursor, page, speed = 4;
static unsigned moved;
static int64_t opened;
static FrameClock timing;

static int64_t beat_start;
static int hits[10], nhits;

static volatile int sound_offset; // ms
static bool sound_open, held; // held: A is down
static char sound_error[64];

static volatile sig_atomic_t quit;
static int result;

static void stop(int s)
{
    (void)s;
    quit = 1;
}

static int64_t micros(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (int64_t)t.tv_sec * 1000000 + t.tv_nsec / 1000;
}

static bool screen_init(void)
{
    fb = open("/dev/fb0", O_RDWR | O_CLOEXEC);
    if (fb < 0 || ioctl(fb, FBIOGET_VSCREENINFO, &v) || ioctl(fb, FBIOGET_FSCREENINFO, &fix))
        return false;
    if (v.bits_per_pixel != 32 || v.xres < CUI_W || v.yres < CUI_H || v.xres > 1920 || v.yres > 1920)
        return false;
    if (fix.line_length < v.xres * 4)
        fix.line_length = v.xres * 4;
    size_t one = (size_t)fix.line_length * v.yres;
    if (fix.smem_len < one)
        return false;
    first_offset = v.yoffset;
    // Three pages where there are: never the one just taken off the screen
    pages = v.yres_virtual / v.yres;
    if (pages > (int)(fix.smem_len / one))
        pages = fix.smem_len / one;
    pages = pages > 3 ? 3 : pages < 1 ? 1
                                      : pages;
    bytes = one * pages;
    mem = mmap(NULL, bytes, PROT_READ | PROT_WRITE, MAP_SHARED, fb, 0);
    frame = (Frame){malloc((size_t)v.xres * v.yres * 4), v.xres, v.yres};
    strip = malloc((size_t)scroll_strip_size(v.xres, v.yres) * 4);
    return mem != MAP_FAILED && frame.px && strip;
}

// The panel is mounted upside down: the last pixel comes first. src has the
// screen's size, or the menu's, made larger on the Mini v4.
static void present(const uint32_t *src, int w, int h)
{
    int to = (v.yoffset / v.yres + 1) % pages, xres = v.xres, yres = v.yres;
    for (int y = 0; y < yres; y++) {
        const uint32_t *from = src + (size_t)(h - 1 - y * h / yres) * w;
        uint32_t *line = (uint32_t *)(mem + (size_t)(y + to * yres) * fix.line_length);
        if (w == xres)
            for (int x = 0; x < xres; x++)
                line[x] = from[xres - 1 - x] | 0xff000000;
        else
            for (int x = 0; x < xres; x++)
                line[x] = from[w - 1 - x * w / xres] | 0xff000000;
    }
    v.yoffset = to * yres;
    ioctl(fb, FBIOPAN_DISPLAY, &v); // returns at the refresh
}

// ---- Sound ----

static int rate;

static void play(void *unused, Uint8 *out, int len)
{
    static int left;
    static int64_t beat = -1;
    static int64_t start;
    (void)unused;
    if (start != beat_start) { // the test was opened again
        start = beat_start;
        beat = -1;
        left = 0;
    }
    beep_samples((int16_t *)out, len / 4, rate, micros(), start, (int64_t)sound_offset * 1000, &left, &beat);
}

static void sound_start(void)
{
    SDL_AudioSpec want = {.freq = 48000, .format = AUDIO_S16SYS, .channels = 2, .samples = 512, .callback = play}, got;
    sound_error[0] = 0;
    // Only the sound: the keys are read from the kernel
    if (SDL_Init(SDL_INIT_AUDIO) < 0 || SDL_OpenAudio(&want, &got) < 0) {
        snprintf(sound_error, sizeof(sound_error), "The sound cannot be opened now");
        return;
    }
    if (got.format != AUDIO_S16SYS || got.channels != 2 || got.freq < 8000) {
        SDL_CloseAudio();
        snprintf(sound_error, sizeof(sound_error), "The sound cannot be opened now");
        return;
    }
    rate = got.freq;
    sound_open = true;
    SDL_PauseAudio(0);
}

static void sound_stop(void)
{
    if (sound_open)
        SDL_CloseAudio();
    sound_open = false;
}

// ---- Screens ----

static void draw_menu(void)
{
    CuiCanvas ui = {menu_px, CUI_W};
    cui_rect(&ui, 0, 0, CUI_W, CUI_H, CUI_BG);
    cui_header(&ui, "monitor", "Screen Lab", "", cui_batteryLevel());
    for (int i = 0; i < NTESTS; i++) {
        int x = 16 + (i % 2) * 308, y = 74 + (i / 2) * 86;
        cui_rrect(&ui, x, y, 300, 78, 10, i == cursor ? CUI_ACCENT : CUI_PANEL);
        cui_text(&ui, x + 18, y + 27, test_title[i], 23, CUI_WHITE, CUI_LEFT);
        cui_text(&ui, x + 18, y + 55, test_what[i], 18, i == cursor ? CUI_WHITE : CUI_GREY, CUI_LEFT);
    }
    int x = 16;
    x += cui_hint(&ui, x, 452, "A", "OPEN", 20);
    x += cui_hint(&ui, x, 452, "X", "AS IN A GAME", 20);
    cui_hint(&ui, x, 452, "B", "EXIT", 20);
}

// What to look for, on a dark plate at the bottom.
static void draw_note(CuiCanvas *ui, const char *s, const char *s2)
{
    int w = cui_text_width(s, 20), w2 = s2 ? cui_text_width(s2, 18) : 0, h = s2 ? 64 : 38;
    w = (w > w2 ? w : w2) + 36;
    cui_rrect(ui, 320 - w / 2, 464 - h, w, h, 12, CUI_RGB(20, 20, 22));
    cui_text(ui, 320, 464 - h + 19, s, 20, CUI_WHITE, CUI_CENTER);
    if (s2)
        cui_text(ui, 320, 464 - 18, s2, 18, CUI_GREY, CUI_CENTER);
}

static void draw_delay(CuiCanvas *ui, int64_t seen_at)
{
    char s[64];
    int sum = 0, n = nhits < 10 ? nhits : 10;
    float phase = (beat_offset(seen_at, beat_start) + BEAT_US) % BEAT_US / (float)BEAT_US;
    if (page == 1) {
        cui_rect(ui, 0, 0, CUI_W, CUI_H, held ? 0xffffff : CUI_BG);
        if (held)
            return;
        cui_text(ui, 320, 34, "Hold A: the screen turns white", 25, CUI_WHITE, CUI_CENTER);
        cui_text(ui, 320, 210, "Film it in slow motion with a phone and count", 20, CUI_WHITE, CUI_CENTER);
        cui_text(ui, 320, 240, "the frames from the press to the light", 20, CUI_WHITE, CUI_CENTER);
        cui_text(ui, 320, 440, "Left / Right: on the beat   B: back", 18, CUI_GREY, CUI_CENTER);
        return;
    }
    cui_rect(ui, 0, 0, CUI_W, CUI_H, CUI_BG);
    cui_text(ui, 320, 34, "Press A when the ring closes", 25, CUI_WHITE, CUI_CENTER);
    cui_ring(ui, 320, 176, 60, 6, CUI_DIM);
    cui_ring(ui, 320, 176, 60 + 45 * (1 - phase) * (phase > 0), 6, CUI_ACCENT);
    cui_rect(ui, 120, 372, 400, 2, CUI_DIM);
    for (int i = 0; i < n; i++) {
        int ms = hits[(nhits - n + i) % 10], bar = ms / 4;
        sum += ms;
        bar = bar > 45 ? 45 : bar < -45 ? -45
                                        : bar;
        if (bar == 0)
            bar = 1;
        cui_rect(ui, 124 + i * 40, bar > 0 ? 372 - bar : 374, 32, abs(bar), CUI_ACCENT);
    }
    if (n) {
        int average = sum / n;
        snprintf(s, sizeof(s), "%d ms %s, average of %d", abs(average), average < 0 ? "early" : "late", n);
        cui_text(ui, 320, 306, s, 20, CUI_WHITE, CUI_CENTER);
    }
    cui_text(ui, 320, 440, "Your own timing is in it   Left / Right: without it", 18, CUI_GREY, CUI_CENTER);
}

static void draw_sound(CuiCanvas *ui, int64_t seen_at)
{
    char s[64];
    int off = beat_offset(seen_at, beat_start), ms = sound_offset;
    bool flash = off >= 0 && off < 60000;
    cui_rect(ui, 0, 0, CUI_W, CUI_H, CUI_BG);
    cui_text(ui, 320, 34, "Flash and beep together?", 25, CUI_WHITE, CUI_CENTER);
    cui_disc(ui, 320, 170, 80, flash ? CUI_WHITE : CUI_PANEL);
    cui_rect(ui, 60, 300, 520, 4, CUI_DIM);
    cui_rect(ui, 318, 282, 4, 40, CUI_WHITE);
    cui_disc(ui, 320 + off * 0.00052f, 302, 14, CUI_ACCENT);
    if (sound_error[0])
        snprintf(s, sizeof(s), "%s", sound_error);
    else if (ms)
        snprintf(s, sizeof(s), "Beep %d ms %s", abs(ms), ms < 0 ? "earlier" : "later");
    else
        snprintf(s, sizeof(s), "Beep as in a game");
    cui_text(ui, 320, 362, s, 22, CUI_WHITE, CUI_CENTER);
    cui_text(ui, 320, 392, "Left / Right until they are together", 18, CUI_GREY, CUI_CENTER);
    if (ms < 0 && !sound_error[0]) {
        snprintf(s, sizeof(s), "Together now? The sound is %d ms late", -ms);
        cui_text(ui, 320, 440, s, 18, CUI_GREY, CUI_CENTER);
    }
}

static bool moves(void) { return test >= SCROLL; }

static bool note_shown(int64_t now) { return now - opened < NOTE_MS * 1000; }

static void draw_test(int64_t now)
{
    CuiCanvas ui = {frame.px, frame.w};
    int64_t seen_at = now + (int64_t)timing.period;
    char s[64], s2[64];
    switch (test) {
    case COLORS:
        draw_colors(&frame, page);
        break;
    case SOLID:
        fill(&frame, 0, 0, frame.w, frame.h, solid_color[page]);
        break;
    case SHARP:
        draw_sharp(&frame, page);
        break;
    case LIGHT:
        draw_light(&frame, page);
        break;
    case SCROLL:
        draw_scroll(&frame, strip, page, moved);
        break;
    case GHOST:
        draw_ghost(&frame, page, moved, timing.shown);
        break;
    default: // these two are the menu's size
        ui = (CuiCanvas){menu_px, CUI_W};
        if (test == DELAY)
            draw_delay(&ui, seen_at);
        else
            draw_sound(&ui, seen_at);
        return;
    }
    // The size of the canvas the text is drawn on is the menu's: centered
    ui.px += (frame.h - CUI_H) * frame.w + (frame.w - CUI_W) / 2;
    if (test == SCROLL) {
        snprintf(s, sizeof(s), "%d pixels per frame, late frames: %d", speed, timing.late);
        snprintf(s2, sizeof(s2), "%.1f Hz   Up / Down: speed   Left / Right: %s", timing.period ? 1e6f / timing.period : 0, page ? "sideways" : "up");
        draw_note(&ui, s, s2);
    }
    else if (note_shown(now))
        draw_note(&ui, page_text[test][page], test == GHOST ? "Up / Down: speed   Left / Right: background" : "Left / Right: next   X: as in a game   B: back");
}

static void show_page(int to)
{
    int n = test_pages(test);
    page = n ? (to + n) % n : 0;
    opened = micros();
    if (test == SCROLL)
        scroll_strip(strip, frame.w, frame.h, page);
}

static void open_test(int t)
{
    test = t;
    moved = 0;
    nhits = 0;
    timing = (FrameClock){0};
    show_page(0);
    if (test == DELAY || test == SOUND)
        beat_start = opened + 1000000;
    if (test == SOUND)
        sound_start();
}

static void close_test(void)
{
    sound_stop();
    test = -1;
}

// true when the screen has to be drawn again
static bool key(struct input_event e)
{
    static bool start, select;
    if (e.type != EV_KEY)
        return false;
    // A and B exchanged as in RedOnion's other menus
    if (swapab_on()) {
        if (e.code == KEY_SPACE)
            e.code = KEY_LEFTCTRL;
        else if (e.code == KEY_LEFTCTRL)
            e.code = KEY_SPACE;
    }
    if (e.code == KEY_ENTER)
        start = e.value != 0;
    if (e.code == KEY_SPACE)
        held = e.value != 0;
    if (e.code == KEY_RIGHTCTRL)
        select = e.value != 0;
    static MenuKey menu;
    if ((start && select) || (e.value != 2 && menu_let_go(&menu, e.code == KEY_ESC, e.value == 1))) {
        quit = 1;
        return false;
    }
    int d = e.code == KEY_LEFT || e.code == KEY_UP ? -1 : 1;
    bool arrow = e.code == KEY_LEFT || e.code == KEY_RIGHT || e.code == KEY_UP || e.code == KEY_DOWN;
    if (e.value != 1 && !(e.value == 2 && arrow))
        return false;
    bool sideways = e.code == KEY_LEFT || e.code == KEY_RIGHT;

    if (test < 0) {
        if (e.code == KEY_LEFTCTRL)
            quit = 1;
        else if (e.code == KEY_SPACE)
            open_test(cursor);
        else if (e.code == KEY_LEFTSHIFT) {
            result = 10 + cursor; // launch.sh starts it in RetroArch, this and the page
            quit = 1;
        }
        else if (sideways)
            cursor ^= 1;
        else if (arrow)
            cursor = (cursor + d * 2 + NTESTS) % NTESTS;
        else
            return false;
        return true;
    }
    if (e.code == KEY_LEFTSHIFT) { // the same page as in a game, then back here
        result = 10 + 64 + page * 8 + test;
        quit = 1;
        return false;
    }
    if (e.code == KEY_LEFTCTRL)
        close_test();
    else if (test == DELAY) {
        if (sideways && e.value == 1)
            show_page(page + d);
        else if (e.code == KEY_SPACE && page == 0) {
            int64_t t = (int64_t)e.time.tv_sec * 1000000 + e.time.tv_usec;
            hits[nhits % 10] = beat_offset(t, beat_start) / 1000;
            nhits++;
        }
    }
    else if (test == SOUND) {
        if (sideways && sound_offset + d * 5 >= -300 && sound_offset + d * 5 <= 300)
            sound_offset += d * 5;
    }
    else if (sideways || e.code == KEY_SPACE) {
        if (e.value == 1)
            show_page(page + d);
    }
    else if (arrow && moves()) {
        speed -= d;
        speed = speed < 1 ? 1 : speed > 16 ? 16
                                           : speed;
    }
    else
        return false;
    return true;
}

int main(int argc, char **argv)
{
    const int from = argc > 1 ? atoi(argv[1]) : 0; // back from RetroArch
    cursor = from & (NTESTS - 1);
    signal(SIGTERM, stop);
    signal(SIGINT, stop);
    int input = open("/dev/input/event0", O_RDONLY | O_CLOEXEC);
    if (input < 0 || !screen_init()) {
        perror("Screen Lab startup");
        return 1;
    }
    // The time of a key on the same clock as the picture's
    int clock = CLOCK_MONOTONIC;
    bool same_clock = ioctl(input, EVIOCSCLOCKID, &clock) == 0;

    bool changed = true, noted = false;
    if (from & 64) {
        open_test(cursor);
        show_page(from >> 3 & 7);
    }
    while (!quit) {
        int64_t now = micros();
        if (test >= 0 && !moves() && noted && !note_shown(now))
            changed = true; // the note goes
        if (changed || moves()) {
            if (test < 0)
                draw_menu();
            else
                draw_test(now);
            bool small = test < 0 || test == DELAY || test == SOUND;
            present(small ? menu_px : frame.px, small ? CUI_W : frame.w, small ? CUI_H : frame.h);
            noted = test >= 0 && note_shown(now);
            if (moves()) {
                frame_shown(&timing, micros());
                moved += speed;
            }
        }
        changed = false;
        struct pollfd p = {input, POLLIN, 0};
        int ready = poll(&p, 1, moves() ? 0 : noted ? 100
                                                    : test < 0 ? 1000
                                                               : 30000);
        if (ready < 0 && errno != EINTR)
            break;
        if (ready == 0 && test < 0) { // for the battery
            CuiCanvas menu = {menu_px, CUI_W};
            if (cui_battery_again(&menu))
                present(menu_px, CUI_W, CUI_H);
        }
        if (ready > 0) {
            struct input_event e[32];
            ssize_t n = read(input, e, sizeof(e));
            if (n < (ssize_t)sizeof(*e))
                break;
            for (int i = 0; i < (int)(n / sizeof(*e)) && !quit; i++) {
                if (!same_clock) {
                    int64_t t = micros();
                    e[i].time.tv_sec = t / 1000000;
                    e[i].time.tv_usec = t % 1000000;
                }
                changed |= key(e[i]);
            }
        }
    }
    sound_stop();
    // Back to the page it was on: who draws next expects it
    v.yoffset = first_offset;
    memset(menu_px, 0, sizeof(menu_px));
    for (size_t i = 0; i < bytes / 4; i++)
        ((uint32_t *)mem)[i] = 0xff000000;
    ioctl(fb, FBIOPAN_DISPLAY, &v);
    close(input);
    TTF_Quit();
    return result;
}
