/**
 * @file test_keystate.c
 * @brief Tests for updateKeystate() and keystate_resync() (utils/keystate.h)
 *
 * Tweaks runs an item's action on A PRESSED. It used to force A back to
 * RELEASED after the action, so every key repeat of a held A arrived as a
 * new press and ran the action again ("Start/stop recorder" started and
 * stopped the recording in a loop). keystate_resync() keeps A down while
 * SDL still sees it down, and releases it when a dialog has already read
 * the release.
 *
 * Swap A/B in menus (.swapab, issue #328): A and B are exchanged as they
 * are read, press, repeat and release alike; the other keys stay; the
 * resync looks at the physical key of the menu's A or B.
 *
 * Build and run: make -f Makefile.unit test_keystate
 */

#include "onion_test.h"

#include <stdbool.h>
#include <string.h>

#define SWAPAB_DEVICE_PATH "/mnt/SDCARD/.tmp_update/config/.swapab"
#define SWAPAB_FLAG_PATH "/tmp/test_keystate_swapab"
/* The pause of a call that read no key, counted instead of waited */
#define INPUT_WAIT_H__
static int pauses = 0;
static int last_pause = 0;
static bool input_wait(int ms)
{
    pauses += ms > 0;
    last_pause = ms;
    return false;
}
#include "utils/keystate.h"
#include <stdio.h>
#include <unistd.h>

/* ---- SDL stubs: a scripted event queue and the SDL key array ---- */

static SDL_Event queue[32];
static int queue_len = 0, queue_pos = 0;
static Uint8 sdl_keys[320];

static void push(Uint8 type, SDLKey key)
{
    queue[queue_len].type = type;
    queue[queue_len].key.type = type;
    queue[queue_len].key.keysym.sym = key;
    queue_len++;
}

int SDL_PollEvent(SDL_Event *event)
{
    if (queue_pos >= queue_len)
        return 0;
    *event = queue[queue_pos++];
    /* SDL updates its key array as it hands out key events */
    if (event->type == SDL_KEYDOWN)
        sdl_keys[event->key.keysym.sym] = 1;
    else if (event->type == SDL_KEYUP)
        sdl_keys[event->key.keysym.sym] = 0;
    return 1;
}

static Uint32 ticks = 0;
Uint32 SDL_GetTicks(void) { return ticks; }

Uint8 *SDL_GetKeyState(int *numkeys)
{
    if (numkeys != NULL)
        *numkeys = (int)sizeof(sdl_keys);
    return sdl_keys;
}

static KeyState keystate[320];
static int actions;

static void reset(void)
{
    queue_len = queue_pos = 0;
    memset(sdl_keys, 0, sizeof(sdl_keys));
    memset(keystate, 0, sizeof(keystate));
    actions = 0;
}

/* One event per poll, as Tweaks does: an action on A PRESSED, then the
 * key resynchronised. */
static void run_events(void (*action)(void))
{
    bool quit = false;
    SDLKey changed = SDLK_UNKNOWN;
    while (queue_pos < queue_len) {
        int saved_len = queue_len;
        queue_len = queue_pos + 1; /* hand out a single event */
        if (updateKeystate(keystate, &quit, true, &changed) && keystate[SDLK_SPACE] == PRESSED) {
            actions++;
            if (action != NULL)
                action();
            keystate[SDLK_SPACE] = keystate_resync(SDLK_SPACE);
        }
        queue_len = saved_len;
    }
}

TEST(held_key_runs_the_action_once) {
    reset();
    push(SDL_KEYDOWN, SDLK_SPACE);
    for (int i = 0; i < 6; i++)
        push(SDL_KEYDOWN, SDLK_SPACE); /* SDL key repeat */
    push(SDL_KEYUP, SDLK_SPACE);
    run_events(NULL);
    ASSERT_EQ(actions, 1);
    ASSERT_EQ(keystate[SDLK_SPACE], RELEASED);
}

TEST(each_new_press_runs_the_action) {
    reset();
    push(SDL_KEYDOWN, SDLK_SPACE);
    push(SDL_KEYUP, SDLK_SPACE);
    push(SDL_KEYDOWN, SDLK_SPACE);
    push(SDL_KEYDOWN, SDLK_SPACE);
    push(SDL_KEYUP, SDLK_SPACE);
    run_events(NULL);
    ASSERT_EQ(actions, 2);
}

/* An action whose dialog reads the release itself: the next press must
 * still count (why Tweaks forced RELEASED in the first place). */
static void dialog_reads_release(void)
{
    SDL_Event ev;
    if (queue_pos < queue_len && queue[queue_pos].type == SDL_KEYUP) {
        int saved_len = queue_len;
        queue_len = queue_pos + 1;
        SDL_PollEvent(&ev);
        queue_len = saved_len;
    }
}

TEST(press_after_a_dialog_is_not_lost) {
    reset();
    push(SDL_KEYDOWN, SDLK_SPACE);
    push(SDL_KEYUP, SDLK_SPACE); /* read by the dialog */
    push(SDL_KEYDOWN, SDLK_SPACE);
    push(SDL_KEYUP, SDLK_SPACE);
    run_events(dialog_reads_release);
    ASSERT_EQ(actions, 2);
}

/* Press and release of A queued together, as in a slow frame (Tweaks drew
 * its whole screen when keymon's brightness bar went, about 140 ms a
 * frame): one call saw only the release, and the press was lost (#363). */
TEST(press_and_release_in_one_frame_is_not_lost) {
    reset();
    bool quit = false;
    SDLKey changed = SDLK_UNKNOWN;
    push(SDL_KEYDOWN, SDLK_SPACE);
    push(SDL_KEYUP, SDLK_SPACE);
    ASSERT_TRUE(updateKeystate(keystate, &quit, true, &changed));
    ASSERT_EQ(keystate[SDLK_SPACE], PRESSED);
    ASSERT_EQ(changed, SDLK_SPACE);
    ASSERT_TRUE(updateKeystate(keystate, &quit, true, &changed));
    ASSERT_EQ(keystate[SDLK_SPACE], RELEASED);
    ASSERT_FALSE(updateKeystate(keystate, &quit, true, &changed));
}

/* Two keys in one frame: each reported in its own call, so changed_key
 * names the key that changed. */
TEST(two_keys_in_one_frame_one_each_call) {
    reset();
    bool quit = false;
    SDLKey changed = SDLK_UNKNOWN;
    push(SDL_KEYDOWN, (SDLKey)273); /* UP */
    push(SDL_KEYDOWN, SDLK_SPACE);
    ASSERT_TRUE(updateKeystate(keystate, &quit, true, &changed));
    ASSERT_EQ(changed, (SDLKey)273);
    ASSERT_EQ(keystate[SDLK_SPACE], RELEASED);
    ASSERT_TRUE(updateKeystate(keystate, &quit, true, &changed));
    ASSERT_EQ(changed, SDLK_SPACE);
    ASSERT_EQ(keystate[SDLK_SPACE], PRESSED);
}

/* Disabled: the events are still all read and dropped. */
TEST(disabled_drops_every_event) {
    reset();
    bool quit = false;
    push(SDL_KEYDOWN, SDLK_SPACE);
    push(SDL_KEYUP, SDLK_SPACE);
    ASSERT_FALSE(updateKeystate(keystate, &quit, false, NULL));
    ASSERT_EQ(queue_pos, 2);
}

/* A tap made while the program was busy (no call for over 0.5 s: a script,
 * a tool) is dropped, as before: a second B during "Resizing icons..."
 * left one more menu, a second A during "Applying tool..." ran it again. */
TEST(tap_during_a_wait_is_dropped) {
    reset();
    bool quit = false;
    SDLKey changed = SDLK_UNKNOWN;
    ticks = 1000;
    updateKeystate(keystate, &quit, true, &changed); /* the frame before the wait */
    ticks = 2600;                                    /* 1.6 s later */
    push(SDL_KEYDOWN, SDLK_SPACE);
    push(SDL_KEYUP, SDLK_SPACE);
    updateKeystate(keystate, &quit, true, &changed);
    ASSERT_EQ(keystate[SDLK_SPACE], RELEASED);
    ASSERT_EQ(queue_pos, 2); /* both read in that call */
    /* back to normal frames: a quick tap in a slow frame is still seen */
    ticks = 2740;
    push(SDL_KEYDOWN, SDLK_SPACE);
    push(SDL_KEYUP, SDLK_SPACE);
    updateKeystate(keystate, &quit, true, &changed);
    ASSERT_EQ(keystate[SDLK_SPACE], PRESSED);
    ticks = 0;
}

/* A key pressed during the wait and still held afterwards counts as pressed. */
TEST(key_held_through_a_wait_is_pressed) {
    reset();
    bool quit = false;
    ticks = 1000;
    updateKeystate(keystate, &quit, true, NULL);
    ticks = 3000;
    push(SDL_KEYDOWN, SDLK_SPACE);
    updateKeystate(keystate, &quit, true, NULL);
    ASSERT_EQ(keystate[SDLK_SPACE], PRESSED);
    ticks = 0;
}

TEST(resync_follows_sdl) {
    reset();
    ASSERT_EQ(keystate_resync(SDLK_SPACE), RELEASED);
    sdl_keys[SDLK_SPACE] = 1;
    ASSERT_EQ(keystate_resync(SDLK_SPACE), PRESSED);
}

static void swap(bool on)
{
    if (on) {
        FILE *f = fopen(SWAPAB_FLAG_PATH, "w");
        if (f)
            fclose(f);
    }
    else
        unlink(SWAPAB_FLAG_PATH);
    swapab_reload();
}

/* No flag: A is A */
TEST(no_swap_a_is_a) {
    reset();
    swap(false);
    bool quit = false;
    SDLKey changed = SDLK_UNKNOWN;
    push(SDL_KEYDOWN, SW_BTN_A);
    ASSERT_TRUE(updateKeystate(keystate, &quit, true, &changed));
    ASSERT_EQ(changed, SW_BTN_A);
    ASSERT_EQ(keystate[SW_BTN_A], PRESSED);
    ASSERT_EQ(keystate[SW_BTN_B], RELEASED);
}

/* The flag: the physical A is the menus' B, and B is A, on press, repeat and
 * release; X, START and the d-pad stay */
TEST(swap_exchanges_a_and_b_only) {
    reset();
    swap(true);
    bool quit = false;
    SDLKey changed = SDLK_UNKNOWN;
    push(SDL_KEYDOWN, SW_BTN_A);
    ASSERT_TRUE(updateKeystate(keystate, &quit, true, &changed));
    ASSERT_EQ(changed, SW_BTN_B);
    ASSERT_EQ(keystate[SW_BTN_B], PRESSED);
    ASSERT_EQ(keystate[SW_BTN_A], RELEASED);
    push(SDL_KEYDOWN, SW_BTN_A); /* SDL key repeat */
    updateKeystate(keystate, &quit, true, &changed);
    ASSERT_EQ(keystate[SW_BTN_B], REPEATING);
    push(SDL_KEYUP, SW_BTN_A);
    updateKeystate(keystate, &quit, true, &changed);
    ASSERT_EQ(changed, SW_BTN_B);
    ASSERT_EQ(keystate[SW_BTN_B], RELEASED);

    push(SDL_KEYDOWN, SW_BTN_B);
    updateKeystate(keystate, &quit, true, &changed);
    ASSERT_EQ(changed, SW_BTN_A);
    ASSERT_EQ(keystate[SW_BTN_A], PRESSED);

    SDLKey others[] = {SW_BTN_X, SW_BTN_Y, SW_BTN_START, SW_BTN_SELECT, SW_BTN_MENU, SW_BTN_UP};
    for (size_t i = 0; i < sizeof(others) / sizeof(others[0]); i++) {
        push(SDL_KEYDOWN, others[i]);
        updateKeystate(keystate, &quit, true, &changed);
        ASSERT_EQ(changed, others[i]);
        ASSERT_EQ(keystate[others[i]], PRESSED);
    }
    swap(false);
}

/* Turned on in Tweaks with A: nothing changes until A is up and its release
 * was read, then B confirms; the held A leaves neither key pressed */
TEST(swap_turned_on_waits_for_the_keys) {
    reset();
    swap(false);
    bool quit = false;
    SDLKey changed = SDLK_UNKNOWN;
    ASSERT_FALSE(keystate_applySwapAB(keystate)); /* nothing asked */
    push(SDL_KEYDOWN, SW_BTN_A);
    sdl_keys[SW_BTN_A] = 1;
    updateKeystate(keystate, &quit, true, &changed);
    FILE *f = fopen(SWAPAB_FLAG_PATH, "w");
    ASSERT_NOT_NULL(f);
    fclose(f);
    keystate_swapab_pending = true;
    ASSERT_FALSE(keystate_applySwapAB(keystate)); /* held */
    ASSERT_FALSE(swapab_on());
    sdl_keys[SW_BTN_A] = 0;
    ASSERT_FALSE(keystate_applySwapAB(keystate)); /* up, its release not read */
    push(SDL_KEYUP, SW_BTN_A);
    updateKeystate(keystate, &quit, true, &changed);
    ASSERT_EQ(changed, SW_BTN_A);
    ASSERT_TRUE(keystate_applySwapAB(keystate));
    ASSERT_TRUE(swapab_on());
    ASSERT_EQ(keystate[SW_BTN_A], RELEASED);
    ASSERT_EQ(keystate[SW_BTN_B], RELEASED);
    ASSERT_FALSE(keystate_applySwapAB(keystate)); /* once */
    push(SDL_KEYDOWN, SW_BTN_B);
    updateKeystate(keystate, &quit, true, &changed);
    ASSERT_EQ(changed, SW_BTN_A);
    /* asked, but back as it was: nothing to draw */
    reset();
    keystate_swapab_pending = true;
    ASSERT_FALSE(keystate_applySwapAB(keystate));
    swap(false);
}

/* A held confirm (the physical B with the swap) runs its action once */
TEST(swap_held_confirm_runs_the_action_once) {
    reset();
    swap(true);
    push(SDL_KEYDOWN, SW_BTN_B);
    for (int i = 0; i < 6; i++)
        push(SDL_KEYDOWN, SW_BTN_B);
    push(SDL_KEYUP, SW_BTN_B);
    run_events(NULL);
    ASSERT_EQ(actions, 1);
    ASSERT_EQ(keystate[SW_BTN_A], RELEASED);
    swap(false);
}

/* The resync reads the physical key of the menu's A: B with the swap */
TEST(swap_resync_reads_the_physical_key) {
    reset();
    swap(true);
    sdl_keys[SW_BTN_B] = 1;
    ASSERT_EQ(keystate_resync(SW_BTN_A), PRESSED);
    ASSERT_EQ(keystate_resync(SW_BTN_B), RELEASED);
    swap(false);
    ASSERT_EQ(keystate_resync(SW_BTN_A), RELEASED);
}

/* The GameSwitcher over a game reads /dev/input itself (_updateKeystate in
 * sdl_direct_fb.h): the same swap there */
TEST(swap_in_the_gameswitcher_direct_input) {
    FILE *f = fopen("../src/common/utils/sdl_direct_fb.h", "r");
    ASSERT_TRUE(f != NULL);
    static char text[65536];
    size_t n = fread(text, 1, sizeof(text) - 1, f);
    fclose(f);
    text[n] = 0;
    ASSERT_TRUE(strstr(text, "SDLKey key = swapab_key(_translate_input(ev.code));") != NULL);
}

/* The hints show the button that does the job: OK (the menus' A) on B and
 * BACK on A with the swap, the theme's pictures as well */
TEST(swap_hints_show_the_button_to_press) {
    swap(false);
    ASSERT_STREQ(swapab_letter(SW_BTN_A), "A");
    ASSERT_STREQ(swapab_letter(SW_BTN_B), "B");
    ASSERT_STREQ(swapab_icon(SW_BTN_A), "icon-A-54");
    swap(true);
    ASSERT_STREQ(swapab_letter(SW_BTN_A), "B");
    ASSERT_STREQ(swapab_letter(SW_BTN_B), "A");
    ASSERT_STREQ(swapab_icon(SW_BTN_A), "icon-B-54");
    ASSERT_STREQ(swapab_icon(SW_BTN_B), "icon-A-54");
    ASSERT_STREQ(swapab_hint("A"), "B");
    ASSERT_STREQ(swapab_hint("B"), "A");
    ASSERT_STREQ(swapab_hint("X"), "X");
    ASSERT_STREQ(swapab_hint("SELECT+START"), "SELECT+START");
    ASSERT_STREQ(swapab_hint("AB"), "AB");
    swap(false);
    ASSERT_STREQ(swapab_hint("A"), "A");
}

static bool source_has(const char *path, const char *text)
{
    static char buf[262144];
    FILE *f = fopen(path, "r");
    if (f == NULL)
        return false;
    size_t n = fread(buf, 1, sizeof(buf) - 1, f);
    fclose(f);
    buf[n] = 0;
    return strstr(buf, text) != NULL;
}

/* Where the hints are drawn: the footer and dialogs' theme pictures, the
 * dialogs' drawn keys, the canvas dialogs, Tweaks' accent preview */
TEST(swap_hints_used_where_drawn) {
    ASSERT_TRUE(source_has("../src/common/theme/resources.h", "return theme_loadImage(t->path, swapab_icon(SW_BTN_A));"));
    ASSERT_TRUE(source_has("../src/common/theme/resources.h", "return theme_loadImage(t->path, swapab_icon(SW_BTN_B));"));
    ASSERT_TRUE(source_has("../src/common/theme/resources.h", "resource_getSurface(swapab_on() ? BUTTON_A : BUTTON_B);"));
    ASSERT_TRUE(source_has("../src/common/theme/render/dialog.h", "true, swapab_letter(SW_BTN_B));"));
    ASSERT_TRUE(source_has("../src/common/theme/render/dialog.h", "false, swapab_letter(SW_BTN_A));"));
    ASSERT_TRUE(source_has("../src/common/theme/render/canvas_ui.h", "{swapab_letter(SW_BTN_B), swapab_letter(SW_BTN_A)}"));
    ASSERT_TRUE(source_has("../src/common/theme/render/canvas_ui.h", "button = swapab_hint(button);"));
    ASSERT_TRUE(source_has("../src/tweaks/actions.h", "{swapab_on() ? BUTTON_B : BUTTON_A, \"skin/icon-A-54.png\"}"));
}

/* The programs that read the buttons themselves swap them too: clock,
 * installUI and progressUI on SDL's events, AudioTune and
 * SD Card Doctor in their key tables, DisplayCal in its key codes (with the
 * same flag, read without libc). Button Lab shows the buttons as they are. */
TEST(swap_in_the_apps_own_input) {
    ASSERT_TRUE(source_has("../src/clock/main.c", "event.key.keysym.sym = swapab_key(event.key.keysym.sym);"));
    ASSERT_TRUE(source_has("../src/installUI/installUI.c", "switch (swapab_key(event.key.keysym.sym)) {"));
    ASSERT_TRUE(source_has("../src/progressUI/progressUI.c", "SDLKey key = swapab_key(event.key.keysym.sym);"));
    ASSERT_TRUE(source_has("../src/progressUI/progressUI.c", "swapab_letter(SW_BTN_A), swapab_letter(SW_BTN_B));"));
    ASSERT_TRUE(source_has("../src/audiotune/audiotune.c", "InputKey t=keys[KEY_A_ID]; keys[KEY_A_ID]=keys[KEY_B_ID]; keys[KEY_B_ID]=t;"));
    ASSERT_TRUE(source_has("../src/audiotune/audiotune.c", "    swap_ab_keys();\n    input_fd=open("));
    ASSERT_TRUE(source_has("../src/sdcarddoctor/sdcarddoctor.c", "Key t=keys[KEY_A_ID]; keys[KEY_A_ID]=keys[KEY_B_ID]; keys[KEY_B_ID]=t;"));
    ASSERT_TRUE(source_has("../src/sdcarddoctor/sdcarddoctor.c", "    swap_ab_keys();\n    input_fd=open("));
    ASSERT_TRUE(source_has("../src/sdcarddoctor/sdcarddoctor.c", "keys[KEY_START_ID].sdl=SDLK_RETURN;\n        swap_ab_keys();"));
    ASSERT_TRUE(source_has("../src/sdcarddoctor/sdcarddoctor.c", "swapab_hint(\"A\"),a_word)"));
    ASSERT_TRUE(source_has("../src/common/utils/swap_ab.h", "#define SWAPAB_FLAG_PATH \"" SWAPAB_DEVICE_PATH "\""));
    ASSERT_TRUE(source_has("../src/displaycal/displaycal_gui.c", "xopen(\"" SWAPAB_DEVICE_PATH "\",0,0)"));
    ASSERT_TRUE(source_has("../src/displaycal/displaycal_gui.c", "static int is_a(u16 c){return c==(swapab_on()?29:57);}"));
    ASSERT_TRUE(source_has("../src/displaycal/displaycal_gui.c", "static int is_b(u16 c){return c==(swapab_on()?57:29) || c==1;}"));
    ASSERT_TRUE(source_has("../src/displaycal/displaycal_gui.c", "footer_item(396,452,swapab_on()?\"A\":\"B\",\"CANCEL\");"));
    /* Theme Switcher reads them with updateKeystate(), which swaps them */
    ASSERT_TRUE(source_has("../src/themeSwitcher/themeSwitcher.c", "if (updateKeystate(keystate, &quit, true, NULL))"));
    ASSERT_TRUE(!source_has("../src/themeSwitcher/themeSwitcher.c", "SDL_PollEvent"));
    ASSERT_TRUE(!source_has("../src/buttonlab/buttonlab.c", "swapab"));
}

/* 4 ms are 10 on the console: what a key does must not wait for them */
TEST(no_pause_after_a_key)
{
    KeyState keystate[320] = {RELEASED};
    bool quit = false;
    queue_len = queue_pos = pauses = 0;
    push(SDL_KEYDOWN, SDLK_UP);
    ASSERT_TRUE(updateKeystate(keystate, &quit, true, NULL));
    ASSERT_EQ(pauses, 0);
    ASSERT_FALSE(updateKeystate(keystate, &quit, true, NULL));
    ASSERT_EQ(pauses, 1);
    queue_len = queue_pos = 0;
    push(SDL_KEYUP, SDLK_UP);
    updateKeystate(keystate, &quit, true, NULL);
}

/* A loop that waits for a key: long pauses at rest, less than what makes the
 * next key an old one, and short ones for the repeats of a held key */
TEST(rest_until_a_key_is_down)
{
    bool quit = false;
    reset();
    memset(sdl_keys, 0, sizeof(sdl_keys));
    ASSERT_FALSE(updateKeystate(keystate, &quit, true, NULL));
    keystate_rest(15);
    ASSERT_EQ(last_pause, KEYSTATE_REST_MS);
    ASSERT_GT(KEYSTATE_STALE_MS, KEYSTATE_REST_MS + 100);
    sdl_keys[SW_BTN_DOWN] = 1;
    keystate_rest(15);
    ASSERT_EQ(last_pause, 15);
    /* after a key none: the next one may be there already */
    reset();
    last_pause = 0;
    push(SDL_KEYDOWN, SW_BTN_UP);
    push(SDL_KEYUP, SW_BTN_UP);
    ASSERT_TRUE(updateKeystate(keystate, &quit, true, NULL));
    keystate_rest(15);
    ASSERT_EQ(last_pause, 0);
    ASSERT_TRUE(updateKeystate(keystate, &quit, true, NULL));
    ASSERT_FALSE(updateKeystate(keystate, &quit, true, NULL));
    keystate_rest(15);
    ASSERT_EQ(last_pause, KEYSTATE_REST_MS);
    sdl_keys[SW_BTN_DOWN] = 0;
    sdl_keys[sizeof(sdl_keys) - 1] = 1;
    keystate_rest(4);
    ASSERT_EQ(last_pause, 4);
    memset(sdl_keys, 0, sizeof(sdl_keys));
}

int main(void)
{
    printf("\n=== keystate.h Unit Tests ===\n\n");
    swap(false); /* the tests before the swap ones: no flag */

    RUN_TEST(held_key_runs_the_action_once);
    RUN_TEST(each_new_press_runs_the_action);
    RUN_TEST(press_after_a_dialog_is_not_lost);
    RUN_TEST(press_and_release_in_one_frame_is_not_lost);
    RUN_TEST(two_keys_in_one_frame_one_each_call);
    RUN_TEST(disabled_drops_every_event);
    RUN_TEST(tap_during_a_wait_is_dropped);
    RUN_TEST(key_held_through_a_wait_is_pressed);
    RUN_TEST(resync_follows_sdl);
    RUN_TEST(no_swap_a_is_a);
    RUN_TEST(swap_exchanges_a_and_b_only);
    RUN_TEST(swap_turned_on_waits_for_the_keys);
    RUN_TEST(swap_held_confirm_runs_the_action_once);
    RUN_TEST(swap_resync_reads_the_physical_key);
    RUN_TEST(swap_in_the_gameswitcher_direct_input);
    RUN_TEST(swap_hints_show_the_button_to_press);
    RUN_TEST(swap_hints_used_where_drawn);
    RUN_TEST(swap_in_the_apps_own_input);
    RUN_TEST(no_pause_after_a_key);
    RUN_TEST(rest_until_a_key_is_down);

    TEST_REPORT();
    return test_failures;
}
