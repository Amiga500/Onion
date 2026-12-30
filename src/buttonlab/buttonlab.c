/*
 * Button Lab v0.3.0 - Miyoo Mini controller tester for Onion.
 * SPDX-License-Identifier: MIT
 *
 * No external artwork, fonts, or Onion internals are required. SDL 1.2 draws
 * the screen; /dev/input/event0 provides raw Linux key events (without a grab).
 */
#define _POSIX_C_SOURCE 200809L
#include <SDL/SDL.h>
#include <errno.h>
#include <fcntl.h>
#include <linux/input.h>
#include <signal.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define W 640
#define H 480
#define RESET_MS 2000u
#define MENU_EXIT_MS 3000u
#define VIEW_MS 2000u
#define FRAME_MS 30
#define VIEW_FLAG "/mnt/SDCARD/.tmp_update/config/.buttonlabDevice"
#define HOLD_POPUP_DELAY_MS 1000u
#define ARRAY_LEN(x) ((int)(sizeof(x) / sizeof((x)[0])))

typedef enum {
    UP, DOWN, LEFT, RIGHT, A, B, X, Y, L1, L2, R1, R2,
    SELECT, START, MENU, VOL_UP, VOL_DOWN, BUTTON_COUNT
} ButtonId;

typedef struct {
    const char *label;
    unsigned short linux_code;
    SDLKey sdl_code;     /* Used only if evdev cannot be opened. */
    bool core;
    bool down;
    bool seen;
    unsigned presses;
} Button;

/* Raw codes match Onion's src/common/system/keymap_hw.h.
 * SDL fallback matches common SDL 1.x/2.x Miyoo keyboard assignments.
 * The SDL fallback is not the primary source and may differ by firmware. */
/* Designated initialization makes the untested state explicit and keeps
 * -Wmissing-field-initializers quiet with the Onion build flags. */
#define BTN(text, code, fallback, is_core) \
    { .label = text, .linux_code = code, .sdl_code = fallback, \
      .core = is_core, .down = false, .seen = false, .presses = 0u }
static Button buttons[BUTTON_COUNT] = {
    [UP]       = BTN("UP",     KEY_UP,         SDLK_UP,        true),
    [DOWN]     = BTN("DOWN",   KEY_DOWN,       SDLK_DOWN,      true),
    [LEFT]     = BTN("LEFT",   KEY_LEFT,       SDLK_LEFT,      true),
    [RIGHT]    = BTN("RIGHT",  KEY_RIGHT,      SDLK_RIGHT,     true),
    [A]        = BTN("A",      KEY_SPACE,      SDLK_LCTRL,     true),
    [B]        = BTN("B",      KEY_LEFTCTRL,   SDLK_LALT,      true),
    [X]        = BTN("X",      KEY_LEFTSHIFT,  SDLK_LSHIFT,    true),
    [Y]        = BTN("Y",      KEY_LEFTALT,    SDLK_SPACE,     true),
    [L1]       = BTN("L1",     KEY_E,          SDLK_TAB,       true),
    [L2]       = BTN("L2",     KEY_TAB,        SDLK_PAGEDOWN,  true),
    [R1]       = BTN("R1",     KEY_T,          SDLK_BACKSPACE, true),
    [R2]       = BTN("R2",     KEY_BACKSPACE,  SDLK_PAGEUP,    true),
    [SELECT]   = BTN("SELECT", KEY_RIGHTCTRL,  SDLK_ESCAPE,    true),
    [START]    = BTN("START",  KEY_ENTER,      SDLK_RETURN,    true),
    [MENU]     = BTN("MENU",   KEY_ESC,        SDLK_HOME,      true),
    /* POWER is deliberately not tested: it can suspend the display via Onion. */
    [VOL_UP]   = BTN("VOL +",  KEY_VOLUMEUP,   SDLK_UNKNOWN,   false),
    [VOL_DOWN] = BTN("VOL -",  KEY_VOLUMEDOWN, SDLK_UNKNOWN,   false)
};
#undef BTN


typedef struct { uint32_t *pixels; int pitch; } Canvas;
static volatile sig_atomic_t interrupted = 0;
static int input_fd = -1;
static bool raw_input = false;
static bool needs_redraw = true;
static int last_button = -1;
static Uint32 reset_since = 0;
static Uint32 menu_since = 0;
static Uint32 view_since = 0;
static bool exit_armed = false;
static bool menu_exit_armed = false;
static bool resetting_latch = false;
static bool view_latch = false;
static bool device_view = false; /* the console drawn, not the keys alone */

/* All diagnostics go to stderr; */
#define LOG(...) do { \
    fprintf(stderr, "buttonlab: " __VA_ARGS__); \
    fputc('\n', stderr); fflush(stderr); \
} while (0)

/* Stage marker also makes a signal-related crash identifiable in the log. */
static volatile sig_atomic_t crash_stage = '0';
static void on_fatal(int sig) {
    char message[] = "buttonlab: FATAL signal 00 at stage 0\n";
    message[24] = (char)('0' + (sig / 10) % 10);
    message[25] = (char)('0' + sig % 10);
    message[36] = (char)crash_stage;
    (void)write(STDERR_FILENO, message, sizeof(message) - 1);
    _exit(128 + sig);
}

static void on_signal(int s) { (void)s; interrupted = 1; }
/* ---- The screen (RedOnion) ----
 * Two views, L1+R1 held goes from one to the other: the keys large, where a
 * thumb finds them on every model (Amiga500), or robcodedev's Mini Plus with
 * its keys where they are. A key is grey until tested, outlined in the accent
 * colour once seen, filled with it while held. */
#include "theme/render/canvas_ui.h"
#include "utils/input_wait.h"
#include "utils/sdl_keymaps.h"
#define BL_SEEN CUI_ACCENT_LIGHT
#define BL_BODY CUI_RGB(40, 40, 43)
#define BL_EDGE CUI_RGB(70, 70, 75)
#define CORE_COUNT 15

static int core_seen(void) {
    int i, n=0;
    for (i=0;i<BUTTON_COUNT;++i) if (buttons[i].core && buttons[i].seen) ++n;
    return n;
}
/* The D-pad's arrows, centred on cx,cy. */
static void arrow(CuiCanvas *c, float cx, float cy, ButtonId dir, int size, uint32_t ink) {
    int t, back = (size+1)/2;
    for (t = 0; t <= size; ++t) {
        int half = t, wide = 2*half+1;
        switch (dir) {
        case UP:    cui_rect(c,(int)cx-half,(int)cy-back+t,wide,1,ink); break;
        case DOWN:  cui_rect(c,(int)cx-half,(int)cy+back-t,wide,1,ink); break;
        case LEFT:  cui_rect(c,(int)cx-back+t,(int)cy-half,1,wide,ink); break;
        case RIGHT: cui_rect(c,(int)cx+back-t,(int)cy-half,1,wide,ink); break;
        default: break;
        }
    }
}
/* A key: r is its corners' radius, text NULL for the D-pad's arrows. */
static void key(CuiCanvas *c, int x, int y, int w, int h, float r, ButtonId id, const char *text, int size) {
    const uint32_t ink = CUI_WHITE;
    if (buttons[id].down) {
        cui_rrect(c,x-4,y-4,w+8,h+8,r+4,cui_mix(CUI_BG,CUI_ACCENT,0.45f));
        cui_rrect(c,x,y,w,h,r,CUI_ACCENT);
    } else if (buttons[id].seen) {
        cui_rrect(c,x,y,w,h,r,BL_SEEN);
        cui_rrect(c,x+2.5f,y+2.5f,w-5,h-5,r-2.5f,cui_mix(BL_BODY,CUI_ACCENT,0.45f));
    } else
        cui_rrect(c,x,y,w,h,r,CUI_TRACK);
    if (text)
        cui_text(c,x+w/2,y+h/2.0f,text,size,ink,CUI_CENTER);
    else
        arrow(c,x+w/2.0f,y+h/2.0f,id,9,ink);
}
/* One piece of the bar for each of the 15 keys, lit as they are tested. */
static void progress_bar(CuiCanvas *c, int n) {
    int i;
    for (i=0;i<CORE_COUNT;++i) {
        int x = 20+i*600/CORE_COUNT;
        cui_rrect(c,x,68,20+(i+1)*600/CORE_COUNT-x-(i<CORE_COUNT-1 ? 6 : 0),6,3,i<n ? BL_SEEN : CUI_TRACK);
    }
}
static void draw_keys(CuiCanvas *c, int n, const char *count) {
    char tmp[96];
    bool complete = n == CORE_COUNT;

    progress_bar(c,n);

    /* the last key on the left, the count on the right */
    cui_rrect(c,20,86,600,104,14,CUI_PANEL);
    if (last_button >= 0) {
        const Button *b = &buttons[last_button];
        cui_text(c,44,126,b->label,46,CUI_WHITE,CUI_LEFT);
        snprintf(tmp,sizeof(tmp),"%u press%s, %s",b->presses,b->presses == 1 ? "" : "es",
                 b->down ? "held down" : "released");
        cui_text(c,44,168,tmp,18,CUI_GREY,CUI_LEFT);
    } else {
        cui_text(c,44,126,"Press any button",30,CUI_WHITE,CUI_LEFT);
        cui_text(c,44,168,"Lit once it answers",18,CUI_GREY,CUI_LEFT);
    }
    cui_text(c,596,126,count,46,complete ? BL_SEEN : CUI_WHITE,CUI_RIGHT);
    cui_text(c,596,168,complete ? "Test complete" : "Buttons tested",18,complete ? BL_SEEN : CUI_GREY,CUI_RIGHT);

    /* behind the console, left to right; the volume keys do not count, the
     * system may use them */
    key(c,20,204,82,40,12,L1,"L1",20);
    key(c,110,204,82,40,12,L2,"L2",20);
    key(c,206,204,110,40,12,VOL_DOWN,"VOL -",20);
    key(c,324,204,110,40,12,VOL_UP,"VOL +",20);
    key(c,448,204,82,40,12,R2,"R2",20);
    key(c,538,204,82,40,12,R1,"R1",20);

    key(c,80,256,52,54,10,UP,NULL,0);
    key(c,80,362,52,54,10,DOWN,NULL,0);
    key(c,26,310,54,52,10,LEFT,NULL,0);
    key(c,132,310,54,52,10,RIGHT,NULL,0);
    cui_rect(c,82,312,48,48,CUI_TRACK);

    key(c,504,252,60,60,30,X,"X",28);
    key(c,450,306,60,60,30,Y,"Y",28);
    key(c,558,306,60,60,30,A,"A",28);
    key(c,504,360,60,60,30,B,"B",28);

    key(c,258,284,124,42,21,MENU,"MENU",20);
    key(c,204,346,112,42,21,SELECT,"SELECT",20);
    key(c,324,346,112,42,21,START,"START",20);
}
/* A key of the small console, without a halo: its neighbours are too near. */
static void small_key(CuiCanvas *c, int x, int y, int w, int h, float r, ButtonId id, float cy, int size) {
    if (buttons[id].down)
        cui_rrect(c,x,y,w,h,r,CUI_ACCENT);
    else if (buttons[id].seen) {
        cui_rrect(c,x,y,w,h,r,BL_SEEN);
        cui_rrect(c,x+2,y+2,w-4,h-4,r-2,cui_mix(BL_BODY,CUI_ACCENT,0.45f));
    } else
        cui_rrect(c,x,y,w,h,r,CUI_TRACK);
    if (size)
        cui_text(c,x+w/2,cy,buttons[id].label,size,CUI_WHITE,CUI_CENTER);
    else
        arrow(c,x+w/2.0f,cy,id,6,CUI_WHITE);
}
static void side_panel(CuiCanvas *c, int x, const char *title) {
    cui_rrect(c,x,109,174,302,14,CUI_PANEL);
    cui_text(c,x+16,130,title,CUI_LABEL_SIZE,CUI_GREY,CUI_LEFT);
}
/* robcodedev's view: a Mini Plus in its own proportions. */
static void draw_device(CuiCanvas *c, int n, const char *count) {
    char tmp[96];
    bool complete = n == CORE_COUNT;

    side_panel(c,18,"LIVE INPUT");
    if (last_button >= 0) {
        const Button *b = &buttons[last_button];
        cui_text(c,105,206,b->label,28,CUI_WHITE,CUI_CENTER);
        snprintf(tmp,sizeof(tmp),"%u press%s",b->presses,b->presses == 1 ? "" : "es");
        cui_text(c,105,240,tmp,CUI_DETAIL_SIZE,CUI_GREY,CUI_CENTER);
        cui_text(c,105,264,b->down ? "Held down" : "Released",CUI_DETAIL_SIZE,
                 b->down ? BL_SEEN : CUI_GREY,CUI_CENTER);
    } else
        cui_text(c,105,206,"Ready",24,CUI_GREY,CUI_CENTER);
    cui_text(c,105,356,"Lit = tested",CUI_HELP_SIZE,BL_SEEN,CUI_CENTER);
    cui_text(c,105,380,"Press all 15 to pass",CUI_HELP_SIZE,CUI_GREY,CUI_CENTER);

    side_panel(c,448,"VOLUME KEYS");
    small_key(c,467,212,136,34,9,VOL_UP,229,17);
    small_key(c,467,262,136,34,9,VOL_DOWN,279,17);
    cui_text(c,535,336,"Optional",CUI_HELP_SIZE,CUI_GREY,CUI_CENTER);
    cui_text(c,535,360,"May be used",CUI_HELP_SIZE,CUI_DIM,CUI_CENTER);
    cui_text(c,535,380,"by the system",CUI_HELP_SIZE,CUI_DIM,CUI_CENTER);

    /* behind the shell, their label in the part that shows */
    small_key(c,217,80,47,33,9,L1,93.5f,CUI_MIN_SIZE);
    small_key(c,267,80,47,33,9,L2,93.5f,CUI_MIN_SIZE);
    small_key(c,326,80,47,33,9,R2,93.5f,CUI_MIN_SIZE);
    small_key(c,376,80,47,33,9,R1,93.5f,CUI_MIN_SIZE);
    cui_rrect(c,204,105,232,308,30,BL_EDGE);
    cui_rrect(c,206,107,228,304,28,BL_BODY);
    cui_rrect(c,218,123,204,153,10,CUI_RGB(18,18,20));
    cui_text(c,320,146,"MIYOO MINI PLUS",CUI_LABEL_SIZE,CUI_DIM,CUI_CENTER);
    cui_text(c,320,188,count,34,complete ? BL_SEEN : CUI_WHITE,CUI_CENTER);
    cui_text(c,320,218,complete ? "Test complete" : "Buttons tested",CUI_LABEL_SIZE,
             complete ? BL_SEEN : CUI_GREY,CUI_CENTER);
    if (last_button >= 0) {
        snprintf(tmp,sizeof(tmp),"Last: %s",buttons[last_button].label);
        cui_text(c,320,250,tmp,CUI_DETAIL_SIZE,CUI_WHITE,CUI_CENTER);
    } else
        cui_text(c,320,250,"Press any button",CUI_DETAIL_SIZE,CUI_GREY,CUI_CENTER);

    small_key(c,252,293,24,25,6,UP,305.5f,0);
    small_key(c,252,343,24,25,6,DOWN,355.5f,0);
    small_key(c,227,318,25,25,6,LEFT,330.5f,0);
    small_key(c,276,318,25,25,6,RIGHT,330.5f,0);
    cui_rect(c,253,319,22,23,CUI_TRACK);
    small_key(c,358,285,34,34,17,X,302,17);
    small_key(c,333,310,34,34,17,Y,327,17);
    small_key(c,383,310,34,34,17,A,327,17);
    small_key(c,358,335,34,34,17,B,352,17);
    small_key(c,294,284,52,22,9,MENU,295,CUI_MIN_SIZE);
    small_key(c,251,378,65,22,9,SELECT,389,CUI_MIN_SIZE);
    small_key(c,325,378,65,22,9,START,389,CUI_MIN_SIZE);
}
static bool held(Uint32 since, Uint32 now) {
    return since && now - since >= HOLD_POPUP_DELAY_MS;
}
static void draw(Canvas *canvas, Uint32 now) {
    CuiCanvas ui = {canvas->pixels, canvas->pitch}, *c = &ui;
    char count[24];
    int n=core_seen();

    cui_rect(c,0,0,W,H,CUI_BG);
    cui_header(c,"pad","Button Lab",NULL,cui_batteryLevel());
    cui_text(c,60+cui_text_width("Button Lab",25)+10,31,"v0.3.0",CUI_HELP_SIZE,CUI_DIM,CUI_LEFT);
    snprintf(count,sizeof(count),"%d / %d",n,CORE_COUNT);
    if (device_view)
        draw_device(c,n,count);
    else
        draw_keys(c,n,count);

    /* footer: the exits, or the progress of a held gesture */
    cui_rect(c,0,432,W,48,CUI_HEAD);
    if (held(menu_since,now) || held(reset_since,now) || held(view_since,now)) {
        bool menu = held(menu_since,now), reset = !menu && held(reset_since,now);
        unsigned total = menu ? MENU_EXIT_MS : reset ? RESET_MS : VIEW_MS;
        unsigned elapsed = now - (menu ? menu_since : reset ? reset_since : view_since);
        if (elapsed > total) elapsed = total;
        cui_text(c,20,448,menu ? "Hold MENU to exit" : reset ? "Hold X+Y to reset" : "Hold L1+R1 for the other view",
                 18,CUI_WHITE,CUI_LEFT);
        cui_progress(c,20,464,600,8,(float)elapsed/(float)total);
    } else {
        int x = 20;
        x += cui_hint(c,x,456,"SELECT+START","EXIT",20);
        x += cui_hint(c,x,456,"X+Y","HOLD: RESET",20);
        if (raw_input)
            cui_hint(c,x,456,"L1+R1","HOLD: VIEW",20);
        else
            cui_text(c,620,456,"SDL input mode",CUI_HELP_SIZE,CUI_WARN,CUI_RIGHT);
    }
}

static void set_button(ButtonId id, bool down) {
    Button *b=&buttons[id];
    if (b->down==down) return;
    b->down=down;
    if (down) {
        b->seen=true;
        ++b->presses;
        last_button=id;
    }
    needs_redraw=true;
}
static void read_evdev(void) {
    struct input_event e;
    ssize_t size;
    while ((size=read(input_fd,&e,sizeof(e))) == (ssize_t)sizeof(e)) {
        int i;
        if (e.type != EV_KEY || e.value == 2) continue; /* Repeat isn't a new press. */
        for(i=0;i<BUTTON_COUNT;++i)
            if (e.code==buttons[i].linux_code) { set_button((ButtonId)i,e.value==1); break; }
    }
    if (size == 0 || (size < 0 && errno != EAGAIN && errno != EINTR)) {
        /* A disconnected input node is not expected on Miyoo, but SDL
           fallback is preferable to leaving a permanently unresponsive app. */
        close(input_fd); input_fd=-1; raw_input=false; needs_redraw=true;
    }
}
static void read_sdl(SDL_Event *e) {
    int i;
    if (e->type != SDL_KEYDOWN && e->type != SDL_KEYUP) return;
    if (raw_input) return; /* Never count the same physical event twice. */
    for(i=0;i<BUTTON_COUNT;++i)
        if (buttons[i].sdl_code != SDLK_UNKNOWN && e->key.keysym.sym == buttons[i].sdl_code) {
            set_button((ButtonId)i,e->type==SDL_KEYDOWN);
            break;
        }
}
static void reset_test(void) {
    int i;
    for(i=0;i<BUTTON_COUNT;++i) { buttons[i].seen=false; buttons[i].presses=0; }
    last_button=-1;
    needs_redraw=true;
}
static void process_gestures(Uint32 now, bool *quit) {
    /* SELECT+START is a single chord with no hold timer. Wait for both
     * releases before closing so held keys cannot leak into MainUI. */
    if (!exit_armed && buttons[SELECT].down && buttons[START].down) {
        exit_armed = true;
        LOG("SELECT+START exit requested; waiting for release");
    }
    if (exit_armed) {
        if (!buttons[SELECT].down && !buttons[START].down) *quit = true;
        return;
    }

    /* Holding MENU for 3 seconds also requests exit. Keep the app active
     * until MENU is released, avoiding a still-held MENU in MainUI. */
    if (buttons[MENU].down) {
        if (!menu_since) menu_since = now ? now : 1;
        if (!menu_exit_armed && now - menu_since >= MENU_EXIT_MS) {
            menu_exit_armed = true;
            LOG("MENU held for 3 seconds; waiting for release to exit");
        }
        needs_redraw = true;
    } else {
        if (menu_exit_armed) {
            *quit = true;
            return;
        }
        menu_since = 0;
    }
    if (menu_exit_armed) return;

    /* Reset is independent of exiting and retains the 2-second hold. */
    if (buttons[X].down && buttons[Y].down) {
        if (!reset_since && !resetting_latch) reset_since = now ? now : 1;
        if (reset_since && now - reset_since >= RESET_MS) {
            reset_test();
            reset_since = 0;
            resetting_latch = true;
        } else if (reset_since) needs_redraw = true;
    } else {
        reset_since = 0;
        resetting_latch = false;
    }

    /* The other view, kept for the next time. */
    if (buttons[L1].down && buttons[R1].down) {
        if (!view_since && !view_latch) view_since = now ? now : 1;
        if (view_since && now - view_since >= VIEW_MS) {
            device_view = !device_view;
            if (device_view) {
                int fd = open(VIEW_FLAG, O_WRONLY | O_CREAT, 0644);
                if (fd >= 0) close(fd);
            } else
                unlink(VIEW_FLAG);
            view_since = 0;
            view_latch = true;
        }
        needs_redraw = true;
    } else {
        view_since = 0;
        view_latch = false;
    }
}
/* Copy the software-rendered 0x00RRGGBB canvas into the Miyoo SDL screen.
 *
 * On Miyoo Mini / Mini Plus the physical LCD is mounted 180 degrees relative
 * to the default SDL software framebuffer. Rotate BOTH axes here, at the
 * output boundary, so drawing coordinates and input/UI logic stay unchanged.
 * The inverse mapping is: destination(x,y) = source(W-1-x,H-1-y).
 */
static uint32_t convert_pixel(uint32_t color, const SDL_PixelFormat *fmt) {
    return (((color >> 16 & 255u) >> fmt->Rloss) << fmt->Rshift) |
           (((color >>  8 & 255u) >> fmt->Gloss) << fmt->Gshift) |
           (((color       & 255u) >> fmt->Bloss) << fmt->Bshift);
}

static bool present(SDL_Surface *screen, const uint32_t *pixels) {
    int y, x, bpp;
    SDL_PixelFormat *fmt = screen->format;
    bool locked = SDL_MUSTLOCK(screen);
    if (locked && SDL_LockSurface(screen) != 0) {
        LOG("SDL_LockSurface failed: %s", SDL_GetError());
        return false;
    }
    bpp = fmt->BytesPerPixel;
    if (!screen->pixels || (bpp != 2 && bpp != 4) ||
        screen->w != W || screen->h != H || screen->pitch < W * bpp ||
        screen->pitch % bpp != 0) {
        LOG("unsupported screen: %dx%d, pitch=%d, bpp=%d, pixels=%p",
            screen->w, screen->h, screen->pitch, bpp, screen->pixels);
        if (locked) SDL_UnlockSurface(screen);
        return false;
    }
    for (y = 0; y < H; ++y) {
        const uint32_t *src = pixels + (H - 1 - y) * W;
        void *row = (unsigned char *)screen->pixels + y * screen->pitch;
        if (bpp == 4) {
            uint32_t *dst = (uint32_t *)row;
            if (fmt->Rmask == 0x00ff0000u && fmt->Gmask == 0x0000ff00u &&
                fmt->Bmask == 0x000000ffu) {
                for (x = 0; x < W; ++x) dst[x] = src[W - 1 - x];
            } else {
                for (x = 0; x < W; ++x)
                    dst[x] = convert_pixel(src[W - 1 - x], fmt);
            }
        } else {
            uint16_t *dst = (uint16_t *)row;
            for (x = 0; x < W; ++x)
                dst[x] = (uint16_t)convert_pixel(src[W - 1 - x], fmt);
        }
    }
    if (locked) SDL_UnlockSurface(screen);
    if (SDL_Flip(screen) != 0) {
        LOG("SDL_Flip failed: %s", SDL_GetError());
        return false;
    }
    return true;
}

int main(int argc, char **argv) {
    SDL_Surface *screen = NULL;
    uint32_t *pixels = NULL;
    SDL_Event event;
    bool quit = false;
    Uint32 last_frame = 0;
    int result = 1;
    (void)argc; (void)argv;
    signal(SIGINT, on_signal);
    signal(SIGTERM, on_signal);
    signal(SIGSEGV, on_fatal);
    signal(SIGBUS, on_fatal);
    signal(SIGILL, on_fatal);
    signal(SIGABRT, on_fatal);

    crash_stage = '1';
    LOG("v0.3.0 startup; init input");
    input_fd = open("/dev/input/event0", O_RDONLY | O_NONBLOCK);
    raw_input = input_fd >= 0;
    if (!raw_input) LOG("cannot open /dev/input/event0; SDL fallback: %s", strerror(errno));
    else LOG("evdev input available");
    device_view = access(VIEW_FLAG, F_OK) == 0;

    crash_stage = '2';
    LOG("calling SDL_Init");
    if (SDL_Init(SDL_INIT_VIDEO) < 0) {
        LOG("SDL_Init failed: %s", SDL_GetError());
        goto done;
    }
    LOG("SDL_Init OK");
    SDL_ShowCursor(SDL_DISABLE);
    SDL_EnableKeyRepeat(0, 0);

    crash_stage = '3';
    LOG("calling SDL_SetVideoMode(640,480,32)");
    screen = SDL_SetVideoMode(W, H, 32, SDL_SWSURFACE);
    if (!screen) {
        LOG("32-bit video mode failed: %s; trying RGB565", SDL_GetError());
        screen = SDL_SetVideoMode(W, H, 16, SDL_SWSURFACE);
    }
    if (!screen) {
        LOG("SDL_SetVideoMode failed: %s", SDL_GetError());
        goto done_sdl;
    }
    if (!screen->format) {
        LOG("SDL screen has no pixel format");
        goto done_sdl;
    }
    LOG("SDL screen: %dx%d, pitch=%d, bpp=%d",
        screen->w, screen->h, screen->pitch, screen->format->BitsPerPixel);

    crash_stage = '4';
    pixels = calloc((size_t)W * H, sizeof(*pixels));
    if (!pixels) {
        LOG("not enough RAM for 640x480 software canvas");
        goto done_sdl;
    }
    LOG("canvas allocated; entering render loop");
    while (!interrupted && !quit) {
        Uint32 now = SDL_GetTicks();
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_QUIT) quit = true;
            else read_sdl(&event);
        }
        if (input_fd >= 0) read_evdev();
        process_gestures(now, &quit);
        if (needs_redraw && now - last_frame >= FRAME_MS) {
            Canvas canvas = { pixels, W };
            crash_stage = '5';
            draw(&canvas, now);
            crash_stage = '6';
            if (!present(screen, pixels)) break;
            crash_stage = '7';
            if (!last_frame) LOG("first frame presented successfully");
            last_frame = now;
            needs_redraw = false;
        }
        else {
            CuiCanvas canvas = {pixels, W};
            if (last_frame && cui_battery_again(&canvas) && !present(screen, pixels)) break;
        }
        /* Until the next key, or the next frame while a ring fills: a look 4
         * times a second at rest, not 60. SDL's own keys do not end it. */
        input_wait(!raw_input ? 16 : needs_redraw || menu_since || reset_since || view_since ? FRAME_MS : 250);
    }
    if (quit || interrupted) result = 0;
    LOG("render loop ended (quit=%d, signal=%d, result=%d)", quit, interrupted, result);
    free(pixels);
done_sdl:
    SDL_Quit();
done:
    if (input_fd >= 0) close(input_fd);
    LOG("shutdown");
    return result;
}
