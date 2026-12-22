/**
 * @file test_gs_input.c
 * @brief The GameSwitcher's keys: its direct reader (utils/sdl_direct_fb.h)
 *        and its handlers (gameSwitcher/gs_keystate.h), cut from the sources
 *
 * Read from the input device (a pipe here) as in a game's overlay:
 *  - a press and its release waiting together (a slow frame) are read one a
 *    call, as in keystate.h: the tap was lost, the first ones after opening;
 *  - a key still held does not act again with another key's event: this
 *    reader has no repeats, it stays PRESSED;
 *  - with Swap A/B, MENU + the physical A (the recorder's keys) does not go
 *    back to the menu.
 *
 * Build and run: make -f Makefile.unit test_gs_input
 */

#include "onion_test.h"

#include <linux/input.h>
#include <poll.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#define SWAPAB_FLAG_PATH "/tmp/test_gs_input_swapab"
#include "utils/keystate.h"

#include "system/keymap_hw.h"
#include "system/keymap_sw.h"
#define print_debug(x)
#define printf_debug(...)

static Uint32 ticks = 1000;
Uint32 SDL_GetTicks(void) { return ticks; }
void SDL_Delay(Uint32 ms) { ticks += ms; }
int SDL_PollEvent(SDL_Event *event) { (void)event; return 0; }
Uint8 *SDL_GetKeyState(int *numkeys) { (void)numkeys; return NULL; }

static bool _render_direct_to_fb = true;
static int _input_fd = -1;
static struct pollfd _fds[1];
#ifdef GS_INPUT_READER /* not given to the dependency listing (-MM) */
#include GS_INPUT_READER
#endif

/* ---- what the handlers use of the GameSwitcher ---- */

#include "../src/gameSwitcher/gs_longpress.h"
#include "../src/gameSwitcher/gs_menu_a.h"
#define VIEW_NORMAL 0
#define VIEW_MINIMAL 1
#define VIEW_FULLSCREEN -1
#define POP_MENU_ACTION_LOAD 2
typedef struct {
    int action_id;
} ListItem;
typedef struct {
    bool _created;
    int pos;
} List;
typedef struct {
    List pop_menu_list;
    bool quit, exit_to_menu, changed, current_game_changed, brightness_changed, pop_menu_open;
    bool show_time, show_total, show_legend;
    int view_mode, view_restore, current_game;
    uint32_t last_ticks, legend_start, brightness_start;
} AppState;

static AppState st;
static struct {
    int brightness;
} settings = {5};
static struct {
    int selected_slot, slot_count;
} g_save_state_info = {0, 3};
static int removed, activated, game_list_len;
static bool romscreen_prefetch_play_time;
static pthread_mutex_t meta_mutex = PTHREAD_MUTEX_INITIALIZER;
static void *screen;

static void settings_setBrightness(int v, bool a, bool b) { (void)a; (void)b; settings.brightness = v; }
static void settings_load(void) {}
static void config_flag_set(const char *key, bool value) { (void)key; (void)value; }
static void popMenu_destroy(void) {}
static void popMenu_finishScan(bool update) { (void)update; }
static bool popMenu_rebuildIfRequested(void) { return false; }
static void popMenu_deleteSaveState(void) {}
static void setLoadPreview(void) {}
static bool list_activateItem(List *list) { (void)list; activated++; return true; }
static bool list_keyDown(List *list, bool rep) { (void)rep; list->pos++; return true; }
static bool list_keyUp(List *list, bool rep) { (void)rep; list->pos--; return true; }
static ListItem *list_currentItem(List *list) { (void)list; return NULL; }
static void removeCurrentItem(void) { removed++; game_list_len--; }
static void loadRomScreen(int i) { (void)i; }
static void render(void) {}
static void theme_renderDialog(void *s, const char *a, const char *b, bool c) { (void)s; (void)a; (void)b; (void)c; }
#ifdef GS_INPUT_HANDLERS
#include GS_INPUT_HANDLERS
#endif

/* ---- the input device ---- */

static int device = -1;
static int late[16][2], late_len, late_pos;

static void put(int type, int code, int value)
{
    struct input_event ev = {0};
    ev.type = type;
    ev.code = code;
    ev.value = value;
    if (write(device, &ev, sizeof(ev)) != (ssize_t)sizeof(ev))
        perror("write");
}
static void key(int code, int value)
{
    put(EV_KEY, code, value);
    put(EV_SYN, SYN_REPORT, 0);
}
static void tap(int code)
{
    key(code, 1);
    key(code, 0);
}
static void later(int code, int value)
{
    late[late_len][0] = code;
    late[late_len++][1] = value;
}
static void passes(int n)
{
    while (n-- > 0 && !st.quit) {
        if (late_pos < late_len) {
            key(late[late_pos][0], late[late_pos][1]);
            late_pos++;
        }
        handleKeystate(&st);
        ticks += 33;
    }
}
static void fresh(bool swap)
{
    int fd[2];
    if (device >= 0) {
        close(device);
        close(_input_fd);
    }
    if (pipe(fd) != 0) {
        perror("pipe");
        return;
    }
    _input_fd = _fds[0].fd = fd[0];
    _fds[0].events = POLLIN;
    device = fd[1];
    memset(&st, 0, sizeof(st));
    memset(&_gs_keystate, 0, sizeof(_gs_keystate));
    removed = activated = late_len = late_pos = 0;
    settings.brightness = 5;
    game_list_len = 10;
    unlink(SWAPAB_FLAG_PATH);
    if (swap)
        fclose(fopen(SWAPAB_FLAG_PATH, "w"));
    swapab_reload();
    keystate_last_call = 0;
    passes(1);
}

TEST(a_tap_read_in_one_go_is_not_lost)
{
    KeyState keys[320] = {0};
    bool quit = false;
    SDLKey changed = 0;
    fresh(false);
    key(HW_BTN_X, 2); /* repeats waiting: not a call each */
    key(HW_BTN_X, 2);
    tap(HW_BTN_A);
    ASSERT_TRUE(_updateKeystate(keys, &quit, true, &changed));
    ASSERT_EQ(changed, SW_BTN_A);
    ASSERT_EQ(keys[SW_BTN_A], PRESSED);
    ASSERT_TRUE(_updateKeystate(keys, &quit, true, &changed));
    ASSERT_EQ(keys[SW_BTN_A], RELEASED);
    ASSERT_FALSE(_updateKeystate(keys, &quit, true, &changed));

    fresh(false);
    tap(HW_BTN_A);
    passes(5);
    ASSERT_TRUE(st.quit && !st.exit_to_menu);
    fresh(false);
    tap(HW_BTN_MENU);
    passes(5);
    ASSERT_TRUE(st.quit && !st.exit_to_menu);
    fresh(false);
    tap(HW_BTN_B);
    passes(5);
    ASSERT_TRUE(st.quit && st.exit_to_menu);
    fresh(false);
    tap(HW_BTN_RIGHT);
    tap(HW_BTN_RIGHT);
    tap(HW_BTN_RIGHT);
    passes(9);
    ASSERT_EQ(st.current_game, 3);
    fresh(false);
    tap(HW_BTN_START);
    passes(5);
    ASSERT_TRUE(st.pop_menu_open);
}

TEST(keys_pressed_during_a_wait_are_dropped)
{
    fresh(false);
    ticks += 900; /* "State saved" on the screen */
    tap(HW_BTN_A);
    passes(5);
    ASSERT_FALSE(st.quit);

    KeyState keys[320] = {0};
    bool quit = false;
    fresh(false);
    tap(HW_BTN_A);
    ASSERT_FALSE(_updateKeystate(keys, &quit, false, NULL)); /* not enabled */
    ASSERT_FALSE(_updateKeystate(keys, &quit, true, NULL));
}

TEST(menu_and_a_neither_resume_nor_close)
{
    for (int first = 0; first < 2; first++) {
        fresh(false);
        key(first ? HW_BTN_A : HW_BTN_MENU, 1);
        key(first ? HW_BTN_MENU : HW_BTN_A, 1);
        passes(3);
        key(HW_BTN_MENU, 0);
        key(HW_BTN_A, 0);
        passes(5);
        ASSERT_FALSE(st.quit);
        tap(HW_BTN_MENU);
        passes(5);
        ASSERT_TRUE(st.quit);
    }
    fresh(false);
    key(HW_BTN_MENU, 1);
    tap(HW_BTN_UP);
    key(HW_BTN_MENU, 0);
    passes(9);
    ASSERT_FALSE(st.quit);
    ASSERT_EQ(settings.brightness, 6);
    fresh(false);
    key(HW_BTN_MENU, 0); /* the MENU that opened it */
    passes(3);
    ASSERT_FALSE(st.quit);
}

TEST(a_held_key_does_not_act_with_the_others)
{
    fresh(false);
    later(HW_BTN_RIGHT, 1);
    later(HW_BTN_A, 1);
    later(HW_BTN_RIGHT, 0);
    later(HW_BTN_A, 0);
    passes(6);
    ASSERT_TRUE(st.quit);
    ASSERT_EQ(st.current_game, 1);

    fresh(false);
    later(HW_BTN_START, 1);
    later(HW_BTN_DOWN, 1);
    later(HW_BTN_START, 0);
    later(HW_BTN_DOWN, 0);
    passes(6);
    ASSERT_TRUE(st.pop_menu_open);
    ASSERT_EQ(settings.brightness, 5);

    /* the dialog "Remove from history": B closes it, not the GameSwitcher */
    fresh(false);
    key(HW_BTN_X, 1);
    key(HW_BTN_B, 1);
    key(HW_BTN_X, 0);
    key(HW_BTN_B, 0);
    passes(8);
    ASSERT_FALSE(st.quit);
    ASSERT_EQ(removed, 0);

    /* A there removes one game and starts none */
    fresh(false);
    key(HW_BTN_X, 1);
    key(HW_BTN_A, 1);
    key(HW_BTN_X, 0);
    key(HW_BTN_A, 0);
    passes(8);
    ASSERT_EQ(removed, 1);
    ASSERT_FALSE(st.quit);
}

TEST(swap_ab_the_recorders_keys_do_not_leave)
{
    fresh(true);
    later(HW_BTN_MENU, 1);
    later(HW_BTN_A, 1);
    later(HW_BTN_A, 0);
    later(HW_BTN_MENU, 0);
    passes(7);
    ASSERT_FALSE(st.quit);
    fresh(true);
    st.pop_menu_open = st.pop_menu_list._created = true;
    later(HW_BTN_MENU, 1);
    later(HW_BTN_A, 1);
    later(HW_BTN_A, 0);
    later(HW_BTN_MENU, 0);
    passes(7);
    ASSERT_TRUE(st.pop_menu_open);
    fresh(true);
    tap(HW_BTN_A); /* alone: the menus' B */
    passes(5);
    ASSERT_TRUE(st.quit && st.exit_to_menu);
    fresh(true);
    tap(HW_BTN_B);
    passes(5);
    ASSERT_TRUE(st.quit && !st.exit_to_menu);
}

int main(void)
{
    printf("\n=== GameSwitcher input Tests ===\n\n");
    RUN_TEST(a_tap_read_in_one_go_is_not_lost);
    RUN_TEST(keys_pressed_during_a_wait_are_dropped);
    RUN_TEST(menu_and_a_neither_resume_nor_close);
    RUN_TEST(a_held_key_does_not_act_with_the_others);
    RUN_TEST(swap_ab_the_recorders_keys_do_not_leave);
    unlink(SWAPAB_FLAG_PATH);
    TEST_REPORT();
    return test_failures == 0 ? 0 : 1;
}
